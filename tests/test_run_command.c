#define _POSIX_C_SOURCE 200809L
#include "run_command.h"

#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

int main(void)
{
    char storage[1024];
    char *argv[RUN_COMMAND_MAX_ARGS + 1];
    int argc = run_command_parse(
        "firefox --new-window \"https://example.com/a b\" 'x y' a\\ b",
        storage, sizeof storage, argv);
    assert(argc == 5);
    assert(!strcmp(argv[0], "firefox"));
    assert(!strcmp(argv[2], "https://example.com/a b"));
    assert(!strcmp(argv[3], "x y"));
    assert(!strcmp(argv[4], "a b"));
    assert(argv[5] == NULL);
    assert(run_command_parse("", storage, sizeof storage, argv) ==
           0);
    assert(run_command_parse("\"unterminated", storage,
                             sizeof storage, argv) == -1);
    /* No shell expansion: $HOME stays literal. */
    argc = run_command_parse("echo $HOME; rm", storage,
                             sizeof storage, argv);
    assert(argc == 3 && !strcmp(argv[1], "$HOME;"));

    char dir[] = "/tmp/aurora-run-XXXXXX";
    assert(mkdtemp(dir));
    setenv("XDG_DATA_HOME", dir, 1);
    assert(run_command_history_add("firefox"));
    assert(run_command_history_add("aurora-files /tmp"));
    assert(run_command_history_add("firefox"));
    char lines[10][256];
    size_t count = run_command_history_load(lines, 10);
    assert(count == 2);
    assert(!strcmp(lines[0], "firefox"));
    assert(!strcmp(lines[1], "aurora-files /tmp"));
    assert(!run_command_history_add("bad\ncommand"));
    puts("run-command ok");
    return 0;
}
