#define _POSIX_C_SOURCE 200809L
#include "session_state.h"

#include <ctype.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static bool state_path(char *out, size_t size, bool create_dir)
{
    const char *config = getenv("XDG_CONFIG_HOME");
    const char *home = getenv("HOME");
    char dir[PATH_MAX];
    int written;
    if (config && config[0] == '/')
        written = snprintf(dir, sizeof dir, "%s/aurora-native",
                           config);
    else if (home && home[0] == '/')
        written = snprintf(dir, sizeof dir,
                           "%s/.config/aurora-native", home);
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
    written = snprintf(out, size, "%.4000s/session-windows", dir);
    return written > 0 && (size_t)written < size;
}

static bool valid_class(const char *name)
{
    if (!name || !*name || strlen(name) >= 128)
        return false;
    for (const char *c = name; *c; c++)
        if (!isalnum((unsigned char)*c) && *c != '.' && *c != '-' &&
            *c != '_')
            return false;
    return true;
}

bool session_state_save(const session_window *windows, size_t count)
{
    if (count > SESSION_STATE_MAX)
        count = SESSION_STATE_MAX;
    char path[PATH_MAX];
    if (!state_path(path, sizeof path, true))
        return false;
    char tmp[PATH_MAX];
    snprintf(tmp, sizeof tmp, "%.4000s.tmp%ld", path,
             (long)getpid());
    int fd = open(tmp, O_WRONLY | O_CREAT | O_TRUNC, 0600);
    if (fd < 0)
        return false;
    FILE *f = fdopen(fd, "w");
    if (!f) {
        close(fd);
        unlink(tmp);
        return false;
    }
    for (size_t i = 0; i < count; i++)
        if (valid_class(windows[i].wm_class))
            fprintf(f, "%d\t%s\n",
                    windows[i].workspace < 0 ? 0
                                             : windows[i].workspace,
                    windows[i].wm_class);
    bool ok = fclose(f) == 0 && rename(tmp, path) == 0;
    if (!ok)
        unlink(tmp);
    return ok;
}

size_t session_state_load(session_window *windows, size_t cap)
{
    char path[PATH_MAX];
    if (!state_path(path, sizeof path, false))
        return 0;
    FILE *f = fopen(path, "r");
    if (!f)
        return 0;
    size_t count = 0;
    char line[256];
    while (count < cap && fgets(line, sizeof line, f)) {
        int workspace;
        char name[128];
        if (sscanf(line, "%d\t%127s", &workspace, name) == 2 &&
            valid_class(name)) {
            windows[count].workspace = workspace;
            snprintf(windows[count].wm_class, 128, "%s", name);
            count++;
        }
    }
    fclose(f);
    return count;
}
