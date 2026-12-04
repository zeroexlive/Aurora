#include "taskbar.h"
#include "dock.h"

#include <X11/Xatom.h>
#include <X11/Xutil.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static Atom atom(Display *d, const char *name)
{
    return XInternAtom(d, name, False);
}

static bool cardinal_prop(Display *d, Window w, const char *name,
                          unsigned long *value)
{
    Atom type;
    int format;
    unsigned long n, after;
    unsigned char *data = NULL;
    bool ok = XGetWindowProperty(d, w, atom(d, name), 0, 1, False,
                                 XA_CARDINAL, &type, &format, &n,
                                 &after, &data) == Success &&
              data && format == 32 && n;
    if (ok)
        *value = *(unsigned long *)data;
    if (data)
        XFree(data);
    return ok;
}

static bool has_atom(Display *d, Window w, const char *prop,
                     const char *value)
{
    Atom type;
    int format;
    unsigned long n, after;
    unsigned char *data = NULL;
    bool found = false;
    if (XGetWindowProperty(d, w, atom(d, prop), 0, 64, False,
                           XA_ATOM, &type, &format, &n, &after,
                           &data) == Success &&
        data && format == 32) {
        Atom wanted = atom(d, value);
        for (unsigned long i = 0; i < n; i++)
            if (((Atom *)data)[i] == wanted)
                found = true;
    }
    if (data)
        XFree(data);
    return found;
}

static void window_title(Display *d, Window w, char *buf,
                         size_t cap)
{
    Atom type;
    int format;
    unsigned long n, after;
    unsigned char *data = NULL;
    buf[0] = '\0';
    if (XGetWindowProperty(d, w, atom(d, "_NET_WM_NAME"), 0, 64,
                           False, atom(d, "UTF8_STRING"), &type,
                           &format, &n, &after, &data) ==
            Success &&
        data && format == 8 && n) {
        size_t len = n < cap - 1 ? n : cap - 1;
        memcpy(buf, data, len);
        buf[len] = '\0';
    }
    if (data)
        XFree(data);
    if (!buf[0]) {
        char *name = NULL;
        if (XFetchName(d, w, &name) && name) {
            snprintf(buf, cap, "%s", name);
            XFree(name);
        }
    }
    if (!buf[0])
        snprintf(buf, cap, "Window");
}

static void window_icon(Display *d, Window w, char *buf,
                        size_t cap)
{
    snprintf(buf, cap, "application-x-executable");
    XClassHint hint = {0};
    if (!XGetClassHint(d, w, &hint))
        return;
    const char *cls = hint.res_class ? hint.res_class
                                     : hint.res_name;
    if (cls && *cls) {
        const char *base = strrchr(cls, '.');
        base = base && base[1] ? base + 1 : cls;
        size_t i = 0;
        for (; base[i] && i + 1 < cap; i++)
            buf[i] = (char)tolower((unsigned char)base[i]);
        buf[i] = '\0';
    }
    if (hint.res_name)
        XFree(hint.res_name);
    if (hint.res_class)
        XFree(hint.res_class);
}

