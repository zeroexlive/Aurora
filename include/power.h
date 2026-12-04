#ifndef AURORA_POWER_H
#define AURORA_POWER_H

#include <stdbool.h>

/*
 * logind power actions (org.freedesktop.login1).
 *
 * Actions are requested with interactive=true so polkit can
 * challenge when policy requires it. The shell additionally
 * requires its own two-step confirmation before calling here.
 * AURORA_LOGIND_BUS=session redirects to the session bus for
 * tests with a fake login1 service.
 */
typedef enum {
    POWER_OFF,
    POWER_REBOOT,
    POWER_SUSPEND,
    POWER_HIBERNATE,
    POWER_INVALID
} power_action;

power_action power_parse(const char *name);
const char *power_name(power_action action);
/* "yes", "challenge", "no", "na", or NULL when unavailable. */
const char *power_can(power_action action);
bool power_execute(power_action action);

#endif
