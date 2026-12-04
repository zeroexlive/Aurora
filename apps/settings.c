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
#include "font.h"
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
#include <strings.h>

typedef struct {
    const char *key;
    const char *label;
    const char *values[16];
    int count;
    int selected;
    int page; /* 0 general, 1 appearance, 2 privacy, 3 display, 4 input */
} row;

static row rows[] = {
    {"profile", "Profile", {"balanced", "lite", "ultra"}, 3, 0, 0},
    {"wallpaper", "Wallpaper mode",
     {"fill", "fit", "stretch", "center"}, 4, 0, 0},
    {"motion", "Motion", {"on", "off"}, 2, 0, 0},
    {"widgets", "Desktop widgets", {"on", "off"}, 2, 0, 0},
    {"desktop-icons", "Desktop icons", {"on", "off"}, 2, 0, 0},
    {"theme", "Theme", {"light", "dark"}, 2, 0, 1},
    {"accent", "Accent",
     {"auto", "9853e7", "3a86ff", "2ec4b6", "ff7b54"}, 5, 0, 1},
    {"icon-theme", "Icon theme", {"hicolor"}, 1, 0, 1},
    {"gtk-theme", "GTK theme", {"Adwaita"}, 1, 0, 1},
    {"cursor-theme", "Cursor theme", {"default"}, 1, 0, 1},
    {"font", "Font", {"Sans"}, 1, 0, 1},
    {"wallpaper-path", "Wallpaper", {""}, 1, 0, 1},
    {"dnd", "Do not disturb", {"off", "on"}, 2, 0, 2},
    {"toolkit-integration", "GTK/Qt integration", {"off", "on"}, 2, 0, 2},
    {"screensaver", "Screen blank (min)",
     {"off", "5", "10", "30"}, 4, 0, 3},
    {"pointer-speed", "Pointer speed",
     {"normal", "slow", "fast"}, 3, 0, 4},
    {"key-repeat", "Key repeat", {"on", "off"}, 2, 0, 4},
    {"idle-action", "Idle action", {"off", "suspend"}, 2, 0, 4},
};
static const char *pages[] = {"General", "Theme",   "Privacy",
                              "Display", "Input",   "Keys",
                              "Network", "Audio",   "About"};
#define PAGE_COUNT 9
static int current_page;
#define ROW_COUNT (sizeof rows / sizeof *rows)
#define WIDTH 560
#define ROW_HEIGHT 44
#define HEADER 64
#define FOOTER 56
static int scale = 100;
static int sc(int v) { return aurora_scale_px(scale, v); }
static bool dark_theme;
static unsigned long bg_color(void) { return dark_theme ? bg_color() : 0xf3eefc; }
static unsigned long row_color(void) { return dark_theme ? row_color() : 0xe0d3f4; }
static unsigned long text_color(void) { return dark_theme ? 0xffffff : 0x241739; }
/* Route every label through Xft when available. The GC foreground
 * carries the intended RGB on TrueColor visuals. */
static int draw_string(Display *d, Drawable w, GC gc, int x, int y,
                       const char *text, int length)
{
    char buf[512];
    if (length < 0)
        length = 0;
    if (length >= (int)sizeof buf)
        length = (int)sizeof buf - 1;
    memcpy(buf, text, (size_t)length);
    buf[length] = '\0';
    XGCValues values;
    if (XGetGCValues(d, gc, GCForeground, &values)) {
        Visual *visual = DefaultVisual(d, DefaultScreen(d));
        unsigned long masks[3] = {visual->red_mask, visual->green_mask,
                                  visual->blue_mask};
        uint32_t rgb = 0;
        for (int i = 0; i < 3; i++) {
            unsigned long mask = masks[i];
            int shift = 0;
            while (mask && !(mask & 1)) {
                mask >>= 1;
                shift++;
            }
            unsigned channel = mask ? (unsigned)(((values.foreground >> shift) & mask) * 255 / mask) : 0;
            rgb |= channel << (16 - 8 * i);
        }
        if (aurora_font_draw(d, w, x, y, sc(13), rgb, buf))
            return length;
    }
    return (XDrawString)(d, w, gc, x, y, text, length);
}
#define XDrawString draw_string

