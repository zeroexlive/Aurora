#ifndef AURORA_FILEOPS_H
#define AURORA_FILEOPS_H

#include <stdbool.h>
#include <stddef.h>

/*
 * Recursive file operations for Aurora Files.
 * Copy refuses to overwrite an existing destination (conflict
 * handling is the caller's choice, never silent). Symlinks are
 * recreated, not followed. Depth and entry counts are bounded.
 */
typedef void (*fileops_progress)(const char *path, size_t done,
                                 void *data);

bool fileops_copy(const char *source, const char *destination,
                  fileops_progress progress, void *data);
bool fileops_move(const char *source, const char *destination,
                  fileops_progress progress, void *data);

#endif
