/*
 * Aurora logout dialog: lock, log out, suspend, hibernate,
 * restart, shut down. Power actions go through the shell IPC
 * two-step confirmation (logind + polkit behind it). Logging out
 * first saves open windows for optional session restore.
 * `aurora-logout --restore` relaunches saved windows.
 */
#define _GNU_SOURCE
#include "design_tokens.h"
#include "palette.h"
#include "font.h"
#include "launcher.h"
#include "session_state.h"
#include "ui_scale.h"

#include <X11/Xatom.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/wait.h>
#include <unistd.h>

#define WIDTH 520
#define HEIGHT 420

static Display *display;
static Window window;
static GC gc;
static int scale = 100;
static int confirm_action = -1;
static char status[160];

static const char *labels[] = {"Lock",    "Log out", "Suspend",
                               "Hibernate", "Restart", "Shut down"};
#define ACTION_COUNT 6

static int sc(int value) { return aurora_scale_px(scale, value); }

/* Run aurora-ctl with fixed argv, capture first reply line. */
static bool ctl(const char *arg1, const char *arg2)
{
    int pipefd[2];
    if (pipe(pipefd))
        return false;
    pid_t pid = fork();
    if (pid < 0)
        return false;
    if (!pid) {
        dup2(pipefd[1], STDOUT_FILENO);
        close(pipefd[0]);
        close(pipefd[1]);
        if (arg2)
            execlp("aurora-ctl", "aurora-ctl", arg1, arg2,
                   (char *)NULL);
        else
            execlp("aurora-ctl", "aurora-ctl", arg1, (char *)NULL);
        _exit(127);
    }
    close(pipefd[1]);
    char reply[256] = "";
    ssize_t n = read(pipefd[0], reply, sizeof reply - 1);
    if (n > 0)
        reply[n] = '\0';
    close(pipefd[0]);
    int child_status = 0;
    waitpid(pid, &child_status, 0);
    reply[strcspn(reply, "\r\n")] = '\0';
    snprintf(status, sizeof status, "%.150s", reply);
    return WIFEXITED(child_status) &&
           WEXITSTATUS(child_status) == 0;
}

static void save_windows(void)
{
    Atom list_atom = XInternAtom(display, "_NET_CLIENT_LIST", True);
    Atom desktop_atom = XInternAtom(display, "_NET_WM_DESKTOP", True);
    Atom type;
    int format;
    unsigned long count = 0, after = 0;
    unsigned char *data = NULL;
    Window root = RootWindow(display, DefaultScreen(display));
    if (list_atom == None ||
        XGetWindowProperty(display, root, list_atom, 0, 1024, False,
                           XA_WINDOW, &type, &format, &count, &after,
                           &data) != Success ||
        !data)
        return;
    Window *windows = (Window *)data;
    session_window saved[SESSION_STATE_MAX];
    size_t saved_count = 0;
    for (unsigned long i = 0;
         i < count && saved_count < SESSION_STATE_MAX; i++) {
        XClassHint hint = {NULL, NULL};
        if (!XGetClassHint(display, windows[i], &hint))
            continue;
        const char *name = hint.res_class ? hint.res_class
                                          : hint.res_name;
        int workspace = 0;
        unsigned char *desk = NULL;
        unsigned long desk_count = 0;
        if (desktop_atom != None &&
            XGetWindowProperty(display, windows[i], desktop_atom, 0,
                               1, False, XA_CARDINAL, &type, &format,
                               &desk_count, &after, &desk) ==
                Success &&
            desk) {
            workspace = (int)*(unsigned long *)desk;
            if (workspace < 0 || workspace > 31)
                workspace = 0;
            XFree(desk);
        }
        if (name && *name) {
            snprintf(saved[saved_count].wm_class, 128, "%s", name);
            saved[saved_count].workspace = workspace;
            saved_count++;
        }
        if (hint.res_name)
            XFree(hint.res_name);
        if (hint.res_class)
            XFree(hint.res_class);
    }
    XFree(data);
    session_state_save(saved, saved_count);
}

