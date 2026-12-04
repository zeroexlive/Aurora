/*
 * Aurora Settings: native settings window (0.22 first slice).
 *
 * Click a row to cycle its value, Apply writes all changes as one
 * validated transaction with rollback, then asks the running
 * shell to reload. No system configuration is touched.
 */
#include "settings.h"
#include "display.h"
#include "ui_scale.h"
#include "../platform/x11/display_query.h"

#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <dirent.h>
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
    int page; /* 0 general, 1 privacy */
} row;

static row rows[] = {
    {"theme", "Theme", {"dark", "light"}, 2, 0, 0},
    {"accent", "Accent",
     {"auto", "9853e7", "3a86ff", "2ec4b6", "ff7b54"}, 5, 0, 0},
    {"profile", "Profile", {"balanced", "lite", "ultra"}, 3, 0, 0},
    {"wallpaper", "Wallpaper mode",
     {"fill", "fit", "stretch", "center"}, 4, 0, 0},
    {"motion", "Motion", {"on", "off"}, 2, 0, 0},
    {"widgets", "Desktop widgets", {"on", "off"}, 2, 0, 0},
    {"dnd", "Do not disturb", {"off", "on"}, 2, 0, 1},
    {"toolkit-integration", "GTK/Qt integration", {"off", "on"}, 2, 0, 1},
    {"screensaver", "Screen blank (min)",
     {"off", "5", "10", "30"}, 4, 0, 2},
    {"pointer-speed", "Pointer speed",
     {"normal", "slow", "fast"}, 3, 0, 3},
    {"key-repeat", "Key repeat", {"on", "off"}, 2, 0, 3},
    {"idle-action", "Idle action", {"off", "suspend"}, 2, 0, 3},
};
static const char *pages[] = {"General", "Privacy", "Display",
                              "Input",   "Keys",    "Network",
                              "Audio",   "About"};
