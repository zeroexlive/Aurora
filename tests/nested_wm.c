/*
 * Minimal EWMH window manager and X11 test helper.
 *
 * This is test infrastructure, not a shipped window manager: it
 * exists so the shell can be verified under a real WM that owns
 * SubstructureRedirect, publishes _NET_* properties and routes
 * client messages, on machines without Openbox/Xephyr installed.
 *
 * Modes:
 *   wm                          run the window manager
 *   click <name> <x> <y> [btn]  synthetic button press on a window
 *   motion <name> <x> <y>       synthetic pointer motion
 *   key <name> <keysym>         synthetic key press (e.g. Escape, a)
 *   props <name>                window type/state/strut/geometry
 *   rootprop <atom>             print a cardinal/window root property
 *   shape <name>                bounding/input shape summary
 *   client <title> <class>      map a normal application window
 */
#include <X11/Xatom.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#ifdef AURORA_HAVE_XSHAPE
#include <X11/extensions/shape.h>
#endif
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static Display *d;
static Window root;

static Atom atom(const char *name)
{
    return XInternAtom(d, name, False);
}

static bool get_atoms(Window w, const char *name, Atom **out,
                      unsigned long *count)
{
    Atom type;
    int format;
    unsigned long after;
    unsigned char *data = NULL;
    *out = NULL;
    *count = 0;
    if (XGetWindowProperty(d, w, atom(name), 0, 64, False, XA_ATOM,
                           &type, &format, count, &after,
                           &data) != Success || !data)
        return false;
    *out = (Atom *)data;
    return true;
}

static bool has_type(Window w, const char *type_name)
{
    Atom *types;
    unsigned long count;
    bool found = false;
    if (get_atoms(w, "_NET_WM_WINDOW_TYPE", &types, &count)) {
        for (unsigned long i = 0; i < count; i++)
            if (types[i] == atom(type_name))
                found = true;
        XFree(types);
    }
    return found;
}

static long get_cardinal(Window w, const char *name, long fallback)
{
    Atom type;
    int format;
    unsigned long count, after;
    unsigned char *data = NULL;
    long value = fallback;
    if (XGetWindowProperty(d, w, atom(name), 0, 1, False, XA_CARDINAL,
                           &type, &format, &count, &after,
                           &data) == Success && data && count)
        value = (long)*(unsigned long *)data;
    if (data)
        XFree(data);
    return value;
}

static void set_cardinal(Window w, const char *name, unsigned long value)
{
    XChangeProperty(d, w, atom(name), XA_CARDINAL, 32, PropModeReplace,
                    (unsigned char *)&value, 1);
}

/* ---------------- window manager ---------------- */

#define MAX_CLIENTS 128
#define DESKTOPS 4

static Window clients[MAX_CLIENTS];
static int client_count;
static unsigned long current_desktop;

static bool is_managed(Window w)
{
    for (int i = 0; i < client_count; i++)
        if (clients[i] == w)
            return true;
    return false;
}

static bool is_shell(Window w)
{
    return has_type(w, "_NET_WM_WINDOW_TYPE_DESKTOP") ||
           has_type(w, "_NET_WM_WINDOW_TYPE_DOCK") ||
           has_type(w, "_NET_WM_WINDOW_TYPE_UTILITY") ||
           has_type(w, "_NET_WM_WINDOW_TYPE_NOTIFICATION");
}

static void publish_client_list(void)
{
    XChangeProperty(d, root, atom("_NET_CLIENT_LIST"), XA_WINDOW, 32,
                    PropModeReplace, (unsigned char *)clients,
                    client_count);
    XChangeProperty(d, root, atom("_NET_CLIENT_LIST_STACKING"),
                    XA_WINDOW, 32, PropModeReplace,
                    (unsigned char *)clients, client_count);
}

