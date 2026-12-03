#ifndef AURORA_UI_H
#define AURORA_UI_H
#include <X11/Xlib.h>
#include <stdbool.h>
#include <stdint.h>
#include "launcher.h"
#include "controls.h"
typedef struct aurora_ui aurora_ui;
typedef enum { UI_LITE, UI_BALANCED, UI_ULTRA } ui_profile;
typedef enum { UI_DESKTOP, UI_PANEL, UI_POPUP, UI_DOCK, UI_LAUNCHER } ui_surface;
typedef struct { unsigned long workspace; bool popup; ui_profile profile; unsigned long count; char active[128]; unsigned int running; int hover; int dock_sizes[5]; const launch_app *entries[LAUNCH_PAGE]; char query[96]; size_t total, offset; control_state controls; bool busy; } ui_state;
aurora_ui *ui_create(Display *d, Window w, int width, int height);
void ui_destroy(aurora_ui *u);
void ui_render(aurora_ui *u, ui_surface surface, const ui_state *state);
const char *ui_backend(void);
const char *ui_profile_name(ui_profile p);
#endif
