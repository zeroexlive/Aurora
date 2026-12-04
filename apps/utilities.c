/*
 * Aurora bundled utilities: calculator, notes/text editor,
 * task manager, image viewer. One binary, mode as first argument:
 *   aurora-utilities calc|notes [file]|tasks|image <file>
 */
#define _GNU_SOURCE
#include "autostart.h"
#include "calc.h"
#include "calendar.h"
#include "design_tokens.h"
#include "diskusage.h"
#include "filesearch.h"
#include "font.h"
#include "palette.h"
#include "recent.h"
#include "ui_scale.h"
#include "wallpaper.h"

#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <dirent.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

static Display *display;
static Window window;
static GC gc;
static int scale = 100;
static int win_w = 640, win_h = 480;
static char status[160];

static int sc(int v) { return aurora_scale_px(scale, v); }

static void fill(int x, int y, int w, int h, unsigned long color)
{
    XSetForeground(display, gc, color);
    XFillRectangle(display, window, gc, sc(x), sc(y),
                   (unsigned)sc(w), (unsigned)sc(h));
}

static void text(int x, int y, const char *s, unsigned long color,
                 int size)
{
    if (aurora_font_draw(display, window, sc(x), sc(y), sc(size),
                         (uint32_t)color, s))
        return;
    XSetForeground(display, gc, color);
    XDrawString(display, window, gc, sc(x), sc(y), s,
                (int)strlen(s));
}

static void open_window(const char *title, int w, int h)
{
    win_w = w;
    win_h = h;
    palette_apply_from_settings();
    display = XOpenDisplay(NULL);
    if (!display) {
        fprintf(stderr, "aurora-utilities: no display\n");
        exit(1);
    }
    scale = aurora_ui_scale_percent(display);
    int screen = DefaultScreen(display);
    window = XCreateSimpleWindow(display, RootWindow(display, screen),
                                 sc(80), sc(80), sc(w), sc(h), 0, 0,
                                 AURORA_BG);
    XStoreName(display, window, title);
    XSelectInput(display, window,
                 ExposureMask | ButtonPressMask | KeyPressMask);
    gc = XCreateGC(display, window, 0, NULL);
    XMapWindow(display, window);
    XSetInputFocus(display, window, RevertToParent, CurrentTime);
}

/* ---------------- calculator ---------------- */

static char expr[256];

static const char *calc_keys[] = {
    "7", "8", "9", "/", "C",  "4", "5", "6", "*", "(",
    "1", "2", "3", "-", ")",  "0", ".", "%", "+", "=",
};

static void calc_draw(void)
{
    fill(0, 0, win_w, win_h, AURORA_BG);
    text(20, 36, "Calculator", AURORA_TEXT, 18);
    fill(20, 50, win_w - 40, 56, AURORA_SURFACE);
    text(32, 86, expr[0] ? expr : "0", AURORA_TEXT, 22);
    for (int i = 0; i < 20; i++) {
        int x = 20 + (i % 5) * 72;
        int y = 122 + (i / 5) * 64;
        bool eq = !strcmp(calc_keys[i], "=");
        fill(x, y, 64, 56, eq ? AURORA_PRIMARY : AURORA_SURFACE);
        text(x + 24, y + 36, calc_keys[i],
             eq ? 0xffffff : AURORA_TEXT, 18);
    }
    if (status[0])
        text(20, win_h - 16, status, AURORA_MUTED, 12);
    XFlush(display);
}

static void calc_press(const char *key)
{
    status[0] = '\0';
    if (!strcmp(key, "C")) {
        expr[0] = '\0';
    } else if (!strcmp(key, "=")) {
        double v;
        if (calc_eval(expr, &v))
            snprintf(expr, sizeof expr, "%.10g", v);
        else
            snprintf(status, sizeof status, "Invalid expression");
    } else if (strlen(expr) + strlen(key) < sizeof expr) {
        strcat(expr, key);
    }
}