/* Installed third-party appearance assets, scanned from the
 * standard user/system locations aurora-appearance installs to. */
static char dyn_storage[5][16][512];
static int dyn_count[5];

static bool path_exists(const char *path)
{
    return access(path, F_OK) == 0;
}

static void dyn_add(int slot, const char *value)
{
    if (!value || !*value || dyn_count[slot] >= 16)
        return;
    for (int i = 0; i < dyn_count[slot]; i++)
        if (!strcmp(dyn_storage[slot][i], value))
            return;
    snprintf(dyn_storage[slot][dyn_count[slot]++], 512, "%s", value);
}

static void scan_themes(int slot, const char *base, const char *marker)
{
    DIR *dir = opendir(base);
    if (!dir)
        return;
    struct dirent *entry;
    while ((entry = readdir(dir)) != NULL) {
        if (entry->d_name[0] == '.')
            continue;
        char path[1024];
        if (marker) {
            snprintf(path, sizeof path, "%s/%s/%s", base,
                     entry->d_name, marker);
            if (!path_exists(path)) {
                /* GTK themes may ship any of gtk-2.0/3.0/4.0. */
                bool any = false;
                const char *alts[] = {"gtk-2.0", "gtk-3.0", "gtk-4.0",
                                      "cursors", "index.theme"};
                for (size_t a = 0; a < sizeof alts / sizeof *alts; a++) {
                    if (!strcmp(marker, "gtk-3.0") &&
                        strncmp(alts[a], "gtk-", 4))
                        continue;
                    if (!strcmp(marker, "cursors") &&
                        strcmp(alts[a], "cursors") &&
                        strcmp(alts[a], "index.theme"))
                        continue;
                    snprintf(path, sizeof path, "%s/%s/%s", base,
                             entry->d_name, alts[a]);
                    if (path_exists(path)) {
                        any = true;
                        break;
                    }
                }
                if (!any)
                    continue;
            }
        }
        dyn_add(slot, entry->d_name);
    }
    closedir(dir);
}

static bool has_suffix(const char *name, const char *suffix)
{
    size_t n = strlen(name), m = strlen(suffix);
    return n > m && !strcasecmp(name + n - m, suffix);
}

static void scan_files(int slot, const char *base, int depth,
                       bool fonts)
{
    DIR *dir = opendir(base);
    if (!dir)
        return;
    struct dirent *entry;
    while ((entry = readdir(dir)) != NULL) {
        if (entry->d_name[0] == '.')
            continue;
        char path[1024];
        snprintf(path, sizeof path, "%s/%s", base, entry->d_name);
        if (fonts && (has_suffix(entry->d_name, ".ttf") ||
                      has_suffix(entry->d_name, ".otf") ||
                      has_suffix(entry->d_name, ".ttc"))) {
            char family[256];
            snprintf(family, sizeof family, "%s", entry->d_name);
            char *dot = strrchr(family, '.');
            if (dot)
                *dot = '\0';
            for (char *c = family; *c; c++)
                if (*c == '-' || *c == '_')
                    *c = ' ';
            dyn_add(slot, family);
        } else if (!fonts &&
                   (has_suffix(entry->d_name, ".png") ||
                    has_suffix(entry->d_name, ".jpg") ||
                    has_suffix(entry->d_name, ".jpeg"))) {
            dyn_add(slot, path);
        } else if (depth > 0) {
            scan_files(slot, path, depth - 1, fonts);
        }
    }
    closedir(dir);
}

