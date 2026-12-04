/*
 * Aurora Settings: native settings window (0.22 first slice).
 *
 * Click a row to cycle its value, Apply writes all changes as one
 * validated transaction with rollback, then asks the running
 * shell to reload. No system configuration is touched.
 */
#include "settings.h"
#include "palette.h"
#include "mimeapps.h"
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
#include <sys/stat.h>
#include <sys/wait.h>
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
     {"fill", "fit", "stretch", "center", "solid", "gradient"}, 6, 0, 0},
    {"motion", "Motion", {"on", "off"}, 2, 0, 0},
    {"widgets", "Desktop widgets", {"on", "off"}, 2, 0, 0},
    {"desktop-icons", "Desktop icons", {"on", "off"}, 2, 0, 0},
    {"wallpaper-slideshow", "Slideshow (min)",
     {"off", "5", "15", "30", "60"}, 5, 0, 0},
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
    {"notification-history", "Notification history", {"on", "off"}, 2, 0, 2},
    {"screensaver", "Screen blank (min)",
     {"off", "5", "10", "30"}, 4, 0, 3},
    {"screensaver-mode", "Screensaver", {"off", "clock"}, 2, 0, 3},
    {"pointer-speed", "Pointer speed",
     {"normal", "slow", "fast"}, 3, 0, 4},
    {"key-repeat", "Key repeat", {"on", "off"}, 2, 0, 4},
    {"idle-action", "Idle action", {"off", "suspend"}, 2, 0, 4},
    {"keyboard-layout", "Keyboard layout",
     {"us", "ir", "de", "fr", "es", "ru", "ara", "tr"}, 8, 0, 4},
    {"panel-position", "Panel position", {"top", "bottom"}, 2, 0, 8},
    {"dock-size", "Dock size",
     {"small", "normal", "large"}, 3, 1, 8},
    {"dock-autohide", "Dock autohide", {"off", "on"}, 2, 0, 8},
    {"panel-clock", "Panel clock", {"24h", "12h"}, 2, 0, 8},
    {"taskbar", "Taskbar buttons", {"on", "off"}, 2, 0, 8},
    {"mime:0", "Web browser", {"(none found)"}, 1, 0, 9},
    {"mime:1", "Mail", {"(none found)"}, 1, 0, 9},
    {"mime:2", "File manager", {"(none found)"}, 1, 0, 9},
    {"mime:3", "Text editor", {"(none found)"}, 1, 0, 9},
    {"mime:4", "Images", {"(none found)"}, 1, 0, 9},
    {"mime:5", "PDF documents", {"(none found)"}, 1, 0, 9},
    {"mime:6", "Audio / video", {"(none found)"}, 1, 0, 9},
};
static const char *pages[] = {"General", "Theme",   "Privacy",
                              "Display", "Input",   "Keys",
                              "Network", "Audio",   "Panel",
                              "Apps",    "About"};
#define PAGE_COUNT 11
static int current_page;
#define ROW_COUNT (sizeof rows / sizeof *rows)
#define WIDTH 700
#define ROW_HEIGHT 44
#define HEADER 64
#define FOOTER 56
static int scale = 100;
static int sc(int v) { return aurora_scale_px(scale, v); }
static bool dark_theme;
static unsigned long bg_color(void) { return dark_theme ? 0x1d1d2b : 0xf6f4fb; }
static unsigned long row_color(void) { return dark_theme ? 0x2b2b3d : 0xffffff; }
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


static void load_rows(void);

/* ---- Appearance import file picker (Theme page) ---- */
#define PICKER_MAX 256
#define PICKER_VISIBLE 10
typedef struct {
    char name[160];
    bool is_dir;
} picker_entry;
static bool picker_open;
static char picker_dir[1024];
static picker_entry picker_entries[PICKER_MAX];
static int picker_count;
static int picker_scroll;
static int picker_selected = -1;
static int picker_last_click = -1;
static unsigned long picker_last_time;
static char status_text[256] = "Click a row to change it";

static bool importable_name(const char *name)
{
    static const char *const suffixes[] = {
        ".tar", ".tar.gz", ".tgz", ".tar.xz", ".zip", ".ttf",
        ".otf", ".ttc", ".png", ".jpg", ".jpeg", NULL};
    for (int i = 0; suffixes[i]; i++)
        if (has_suffix(name, suffixes[i]))
            return true;
    return false;
}

