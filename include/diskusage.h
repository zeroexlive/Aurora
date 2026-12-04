#ifndef AURORA_DISKUSAGE_H
#define AURORA_DISKUSAGE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Filesystem usage from /proc/mounts + statvfs, and bounded
 * recursive directory sizes. */

#define DISKUSAGE_MAX 32

typedef struct {
    char mount[256];
    uint64_t total;
    uint64_t used;
} disk_entry;

size_t diskusage_scan(disk_entry *entries, size_t cap);
uint64_t diskusage_dir_size(const char *path);

#endif
