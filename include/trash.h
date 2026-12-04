#ifndef AURORA_TRASH_H
#define AURORA_TRASH_H

#include <stdbool.h>
#include <stddef.h>

/*
 * Freedesktop home trash: $XDG_DATA_HOME/Trash/{files,info} with
 * .trashinfo metadata (percent-encoded original path, deletion
 * date). Restore never overwrites; empty deletes recursively
 * without following symlinks, with bounded depth/entries.
 */

/* Trash files directory (created on demand when create is true). */
bool trash_files_dir(char *out, size_t size, bool create);

/* Move path into the trash. */
bool trash_put(const char *path);

/* Restore trashed entry by its trash name to its original path. */
bool trash_restore(const char *name);

/* Permanently delete every trashed entry. Returns count removed,
 * or -1 on error. */
int trash_empty(void);

#endif
