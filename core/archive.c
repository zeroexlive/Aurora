#define _POSIX_C_SOURCE 200809L
#include "archive.h"

#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

static bool has_suffix(const char *name, const char *suffix)
{
    size_t n = strlen(name), m = strlen(suffix);
    return n > m && !strcasecmp(name + n - m, suffix);
}

bool archive_is_archive(const char *name)
{
    return name && (has_suffix(name, ".tar") ||
                    has_suffix(name, ".tar.gz") ||
                    has_suffix(name, ".tgz") ||
                    has_suffix(name, ".tar.xz") ||
                    has_suffix(name, ".tar.bz2") ||
                    has_suffix(name, ".zip"));
}

static bool is_zip(const char *name)
{
    return has_suffix(name, ".zip");
}

/* Run argv, optionally capturing stdout into a malloc'd buffer. */
static bool run_capture(char *const argv[], char **capture)
{
    int pipefd[2] = {-1, -1};
    if (capture && pipe(pipefd))
        return false;
    pid_t pid = fork();
    if (pid < 0) {
        if (capture) {
            close(pipefd[0]);
            close(pipefd[1]);
        }
        return false;
    }
    if (!pid) {
        if (capture) {
            dup2(pipefd[1], STDOUT_FILENO);
            close(pipefd[0]);
            close(pipefd[1]);
        }
        int devnull = open("/dev/null", O_WRONLY);
        if (devnull >= 0)
            dup2(devnull, STDERR_FILENO);
        execvp(argv[0], argv);
        _exit(127);
    }
    char *buf = NULL;
    if (capture) {
        close(pipefd[1]);
        size_t used = 0, cap = 65536;
        buf = malloc(cap);
        if (!buf) {
            close(pipefd[0]);
            kill(pid, SIGKILL);
        } else {
            ssize_t n;
            while ((n = read(pipefd[0], buf + used,
                             cap - used - 1)) > 0) {
                used += (size_t)n;
                if (cap - used < 4096) {
                    if (cap > 16 * 1024 * 1024)
                        break;
                    cap *= 2;
                    char *grown = realloc(buf, cap);
                    if (!grown) {
                        free(buf);
                        buf = NULL;
                        break;
                    }
                    buf = grown;
                }
            }
            if (buf)
                buf[used] = '\0';
            close(pipefd[0]);
        }
    }
    int status = 0;
    while (waitpid(pid, &status, 0) < 0)
        if (errno != EINTR)
            break;
    bool ok = WIFEXITED(status) && WEXITSTATUS(status) == 0;
    if (capture) {
        if (!ok || !buf) {
            free(buf);
            return false;
        }
        *capture = buf;
    }
    return ok;
}

static bool safe_entry(const char *name)
{
    if (!*name || name[0] == '/')
        return false;
    const char *part = name;
    while (*part) {
        const char *slash = strchr(part, '/');
        size_t len = slash ? (size_t)(slash - part) : strlen(part);
        if (len == 2 && !strncmp(part, "..", 2))
            return false;
        if (!slash)
            break;
        part = slash + 1;
    }
    return true;
}

static bool validate_tar(const char *path)
{
    char *listing = NULL;
    char *argv[] = {"tar", "-tvf", (char *)path, NULL};
    if (!run_capture(argv, &listing))
        return false;
    bool ok = true;
    char *save = NULL;
    for (char *line = strtok_r(listing, "\n", &save); line && ok;
         line = strtok_r(NULL, "\n", &save)) {
        /* Type char first; only regular files and directories. */
        if (line[0] != '-' && line[0] != 'd')
            ok = false;
        /* Name is the last field; spaces in names make this
         * approximate, so also scan for traversal markers. */
        if (strstr(line, " ../") || strstr(line, " /") ||
            strstr(line, " -> ") || strstr(line, " link to "))
            ok = false;
    }
    free(listing);
    if (!ok)
        return false;
    char *names = NULL;
    char *argv2[] = {"tar", "-tf", (char *)path, NULL};
    if (!run_capture(argv2, &names))
        return false;
    save = NULL;
    for (char *line = strtok_r(names, "\n", &save); line && ok;
         line = strtok_r(NULL, "\n", &save))
        if (!safe_entry(line))
            ok = false;
    free(names);
    return ok;
}

static bool validate_zip(const char *path)
{
    char *names = NULL;
    char *argv[] = {"unzip", "-Z1", (char *)path, NULL};
    if (!run_capture(argv, &names))
        return false;
    bool ok = true;
    char *save = NULL;
    for (char *line = strtok_r(names, "\n", &save); line && ok;
         line = strtok_r(NULL, "\n", &save))
        if (!safe_entry(line))
            ok = false;
    free(names);
    if (!ok)
        return false;
    /* zipinfo mode column: refuse symlink entries. */
    char *listing = NULL;
    char *argv2[] = {"zipinfo", (char *)path, NULL};
    if (!run_capture(argv2, &listing))
        return false;
    save = NULL;
    for (char *line = strtok_r(listing, "\n", &save); line && ok;
         line = strtok_r(NULL, "\n", &save))
        if (line[0] == 'l' && line[1] == 'r')
            ok = false;
    free(listing);
    return ok;
}

bool archive_extract(const char *archive_path, const char *dest)
{
    if (!archive_path || !dest || !archive_is_archive(archive_path))
        return false;
    struct stat st;
    if (!lstat(dest, &st)) {
        errno = EEXIST;
        return false;
    }
    bool valid = is_zip(archive_path)
                     ? validate_zip(archive_path)
                     : validate_tar(archive_path);
    if (!valid)
        return false;
    if (mkdir(dest, 0755))
        return false;
    bool ok;
    if (is_zip(archive_path)) {
        char *argv[] = {"unzip", "-q", "-o", (char *)archive_path,
                        "-d", (char *)dest, NULL};
        ok = run_capture(argv, NULL);
    } else {
        char *argv[] = {"tar", "-xf", (char *)archive_path, "-C",
                        (char *)dest, "--no-same-owner",
                        "--no-same-permissions", NULL};
        ok = run_capture(argv, NULL);
    }
    if (!ok)
        rmdir(dest);
    return ok;
}

bool archive_compress(const char *dir, const char *const *names,
                      size_t count, const char *dest)
{
    if (!dir || !names || !count || count > 64 || !dest)
        return false;
    for (size_t i = 0; i < count; i++)
        if (!names[i] || !*names[i] || strchr(names[i], '/') ||
            !strcmp(names[i], ".") || !strcmp(names[i], ".."))
            return false;
    struct stat st;
    if (!lstat(dest, &st)) {
        errno = EEXIST;
        return false;
    }
    char *argv[72];
    size_t n = 0;
    argv[n++] = "tar";
    argv[n++] = "-czf";
    argv[n++] = (char *)dest;
    argv[n++] = "-C";
    argv[n++] = (char *)dir;
    argv[n++] = "--";
    for (size_t i = 0; i < count; i++)
        argv[n++] = (char *)names[i];
    argv[n] = NULL;
    if (!run_capture(argv, NULL)) {
        unlink(dest);
        return false;
    }
    return true;
}
