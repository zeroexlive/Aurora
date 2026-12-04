#ifndef AURORA_ICONS_H
#define AURORA_ICONS_H

#include <stdbool.h>
#include <stddef.h>

/*
 * Freedesktop icon-theme lookup.
 *
 * icon_resolve() takes an Icon= value from a desktop entry (an
 * absolute path or a theme name) plus the desired size and scale,
 * and writes the best matching file path to out. Theme selection:
 * AURORA_ICON_THEME, then the Aurora icon-theme setting, then
 * gtk-icon-theme-name from GTK settings,
 * then hicolor. Inheritance from index.theme is followed and
 * hicolor is always the final themed fallback, followed by the
 * unthemed pixmaps directories. PNG is preferred over SVG/XPM at
 * equal match quality; callers that cannot decode a format should
 * fall back to their own rendering.
 */
bool icon_resolve(const char *name, int size, int scale,
                  char *out, size_t out_size);

/* Name of the currently selected icon theme. */
bool icon_theme_name(char *out, size_t out_size);

#endif
