#define _GNU_SOURCE
/*
 * Aurora Appfinder: search installed applications and run
 * commands. Type to filter, arrows to choose, Enter to launch.
 * Prefix with ">" (or type a command with no app match) to run a
 * command directly, shell-free; recent commands are remembered.
 */
#include "design_tokens.h"
#include "palette.h"
#include "font.h"
#include "launcher.h"
#include "run_command.h"
#include "ui_scale.h"

#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>

#define WIDTH 640
#define HEIGHT 480
#define ROWS 10
#define ROW_HEIGHT 36

static Display *display;
static Window window;
static GC gc;
static int scale = 100;
static launch_index app_index;
static char query[256];
static const launch_app *results[64];
static size_t result_count;
static char history[RUN_COMMAND_HISTORY_MAX][256];
static size_t history_count;
static int selected;
static char status[160];

static int sc(int value) { return aurora_scale_px(scale, value); }

static bool run_mode(void)
{
    return query[0] == '>' || (query[0] && result_count == 0);
}

static const char *command_text(void)
{
    return query[0] == '>' ? query + 1 : query;
}

static void refresh(void)
{
    const char *q = query[0] == '>' ? "" : query;
    result_count = launch_search(&app_index, q, results, 64, 0);
    history_count =
        run_command_history_load(history, RUN_COMMAND_HISTORY_MAX);
    if (selected >= (int)(run_mode() ? history_count
                                     : result_count))
        selected = 0;
}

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

static void draw(void)
{
    fill(0, 0, WIDTH, HEIGHT, AURORA_BG);
    text(20, 32, "Appfinder", AURORA_TEXT, 18);
    fill(20, 44, WIDTH - 40, 40, AURORA_SURFACE);
    char shown[300];
    snprintf(shown, sizeof shown, "%s%s", query,
             query[0] ? "" : "Search apps, or >command");
    text(32, 70, shown, query[0] ? AURORA_TEXT : AURORA_MUTED, 15);
    int y = 96;
    if (run_mode()) {
        text(20, y + 16, "Run command (Enter) - recent:",
             AURORA_MUTED, 12);
        y += 24;
        const char *filter = command_text();
        int shown_rows = 0;
        for (size_t i = 0; i < history_count && shown_rows < ROWS;
             i++) {
            if (*filter && !strcasestr(history[i], filter))
                continue;
            fill(20, y, WIDTH - 40, ROW_HEIGHT - 4,
                 shown_rows == selected ? AURORA_PRIMARY
                                        : AURORA_SURFACE);
            text(32, y + 21, history[i],
                 shown_rows == selected ? 0xffffff : AURORA_TEXT,
                 13);
            y += ROW_HEIGHT;
            shown_rows++;
        }
        if (!shown_rows)
            text(32, y + 21, command_text(), AURORA_TEXT, 13);
    } else {
        for (size_t i = 0; i < result_count && i < ROWS; i++) {
            fill(20, y, WIDTH - 40, ROW_HEIGHT - 4,
                 (int)i == selected ? AURORA_PRIMARY
                                    : AURORA_SURFACE);
            text(32, y + 21, results[i]->name,
                 (int)i == selected ? 0xffffff : AURORA_TEXT, 14);
            if (results[i]->category)
                text(WIDTH - 190, y + 21, results[i]->category,
                     (int)i == selected ? 0xffffff : AURORA_MUTED,
                     11);
            y += ROW_HEIGHT;
        }
        if (!result_count)
            text(32, y + 21, "No matching applications",
                 AURORA_MUTED, 13);
    }
    text(20, HEIGHT - 16,
         status[0] ? status
                   : "Enter launch - Esc close - > run command",
         AURORA_MUTED, 11);
    XFlush(display);
}

static bool activate(void)
{
    if (run_mode()) {
        const char *command = command_text();
        /* Prefer a selected history entry when query is bare ">". */
        char chosen[256];
        if (!*command && selected < (int)history_count) {
            snprintf(chosen, sizeof chosen, "%s",
                     history[selected]);
            command = chosen;
        }
        if (!*command)
            return false;
        if (run_command_exec(command)) {
            run_command_history_add(command);
            return true;
        }
        snprintf(status, sizeof status, "Could not run: %.100s",
                 command);
        return false;
    }
    if (selected < (int)result_count)
        return launch_run(results[selected],
                          ConnectionNumber(display));
    return false;
}

int main(void)
{
    palette_apply_from_settings();display = XOpenDisplay(NULL);
    if (!display) {
        fprintf(stderr, "aurora-appfinder: no display\n");
        return 1;
    }
    launch_load(&app_index);
    refresh();
    int screen = DefaultScreen(display);
    scale = aurora_ui_scale_percent(display);
    window = XCreateSimpleWindow(display, RootWindow(display, screen),
                                 sc(80), sc(80), sc(WIDTH),
                                 sc(HEIGHT), 0, 0, AURORA_BG);
    XStoreName(display, window, "Aurora Appfinder");
    XClassHint hint = {"aurora-appfinder", "AuroraAppfinder"};
    XSetClassHint(display, window, &hint);
    XSelectInput(display, window,
                 ExposureMask | ButtonPressMask | KeyPressMask);
    Atom delete_atom = XInternAtom(display, "WM_DELETE_WINDOW",
                                   False);
    XSetWMProtocols(display, window, &delete_atom, 1);
    gc = XCreateGC(display, window, 0, NULL);
    XMapWindow(display, window);
    XSetInputFocus(display, window, RevertToParent, CurrentTime);

    for (;;) {
        XEvent event;
        XNextEvent(display, &event);
        if (event.type == ClientMessage &&
            (Atom)event.xclient.data.l[0] == delete_atom)
            break;
        if (event.type == ButtonPress) {
            int y = aurora_logical_px(scale, event.xbutton.y);
            int base = run_mode() ? 120 : 96;
            int row = (y - base) / ROW_HEIGHT;
            size_t total = run_mode() ? history_count
                                      : result_count;
            if (row >= 0 && row < ROWS && (size_t)row < total) {
                if (row == selected && activate())
                    break;
                selected = row;
            }
        }
        if (event.type == KeyPress) {
            KeySym key;
            char buf[32];
            int n = XLookupString(&event.xkey, buf, sizeof buf,
                                  &key, NULL);
            if (key == XK_Escape)
                break;
            if (key == XK_Return || key == XK_KP_Enter) {
                if (activate())
                    break;
            } else if (key == XK_Down) {
                size_t total = run_mode() ? history_count
                                          : result_count;
                if (selected + 1 < (int)total &&
                    selected + 1 < ROWS)
                    selected++;
            } else if (key == XK_Up) {
                if (selected > 0)
                    selected--;
            } else if (key == XK_BackSpace) {
                size_t len = strlen(query);
                if (len)
                    query[len - 1] = '\0';
                selected = 0;
                refresh();
            } else if (n > 0 && buf[0] >= 32 && buf[0] < 127) {
                size_t len = strlen(query);
                if (len + 1 < sizeof query) {
                    query[len] = buf[0];
                    query[len + 1] = '\0';
                }
                selected = 0;
                refresh();
            }
        }
        draw();
    }
    launch_free(&app_index);
    XCloseDisplay(display);
    return 0;
}
