#include "sni.h"

#include <stdio.h>
#include <string.h>

#ifndef AURORA_GIO

void sni_start(void) {}
void sni_stop(void) {}
bool sni_pump(void) { return false; }
size_t sni_count(void) { return 0; }
const sni_item *sni_get(size_t index)
{
    (void)index;
    return NULL;
}
bool sni_watcher_owned(void) { return false; }
bool sni_activate(size_t index, int x, int y)
{
    (void)index;
    (void)x;
    (void)y;
    return false;
}
bool sni_context_menu(size_t index, int x, int y)
{
    (void)index;
    (void)x;
    (void)y;
    return false;
}
bool sni_menu_request(size_t index)
{
    (void)index;
    return false;
}
size_t sni_menu_count(void) { return 0; }
const sni_menu_entry *sni_menu_get(size_t index)
{
    (void)index;
    return NULL;
}
bool sni_menu_click(size_t index)
{
    (void)index;
    return false;
}

#else

#include <gio/gio.h>
#include <stdlib.h>
#include <unistd.h>

static GDBusConnection *bus;
static GDBusNodeInfo *node;
static guint registration;
static guint watcher_owner;
static guint host_owner;
static guint name_watch;
static sni_item items[SNI_MAX];
static size_t item_count;
static bool changed;
static bool watcher_owned;
static sni_menu_entry menu_entries[SNI_MENU_MAX];
static size_t menu_count;
static char menu_service[128];
static char menu_path[256];

static const char watcher_xml[] =
    "<node><interface name='org.kde.StatusNotifierWatcher'>"
    "<method name='RegisterStatusNotifierItem'>"
    "<arg type='s' direction='in'/></method>"
    "<method name='RegisterStatusNotifierHost'>"
    "<arg type='s' direction='in'/></method>"
    "<property name='RegisteredStatusNotifierItems' type='as' "
    "access='read'/>"
    "<property name='IsStatusNotifierHostRegistered' type='b' "
    "access='read'/>"
    "<property name='ProtocolVersion' type='i' access='read'/>"
    "<signal name='StatusNotifierItemRegistered'>"
    "<arg type='s'/></signal>"
    "<signal name='StatusNotifierItemUnregistered'>"
    "<arg type='s'/></signal>"
    "<signal name='StatusNotifierHostRegistered'/>"
    "</interface></node>";

static void emit(const char *signal, GVariant *parameters)
{
    if (bus && registration)
        g_dbus_connection_emit_signal(
            bus, NULL, "/StatusNotifierWatcher",
            "org.kde.StatusNotifierWatcher", signal, parameters, NULL);
}

static int find_item(const char *service, const char *path)
{
    for (size_t i = 0; i < item_count; i++)
        if (!strcmp(items[i].service, service) &&
            !strcmp(items[i].path, path))
            return (int)i;
    return -1;
}

static void remove_item(size_t index)
{
    char label[384];
    strcpy(label, items[index].service);
    strcat(label, items[index].path);
    memmove(items + index, items + index + 1,
            (item_count - index - 1) * sizeof *items);
    item_count--;
    changed = true;
    emit("StatusNotifierItemUnregistered",
         g_variant_new("(s)", label));
}

static void copy_property(GVariant *properties, const char *name,
                          char *out, size_t cap)
{
    GVariant *value = g_variant_lookup_value(properties, name,
                                             G_VARIANT_TYPE_STRING);
    if (value) {
        snprintf(out, cap, "%s", g_variant_get_string(value, NULL));
        g_variant_unref(value);
    }
}

typedef struct {
    char service[128];
    char path[256];
} fetch_context;

static void properties_ready(GObject *source, GAsyncResult *result,
                             gpointer data)
{
    fetch_context *context = data;
    GError *error = NULL;
    GVariant *reply = g_dbus_connection_call_finish(
        G_DBUS_CONNECTION(source), result, &error);
    int index = find_item(context->service, context->path);
    if (reply && index >= 0) {
        GVariant *properties = NULL;
        g_variant_get(reply, "(@a{sv})", &properties);
        if (properties) {
            copy_property(properties, "Id", items[index].id,
                          sizeof items[index].id);
            copy_property(properties, "Title", items[index].title,
                          sizeof items[index].title);
            copy_property(properties, "IconName", items[index].icon,
                          sizeof items[index].icon);
            copy_property(properties, "Status", items[index].status,
                          sizeof items[index].status);
            GVariant *menu = g_variant_lookup_value(
                properties, "Menu", G_VARIANT_TYPE_OBJECT_PATH);
            if (menu) {
                snprintf(items[index].menu_path,
                         sizeof items[index].menu_path, "%s",
                         g_variant_get_string(menu, NULL));
                g_variant_unref(menu);
            }
            g_variant_unref(properties);
            changed = true;
        }
        g_variant_unref(reply);
    }
    if (error)
        g_error_free(error);
    free(context);
}

