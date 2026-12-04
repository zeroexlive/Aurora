#ifndef AURORA_FILESEARCH_H
#define AURORA_FILESEARCH_H

#include <stddef.h>

/*
 * Bounded recursive filename search (case-insensitive substring),
 * skipping hidden directories and symlinks.
 */

#define FILESEARCH_MAX 128

size_t filesearch(const char *root, const char *query,
                  char paths[][1024], size_t cap);

#endif
