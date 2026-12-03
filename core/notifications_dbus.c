#include "notifications.h"

#include <gio/gio.h>
#include <string.h>
#include <time.h>

/*
 * org.freedesktop.Notifications service.
 *
 * Capabilities are limited to what the shell actually does:
 * actions (clickable in toast/history, ActionInvoked signal),
 * body text (markup stripped, not rendered), persistence
 * (history), and static icon names recorded with the notice.
 */
static GDBusConnection *bus;
static GDBusNodeInfo *node;
static guint registration;
static guint owner;
static notification_store *store;

static const char xml[] =
    "<node><interface name='org.freedesktop.Notifications'>"
    "<method name='GetCapabilities'>"
    "<arg type='as' direction='out'/></method>"
    "<method name='GetServerInformation'>"
    "<arg type='s' direction='out'/><arg type='s' direction='out'/>"
    "<arg type='s' direction='out'/><arg type='s' direction='out'/>"
    "</method>"
    "<method name='Notify'>"
    "<arg type='s' direction='in'/><arg type='u' direction='in'/>"
    "<arg type='s' direction='in'/><arg type='s' direction='in'/>"
    "<arg type='s' direction='in'/><arg type='as' direction='in'/>"
    "<arg type='a{sv}' direction='in'/><arg type='i' direction='in'/>"
    "<arg type='u' direction='out'/></method>"
    "<method name='CloseNotification'>"
    "<arg type='u' direction='in'/></method>"
    "<signal name='NotificationClosed'><arg type='u'/>"
    "<arg type='u'/></signal>"
    "<signal name='ActionInvoked'><arg type='u'/><arg type='s'/>"
    "</signal>"
    "</interface></node>";

void notification_signal(uint32_t id, unsigned reason)
{
    if (bus && registration)
        g_dbus_connection_emit_signal(
            bus, NULL, "/org/freedesktop/Notifications",
            "org.freedesktop.Notifications", "NotificationClosed",
            g_variant_new("(uu)", id, reason), NULL);
}

void notification_action_signal(uint32_t id, const char *action_key)
{
    if (bus && registration)
        g_dbus_connection_emit_signal(
            bus, NULL, "/org/freedesktop/Notifications",
            "org.freedesktop.Notifications", "ActionInvoked",
            g_variant_new("(us)", id, action_key), NULL);
}

static bool hint_bool(GVariant *hints, const char *name)
{
    GVariant *value =
        g_variant_lookup_value(hints, name, G_VARIANT_TYPE_BOOLEAN);
    bool result = value && g_variant_get_boolean(value);
    if (value)
        g_variant_unref(value);
    return result;
}

static void handle_notify(const gchar *sender, GVariant *parameters,
                          GDBusMethodInvocation *invocation)
{
    const gchar *app, *icon, *summary, *body;
    guint32 replace;
    gint32 timeout_ms;
    GVariant *actions_variant, *hints;
    g_variant_get(parameters, "(&su&s&s&s@as@a{sv}i)", &app, &replace,
                  &icon, &summary, &body, &actions_variant, &hints,
                  &timeout_ms);

    gsize action_count = 0;
    const gchar **actions =
        g_variant_get_strv(actions_variant, &action_count);
    /* Odd trailing element is malformed; ignore it. */
    if (action_count % 2)
        action_count--;

    notification_options options = {
        .icon = icon,
        .sender = sender,
        .actions = actions,
        .urgency = 1,
        .resident = hint_bool(hints, "resident"),
        .transient = hint_bool(hints, "transient"),
    };
    GVariant *urgency = g_variant_lookup_value(
        hints, "urgency", G_VARIANT_TYPE_BYTE);
    if (urgency) {
        options.urgency = g_variant_get_byte(urgency);
        g_variant_unref(urgency);
    }

    uint32_t id = notification_add_full(store, replace, app, summary,
                                        body, timeout_ms, time(NULL),
                                        &options);
    g_free(actions);
    g_variant_unref(actions_variant);
    g_variant_unref(hints);
    g_dbus_method_invocation_return_value(invocation,
                                          g_variant_new("(u)", id));
}

static void method_call(GDBusConnection *connection,
                        const gchar *sender, const gchar *path,
                        const gchar *interface, const gchar *method,
                        GVariant *parameters,
                        GDBusMethodInvocation *invocation,
                        gpointer data)
{
    (void)connection;
    (void)path;
    (void)interface;
    (void)data;
    if (!strcmp(method, "GetCapabilities")) {
        const gchar *capabilities[] = {"actions", "body",
                                       "icon-static", "persistence",
                                       NULL};
        g_dbus_method_invocation_return_value(
            invocation, g_variant_new("(^as)", capabilities));
    } else if (!strcmp(method, "GetServerInformation")) {
        g_dbus_method_invocation_return_value(
            invocation,
            g_variant_new("(ssss)", "Aurora", "Aurora", "0.20", "1.2"));
    } else if (!strcmp(method, "Notify")) {
        handle_notify(sender, parameters, invocation);
    } else if (!strcmp(method, "CloseNotification")) {
        guint32 id;
        g_variant_get(parameters, "(u)", &id);
        if (notification_close(store, id)) {
            notification_signal(id, 3);
            g_dbus_method_invocation_return_value(invocation, NULL);
        } else {
            g_dbus_method_invocation_return_dbus_error(
                invocation,
                "org.freedesktop.Notifications.InvalidId",
                "No active notification with that ID");
        }
    } else {
        g_dbus_method_invocation_return_dbus_error(
            invocation, "org.freedesktop.DBus.Error.UnknownMethod",
            "Unknown method");
    }
}

static const GDBusInterfaceVTable vtable = {.method_call = method_call};

static void bus_acquired(GDBusConnection *connection,
                         const gchar *name, gpointer data)
{
    (void)name;
    (void)data;
    bus = g_object_ref(connection);
    registration = g_dbus_connection_register_object(
        connection, "/org/freedesktop/Notifications",
        node->interfaces[0], &vtable, NULL, NULL, NULL);
}

static void name_lost(GDBusConnection *connection, const gchar *name,
                      gpointer data)
{
    (void)connection;
    (void)name;
    (void)data;
    if (bus) {
        if (registration)
            g_dbus_connection_unregister_object(bus, registration);
        registration = 0;
        g_clear_object(&bus);
    }
}

void notification_start(notification_store *notification_store)
{
    store = notification_store;
    node = g_dbus_node_info_new_for_xml(xml, NULL);
    if (node)
        owner = g_bus_own_name(
            G_BUS_TYPE_SESSION, "org.freedesktop.Notifications",
            G_BUS_NAME_OWNER_FLAGS_DO_NOT_QUEUE, bus_acquired, NULL,
            name_lost, NULL, NULL);
}

void notification_pump(void)
{
    for (int i = 0; i < 32 && g_main_context_pending(NULL); i++)
        g_main_context_iteration(NULL, FALSE);
}

void notification_stop(void)
{
    if (owner)
        g_bus_unown_name(owner);
    owner = 0;
    name_lost(NULL, NULL, NULL);
    if (node)
        g_dbus_node_info_unref(node);
    node = NULL;
}