static void publish_workarea(void)
{
    int screen = DefaultScreen(d);
    unsigned long area[4] = {0, 0,
                             (unsigned long)DisplayWidth(d, screen),
                             (unsigned long)DisplayHeight(d, screen)};
    /* Honor top/bottom struts from shell windows. */
    Window parent, *children;
    unsigned int n = 0;
    if (XQueryTree(d, root, &root, &parent, &children, &n)) {
        for (unsigned int i = 0; i < n; i++) {
            Atom type;
            int format;
            unsigned long count, after;
            unsigned char *data = NULL;
            if (XGetWindowProperty(d, children[i],
                                   atom("_NET_WM_STRUT_PARTIAL"), 0, 12,
                                   False, XA_CARDINAL, &type, &format,
                                   &count, &after, &data) == Success &&
                data && count == 12) {
                unsigned long *strut = (unsigned long *)data;
                if (strut[2] > area[1]) {
                    area[3] -= strut[2] - area[1];
                    area[1] = strut[2];
                }
                if (strut[3] && strut[3] < area[3])
                    area[3] -= strut[3];
            }
            if (data)
                XFree(data);
        }
        if (children)
            XFree(children);
    }
    unsigned long areas[DESKTOPS * 4];
    for (int i = 0; i < DESKTOPS; i++)
        memcpy(areas + i * 4, area, sizeof area);
    XChangeProperty(d, root, atom("_NET_WORKAREA"), XA_CARDINAL, 32,
                    PropModeReplace, (unsigned char *)areas,
                    DESKTOPS * 4);
}

static void set_active(Window w)
{
    XChangeProperty(d, root, atom("_NET_ACTIVE_WINDOW"), XA_WINDOW, 32,
                    PropModeReplace, (unsigned char *)&w, 1);
    if (w != None)
        XSetInputFocus(d, w, RevertToPointerRoot, CurrentTime);
}

static void manage(Window w)
{
    if (is_managed(w) || is_shell(w))
        return;
    if (client_count < MAX_CLIENTS)
        clients[client_count++] = w;
    set_cardinal(w, "_NET_WM_DESKTOP", current_desktop);
    XSelectInput(d, w, PropertyChangeMask | StructureNotifyMask);
    publish_client_list();
    set_active(w);
}

static void unmanage(Window w)
{
    for (int i = 0; i < client_count; i++) {
        if (clients[i] == w) {
            memmove(clients + i, clients + i + 1,
                    (size_t)(client_count - i - 1) * sizeof(Window));
            client_count--;
            break;
        }
    }
    publish_client_list();
    Atom type;
    int format;
    unsigned long count, after;
    unsigned char *data = NULL;
    if (XGetWindowProperty(d, root, atom("_NET_ACTIVE_WINDOW"), 0, 1,
                           False, XA_WINDOW, &type, &format, &count,
                           &after, &data) == Success && data && count &&
        *(Window *)data == w)
        set_active(client_count ? clients[client_count - 1] : None);
    if (data)
        XFree(data);
}

static void switch_desktop(unsigned long desktop)
{
    if (desktop >= DESKTOPS)
        return;
    current_desktop = desktop;
    set_cardinal(root, "_NET_CURRENT_DESKTOP", desktop);
    for (int i = 0; i < client_count; i++) {
        long win_desktop =
            get_cardinal(clients[i], "_NET_WM_DESKTOP", 0);
        if (win_desktop == (long)desktop || win_desktop == -1)
            XMapWindow(d, clients[i]);
        else
            XUnmapWindow(d, clients[i]);
    }
    XFlush(d);
}

static int wm_error(Display *display, XErrorEvent *event)
{
    (void)display;
    (void)event;
    return 0;
}

