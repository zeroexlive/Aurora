#define _GNU_SOURCE
#include "fileops.h"

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define MAX_DEPTH 32
#define MAX_ENTRIES 100000

typedef struct {
    fileops_progress progress;
    void *data;
    size_t done;
} context;

static bool copy_file(const char *source, const char *destination,
                      mode_t mode)
{
    int in = open(source, O_RDONLY | O_CLOEXEC | O_NOFOLLOW);
    if (in < 0)
        return false;
    int out = open(destination,
                   O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, mode);
    if (out < 0) {
        close(in);
        return false;
    }
    char buffer[65536];
    bool ok = true;
    for (;;) {
        ssize_t count = read(in, buffer, sizeof buffer);
        if (count < 0) {
            if (errno == EINTR)
                continue;
            ok = false;
            break;
        }
        if (count == 0)
            break;
        ssize_t written = 0;
        while (written < count) {
            ssize_t step = write(out, buffer + written,
                                 (size_t)(count - written));
            if (step < 0) {
                if (errno == EINTR)
                    continue;
                ok = false;
                break;
            }
            written += step;
        }
        if (!ok)
            break;
    }
    if (close(out) != 0)
        ok = false;
    close(in);
    if (!ok)
        unlink(destination);
    return ok;
}

static bool join(char *out, const char *base, const char *name)
{
    int count = snprintf(out, PATH_MAX, "%s/%s", base, name);
    return count > 0 && count < PATH_MAX;
}

static bool copy_tree(const char *source, const char *destination,
                      int depth, context *ctx)
{
    if (depth > MAX_DEPTH || ctx->done >= MAX_ENTRIES) {
        errno = ELOOP;
        return false;
    }
    struct stat st;
    if (lstat(source, &st) != 0)
        return false;
    bool ok;
    if (S_ISLNK(st.st_mode)) {
        char target[PATH_MAX];
        ssize_t count = readlink(source, target, sizeof target - 1);
        if (count < 0)
            return false;
        target[count] = '\0';
        ok = symlink(target, destination) == 0;
    } else if (S_ISDIR(st.st_mode)) {
        if (mkdir(destination, st.st_mode & 0777) != 0)
            return false;
        DIR *dir = opendir(source);
        if (!dir)
            return false;
        ok = true;
        struct dirent *entry;
        while (ok && (entry = readdir(dir)) != NULL) {
            if (!strcmp(entry->d_name, ".") ||
                !strcmp(entry->d_name, ".."))
                continue;
            char child_source[PATH_MAX], child_destination[PATH_MAX];
            if (!join(child_source, source, entry->d_name) ||
                !join(child_destination, destination, entry->d_name))
                ok = false;
            else
                ok = copy_tree(child_source, child_destination,
                               depth + 1, ctx);
        }
        closedir(dir);
    } else if (S_ISREG(st.st_mode)) {
        ok = copy_file(source, destination, st.st_mode & 0777);
    } else {
        errno = EINVAL;
        return false;
    }
    if (ok) {
        ctx->done++;
        if (ctx->progress)
            ctx->progress(destination, ctx->done, ctx->data);
    }
    return ok;
}

bool fileops_copy(const char *source, const char *destination,
                  fileops_progress progress, void *data)
{
    struct stat st;
    if (lstat(destination, &st) == 0) {
        errno = EEXIST;
        return false;
    }
    context ctx = {.progress = progress, .data = data};
    return copy_tree(source, destination, 0, &ctx);
}

static bool remove_tree(const char *path, int depth)
{
    if (depth > MAX_DEPTH)
        return false;
    struct stat st;
    if (lstat(path, &st) != 0)
        return false;
    if (!S_ISDIR(st.st_mode))
        return unlink(path) == 0;
    DIR *dir = opendir(path);
    if (!dir)
        return false;
    bool ok = true;
    struct dirent *entry;
    while (ok && (entry = readdir(dir)) != NULL) {
        if (!strcmp(entry->d_name, ".") ||
            !strcmp(entry->d_name, ".."))
            continue;
        char child[PATH_MAX];
        ok = join(child, path, entry->d_name) &&
             remove_tree(child, depth + 1);
    }
    closedir(dir);
    return ok && rmdir(path) == 0;
}

bool fileops_move(const char *source, const char *destination,
                  fileops_progress progress, void *data)
{
    struct stat st;
    if (lstat(destination, &st) == 0) {
        errno = EEXIST;
        return false;
    }
    if (rename(source, destination) == 0)
        return true;
    if (errno != EXDEV)
        return false;
    if (!fileops_copy(source, destination, progress, data))
        return false;
    return remove_tree(source, 0);
}
