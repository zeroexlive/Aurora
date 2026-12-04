#define _POSIX_C_SOURCE 200809L
#include "trash.h"
#include "fileops.h"

#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

static bool trash_root(char *out, size_t size)
{
    const char *data = getenv("XDG_DATA_HOME");
    const char *home = getenv("HOME");
    int written;
    if (data && data[0] == '/')
        written = snprintf(out, size, "%s/Trash", data);
    else if (home && home[0] == '/')
        written = snprintf(out, size, "%s/.local/share/Trash", home);
    else
        return false;
    return written > 0 && (size_t)written < size;
}

static bool ensure_dirs(void)
{
    char root[PATH_MAX], sub[PATH_MAX];
    if (!trash_root(root, sizeof root))
        return false;
    /* Create parents best-effort, then Trash/files and Trash/info. */
    char copy[PATH_MAX];
    snprintf(copy, sizeof copy, "%s", root);
    for (char *c = copy + 1; *c; c++)
        if (*c == '/') {
            *c = '\0';
            mkdir(copy, 0700);
            *c = '/';
        }
    if (mkdir(root, 0700) && errno != EEXIST)
        return false;
    snprintf(sub, sizeof sub, "%.4000s/files", root);
    if (mkdir(sub, 0700) && errno != EEXIST)
        return false;
    snprintf(sub, sizeof sub, "%.4000s/info", root);
    if (mkdir(sub, 0700) && errno != EEXIST)
        return false;
    return true;
}

bool trash_files_dir(char *out, size_t size, bool create)
{
    char root[PATH_MAX];
    if (!trash_root(root, sizeof root))
        return false;
    if (create && !ensure_dirs())
        return false;
    int written = snprintf(out, size, "%s/files", root);
    return written > 0 && (size_t)written < size;
}

static void percent_encode(const char *in, char *out, size_t size)
{
    size_t used = 0;
    for (const unsigned char *c = (const unsigned char *)in; *c;
         c++) {
        bool safe = isalnum(*c) || *c == '/' || *c == '.' ||
                    *c == '-' || *c == '_' || *c == '~';
        int written = safe
                          ? snprintf(out + used, size - used, "%c",
                                     *c)
                          : snprintf(out + used, size - used,
                                     "%%%02X", *c);
        if (written < 0 || used + (size_t)written >= size)
            break;
        used += (size_t)written;
    }
    out[used < size ? used : size - 1] = '\0';
}

static bool percent_decode(const char *in, char *out, size_t size)
{
    size_t used = 0;
    for (const char *c = in; *c; c++) {
        char ch = *c;
        if (ch == '%') {
            if (!isxdigit((unsigned char)c[1]) ||
                !isxdigit((unsigned char)c[2]))
                return false;
            char hex[3] = {c[1], c[2], '\0'};
            ch = (char)strtol(hex, NULL, 16);
            c += 2;
        }
        if (used + 1 >= size)
            return false;
        out[used++] = ch;
    }
    out[used] = '\0';
    return used > 0;
}

bool trash_put(const char *path)
{
    if (!path || path[0] != '/' || !strcmp(path, "/"))
        return false;
    struct stat st;
    if (lstat(path, &st))
        return false;
    if (!ensure_dirs())
        return false;
    char root[PATH_MAX];
    trash_root(root, sizeof root);
    const char *base = strrchr(path, '/') + 1;
    if (!*base)
        return false;
    char dest[PATH_MAX], info[PATH_MAX];
    for (int attempt = 0; attempt < 1000; attempt++) {
        char name[NAME_MAX];
        if (attempt == 0)
            snprintf(name, sizeof name, "%s", base);
        else
            snprintf(name, sizeof name, "%s.%d", base, attempt);
        snprintf(dest, sizeof dest, "%.3800s/files/%.200s", root, name);
        snprintf(info, sizeof info, "%.3800s/info/%.200s.trashinfo", root,
                 name);
        struct stat existing;
        if (lstat(dest, &existing) || lstat(info, &existing))
            break;
        if (attempt == 999)
            return false;
    }
    /* Metadata first so a crash never leaves an orphan file. */
    char encoded[PATH_MAX * 3];
    percent_encode(path, encoded, sizeof encoded);
    char date[32];
    time_t now = time(NULL);
    struct tm tm;
    localtime_r(&now, &tm);
    strftime(date, sizeof date, "%Y-%m-%dT%H:%M:%S", &tm);
    FILE *f = fopen(info, "wx");
    if (!f)
        return false;
    fprintf(f, "[Trash Info]\nPath=%s\nDeletionDate=%s\n", encoded,
            date);
    if (fclose(f)) {
        unlink(info);
        return false;
    }
    if (!fileops_move(path, dest, NULL, NULL)) {
        unlink(info);
        return false;
    }
    return true;
}

