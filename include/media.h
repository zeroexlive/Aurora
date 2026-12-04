#ifndef AURORA_MEDIA_H
#define AURORA_MEDIA_H

#include <stddef.h>

/*
 * Removable-media mount discovery: entries under
 * /media/<user> and /run/media/<user> (udisks convention).
 * AURORA_MEDIA_DIRS (colon-separated) overrides for tests.
 * Returns the number of mounts written.
 */
typedef struct {
    char name[128];
    char path[1024];
} media_mount;

size_t media_list(media_mount *mounts, size_t capacity);

#endif
