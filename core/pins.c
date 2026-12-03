#include "pins.h"

#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

bool pins_valid_id(const char *id)
{
    if (!id)
        return false;
    size_t len = strlen(id);
    if (len < 9 || len > 255)
        return false;
    if (strcmp(id + len - 8, ".desktop"))
        return false;
    for (size_t i = 0; i < len; i++) {
        char c = id[i];
        bool ok = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                  (c >= '0' && c <= '9') || c == '.' || c == '_' ||
                  c == '-';
        if (!ok)
            return false;
    }
    return true;
}

static int config_directory(void)
{
    const char *base = getenv("XDG_CONFIG_HOME");
    const char *home = getenv("HOME");
    char path[PATH_MAX];
    if (!base || base[0] != '/') {
        if (!home || home[0] != '/')
            return -1;
        int n = snprintf(path, sizeof path, "%s/.config", home);
        if (n < 0 || (size_t)n >= sizeof path)
            return -1;
        base = path;
    }
    if (mkdir(base, 0700) && errno != EEXIST)
        return -1;
    int parent = open(base, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (parent < 0)
        return -1;
    if (mkdirat(parent, "aurora-native", 0700) && errno != EEXIST) {
        close(parent);
        return -1;
    }
    int fd = openat(parent, "aurora-native",
                    O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
    close(parent);
    if (fd < 0)
        return -1;
    struct stat st;
    if (fstat(fd, &st) || st.st_uid != getuid() || (st.st_mode & 077)) {
        close(fd);
        return -1;
    }
    return fd;
}

void pins_free(pin_list *pins)
{
    for (size_t i = 0; i < pins->count; i++)
        free(pins->ids[i]);
    free(pins->ids);
    *pins = (pin_list){0};
}

bool pins_contains(const pin_list *pins, const char *id)
{
    for (size_t i = 0; i < pins->count; i++)
        if (!strcmp(pins->ids[i], id))
            return true;
    return false;
}

static bool pins_append(pin_list *pins, const char *id)
{
    if (pins->count >= PINS_MAX || pins_contains(pins, id))
        return pins_contains(pins, id);
    char **next = realloc(pins->ids, (pins->count + 1) * sizeof *next);
    if (!next)
        return false;
    pins->ids = next;
    pins->ids[pins->count] = strdup(id);
    if (!pins->ids[pins->count])
        return false;
    pins->count++;
    return true;
}

bool pins_load(pin_list *pins)
{
    pins_free(pins);
    int dir = config_directory();
    if (dir < 0)
        return false;
    int fd = openat(dir, "pins",
                    O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC);
    close(dir);
    if (fd < 0)
        return errno == ENOENT;
    struct stat st;
    bool ok = !fstat(fd, &st) && S_ISREG(st.st_mode) &&
              st.st_uid == getuid() && !(st.st_mode & 077) &&
              st.st_size <= 65536;
    char buffer[65537];
    ssize_t total = 0;
    if (ok) {
        ssize_t n;
        while (total < (ssize_t)sizeof buffer - 1 &&
               (n = read(fd, buffer + total,
                         sizeof buffer - 1 - (size_t)total)) > 0)
            total += n;
        ok = total >= 0;
    }
    close(fd);
    if (!ok)
        return false;
    buffer[total] = '\0';
    char *save = NULL;
    for (char *line = strtok_r(buffer, "\n", &save); line;
         line = strtok_r(NULL, "\n", &save)) {
        size_t len = strlen(line);
        if (len && line[len - 1] == '\r')
            line[--len] = '\0';
        if (pins_valid_id(line))
            pins_append(pins, line);
    }
    return true;
}

bool pins_save(const pin_list *pins)
{
    int dir = config_directory();
    if (dir < 0)
        return false;
    char tmp[64];
    int fd = -1;
    for (unsigned i = 0; i < 100; i++) {
        snprintf(tmp, sizeof tmp, ".pins-%ld-%u", (long)getpid(), i);
        fd = openat(dir, tmp, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC,
                    0600);
        if (fd >= 0 || errno != EEXIST)
            break;
    }
    if (fd < 0) {
        close(dir);
        return false;
    }
    bool ok = true;
    for (size_t i = 0; ok && i < pins->count; i++) {
        size_t len = strlen(pins->ids[i]);
        ok = write(fd, pins->ids[i], len) == (ssize_t)len &&
             write(fd, "\n", 1) == 1;
    }
    if (ok)
        ok = fsync(fd) == 0;
    if (close(fd))
        ok = false;
    if (ok)
        ok = renameat(dir, tmp, dir, "pins") == 0;
    if (!ok)
        unlinkat(dir, tmp, 0);
    close(dir);
    return ok;
}

bool pins_set(pin_list *pins, const char *id, bool pinned)
{
    if (!pins_valid_id(id))
        return false;
    if (pinned) {
        if (!pins_append(pins, id))
            return false;
    } else {
        for (size_t i = 0; i < pins->count; i++) {
            if (!strcmp(pins->ids[i], id)) {
                free(pins->ids[i]);
                memmove(pins->ids + i, pins->ids + i + 1,
                        (pins->count - i - 1) * sizeof *pins->ids);
                pins->count--;
                break;
            }
        }
    }
    return pins_save(pins);
}

bool pins_toggle(pin_list *pins, const char *id, bool *now_pinned)
{
    bool pinned = !pins_contains(pins, id);
    if (!pins_set(pins, id, pinned))
        return false;
    if (now_pinned)
        *now_pinned = pinned;
    return true;
}
