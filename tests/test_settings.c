#include "settings.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

int main(void)
{
    char dir[] = "/tmp/aurora-settings-test-XXXXXX";
    assert(mkdtemp(dir));
    setenv("XDG_CONFIG_HOME", dir, 1);

    char value[32];
    assert(settings_write("theme", "dark"));

    /* Valid transaction applies all keys and records schema. */
    const char *keys[] = {"theme", "motion"};
    const char *values[] = {"light", "off"};
    assert(settings_apply(keys, values, 2));
    assert(settings_read("theme", value, sizeof value));
    assert(!strcmp(value, "light"));
    assert(settings_read("motion", value, sizeof value));
    assert(!strcmp(value, "off"));
    char path[512];
    snprintf(path, sizeof path, "%s/aurora-native/schema-version",
             dir);
    assert(access(path, F_OK) == 0);

    /* Invalid value rejects the whole transaction untouched. */
    const char *bad_values[] = {"dark", "sideways"};
    assert(!settings_apply(keys, bad_values, 2));
    assert(settings_read("theme", value, sizeof value));
    assert(!strcmp(value, "light"));

    /* Unknown key rejected. */
    const char *bad_keys[] = {"nope"};
    const char *one[] = {"on"};
    assert(!settings_apply(bad_keys, one, 1));

    /* Appearance values: theme names with spaces/plus and a
     * wallpaper path longer than the old 31-byte cap. */
    char long_value[SETTINGS_VALUE_MAX];
    assert(settings_write("icon-theme", "Papirus Dark+"));
    assert(settings_read("icon-theme", long_value, sizeof long_value));
    assert(!strcmp(long_value, "Papirus Dark+"));
    assert(settings_write("wallpaper-path",
                          "/home/user/Pictures/my wall paper.png"));
    assert(settings_read("wallpaper-path", long_value,
                         sizeof long_value));
    assert(!strcmp(long_value,
                   "/home/user/Pictures/my wall paper.png"));
    assert(!settings_write("wallpaper-path", "relative.png"));
    assert(!settings_write("wallpaper-path", "/tmp/wall.webp"));
    assert(!settings_write("icon-theme", "../escape"));

    puts("settings transaction tests passed");
    return 0;
}
