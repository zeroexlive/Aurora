#include "notifications.h"
#include <gio/gio.h>
#include <string.h>
static GDBusConnection *bus;static GDBusNodeInfo *node;static guint reg,owner;static notification_store*store;
static const char xml[]="<node><interface name='org.freedesktop.Notifications'>"
"<method name='GetCapabilities'><arg type='as' direction='out'/></method>"
"<method name='GetServerInformation'><arg type='s' direction='out'/><arg type='s' direction='out'/><arg type='s' direction='out'/><arg type='s' direction='out'/></method>"
"<method name='Notify'><arg type='s' direction='in'/><arg type='u' direction='in'/><arg type='s' direction='in'/><arg type='s' direction='in'/><arg type='s' direction='in'/><arg type='as' direction='in'/><arg type='a{sv}' direction='in'/><arg type='i' direction='in'/><arg type='u' direction='out'/></method>"
"<method name='CloseNotification'><arg type='u' direction='in'/></method><signal name='NotificationClosed'><arg type='u'/><arg type='u'/></signal></interface></node>";
void notification_signal(uint32_t id,unsigned reason){if(bus&&reg)g_dbus_connection_emit_signal(bus,NULL,"/org/freedesktop/Notifications","org.freedesktop.Notifications","NotificationClosed",g_variant_new("(uu)",id,reason),NULL);}
static void call(GDBusConnection*c,const gchar*sender,const gchar*path,const gchar*iface,const gchar*method,GVariant*p,GDBusMethodInvocation*i,gpointer data){(void)c;(void)sender;(void)path;(void)iface;(void)data;if(!strcmp(method,"GetCapabilities")){const gchar* caps[]={"body",NULL};g_dbus_method_invocation_return_value(i,g_variant_new("(^as)",caps));}else if(!strcmp(method,"GetServerInformation"))g_dbus_method_invocation_return_value(i,g_variant_new("(ssss)","Aurora","Aurora","0.11","1.2"));else if(!strcmp(method,"Notify")){const gchar*a,*icon,*summary,*body;guint32 replace;gint32 ms;GVariant*actions,*hints;g_variant_get(p,"(&su&s&s&s@as@a{sv}i)",&a,&replace,&icon,&summary,&body,&actions,&hints,&ms);(void)icon;g_variant_unref(actions);g_variant_unref(hints);uint32_t id=notification_add(store,replace,a,summary,body,ms,time(NULL));g_dbus_method_invocation_return_value(i,g_variant_new("(u)",id));}else if(!strcmp(method,"CloseNotification")){guint32 id;g_variant_get(p,"(u)",&id);if(notification_close(store,id))notification_signal(id,3);g_dbus_method_invocation_return_value(i,NULL);}else g_dbus_method_invocation_return_dbus_error(i,"org.freedesktop.DBus.Error.UnknownMethod","Unknown method");}
static const GDBusInterfaceVTable vt={.method_call=call};
static void acquired(GDBusConnection*c,const gchar*name,gpointer d){(void)name;(void)d;bus=g_object_ref(c);reg=g_dbus_connection_register_object(c,"/org/freedesktop/Notifications",node->interfaces[0],&vt,NULL,NULL,NULL);}
static void lost(GDBusConnection*c,const gchar*name,gpointer d){(void)c;(void)name;(void)d;if(bus){if(reg)g_dbus_connection_unregister_object(bus,reg);reg=0;g_clear_object(&bus);}}
void notification_start(notification_store*s){store=s;node=g_dbus_node_info_new_for_xml(xml,NULL);if(node)owner=g_bus_own_name(G_BUS_TYPE_SESSION,"org.freedesktop.Notifications",G_BUS_NAME_OWNER_FLAGS_DO_NOT_QUEUE,NULL,acquired,lost,NULL,NULL);}
void notification_pump(void){for(int i=0;i<32&&g_main_context_pending(NULL);i++)g_main_context_iteration(NULL,FALSE);}
void notification_stop(void){if(owner)g_bus_unown_name(owner);lost(NULL,NULL,NULL);if(node)g_dbus_node_info_unref(node);}
