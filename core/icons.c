#include "icons.h"
#include "settings.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define MAX_BASES 16
#define MAX_THEMES 16
#define MAX_DIRS 1024
#define PATH_CAP 4096

typedef struct {
    char path[PATH_CAP];
} base_dir;

typedef struct {
    char name[128];
    int size;
    int scale;
    int min_size;
    int max_size;
    int threshold;
    int type; /* 0 fixed, 1 scalable, 2 threshold */
} icon_dir;

typedef struct {
    char name[128];
    char inherits[MAX_THEMES][128];
    size_t inherit_count;
    icon_dir dirs[MAX_DIRS];
    size_t dir_count;
    bool loaded;
} theme;

static bool is_regular_file(const char *path)
{
    struct stat st;
    return stat(path, &st) == 0 && S_ISREG(st.st_mode);
}

static bool valid_theme_name(const char *name)
{
    if (!name || !*name || strlen(name) >= 128)
        return false;
    if (!strcmp(name, ".") || !strcmp(name, ".."))
        return false;
    for (const char *p = name; *p; p++)
        if (*p == '/' || (unsigned char)*p < 32)
            return false;
    return true;
}

static void trim(char *s)
{
    size_t n = strlen(s);
    while (n > 0 && isspace((unsigned char)s[n - 1]))
        s[--n] = '\0';
    size_t start = 0;
    while (s[start] && isspace((unsigned char)s[start]))
        start++;
    if (start > 0)
        memmove(s, s + start, strlen(s + start) + 1);
}

/* Icon base directories in priority order. Returns the count. */
static size_t collect_bases(base_dir *bases)
{
    size_t count = 0;
    const char *home = getenv("HOME");
    const char *xdg_home = getenv("XDG_DATA_HOME");
    char buf[PATH_CAP];

    if (xdg_home && *xdg_home && xdg_home[0] == '/') {
        if (snprintf(buf, sizeof buf, "%s/icons", xdg_home) < (int)sizeof buf)
            snprintf(bases[count++].path, PATH_CAP, "%s", buf);
    } else if (home && home[0] == '/') {
        if (snprintf(buf, sizeof buf, "%s/.local/share/icons", home) <
            (int)sizeof buf)
            snprintf(bases[count++].path, PATH_CAP, "%s", buf);
    }
    if (home && home[0] == '/' && count < MAX_BASES) {
        if (snprintf(buf, sizeof buf, "%s/.icons", home) < (int)sizeof buf)
            snprintf(bases[count++].path, PATH_CAP, "%s", buf);
    }

    const char *dirs = getenv("XDG_DATA_DIRS");
    char *copy = strdup(dirs && *dirs ? dirs : "/usr/local/share:/usr/share");
    if (copy) {
        char *save = NULL;
        for (char *d = strtok_r(copy, ":", &save); d && count < MAX_BASES;
             d = strtok_r(NULL, ":", &save)) {
            if (d[0] != '/')
                continue;
            if (snprintf(buf, sizeof buf, "%s/icons", d) < (int)sizeof buf)
                snprintf(bases[count++].path, PATH_CAP, "%s", buf);
        }
        free(copy);
    }
    return count;
}

static bool gtk_theme_name(char *out, size_t out_size)
{
    const char *home = getenv("HOME");
    const char *xdg_config = getenv("XDG_CONFIG_HOME");
    const char *versions[] = {"gtk-3.0", "gtk-4.0"};
    char path[PATH_CAP];

    for (size_t v = 0; v < sizeof versions / sizeof *versions; v++) {
        int written;
        if (xdg_config && *xdg_config && xdg_config[0] == '/')
            written = snprintf(path, sizeof path, "%s/%s/settings.ini",
                               xdg_config, versions[v]);
        else if (home && home[0] == '/')
            written = snprintf(path, sizeof path, "%s/.config/%s/settings.ini",
                               home, versions[v]);
        else
            return false;
        if (written < 0 || (size_t)written >= sizeof path)
            continue;
        FILE *f = fopen(path, "r");
        if (!f)
            continue;
        char line[512];
        bool found = false;
        while (fgets(line, sizeof line, f)) {
            char *eq = strchr(line, '=');
            if (!eq)
                continue;
            *eq = '\0';
            trim(line);
            if (strcmp(line, "gtk-icon-theme-name") != 0)
                continue;
            char *value = eq + 1;
            trim(value);
            if (valid_theme_name(value) && strlen(value) < out_size) {
                snprintf(out, out_size, "%s", value);
                found = true;
            }
            break;
        }
        fclose(f);
        if (found)
            return true;
    }
    return false;
}

