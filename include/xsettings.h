#ifndef AURORA_XSETTINGS_H
#define AURORA_XSETTINGS_H

#include <X11/Xlib.h>
#include <stdbool.h>

/*
 * Opt-in GTK/Qt toolkit integration via an XSETTINGS manager.
 *
 * Disabled unless the "toolkit-integration" setting is "on".
 * Publishes Net/ThemeName, Net/IconThemeName, Gtk/FontName,
 * Gtk/CursorThemeName and Gtk/CursorThemeSize from the gtk-theme,
 * icon-theme, cursor-theme and font settings. The
 * _XSETTINGS_S<screen> selection is only claimed when free; an
 * existing settings daemon is never displaced, and no user GTK/Qt
 * configuration files are written.
 */
typedef struct {
    Display *display;
    Window owner;
    Atom selection;
    bool owned;
} xsettings_manager;

bool xsettings_start(xsettings_manager *manager, Display *display,
                     Window root);
void xsettings_stop(xsettings_manager *manager);

#endif
