#ifndef AURORA_FONT_H
#define AURORA_FONT_H

#include <X11/Xlib.h>
#include <stdbool.h>
#include <stdint.h>

/*
 * Anti-aliased text through Xft/fontconfig when available.
 * The family comes from AURORA_FONT, else the "font" Aurora
 * setting (a trailing point size is ignored), else Sans.
 * Installed third-party fonts are picked up through fontconfig.
 * Returns false when Xft is unavailable so callers can fall
 * back to core bitmap fonts.
 */
bool aurora_font_draw(Display *display, Drawable drawable, int x,
                      int baseline_y, int pixel_size, uint32_t rgb,
                      const char *utf8);
int aurora_font_measure(Display *display, int pixel_size,
                        const char *utf8);
/* Drop cached faces after the font setting changes. */
void aurora_font_reload(void);

#endif
