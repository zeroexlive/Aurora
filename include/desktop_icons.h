#ifndef AURORA_DESKTOP_ICONS_H
#define AURORA_DESKTOP_ICONS_H

#include <stdbool.h>
#include <stddef.h>

/*
 * Desktop icons backed by the user's Desktop folder (XDG user
 * dirs, ~/Desktop fallback, AURORA_DESKTOP_DIR override for
 * tests). Entries are sorted folders-first, then by name;
 * hidden files are skipped and the list is bounded.
 */

#define DESKTOP_ICON_MAX 64
#define DESKTOP_ICON_CELL_W 96
#define DESKTOP_ICON_CELL_H 104

typedef struct {
    char name[128]; /* display label */
    char path[1024];
    char icon[128]; /* freedesktop icon name */
    bool is_dir;
    bool is_app; /* .desktop launcher */
} desktop_icon;

/* Resolve the Desktop directory. False when HOME is unknown. */
bool desktop_icons_dir(char *buf, size_t cap);

/* Scan the Desktop directory into out[0..cap). Returns count. */
size_t desktop_icons_scan(desktop_icon *out, size_t cap);

/*
 * Grid layout in logical pixels for a width x height desktop:
 * columns anchored to the right edge (widgets own the left),
 * flowing top to bottom, then leftwards. Returns the cell's
 * top-left corner, or false when the index does not fit.
 */
bool desktop_icon_cell(size_t index, int width, int height,
                       int *x, int *y);

/* Index of the icon cell containing (x, y), or -1. */
int desktop_icon_hit(size_t count, int width, int height,
                     int x, int y);

/*
 * Open an entry: folders in aurora-files, everything else via
 * xdg-open (which also launches .desktop files). Fixed argv,
 * no shell. Returns false when the child cannot be spawned.
 */
bool desktop_icon_open(const desktop_icon *icon);

#endif
