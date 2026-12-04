/* Notification client for the notifications-dbus integration test. */
#include <gio/gio.h>
#include <stdio.h>
#include <stdlib.h>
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

static int burst(int count, int interval_ms)
{
    GError *error = NULL;
    GDBusConnection *bus =
        g_bus_get_sync(G_BUS_TYPE_SESSION, NULL, &error);
    if (!bus)
        return 1;
    for (int i = 0; i < count; i++) {
        gint64 started = g_get_monotonic_time();
        const gchar *actions[] = {NULL};
        char summary[64];
        snprintf(summary, sizeof summary, "Benchmark %d", i);
        GVariantBuilder hints;
        g_variant_builder_init(&hints, G_VARIANT_TYPE("a{sv}"));
        g_variant_builder_add(&hints, "{sv}", "urgency",
                              g_variant_new_byte(1));
        GVariant *reply = g_dbus_connection_call_sync(
            bus, "org.freedesktop.Notifications",
            "/org/freedesktop/Notifications",
            "org.freedesktop.Notifications", "Notify",
            g_variant_new("(susss^as@a{sv}i)", "Aurora Benchmark", 0,
                          "", summary, "Notification burst workload",
                          actions, g_variant_builder_end(&hints), 1000),
            G_VARIANT_TYPE("(u)"), G_DBUS_CALL_FLAGS_NONE, 2000,
            NULL, &error);
        if (!reply) {
            fprintf(stderr, "Notify burst failed\n");
            return 1;
        }
        g_variant_unref(reply);
        gint64 elapsed_us = g_get_monotonic_time() - started;
        printf("LATENCY %.3f\n", elapsed_us / 1000.0);
        fflush(stdout);
        gint64 remaining_us = (gint64)interval_ms * 1000 - elapsed_us;
        if (remaining_us > 0)
            g_usleep((gulong)remaining_us);
    }
    return 0;
}

int main(int argc, char **argv)
{
    if (argc == 4 && !strcmp(argv[1], "burst"))
        return burst(atoi(argv[2]), atoi(argv[3]));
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
