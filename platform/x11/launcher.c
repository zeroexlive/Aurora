#include "launcher.h"

#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

/*
 * Freedesktop desktop-entry discovery for the launcher.
 *
 * Implements the parts of the Desktop Entry and Desktop Menu
 * specifications the shell depends on: desktop-ID precedence across
 * XDG data directories (including Hidden masking), NoDisplay,
 * OnlyShowIn/NotShowIn against XDG_CURRENT_DESKTOP, TryExec,
 * localized Name/GenericName/Keywords, string unescaping and
 * ranked search. Launching is delegated to `gio launch`, which
 * handles Exec field codes, Terminal and DBusActivatable entries.
 */

static bool seen(const launch_index *idx, const char *id)
{
    for (size_t i = 0; i < idx->count; i++)
        if (!strcmp(idx->apps[i].id, id))
            return true;
    return false;
}

static bool yes(const char *s)
{
    return !strcasecmp(s, "true");
}

static bool present(const char *name)
{
    if (!*name)
        return true;
    if (strchr(name, '/'))
        return name[0] == '/' && access(name, X_OK) == 0;
    const char *path = getenv("PATH");
    char *copy = strdup(path ? path : "/usr/bin:/bin");
    if (!copy)
        return false;
    bool found = false;
    char *save = NULL;
    for (char *dir = strtok_r(copy, ":", &save); dir;
         dir = strtok_r(NULL, ":", &save)) {
        char candidate[4096];
        int n = snprintf(candidate, sizeof candidate, "%s/%s", dir, name);
        if (n > 0 && (size_t)n < sizeof candidate &&
            access(candidate, X_OK) == 0) {
            found = true;
            break;
        }
    }
    free(copy);
    return found;
}

/* Unescape a desktop-entry string value in place (\s \n \t \r \\). */
static void unescape(char *value)
{
    char *read = value, *write = value;
    while (*read) {
        if (read[0] == '\\' && read[1]) {
            char replacement;
            switch (read[1]) {
            case 's': replacement = ' '; break;
            case 'n': replacement = '\n'; break;
            case 't': replacement = '\t'; break;
            case 'r': replacement = '\r'; break;
            case '\\': replacement = '\\'; break;
            default: replacement = read[1]; break;
            }
            *write++ = replacement;
            read += 2;
        } else {
            *write++ = *read++;
        }
    }
    *write = '\0';
}

static void trim(char *value)
{
    size_t len = strlen(value);
    while (len && (value[len - 1] == ' ' || value[len - 1] == '\t'))
        value[--len] = '\0';
}

/* Locale candidates in preference order, e.g. fa_IR, fa. */
#define MAX_LOCALES 16
static int locale_candidates(char locales[][64])
{
    int count = 0;
    const char *language = getenv("LANGUAGE");
    char buffer[512];
    if (language && *language) {
        snprintf(buffer, sizeof buffer, "%s", language);
    } else {
        const char *locale = getenv("LC_ALL");
        if (!locale || !*locale)
            locale = getenv("LC_MESSAGES");
        if (!locale || !*locale)
            locale = getenv("LANG");
        if (!locale || !*locale || !strcmp(locale, "C") ||
            !strcmp(locale, "POSIX"))
            return 0;
        snprintf(buffer, sizeof buffer, "%s", locale);
    }
    char *save = NULL;
    for (char *item = strtok_r(buffer, ":", &save);
         item && count < MAX_LOCALES;
         item = strtok_r(NULL, ":", &save)) {
        char base[64];
        snprintf(base, sizeof base, "%s", item);
        char *dot = strchr(base, '.');
        if (dot)
            *dot = '\0';
        if (!*base || !strcmp(base, "C") || !strcmp(base, "POSIX"))
            continue;
        /* Full form (may carry @modifier), then progressively
         * shorter fallbacks: lang_COUNTRY@mod, lang_COUNTRY, lang. */
        char variants[3][64];
        snprintf(variants[0], sizeof variants[0], "%s", base);
        snprintf(variants[1], sizeof variants[1], "%s", base);
        char *at = strchr(variants[1], '@');
        if (at)
            *at = '\0';
        snprintf(variants[2], sizeof variants[2], "%s", variants[1]);
        char *underscore = strchr(variants[2], '_');
        if (underscore)
            *underscore = '\0';
        for (int i = 0; i < 3 && count < MAX_LOCALES; i++) {
            bool duplicate = false;
            for (int j = 0; j < count; j++)
                if (!strcmp(locales[j], variants[i]))
                    duplicate = true;
            if (!duplicate && *variants[i]) {
                memcpy(locales[count], variants[i], 64);
                count++;
            }
        }
    }
    return count;
}

