#ifndef AURORA_UI_SCALE_H
#define AURORA_UI_SCALE_H

#include <X11/Xlib.h>
#include <stdlib.h>

/*
 * Shared UI scale for standalone Aurora apps: AURORA_UI_SCALE
 * override, else the screen DPI in 25% buckets from 100% to 250%.
 * Apps keep logical layout coordinates, scale drawing primitives
 * with aurora_scale_px, and convert input back with
 * aurora_logical_px.
 */
static inline int aurora_ui_scale_percent(Display *display)
{
    const char *override = getenv("AURORA_UI_SCALE");
    int scale = override ? atoi(override) : 0;
    if (!scale && display) {
        int screen = DefaultScreen(display);
        int mm = DisplayWidthMM(display, screen);
        if (mm > 0) {
            int dpi = (int)(DisplayWidth(display, screen) * 25.4 / mm + 0.5);
            if (dpi >= 24 && dpi <= 1200) {
                int percent = dpi * 100 / 96;
                scale = ((percent + 12) / 25) * 25;
            }
        }
    }
    if (scale < 100)
        scale = 100;
    if (scale > 250)
        scale = 250;
    return scale;
}

static inline int aurora_scale_px(int percent, int value)
{
    return (value * percent + 50) / 100;
}

static inline int aurora_logical_px(int percent, int value)
{
    return value * 100 / percent;
}

#endif