size_t taskbar_scan(Display *d, Window root, taskbar_window *out,
                    size_t cap, int *overflow)
{
    if (overflow)
        *overflow = 0;
    if (!out || !cap)
        return 0;
    if (cap > TASKBAR_MAX)
        cap = TASKBAR_MAX;
    unsigned long workspace = 0;
    cardinal_prop(d, root, "_NET_CURRENT_DESKTOP", &workspace);
    Window active = None;
    {
        Atom type;
        int format;
        unsigned long n, after;
        unsigned char *data = NULL;
        if (XGetWindowProperty(d, root,
                               atom(d, "_NET_ACTIVE_WINDOW"), 0, 1,
                               False, XA_WINDOW, &type, &format,
                               &n, &after, &data) == Success &&
            data && format == 32 && n)
            active = *(Window *)data;
        if (data)
            XFree(data);
    }
    Atom type;
    int format;
    unsigned long count, after;
    unsigned char *data = NULL;
    if (XGetWindowProperty(d, root, atom(d, "_NET_CLIENT_LIST"),
                           0, 4096, False, XA_WINDOW, &type,
                           &format, &count, &after, &data) !=
            Success ||
        !data || format != 32) {
        if (data)
            XFree(data);
        return 0;
    }
    Window *clients = (Window *)data;
    size_t shown = 0;
    for (unsigned long i = 0; i < count; i++) {
        Window w = clients[i];
        if (has_atom(d, w, "_NET_WM_WINDOW_TYPE",
                     "_NET_WM_WINDOW_TYPE_DESKTOP") ||
            has_atom(d, w, "_NET_WM_WINDOW_TYPE",
                     "_NET_WM_WINDOW_TYPE_DOCK") ||
            has_atom(d, w, "_NET_WM_STATE",
                     "_NET_WM_STATE_SKIP_TASKBAR"))
            continue;
        unsigned long desktop;
        if (cardinal_prop(d, w, "_NET_WM_DESKTOP", &desktop) &&
            desktop != 0xffffffffUL && desktop != workspace)
            continue;
        /* Watch title/state changes for live button updates. */
        XSelectInput(d, w, PropertyChangeMask);
        if (shown >= cap) {
            if (overflow)
                (*overflow)++;
            continue;
        }
        taskbar_window *item = &out[shown++];
        memset(item, 0, sizeof *item);
        item->window = w;
        item->active = w == active;
        item->urgent = has_atom(d, w, "_NET_WM_STATE",
                                "_NET_WM_STATE_DEMANDS_ATTENTION");
        item->minimized =
            has_atom(d, w, "_NET_WM_STATE", "_NET_WM_STATE_HIDDEN");
        if (!item->minimized) {
            unsigned long state;
            if (cardinal_prop(d, w, "WM_STATE", &state) &&
                state == 3) /* IconicState */
                item->minimized = true;
        }
        window_title(d, w, item->title, sizeof item->title);
        window_icon(d, w, item->icon, sizeof item->icon);
    }
    XFree(data);
    return shown;
}

bool taskbar_button_rect(int panel_width, size_t count,
                         size_t index, int *x, int *width)
{
    if (!count || index >= count || panel_width < 1000)
        return false;
    int end = panel_width / 2 - 124; /* before centered clock */
    int avail = end - TASKBAR_X;
    if (avail < 110)
        return false;
    int button = avail / (int)count - 6;
    if (button > 190)
        button = 190;
    if (button < 40) /* icon-only buttons when crowded */
        return false;
    *x = TASKBAR_X + (int)index * (button + 6);
    *width = button;
    return *x + button <= end;
}

int taskbar_hit(int panel_width, size_t count, int x)
{
    for (size_t i = 0; i < count; i++) {
        int bx, bw;
        if (taskbar_button_rect(panel_width, count, i, &bx, &bw) &&
            x >= bx && x < bx + bw)
            return (int)i;
    }
    return -1;
}

bool taskbar_activate(Display *d, Window root, Window win)
{
    return dock_activate_window(d, root, win);
}

static bool send_message(Display *d, Window root, Window win,
                         const char *type, long first, long second)
{
    if (!win)
        return false;
    XEvent e = {0};
    e.xclient.type = ClientMessage;
    e.xclient.window = win;
    e.xclient.message_type = atom(d, type);
    e.xclient.format = 32;
    e.xclient.data.l[0] = first;
    e.xclient.data.l[1] = second;
    e.xclient.data.l[2] = 1; /* source: application */
    XSendEvent(d, root, False,
               SubstructureRedirectMask | SubstructureNotifyMask,
               &e);
    XFlush(d);
    return true;
}

bool taskbar_minimize(Display *d, Window root, Window win)
{
    /* ICCCM WM_CHANGE_STATE to IconicState (3). */
    return send_message(d, root, win, "WM_CHANGE_STATE", 3, 0);
}

bool taskbar_close(Display *d, Window root, Window win)
{
    return send_message(d, root, win, "_NET_CLOSE_WINDOW",
                        CurrentTime, 1);
}
