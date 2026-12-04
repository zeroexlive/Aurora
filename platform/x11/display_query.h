#ifndef AURORA_DISPLAY_QUERY_H
#define AURORA_DISPLAY_QUERY_H

#include "display.h"
#include <X11/Xlib.h>

/*
 * Query connected outputs through libXrandr when available at runtime.
 * AURORA_DISPLAY_LAYOUT overrides discovery for tests. Falls back to a
 * single output covering the X screen.
 */
bool display_query_x11(Display *display, Window root,
                       display_layout *layout);

#endif
