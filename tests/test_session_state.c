#define _POSIX_C_SOURCE 200809L
#include "session_state.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

int main(void)
{
    char dir[] = "/tmp/aurora-session-XXXXXX";
    assert(mkdtemp(dir));
    setenv("XDG_CONFIG_HOME", dir, 1);
    session_window in[] = {{"firefox", 0},
                           {"org.gnome.Nautilus", 2},
                           {"bad class!", 1}};
    assert(session_state_save(in, 3));
    session_window out[8];
    size_t count = session_state_load(out, 8);
    assert(count == 2);
    assert(!strcmp(out[0].wm_class, "firefox"));
    assert(out[1].workspace == 2);
    assert(!strcmp(out[1].wm_class, "org.gnome.Nautilus"));
    puts("session-state ok");
    return 0;
}
