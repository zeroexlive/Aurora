#include "dock.h"

#include <X11/Xatom.h>
#include <X11/Xutil.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>

const char *const dock_names[DOCK_COUNT] = {
    "Files", "Browser", "Terminal", "Editor", "Settings"};

static const char *const classes[DOCK_COUNT][7] = {
    {"AuroraFiles", "Thunar", "org.gnome.Nautilus", "nautilus",
     "pcmanfm", "dolphin", NULL},
    {"firefox", "Chromium", "chromium-browser", "Google-chrome",
     "Brave-browser", NULL},
    {"Xfce4-terminal", "XTerm", "kitty", "Alacritty",
     "org.gnome.Terminal", NULL},
    {"Mousepad", "Geany", "gedit", "Kate", "Code", NULL},
    {"Xfce4-settings-manager", "gnome-control-center",
     "systemsettings", NULL}};

int dock_hit(int x, int y)
{
    if (x < 12 || x >= DOCK_WIDTH - 12 || y < 5 || y >= DOCK_HEIGHT)
        return -1;
    int i = (x - 12) / 65;
    return i < DOCK_COUNT ? i : -1;
}

static Window *client_list(Display *d, Window root,
                           unsigned long *count)
{
    Atom type;
    int format;
    unsigned long after;
    unsigned char *data = NULL;
    *count = 0;
    if (XGetWindowProperty(d, root,
                           XInternAtom(d, "_NET_CLIENT_LIST_STACKING",
                                       False),
                           0, 4096, False, XA_WINDOW, &type, &format,
                           count, &after, &data) != Success ||
        !data || format != 32) {
        if (data)
            XFree(data);
        return NULL;
    }
    return (Window *)data;
}

static bool class_matches(const XClassHint *hint, const char *value)
{
    return value &&
           ((hint->res_class && !strcasecmp(hint->res_class, value)) ||
            (hint->res_name && !strcasecmp(hint->res_name, value)));
}

void dock_scan(Display *d, Window root, Window *windows)
{
    for (int i = 0; i < DOCK_COUNT; i++)
        windows[i] = None;
    unsigned long count;
    Window *clients = client_list(d, root, &count);
    if (!clients)
        return;
    for (unsigned long k = 0; k < count; k++) {
        XClassHint hint = {0};
        if (!XGetClassHint(d, clients[k], &hint))
            continue;
        for (int i = 0; i < DOCK_COUNT; i++)
            for (int j = 0; classes[i][j]; j++)
                if (class_matches(&hint, classes[i][j]))
                    windows[i] = clients[k];
        if (hint.res_name)
            XFree(hint.res_name);
        if (hint.res_class)
            XFree(hint.res_class);
    }
    XFree(clients);
}

static bool app_matches(const launch_app *app, const XClassHint *hint)
{
    if (!app)
        return false;
    if (class_matches(hint, app->wm_class))
        return true;
    /* Desktop ID without .desktop, e.g. org.mozilla.firefox. */
    char base[256];
    size_t len = strlen(app->id);
    if (len > 8 && len - 8 < sizeof base) {
        memcpy(base, app->id, len - 8);
        base[len - 8] = '\0';
        if (class_matches(hint, base))
            return true;
        /* Last component, e.g. firefox. */
        char *dot = strrchr(base, '.');
        if (dot && class_matches(hint, dot + 1))
            return true;
    }
    return false;
}

void dock_scan_grouped(Display *d, Window root,
                       const launch_app *const apps[DOCK_COUNT],
                       Window windows[DOCK_COUNT][DOCK_GROUP_MAX],
                       int counts[DOCK_COUNT])
{
    for (int i = 0; i < DOCK_COUNT; i++) {
        counts[i] = 0;
        for (int j = 0; j < DOCK_GROUP_MAX; j++)
            windows[i][j] = None;
    }
    unsigned long count;
    Window *clients = client_list(d, root, &count);
    if (!clients)
        return;
    for (unsigned long k = 0; k < count; k++) {
        XClassHint hint = {0};
        if (!XGetClassHint(d, clients[k], &hint))
            continue;
        for (int i = 0; i < DOCK_COUNT; i++) {
            if (app_matches(apps[i], &hint) &&
                counts[i] < DOCK_GROUP_MAX)
                windows[i][counts[i]++] = clients[k];
        }
        if (hint.res_name)
            XFree(hint.res_name);
        if (hint.res_class)
            XFree(hint.res_class);
    }
    XFree(clients);
}

bool dock_activate_window(Display *d, Window root, Window win)
{
    if (!win)
        return false;
    XEvent event = {0};
    event.xclient.type = ClientMessage;
    event.xclient.window = win;
    event.xclient.message_type =
        XInternAtom(d, "_NET_ACTIVE_WINDOW", False);
    event.xclient.format = 32;
    event.xclient.data.l[0] = 2;
    event.xclient.data.l[1] = CurrentTime;
    XSendEvent(d, root, False,
               SubstructureRedirectMask | SubstructureNotifyMask,
               &event);
    XFlush(d);
    return true;
}

bool dock_activate(Display *d, Window root, Window win, int index)
{
    if (index < 0 || index >= DOCK_COUNT)
        return false;
    if (win)
        return dock_activate_window(d, root, win);
    pid_t child = fork();
    if (child < 0)
        return false;
    if (child == 0) {
        close(ConnectionNumber(d));
        switch (index) {
        case 0: {
            const char *home = getenv("HOME");
            execlp("aurora-files", "aurora-files", home ? home : "/",
                   (char *)NULL);
            execlp("xdg-open", "xdg-open", home ? home : "/",
                   (char *)NULL);
            break;
        }
        case 1:
            execlp("x-www-browser", "x-www-browser", (char *)NULL);
            break;
        case 2:
            execlp("x-terminal-emulator", "x-terminal-emulator",
                   (char *)NULL);
            break;
        case 3:
            execlp("mousepad", "mousepad", (char *)NULL);
            execlp("geany", "geany", (char *)NULL);
            break;
        case 4:
            execlp("aurora-settings", "aurora-settings",
                   (char *)NULL);
            execlp("xfce4-settings-manager", "xfce4-settings-manager",
                   (char *)NULL);
            break;
        }
        perror("Aurora Dock: application unavailable");
        _exit(127);
    }
    return true;
}