#define PAGE_COUNT 8
static int current_page;
#define ROW_COUNT (sizeof rows / sizeof *rows)
#define WIDTH 420
#define ROW_HEIGHT 44
#define HEADER 64
#define FOOTER 56
static int scale = 100;
static int sc(int v) { return aurora_scale_px(scale, v); }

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
    scale = aurora_ui_scale_percent(display);
    int height = HEADER + 6 * ROW_HEIGHT + FOOTER;
    Window window = XCreateSimpleWindow(
        display, RootWindow(display, screen), 0, 0, sc(WIDTH), sc(height), 0,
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
            int x = aurora_logical_px(scale, event.xbutton.x);
            int y = aurora_logical_px(scale, event.xbutton.y);
            if (y >= 28 && y < HEADER && x >= 16) {
                int page = (x - 16) / 50;
                if (page >= 0 && page < PAGE_COUNT)
                    current_page = page;
            } else if (y >= HEADER &&
                       y < HEADER + 6 * ROW_HEIGHT &&
                       current_page < 4) {
                int slot = (y - HEADER) / ROW_HEIGHT;
                int seen = 0;
                for (size_t i = 0; i < ROW_COUNT; i++) {
                    if (rows[i].page != current_page)
                        continue;
                    if (seen++ == slot) {
                        rows[i].selected =
                            (rows[i].selected + 1) % rows[i].count;
                        status = "Unsaved changes";
                    }
                }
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
            XFillRectangle(display, window, gc, sc(0), sc(0), sc(WIDTH), sc(height));
            XSetForeground(display, gc, 0xffffff);
            XDrawString(display, window, gc, sc(20), sc(20), "Aurora Settings",
                        15);
            for (int page = 0; page < PAGE_COUNT; page++) {
                XSetForeground(display, gc,
                               page == current_page ? 0x9853e7
                                                    : 0x2a1b47);
                XFillRectangle(display, window, gc, sc(16 + page * 50), sc(28), sc(46), sc(28));
                XSetForeground(display, gc, 0xffffff);
                XDrawString(display, window, gc, sc(20 + page * 50), sc(46),
                            pages[page], (int)strlen(pages[page]));
            }
            if (current_page == 2) {
                display_layout layout;
                char info[128];
                if (display_query_x11(display,
                                      RootWindow(display, screen),
                                      &layout)) {
                    const display_output *primary =
                        display_primary(&layout);
                    int dpi = display_output_dpi(primary);
                    snprintf(info, sizeof info,
                             "Outputs %zu  Primary %dx%d+%d+%d",
                             layout.count, primary->width,
                             primary->height, primary->x, primary->y);
                    XSetForeground(display, gc, 0xffffff);
                    XDrawString(display, window, gc, sc(20), sc(HEADER + 4 * ROW_HEIGHT), info,
                                (int)strlen(info));
                    snprintf(info, sizeof info,
                             "DPI %d  Scale %d%%  Depth %d", dpi,
                             display_scale_percent(dpi),
                             DefaultDepth(display, screen));
                    XDrawString(display, window, gc, sc(20), sc(HEADER + 4 * ROW_HEIGHT + 24), info,
                                (int)strlen(info));
                }
            }
            if (current_page == 4) {
                static const char *shortcuts[] = {
                    "Escape        Close launcher / popup",
                    "Enter         Launch selected app",
                    "Page Up/Down  Launcher pages",
                    "Backspace     Edit launcher search",
                    "Right-click   Pin / unpin dock apps",
                    "aurora-ctl    mission, launcher, toggle",
                };
                XSetForeground(display, gc, 0xffffff);
                for (size_t i = 0;
                     i < sizeof shortcuts / sizeof *shortcuts; i++)
                    XDrawString(display, window, gc, sc(20), sc(HEADER + 30 + (int)i * 28),
                                shortcuts[i],
                                (int)strlen(shortcuts[i]));
            }
            if (current_page == 5) {
                XSetForeground(display, gc, 0xffffff);
                DIR *dir = opendir("/sys/class/net");
                int line = 0;
                if (dir) {
                    struct dirent *entry;
                    while ((entry = readdir(dir)) != NULL &&
                           line < 6) {
                        if (entry->d_name[0] == '.')
                            continue;
                        char path[512], state[32] = "?";
                        snprintf(path, sizeof path,
                                 "/sys/class/net/%s/operstate",
                                 entry->d_name);
                        FILE *f = fopen(path, "r");
                        if (f) {
                            if (!fgets(state, sizeof state, f))
                                strcpy(state, "?");
                            fclose(f);
                            state[strcspn(state, "\n")] = '\0';
                        }
                        char info[320];
                        snprintf(info, sizeof info, "%s  %s",
                                 entry->d_name, state);
                        XDrawString(display, window, gc, sc(20), sc(HEADER + 30 + line * 28), info,
                                    (int)strlen(info));
                        line++;
                    }
                    closedir(dir);
                }
                if (!line)
                    XDrawString(display, window, gc, sc(20), sc(HEADER + 30),
                                "No network interfaces found", 27);
            }
            if (current_page == 6) {
                XSetForeground(display, gc, 0xffffff);
                FILE *f = fopen("/proc/asound/cards", "r");
                if (f) {
                    char line_text[96];
                    int line = 0;
                    while (line < 6 &&
                           fgets(line_text, sizeof line_text, f)) {
                        line_text[strcspn(line_text, "\n")] = '\0';
                        XDrawString(display, window, gc, sc(20), sc(HEADER + 30 + line * 28),
                                    line_text,
                                    (int)strlen(line_text));
                        line++;
                    }
                    fclose(f);
                } else {
                    XDrawString(display, window, gc, sc(20), sc(HEADER + 30),
                                "No audio devices detected", 25);
                }
                XDrawString(display, window, gc, sc(20), sc(HEADER + 30 + 6 * 28),
                            "Volume is in the control center", 31);
            }
            if (current_page == 7) {
                XSetForeground(display, gc, 0xffffff);
                XDrawString(display, window, gc, sc(20), sc(HEADER + 30),
                            "Aurora Native 0.22 (alpha)", 26);
                XDrawString(display, window, gc, sc(20), sc(HEADER + 58),
                            "Settings schema version 1", 25);
                XDrawString(display, window, gc, sc(20), sc(HEADER + 86),
                            "Independent lightweight Linux desktop", 37);
            }
            int slot = 0;
            for (size_t i = 0; i < ROW_COUNT; i++) {
                if (rows[i].page != current_page)
                    continue;
                int y = HEADER + slot++ * ROW_HEIGHT;
                XSetForeground(display, gc, 0x2a1b47);
                XFillRectangle(display, window, gc, sc(16), sc(y + 4), sc(WIDTH - 32), sc(ROW_HEIGHT - 8));
                XSetForeground(display, gc, 0xffffff);
                XDrawString(display, window, gc, sc(28), sc(y + 27),
                            rows[i].label,
                            (int)strlen(rows[i].label));
                const char *value = rows[i].values[rows[i].selected];
                XDrawString(display, window, gc, sc(WIDTH - 130), sc(y + 27),
                            value, (int)strlen(value));
            }
            int fy = height - FOOTER;
            XSetForeground(display, gc, 0x9853e7);
            XFillRectangle(display, window, gc, sc(16), sc(fy + 8), sc(WIDTH / 2 - 24), sc(40));
            XSetForeground(display, gc, 0x2a1b47);
            XFillRectangle(display, window, gc, sc(WIDTH / 2 + 8), sc(fy + 8), sc(WIDTH / 2 - 24), sc(40));
            XSetForeground(display, gc, 0xffffff);
            XDrawString(display, window, gc, sc(36), sc(fy + 33), "Apply", 5);
            XDrawString(display, window, gc, sc(WIDTH / 2 + 28), sc(fy + 33),
                        "Close", 5);
            XDrawString(display, window, gc, sc(20), sc(height - FOOTER - 8), status,
                        (int)strlen(status));
            XFlush(display);
        }
    }
    XFreeGC(display, gc);
    XDestroyWindow(display, window);
    XCloseDisplay(display);
    return 0;
}
