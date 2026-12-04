/* Fake org.freedesktop.login1 for the power integration test. */
#include <gio/gio.h>
#include <stdio.h>
#include <string.h>

static const char xml[] =
    "<node><interface name='org.freedesktop.login1.Manager'>"
    "<method name='CanPowerOff'><arg type='s' direction='out'/></method>"
    "<method name='CanReboot'><arg type='s' direction='out'/></method>"
    "<method name='CanSuspend'><arg type='s' direction='out'/></method>"
    "<method name='CanHibernate'><arg type='s' direction='out'/></method>"
    "<method name='PowerOff'><arg type='b' direction='in'/></method>"
    "<method name='Reboot'><arg type='b' direction='in'/></method>"
    "<method name='Suspend'><arg type='b' direction='in'/></method>"
    "<method name='Hibernate'><arg type='b' direction='in'/></method>"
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
    (void)data;
    if (!strncmp(method, "Can", 3)) {
        g_dbus_method_invocation_return_value(
            invocation, g_variant_new("(s)", "yes"));
        return;
    }
    gboolean interactive;
    g_variant_get(parameters, "(b)", &interactive);
    printf("%s interactive=%d\n", method, interactive);
    fflush(stdout);
    g_dbus_method_invocation_return_value(invocation, NULL);
}

static const GDBusInterfaceVTable vtable = {.method_call = method_call};

static void name_acquired(GDBusConnection *connection,
                          const gchar *name, gpointer data)
{
    (void)connection;
    (void)name;
    (void)data;
    puts("READY");
    fflush(stdout);
}

int main(void)
{
    GDBusConnection *bus =
        g_bus_get_sync(G_BUS_TYPE_SESSION, NULL, NULL);
    if (!bus)
        return 1;
    GDBusNodeInfo *node = g_dbus_node_info_new_for_xml(xml, NULL);
    g_dbus_connection_register_object(bus, "/org/freedesktop/login1",
                                      node->interfaces[0], &vtable,
                                      NULL, NULL, NULL);
    g_bus_own_name_on_connection(bus, "org.freedesktop.login1",
                                 G_BUS_NAME_OWNER_FLAGS_DO_NOT_QUEUE,
                                 name_acquired, NULL, NULL, NULL);
    GMainLoop *loop = g_main_loop_new(NULL, FALSE);
    g_main_loop_run(loop);
    return 0;
}