static void fetch_properties(const char *service, const char *path)
{
    if (!bus)
        return;
    fetch_context *context = calloc(1, sizeof *context);
    if (!context)
        return;
    snprintf(context->service, sizeof context->service, "%s", service);
    snprintf(context->path, sizeof context->path, "%s", path);
    g_dbus_connection_call(
        bus, service, path, "org.freedesktop.DBus.Properties", "GetAll",
        g_variant_new("(s)", "org.kde.StatusNotifierItem"),
        G_VARIANT_TYPE("(a{sv})"), G_DBUS_CALL_FLAGS_NONE, 2000, NULL,
        properties_ready, context);
}

static bool valid_service(const char *service)
{
    if (!service || !*service || strlen(service) >= 128)
        return false;
    for (const char *p = service; *p; p++) {
        bool ok = (*p >= 'A' && *p <= 'Z') ||
                  (*p >= 'a' && *p <= 'z') ||
                  (*p >= '0' && *p <= '9') || *p == '.' || *p == '_' ||
                  *p == '-' || *p == ':';
        if (!ok)
            return false;
    }
    return true;
}

static void register_item(const char *sender, const char *service)
{
    char bus_name[128];
    char path[256];
    if (service[0] == '/') {
        /* Object path form: the sender owns the item. */
        snprintf(bus_name, sizeof bus_name, "%s", sender);
        snprintf(path, sizeof path, "%s", service);
    } else {
        snprintf(bus_name, sizeof bus_name, "%s", service);
        snprintf(path, sizeof path, "/StatusNotifierItem");
    }
    if (!valid_service(bus_name) || strlen(path) >= sizeof path)
        return;
    if (find_item(bus_name, path) >= 0 || item_count >= SNI_MAX)
        return;
    sni_item *item = &items[item_count++];
    memset(item, 0, sizeof *item);
    snprintf(item->service, sizeof item->service, "%s", bus_name);
    snprintf(item->path, sizeof item->path, "%s", path);
    snprintf(item->status, sizeof item->status, "Active");
    changed = true;
    char label[384];
    strcpy(label, bus_name);
    strcat(label, path);
    emit("StatusNotifierItemRegistered", g_variant_new("(s)", label));
    fetch_properties(bus_name, path);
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
    if (!strcmp(method, "RegisterStatusNotifierItem")) {
        const gchar *service = NULL;
        g_variant_get(parameters, "(&s)", &service);
        register_item(sender, service);
        g_dbus_method_invocation_return_value(invocation, NULL);
    } else if (!strcmp(method, "RegisterStatusNotifierHost")) {
        g_dbus_method_invocation_return_value(invocation, NULL);
        emit("StatusNotifierHostRegistered", NULL);
    } else {
        g_dbus_method_invocation_return_dbus_error(
            invocation, "org.freedesktop.DBus.Error.UnknownMethod",
            "Unknown method");
    }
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
    if (!strcmp(property, "RegisteredStatusNotifierItems")) {
        GVariantBuilder builder;
        g_variant_builder_init(&builder, G_VARIANT_TYPE("as"));
        for (size_t i = 0; i < item_count; i++) {
            char label[384];
            strcpy(label, items[i].service);
            strcat(label, items[i].path);
            g_variant_builder_add(&builder, "s", label);
        }
        return g_variant_builder_end(&builder);
    }
    if (!strcmp(property, "IsStatusNotifierHostRegistered"))
        return g_variant_new_boolean(TRUE);
    if (!strcmp(property, "ProtocolVersion"))
        return g_variant_new_int32(0);
    g_set_error(error, G_DBUS_ERROR, G_DBUS_ERROR_UNKNOWN_PROPERTY,
                "Unknown property");
    return NULL;
}

static const GDBusInterfaceVTable vtable = {
    .method_call = method_call,
    .get_property = get_property,
};

