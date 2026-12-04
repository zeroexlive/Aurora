#include "xsettings.h"

#include "settings.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    unsigned char data[4096];
    size_t length;
} buffer;

static void put_u8(buffer *b, unsigned value)
{
    b->data[b->length++] = (unsigned char)value;
}

static void put_u16(buffer *b, unsigned value)
{
    put_u8(b, value & 0xff);
    put_u8(b, (value >> 8) & 0xff);
}

static void put_u32(buffer *b, uint32_t value)
{
    put_u16(b, value & 0xffff);
    put_u16(b, (value >> 16) & 0xffff);
}

static void put_padded(buffer *b, const char *text, size_t length)
{
    memcpy(b->data + b->length, text, length);
    b->length += length;
    while (length % 4) {
        put_u8(b, 0);
        length++;
    }
}

static void put_string_setting(buffer *b, const char *name,
                               const char *value)
{
    put_u8(b, 1); /* XSettingsTypeString */
    put_u8(b, 0);
    put_u16(b, (unsigned)strlen(name));
    put_padded(b, name, strlen(name));
    put_u32(b, 0); /* last-change serial */
    put_u32(b, (uint32_t)strlen(value));
    put_padded(b, value, strlen(value));
}

static void put_int_setting(buffer *b, const char *name, int value)
{
    put_u8(b, 0); /* XSettingsTypeInteger */
    put_u8(b, 0);
    put_u16(b, (unsigned)strlen(name));
    put_padded(b, name, strlen(name));
    put_u32(b, 0);
    put_u32(b, (uint32_t)value);
}

static void setting_or_default(const char *key, const char *fallback,
                               char *out, size_t cap)
{
    if (!settings_read(key, out, cap))
        snprintf(out, cap, "%s", fallback);
}

bool xsettings_start(xsettings_manager *manager, Display *display,
                     Window root)
{
    memset(manager, 0, sizeof *manager);
    char enabled[8];
    if (!settings_read("toolkit-integration", enabled,
                       sizeof enabled) ||
        strcmp(enabled, "on"))
        return false;

    char gtk_theme[128], icon_theme[128], cursor_theme[128], font[160];
    setting_or_default("gtk-theme", "Adwaita", gtk_theme,
                       sizeof gtk_theme);
    setting_or_default("icon-theme", "hicolor", icon_theme,
                       sizeof icon_theme);
    setting_or_default("cursor-theme", "default", cursor_theme,
                       sizeof cursor_theme);
    setting_or_default("font", "Sans 10", font, sizeof font);

    manager->display = display;
    char selection_name[64];
    snprintf(selection_name, sizeof selection_name, "_XSETTINGS_S%d",
             DefaultScreen(display));
    manager->selection = XInternAtom(display, selection_name, False);

    XGrabServer(display);
    if (XGetSelectionOwner(display, manager->selection) != None) {
        XUngrabServer(display);
        return false;
    }
    manager->owner =
        XCreateSimpleWindow(display, root, -1, -1, 1, 1, 0, 0, 0);
    XStoreName(display, manager->owner, "Aurora XSettings Manager");
    XSetSelectionOwner(display, manager->selection, manager->owner,
                       CurrentTime);
    manager->owned =
        XGetSelectionOwner(display, manager->selection) ==
        manager->owner;
    XUngrabServer(display);
    if (!manager->owned) {
        XDestroyWindow(display, manager->owner);
        manager->owner = 0;
        return false;
    }

    buffer b = {.length = 0};
    put_u8(&b, 0); /* LSBFirst */
    put_u8(&b, 0);
    put_u8(&b, 0);
    put_u8(&b, 0);
    put_u32(&b, 1); /* serial */
    put_u32(&b, 5); /* number of settings */
    put_string_setting(&b, "Net/ThemeName", gtk_theme);
    put_string_setting(&b, "Net/IconThemeName", icon_theme);
    put_string_setting(&b, "Gtk/FontName", font);
    put_string_setting(&b, "Gtk/CursorThemeName", cursor_theme);
    put_int_setting(&b, "Gtk/CursorThemeSize", 24);

    Atom settings_atom =
        XInternAtom(display, "_XSETTINGS_SETTINGS", False);
    XChangeProperty(display, manager->owner, settings_atom,
                    settings_atom, 8, PropModeReplace, b.data,
                    (int)b.length);

    XEvent event = {0};
    event.xclient.type = ClientMessage;
    event.xclient.window = root;
    event.xclient.message_type = XInternAtom(display, "MANAGER", False);
    event.xclient.format = 32;
    event.xclient.data.l[1] = (long)manager->selection;
    event.xclient.data.l[2] = (long)manager->owner;
    XSendEvent(display, root, False, StructureNotifyMask, &event);
    XFlush(display);
    return true;
}

void xsettings_stop(xsettings_manager *manager)
{
    if (!manager->owner)
        return;
    if (XGetSelectionOwner(manager->display, manager->selection) ==
        manager->owner)
        XSetSelectionOwner(manager->display, manager->selection, None,
                           CurrentTime);
    XDestroyWindow(manager->display, manager->owner);
    memset(manager, 0, sizeof *manager);
}
