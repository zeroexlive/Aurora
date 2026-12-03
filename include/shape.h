#ifndef AURORA_SHAPE_H
#define AURORA_SHAPE_H

#include <X11/Xlib.h>
#include <stdbool.h>

/*
 * Rounded native surface clipping via the X Shape extension.
 *
 * shape_rounded() clips a window's bounding and input shapes to a
 * rounded rectangle, so the visible corners and the pointer hit
 * region agree and no compositor is required. Returns false when
 * the extension is unavailable at build or run time; callers keep
 * the plain rectangular window in that case.
 */
bool shape_rounded(Display *d, Window window,
                   int x, int y, int width, int height, int radius);
bool shape_available(Display *d);

#endif
