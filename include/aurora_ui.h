#ifndef AURORA_UI_H
#define AURORA_UI_H

#include <X11/Xlib.h>
#include <stdbool.h>
#include <stdint.h>
#include "controls.h"
#include "launcher.h"

typedef struct aurora_ui aurora_ui;
typedef enum { UI_LITE, UI_BALANCED, UI_ULTRA } ui_profile;
typedef enum {
    UI_DESKTOP,
    UI_PANEL,
    UI_POPUP,
    UI_DOCK,
    UI_LAUNCHER
} ui_surface;

#define UI_DOCK_SLOTS 5

typedef struct {
    unsigned long workspace;
    bool popup;
    ui_profile profile;
    unsigned long count;
    char active[128];
    unsigned int running; /* bitmask of dock slots with windows */
    int dock_windows[UI_DOCK_SLOTS]; /* grouped window count/slot */
    const launch_app *dock_apps[UI_DOCK_SLOTS]; /* pinned or NULL */
    int hover;
    int dock_sizes[UI_DOCK_SLOTS];
    const launch_app *entries[LAUNCH_PAGE];
    bool entries_pinned[LAUNCH_PAGE];
    char query[96];
    size_t total, offset;
    int sni_count;
    char sni_icons[8][128];
    control_state controls;
    bool busy;
    bool dnd;
    bool dark;
    /* Panel taskbar window buttons (current workspace). */
    bool clock_12h;
    bool taskbar_on;
    char keyboard[8];
    int taskbar_count;
    int taskbar_overflow;
    struct ui_taskbar_entry {
        char title[96];
        char icon[64];
        bool active;
        bool minimized;
        bool urgent;
    } taskbar[8];
} ui_state;

aurora_ui *ui_create(Display *d, Window w, int width, int height);
/* Scale logical UI coordinates/font sizes to physical pixels.
 * Percent is clamped to 100..250; default 100. */
void ui_set_scale(aurora_ui *u, int percent);
void ui_destroy(aurora_ui *u);
/* Drop cached application icons after an icon-theme change. */
void ui_clear_icon_cache(aurora_ui *u);
/*
 * Draw a named theme icon onto an external drawable (desktop
 * icons over wallpaper). Coordinates/size are logical pixels;
 * the surface scale applies. False when no PNG icon resolves,
 * so callers can draw a fallback tile.
 */
bool ui_draw_named_icon(aurora_ui *u, Window target, int x, int y,
                        int size, const char *name,
                        uint32_t tile_rgb);
void ui_render(aurora_ui *u, ui_surface surface, const ui_state *state);
const char *ui_backend(void);
const char *ui_profile_name(ui_profile p);

#endif