static int picker_compare(const void *a, const void *b)
{
    const picker_entry *x = a, *y = b;
    if (x->is_dir != y->is_dir)
        return x->is_dir ? -1 : 1;
    return strcasecmp(x->name, y->name);
}

static void picker_scan(void)
{
    picker_count = 0;
    picker_scroll = 0;
    picker_selected = -1;
    picker_last_click = -1;
    DIR *dir = opendir(picker_dir);
    if (!dir)
        return;
    struct dirent *entry;
    while ((entry = readdir(dir)) != NULL &&
           picker_count < PICKER_MAX) {
        if (entry->d_name[0] == '.')
            continue;
        char path[1200];
        snprintf(path, sizeof path, "%.900s/%.200s", picker_dir,
                 entry->d_name);
        struct stat st;
        if (stat(path, &st))
            continue;
        bool is_dir = S_ISDIR(st.st_mode);
        if (!is_dir && !importable_name(entry->d_name))
            continue;
        snprintf(picker_entries[picker_count].name,
                 sizeof picker_entries[0].name, "%.159s",
                 entry->d_name);
        picker_entries[picker_count].is_dir = is_dir;
        picker_count++;
    }
    closedir(dir);
    qsort(picker_entries, (size_t)picker_count,
          sizeof picker_entries[0], picker_compare);
}

static void picker_start(void)
{
    const char *home = getenv("HOME");
    snprintf(picker_dir, sizeof picker_dir, "%s/Downloads",
             home ? home : "/");
    struct stat st;
    if (stat(picker_dir, &st) || !S_ISDIR(st.st_mode))
        snprintf(picker_dir, sizeof picker_dir, "%s",
                 home ? home : "/");
    picker_open = true;
    picker_scan();
}

static void picker_parent(void)
{
    char *slash = strrchr(picker_dir, '/');
    if (slash && slash != picker_dir)
        *slash = '\0';
    else
        strcpy(picker_dir, "/");
    picker_scan();
}