bool trash_restore(const char *name)
{
    if (!name || !*name || strchr(name, '/') ||
        !strcmp(name, ".") || !strcmp(name, ".."))
        return false;
    char root[PATH_MAX], info[PATH_MAX], source[PATH_MAX];
    if (!trash_root(root, sizeof root))
        return false;
    snprintf(info, sizeof info, "%.3800s/info/%.200s.trashinfo", root, name);
    snprintf(source, sizeof source, "%.3800s/files/%.200s", root, name);
    FILE *f = fopen(info, "r");
    if (!f)
        return false;
    char line[PATH_MAX * 3], encoded[PATH_MAX * 3] = "";
    while (fgets(line, sizeof line, f))
        if (!strncmp(line, "Path=", 5))
            snprintf(encoded, sizeof encoded, "%s", line + 5);
    fclose(f);
    encoded[strcspn(encoded, "\r\n")] = '\0';
    char original[PATH_MAX];
    if (!percent_decode(encoded, original, sizeof original) ||
        original[0] != '/')
        return false;
    struct stat st;
    if (!lstat(original, &st)) {
        errno = EEXIST;
        return false;
    }
    if (!fileops_move(source, original, NULL, NULL))
        return false;
    unlink(info);
    return true;
}

static bool remove_tree(const char *path, int depth, int *budget)
{
    if (depth > 32 || (*budget)-- <= 0)
        return false;
    struct stat st;
    if (lstat(path, &st))
        return false;
    if (!S_ISDIR(st.st_mode))
        return unlink(path) == 0;
    DIR *dir = opendir(path);
    if (!dir)
        return false;
    bool ok = true;
    struct dirent *entry;
    while ((entry = readdir(dir)) != NULL) {
        if (!strcmp(entry->d_name, ".") ||
            !strcmp(entry->d_name, ".."))
            continue;
        char child[PATH_MAX];
        if (snprintf(child, sizeof child, "%s/%s", path,
                     entry->d_name) >= (int)sizeof child ||
            !remove_tree(child, depth + 1, budget))
            ok = false;
    }
    closedir(dir);
    return rmdir(path) == 0 && ok;
}

int trash_empty(void)
{
    char root[PATH_MAX];
    if (!trash_root(root, sizeof root))
        return -1;
    int removed = 0;
    const char *subs[] = {"files", "info"};
    for (int s = 0; s < 2; s++) {
        char dir_path[PATH_MAX];
        snprintf(dir_path, sizeof dir_path, "%.4000s/%s", root, subs[s]);
        DIR *dir = opendir(dir_path);
        if (!dir)
            continue;
        struct dirent *entry;
        while ((entry = readdir(dir)) != NULL) {
            if (!strcmp(entry->d_name, ".") ||
                !strcmp(entry->d_name, ".."))
                continue;
            char child[PATH_MAX];
            snprintf(child, sizeof child, "%.3800s/%.200s", dir_path,
                     entry->d_name);
            int budget = 100000;
            if (remove_tree(child, 0, &budget) && s == 0)
                removed++;
        }
        closedir(dir);
    }
    return removed;
}