static void name_owner_changed(GDBusConnection *connection,
                               const gchar *sender, const gchar *path,
                               const gchar *interface,
                               const gchar *signal, GVariant *parameters,
                               gpointer data)
{
    (void)connection;
    (void)sender;
    (void)path;
    (void)interface;
    (void)signal;
    (void)data;
    const gchar *name, *old_owner, *new_owner;
    g_variant_get(parameters, "(&s&s&s)", &name, &old_owner,
                  &new_owner);
    if (*new_owner)
        return;
    for (size_t i = 0; i < item_count;) {
        if (!strcmp(items[i].service, name) ||
            !strcmp(items[i].service, old_owner))
            remove_item(i);
        else
            i++;
    }
}

static void bus_acquired(GDBusConnection *connection,
                         const gchar *name, gpointer data)
{
    (void)name;
    (void)data;
    bus = g_object_ref(connection);
    registration = g_dbus_connection_register_object(
        connection, "/StatusNotifierWatcher", node->interfaces[0],
        &vtable, NULL, NULL, NULL);
    name_watch = g_dbus_connection_signal_subscribe(
        connection, "org.freedesktop.DBus", "org.freedesktop.DBus",
        "NameOwnerChanged", "/org/freedesktop/DBus", NULL,
        G_DBUS_SIGNAL_FLAGS_NONE, name_owner_changed, NULL, NULL);
}

static void name_acquired(GDBusConnection *connection,
                          const gchar *name, gpointer data)
{
    (void)connection;
    (void)name;
    (void)data;
    watcher_owned = true;
}

static void name_lost(GDBusConnection *connection, const gchar *name,
                      gpointer data)
{
    (void)connection;
    (void)name;
    (void)data;
    watcher_owned = false;
    if (bus) {
        if (name_watch)
            g_dbus_connection_signal_unsubscribe(bus, name_watch);
        name_watch = 0;
        if (registration)
            g_dbus_connection_unregister_object(bus, registration);
        registration = 0;
        g_clear_object(&bus);
    }
    item_count = 0;
    changed = true;
}

void sni_start(void)
{
    if (watcher_owner)
        return;
    node = g_dbus_node_info_new_for_xml(watcher_xml, NULL);
    if (!node)
        return;
    watcher_owner = g_bus_own_name(
        G_BUS_TYPE_SESSION, "org.kde.StatusNotifierWatcher",
        G_BUS_NAME_OWNER_FLAGS_DO_NOT_QUEUE, bus_acquired,
        name_acquired, name_lost, NULL, NULL);
    char host_name[128];
    snprintf(host_name, sizeof host_name,
             "org.kde.StatusNotifierHost-%d", (int)getpid());
    host_owner = g_bus_own_name(G_BUS_TYPE_SESSION, host_name,
                                G_BUS_NAME_OWNER_FLAGS_DO_NOT_QUEUE,
                                NULL, NULL, NULL, NULL, NULL);
}

void sni_stop(void)
{
    if (host_owner)
        g_bus_unown_name(host_owner);
    host_owner = 0;
    if (watcher_owner)
        g_bus_unown_name(watcher_owner);
    watcher_owner = 0;
    name_lost(NULL, NULL, NULL);
    if (node)
        g_dbus_node_info_unref(node);
    node = NULL;
}

bool sni_pump(void)
{
    for (int i = 0; i < 32 && g_main_context_pending(NULL); i++)
        g_main_context_iteration(NULL, FALSE);
    bool result = changed;
    changed = false;
    return result;
}

size_t sni_count(void)
{
    return item_count;
}

const sni_item *sni_get(size_t index)
{
    return index < item_count ? &items[index] : NULL;
}

bool sni_watcher_owned(void)
{
    return watcher_owned;
}

static bool call_item(size_t index, const char *method, int x, int y)
{
    if (!bus || index >= item_count)
        return false;
    g_dbus_connection_call(
        bus, items[index].service, items[index].path,
        "org.kde.StatusNotifierItem", method,
        g_variant_new("(ii)", x, y), NULL, G_DBUS_CALL_FLAGS_NONE,
        2000, NULL, NULL, NULL);
    return true;
}

bool sni_activate(size_t index, int x, int y)
{
    return call_item(index, "Activate", x, y);
}

bool sni_context_menu(size_t index, int x, int y)
{
    return call_item(index, "ContextMenu", x, y);
}


static void strip_mnemonics(char *label)
{
    char *read = label, *write = label;
    while (*read) {
        if (*read == '_') {
            read++;
            if (*read == '_')
                *write++ = *read++;
            continue;
        }
        *write++ = *read++;
    }
    *write = '\0';
}

