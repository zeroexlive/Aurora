#ifndef AURORA_SVG_ICON_H
#define AURORA_SVG_ICON_H

#include <stdbool.h>

/*
 * Bounded SVG icon rasterization through librsvg, loaded with
 * dlopen at runtime so no librsvg development files are needed to
 * build and the shell still runs where librsvg is absent (callers
 * keep their procedural fallback). Rendering uses Cairo when its
 * development files were present at build time.
 *
 * On success *rgba_out is a malloc'd size*size RGBA buffer
 * (unpremultiplied, row-major) the caller frees. Sizes are capped
 * to 8..512 and source files to 4 MiB.
 */
bool svg_icon_render(const char *path, int size,
                     unsigned char **rgba_out);

/* True when librsvg could be loaded on this system. */
bool svg_icon_available(void);

#endif