/* Localized value storage: best match by locale preference. */
typedef struct {
    char plain[512];
    char localized[512];
    int localized_rank; /* lower is better; -1 = none */
} localized_value;

static void localized_set(localized_value *value, const char *key,
                          const char *base_key, char *text,
                          char locales[][64], int locale_count)
{
    size_t base_len = strlen(base_key);
    if (!strcmp(key, base_key)) {
        if (!*value->plain)
            snprintf(value->plain, sizeof value->plain, "%s", text);
        return;
    }
    if (strncmp(key, base_key, base_len) || key[base_len] != '[')
        return;
    const char *close = strchr(key + base_len, ']');
    if (!close || close[1])
        return;
    char locale[64];
    size_t locale_len = (size_t)(close - (key + base_len + 1));
    if (locale_len >= sizeof locale)
        return;
    memcpy(locale, key + base_len + 1, locale_len);
    locale[locale_len] = '\0';
    for (int i = 0; i < locale_count; i++) {
        if (!strcmp(locale, locales[i]) &&
            (value->localized_rank < 0 || i < value->localized_rank)) {
            snprintf(value->localized, sizeof value->localized, "%s",
                     text);
            value->localized_rank = i;
        }
    }
}

static const char *localized_get(const localized_value *value)
{
    return value->localized_rank >= 0 ? value->localized : value->plain;
}

/* True when a ;-separated desktop list intersects
 * XDG_CURRENT_DESKTOP (defaulting to Aurora). */
static bool desktop_list_matches(const char *list)
{
    const char *current = getenv("XDG_CURRENT_DESKTOP");
    if (!current || !*current)
        current = "Aurora";
    char current_copy[256], list_copy[512];
    snprintf(current_copy, sizeof current_copy, "%s", current);
    snprintf(list_copy, sizeof list_copy, "%s", list);
    char *save_current = NULL;
    for (char *desktop = strtok_r(current_copy, ":", &save_current);
         desktop; desktop = strtok_r(NULL, ":", &save_current)) {
        char entries[512];
        snprintf(entries, sizeof entries, "%s", list_copy);
        char *save_list = NULL;
        for (char *entry = strtok_r(entries, ";", &save_list); entry;
             entry = strtok_r(NULL, ";", &save_list))
            if (!strcmp(entry, desktop))
                return true;
    }
    return false;
}

static void free_app(launch_app *app)
{
    free(app->id);
    free(app->path);
    free(app->name);
    free(app->generic);
    free(app->keywords);
    free(app->category);
    free(app->icon);
    free(app->wm_class);
}