/* Run aurora-appearance install; output captured for status. */
static bool run_import(const char *path, bool replace,
                       char *output, size_t cap)
{
    int fds[2];
    if (pipe(fds))
        return false;
    pid_t pid = fork();
    if (pid < 0) {
        close(fds[0]);
        close(fds[1]);
        return false;
    }
    if (pid == 0) {
        dup2(fds[1], STDOUT_FILENO);
        dup2(fds[1], STDERR_FILENO);
        close(fds[0]);
        close(fds[1]);
        if (replace)
            execlp("aurora-appearance", "aurora-appearance",
                   "install", path, "--replace", (char *)NULL);
        else
            execlp("aurora-appearance", "aurora-appearance",
                   "install", path, (char *)NULL);
        _exit(127);
    }
    close(fds[1]);
    size_t used = 0;
    ssize_t n;
    char chunk[512];
    while ((n = read(fds[0], chunk, sizeof chunk)) > 0) {
        if (used + 1 < cap) {
            size_t take = (size_t)n;
            if (take > cap - used - 1)
                take = cap - used - 1;
            memcpy(output + used, chunk, take);
            used += take;
        }
    }
    close(fds[0]);
    output[used] = '\0';
    int status = 0;
    waitpid(pid, &status, 0);
    return WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

/* Select a freshly installed asset in its Theme row. */
static void select_installed(const char *kind, const char *name)
{
    const char *key = !strcmp(kind, "icons")    ? "icon-theme"
                      : !strcmp(kind, "gtk")    ? "gtk-theme"
                      : !strcmp(kind, "cursor") ? "cursor-theme"
                      : !strcmp(kind, "fonts")  ? "font"
                                                : "wallpaper-path";
    char wanted[256];
    snprintf(wanted, sizeof wanted, "%.159s", name);
    if (!strcmp(kind, "fonts")) {
        char *dot = strrchr(wanted, '.');
        if (dot)
            *dot = '\0';
        for (char *c = wanted; *c; c++)
            if (*c == '-' || *c == '_')
                *c = ' ';
    }
    for (size_t i = 0; i < ROW_COUNT; i++) {
        if (strcmp(rows[i].key, key))
            continue;
        for (int j = 0; j < rows[i].count; j++) {
            const char *value = rows[i].values[j];
            const char *base = strrchr(value, '/');
            base = base ? base + 1 : value;
            if (!strcmp(base, wanted) || !strcmp(value, wanted))
                rows[i].selected = j;
        }
    }
}

static void import_path(const char *path)
{
    char output[2048] = "";
    bool ok = run_import(path, false, output, sizeof output);
    bool replaced = false;
    if (!ok && strstr(output, "already exists")) {
        ok = run_import(path, true, output, sizeof output);
        replaced = ok;
    }
    if (!ok) {
        char *line = strstr(output, "error: ");
        snprintf(status_text, sizeof status_text, "Import failed: %.180s",
                 line ? line + 7 : "aurora-appearance not found");
        status_text[strcspn(status_text, "\n")] = '\0';
        picker_open = false;
        return;
    }
    /* Refresh asset rows, then select what was installed. */
    for (int slot = 0; slot < 5; slot++)
        dyn_count[slot] = 0;
    load_rows();
    char summary[160] = "";
    char *save = NULL;
    for (char *line = strtok_r(output, "\n", &save); line;
         line = strtok_r(NULL, "\n", &save)) {
        char kind[32], name[160];
        if (sscanf(line, "installed %31[^:]: %159[^\n]", kind,
                   name) == 2) {
            select_installed(kind, name);
            snprintf(summary, sizeof summary, "%s %.31s: %.100s",
                     replaced ? "Replaced" : "Installed", kind,
                     name);
        }
    }
    snprintf(status_text, sizeof status_text, "%s - Apply to use",
             summary[0] ? summary : "Installed");
    picker_open = false;
}


/* Default applications: categories map to MIME types written to
 * mimeapps.list; choices are installed desktop entries whose
 * MimeType covers the category. */
static const char *const app_mimes[7][6] = {
    {"x-scheme-handler/http", "x-scheme-handler/https", "text/html",
     NULL},
    {"x-scheme-handler/mailto", NULL},
    {"inode/directory", NULL},
    {"text/plain", NULL},
    {"image/png", "image/jpeg", "image/gif", "image/webp",
     "image/svg+xml", NULL},
    {"application/pdf", NULL},
    {"video/mp4", "video/webm", "audio/mpeg", "audio/ogg",
     "audio/flac", NULL},
};
static char app_ids[7][16][128];
static char app_labels[7][16][160];
static int app_count[7];

static void app_add(int category, const char *id, const char *name)
{
    if (app_count[category] >= 16 || !mimeapps_valid_id(id))
        return;
    for (int i = 0; i < app_count[category]; i++)
        if (!strcmp(app_ids[category][i], id))
            return;
    int slot = app_count[category]++;
    snprintf(app_ids[category][slot], 128, "%s", id);
    snprintf(app_labels[category][slot], 160, "%.100s",
             name && *name ? name : id);
}

static void scan_applications(const char *base)
{
    DIR *dir = opendir(base);
    if (!dir)
        return;
    struct dirent *entry;
    while ((entry = readdir(dir)) != NULL) {
        if (!has_suffix(entry->d_name, ".desktop"))
            continue;
        char path[1024];
        snprintf(path, sizeof path, "%s/%s", base, entry->d_name);
        FILE *f = fopen(path, "r");
        if (!f)
            continue;
        char name[128] = "", mimes[1024] = "";
        bool hidden = false, in_entry = false;
        char line[1200];
        while (fgets(line, sizeof line, f)) {
            if (line[0] == '[') {
                in_entry = !strncmp(line, "[Desktop Entry]", 15);
                continue;
            }
            if (!in_entry)
                continue;
            if (!strncmp(line, "Name=", 5) && !name[0])
                snprintf(name, sizeof name, "%.127s", line + 5);
            else if (!strncmp(line, "MimeType=", 9))
                snprintf(mimes, sizeof mimes, "%.1023s", line + 9);
            else if (!strncmp(line, "Hidden=true", 11) ||
                     !strncmp(line, "NoDisplay=true", 14))
                hidden = true;
        }
        fclose(f);
        name[strcspn(name, "\r\n")] = '\0';
        if (hidden || !mimes[0])
            continue;
        for (int category = 0; category < 7; category++)
            for (int m = 0; app_mimes[category][m]; m++) {
                char needle[160];
                snprintf(needle, sizeof needle, "%s;",
                         app_mimes[category][m]);
                if (strstr(mimes, needle) ||
                    strstr(mimes, app_mimes[category][m]))
                    app_add(category, entry->d_name, name);
            }
    }
    closedir(dir);
}

static void init_apps_rows(void)
{
    const char *home = getenv("HOME");
    const char *data = getenv("XDG_DATA_HOME");
    char base[1024];
    if (data && data[0] == '/') {
        snprintf(base, sizeof base, "%s/applications", data);
        scan_applications(base);
    } else if (home && home[0] == '/') {
        snprintf(base, sizeof base, "%s/.local/share/applications",
                 home);
        scan_applications(base);
    }
    const char *dirs = getenv("XDG_DATA_DIRS");
    if (dirs && *dirs) {
        char copy[1024];
        snprintf(copy, sizeof copy, "%s", dirs);
        char *save = NULL;
        for (char *part = strtok_r(copy, ":", &save); part;
             part = strtok_r(NULL, ":", &save)) {
            snprintf(base, sizeof base, "%s/applications", part);
            scan_applications(base);
        }
    } else {
        scan_applications("/usr/local/share/applications");
        scan_applications("/usr/share/applications");
    }
    for (int category = 0; category < 7; category++) {
        /* Deterministic order regardless of directory scan. */
        for (int i = 0; i < app_count[category]; i++)
            for (int j = i + 1; j < app_count[category]; j++)
                if (strcmp(app_ids[category][i],
                           app_ids[category][j]) > 0) {
                    char id[128], label[160];
                    snprintf(id, sizeof id, "%s",
                             app_ids[category][i]);
                    snprintf(label, sizeof label, "%s",
                             app_labels[category][i]);
                    snprintf(app_ids[category][i], 128, "%s",
                             app_ids[category][j]);
                    snprintf(app_labels[category][i], 160, "%s",
                             app_labels[category][j]);
                    snprintf(app_ids[category][j], 128, "%s", id);
                    snprintf(app_labels[category][j], 160, "%s",
                             label);
                }
        char current[128] = "";
        mimeapps_default(app_mimes[category][0], current,
                         sizeof current);
        /* Current default first so Apply never clobbers it. */
        if (current[0]) {
            int found = -1;
            for (int i = 0; i < app_count[category]; i++)
                if (!strcmp(app_ids[category][i], current))
                    found = i;
            if (found < 0)
                app_add(category, current, current);
            found = -1;
            for (int i = 0; i < app_count[category]; i++)
                if (!strcmp(app_ids[category][i], current))
                    found = i;
            if (found > 0) {
                char id[128], label[160];
                snprintf(id, sizeof id, "%s",
                         app_ids[category][found]);
                snprintf(label, sizeof label, "%s",
                         app_labels[category][found]);
                memmove(&app_ids[category][1],
                        &app_ids[category][0],
                        (size_t)found * sizeof app_ids[category][0]);
                memmove(&app_labels[category][1],
                        &app_labels[category][0],
                        (size_t)found *
                            sizeof app_labels[category][0]);
                snprintf(app_ids[category][0], 128, "%s", id);
                snprintf(app_labels[category][0], 160, "%s", label);
            }
        }
        char key[16];
        snprintf(key, sizeof key, "mime:%d", category);
        for (size_t i = 0; i < ROW_COUNT; i++) {
            if (strcmp(rows[i].key, key) || !app_count[category])
                continue;
            rows[i].count = app_count[category];
            rows[i].selected = 0;
            for (int j = 0; j < app_count[category]; j++)
                rows[i].values[j] = app_labels[category][j];
        }
    }
}

static void load_rows(void)
{
    init_appearance_rows();
    init_apps_rows();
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
        if (!strncmp(rows[i].key, "mime:", 5))
            continue;
        if (!rows[i].values[rows[i].selected][0])
            continue;
        keys[count] = rows[i].key;
        values[count] = rows[i].values[rows[i].selected];
        count++;
    }
    if (!settings_apply(keys, values, count))
        return false;
    for (size_t i = 0; i < ROW_COUNT; i++) {
        if (strncmp(rows[i].key, "mime:", 5))
            continue;
        int category = rows[i].key[5] - '0';
        if (category < 0 || category >= 7 ||
            !app_count[category])
            continue;
        const char *mimes[6];
        size_t mime_count = 0;
        while (app_mimes[category][mime_count]) {
            mimes[mime_count] = app_mimes[category][mime_count];
            mime_count++;
        }
        if (!mimeapps_set(mimes, mime_count,
                          app_ids[category][rows[i].selected]))
            return false;
    }
    notify_shell();
    return true;
}

