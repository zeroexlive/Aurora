#include "power.h"

#include <stdio.h>
#include <string.h>

static const char *const names[] = {"poweroff", "reboot", "suspend",
                                    "hibernate"};

power_action power_parse(const char *name)
{
    if (!name)
        return POWER_INVALID;
    for (int i = 0; i < POWER_INVALID; i++)
        if (!strcmp(name, names[i]))
            return (power_action)i;
    return POWER_INVALID;
}

const char *power_name(power_action action)
{
    return action >= 0 && action < POWER_INVALID ? names[action]
                                                  : "invalid";
}

#ifndef AURORA_GIO

const char *power_can(power_action action)
{
    (void)action;
    return NULL;
}

bool power_execute(power_action action)
{
    (void)action;
    return false;
}

#else

#include <gio/gio.h>
#include <stdlib.h>

static const char *const can_methods[] = {
    "CanPowerOff", "CanReboot", "CanSuspend", "CanHibernate"};
static const char *const action_methods[] = {
    "PowerOff", "Reboot", "Suspend", "Hibernate"};

static GDBusConnection *logind_bus(void)
{
    const char *override = getenv("AURORA_LOGIND_BUS");
    GBusType type = override && !strcmp(override, "session")
                        ? G_BUS_TYPE_SESSION
                        : G_BUS_TYPE_SYSTEM;
    return g_bus_get_sync(type, NULL, NULL);
}

const char *power_can(power_action action)
{
    static char result[32];
    if (action < 0 || action >= POWER_INVALID)
        return NULL;
    GDBusConnection *bus = logind_bus();
    if (!bus)
        return NULL;
    GVariant *reply = g_dbus_connection_call_sync(
        bus, "org.freedesktop.login1", "/org/freedesktop/login1",
        "org.freedesktop.login1.Manager", can_methods[action], NULL,
        G_VARIANT_TYPE("(s)"), G_DBUS_CALL_FLAGS_NONE, 2000, NULL,
        NULL);
    g_object_unref(bus);
    if (!reply)
        return NULL;
    const gchar *value;
    g_variant_get(reply, "(&s)", &value);
    snprintf(result, sizeof result, "%s", value);
    g_variant_unref(reply);
    return result;
}

bool power_execute(power_action action)
{
    if (action < 0 || action >= POWER_INVALID)
        return false;
    const char *can = power_can(action);
    if (!can || (!strcmp(can, "no") || !strcmp(can, "na")))
        return false;
    GDBusConnection *bus = logind_bus();
    if (!bus)
        return false;
    GVariant *reply = g_dbus_connection_call_sync(
        bus, "org.freedesktop.login1", "/org/freedesktop/login1",
        "org.freedesktop.login1.Manager", action_methods[action],
        g_variant_new("(b)", TRUE), NULL, G_DBUS_CALL_FLAGS_NONE,
        10000, NULL, NULL);
    g_object_unref(bus);
    if (reply)
        g_variant_unref(reply);
    return reply != NULL;
}

#endif
