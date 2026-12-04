#define _POSIX_C_SOURCE 200809L
#include "filesearch.h"

#include <dirent.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

struct search {
    const char *query;
    char (*paths)[1024];
    size_t cap;
    size_t count;
    int budget;
};

static void walk(struct search *s, const char *dir, int depth)
{
    if (depth > 12 || s->count >= s->cap || s->budget <= 0)
        return;
    DIR *d = opendir(dir);
    if (!d)
        return;
    struct dirent *entry;
    while ((entry = readdir(d)) && s->count < s->cap &&
           s->budget-- > 0) {
        if (entry->d_name[0] == '.')
            continue;
        char path[PATH_MAX];
        int written = snprintf(path, sizeof path, "%.3900s/%.200s",
                               dir, entry->d_name);
        if (written < 0 || (size_t)written >= sizeof path)
            continue;
        struct stat st;
        if (lstat(path, &st))
            continue;
        if (strcasestr(entry->d_name, s->query))
            snprintf(s->paths[s->count++], 1024, "%.1000s", path);
        if (S_ISDIR(st.st_mode))
            walk(s, path, depth + 1);
    }
    closedir(d);
}

size_t filesearch(const char *root, const char *query,
                  char paths[][1024], size_t cap)
{
    if (!root || !query || !query[0] || !cap)
        return 0;
    struct search s = {query, paths, cap, 0, 50000};
    walk(&s, root, 0);
    return s.count;
}