static void init_appearance_rows(void)
{
    const char *home = getenv("HOME");
    const char *data = getenv("XDG_DATA_HOME");
    char base[1024];
    const char *slots_keys[] = {"icon-theme", "gtk-theme",
                                "cursor-theme", "font",
                                "wallpaper-path"};
    if (data && data[0] == '/') {
        snprintf(base, sizeof base, "%s/icons", data);
        scan_themes(0, base, "index.theme");
        snprintf(base, sizeof base, "%s/themes", data);
        scan_themes(1, base, "gtk-3.0");
        scan_themes(2, base, "cursors");
        snprintf(base, sizeof base, "%s/fonts", data);
        scan_files(3, base, 1, true);
        snprintf(base, sizeof base, "%s/backgrounds/aurora", data);
        scan_files(4, base, 0, false);
    } else if (home && home[0] == '/') {
        snprintf(base, sizeof base, "%s/.local/share/icons", home);
        scan_themes(0, base, "index.theme");
        snprintf(base, sizeof base, "%s/.local/share/themes", home);
        scan_themes(1, base, "gtk-3.0");
        scan_themes(2, base, "cursors");
        snprintf(base, sizeof base, "%s/.local/share/fonts", home);
        scan_files(3, base, 1, true);
        snprintf(base, sizeof base,
                 "%s/.local/share/backgrounds/aurora", home);
        scan_files(4, base, 0, false);
    }
    if (home && home[0] == '/') {
        snprintf(base, sizeof base, "%s/.icons", home);
        scan_themes(0, base, "index.theme");
        snprintf(base, sizeof base, "%s/.themes", home);
        scan_themes(1, base, "gtk-3.0");
        scan_themes(2, base, "cursors");
    }
    scan_themes(0, "/usr/share/icons", "index.theme");
    scan_themes(1, "/usr/share/themes", "gtk-3.0");
    scan_themes(2, "/usr/share/themes", "cursors");
    scan_files(3, "/usr/share/fonts", 2, true);
    scan_files(4, "/usr/share/backgrounds", 0, false);

    for (int slot = 0; slot < 5; slot++) {
        /* Current selection first so Apply never clobbers it. */
        char current[SETTINGS_VALUE_MAX];
        if (settings_read(slots_keys[slot], current, sizeof current)) {
            /* Rotate current to front. */
            int found = -1;
            for (int i = 0; i < dyn_count[slot]; i++)
                if (!strcmp(dyn_storage[slot][i], current))
                    found = i;
            if (found > 0) {
                char tmp[512];
                snprintf(tmp, sizeof tmp, "%s",
                         dyn_storage[slot][found]);
                memmove(&dyn_storage[slot][1], &dyn_storage[slot][0],
                        (size_t)found * sizeof dyn_storage[slot][0]);
                snprintf(dyn_storage[slot][0], 512, "%s", tmp);
            } else if (found < 0 && dyn_count[slot] < 16) {
                memmove(&dyn_storage[slot][1], &dyn_storage[slot][0],
                        (size_t)dyn_count[slot] *
                            sizeof dyn_storage[slot][0]);
                snprintf(dyn_storage[slot][0], 512, "%.511s", current);
                dyn_count[slot]++;
            }
        }
        for (size_t i = 0; i < ROW_COUNT; i++) {
            if (strcmp(rows[i].key, slots_keys[slot]))
                continue;
            if (dyn_count[slot] > 0) {
                rows[i].count = dyn_count[slot];
                for (int j = 0; j < dyn_count[slot]; j++)
                    rows[i].values[j] = dyn_storage[slot][j];
            }
        }
    }
}

