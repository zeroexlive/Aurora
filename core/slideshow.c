#define _POSIX_C_SOURCE 200809L
#include "slideshow.h"

#include <dirent.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

static bool image_name(const char *name)
{
    const char *dot = strrchr(name, '.');
    return dot && (!strcasecmp(dot, ".png") ||
                   !strcasecmp(dot, ".jpg") ||
                   !strcasecmp(dot, ".jpeg"));
}

static int path_cmp(const void *a, const void *b)
{
    return strcmp((const char *)a, (const char *)b);
}

size_t slideshow_scan(char paths[][1024], size_t cap)
{
    const char *data = getenv("XDG_DATA_HOME");
    const char *home = getenv("HOME");
    char dir[PATH_MAX];
    int written;
    if (data && data[0] == '/')
        written = snprintf(dir, sizeof dir,
                           "%s/backgrounds/aurora", data);
    else if (home && home[0] == '/')
        written = snprintf(dir, sizeof dir,
                           "%s/.local/share/backgrounds/aurora",
                           home);
    else
        return 0;
    if (written < 0 || (size_t)written >= sizeof dir)
        return 0;
    DIR *d = opendir(dir);
    if (!d)
        return 0;
    size_t count = 0;
    struct dirent *entry;
    while ((entry = readdir(d)) && count < cap) {
        if (entry->d_name[0] == '.' || !image_name(entry->d_name))
            continue;
        written = snprintf(paths[count], 1024, "%.900s/%.100s", dir,
                           entry->d_name);
        if (written > 0 && written < 1024)
            count++;
    }
    closedir(d);
    qsort(paths, count, sizeof paths[0], path_cmp);
    return count;
}

int slideshow_next(const char *current, char *out, size_t size)
{
    static char paths[SLIDESHOW_MAX][1024];
    size_t count = slideshow_scan(paths, SLIDESHOW_MAX);
    if (count < 2)
        return -1;
    size_t index = 0;
    if (current) {
        for (size_t i = 0; i < count; i++)
            if (!strcmp(paths[i], current)) {
                index = (i + 1) % count;
                break;
            }
    }
    snprintf(out, size, "%s", paths[index]);
    return (int)index;
}
