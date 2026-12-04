/*
 * Aurora Clipboard GUI: history list over the aurora-clipboard
 * backend (fixed argv, no shell). Capture is explicit/opt-in:
 * nothing is recorded until the user presses Capture, and the
 * backend's private mode stops capture entirely.
 */
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#include "ui_scale.h"

#define MAX_CLIPS 100

typedef struct {
    long id;
    char kind[16];
    int pinned;
    char label[256];
} clip;

static clip clips[MAX_CLIPS];
static size_t clip_count;
static int selected = -1;
static char status[256] = "Capture is manual/opt-in";
static Display *display;
static Window window;
static GC gc;
static int width = 640, height = 480, scale = 100;

static void refresh(void)
{
    clip_count = 0;
    selected = -1;
    int pipefd[2];
    if (pipe(pipefd) != 0)
        return;
    pid_t pid = fork();
    if (pid == 0) {
        dup2(pipefd[1], STDOUT_FILENO);
        close(pipefd[0]);
        close(pipefd[1]);
        execlp("aurora-clipboard", "aurora-clipboard", "list",
               (char *)NULL);
        _exit(127);
    }
    close(pipefd[1]);
    FILE *input = fdopen(pipefd[0], "r");
    char line[512];
    while (input && clip_count < MAX_CLIPS &&
           fgets(line, sizeof line, input)) {
        clip *entry = &clips[clip_count];
        char *save = NULL;
        char *id = strtok_r(line, "\t", &save);
        char *kind = strtok_r(NULL, "\t", &save);
        char *pinned = strtok_r(NULL, "\t", &save);
        char *label = strtok_r(NULL, "\n", &save);
        if (!id || !kind || !pinned || !label)
            continue;
        entry->id = strtol(id, NULL, 10);
        snprintf(entry->kind, sizeof entry->kind, "%s", kind);
        entry->pinned = atoi(pinned);
        snprintf(entry->label, sizeof entry->label, "%s", label);
        clip_count++;
    }
    if (input)
        fclose(input);
    int result;
    waitpid(pid, &result, 0);
}

static bool run_backend(const char *command, long id)
{
    pid_t pid = fork();
    if (pid < 0)
        return false;
    if (pid == 0) {
        char id_text[32];
        if (id >= 0) {
            snprintf(id_text, sizeof id_text, "%ld", id);
            execlp("aurora-clipboard", "aurora-clipboard", command,
                   id_text, (char *)NULL);
        } else {
            execlp("aurora-clipboard", "aurora-clipboard", command,
                   (char *)NULL);
        }
        _exit(127);
    }
    int result;
    return waitpid(pid, &result, 0) == pid && WIFEXITED(result) &&
           WEXITSTATUS(result) == 0;
}

static int sc(int value) { return aurora_scale_px(scale, value); }

static void fill(int x, int y, int w, int h, unsigned long color)
{
    XSetForeground(display, gc, color);
    XFillRectangle(display, window, gc, sc(x), sc(y),
                   (unsigned)sc(w), (unsigned)sc(h));
}

static void text(int x, int y, const char *value,
                 unsigned long color)
{
    XSetForeground(display, gc, color);
    XDrawString(display, window, gc, sc(x), sc(y), value,
                (int)strlen(value));
}

static void draw(void)
{
    fill(0, 0, width, height, 0x171126);
    text(16, 28, "AURORA CLIPBOARD", 0xffffff);
    const char *buttons[] = {"Capture", "Copy", "Pin", "Delete",
                             "Private", "Refresh"};
    for (int i = 0; i < 6; i++) {
        fill(16 + i * 100, 40, 92, 28, 0x2a2145);
        text(24 + i * 100, 58, buttons[i], 0xffffff);
    }
    int rows = (height - 110) / 26;
    for (int i = 0; i < rows && (size_t)i < clip_count; i++) {
        int y = 80 + i * 26;
        if (i == selected)
            fill(12, y - 16, width - 24, 24, 0x9853e7);
        char line[320];
        snprintf(line, sizeof line, "%s%s %.200s",
                 clips[i].pinned ? "* " : "",
                 clips[i].kind, clips[i].label);
        text(20, y, line, 0xffffff);
    }
    if (!clip_count)
        text(20, 96, "No clips yet. Press Capture to record the "
                     "current clipboard.",
             0xaaaaaa);
    text(16, height - 14, status, 0xaaaaaa);
    XFlush(display);
}