bool icon_theme_name(char *out, size_t out_size)
{
    if (!out || out_size == 0)
        return false;
    const char *env = getenv("AURORA_ICON_THEME");
    if (env && valid_theme_name(env) && strlen(env) < out_size) {
        snprintf(out, out_size, "%s", env);
        return true;
    }
    char saved[128];
    if (settings_read("icon-theme", saved, sizeof saved) &&
        valid_theme_name(saved) && strlen(saved) < out_size) {
        snprintf(out, out_size, "%s", saved);
        return true;
    }
    if (gtk_theme_name(out, out_size))
        return true;
    if (out_size > strlen("hicolor")) {
        snprintf(out, out_size, "hicolor");
        return true;
    }
    return false;
}

static void dir_defaults(icon_dir *dir)
{
    dir->size = 48;
    dir->scale = 1;
    dir->min_size = 1;
    dir->max_size = 512;
    dir->threshold = 2;
    dir->type = 2;
    int w = 0, h = 0, scale = 1;
    if (sscanf(dir->name, "%dx%d@%d", &w, &h, &scale) >= 2 && w > 0) {
        dir->size = w;
        dir->scale = scale > 0 ? scale : 1;
    } else if (!strncmp(dir->name, "scalable", 8)) {
        dir->type = 1;
    }
}

static bool parse_index(theme *t, const char *path)
{
    FILE *f = fopen(path, "r");
    if (!f)
        return false;
    char section[160] = "";
    char line[8192];
    while (fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = '\0';
        trim(line);
        if (!*line || line[0] == '#' || line[0] == ';')
            continue;
        if (line[0] == '[') {
            char *end = strchr(line, ']');
            if (!end)
                continue;
            *end = '\0';
            snprintf(section, sizeof section, "%.159s", line + 1);
            continue;
        }
        char *eq = strchr(line, '=');
        if (!eq)
            continue;
        *eq = '\0';
        char *key = line;
        char *value = eq + 1;
        trim(key);
        trim(value);

        if (!strcmp(section, "Icon Theme")) {
            if (!strcmp(key, "Directories")) {
                char *save = NULL;
                for (char *d = strtok_r(value, ",", &save);
                     d && t->dir_count < MAX_DIRS;
                     d = strtok_r(NULL, ",", &save)) {
                    trim(d);
                    if (!*d || strlen(d) >= sizeof t->dirs[0].name ||
                        strstr(d, ".."))
                        continue;
                    icon_dir *dir = &t->dirs[t->dir_count++];
                    memset(dir, 0, sizeof *dir);
                    snprintf(dir->name, sizeof dir->name, "%s", d);
                    dir_defaults(dir);
                }
            } else if (!strcmp(key, "Inherits")) {
                char *save = NULL;
                for (char *d = strtok_r(value, ",", &save);
                     d && t->inherit_count < MAX_THEMES;
                     d = strtok_r(NULL, ",", &save)) {
                    trim(d);
                    if (valid_theme_name(d))
                        snprintf(t->inherits[t->inherit_count++], 128,
                                 "%s", d);
                }
            }
            continue;
        }

        for (size_t i = 0; i < t->dir_count; i++) {
            icon_dir *dir = &t->dirs[i];
            if (strcmp(section, dir->name) != 0)
                continue;
            if (!strcmp(key, "Size"))
                dir->size = atoi(value);
            else if (!strcmp(key, "Scale"))
                dir->scale = atoi(value);
            else if (!strcmp(key, "MinSize"))
                dir->min_size = atoi(value);
            else if (!strcmp(key, "MaxSize"))
                dir->max_size = atoi(value);
            else if (!strcmp(key, "Threshold"))
                dir->threshold = atoi(value);
            else if (!strcmp(key, "Type")) {
                if (!strcmp(value, "Fixed"))
                    dir->type = 0;
                else if (!strcmp(value, "Scalable"))
                    dir->type = 1;
                else if (!strcmp(value, "Threshold"))
                    dir->type = 2;
            }
            break;
        }
    }
    fclose(f);
    if (t->dir_count == 0) {
        /* Theme without a usable index: probe the common layout. */
        static const char *common[] = {
            "16x16/apps", "22x22/apps", "24x24/apps", "32x32/apps",
            "48x48/apps", "64x64/apps", "96x96/apps", "128x128/apps",
            "256x256/apps", "512x512/apps", "scalable/apps",
            "16x16", "22x22", "24x24", "32x32", "48x48", "64x64",
            "96x96", "128x128", "256x256", "512x512", "scalable",
        };
        for (size_t i = 0; i < sizeof common / sizeof *common; i++) {
            icon_dir *dir = &t->dirs[t->dir_count++];
            memset(dir, 0, sizeof *dir);
            snprintf(dir->name, sizeof dir->name, "%s", common[i]);
            dir_defaults(dir);
        }
    }
    for (size_t i = 0; i < t->dir_count; i++) {
        icon_dir *dir = &t->dirs[i];
        if (dir->size <= 0)
            dir->size = 48;
        if (dir->scale <= 0)
            dir->scale = 1;
        if (dir->min_size <= 0)
            dir->min_size = dir->size;
        if (dir->max_size < dir->min_size)
            dir->max_size = dir->size;
        if (dir->threshold < 0)
            dir->threshold = 0;
    }
    t->loaded = true;
    return true;
}

