#ifndef AURORA_ARCHIVE_H
#define AURORA_ARCHIVE_H

#include <stdbool.h>
#include <stddef.h>

/*
 * Archive compress/extract for Aurora Files using tar/unzip with
 * fixed argv (no shell). Extraction validates the entry listing
 * first: absolute paths, ".." components, symlinks, hardlinks,
 * devices and FIFOs are refused. Creation never overwrites.
 */

bool archive_is_archive(const char *name);

/* Extract archive into a new folder dest (must not exist). */
bool archive_extract(const char *archive_path, const char *dest);

/* Create dest.tar.gz containing the named entries of dir. */
bool archive_compress(const char *dir, const char *const *names,
                      size_t count, const char *dest);

#endif