int main(void)
{
    palette_apply_from_settings();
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

    for (;;) {
        XEvent event;
        XNextEvent(display, &event);
        if (event.type == ClientMessage &&
            (Atom)event.xclient.data.l[0] == delete_atom)
            break;
        if (event.type == ButtonPress) {
            int x = aurora_logical_px(scale, event.xbutton.x);
            int y = aurora_logical_px(scale, event.xbutton.y);
            if (picker_open) {
                if (event.xbutton.button == 4) {
                    if (picker_scroll > 0)
                        picker_scroll--;
                } else if (event.xbutton.button == 5) {
                    if (picker_scroll + PICKER_VISIBLE <
                        picker_count)
                        picker_scroll++;
                } else if (y >= 96 &&
                           y < 96 + (picker_count < PICKER_VISIBLE
                                         ? picker_count
                                         : PICKER_VISIBLE) *
                                        28 &&
                           x >= 16 && x < WIDTH - 16) {
                    int index = picker_scroll + (y - 96) / 28;
                    if (index < picker_count) {
                        picker_entry *entry =
                            &picker_entries[index];
                        if (entry->is_dir) {
                            char next[1200];
                            snprintf(next, sizeof next, "%.900s/%.200s",
                                     picker_dir, entry->name);
                            snprintf(picker_dir,
                                     sizeof picker_dir, "%.1023s",
                                     next);
                            picker_scan();
                        } else {
                            bool dbl =
                                index == picker_last_click &&
                                event.xbutton.time -
                                        picker_last_time <
                                    450;
                            picker_selected = index;
                            picker_last_click = index;
                            picker_last_time = event.xbutton.time;
                            if (dbl) {
                                char path[1200];
                                snprintf(path, sizeof path,
                                         "%.900s/%.200s", picker_dir,
                                         entry->name);
                                import_path(path);
                            }
                        }
                    }
                } else if (y >= height - 100 && y < height - 60) {
                    if (x >= 16 && x < 116) {
                        picker_parent();
                    } else if (x >= 128 && x < 268) {
                        import_path(picker_dir);
                    } else if (x >= 280 && x < 420 &&
                               picker_selected >= 0) {
                        char path[1200];
                        snprintf(path, sizeof path, "%.900s/%.200s",
                                 picker_dir,
                                 picker_entries[picker_selected]
                                     .name);
                        import_path(path);
                    } else if (x >= 432 && x < WIDTH - 16) {
                        picker_open = false;
                    }
                }
            } else if (current_page == 1 &&
                       y >= height - FOOTER - 44 &&
                       y < height - FOOTER - 8 &&
                       x >= WIDTH - 186) {
                picker_start();
            } else
            if (y >= 28 && y < HEADER && x >= 16) {
                int page = (x - 16) / 58;
                if (page >= 0 && page < PAGE_COUNT)
                    current_page = page;
            } else if (y >= HEADER &&
                       y < HEADER + 7 * ROW_HEIGHT &&
                       (current_page < 5 || current_page == 8 ||
                        current_page == 9)) {
                int slot = (y - HEADER) / ROW_HEIGHT;
                int seen = 0;
                for (size_t i = 0; i < ROW_COUNT; i++) {
                    if (rows[i].page != current_page)
                        continue;
                    if (seen++ == slot) {
                        rows[i].selected =
                            (rows[i].selected + 1) % rows[i].count;
                        snprintf(status_text, sizeof status_text, "Unsaved changes");
                    }
                }
            } else if (y >= height - FOOTER) {
                if (x < WIDTH / 2) {
                    snprintf(status_text, sizeof status_text, "%s", apply_rows() ? "Applied" : "Apply failed");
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
                    "Super+D       Launcher",
                    "Super+E       Files",
                    "Super+L       Lock screen",
                    "Ctrl+Alt+T    Terminal",
                    "Print         Screenshot",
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
            if (current_page == 10) {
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
                if (!strcmp(shown, "on") || !strcmp(shown, "off")) {
                    int on = !strcmp(shown, "on");
                    XSetForeground(display, gc, on ? 0x8f4ae0 : 0xc9c4d8);
                    XFillRectangle(display, window, gc, sc(WIDTH - 76), sc(y + 14), sc(44), sc(20));
                    XSetForeground(display, gc, 0xffffff);
                    XFillRectangle(display, window, gc, sc(on ? WIDTH - 50 : WIDTH - 72), sc(y + 17), sc(14), sc(14));
                }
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
            XDrawString(display, window, gc, sc(20), sc(height - FOOTER - 8), status_text,
                        (int)strlen(status_text));
            if (current_page == 1 && !picker_open) {
                XSetForeground(display, gc, 0x8f4ae0);
                XFillRectangle(display, window, gc, sc(WIDTH - 186),
                               sc(height - FOOTER - 44), sc(170),
                               sc(36));
                XSetForeground(display, gc, 0xffffff);
                XDrawString(display, window, gc, sc(WIDTH - 166),
                            sc(height - FOOTER - 20),
                            "Import theme/font...", 20);
            }
            if (picker_open) {
                XSetForeground(display, gc, bg_color());
                XFillRectangle(display, window, gc, sc(0), sc(0),
                               sc(WIDTH), sc(height));
                XSetForeground(display, gc, text_color());
                XDrawString(display, window, gc, sc(20), sc(30),
                            "Import appearance", 17);
                char shown_dir[64];
                snprintf(shown_dir, sizeof shown_dir, "%.63s",
                         picker_dir);
                XDrawString(display, window, gc, sc(20), sc(56),
                            shown_dir, (int)strlen(shown_dir));
                XDrawString(display, window, gc, sc(20), sc(80),
                            "Archives, fonts, wallpapers; "
                            "double-click to import",
                            47);
                for (int i = 0; i < PICKER_VISIBLE; i++) {
                    int index = picker_scroll + i;
                    if (index >= picker_count)
                        break;
                    int ry = 96 + i * 28;
                    XSetForeground(
                        display, gc,
                        index == picker_selected ? 0x8f4ae0
                                                 : row_color());
                    XFillRectangle(display, window, gc, sc(16),
                                   sc(ry + 2), sc(WIDTH - 32),
                                   sc(24));
                    XSetForeground(
                        display, gc,
                        index == picker_selected ? 0xffffff
                                                 : text_color());
                    char label[176];
                    snprintf(label, sizeof label, "%s%s",
                             picker_entries[index].name,
                             picker_entries[index].is_dir ? "/"
                                                          : "");
                    XDrawString(display, window, gc, sc(28),
                                sc(ry + 19), label,
                                (int)strlen(label));
                }
                if (!picker_count) {
                    XSetForeground(display, gc, text_color());
                    XDrawString(display, window, gc, sc(28), sc(120),
                                "Nothing importable here", 23);
                }
                static const char *const buttons[] = {
                    "Up", "Import folder", "Import file",
                    "Cancel"};
                static const int bx[] = {16, 128, 280, 432};
                static const int bw[] = {100, 140, 140, 112};
                for (int i = 0; i < 4; i++) {
                    bool enabled = i != 2 || picker_selected >= 0;
                    XSetForeground(display, gc,
                                   enabled ? 0x8f4ae0 : row_color());
                    XFillRectangle(display, window, gc, sc(bx[i]),
                                   sc(height - 100), sc(bw[i]),
                                   sc(40));
                    XSetForeground(display, gc,
                                   enabled ? 0xffffff
                                           : text_color());
                    XDrawString(display, window, gc, sc(bx[i] + 14),
                                sc(height - 75), buttons[i],
                                (int)strlen(buttons[i]));
                }
            }
            XFlush(display);
        }
    }
    XFreeGC(display, gc);
    XDestroyWindow(display, window);
    XCloseDisplay(display);
    return 0;
}
