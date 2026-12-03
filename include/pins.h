#ifndef AURORA_PINS_H
#define AURORA_PINS_H

#include <stdbool.h>
#include <stddef.h>

/*
 * Persistent dock pins: an ordered list of desktop-entry IDs in
 * $XDG_CONFIG_HOME/aurora-native/pins, one ID per line. The file
 * lives in the same private (0700, owner-checked) config directory
 * as other settings and is replaced atomically.
 */
#define PINS_MAX 64

typedef struct {
    char **ids;
    size_t count;
} pin_list;

bool pins_valid_id(const char *id);
bool pins_load(pin_list *pins);
bool pins_save(const pin_list *pins);
bool pins_contains(const pin_list *pins, const char *id);
/* Toggle and persist. Sets *now_pinned when non-NULL. */
bool pins_toggle(pin_list *pins, const char *id, bool *now_pinned);
bool pins_set(pin_list *pins, const char *id, bool pinned);
void pins_free(pin_list *pins);

#endif
