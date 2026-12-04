#ifndef AURORA_TASKBAR_H
#define AURORA_TASKBAR_H

#include <X11/Xlib.h>
#include <stdbool.h>
#include <stddef.h>

/*
 * Panel taskbar: classic window buttons for the current
 * workspace (plus sticky windows), from _NET_CLIENT_LIST.
 * Desktop/dock windows and _NET_WM_STATE_SKIP_TASKBAR windows
 * are excluded. Buttons sit between the workspace pills and
 * the centered clock; overflow is reported, not drawn.
 */

#define TASKBAR_MAX 8
#define TASKBAR_X 412 /* logical px, after workspace pills */

typedef struct {
    Window window;
    char title[96];
    char icon[64]; /* icon-theme name guessed from WM_CLASS */
    bool active;
    bool minimized;
    bool urgent;
} taskbar_window;

/* Fill out[0..cap); *overflow counts windows that did not fit. */
size_t taskbar_scan(Display *d, Window root, taskbar_window *out,
                    size_t cap, int *overflow);

/*
 * Button geometry in logical panel pixels. Returns false when
 * the panel is too narrow or the index does not fit.
 */
bool taskbar_button_rect(int panel_width, size_t count,
                         size_t index, int *x, int *width);

/* Index of the button containing logical x, or -1. */
int taskbar_hit(int panel_width, size_t count, int x);

bool taskbar_activate(Display *d, Window root, Window win);
bool taskbar_minimize(Display *d, Window root, Window win);
bool taskbar_close(Display *d, Window root, Window win);

#endif