static int run_calc(void)
{
    open_window("Aurora Calculator", 400, 420);
    for (;;) {
        XEvent e;
        XNextEvent(display, &e);
        if (e.type == ButtonPress) {
            int x = aurora_logical_px(scale, e.xbutton.x);
            int y = aurora_logical_px(scale, e.xbutton.y);
            for (int i = 0; i < 20; i++) {
                int bx = 20 + (i % 5) * 72;
                int by = 122 + (i / 5) * 64;
                if (x >= bx && x < bx + 64 && y >= by &&
                    y < by + 56)
                    calc_press(calc_keys[i]);
            }
        }
        if (e.type == KeyPress) {
            KeySym key;
            char buf[16];
            int n = XLookupString(&e.xkey, buf, sizeof buf, &key,
                                  NULL);
            if (key == XK_Escape)
                break;
            if (key == XK_Return)
                calc_press("=");
            else if (key == XK_BackSpace) {
                size_t len = strlen(expr);
                if (len)
                    expr[len - 1] = '\0';
            } else if (n == 1 && strchr("0123456789.+-*/%()^", buf[0])) {
                char k[2] = {buf[0], 0};
                calc_press(k);
            }
        }
        calc_draw();
    }
    return 0;
}

/* ---------------- notes / text editor ---------------- */

static char note_path[1024];
static char note_text[65536];
static size_t note_len, note_cursor;

static void notes_draw(void)
{
    fill(0, 0, win_w, win_h, AURORA_BG);
    char title[1100];
    snprintf(title, sizeof title, "Notes - %.900s", note_path);
    text(20, 32, title, AURORA_TEXT, 15);
    fill(20, 44, win_w - 40, win_h - 100, AURORA_SURFACE);
    int y = 72;
    const char *line = note_text;
    while (*line && y < win_h - 70) {
        const char *end = strchr(line, '\n');
        char buf[160];
        size_t len = end ? (size_t)(end - line) : strlen(line);
        if (len >= sizeof buf)
            len = sizeof buf - 1;
        memcpy(buf, line, len);
        buf[len] = '\0';
        text(32, y, buf, AURORA_TEXT, 14);
        y += 22;
        if (!end)
            break;
        line = end + 1;
    }
    text(20, win_h - 16,
         status[0] ? status : "Ctrl+S save - Esc close",
         AURORA_MUTED, 12);
    XFlush(display);
}

static bool notes_save(void)
{
    char tmp[1100];
    snprintf(tmp, sizeof tmp, "%.1000s.tmp%ld", note_path,
             (long)getpid());
    FILE *f = fopen(tmp, "w");
    if (!f)
        return false;
    fwrite(note_text, 1, note_len, f);
    bool ok = fclose(f) == 0 && rename(tmp, note_path) == 0;
    if (!ok)
        unlink(tmp);
    return ok;
}

static int run_notes(const char *path)
{
    if (path)
        snprintf(note_path, sizeof note_path, "%s", path);
    else {
        const char *home = getenv("HOME");
        snprintf(note_path, sizeof note_path, "%s/notes.txt",
                 home ? home : ".");
    }
    FILE *f = fopen(note_path, "r");
    if (f) {
        note_len = fread(note_text, 1, sizeof note_text - 1, f);
        fclose(f);
    }
    note_text[note_len] = '\0';
    note_cursor = note_len;
    open_window("Aurora Notes", 720, 520);
    for (;;) {
        XEvent e;
        XNextEvent(display, &e);
        if (e.type == KeyPress) {
            KeySym key;
            char buf[16];
            int n = XLookupString(&e.xkey, buf, sizeof buf, &key,
                                  NULL);
            if (key == XK_Escape)
                break;
            if ((e.xkey.state & ControlMask) && key == XK_s) {
                snprintf(status, sizeof status, "%s",
                         notes_save() ? "Saved" : "Save failed");
            } else if (key == XK_BackSpace && note_cursor > 0) {
                memmove(note_text + note_cursor - 1,
                        note_text + note_cursor,
                        note_len - note_cursor + 1);
                note_cursor--;
                note_len--;
            } else if (key == XK_Left && note_cursor > 0) {
                note_cursor--;
            } else if (key == XK_Right &&
                       note_cursor < note_len) {
                note_cursor++;
            } else if (key == XK_Return) {
                buf[0] = '\n';
                n = 1;
                goto insert;
            } else if (n == 1 && buf[0] >= 32 && buf[0] < 127) {
            insert:
                if (note_len + 1 < sizeof note_text) {
                    memmove(note_text + note_cursor + 1,
                            note_text + note_cursor,
                            note_len - note_cursor + 1);
                    note_text[note_cursor++] = buf[0];
                    note_len++;
                }
            }
        }
        notes_draw();
    }
    return 0;
}

