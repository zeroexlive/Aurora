#ifndef AURORA_DOCK_H
#define AURORA_DOCK_H

#include <X11/Xlib.h>
#include <stdbool.h>
#include "launcher.h"
#include "shell_model.h"

#define DOCK_COUNT SHELL_DOCK_SLOTS
#define DOCK_WIDTH SHELL_DOCK_WIDTH
#define DOCK_HEIGHT SHELL_DOCK_HEIGHT
#define DOCK_GROUP_MAX 8

extern const char *const dock_names[DOCK_COUNT];

int dock_hit(int x, int y);
/* Default-slot window scan by known WM_CLASS values. */
void dock_scan(Display *d, Window root, Window *windows);
/* Group running windows under pinned apps by StartupWMClass or
 * desktop-ID-derived class. Fills windows/counts per slot. */
void dock_scan_grouped(Display *d, Window root,
                       const launch_app *const apps[DOCK_COUNT],
                       Window windows[DOCK_COUNT][DOCK_GROUP_MAX],
                       int counts[DOCK_COUNT]);
bool dock_activate(Display *d, Window root, Window win, int index);
bool dock_activate_window(Display *d, Window root, Window win);

#endif