static int run_wm(void)
{
    XSetErrorHandler(wm_error);
    XSelectInput(d, root, SubstructureRedirectMask |
                              SubstructureNotifyMask |
                              PropertyChangeMask);
    XSync(d, False);

    Window check = XCreateSimpleWindow(d, root, -1, -1, 1, 1, 0, 0, 0);
    XChangeProperty(d, check, atom("_NET_WM_NAME"), atom("UTF8_STRING"),
                    8, PropModeReplace,
                    (unsigned char *)"aurora-test-wm", 14);
    XChangeProperty(d, check, atom("_NET_SUPPORTING_WM_CHECK"),
                    XA_WINDOW, 32, PropModeReplace,
                    (unsigned char *)&check, 1);
    XChangeProperty(d, root, atom("_NET_SUPPORTING_WM_CHECK"), XA_WINDOW,
                    32, PropModeReplace, (unsigned char *)&check, 1);

    const char *supported[] = {
        "_NET_SUPPORTED", "_NET_CLIENT_LIST", "_NET_CLIENT_LIST_STACKING",
        "_NET_NUMBER_OF_DESKTOPS", "_NET_CURRENT_DESKTOP",
        "_NET_DESKTOP_GEOMETRY", "_NET_WORKAREA", "_NET_ACTIVE_WINDOW",
        "_NET_WM_DESKTOP", "_NET_WM_WINDOW_TYPE", "_NET_WM_STATE",
        "_NET_WM_STRUT_PARTIAL", "_NET_CLOSE_WINDOW",
    };
    Atom atoms[sizeof supported / sizeof *supported];
    for (size_t i = 0; i < sizeof supported / sizeof *supported; i++)
        atoms[i] = atom(supported[i]);
    XChangeProperty(d, root, atom("_NET_SUPPORTED"), XA_ATOM, 32,
                    PropModeReplace, (unsigned char *)atoms,
                    (int)(sizeof atoms / sizeof *atoms));
    set_cardinal(root, "_NET_NUMBER_OF_DESKTOPS", DESKTOPS);
    set_cardinal(root, "_NET_CURRENT_DESKTOP", 0);
    int screen = DefaultScreen(d);
    unsigned long geometry[2] = {
        (unsigned long)DisplayWidth(d, screen),
        (unsigned long)DisplayHeight(d, screen)};
    XChangeProperty(d, root, atom("_NET_DESKTOP_GEOMETRY"), XA_CARDINAL,
                    32, PropModeReplace, (unsigned char *)geometry, 2);
    publish_client_list();
    publish_workarea();
    set_active(None);
    XFlush(d);
    puts("WM READY");
    fflush(stdout);

    for (;;) {
        XEvent event;
        XNextEvent(d, &event);
        switch (event.type) {
        case MapRequest: {
            Window w = event.xmaprequest.window;
            XMapWindow(d, w);
            if (has_type(w, "_NET_WM_WINDOW_TYPE_DESKTOP"))
                XLowerWindow(d, w);
            else if (is_shell(w))
                XRaiseWindow(d, w);
            else
                manage(w);
            publish_workarea();
            break;
        }
        case ConfigureRequest: {
            XWindowChanges changes;
            changes.x = event.xconfigurerequest.x;
            changes.y = event.xconfigurerequest.y;
            changes.width = event.xconfigurerequest.width;
            changes.height = event.xconfigurerequest.height;
            changes.border_width = event.xconfigurerequest.border_width;
            changes.sibling = event.xconfigurerequest.above;
            changes.stack_mode = event.xconfigurerequest.detail;
            XConfigureWindow(d, event.xconfigurerequest.window,
                             (unsigned)event.xconfigurerequest.value_mask,
                             &changes);
            break;
        }
        case UnmapNotify:
            if (event.xunmap.event == root)
                publish_workarea();
            break;
        case DestroyNotify:
            unmanage(event.xdestroywindow.window);
            publish_workarea();
            break;
        case PropertyNotify:
            if (event.xproperty.atom == atom("_NET_WM_STRUT_PARTIAL"))
                publish_workarea();
            break;
        case ClientMessage: {
            Atom message = event.xclient.message_type;
            Window w = event.xclient.window;
            if (message == atom("_NET_CURRENT_DESKTOP"))
                switch_desktop((unsigned long)event.xclient.data.l[0]);
            else if (message == atom("_NET_ACTIVE_WINDOW")) {
                if (is_managed(w)) {
                    long desktop = get_cardinal(w, "_NET_WM_DESKTOP", 0);
                    if (desktop >= 0 &&
                        (unsigned long)desktop != current_desktop)
                        switch_desktop((unsigned long)desktop);
                    XMapRaised(d, w);
                    set_active(w);
                }
            } else if (message == atom("_NET_WM_DESKTOP")) {
                set_cardinal(w, "_NET_WM_DESKTOP",
                             (unsigned long)event.xclient.data.l[0]);
                if (is_managed(w) &&
                    event.xclient.data.l[0] != (long)current_desktop)
                    XUnmapWindow(d, w);
            } else if (message == atom("_NET_CLOSE_WINDOW")) {
                XEvent close = {0};
                close.type = ClientMessage;
                close.xclient.window = w;
                close.xclient.message_type = atom("WM_PROTOCOLS");
                close.xclient.format = 32;
                close.xclient.data.l[0] = (long)atom("WM_DELETE_WINDOW");
                close.xclient.data.l[1] = CurrentTime;
                XSendEvent(d, w, False, NoEventMask, &close);
            }
            break;
        }
        default:
            break;
        }
        XFlush(d);
    }
    return 0;
}

