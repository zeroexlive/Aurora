#define _POSIX_C_SOURCE 200809L
#include "mimeapps.h"

#include <ctype.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define MAX_FILE (256 * 1024)

bool mimeapps_valid_id(const char *id)
{
    if (!id)
        return false;
    size_t n = strlen(id);
    if (n < 9 || n > 128 || strcmp(id + n - 8, ".desktop"))
        return false;
    for (size_t i = 0; i < n; i++) {
        unsigned char c = (unsigned char)id[i];
        if (!isalnum(c) && c != '.' && c != '-' && c != '_')
            return false;
    }
    return id[0] != '.';
}

static bool config_path(char *out, size_t size)
{
    const char *config = getenv("XDG_CONFIG_HOME");
    const char *home = getenv("HOME");
    int written;
    if (config && config[0] == '/')
        written = snprintf(out, size, "%s/mimeapps.list", config);
    else if (home && home[0] == '/')
        written = snprintf(out, size, "%s/.config/mimeapps.list", home);
    else
        return false;
    return written > 0 && (size_t)written < size;
}

static char *read_file(const char *path)
{
    FILE *f = fopen(path, "r");
    if (!f)
        return NULL;
    char *buf = malloc(MAX_FILE + 1);
    if (!buf) {
        fclose(f);
        return NULL;
    }
    size_t n = fread(buf, 1, MAX_FILE, f);
    bool extra = fgetc(f) != EOF;
    fclose(f);
    if (extra) {
        free(buf);
        return NULL;
    }
    buf[n] = '\0';
    return buf;
}

static void trim(char *s)
{
    char *start = s;
    while (*start && isspace((unsigned char)*start))
        start++;
    if (start != s)
        memmove(s, start, strlen(start) + 1);
    size_t n = strlen(s);
    while (n && isspace((unsigned char)s[n - 1]))
        s[--n] = '\0';
}

bool mimeapps_default(const char *mime, char *out, size_t out_size)
{
    if (!mime || !out || !out_size)
        return false;
    char path[1024];
    if (!config_path(path, sizeof path))
        return false;
    char *content = read_file(path);
    if (!content)
        return false;
    bool in_defaults = false, found = false;
    char *save = NULL;
    for (char *line = strtok_r(content, "\n", &save); line && !found;
         line = strtok_r(NULL, "\n", &save)) {
        char copy[1024];
        snprintf(copy, sizeof copy, "%s", line);
        trim(copy);
        if (copy[0] == '[') {
            in_defaults =
                !strcmp(copy, "[Default Applications]");
            continue;
        }
        if (!in_defaults)
            continue;
        char *eq = strchr(copy, '=');
        if (!eq)
            continue;
        *eq = '\0';
        trim(copy);
        if (strcmp(copy, mime))
            continue;
        char *value = eq + 1;
        char *semi = strchr(value, ';');
        if (semi)
            *semi = '\0';
        trim(value);
        if (mimeapps_valid_id(value) && strlen(value) < out_size) {
            snprintf(out, out_size, "%s", value);
            found = true;
        }
    }
    free(content);
    return found;
}

static bool valid_mime(const char *mime)
{
    if (!mime || strlen(mime) > 128 || !strchr(mime, '/'))
        return false;
    for (const char *c = mime; *c; c++) {
        unsigned char ch = (unsigned char)*c;
        if (!isalnum(ch) && ch != '/' && ch != '-' && ch != '.' &&
            ch != '+' && ch != '_')
            return false;
    }
    return true;
}

bool mimeapps_set(const char *const *mimes, size_t count,
                  const char *desktop_id)
{
    if (!mimes || !count || count > 16 ||
        !mimeapps_valid_id(desktop_id))
        return false;
    for (size_t i = 0; i < count; i++)
        if (!valid_mime(mimes[i]))
            return false;
    char path[1024];
    if (!config_path(path, sizeof path))
        return false;
    char *content = read_file(path);
    /* Rebuild: keep everything except replaced keys inside
     * [Default Applications]; append missing keys at the end of
     * that section (or create the section). */
    size_t cap = (content ? strlen(content) : 0) + count * 192 + 64;
    char *out = malloc(cap);
    if (!out) {
        free(content);
        return false;
    }
    out[0] = '\0';
    size_t used = 0;
    bool written[16] = {false};
    bool in_defaults = false, saw_defaults = false;
    if (content) {
        char *save = NULL;
        for (char *line = strtok_r(content, "\n", &save); line;
             line = strtok_r(NULL, "\n", &save)) {
            char copy[1024];
            snprintf(copy, sizeof copy, "%s", line);
            trim(copy);
            if (copy[0] == '[') {
                if (in_defaults)
                    for (size_t i = 0; i < count; i++)
                        if (!written[i]) {
                            used += (size_t)snprintf(
                                out + used, cap - used, "%s=%s;\n",
                                mimes[i], desktop_id);
                            written[i] = true;
                        }
                in_defaults =
                    !strcmp(copy, "[Default Applications]");
                if (in_defaults)
                    saw_defaults = true;
            } else if (in_defaults) {
                char *eq = strchr(copy, '=');
                bool replaced = false;
                if (eq) {
                    *eq = '\0';
                    trim(copy);
                    for (size_t i = 0; i < count; i++)
                        if (!strcmp(copy, mimes[i]))
                            replaced = true;
                }
                if (replaced)
                    continue;
            }
            used += (size_t)snprintf(out + used, cap - used, "%s\n",
                                     line);
        }
        free(content);
    }
    if (!saw_defaults)
        used += (size_t)snprintf(out + used, cap - used,
                                 "[Default Applications]\n");
    for (size_t i = 0; i < count; i++)
        if (!written[i])
            used += (size_t)snprintf(out + used, cap - used,
                                     "%s=%s;\n", mimes[i],
                                     desktop_id);
    /* Ensure parent directory exists (0700 when created). */
    char dir[1024];
    snprintf(dir, sizeof dir, "%s", path);
    char *slash = strrchr(dir, '/');
    if (slash) {
        *slash = '\0';
        mkdir(dir, 0700);
    }
    char tmp[1088];
    snprintf(tmp, sizeof tmp, "%s.tmp%ld", path, (long)getpid());
    int fd = open(tmp, O_WRONLY | O_CREAT | O_TRUNC, 0600);
    if (fd < 0) {
        free(out);
        return false;
    }
    bool ok = write(fd, out, used) == (ssize_t)used;
    if (close(fd) != 0)
        ok = false;
    if (ok && rename(tmp, path) != 0)
        ok = false;
    if (!ok)
        unlink(tmp);
    free(out);
    return ok;
}
