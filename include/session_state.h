#ifndef AURORA_SESSION_STATE_H
#define AURORA_SESSION_STATE_H

#include <stdbool.h>
#include <stddef.h>

/*
 * Session save/restore: on logout, record open windows as
 * "workspace<TAB>wm-class" lines in a private config file; on
 * login (opt-in), relaunch matching desktop entries.
 */

#define SESSION_STATE_MAX 64

typedef struct {
    char wm_class[128];
    int workspace;
} session_window;

bool session_state_save(const session_window *windows, size_t count);
size_t session_state_load(session_window *windows, size_t cap);

#endif