static void parse(launch_index *idx, const char *path, const char *id,
                  char locales[][64], int locale_count)
{
    if (idx->count >= LAUNCH_MAX || seen(idx, id))
        return;
    FILE *file = fopen(path, "r");
    if (!file)
        return;

    localized_value name = {.localized_rank = -1};
    localized_value generic = {.localized_rank = -1};
    localized_value keywords = {.localized_rank = -1};
    char category[128] = "Other";
    char tryexec[512] = "";
    char icon[512] = "";
    char wm_class[256] = "";
    char only_show[512] = "";
    char not_show[512] = "";
    bool in_group = false, is_app = false, hidden = false;
    bool no_display = false, has_exec = false;
    bool terminal = false, dbus_activatable = false;

    char line[4096];
    while (fgets(line, sizeof line, file)) {
        line[strcspn(line, "\r\n")] = '\0';
        if (line[0] == '[') {
            if (in_group)
                break;
            in_group = !strcmp(line, "[Desktop Entry]");
            continue;
        }
        if (!in_group || line[0] == '#')
            continue;
        char *value = strchr(line, '=');
        if (!value)
            continue;
        *value++ = '\0';
        trim(line);
        while (*value == ' ' || *value == '\t')
            value++;
        trim(value);
        unescape(value);

        if (!strncmp(line, "Name", 4))
            localized_set(&name, line, "Name", value, locales,
                          locale_count);
        else if (!strncmp(line, "GenericName", 11))
            localized_set(&generic, line, "GenericName", value, locales,
                          locale_count);
        else if (!strncmp(line, "Keywords", 8))
            localized_set(&keywords, line, "Keywords", value, locales,
                          locale_count);
        else if (!strcmp(line, "Type"))
            is_app = !strcmp(value, "Application");
        else if (!strcmp(line, "Exec"))
            has_exec = *value != '\0';
        else if (!strcmp(line, "Hidden"))
            hidden = yes(value);
        else if (!strcmp(line, "NoDisplay"))
            no_display = yes(value);
        else if (!strcmp(line, "Terminal"))
            terminal = yes(value);
        else if (!strcmp(line, "DBusActivatable"))
            dbus_activatable = yes(value);
        else if (!strcmp(line, "TryExec"))
            snprintf(tryexec, sizeof tryexec, "%s", value);
        else if (!strcmp(line, "Icon"))
            snprintf(icon, sizeof icon, "%s", value);
        else if (!strcmp(line, "StartupWMClass"))
            snprintf(wm_class, sizeof wm_class, "%s", value);
        else if (!strcmp(line, "OnlyShowIn"))
            snprintf(only_show, sizeof only_show, "%s", value);
        else if (!strcmp(line, "NotShowIn"))
            snprintf(not_show, sizeof not_show, "%s", value);
        else if (!strcmp(line, "Categories")) {
            const char *known[] = {
                "Development", "Network", "Office", "Graphics",
                "AudioVideo", "Game", "System", "Settings",
                "Utility", "Education", "Science"};
            for (size_t i = 0; i < sizeof known / sizeof *known; i++)
                if (strstr(value, known[i])) {
                    snprintf(category, sizeof category, "%s", known[i]);
                    break;
                }
        }
    }
    fclose(file);

    bool visible = is_app && has_exec && !hidden && !no_display &&
                   *localized_get(&name) && present(tryexec);
    if (visible && *only_show && !desktop_list_matches(only_show))
        visible = false;
    if (visible && *not_show && desktop_list_matches(not_show))
        visible = false;

    /* Keep masked records so lower-priority copies stay hidden. */
    launch_app app = {.id = strdup(id),
                      .path = strdup(path),
                      .category = strdup(category),
                      .icon = *icon ? strdup(icon) : NULL,
                      .wm_class = *wm_class ? strdup(wm_class) : NULL,
                      .terminal = terminal,
                      .dbus_activatable = dbus_activatable};
    if (visible) {
        app.name = strdup(localized_get(&name));
        if (*localized_get(&generic))
            app.generic = strdup(localized_get(&generic));
        if (*localized_get(&keywords))
            app.keywords = strdup(localized_get(&keywords));
    }
    if (!app.id || !app.path || !app.category ||
        (*icon && !app.icon) || (*wm_class && !app.wm_class) ||
        (visible && !app.name)) {
        free_app(&app);
        return;
    }
    launch_app *next =
        realloc(idx->apps, (idx->count + 1) * sizeof *next);
    if (!next) {
        free_app(&app);
        return;
    }
    idx->apps = next;
    idx->apps[idx->count++] = app;
}

static void scan(launch_index *idx, const char *root, const char *rel,
                 int depth, char locales[][64], int locale_count)
{
    if (depth > 8 || idx->count >= LAUNCH_MAX)
        return;
    char dir[4096];
    int n = snprintf(dir, sizeof dir, "%s/%s", root, rel);
    if (n < 0 || (size_t)n >= sizeof dir)
        return;
    DIR *handle = opendir(dir);
    if (!handle)
        return;
    struct dirent *entry;
    while ((entry = readdir(handle)) && idx->count < LAUNCH_MAX) {
        if (entry->d_name[0] == '.')
            continue;
        char relative[4096], path[4096];
        n = snprintf(relative, sizeof relative, "%s%s%s", rel,
                     *rel ? "/" : "", entry->d_name);
        if (n < 0 || (size_t)n >= sizeof relative)
            continue;
        n = snprintf(path, sizeof path, "%s/%s", root, relative);
        if (n < 0 || (size_t)n >= sizeof path)
            continue;
        struct stat st;
        if (lstat(path, &st))
            continue;
        if (S_ISDIR(st.st_mode)) {
            scan(idx, root, relative, depth + 1, locales, locale_count);
            continue;
        }
        size_t len = strlen(relative);
        if (len < 8 || strcmp(relative + len - 8, ".desktop"))
            continue;
        if (stat(path, &st) || !S_ISREG(st.st_mode) ||
            st.st_size > 1048576)
            continue;
        char id[4096];
        memcpy(id, relative, len + 1);
        for (char *c = id; *c; c++)
            if (*c == '/')
                *c = '-';
        parse(idx, path, id, locales, locale_count);
    }
    closedir(handle);
}

