/* Notification client for the notifications-dbus integration test. */
#include <gio/gio.h>
#include <stdio.h>
#include <string.h>

static void on_signal(GDBusConnection *connection, const gchar *sender,
                      const gchar *path, const gchar *interface,
                      const gchar *signal, GVariant *parameters,
                      gpointer data)
{
    (void)connection;
    (void)sender;
    (void)path;
    (void)interface;
    (void)data;
    if (!strcmp(signal, "ActionInvoked")) {
        guint32 id;
        const gchar *action;
        g_variant_get(parameters, "(u&s)", &id, &action);
        printf("ActionInvoked %u %s\n", id, action);
    } else if (!strcmp(signal, "NotificationClosed")) {
        guint32 id, reason;
        g_variant_get(parameters, "(uu)", &id, &reason);
        printf("NotificationClosed %u %u\n", id, reason);
    }
    fflush(stdout);
}

int main(void)
{
    GError *error = NULL;
    GDBusConnection *bus =
        g_bus_get_sync(G_BUS_TYPE_SESSION, NULL, &error);
    if (!bus)
        return 1;
    g_dbus_connection_signal_subscribe(
        bus, "org.freedesktop.Notifications",
        "org.freedesktop.Notifications", NULL,
        "/org/freedesktop/Notifications", NULL,
        G_DBUS_SIGNAL_FLAGS_NONE, on_signal, NULL, NULL);

    GVariant *reply = g_dbus_connection_call_sync(
        bus, "org.freedesktop.Notifications",
        "/org/freedesktop/Notifications",
        "org.freedesktop.Notifications", "GetCapabilities", NULL,
        G_VARIANT_TYPE("(as)"), G_DBUS_CALL_FLAGS_NONE, 2000, NULL,
        &error);
    if (!reply) {
        fprintf(stderr, "GetCapabilities failed\n");
        return 1;
    }
    GVariant *capabilities = NULL;
    g_variant_get(reply, "(@as)", &capabilities);
    gsize count = 0;
    const gchar **caps = g_variant_get_strv(capabilities, &count);
    printf("CAPS");
    for (gsize i = 0; i < count; i++)
        printf(" %s", caps[i]);
    printf("\n");
    fflush(stdout);
    g_free(caps);
    g_variant_unref(capabilities);
    g_variant_unref(reply);

    const gchar *actions[] = {"default", "Open", "dismiss", "Dismiss",
                              NULL};
    GVariantBuilder hints;
    g_variant_builder_init(&hints, G_VARIANT_TYPE("a{sv}"));
    g_variant_builder_add(&hints, "{sv}", "urgency",
                          g_variant_new_byte(2));
    reply = g_dbus_connection_call_sync(
        bus, "org.freedesktop.Notifications",
        "/org/freedesktop/Notifications",
        "org.freedesktop.Notifications", "Notify",
        g_variant_new("(susss^as@a{sv}i)", "Test App", 0,
                      "utilities-terminal", "<b>Hello</b>",
                      "Body &amp; text", actions,
                      g_variant_builder_end(&hints), 0),
        G_VARIANT_TYPE("(u)"), G_DBUS_CALL_FLAGS_NONE, 2000, NULL,
        &error);
    if (!reply) {
        fprintf(stderr, "Notify failed\n");
        return 1;
    }
    guint32 id;
    g_variant_get(reply, "(u)", &id);
    printf("NOTIFY %u\n", id);
    fflush(stdout);
    g_variant_unref(reply);

    GMainLoop *loop = g_main_loop_new(NULL, FALSE);
    g_main_loop_run(loop);
    return 0;
}