static bool load_theme(theme *t, const char *name,
                       const base_dir *bases, size_t base_count)
{
    memset(t, 0, sizeof *t);
    snprintf(t->name, sizeof t->name, "%s", name);
    for (size_t i = 0; i < base_count; i++) {
        char path[PATH_CAP];
        int written = snprintf(path, sizeof path, "%s/%s/index.theme",
                               bases[i].path, name);
        if (written < 0 || (size_t)written >= sizeof path)
            continue;
        if (is_regular_file(path))
            return parse_index(t, path);
    }
    return false;
}

static int dir_distance(const icon_dir *dir, int want)
{
    int lo, hi;
    if (dir->type == 0) {
        lo = hi = dir->size * dir->scale;
    } else if (dir->type == 1) {
        lo = dir->min_size * dir->scale;
        hi = dir->max_size * dir->scale;
    } else {
        lo = (dir->size - dir->threshold) * dir->scale;
        hi = (dir->size + dir->threshold) * dir->scale;
    }
    if (want < lo)
        return lo - want;
    if (want > hi)
        return want - hi;
    return 0;
}

/* Search one theme. exact_only limits to perfect size matches. */
static bool search_theme(const theme *t, const base_dir *bases,
                         size_t base_count, const char *name, int want,
                         bool exact_only, char *out, size_t out_size)
{
    static const char *extensions[] = {"png", "svg", "xpm"};
    char best[PATH_CAP] = "";
    int best_distance = -1;
    size_t best_ext = 0;

    for (size_t b = 0; b < base_count; b++) {
        for (size_t d = 0; d < t->dir_count; d++) {
            int distance = dir_distance(&t->dirs[d], want);
            if (exact_only && distance != 0)
                continue;
            if (!exact_only && best_distance >= 0 &&
                distance > best_distance)
                continue;
            for (size_t e = 0; e < sizeof extensions / sizeof *extensions;
                 e++) {
                if (!exact_only && best_distance == distance &&
                    e >= best_ext && best[0])
                    continue;
                char path[PATH_CAP];
                int written = snprintf(path, sizeof path, "%s/%s/%s/%s.%s",
                                       bases[b].path, t->name,
                                       t->dirs[d].name, name,
                                       extensions[e]);
                if (written < 0 || (size_t)written >= sizeof path)
                    continue;
                if (!is_regular_file(path))
                    continue;
                if (exact_only) {
                    if (strlen(path) >= out_size)
                        return false;
                    snprintf(out, out_size, "%s", path);
                    return true;
                }
                snprintf(best, sizeof best, "%s", path);
                best_distance = distance;
                best_ext = e;
                break;
            }
        }
    }
    if (!exact_only && best[0]) {
        if (strlen(best) >= out_size)
            return false;
        snprintf(out, out_size, "%s", best);
        return true;
    }
    return false;
}

