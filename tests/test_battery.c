#include "battery.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>

static void write_file(const char *path, const char *text)
{
    FILE *file = fopen(path, "w");
    assert(file);
    fputs(text, file);
    fclose(file);
}

int main(void)
{
    assert(battery_warning_level(50, true, 0) == 0);
    assert(battery_warning_level(20, true, 0) == 20);
    assert(battery_warning_level(15, true, 20) == 0);
    assert(battery_warning_level(10, true, 20) == 10);
    assert(battery_warning_level(3, true, 10) == 5);
    assert(battery_warning_level(3, false, 0) == 0);
    assert(battery_warning_level(-1, true, 0) == 0);

    char dir[] = "/tmp/aurora-battery-test-XXXXXX";
    assert(mkdtemp(dir));
    char path[512];
    snprintf(path, sizeof path, "%s/BAT0", dir);
    assert(mkdir(path, 0700) == 0);
    snprintf(path, sizeof path, "%s/BAT0/type", dir);
    write_file(path, "Battery\n");
    snprintf(path, sizeof path, "%s/BAT0/capacity", dir);
    write_file(path, "17\n");
    snprintf(path, sizeof path, "%s/BAT0/status", dir);
    write_file(path, "Discharging\n");
    setenv("AURORA_POWER_SUPPLY_DIR", dir, 1);
    battery_state state = battery_read();
    assert(state.present && state.capacity == 17 &&
           state.discharging);

    puts("battery tests passed");
    return 0;
}