/* ---------------- helper modes ---------------- */

static Window find_window(Window parent, const char *name)
{
    Window found = None;
    char *title = NULL;
    if (XFetchName(d, parent, &title) && title) {
        if (!strcmp(title, name))
            found = parent;
        XFree(title);
    }
    if (found)
        return found;
    Window root_return, parent_return, *children;
    unsigned int count = 0;
    if (XQueryTree(d, parent, &root_return, &parent_return, &children,
                   &count)) {
        for (unsigned int i = 0; i < count && !found; i++)
            found = find_window(children[i], name);
        if (children)
            XFree(children);
    }
    return found;
}

static Window require_window(const char *name)
{
    Window w = find_window(root, name);
    if (!w) {
        fprintf(stderr, "window not found: %s\n", name);
        exit(1);
    }
    return w;
}

static int send_click(const char *name, int x, int y, int button)
{
    Window w = require_window(name);
    XEvent event = {0};
    event.type = ButtonPress;
    event.xbutton.window = w;
    event.xbutton.root = root;
    event.xbutton.x = x;
    event.xbutton.y = y;
    event.xbutton.x_root = x;
    event.xbutton.y_root = y;
    event.xbutton.button = (unsigned)button;
    event.xbutton.same_screen = True;
    event.xbutton.time = CurrentTime;
    XSendEvent(d, w, False, ButtonPressMask, &event);
    XFlush(d);
    return 0;
}

static int send_motion(const char *name, int x, int y)
{
    Window w = require_window(name);
    XEvent event = {0};
    event.type = MotionNotify;
    event.xmotion.window = w;
    event.xmotion.root = root;
    event.xmotion.x = x;
    event.xmotion.y = y;
    event.xmotion.same_screen = True;
    event.xmotion.time = CurrentTime;
    XSendEvent(d, w, False, PointerMotionMask, &event);
    XFlush(d);
    return 0;
}

static int send_key(const char *name, const char *keysym_name)
{
    Window w = require_window(name);
    KeySym sym = XStringToKeysym(keysym_name);
    if (sym == NoSymbol && keysym_name[0] && !keysym_name[1])
        sym = (KeySym)(unsigned char)keysym_name[0];
    if (sym == NoSymbol) {
        fprintf(stderr, "unknown keysym: %s\n", keysym_name);
        return 1;
    }
    KeyCode code = XKeysymToKeycode(d, sym);
    XEvent event = {0};
    event.type = KeyPress;
    event.xkey.window = w;
    event.xkey.root = root;
    event.xkey.keycode = code;
    event.xkey.same_screen = True;
    event.xkey.time = CurrentTime;
    XSendEvent(d, w, False, KeyPressMask, &event);
    XFlush(d);
    return 0;
}

static int print_props(const char *name)
{
    Window w = require_window(name);
    XWindowAttributes attr;
    XGetWindowAttributes(d, w, &attr);
    printf("window=0x%lx x=%d y=%d width=%d height=%d map=%s\n",
           w, attr.x, attr.y, attr.width, attr.height,
           attr.map_state == IsViewable ? "viewable" :
           attr.map_state == IsUnmapped ? "unmapped" : "unviewable");
    Atom *values;
    unsigned long count;
    const char *lists[] = {"_NET_WM_WINDOW_TYPE", "_NET_WM_STATE"};
    for (int i = 0; i < 2; i++) {
        printf("%s=", lists[i]);
        if (get_atoms(w, lists[i], &values, &count)) {
            for (unsigned long j = 0; j < count; j++) {
                char *atom_name = XGetAtomName(d, values[j]);
                printf("%s%s", j ? "," : "",
                       atom_name ? atom_name : "?");
                if (atom_name)
                    XFree(atom_name);
            }
            XFree(values);
        }
        printf("\n");
    }
    Atom type;
    int format;
    unsigned long after;
    unsigned char *data = NULL;
    printf("_NET_WM_STRUT_PARTIAL=");
    if (XGetWindowProperty(d, w, atom("_NET_WM_STRUT_PARTIAL"), 0, 12,
                           False, XA_CARDINAL, &type, &format, &count,
                           &after, &data) == Success && data) {
        for (unsigned long i = 0; i < count; i++)
            printf("%s%lu", i ? "," : "",
                   ((unsigned long *)data)[i]);
    }
    if (data)
        XFree(data);
    printf("\n_NET_WM_DESKTOP=%ld\n",
           get_cardinal(w, "_NET_WM_DESKTOP", -2));
    return 0;
}

