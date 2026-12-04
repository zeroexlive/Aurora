#include "glib_loop.h"

#include <stdbool.h>

#ifdef AURORA_GIO
#include <gio/gio.h>

static GMainContext *context;
static GPollFD glib_fds[16];
static int glib_count;
static gint glib_priority;
static bool acquired;

static short poll_events(gushort events)
{
    short result = 0;
    if (events & G_IO_IN)
        result |= POLLIN;
    if (events & G_IO_OUT)
        result |= POLLOUT;
    if (events & G_IO_PRI)
        result |= POLLPRI;
    if (events & G_IO_ERR)
        result |= POLLERR;
    if (events & G_IO_HUP)
        result |= POLLHUP;
    return result;
}

static gushort glib_events(short events)
{
    gushort result = 0;
    if (events & POLLIN)
        result |= G_IO_IN;
    if (events & POLLOUT)
        result |= G_IO_OUT;
    if (events & POLLPRI)
        result |= G_IO_PRI;
    if (events & POLLERR)
        result |= G_IO_ERR;
    if (events & POLLHUP)
        result |= G_IO_HUP;
    if (events & POLLNVAL)
        result |= G_IO_NVAL;
    return result;
}

int glib_loop_poll_fds(struct pollfd *fds, int max_fds, int *timeout_ms)
{
    if (!fds || max_fds <= 0 || !timeout_ms || acquired)
        return 0;
    context = g_main_context_default();
    if (!g_main_context_acquire(context))
        return 0;
    acquired = true;
    g_main_context_prepare(context, &glib_priority);
    gint glib_timeout = -1;
    int wanted = max_fds < 16 ? max_fds : 16;
    glib_count = g_main_context_query(context, glib_priority,
                                      &glib_timeout, glib_fds, wanted);
    if (glib_count > wanted)
        glib_count = wanted;
    for (int i = 0; i < glib_count; i++) {
        fds[i].fd = glib_fds[i].fd;
        fds[i].events = poll_events(glib_fds[i].events);
        fds[i].revents = 0;
    }
    if (glib_timeout >= 0 && glib_timeout < *timeout_ms)
        *timeout_ms = glib_timeout;
    return glib_count;
}

void glib_loop_dispatch(struct pollfd *fds, int count)
{
    if (!acquired)
        return;
    if (fds && count > glib_count)
        count = glib_count;
    for (int i = 0; fds && i < count; i++)
        glib_fds[i].revents = glib_events(fds[i].revents);
    if (g_main_context_check(context, glib_priority, glib_fds,
                             glib_count))
        g_main_context_dispatch(context);
    g_main_context_release(context);
    acquired = false;
    glib_count = 0;
}
#else
int glib_loop_poll_fds(struct pollfd *fds, int max_fds, int *timeout_ms)
{
    (void)fds;
    (void)max_fds;
    (void)timeout_ms;
    return 0;
}

void glib_loop_dispatch(struct pollfd *fds, int count)
{
    (void)fds;
    (void)count;
}
#endif
