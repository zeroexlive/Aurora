#ifndef AURORA_MIMEAPPS_H
#define AURORA_MIMEAPPS_H

#include <stdbool.h>
#include <stddef.h>

/*
 * Freedesktop mimeapps.list handling for default applications.
 * Reads and writes the [Default Applications] section of
 * $XDG_CONFIG_HOME/mimeapps.list (fallback ~/.config), preserving
 * unrelated sections and entries. Writes are atomic, mode 0600.
 */

/* First default desktop ID for mime type, or false when unset. */
bool mimeapps_default(const char *mime, char *out, size_t out_size);

/* Set the default desktop ID for each of count MIME types. */
bool mimeapps_set(const char *const *mimes, size_t count,
                  const char *desktop_id);

/* Validate a desktop ID (basename ending in .desktop). */
bool mimeapps_valid_id(const char *desktop_id);

#endif
