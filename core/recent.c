#define _POSIX_C_SOURCE 200809L
#include "recent.h"

#include <ctype.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int hex(char c)
{
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    if (c >= 'A' && c <= 'F')
        return c - 'A' + 10;
    return -1;
}

static bool decode_uri(const char *uri, char *out, size_t size)
{
    if (strncmp(uri, "file://", 7))
        return false;
    const char *path = uri + 7;
    if (path[0] != '/') {
        /* file://host/path: only localhost accepted */
        if (strncmp(path, "localhost/", 10))
            return false;
        path += 9;
    }
    size_t o = 0;
    for (size_t i = 0; path[i] && o + 1 < size; i++) {
        if (path[i] == '%' && hex(path[i + 1]) >= 0 &&
            hex(path[i + 2]) >= 0) {
            out[o++] = (char)(hex(path[i + 1]) * 16 +
                              hex(path[i + 2]));
            i += 2;
        } else if (path[i] == '&' &&
                   !strncmp(path + i, "&amp;", 5)) {
            out[o++] = '&';
            i += 4;
        } else {
            out[o++] = path[i];
        }
    }
    out[o] = '\0';
    return o > 1;
}

size_t recent_scan(char paths[][1024], size_t cap)
{
    const char *data = getenv("XDG_DATA_HOME");
    const char *home = getenv("HOME");
    char file[PATH_MAX];
    int written;
    if (data && data[0] == '/')
        written = snprintf(file, sizeof file,
                           "%s/recently-used.xbel", data);
    else if (home && home[0] == '/')
        written = snprintf(file, sizeof file,
                           "%s/.local/share/recently-used.xbel",
                           home);
    else
        return 0;
    if (written < 0 || (size_t)written >= sizeof file)
        return 0;
    FILE *f = fopen(file, "r");
    if (!f)
        return 0;
    static char all[RECENT_MAX][1024];
    size_t count = 0;
    char line[2048];
    while (fgets(line, sizeof line, f)) {
        char *href = strstr(line, "href=\"");
        if (!href)
            continue;
        href += 6;
        char *end = strchr(href, '"');
        if (!end)
            continue;
        *end = '\0';
        char decoded[1024];
        if (!decode_uri(href, decoded, sizeof decoded))
            continue;
        if (count == RECENT_MAX) {
            memmove(all[0], all[1],
                    (RECENT_MAX - 1) * sizeof all[0]);
            count--;
        }
        snprintf(all[count++], 1024, "%s", decoded);
    }
    fclose(f);
    size_t out_count = count < cap ? count : cap;
    for (size_t i = 0; i < out_count; i++)
        snprintf(paths[i], 1024, "%s", all[count - 1 - i]);
    return out_count;
}