static int print_rootprop(const char *name)
{
    Atom type;
    int format;
    unsigned long count, after;
    unsigned char *data = NULL;
    if (XGetWindowProperty(d, root, atom(name), 0, 16, False,
                           AnyPropertyType, &type, &format, &count,
                           &after, &data) != Success || !data) {
        printf("%s=\n", name);
        return 0;
    }
    printf("%s=", name);
    for (unsigned long i = 0; i < count; i++)
        printf("%s%lu", i ? "," : "", ((unsigned long *)data)[i]);
    printf("\n");
    XFree(data);
    return 0;
}

static int print_shape(const char *name)
{
#ifdef AURORA_HAVE_XSHAPE
    Window w = require_window(name);
    int count = 0, ordering = 0;
    XRectangle *rects =
        XShapeGetRectangles(d, w, ShapeBounding, &count, &ordering);
    printf("bounding_rects=%d", count);
    if (rects)
        XFree(rects);
    rects = XShapeGetRectangles(d, w, ShapeInput, &count, &ordering);
    printf(" input_rects=%d\n", count);
    if (rects)
        XFree(rects);
    return 0;
#else
    (void)name;
    puts("bounding_rects=0 input_rects=0");
    return 0;
#endif
}

static int run_client(const char *title, const char *class_name)
{
    Window w = XCreateSimpleWindow(d, root, 200, 150, 480, 320, 0,
                                   0x333333, 0x222244);
    XStoreName(d, w, title);
    XClassHint hint = {(char *)class_name, (char *)class_name};
    XSetClassHint(d, w, &hint);
    Atom protocols = atom("WM_DELETE_WINDOW");
    XSetWMProtocols(d, w, &protocols, 1);
    XSelectInput(d, w, ExposureMask | StructureNotifyMask);
    XMapWindow(d, w);
    XFlush(d);
    printf("CLIENT 0x%lx\n", w);
    fflush(stdout);
    for (;;) {
        XEvent event;
        XNextEvent(d, &event);
        if (event.type == ClientMessage &&
            (Atom)event.xclient.data.l[0] == protocols)
            return 0;
        if (event.type == DestroyNotify)
            return 0;
    }
}

int main(int argc, char **argv)
{
    d = XOpenDisplay(NULL);
    if (!d) {
        fprintf(stderr, "cannot open display\n");
        return 1;
    }
    root = RootWindow(d, DefaultScreen(d));
    if (argc >= 2 && !strcmp(argv[1], "wm"))
        return run_wm();
    if (argc >= 5 && !strcmp(argv[1], "click"))
        return send_click(argv[2], atoi(argv[3]), atoi(argv[4]),
                          argc >= 6 ? atoi(argv[5]) : 1);
    if (argc >= 5 && !strcmp(argv[1], "motion"))
        return send_motion(argv[2], atoi(argv[3]), atoi(argv[4]));
    if (argc >= 4 && !strcmp(argv[1], "key"))
        return send_key(argv[2], argv[3]);
    if (argc >= 3 && !strcmp(argv[1], "props"))
        return print_props(argv[2]);
    if (argc >= 3 && !strcmp(argv[1], "rootprop"))
        return print_rootprop(argv[2]);
    if (argc >= 3 && !strcmp(argv[1], "shape"))
        return print_shape(argv[2]);
    if (argc >= 4 && !strcmp(argv[1], "client"))
        return run_client(argv[2], argv[3]);
    fprintf(stderr, "usage: %s wm|click|motion|key|props|rootprop|"
                    "shape|client ...\n", argv[0]);
    return 2;
}