/* ---------------- task manager ---------------- */

typedef struct {
    int pid;
    long rss_kb;
    char name[64];
} proc_entry;

static proc_entry procs[512];
static size_t proc_count;
static int proc_selected;

static int proc_cmp(const void *a, const void *b)
{
    long d = ((const proc_entry *)b)->rss_kb -
             ((const proc_entry *)a)->rss_kb;
    return d > 0 ? 1 : d < 0 ? -1 : 0;
}

static void tasks_refresh(void)
{
    proc_count = 0;
    DIR *dir = opendir("/proc");
    if (!dir)
        return;
    struct dirent *entry;
    while ((entry = readdir(dir)) && proc_count < 512) {
        char *end;
        long pid = strtol(entry->d_name, &end, 10);
        if (*end || pid <= 0)
            continue;
        char path[300];
        snprintf(path, sizeof path, "/proc/%ld/status", pid);
        FILE *f = fopen(path, "r");
        if (!f)
            continue;
        proc_entry *p = &procs[proc_count];
        p->pid = (int)pid;
        p->rss_kb = 0;
        p->name[0] = '\0';
        char line[256];
        while (fgets(line, sizeof line, f)) {
            if (!strncmp(line, "Name:", 5))
                sscanf(line + 5, "%63s", p->name);
            else if (!strncmp(line, "VmRSS:", 6))
                sscanf(line + 6, "%ld", &p->rss_kb);
        }
        fclose(f);
        if (p->name[0])
            proc_count++;
    }
    closedir(dir);
    qsort(procs, proc_count, sizeof *procs, proc_cmp);
}

static void tasks_draw(void)
{
    fill(0, 0, win_w, win_h, AURORA_BG);
    text(20, 34, "Task Manager", AURORA_TEXT, 18);
    fill(win_w - 140, 14, 120, 36, AURORA_PRIMARY);
    text(win_w - 112, 38, "End task", 0xffffff, 14);
    text(20, 62, "PID        Memory       Name", AURORA_MUTED, 12);
    int y = 76;
    for (size_t i = 0; i < proc_count && y < win_h - 40; i++) {
        if ((int)i == proc_selected)
            fill(16, y - 16, win_w - 32, 24, AURORA_TONAL);
        char row[160];
        snprintf(row, sizeof row, "%-10d %6.1f MiB   %s",
                 procs[i].pid, procs[i].rss_kb / 1024.0,
                 procs[i].name);
        text(20, y, row, AURORA_TEXT, 13);
        y += 24;
    }
    if (status[0])
        text(20, win_h - 14, status, AURORA_MUTED, 12);
    XFlush(display);
}

static int run_tasks(void)
{
    open_window("Aurora Task Manager", 640, 560);
    tasks_refresh();
    for (;;) {
        while (XPending(display)) {
            XEvent e;
            XNextEvent(display, &e);
            if (e.type == KeyPress) {
                KeySym key;
                char buf[8];
                XLookupString(&e.xkey, buf, sizeof buf, &key, NULL);
                if (key == XK_Escape)
                    return 0;
                if (key == XK_Down &&
                    proc_selected + 1 < (int)proc_count)
                    proc_selected++;
                if (key == XK_Up && proc_selected > 0)
                    proc_selected--;
            }
            if (e.type == ButtonPress) {
                int x = aurora_logical_px(scale, e.xbutton.x);
                int y = aurora_logical_px(scale, e.xbutton.y);
                if (x >= win_w - 140 && y < 50 &&
                    proc_selected < (int)proc_count) {
                    int pid = procs[proc_selected].pid;
                    if (kill(pid, SIGTERM) == 0)
                        snprintf(status, sizeof status,
                                 "Sent SIGTERM to %d", pid);
                    else
                        snprintf(status, sizeof status,
                                 "Could not end %d (permission?)",
                                 pid);
                } else if (y >= 60) {
                    int row = (y - 60) / 24;
                    if (row < (int)proc_count)
                        proc_selected = row;
                }
            }
        }
        tasks_draw();
        usleep(1000000);
        tasks_refresh();
    }
}

/* ---------------- image viewer ---------------- */