static void base(launch_index *idx, const char *dir,
                 char locales[][64], int locale_count)
{
    if (!dir || dir[0] != '/')
        return;
    char path[4096];
    int n = snprintf(path, sizeof path, "%s/applications", dir);
    if (n > 0 && (size_t)n < sizeof path)
        scan(idx, path, "", 0, locales, locale_count);
}

static int order(const void *a, const void *b)
{
    const launch_app *x = a, *y = b;
    if (!x->name)
        return y->name ? 1 : 0;
    if (!y->name)
        return -1;
    return strcasecmp(x->name, y->name);
}

void launch_free(launch_index *idx)
{
    for (size_t i = 0; i < idx->count; i++)
        free_app(&idx->apps[i]);
    free(idx->apps);
    *idx = (launch_index){0};
}

void launch_load(launch_index *idx)
{
    launch_free(idx);
    char locales[MAX_LOCALES][64];
    int locale_count = locale_candidates(locales);

    const char *home = getenv("HOME");
    const char *xdg = getenv("XDG_DATA_HOME");
    char path[4096];
    if (xdg && *xdg) {
        base(idx, xdg, locales, locale_count);
    } else if (home) {
        int n = snprintf(path, sizeof path, "%s/.local/share", home);
        if (n > 0 && (size_t)n < sizeof path)
            base(idx, path, locales, locale_count);
    }
    const char *dirs = getenv("XDG_DATA_DIRS");
    char *copy = strdup(dirs && *dirs ? dirs
                                      : "/usr/local/share:/usr/share");
    if (copy) {
        char *save = NULL;
        for (char *dir = strtok_r(copy, ":", &save); dir;
             dir = strtok_r(NULL, ":", &save))
            base(idx, dir, locales, locale_count);
        free(copy);
    }
    if (idx->count)
        qsort(idx->apps, idx->count, sizeof *idx->apps, order);
}

static bool contains(const char *text, const char *query)
{
    if (!text)
        return false;
    size_t len = strlen(query);
    if (!len)
        return true;
    for (; *text; text++)
        if (!strncasecmp(text, query, len))
            return true;
    return false;
}

typedef struct {
    const launch_app *app;
    int score;
} match;

static int match_order(const void *a, const void *b)
{
    const match *x = a, *y = b;
    if (x->score != y->score)
        return x->score - y->score;
    return strcasecmp(x->app->name, y->app->name);
}

size_t launch_search(const launch_index *idx, const char *query,
                     const launch_app **out, size_t cap, size_t offset)
{
    match *matches = NULL;
    size_t count = 0;
    for (size_t i = 0; i < idx->count; i++) {
        const launch_app *app = &idx->apps[i];
        if (!app->name)
            continue;
        int score;
        if (!*query ||
            !strncasecmp(app->name, query, strlen(query)))
            score = 0;
        else if (contains(app->name, query))
            score = 1;
        else if (contains(app->generic, query) ||
                 contains(app->keywords, query) ||
                 contains(app->category, query) ||
                 contains(app->id, query))
            score = 2;
        else
            continue;
        match *next = realloc(matches, (count + 1) * sizeof *next);
        if (!next)
            break;
        matches = next;
        matches[count++] = (match){app, score};
    }
    if (count)
        qsort(matches, count, sizeof *matches, match_order);
    if (out) {
        for (size_t i = offset; i < count && i - offset < cap; i++)
            out[i - offset] = matches[i].app;
    }
    free(matches);
    return count;
}

bool launch_run(const launch_app *app, int fd)
{
    if (!app || !app->name || !present("gio"))
        return false;
    pid_t pid = fork();
    if (pid < 0)
        return false;
    if (!pid) {
        close(fd);
        execlp("gio", "gio", "launch", app->path, (char *)NULL);
        _exit(127);
    }
    return true;
}