static void parse_menu_node(GVariant *node, bool top)
{
    gint32 id;
    GVariant *properties, *children;
    g_variant_get(node, "(i@a{sv}@av)", &id, &properties, &children);
    if (!top && menu_count < SNI_MENU_MAX) {
        bool visible = true;
        GVariant *value = g_variant_lookup_value(
            properties, "visible", G_VARIANT_TYPE_BOOLEAN);
        if (value) {
            visible = g_variant_get_boolean(value);
            g_variant_unref(value);
        }
        if (visible) {
            sni_menu_entry *entry = &menu_entries[menu_count];
            memset(entry, 0, sizeof *entry);
            entry->id = id;
            entry->enabled = true;
            value = g_variant_lookup_value(properties, "label",
                                           G_VARIANT_TYPE_STRING);
            if (value) {
                snprintf(entry->label, sizeof entry->label, "%s",
                         g_variant_get_string(value, NULL));
                g_variant_unref(value);
            }
            strip_mnemonics(entry->label);
            value = g_variant_lookup_value(properties, "enabled",
                                           G_VARIANT_TYPE_BOOLEAN);
            if (value) {
                entry->enabled = g_variant_get_boolean(value);
                g_variant_unref(value);
            }
            value = g_variant_lookup_value(properties, "type",
                                           G_VARIANT_TYPE_STRING);
            if (value) {
                entry->separator =
                    !strcmp(g_variant_get_string(value, NULL),
                            "separator");
                g_variant_unref(value);
            }
            value = g_variant_lookup_value(
                properties, "children-display",
                G_VARIANT_TYPE_STRING);
            if (value) {
                entry->submenu =
                    !strcmp(g_variant_get_string(value, NULL),
                            "submenu");
                g_variant_unref(value);
            }
            menu_count++;
        }
    }
    if (top) {
        GVariantIter iter;
        g_variant_iter_init(&iter, children);
        GVariant *child;
        while ((child = g_variant_iter_next_value(&iter)) != NULL) {
            GVariant *inner = g_variant_get_variant(child);
            parse_menu_node(inner, false);
            g_variant_unref(inner);
            g_variant_unref(child);
        }
    }
    g_variant_unref(properties);
    g_variant_unref(children);
}

static void menu_ready(GObject *source, GAsyncResult *result,
                       gpointer data)
{
    (void)data;
    GError *error = NULL;
    GVariant *reply = g_dbus_connection_call_finish(
        G_DBUS_CONNECTION(source), result, &error);
    menu_count = 0;
    if (reply) {
        guint32 revision;
        GVariant *layout;
        g_variant_get(reply, "(u@(ia{sv}av))", &revision, &layout);
        (void)revision;
        parse_menu_node(layout, true);
        g_variant_unref(layout);
        g_variant_unref(reply);
    }
    if (error)
        g_error_free(error);
    changed = true;
}

bool sni_menu_request(size_t index)
{
    if (!bus || index >= item_count || !items[index].menu_path[0] ||
        !strcmp(items[index].menu_path, "/"))
        return false;
    snprintf(menu_service, sizeof menu_service, "%s",
             items[index].service);
    snprintf(menu_path, sizeof menu_path, "%s",
             items[index].menu_path);
    const gchar *property_names[] = {NULL};
    g_dbus_connection_call(
        bus, menu_service, menu_path, "com.canonical.dbusmenu",
        "GetLayout",
        g_variant_new("(ii^as)", 0, 1, property_names),
        G_VARIANT_TYPE("(u(ia{sv}av))"), G_DBUS_CALL_FLAGS_NONE,
        2000, NULL, menu_ready, NULL);
    return true;
}

size_t sni_menu_count(void)
{
    return menu_count;
}

const sni_menu_entry *sni_menu_get(size_t index)
{
    return index < menu_count ? &menu_entries[index] : NULL;
}

bool sni_menu_click(size_t index)
{
    if (!bus || index >= menu_count || !menu_entries[index].enabled ||
        menu_entries[index].separator)
        return false;
    g_dbus_connection_call(
        bus, menu_service, menu_path, "com.canonical.dbusmenu",
        "Event",
        g_variant_new("(isvu)", menu_entries[index].id, "clicked",
                      g_variant_new_int32(0), (guint32)0),
        NULL, G_DBUS_CALL_FLAGS_NONE, 2000, NULL, NULL, NULL);
    return true;
}

#endif