static int run_image(const char *path)
{
    if (!path) {
        fprintf(stderr, "usage: aurora-utilities image <file>\n");
        return 2;
    }
    open_window("Aurora Image Viewer", 900, 640);
    wallpaper *image = wallpaper_load(path);
    if (!image) {
        fill(0, 0, win_w, win_h, AURORA_BG);
        text(20, 40, "Could not load image (PNG/JPEG)",
             AURORA_TEXT, 16);
        XFlush(display);
        sleep(3);
        return 1;
    }
    for (;;) {
        Pixmap pix = wallpaper_render(display, window, image,
                                      sc(win_w), sc(win_h), "fit");
        if (pix) {
            XCopyArea(display, pix, window, gc, 0, 0,
                      (unsigned)sc(win_w), (unsigned)sc(win_h), 0,
                      0);
            XFreePixmap(display, pix);
        }
        XFlush(display);
        XEvent e;
        XNextEvent(display, &e);
        if (e.type == KeyPress) {
            KeySym key;
            char buf[8];
            XLookupString(&e.xkey, buf, sizeof buf, &key, NULL);
            if (key == XK_Escape || key == XK_q)
                break;
        }
    }
    wallpaper_free(image);
    return 0;
}


/* ---------------- calendar / clock ---------------- */

static int cal_year, cal_month, cal_day;
static char cal_input[128];

static void calendar_draw(void)
{
    fill(0, 0, win_w, win_h, AURORA_BG);
    time_t now = time(NULL);
    struct tm tm;
    localtime_r(&now, &tm);
    char clock_text[32];
    strftime(clock_text, sizeof clock_text, "%H:%M:%S", &tm);
    text(20, 48, clock_text, AURORA_TEXT, 34);
    static const char *months[] = {
        "January", "February", "March", "April", "May", "June",
        "July", "August", "September", "October", "November",
        "December"};
    char title[64];
    snprintf(title, sizeof title, "%s %d", months[cal_month - 1],
             cal_year);
    text(20, 92, title, AURORA_TEXT, 18);
    fill(340, 68, 44, 34, AURORA_SURFACE);
    text(356, 90, "<", AURORA_TEXT, 16);
    fill(392, 68, 44, 34, AURORA_SURFACE);
    text(408, 90, ">", AURORA_TEXT, 16);
    static const char *days[] = {"Mo", "Tu", "We", "Th",
                                 "Fr", "Sa", "Su"};
    for (int i = 0; i < 7; i++)
        text(28 + i * 56, 128, days[i], AURORA_MUTED, 12);
    int first = calendar_first_weekday(cal_year, cal_month);
    int count = calendar_days_in_month(cal_year, cal_month);
    for (int day = 1; day <= count; day++) {
        int cell = first + day - 1;
        int x = 20 + (cell % 7) * 56;
        int y = 140 + (cell / 7) * 48;
        bool today = cal_year == tm.tm_year + 1900 &&
                     cal_month == tm.tm_mon + 1 &&
                     day == tm.tm_mday;
        if (day == cal_day)
            fill(x, y, 48, 40, AURORA_PRIMARY);
        else if (today)
            fill(x, y, 48, 40, AURORA_TONAL);
        char num[16];
        snprintf(num, sizeof num, "%.2d", day);
        text(x + 14, y + 26, num,
             day == cal_day ? 0xffffff : AURORA_TEXT, 15);
    }
    int ey = 140 + 6 * 48 + 16;
    char events[8][128];
    size_t n = calendar_events_for(cal_year, cal_month, cal_day,
                                   events, 8);
    char heading[64];
    snprintf(heading, sizeof heading, "Events %04d-%02d-%02d",
             cal_year, cal_month, cal_day);
    text(20, ey, heading, AURORA_MUTED, 12);
    for (size_t i = 0; i < n && i < 3; i++)
        text(20, ey + 22 + (int)i * 20, events[i], AURORA_TEXT,
             13);
    fill(20, win_h - 52, win_w - 40, 36, AURORA_SURFACE);
    text(30, win_h - 28,
         cal_input[0] ? cal_input : "Add event, Enter to save",
         cal_input[0] ? AURORA_TEXT : AURORA_MUTED, 13);
    XFlush(display);
}

