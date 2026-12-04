#ifndef AURORA_BATTERY_H
#define AURORA_BATTERY_H

#include <stdbool.h>

/*
 * Battery state from sysfs (/sys/class/power_supply, overridable
 * with AURORA_POWER_SUPPLY_DIR for tests).
 */
typedef struct {
    bool present;
    int capacity; /* 0-100, -1 unknown */
    bool discharging;
} battery_state;

battery_state battery_read(void);
/*
 * Warning threshold crossed: 20, 10 or 5 when discharging at or
 * below it and not already warned at that level; 0 otherwise.
 * Charging resets via last_warned=0 from the caller.
 */
int battery_warning_level(int capacity, bool discharging,
                          int last_warned);

#endif
