#define _POSIX_C_SOURCE 200809L
#include "autostart.h"

#include <dirent.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

static bool user_dir(char *out, size_t size)
{
    const char *config = getenv("XDG_CONFIG_HOME");
    const char *home = getenv("HOME");
    int written;
    if (config && config[0] == '/')
        written = snprintf(out, size, "%s/autostart", config);
    else if (home && home[0] == '/')
        written = snprintf(out, size, "%s/.config/autostart", home);
    else
        return false;
    return written > 0 && (size_t)written < size;
}

static void parse_entry(const char *path, autostart_entry *entry)
{
    snprintf(entry->name, sizeof entry->name, "%s", entry->id);
    entry->enabled = true;
    FILE *f = fopen(path, "r");
    if (!f)
        return;
    char line[512];
    bool in_entry = false;
    while (fgets(line, sizeof line, f)) {
        if (line[0] == '[') {
            in_entry = !strncmp(line, "[Desktop Entry]", 15);
            continue;
        }
        if (!in_entry)
            continue;
        if (!strncmp(line, "Name=", 5)) {
            snprintf(entry->name, sizeof entry->name, "%.120s",
                     line + 5);
            entry->name[strcspn(entry->name, "\r\n")] = '\0';
        } else if (!strncmp(line, "Hidden=", 7)) {
            entry->enabled =
                strncasecmp(line + 7, "true", 4) != 0;
        }
    }
    fclose(f);
}

static void scan_dir(const char *dir, bool user,
                     autostart_entry *entries, size_t cap,
                     size_t *count)
{
    DIR *d = opendir(dir);
    if (!d)
        return;
    struct dirent *de;
    while ((de = readdir(d)) && *count < cap) {
        const char *dot = strrchr(de->d_name, '.');
        if (!dot || strcmp(dot, ".desktop") || de->d_name[0] == '.')
            continue;
        bool seen = false;
        for (size_t i = 0; i < *count; i++)
            if (!strcmp(entries[i].id, de->d_name))
                seen = true;
        if (seen)
            continue;
        autostart_entry *entry = &entries[(*count)++];
        memset(entry, 0, sizeof *entry);
        snprintf(entry->id, sizeof entry->id, "%.120s", de->d_name);
        entry->user = user;
        char path[PATH_MAX];
        snprintf(path, sizeof path, "%.3900s/%.120s", dir,
                 de->d_name);
        parse_entry(path, entry);
    }
    closedir(d);
}

static int entry_cmp(const void *a, const void *b)
{
    return strcasecmp(((const autostart_entry *)a)->name,
                      ((const autostart_entry *)b)->name);
}

size_t autostart_scan(autostart_entry *entries, size_t cap)
{
    size_t count = 0;
    char dir[PATH_MAX];
    if (user_dir(dir, sizeof dir))
        scan_dir(dir, true, entries, cap, &count);
    const char *system = getenv("AURORA_AUTOSTART_SYSTEM_DIR");
    scan_dir(system && system[0] ? system : "/etc/xdg/autostart",
             false, entries, cap, &count);
    qsort(entries, count, sizeof *entries, entry_cmp);
    return count;
}

bool autostart_set_enabled(const char *id, bool enabled)
{
    if (!id || strchr(id, '/') || id[0] == '.')
        return false;
    char dir[PATH_MAX];
    if (!user_dir(dir, sizeof dir))
        return false;
    char copy[PATH_MAX];
    snprintf(copy, sizeof copy, "%s", dir);
    for (char *c = copy + 1; *c; c++)
        if (*c == '/') {
            *c = '\0';
            mkdir(copy, 0700);
            *c = '/';
        }
    mkdir(dir, 0700);
    char path[PATH_MAX];
    snprintf(path, sizeof path, "%.3900s/%.120s", dir, id);
    /* Preserve existing user file contents when present. */
    char content[8192] = "";
    FILE *f = fopen(path, "r");
    if (f) {
        size_t n = fread(content, 1, sizeof content - 1, f);
        content[n] = '\0';
        fclose(f);
    }
    char tmp[PATH_MAX];
    snprintf(tmp, sizeof tmp, "%.3900s.tmp%ld", path,
             (long)getpid());
    f = fopen(tmp, "w");
    if (!f)
        return false;
    if (content[0]) {
        /* Rewrite Hidden= line, or append it. */
        char *hidden = strstr(content, "\nHidden=");
        if (hidden) {
            char *eol = strchr(hidden + 1, '\n');
            fwrite(content, 1, (size_t)(hidden + 1 - content), f);
            fprintf(f, "Hidden=%s\n", enabled ? "false" : "true");
            if (eol)
                fputs(eol + 1, f);
        } else {
            fputs(content, f);
            fprintf(f, "Hidden=%s\n", enabled ? "false" : "true");
        }
    } else {
        fprintf(f,
                "[Desktop Entry]\nType=Application\nName=%.100s\n"
                "Hidden=%s\n",
                id, enabled ? "false" : "true");
    }
    bool ok = fclose(f) == 0 && rename(tmp, path) == 0;
    if (!ok)
        unlink(tmp);
    return ok;
}