static int run_calendar(void)
{
    time_t now = time(NULL);
    struct tm tm;
    localtime_r(&now, &tm);
    cal_year = tm.tm_year + 1900;
    cal_month = tm.tm_mon + 1;
    cal_day = tm.tm_mday;
    open_window("Aurora Calendar", 460, 640);
    for (;;) {
        while (XPending(display)) {
            XEvent e;
            XNextEvent(display, &e);
            if (e.type == ButtonPress) {
                int x = aurora_logical_px(scale, e.xbutton.x);
                int y = aurora_logical_px(scale, e.xbutton.y);
                if (y >= 68 && y < 102 && x >= 340 && x < 384) {
                    if (--cal_month < 1) {
                        cal_month = 12;
                        cal_year--;
                    }
                } else if (y >= 68 && y < 102 && x >= 392) {
                    if (++cal_month > 12) {
                        cal_month = 1;
                        cal_year++;
                    }
                } else if (y >= 140 && y < 140 + 6 * 48) {
                    int col = (x - 20) / 56;
                    int row = (y - 140) / 48;
                    int day = row * 7 + col -
                              calendar_first_weekday(cal_year,
                                                     cal_month) +
                              1;
                    if (day >= 1 &&
                        day <= calendar_days_in_month(cal_year,
                                                      cal_month))
                        cal_day = day;
                }
            }
            if (e.type == KeyPress) {
                KeySym key;
                char buf[16];
                int n = XLookupString(&e.xkey, buf, sizeof buf,
                                      &key, NULL);
                if (key == XK_Escape)
                    return 0;
                if (key == XK_Return && cal_input[0]) {
                    calendar_event_add(cal_year, cal_month,
                                       cal_day, cal_input);
                    cal_input[0] = '\0';
                } else if (key == XK_BackSpace) {
                    size_t len = strlen(cal_input);
                    if (len)
                        cal_input[len - 1] = '\0';
                } else if (n == 1 && buf[0] >= 32 && buf[0] < 127 &&
                           strlen(cal_input) + 1 <
                               sizeof cal_input) {
                    size_t len = strlen(cal_input);
                    cal_input[len] = buf[0];
                    cal_input[len + 1] = '\0';
                }
            }
        }
        calendar_draw();
        usleep(500000);
    }
}

/* ---------------- autostart ---------------- */

static int run_autostart(void)
{
    static autostart_entry entries[AUTOSTART_MAX];
    size_t count = autostart_scan(entries, AUTOSTART_MAX);
    open_window("Aurora Autostart", 520, 560);
    for (;;) {
        while (XPending(display)) {
            XEvent e;
            XNextEvent(display, &e);
            if (e.type == ButtonPress) {
                int y = aurora_logical_px(scale, e.xbutton.y);
                int row = (y - 84) / 44;
                if (row >= 0 && (size_t)row < count) {
                    autostart_set_enabled(entries[row].id,
                                          !entries[row].enabled);
                    count = autostart_scan(entries, AUTOSTART_MAX);
                }
            }
            if (e.type == KeyPress) {
                KeySym key;
                XLookupString(&e.xkey, NULL, 0, &key, NULL);
                if (key == XK_Escape || key == XK_q)
                    return 0;
            }
        }
        fill(0, 0, win_w, win_h, AURORA_BG);
        text(24, 44, "Autostart", AURORA_TEXT, 22);
        text(24, 68, "Click an entry to enable or disable it",
             AURORA_MUTED, 13);
        if (!count)
            text(24, 120, "No autostart entries found",
                 AURORA_MUTED, 14);
        for (size_t i = 0; i < count && i < 10; i++) {
            int y = 84 + (int)i * 44;
            fill(20, y, win_w - 40, 38, AURORA_SURFACE);
            text(36, y + 25, entries[i].name, AURORA_TEXT, 15);
            text(win_w - 110, y + 25,
                 entries[i].enabled ? "On" : "Off",
                 entries[i].enabled ? AURORA_PRIMARY : AURORA_MUTED,
                 15);
        }
        XFlush(display);
        usleep(200000);
    }
}

/* ---------------- recent files ---------------- */

