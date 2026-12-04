#define _POSIX_C_SOURCE 200809L
#include "run_command.h"

#include <ctype.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

int run_command_parse(const char *command, char *storage,
                      size_t storage_size,
                      char *argv[RUN_COMMAND_MAX_ARGS + 1])
{
    if (!command || !storage || storage_size < 2)
        return -1;
    size_t used = 0;
    int argc = 0;
    const char *c = command;
    while (*c) {
        while (*c && isspace((unsigned char)*c))
            c++;
        if (!*c)
            break;
        if (argc >= RUN_COMMAND_MAX_ARGS)
            return -1;
        argv[argc] = storage + used;
        bool any = false;
        while (*c && !isspace((unsigned char)*c)) {
            char ch;
            if (*c == '\'' || *c == '"') {
                char quote = *c++;
                while (*c && *c != quote) {
                    if (quote == '"' && *c == '\\' && c[1])
                        c++;
                    if (used + 1 >= storage_size)
                        return -1;
                    storage[used++] = *c++;
                    any = true;
                }
                if (*c != quote)
                    return -1;
                c++;
            } else if (*c == '\\' && c[1]) {
                c++;
                ch = *c++;
                if (used + 1 >= storage_size)
                    return -1;
                storage[used++] = ch;
                any = true;
            } else {
                if (used + 1 >= storage_size)
                    return -1;
                storage[used++] = *c++;
                any = true;
            }
        }
        if (!any && argc == 0)
            return -1;
        if (used + 1 >= storage_size)
            return -1;
        storage[used++] = '\0';
        argc++;
    }
    argv[argc] = NULL;
    return argc;
}

bool run_command_exec(const char *command)
{
    char storage[1024];
    char *argv[RUN_COMMAND_MAX_ARGS + 1];
    if (run_command_parse(command, storage, sizeof storage, argv) <
        1)
        return false;
    pid_t pid = fork();
    if (pid < 0)
        return false;
    if (!pid) {
        setsid();
        int devnull = open("/dev/null", O_RDWR);
        if (devnull >= 0) {
            dup2(devnull, STDIN_FILENO);
            dup2(devnull, STDOUT_FILENO);
            dup2(devnull, STDERR_FILENO);
        }
        execvp(argv[0], argv);
        _exit(127);
    }
    return true;
}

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
    written = snprintf(out, size, "%.4000s/run-history", dir);
    return written > 0 && (size_t)written < size;
}

size_t run_command_history_load(char lines[][256], size_t cap)
{
    char path[PATH_MAX];
    if (!history_path(path, sizeof path, false))
        return 0;
    FILE *f = fopen(path, "r");
    if (!f)
        return 0;
    char all[RUN_COMMAND_HISTORY_MAX][256];
    size_t count = 0;
    char line[256];
    while (fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = '\0';
        if (!line[0])
            continue;
        if (count == RUN_COMMAND_HISTORY_MAX) {
            memmove(all[0], all[1],
                    (RUN_COMMAND_HISTORY_MAX - 1) * sizeof all[0]);
            count--;
        }
        snprintf(all[count++], 256, "%s", line);
    }
    fclose(f);
    size_t out_count = count < cap ? count : cap;
    for (size_t i = 0; i < out_count; i++)
        snprintf(lines[i], 256, "%s", all[count - 1 - i]);
    return out_count;
}

bool run_command_history_add(const char *command)
{
    if (!command || !*command || strlen(command) >= 256 ||
        strchr(command, '\n'))
        return false;
    char lines[RUN_COMMAND_HISTORY_MAX][256];
    size_t count = run_command_history_load(lines, sizeof lines /
                                                       sizeof *lines);
    char path[PATH_MAX];
    if (!history_path(path, sizeof path, true))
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
    /* Oldest first, skipping duplicates of the new entry. */
    size_t kept = 0;
    for (size_t i = count; i-- > 0;)
        if (strcmp(lines[i], command))
            kept++;
    size_t skip = kept + 1 > RUN_COMMAND_HISTORY_MAX
                      ? kept + 1 - RUN_COMMAND_HISTORY_MAX
                      : 0;
    for (size_t i = count; i-- > 0;) {
        if (!strcmp(lines[i], command))
            continue;
        if (skip) {
            skip--;
            continue;
        }
        fprintf(f, "%s\n", lines[i]);
    }
    fprintf(f, "%s\n", command);
    bool ok = fclose(f) == 0 && rename(tmp, path) == 0;
    if (!ok)
        unlink(tmp);
    return ok;
}
