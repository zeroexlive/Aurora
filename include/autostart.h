#ifndef AURORA_AUTOSTART_H
#define AURORA_AUTOSTART_H

#include <stdbool.h>
#include <stddef.h>

/*
 * XDG autostart entries from the user config dir and
 * /etc/xdg/autostart. Toggling writes a user override copy with
 * Hidden=true/false, the standard mechanism.
 */

#define AUTOSTART_MAX 64

typedef struct {
    char id[128];   /* desktop file basename */
    char name[128];
    bool enabled;
    bool user; /* entry lives in the user dir */
} autostart_entry;

size_t autostart_scan(autostart_entry *entries, size_t cap);
bool autostart_set_enabled(const char *id, bool enabled);

#endif
