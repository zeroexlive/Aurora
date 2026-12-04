/*
 * Aurora Locker: fullscreen X11 lock screen.
 *
 * Grabs keyboard and pointer, authenticates through PAM
 * (libpam loaded at runtime; service from AURORA_PAM_SERVICE,
 * default "login"). Fails closed: without PAM or on any error
 * the session stays locked. The password buffer is wiped after
 * every attempt. This is not yet proven against a real display
 * manager session; see docs/ROADMAP.md.
 */
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <dlfcn.h>
#include <stdbool.h>
#include <pwd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include "ui_scale.h"

/* Minimal stable PAM ABI (security/pam_appl.h equivalents). */
struct pam_message {
    int msg_style;
    const char *msg;
};
struct pam_response {
    char *resp;
    int resp_retcode;
};
struct pam_conv {
    int (*conv)(int, const struct pam_message **,
                struct pam_response **, void *);
    void *appdata_ptr;
};
typedef struct pam_handle pam_handle_t;
typedef int (*pam_start_fn)(const char *, const char *,
                            const struct pam_conv *, pam_handle_t **);
typedef int (*pam_authenticate_fn)(pam_handle_t *, int);
typedef int (*pam_acct_mgmt_fn)(pam_handle_t *, int);
typedef int (*pam_end_fn)(pam_handle_t *, int);

#define PAM_PROMPT_ECHO_OFF 1
#define PAM_SUCCESS 0

static const char *entered_password;

static int conversation(int count, const struct pam_message **messages,
                        struct pam_response **responses, void *data)
{
    (void)data;
    struct pam_response *reply = calloc((size_t)count, sizeof *reply);
    if (!reply)
        return 1;
    for (int i = 0; i < count; i++) {
        if (messages[i]->msg_style == PAM_PROMPT_ECHO_OFF)
            reply[i].resp = strdup(entered_password);
    }
    *responses = reply;
    return PAM_SUCCESS;
}

static bool pam_authenticate_user(const char *user,
                                  const char *password)
{
    void *library = dlopen("libpam.so.0", RTLD_NOW);
    if (!library)
        return false;
    pam_start_fn pam_start;
    pam_authenticate_fn pam_authenticate;
    pam_acct_mgmt_fn pam_acct_mgmt;
    pam_end_fn pam_end;
    *(void **)&pam_start = dlsym(library, "pam_start");
    *(void **)&pam_authenticate = dlsym(library, "pam_authenticate");
    *(void **)&pam_acct_mgmt = dlsym(library, "pam_acct_mgmt");
    *(void **)&pam_end = dlsym(library, "pam_end");
    if (!pam_start || !pam_authenticate || !pam_acct_mgmt || !pam_end) {
        dlclose(library);
        return false;
    }
    const char *service = getenv("AURORA_PAM_SERVICE");
    if (!service || !*service)
        service = "login";
    entered_password = password;
    struct pam_conv conv = {.conv = conversation};
    pam_handle_t *handle = NULL;
    int result = pam_start(service, user, &conv, &handle);
    if (result == PAM_SUCCESS)
        result = pam_authenticate(handle, 0);
    if (result == PAM_SUCCESS)
        result = pam_acct_mgmt(handle, 0);
    if (handle)
        pam_end(handle, result);
    entered_password = NULL;
    dlclose(library);
    return result == PAM_SUCCESS;
}

int main(void)
{
    Display *display = XOpenDisplay(NULL);
    if (!display) {
        fprintf(stderr, "aurora-locker: no display\n");
        return 1;
    }
    int screen = DefaultScreen(display);
    int width = DisplayWidth(display, screen);
    int height = DisplayHeight(display, screen);
    int scale = aurora_ui_scale_percent(display);
    XSetWindowAttributes attributes = {.override_redirect = True,
                                       .background_pixel = 0x171126};
    Window window = XCreateWindow(
        display, RootWindow(display, screen), 0, 0, width, height, 0,
        CopyFromParent, InputOutput, CopyFromParent,
        CWOverrideRedirect | CWBackPixel, &attributes);
    XStoreName(display, window, "Aurora Locker");
    XSelectInput(display, window, ExposureMask | KeyPressMask);
    XMapRaised(display, window);

    /* Grab input; retry briefly while other grabs release. */
    bool grabbed = false;
    for (int attempt = 0; attempt < 50 && !grabbed; attempt++) {
        int keyboard = XGrabKeyboard(display, window, True,
                                     GrabModeAsync, GrabModeAsync,
                                     CurrentTime);
        int pointer = XGrabPointer(display, window, True, 0,
                                   GrabModeAsync, GrabModeAsync,
                                   None, None, CurrentTime);
        grabbed = keyboard == GrabSuccess && pointer == GrabSuccess;
        if (!grabbed) {
            XUngrabKeyboard(display, CurrentTime);
            XUngrabPointer(display, CurrentTime);
            struct timespec delay = {.tv_nsec = 100 * 1000 * 1000};
            nanosleep(&delay, NULL);
        }
    }
    if (!grabbed) {
        fprintf(stderr, "aurora-locker: could not grab input\n");
        return 1;
    }

    struct passwd *passwd = getpwuid(getuid());
    const char *user = passwd ? passwd->pw_name : "";
    char password[128];
    size_t length = 0;
    const char *status = "Enter password";
    GC gc = XCreateGC(display, window, 0, NULL);

    for (;;) {
        XEvent event;
        XNextEvent(display, &event);
        if (event.type == KeyPress) {
            KeySym symbol = XLookupKeysym(&event.xkey, 0);
            if (symbol == XK_Return || symbol == XK_KP_Enter) {
                password[length] = '\0';
                bool ok = pam_authenticate_user(user, password);
                explicit_bzero(password, sizeof password);
                length = 0;
                if (ok)
                    break;
                status = "Authentication failed";
            } else if (symbol == XK_BackSpace) {
                if (length)
                    password[--length] = '\0';
            } else if (symbol == XK_Escape) {
                explicit_bzero(password, sizeof password);
                length = 0;
            } else {
                char text[8];
                int count = XLookupString(&event.xkey, text,
                                          sizeof text, NULL, NULL);
                for (int i = 0; i < count; i++)
                    if (text[i] >= 32 && text[i] < 127 &&
                        length < sizeof password - 1)
                        password[length++] = text[i];
            }
        }
        if (event.type == Expose || event.type == KeyPress) {
            XSetForeground(display, gc, 0x171126);
            XFillRectangle(display, window, gc, 0, 0, width, height);
            XSetForeground(display, gc, 0xffffff);
            XDrawString(display, window, gc, width / 2 - aurora_scale_px(scale, 60),
                        height / 2 - aurora_scale_px(scale, 40), "Aurora Locked", 13);
            XDrawString(display, window, gc, width / 2 - aurora_scale_px(scale, 60),
                        height / 2 - aurora_scale_px(scale, 16), status, (int)strlen(status));
            char dots[64];
            size_t shown = length < sizeof dots - 1
                               ? length
                               : sizeof dots - 1;
            memset(dots, '*', shown);
            dots[shown] = '\0';
            XDrawString(display, window, gc, width / 2 - aurora_scale_px(scale, 60),
                        height / 2 + aurora_scale_px(scale, 16), dots, (int)shown);
            XFlush(display);
        }
    }
    explicit_bzero(password, sizeof password);
    XUngrabKeyboard(display, CurrentTime);
    XUngrabPointer(display, CurrentTime);
    XFreeGC(display, gc);
    XDestroyWindow(display, window);
    XCloseDisplay(display);
    return 0;
}
