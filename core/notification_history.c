#define _POSIX_C_SOURCE 200809L
#include "notification_history.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static bool history_path(char *out, size_t size, bool create_dir)
{
    const char *data = getenv("XDG_DATA_HOME");
    const char *home = getenv("HOME");
    char dir[PATH_MAX];
    int written;
    if (data && data[0] == '/')
        written = snprintf(dir, sizeof dir, "%s/aurora-native",
                           data);
    else if (home && home[0] == '/')
        written = snprintf(dir, sizeof dir,
                           "%s/.local/share/aurora-native", home);
    else
        return false;
    if (written < 0 || (size_t)written >= sizeof dir)
        return false;
    if (create_dir) {
        char copy[PATH_MAX];
        snprintf(copy, sizeof copy, "%s", dir);
        for (char *c = copy + 1; *c; c++)
            if (*c == '/') {
                *c = '\0';
                mkdir(copy, 0700);
                *c = '/';
            }
        mkdir(dir, 0700);
    }
    written = snprintf(out, size, "%.4000s/notification-history",
                       dir);
    return written > 0 && (size_t)written < size;
}

static void sanitize(char *dst, size_t size, const char *src)
{
    snprintf(dst, size, "%s", src ? src : "");
    for (char *c = dst; *c; c++)
        if (*c == '\t' || *c == '\n' || *c == '\r')
            *c = ' ';
}

static bool history_enabled(void)
{
    const char *config = getenv("XDG_CONFIG_HOME");
    const char *home = getenv("HOME");
    char path[PATH_MAX];
    int written;
    if (config && config[0] == '/')
        written = snprintf(path, sizeof path,
                           "%s/aurora-native/notification-history",
                           config);
    else if (home && home[0] == '/')
        written = snprintf(path, sizeof path,
                           "%s/.config/aurora-native/notification-history",
                           home);
    else
        return true;
    if (written < 0 || (size_t)written >= sizeof path)
        return true;
    FILE *file = fopen(path, "r");
    if (!file)
        return true;
    char value[16] = "";
    bool ok = fgets(value, sizeof value, file) != NULL;
    fclose(file);
    return !ok || strncmp(value, "off", 3) != 0;
}

bool notification_history_append(const notice *item, time_t now)
{
    if (!item || item->transient || !history_enabled())
        return false;
    char path[PATH_MAX];
    if (!history_path(path, sizeof path, true))
        return false;
    /* Rotate: keep newest NOTIFICATION_HISTORY_MAX-1 lines. */
    char lines[NOTIFICATION_HISTORY_MAX][512];
    size_t count = 0;
    FILE *f = fopen(path, "r");
    if (f) {
        char line[512];
        while (fgets(line, sizeof line, f)) {
            if (count == NOTIFICATION_HISTORY_MAX) {
                memmove(lines[0], lines[1],
                        (NOTIFICATION_HISTORY_MAX - 1) *
                            sizeof lines[0]);
                count--;
            }
            snprintf(lines[count++], 512, "%s", line);
        }
        fclose(f);
    }
    char tmp[PATH_MAX];
    snprintf(tmp, sizeof tmp, "%.4000s.tmp%ld", path,
             (long)getpid());
    f = fopen(tmp, "w");
    if (!f)
        return false;
    size_t start = count >= NOTIFICATION_HISTORY_MAX
                       ? count - NOTIFICATION_HISTORY_MAX + 1
                       : 0;
    for (size_t i = start; i < count; i++)
        fputs(lines[i], f);
    char app[64], summary[128], body[256];
    sanitize(app, sizeof app, item->app);
    sanitize(summary, sizeof summary, item->summary);
    sanitize(body, sizeof body, item->body);
    fprintf(f, "%lld\t%s\t%s\t%s\n", (long long)now, app, summary,
            body);
    bool ok = fclose(f) == 0 && rename(tmp, path) == 0;
    if (!ok)
        unlink(tmp);
    return ok;
}

size_t notification_history_load(notification_store *store)
{
    if (!history_enabled())
        return 0;
    char path[PATH_MAX];
    if (!history_path(path, sizeof path, false))
        return 0;
    FILE *f = fopen(path, "r");
    if (!f)
        return 0;
    /* Keep only the newest NOTIFY_MAX entries. */
    char lines[NOTIFY_MAX][512];
    size_t count = 0;
    char line[512];
    while (fgets(line, sizeof line, f)) {
        if (count == NOTIFY_MAX) {
            memmove(lines[0], lines[1],
                    (NOTIFY_MAX - 1) * sizeof lines[0]);
            count--;
        }
        snprintf(lines[count++], 512, "%s", line);
    }
    fclose(f);
    size_t loaded = 0;
    store->history_loading = true;
    for (size_t i = 0; i < count; i++) {
        long long when;
        char app[64] = "", summary[128] = "", body[256] = "";
        char *save = NULL;
        char *tok = strtok_r(lines[i], "\t", &save);
        if (!tok)
            continue;
        when = strtoll(tok, NULL, 10);
        tok = strtok_r(NULL, "\t", &save);
        if (tok)
            snprintf(app, sizeof app, "%s", tok);
        tok = strtok_r(NULL, "\t", &save);
        if (tok)
            snprintf(summary, sizeof summary, "%s", tok);
        tok = strtok_r(NULL, "\t\n", &save);
        if (tok)
            snprintf(body, sizeof body, "%s", tok);
        if (notification_add(store, 0, app, summary, body, -1,
                             (time_t)when))
            loaded++;
    }
    store->history_loading = false;
    return loaded;
}

bool notification_history_clear(void)
{
    char path[PATH_MAX];
    if (!history_path(path, sizeof path, false))
        return false;
    return unlink(path) == 0;
}