static int run_recent(void)
{
    static char paths[RECENT_MAX][1024];
    size_t count = recent_scan(paths, RECENT_MAX);
    open_window("Aurora Recent Files", 640, 560);
    for (;;) {
        while (XPending(display)) {
            XEvent e;
            XNextEvent(display, &e);
            if (e.type == ButtonPress) {
                int y = aurora_logical_px(scale, e.xbutton.y);
                int row = (y - 84) / 44;
                if (row >= 0 && (size_t)row < count &&
                    fork() == 0) {
                    setsid();
                    execlp("xdg-open", "xdg-open", paths[row],
                           (char *)NULL);
                    _exit(127);
                }
            }
            if (e.type == KeyPress) {
                KeySym key;
                XLookupString(&e.xkey, NULL, 0, &key, NULL);
                if (key == XK_Escape || key == XK_q)
                    return 0;
            }
        }
        fill(0, 0, win_w, win_h, AURORA_BG);
        text(24, 44, "Recent Files", AURORA_TEXT, 22);
        text(24, 68, "Click a file to open it", AURORA_MUTED, 13);
        if (!count)
            text(24, 120, "No recent files", AURORA_MUTED, 14);
        for (size_t i = 0; i < count && i < 10; i++) {
            int y = 84 + (int)i * 44;
            const char *base = strrchr(paths[i], '/');
            fill(20, y, win_w - 40, 38, AURORA_SURFACE);
            text(36, y + 25, base ? base + 1 : paths[i],
                 AURORA_TEXT, 15);
        }
        XFlush(display);
        usleep(200000);
    }
}

/* ---------------- file search ---------------- */

static int run_search(void)
{
    static char paths[FILESEARCH_MAX][1024];
    static char query[128];
    size_t count = 0;
    open_window("Aurora File Search", 640, 600);
    for (;;) {
        while (XPending(display)) {
            XEvent e;
            XNextEvent(display, &e);
            if (e.type == ButtonPress) {
                int y = aurora_logical_px(scale, e.xbutton.y);
                int row = (y - 124) / 40;
                if (row >= 0 && (size_t)row < count &&
                    fork() == 0) {
                    setsid();
                    execlp("xdg-open", "xdg-open", paths[row],
                           (char *)NULL);
                    _exit(127);
                }
            }
            if (e.type == KeyPress) {
                KeySym key;
                char buf[16];
                int n = XLookupString(&e.xkey, buf, sizeof buf,
                                      &key, NULL);
                if (key == XK_Escape)
                    return 0;
                if (key == XK_Return) {
                    const char *home = getenv("HOME");
                    count = filesearch(home ? home : "/", query,
                                       paths, FILESEARCH_MAX);
                } else if (key == XK_BackSpace) {
                    size_t len = strlen(query);
                    if (len)
                        query[len - 1] = '\0';
                } else if (n == 1 && buf[0] >= 32 && buf[0] < 127 &&
                           strlen(query) + 1 < sizeof query) {
                    size_t len = strlen(query);
                    query[len] = buf[0];
                    query[len + 1] = '\0';
                }
            }
        }
        fill(0, 0, win_w, win_h, AURORA_BG);
        text(24, 44, "File Search", AURORA_TEXT, 22);
        fill(20, 60, win_w - 40, 40, AURORA_SURFACE);
        text(36, 86, query[0] ? query : "Type a name, press Enter",
             query[0] ? AURORA_TEXT : AURORA_MUTED, 15);
        for (size_t i = 0; i < count && i < 11; i++) {
            int y = 124 + (int)i * 40;
            fill(20, y, win_w - 40, 34, AURORA_SURFACE);
            text(36, y + 23, paths[i], AURORA_TEXT, 13);
        }
        XFlush(display);
        usleep(100000);
    }
}

/* ---------------- screensaver ---------------- */

