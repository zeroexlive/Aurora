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
    "<property name='Menu' type='o' access='read'/>"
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
    if (!strcmp(property, "Menu"))
        return g_variant_new_object_path("/StatusNotifierMenu");
    g_set_error(error, G_DBUS_ERROR, G_DBUS_ERROR_UNKNOWN_PROPERTY,
                "Unknown property");
    return NULL;
}

static const GDBusInterfaceVTable vtable = {
    .method_call = method_call,
    .get_property = get_property,
};

static const char menu_xml[] =
    "<node><interface name='com.canonical.dbusmenu'>"
    "<method name='GetLayout'><arg type='i' direction='in'/>"
    "<arg type='i' direction='in'/><arg type='as' direction='in'/>"
    "<arg type='u' direction='out'/>"
    "<arg type='(ia{sv}av)' direction='out'/></method>"
    "<method name='Event'><arg type='i' direction='in'/>"
    "<arg type='s' direction='in'/><arg type='v' direction='in'/>"
    "<arg type='u' direction='in'/></method>"
    "</interface></node>";

static GVariant *menu_entry(int id, const char *label,
                            const char *type)
{
    GVariantBuilder properties;
    g_variant_builder_init(&properties, G_VARIANT_TYPE("a{sv}"));
    if (label)
        g_variant_builder_add(&properties, "{sv}", "label",
                              g_variant_new_string(label));
    if (type)
        g_variant_builder_add(&properties, "{sv}", "type",
                              g_variant_new_string(type));
    GVariantBuilder children;
    g_variant_builder_init(&children, G_VARIANT_TYPE("av"));
    return g_variant_new("(i@a{sv}@av)", id,
                         g_variant_builder_end(&properties),
                         g_variant_builder_end(&children));
}

static void menu_method_call(GDBusConnection *connection,
                             const gchar *sender, const gchar *path,
                             const gchar *interface,
                             const gchar *method,
                             GVariant *parameters,
                             GDBusMethodInvocation *invocation,
                             gpointer data)
{
    (void)connection;
    (void)sender;
    (void)path;
    (void)interface;
    (void)data;
    if (!strcmp(method, "GetLayout")) {
        GVariantBuilder children;
        g_variant_builder_init(&children, G_VARIANT_TYPE("av"));
        g_variant_builder_add(
            &children, "v", menu_entry(1, "_Open", NULL));
        g_variant_builder_add(
            &children, "v", menu_entry(2, NULL, "separator"));
        g_variant_builder_add(
            &children, "v", menu_entry(3, "_Quit", NULL));
        GVariantBuilder properties;
        g_variant_builder_init(&properties, G_VARIANT_TYPE("a{sv}"));
        GVariant *layout = g_variant_new(
            "(i@a{sv}@av)", 0, g_variant_builder_end(&properties),
            g_variant_builder_end(&children));
        g_dbus_method_invocation_return_value(
            invocation, g_variant_new("(u@*)", 1, layout));
    } else if (!strcmp(method, "Event")) {
        gint32 id;
        const gchar *event;
        GVariant *data_variant;
        guint32 timestamp;
        g_variant_get(parameters, "(i&s@vu)", &id, &event,
                      &data_variant, &timestamp);
        printf("MenuEvent %d %s\n", id, event);
        fflush(stdout);
        g_variant_unref(data_variant);
        g_dbus_method_invocation_return_value(invocation, NULL);
    } else {
        g_dbus_method_invocation_return_dbus_error(
            invocation, "org.freedesktop.DBus.Error.UnknownMethod",
            "Unknown method");
    }
}

static const GDBusInterfaceVTable menu_vtable = {
    .method_call = menu_method_call,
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
    GDBusNodeInfo *menu_node =
        g_dbus_node_info_new_for_xml(menu_xml, NULL);
    g_dbus_connection_register_object(
        bus, "/StatusNotifierMenu", menu_node->interfaces[0],
        &menu_vtable, NULL, NULL, NULL);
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
