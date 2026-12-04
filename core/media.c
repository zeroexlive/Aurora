#include "media.h"

#include <dirent.h>
#include <stdbool.h>
#include <pwd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static size_t scan_dir(const char *base, media_mount *mounts,
                       size_t capacity, size_t count)
{
    DIR *dir = opendir(base);
    if (!dir)
        return count;
    struct dirent *entry;
    while (count < capacity && (entry = readdir(dir)) != NULL) {
        if (entry->d_name[0] == '.')
            continue;
        char path[1024];
        int written = snprintf(path, sizeof path, "%s/%s", base,
                               entry->d_name);
        if (written < 0 || (size_t)written >= sizeof path)
            continue;
        struct stat st;
        if (stat(path, &st) != 0 || !S_ISDIR(st.st_mode))
            continue;
        bool duplicate = false;
        for (size_t i = 0; i < count; i++)
            if (!strcmp(mounts[i].path, path))
                duplicate = true;
        if (duplicate)
            continue;
        snprintf(mounts[count].name, sizeof mounts[count].name,
                 "%.127s", entry->d_name);
        snprintf(mounts[count].path, sizeof mounts[count].path,
                 "%s", path);
        count++;
    }
    closedir(dir);
    return count;
}

size_t media_list(media_mount *mounts, size_t capacity)
{
    size_t count = 0;
    const char *override = getenv("AURORA_MEDIA_DIRS");
    if (override && *override) {
        char copy[1024];
        snprintf(copy, sizeof copy, "%s", override);
        char *save = NULL;
        for (char *part = strtok_r(copy, ":", &save); part;
             part = strtok_r(NULL, ":", &save))
            count = scan_dir(part, mounts, capacity, count);
        return count;
    }
    struct passwd *passwd = getpwuid(getuid());
    if (!passwd)
        return 0;
    char base[512];
    snprintf(base, sizeof base, "/media/%s", passwd->pw_name);
    count = scan_dir(base, mounts, capacity, count);
    snprintf(base, sizeof base, "/run/media/%s", passwd->pw_name);
    count = scan_dir(base, mounts, capacity, count);
    return count;
}
