/* Fake StatusNotifierItem for the sni-tray integration test. */
#include <gio/gio.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static const char xml[] =
    "<node><interface name='org.kde.StatusNotifierItem'>"
    "<method name='Activate'><arg type='i' direction='in'/>"
    "<arg type='i' direction='in'/></method>"
    "<method name='ContextMenu'><arg type='i' direction='in'/>"
    "<arg type='i' direction='in'/></method>"
    "<property name='Id' type='s' access='read'/>"
    "<property name='Title' type='s' access='read'/>"
    "<property name='IconName' type='s' access='read'/>"
    "<property name='Status' type='s' access='read'/>"
    "</interface></node>";

static void method_call(GDBusConnection *connection,
                        const gchar *sender, const gchar *path,
                        const gchar *interface, const gchar *method,
                        GVariant *parameters,
                        GDBusMethodInvocation *invocation,
                        gpointer data)
{
    (void)connection;
    (void)sender;
    (void)path;
    (void)interface;
    (void)parameters;
    (void)data;
    printf("%s\n", method);
    fflush(stdout);
    g_dbus_method_invocation_return_value(invocation, NULL);
}

static GVariant *get_property(GDBusConnection *connection,
                              const gchar *sender, const gchar *path,
                              const gchar *interface,
                              const gchar *property, GError **error,
                              gpointer data)
{
    (void)connection;
    (void)sender;
    (void)path;
    (void)interface;
    (void)data;
    if (!strcmp(property, "Id"))
        return g_variant_new_string("aurora-test-item");
    if (!strcmp(property, "Title"))
        return g_variant_new_string("Aurora Test Item");
    if (!strcmp(property, "IconName"))
        return g_variant_new_string("utilities-terminal");
    if (!strcmp(property, "Status"))
        return g_variant_new_string("Active");
    g_set_error(error, G_DBUS_ERROR, G_DBUS_ERROR_UNKNOWN_PROPERTY,
                "Unknown property");
    return NULL;
}

static const GDBusInterfaceVTable vtable = {
    .method_call = method_call,
    .get_property = get_property,
};

int main(void)
{
    GError *error = NULL;
    GDBusConnection *bus =
        g_bus_get_sync(G_BUS_TYPE_SESSION, NULL, &error);
    if (!bus) {
        fprintf(stderr, "no session bus\n");
        return 1;
    }
    GDBusNodeInfo *node = g_dbus_node_info_new_for_xml(xml, NULL);
    guint registration = g_dbus_connection_register_object(
        bus, "/StatusNotifierItem", node->interfaces[0], &vtable,
        NULL, NULL, &error);
    if (!registration) {
        fprintf(stderr, "register failed\n");
        return 1;
    }
    char name[128];
    snprintf(name, sizeof name, "org.kde.StatusNotifierItem-%d-1",
             (int)getpid());
    guint owner = g_bus_own_name_on_connection(
        bus, name, G_BUS_NAME_OWNER_FLAGS_DO_NOT_QUEUE, NULL, NULL,
        NULL, NULL);
    (void)owner;
    /* Register with the watcher (retry until Aurora owns it). */
    for (int attempt = 0; attempt < 50; attempt++) {
        GVariant *reply = g_dbus_connection_call_sync(
            bus, "org.kde.StatusNotifierWatcher",
            "/StatusNotifierWatcher",
            "org.kde.StatusNotifierWatcher",
            "RegisterStatusNotifierItem", g_variant_new("(s)", name),
            NULL, G_DBUS_CALL_FLAGS_NONE, 1000, NULL, &error);
        if (reply) {
            g_variant_unref(reply);
            break;
        }
        g_clear_error(&error);
        g_usleep(100000);
    }
    puts("REGISTERED");
    fflush(stdout);
    GMainLoop *loop = g_main_loop_new(NULL, FALSE);
    g_main_loop_run(loop);
    return 0;
}