static int run_screensaver(void)
{
    palette_apply_from_settings();
    display = XOpenDisplay(NULL);
    if (!display)
        return 1;
    int screen = DefaultScreen(display);
    int w = DisplayWidth(display, screen);
    int h = DisplayHeight(display, screen);
    win_w = w;
    win_h = h;
    scale = 100;
    XSetWindowAttributes attrs = {.override_redirect = True};
    window = XCreateWindow(display, RootWindow(display, screen), 0,
                           0, (unsigned)w, (unsigned)h, 0,
                           CopyFromParent, InputOutput,
                           CopyFromParent, CWOverrideRedirect,
                           &attrs);
    XStoreName(display, window, "Aurora Screensaver");
    XSelectInput(display, window,
                 ExposureMask | ButtonPressMask | KeyPressMask |
                     PointerMotionMask);
    gc = XCreateGC(display, window, 0, NULL);
    XMapRaised(display, window);
    XGrabKeyboard(display, window, True, GrabModeAsync,
                  GrabModeAsync, CurrentTime);
    time_t started = time(NULL);
    int frame = 0;
    for (;;) {
        while (XPending(display)) {
            XEvent e;
            XNextEvent(display, &e);
            if ((e.type == KeyPress || e.type == ButtonPress) &&
                time(NULL) - started > 1)
                return 0;
        }
        for (int y = 0; y < h; y += 4) {
            int t = y * 255 / (h ? h : 1);
            unsigned long color =
                ((unsigned long)(36 + t / 3) << 16) |
                ((unsigned long)(23 + t / 6) << 8) |
                (unsigned long)(57 + t / 2);
            fill(0, y, w, 4, color);
        }
        time_t now = time(NULL);
        struct tm tm;
        localtime_r(&now, &tm);
        char clock_text[16], date_text[64];
        strftime(clock_text, sizeof clock_text, "%H:%M", &tm);
        strftime(date_text, sizeof date_text, "%A %d %B", &tm);
        int drift_x = (frame / 30) % 120 - 60;
        int drift_y = (frame / 45) % 80 - 40;
        text(w / 2 - 130 + drift_x, h / 2 + drift_y, clock_text,
             0xffffff, 96);
        text(w / 2 - 90 + drift_x, h / 2 + 44 + drift_y,
             date_text, 0xd8cffb, 22);
        XFlush(display);
        frame++;
        usleep(100000);
    }
}

/* ---------------- disk usage ---------------- */

static int run_disk(void)
{
    static disk_entry entries[DISKUSAGE_MAX];
    size_t count = diskusage_scan(entries, DISKUSAGE_MAX);
    const char *home = getenv("HOME");
    uint64_t home_size = home ? diskusage_dir_size(home) : 0;
    open_window("Aurora Disk Usage", 640, 560);
    for (;;) {
        while (XPending(display)) {
            XEvent e;
            XNextEvent(display, &e);
            if (e.type == KeyPress) {
                KeySym key;
                XLookupString(&e.xkey, NULL, 0, &key, NULL);
                if (key == XK_Escape || key == XK_q)
                    return 0;
            }
        }
        fill(0, 0, win_w, win_h, AURORA_BG);
        text(24, 44, "Disk Usage", AURORA_TEXT, 22);
        for (size_t i = 0; i < count && i < 8; i++) {
            int y = 70 + (int)i * 52;
            char line[160];
            snprintf(line, sizeof line, "%.100s  %.1f / %.1f GiB",
                     entries[i].mount,
                     entries[i].used / 1073741824.0,
                     entries[i].total / 1073741824.0);
            text(24, y + 16, line, AURORA_TEXT, 14);
            fill(24, y + 24, win_w - 48, 10, AURORA_TONAL);
            if (entries[i].total)
                fill(24, y + 24,
                     (int)((win_w - 48) * entries[i].used /
                           entries[i].total),
                     10, AURORA_PRIMARY);
        }
        char home_line[128];
        snprintf(home_line, sizeof home_line,
                 "Home folder: %.2f GiB",
                 home_size / 1073741824.0);
        text(24, win_h - 24, home_line, AURORA_MUTED, 14);
        XFlush(display);
        usleep(500000);
    }
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        fprintf(stderr,
                "usage: aurora-utilities calc|notes [file]|calendar|"
                "tasks|image <file>\n");
        return 2;
    }
    if (!strcmp(argv[1], "calc"))
        return run_calc();
    if (!strcmp(argv[1], "notes"))
        return run_notes(argc > 2 ? argv[2] : NULL);
    if (!strcmp(argv[1], "tasks"))
        return run_tasks();
    if (!strcmp(argv[1], "disk"))
        return run_disk();
    if (!strcmp(argv[1], "screensaver"))
        return run_screensaver();
    if (!strcmp(argv[1], "search"))
        return run_search();
    if (!strcmp(argv[1], "recent"))
        return run_recent();
    if (!strcmp(argv[1], "autostart"))
        return run_autostart();
    if (!strcmp(argv[1], "calendar"))
        return run_calendar();
    if (!strcmp(argv[1], "image"))
        return run_image(argc > 2 ? argv[2] : NULL);
    fprintf(stderr, "unknown utility: %s\n", argv[1]);
    return 2;
}
