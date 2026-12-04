#ifndef AURORA_SLIDESHOW_H
#define AURORA_SLIDESHOW_H

#include <stdbool.h>
#include <stddef.h>

/*
 * Wallpaper slideshow: rotate through PNG/JPEG images in the
 * installed wallpapers directory
 * ($XDG_DATA_HOME/backgrounds/aurora).
 */

#define SLIDESHOW_MAX 128

size_t slideshow_scan(char paths[][1024], size_t cap);
/* Index after current path in sorted scan, or -1 when <2 images. */
int slideshow_next(const char *current, char *out, size_t size);

#endif
