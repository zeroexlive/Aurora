#define _POSIX_C_SOURCE 200809L
#include "diskusage.h"

#include <dirent.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/statvfs.h>

static bool pseudo_fs(const char *type)
{
    static const char *skip[] = {
        "proc", "sysfs", "devtmpfs", "devpts", "cgroup", "cgroup2",
        "pstore", "bpf", "tracefs", "debugfs", "securityfs",
        "fusectl", "configfs", "mqueue", "hugetlbfs", "autofs",
        "binfmt_misc", "ramfs", NULL};
    for (int i = 0; skip[i]; i++)
        if (!strcmp(type, skip[i]))
            return true;
    return false;
}

size_t diskusage_scan(disk_entry *entries, size_t cap)
{
    FILE *f = fopen("/proc/mounts", "r");
    if (!f)
        return 0;
    size_t count = 0;
    char line[1024];
    while (fgets(line, sizeof line, f) && count < cap) {
        char mount[256], type[64];
        if (sscanf(line, "%*s %255s %63s", mount, type) != 2)
            continue;
        if (pseudo_fs(type))
            continue;
        bool seen = false;
        for (size_t i = 0; i < count; i++)
            if (!strcmp(entries[i].mount, mount))
                seen = true;
        if (seen)
            continue;
        struct statvfs vfs;
        if (statvfs(mount, &vfs) || !vfs.f_blocks)
            continue;
        disk_entry *entry = &entries[count++];
        snprintf(entry->mount, sizeof entry->mount, "%s", mount);
        entry->total = (uint64_t)vfs.f_blocks * vfs.f_frsize;
        entry->used = entry->total -
                      (uint64_t)vfs.f_bfree * vfs.f_frsize;
    }
    fclose(f);
    return count;
}

static uint64_t dir_size(const char *path, int depth, int *budget)
{
    if (depth > 10 || *budget <= 0)
        return 0;
    DIR *d = opendir(path);
    if (!d)
        return 0;
    uint64_t total = 0;
    struct dirent *entry;
    while ((entry = readdir(d)) && (*budget)-- > 0) {
        if (!strcmp(entry->d_name, ".") ||
            !strcmp(entry->d_name, ".."))
            continue;
        char child[PATH_MAX];
        int written = snprintf(child, sizeof child, "%.3900s/%.200s",
                               path, entry->d_name);
        if (written < 0 || (size_t)written >= sizeof child)
            continue;
        struct stat st;
        if (lstat(child, &st))
            continue;
        if (S_ISDIR(st.st_mode))
            total += dir_size(child, depth + 1, budget);
        else if (S_ISREG(st.st_mode))
            total += (uint64_t)st.st_size;
    }
    closedir(d);
    return total;
}

uint64_t diskusage_dir_size(const char *path)
{
    int budget = 100000;
    return dir_size(path, 0, &budget);
}