static bool do_action(int action)
{
    switch (action) {
    case 0:
        return ctl("lock", NULL);
    case 1:
        save_windows();
        return ctl("quit", NULL);
    case 2:
        return ctl("power", "suspend") && ctl("power-confirm", NULL);
    case 3:
        return ctl("power", "hibernate") &&
               ctl("power-confirm", NULL);
    case 4:
        save_windows();
        return ctl("power", "reboot") && ctl("power-confirm", NULL);
    case 5:
        save_windows();
        return ctl("power", "poweroff") &&
               ctl("power-confirm", NULL);
    }
    return false;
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
    const char *user = getenv("USER");
    char title[128];
    snprintf(title, sizeof title, "Goodbye%s%s",
             user ? ", " : "", user ? user : "");
    text(24, 42, title, AURORA_TEXT, 20);
    for (int i = 0; i < ACTION_COUNT; i++) {
        int x = 24 + (i % 3) * 160;
        int y = 70 + (i / 3) * 110;
        fill(x, y, 148, 96,
             confirm_action == i ? AURORA_PRIMARY : AURORA_SURFACE);
        text(x + 16, y + 54, labels[i],
             confirm_action == i ? 0xffffff : AURORA_TEXT, 15);
    }
    if (confirm_action >= 0) {
        char prompt[160];
        snprintf(prompt, sizeof prompt,
                 "Click %s again to confirm, Esc to cancel",
                 labels[confirm_action]);
        text(24, HEIGHT - 44, prompt, AURORA_TEXT, 13);
    }
    if (status[0])
        text(24, HEIGHT - 18, status, AURORA_MUTED, 11);
    XFlush(display);
}

static int restore(void)
{
    session_window saved[SESSION_STATE_MAX];
    size_t count = session_state_load(saved, SESSION_STATE_MAX);
    if (!count)
        return 0;
    launch_index index;
    launch_load(&index);
    int launched = 0;
    for (size_t i = 0; i < count; i++) {
        for (size_t j = 0; j < index.count; j++) {
            const launch_app *app = &index.apps[j];
            bool match =
                (app->wm_class &&
                 !strcasecmp(app->wm_class, saved[i].wm_class)) ||
                (app->id &&
                 !strncasecmp(app->id, saved[i].wm_class,
                              strlen(saved[i].wm_class)));
            if (match) {
                if (launch_run(app, -1))
                    launched++;
                break;
            }
        }
    }
    launch_free(&index);
    printf("restored %d of %zu saved windows\n", launched, count);
    return 0;
}

int main(int argc, char **argv)
{
    palette_apply_from_settings();display = XOpenDisplay(NULL);
    if (!display) {
        fprintf(stderr, "aurora-logout: no display\n");
        return 1;
    }
    if (argc == 2 && !strcmp(argv[1], "--restore"))
        return restore();
    int screen = DefaultScreen(display);
    scale = aurora_ui_scale_percent(display);
    window = XCreateSimpleWindow(display, RootWindow(display, screen),
                                 sc(80), sc(80), sc(WIDTH),
                                 sc(HEIGHT), 0, 0, AURORA_BG);
    XStoreName(display, window, "Aurora Logout");
    XClassHint hint = {"aurora-logout", "AuroraLogout"};
    XSetClassHint(display, window, &hint);
    XSelectInput(display, window,
                 ExposureMask | ButtonPressMask | KeyPressMask);
    Atom delete_atom = XInternAtom(display, "WM_DELETE_WINDOW",
                                   False);
    XSetWMProtocols(display, window, &delete_atom, 1);
    gc = XCreateGC(display, window, 0, NULL);
    XMapWindow(display, window);

    for (;;) {
        XEvent event;
        XNextEvent(display, &event);
        if (event.type == ClientMessage &&
            (Atom)event.xclient.data.l[0] == delete_atom)
            break;
        if (event.type == KeyPress) {
            KeySym key;
            char buf[8];
            XLookupString(&event.xkey, buf, sizeof buf, &key, NULL);
            if (key == XK_Escape) {
                if (confirm_action >= 0)
                    confirm_action = -1;
                else
                    break;
            }
        }
        if (event.type == ButtonPress) {
            int x = aurora_logical_px(scale, event.xbutton.x);
            int y = aurora_logical_px(scale, event.xbutton.y);
            for (int i = 0; i < ACTION_COUNT; i++) {
                int bx = 24 + (i % 3) * 160;
                int by = 70 + (i / 3) * 110;
                if (x < bx || x >= bx + 148 || y < by ||
                    y >= by + 96)
                    continue;
                if (i == 0) { /* Lock needs no confirmation. */
                    if (do_action(i))
                        goto done;
                } else if (confirm_action == i) {
                    if (do_action(i))
                        goto done;
                    confirm_action = -1;
                } else {
                    confirm_action = i;
                    status[0] = '\0';
                }
            }
        }
        draw();
    }
done:
    XCloseDisplay(display);
    return 0;
}
