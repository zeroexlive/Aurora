#ifndef AURORA_SETTINGS_H
#define AURORA_SETTINGS_H

#include <stdbool.h>
#include <stddef.h>

/*
 * Enumerated preferences, one private file per key under
 * $XDG_CONFIG_HOME/aurora-native (0700 dir, 0600 files).
 * Schema version 1 is recorded in the "schema-version" file on
 * the first transactional apply.
 */
#define SETTINGS_SCHEMA_VERSION 1
#define SETTINGS_TRANSACTION_MAX 32
#define SETTINGS_VALUE_MAX 1024

bool settings_read(const char *key, char *out, size_t cap);
bool settings_write(const char *key, const char *value);
bool settings_valid(const char *key, const char *value);

/*
 * Apply a set of changes atomically enough for a desktop shell:
 * every key/value is validated first, previous values are backed
 * up in memory, and any write failure rolls the earlier keys back
 * to their previous values (or removes keys that did not exist).
 */
bool settings_apply(const char *const *keys,
                    const char *const *values, size_t count);

#endif
