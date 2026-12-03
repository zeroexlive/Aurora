#include "pins.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

int main(void)
{
    char tmp[] = "/tmp/aurora-pins-test-XXXXXX";
    assert(mkdtemp(tmp));
    setenv("XDG_CONFIG_HOME", tmp, 1);

    assert(pins_valid_id("org.example.App.desktop"));
    assert(!pins_valid_id("../evil.desktop"));
    assert(!pins_valid_id("no-suffix"));
    assert(!pins_valid_id("with space.desktop"));

    pin_list pins = {0};
    assert(pins_load(&pins));
    assert(pins.count == 0);

    bool now = false;
    assert(pins_toggle(&pins, "firefox.desktop", &now));
    assert(now && pins.count == 1);
    assert(pins_toggle(&pins, "org.example.App.desktop", &now));
    assert(now && pins.count == 2);
    /* Duplicate pin is a no-op success. */
    assert(pins_set(&pins, "firefox.desktop", true));
    assert(pins.count == 2);

    /* Persistence across reload, order preserved. */
    pin_list reloaded = {0};
    assert(pins_load(&reloaded));
    assert(reloaded.count == 2);
    assert(!strcmp(reloaded.ids[0], "firefox.desktop"));
    assert(!strcmp(reloaded.ids[1], "org.example.App.desktop"));
    pins_free(&reloaded);

    assert(pins_toggle(&pins, "firefox.desktop", &now));
    assert(!now && pins.count == 1);
    assert(pins_load(&reloaded));
    assert(reloaded.count == 1);
    pins_free(&reloaded);
    pins_free(&pins);

    /* Private file permissions. */
    char path[1024];
    snprintf(path, sizeof path, "%s/aurora-native/pins", tmp);
    struct stat st;
    assert(!stat(path, &st));
    assert((st.st_mode & 077) == 0);
    unlink(path);
    snprintf(path, sizeof path, "%s/aurora-native", tmp);
    rmdir(path);
    rmdir(tmp);
    puts("Pin storage, toggle and persistence passed");
    return 0;
}