static void load_rows(void)
{
    init_appearance_rows();
    for (size_t i = 0; i < ROW_COUNT; i++) {
        char value[SETTINGS_VALUE_MAX];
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
    size_t count = 0;
    for (size_t i = 0; i < ROW_COUNT; i++) {
        if (!rows[i].values[rows[i].selected][0])
            continue;
        keys[count] = rows[i].key;
        values[count] = rows[i].values[rows[i].selected];
        count++;
    }
    if (!settings_apply(keys, values, count))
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
    {
        char theme[16];
        dark_theme = settings_read("theme", theme, sizeof theme) &&
                     !strcmp(theme, "dark");
    }
    int screen = DefaultScreen(display);
    scale = aurora_ui_scale_percent(display);
    int height = HEADER + 7 * ROW_HEIGHT + FOOTER;
    Window window = XCreateSimpleWindow(
        display, RootWindow(display, screen), sc(80), sc(80), sc(WIDTH), sc(height), 0,
        BlackPixel(display, screen), bg_color());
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
                int page = (x - 16) / 58;
                if (page >= 0 && page < PAGE_COUNT)
                    current_page = page;
            } else if (y >= HEADER &&
                       y < HEADER + 7 * ROW_HEIGHT &&
                       current_page < 5) {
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
            XSetForeground(display, gc, bg_color());
            XFillRectangle(display, window, gc, sc(0), sc(0), sc(WIDTH), sc(height));
            XSetForeground(display, gc, text_color());
            XDrawString(display, window, gc, sc(20), sc(20), "Aurora Settings",
                        15);
            for (int page = 0; page < PAGE_COUNT; page++) {
                XSetForeground(display, gc,
                               page == current_page ? 0x8f4ae0
                                                    : row_color());
                XFillRectangle(display, window, gc, sc(16 + page * 58), sc(28), sc(54), sc(28));
                XSetForeground(display, gc,
                               page == current_page ? 0xffffff
                                                    : text_color());
                XDrawString(display, window, gc, sc(20 + page * 58), sc(46),
                            pages[page], (int)strlen(pages[page]));
            }
            if (current_page == 3) {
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
                    XSetForeground(display, gc, text_color());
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
            if (current_page == 5) {
                static const char *shortcuts[] = {
                    "Escape        Close launcher / popup",
                    "Enter         Launch selected app",
                    "Page Up/Down  Launcher pages",
                    "Backspace     Edit launcher search",
                    "Right-click   Pin / unpin dock apps",
                    "aurora-ctl    mission, launcher, toggle",
                };
                XSetForeground(display, gc, text_color());
                for (size_t i = 0;
                     i < sizeof shortcuts / sizeof *shortcuts; i++)
                    XDrawString(display, window, gc, sc(20), sc(HEADER + 30 + (int)i * 28),
                                shortcuts[i],
                                (int)strlen(shortcuts[i]));
            }
            if (current_page == 6) {
                XSetForeground(display, gc, text_color());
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
            if (current_page == 7) {
                XSetForeground(display, gc, text_color());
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
            if (current_page == 8) {
                XSetForeground(display, gc, text_color());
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
                XSetForeground(display, gc, row_color());
                XFillRectangle(display, window, gc, sc(16), sc(y + 4), sc(WIDTH - 32), sc(ROW_HEIGHT - 8));
                XSetForeground(display, gc, text_color());
                XDrawString(display, window, gc, sc(28), sc(y + 27),
                            rows[i].label,
                            (int)strlen(rows[i].label));
                const char *value = rows[i].values[rows[i].selected];
                const char *slash = strrchr(value, '/');
                if (slash)
                    value = slash + 1;
                char shown[32];
                snprintf(shown, sizeof shown, "%s",
                         value[0] ? value : "(default)");
                XDrawString(display, window, gc, sc(WIDTH - 170), sc(y + 27),
                            shown, (int)strlen(shown));
            }
            int fy = height - FOOTER;
            XSetForeground(display, gc, 0x8f4ae0);
            XFillRectangle(display, window, gc, sc(16), sc(fy + 8), sc(WIDTH / 2 - 24), sc(40));
            XSetForeground(display, gc, row_color());
            XFillRectangle(display, window, gc, sc(WIDTH / 2 + 8), sc(fy + 8), sc(WIDTH / 2 - 24), sc(40));
            XSetForeground(display, gc, 0xffffff);
            XDrawString(display, window, gc, sc(36), sc(fy + 33), "Apply", 5);
            XSetForeground(display, gc, text_color());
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
