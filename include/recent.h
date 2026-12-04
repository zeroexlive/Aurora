#ifndef AURORA_RECENT_H
#define AURORA_RECENT_H

#include <stdbool.h>
#include <stddef.h>

/*
 * Recent files from the freedesktop recently-used.xbel store,
 * newest first, local file:// entries only.
 */

#define RECENT_MAX 64

size_t recent_scan(char paths[][1024], size_t cap);

#endif
