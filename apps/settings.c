/*
 * Aurora Settings: native settings window (0.22 first slice).
 *
 * Click a row to cycle its value, Apply writes all changes as one
 * validated transaction with rollback, then asks the running
 * shell to reload. No system configuration is touched.
 */
#include "settings.h"

#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

typedef struct {
    const char *key;
    const char *label;
    const char *values[5];
    int count;
    int selected;
} row;

static row rows[] = {
    {"theme", "Theme", {"dark", "light"}, 2, 0},
    {"profile", "Profile", {"balanced", "lite", "ultra"}, 3, 0},
    {"wallpaper", "Wallpaper mode",
     {"fill", "fit", "stretch", "center"}, 4, 0},
    {"motion", "Motion", {"on", "off"}, 2, 0},
    {"widgets", "Desktop widgets", {"on", "off"}, 2, 0},
    {"dnd", "Do not disturb", {"off", "on"}, 2, 0},
    {"toolkit-integration", "GTK/Qt integration", {"off", "on"}, 2, 0},
};
#define ROW_COUNT (sizeof rows / sizeof *rows)
#define WIDTH 420
#define ROW_HEIGHT 44
#define HEADER 56
#define FOOTER 56

static void load_rows(void)
{
    for (size_t i = 0; i < ROW_COUNT; i++) {
        char value[32];
        if (settings_read(rows[i].key, value, sizeof value))
            for (int j = 0; j < rows[i].count; j++)
                if (!strcmp(value, rows[i].values[j]))
                    rows[i].selected = j;
    }
}

static void notify_shell(void)
{
    const char *runtime = getenv("AURORA_IPC_RUNTIME");
    if (!runtime)
        runtime = getenv("XDG_RUNTIME_DIR");
    if (!runtime)
        return;
    char path[512];
    snprintf(path, sizeof path, "%s/aurora-native/control.sock",
             runtime);
    int fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0)
        return;
    struct sockaddr_un address = {.sun_family = AF_UNIX};
    if (strlen(path) >= sizeof address.sun_path) {
        close(fd);
        return;
    }
    strcpy(address.sun_path, path);
    if (connect(fd, (struct sockaddr *)&address, sizeof address) ==
        0) {
        const char command[] = "reload-settings\n";
        if (write(fd, command, sizeof command - 1) < 0) {
        }
    }
    close(fd);
}

static bool apply_rows(void)
{
    const char *keys[ROW_COUNT];
    const char *values[ROW_COUNT];
    for (size_t i = 0; i < ROW_COUNT; i++) {
        keys[i] = rows[i].key;
        values[i] = rows[i].values[rows[i].selected];
    }
    if (!settings_apply(keys, values, ROW_COUNT))
        return false;
    notify_shell();
    return true;
}

int main(void)
{
    Display *display = XOpenDisplay(NULL);
    if (!display) {
        fprintf(stderr, "aurora-settings-app: no display\n");
        return 1;
    }
    load_rows();
    int screen = DefaultScreen(display);
    int height = HEADER + (int)ROW_COUNT * ROW_HEIGHT + FOOTER;
    Window window = XCreateSimpleWindow(
        display, RootWindow(display, screen), 0, 0, WIDTH, height, 0,
        BlackPixel(display, screen), 0x171126);
    XStoreName(display, window, "Aurora Settings");
    XClassHint hint = {"aurora-settings-app", "AuroraSettings"};
    XSetClassHint(display, window, &hint);
    XSelectInput(display, window,
                 ExposureMask | ButtonPressMask | StructureNotifyMask);
    Atom delete_atom = XInternAtom(display, "WM_DELETE_WINDOW", False);
    XSetWMProtocols(display, window, &delete_atom, 1);
    GC gc = XCreateGC(display, window, 0, NULL);
    XMapWindow(display, window);

    const char *status = "Click a row to change it";
    for (;;) {
        XEvent event;
        XNextEvent(display, &event);
        if (event.type == ClientMessage &&
            (Atom)event.xclient.data.l[0] == delete_atom)
            break;
        if (event.type == ButtonPress) {
            int x = event.xbutton.x, y = event.xbutton.y;
            if (y >= HEADER && y < HEADER + (int)ROW_COUNT * ROW_HEIGHT) {
                size_t i = (size_t)(y - HEADER) / ROW_HEIGHT;
                rows[i].selected =
                    (rows[i].selected + 1) % rows[i].count;
                status = "Unsaved changes";
            } else if (y >= height - FOOTER) {
                if (x < WIDTH / 2) {
                    status = apply_rows() ? "Applied" : "Apply failed";
                } else {
                    break;
                }
            }
        }
        if (event.type == Expose || event.type == ButtonPress) {
            XSetForeground(display, gc, 0x171126);
            XFillRectangle(display, window, gc, 0, 0, WIDTH, height);
            XSetForeground(display, gc, 0xffffff);
            XDrawString(display, window, gc, 20, 34, "Aurora Settings",
                        15);
            for (size_t i = 0; i < ROW_COUNT; i++) {
                int y = HEADER + (int)i * ROW_HEIGHT;
                XSetForeground(display, gc, 0x2a1b47);
                XFillRectangle(display, window, gc, 16, y + 4,
                               WIDTH - 32, ROW_HEIGHT - 8);
                XSetForeground(display, gc, 0xffffff);
                XDrawString(display, window, gc, 28, y + 27,
                            rows[i].label,
                            (int)strlen(rows[i].label));
                const char *value = rows[i].values[rows[i].selected];
                XDrawString(display, window, gc, WIDTH - 130, y + 27,
                            value, (int)strlen(value));
            }
            int fy = height - FOOTER;
            XSetForeground(display, gc, 0x9853e7);
            XFillRectangle(display, window, gc, 16, fy + 8,
                           WIDTH / 2 - 24, 40);
            XSetForeground(display, gc, 0x2a1b47);
            XFillRectangle(display, window, gc, WIDTH / 2 + 8, fy + 8,
                           WIDTH / 2 - 24, 40);
            XSetForeground(display, gc, 0xffffff);
            XDrawString(display, window, gc, 36, fy + 33, "Apply", 5);
            XDrawString(display, window, gc, WIDTH / 2 + 28, fy + 33,
                        "Close", 5);
            XDrawString(display, window, gc, WIDTH - 190, 34, status,
                        (int)strlen(status));
            XFlush(display);
        }
    }
    XFreeGC(display, gc);
    XDestroyWindow(display, window);
    XCloseDisplay(display);
    return 0;
}
