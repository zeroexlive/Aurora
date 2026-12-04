#ifndef AURORA_RUN_COMMAND_H
#define AURORA_RUN_COMMAND_H

#include <stdbool.h>
#include <stddef.h>

/*
 * Run-command support for the appfinder: shell-free argv parsing
 * (single/double quotes and backslash escapes, no expansion, no
 * pipes or redirection) and a bounded private history file.
 */

#define RUN_COMMAND_MAX_ARGS 32
#define RUN_COMMAND_HISTORY_MAX 50

/* Parse into argv (pointers into storage). Returns argc or -1. */
int run_command_parse(const char *command, char *storage,
                      size_t storage_size,
                      char *argv[RUN_COMMAND_MAX_ARGS + 1]);

/* Fork/exec the parsed command detached. */
bool run_command_exec(const char *command);

/* Append to history (deduplicated, newest last, capped). */
bool run_command_history_add(const char *command);

/* Load history newest-first into lines[][256]. Returns count. */
size_t run_command_history_load(char lines[][256], size_t cap);

#endif