int main(void)
{
    display = XOpenDisplay(NULL);
    if (!display) {
        fprintf(stderr, "aurora-clipboard-gui: no display\n");
        return 1;
    }
    int screen = DefaultScreen(display);
    scale = aurora_ui_scale_percent(display);
    window = XCreateSimpleWindow(display, RootWindow(display, screen),
                                 40, 40, sc(width), sc(height), 0, 0,
                                 0x171126);
    XStoreName(display, window, "Aurora Clipboard");
    Atom close_atom = XInternAtom(display, "WM_DELETE_WINDOW", False);
    XSetWMProtocols(display, window, &close_atom, 1);
    gc = XCreateGC(display, window, 0, NULL);
    XSelectInput(display, window,
                 ExposureMask | KeyPressMask | ButtonPressMask |
                     StructureNotifyMask);
    refresh();
    XMapWindow(display, window);
    for (;;) {
        XEvent event;
        XNextEvent(display, &event);
        if (event.type == ClientMessage &&
            (Atom)event.xclient.data.l[0] == close_atom)
            break;
        if (event.type == ConfigureNotify) {
            width = aurora_logical_px(scale, event.xconfigure.width);
            height = aurora_logical_px(scale, event.xconfigure.height);
        } else if (event.type == ButtonPress &&
                   event.xbutton.button == 1) {
            int x = aurora_logical_px(scale, event.xbutton.x);
            int y = aurora_logical_px(scale, event.xbutton.y);
            if (y >= 40 && y < 68 && x >= 16) {
                int button = (x - 16) / 100;
                long id = selected >= 0 ? clips[selected].id : -1;
                switch (button) {
                case 0:
                    snprintf(status, sizeof status, "%s",
                             run_backend("capture", -1)
                                 ? "Captured current clipboard"
                                 : "Nothing captured (empty/private)");
                    refresh();
                    break;
                case 1:
                    if (id >= 0)
                        snprintf(status, sizeof status, "%s",
                                 run_backend("copy", id)
                                     ? "Copied to clipboard"
                                     : "Copy failed");
                    break;
                case 2:
                    if (id >= 0) {
                        run_backend("pin", id);
                        refresh();
                    }
                    break;
                case 3:
                    if (id >= 0) {
                        run_backend("delete", id);
                        snprintf(status, sizeof status, "Deleted");
                        refresh();
                    }
                    break;
                case 4:
                    run_backend("private", -1);
                    snprintf(status, sizeof status,
                             "Private mode: capture stopped");
                    break;
                case 5:
                    refresh();
                    break;
                }
            } else if (y >= 64) {
                int index = (y - 64) / 26;
                if (index >= 0 && (size_t)index < clip_count)
                    selected = index;
            }
        } else if (event.type == KeyPress) {
            KeySym symbol = XLookupKeysym(&event.xkey, 0);
            if (symbol == XK_Escape)
                break;
            if (symbol == XK_Down &&
                selected + 1 < (int)clip_count)
                selected++;
            if (symbol == XK_Up && selected > 0)
                selected--;
            if (symbol == XK_Return && selected >= 0)
                snprintf(status, sizeof status, "%s",
                         run_backend("copy", clips[selected].id)
                             ? "Copied to clipboard"
                             : "Copy failed");
        }
        draw();
    }
    XFreeGC(display, gc);
    XDestroyWindow(display, window);
    XCloseDisplay(display);
    return 0;
}
