#ifndef AURORA_GLIB_LOOP_H
#define AURORA_GLIB_LOOP_H

#include <poll.h>

/*
 * Expose GLib main-context sources (notifications/SNI D-Bus) to the
 * shell poll loop so D-Bus traffic wakes it immediately instead of
 * waiting for the 1-second tick. Returns the number of pollfds
 * filled; *timeout_ms is lowered when a GLib source is ready or has
 * an earlier deadline. Without GIO this is a no-op.
 */
int glib_loop_poll_fds(struct pollfd *fds, int max_fds, int *timeout_ms);
/* Complete the prepare/query cycle after poll, dispatching ready
 * GLib sources. Must be called once after every poll_fds call. */
void glib_loop_dispatch(struct pollfd *fds, int count);

#endif