bool icon_resolve(const char *name, int size, int scale,
                  char *out, size_t out_size)
{
    if (!name || !*name || !out || out_size == 0)
        return false;
    if (size <= 0)
        size = 48;
    if (scale <= 0)
        scale = 1;
    int want = size * scale;

    if (name[0] == '/') {
        if (!is_regular_file(name) || strlen(name) >= out_size)
            return false;
        snprintf(out, out_size, "%s", name);
        return true;
    }
    if (strchr(name, '/'))
        return false;

    char clean[256];
    if (strlen(name) >= sizeof clean)
        return false;
    snprintf(clean, sizeof clean, "%s", name);
    static const char *suffixes[] = {".png", ".svg", ".xpm"};
    for (size_t i = 0; i < sizeof suffixes / sizeof *suffixes; i++) {
        size_t n = strlen(clean), s = strlen(suffixes[i]);
        if (n > s && !strcmp(clean + n - s, suffixes[i])) {
            clean[n - s] = '\0';
            break;
        }
    }
    if (!valid_theme_name(clean))
        return false;

    base_dir bases[MAX_BASES];
    size_t base_count = collect_bases(bases);

    char selected[128];
    if (!icon_theme_name(selected, sizeof selected))
        snprintf(selected, sizeof selected, "hicolor");

    /* Breadth-first theme chain: selected, its parents, then hicolor. */
    theme *themes = calloc(MAX_THEMES, sizeof *themes);
    if (!themes)
        return false;
    size_t theme_count = 0;
    char queue[MAX_THEMES][128];
    size_t queue_count = 0, queue_head = 0;
    snprintf(queue[queue_count++], 128, "%s", selected);

    while (queue_head < queue_count && theme_count < MAX_THEMES) {
        const char *next = queue[queue_head++];
        bool duplicate = false;
        for (size_t i = 0; i < theme_count; i++)
            if (!strcmp(themes[i].name, next))
                duplicate = true;
        if (duplicate)
            continue;
        theme *t = &themes[theme_count];
        if (!load_theme(t, next, bases, base_count))
            continue;
        theme_count++;
        for (size_t i = 0; i < t->inherit_count && queue_count < MAX_THEMES;
             i++)
            snprintf(queue[queue_count++], 128, "%s", t->inherits[i]);
    }
    bool have_hicolor = false;
    for (size_t i = 0; i < theme_count; i++)
        if (!strcmp(themes[i].name, "hicolor"))
            have_hicolor = true;
    if (!have_hicolor && theme_count < MAX_THEMES &&
        load_theme(&themes[theme_count], "hicolor", bases, base_count))
        theme_count++;

    bool found = false;
    for (int pass = 0; pass < 2 && !found; pass++)
        for (size_t i = 0; i < theme_count && !found; i++)
            found = search_theme(&themes[i], bases, base_count, clean,
                                 want, pass == 0, out, out_size);
    free(themes);
    if (found)
        return true;

    /* Unthemed fallback: icon roots and the pixmaps directory. */
    static const char *extensions[] = {"png", "svg", "xpm"};
    for (size_t b = 0; b < base_count; b++)
        for (size_t e = 0; e < sizeof extensions / sizeof *extensions; e++) {
            char path[PATH_CAP];
            int written = snprintf(path, sizeof path, "%s/%s.%s",
                                   bases[b].path, clean, extensions[e]);
            if (written < 0 || (size_t)written >= sizeof path)
                continue;
            if (is_regular_file(path) && strlen(path) < out_size) {
                snprintf(out, out_size, "%s", path);
                return true;
            }
        }
    for (size_t e = 0; e < sizeof extensions / sizeof *extensions; e++) {
        char path[PATH_CAP];
        int written = snprintf(path, sizeof path, "/usr/share/pixmaps/%s.%s",
                               clean, extensions[e]);
        if (written < 0 || (size_t)written >= sizeof path)
            continue;
        if (is_regular_file(path) && strlen(path) < out_size) {
            snprintf(out, out_size, "%s", path);
            return true;
        }
    }
    return false;
}
