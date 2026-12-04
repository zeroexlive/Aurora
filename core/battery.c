#include "battery.h"

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool read_text(const char *path, char *out, size_t cap)
{
    FILE *file = fopen(path, "r");
    if (!file)
        return false;
    bool ok = fgets(out, (int)cap, file) != NULL;
    fclose(file);
    if (ok)
        out[strcspn(out, "\n")] = '\0';
    return ok;
}

battery_state battery_read(void)
{
    battery_state state = {.present = false, .capacity = -1,
                           .discharging = false};
    const char *base = getenv("AURORA_POWER_SUPPLY_DIR");
    if (!base || !*base)
        base = "/sys/class/power_supply";
    DIR *dir = opendir(base);
    if (!dir)
        return state;
    struct dirent *entry;
    while ((entry = readdir(dir)) != NULL) {
        if (entry->d_name[0] == '.')
            continue;
        char path[512], type[32];
        snprintf(path, sizeof path, "%s/%s/type", base,
                 entry->d_name);
        if (!read_text(path, type, sizeof type) ||
            strcmp(type, "Battery"))
            continue;
        state.present = true;
        char text[32];
        snprintf(path, sizeof path, "%s/%s/capacity", base,
                 entry->d_name);
        if (read_text(path, text, sizeof text))
            state.capacity = atoi(text);
        snprintf(path, sizeof path, "%s/%s/status", base,
                 entry->d_name);
        if (read_text(path, text, sizeof text))
            state.discharging = !strcmp(text, "Discharging");
        break;
    }
    closedir(dir);
    return state;
}

int battery_warning_level(int capacity, bool discharging,
                          int last_warned)
{
    if (!discharging || capacity < 0)
        return 0;
    static const int levels[] = {5, 10, 20};
    for (size_t i = 0; i < sizeof levels / sizeof *levels; i++)
        if (capacity <= levels[i])
            return last_warned == levels[i] ? 0 : levels[i];
    return 0;
}
