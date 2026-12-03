#ifndef AURORA_SNI_H
#define AURORA_SNI_H

#include <stdbool.h>
#include <stddef.h>

/*
 * StatusNotifierItem tray (org.kde.StatusNotifierWatcher/Host).
 *
 * Aurora owns the watcher name only when it is free; an existing
 * watcher is never stolen. Items are tracked by bus name + object
 * path, their Id/Title/IconName/Status properties are fetched, and
 * disappearance is detected via NameOwnerChanged. Without GIO the
 * module is a no-op and the XEmbed tray remains available.
 * DBusMenu top-level entries are rendered by the shell.
 */
#define SNI_MAX 8

typedef struct {
    char service[128];
    char path[256];
    char id[128];
    char title[128];
    char icon[128];
    char status[32];
    char menu_path[256];
} sni_item;

#define SNI_MENU_MAX 16

typedef struct {
    int id;
    char label[96];
    bool enabled;
    bool separator;
    bool submenu;
} sni_menu_entry;

void sni_start(void);
void sni_stop(void);
/* Pump the GLib main context; returns true when items changed. */
bool sni_pump(void);
size_t sni_count(void);
const sni_item *sni_get(size_t index);
bool sni_watcher_owned(void);
bool sni_activate(size_t index, int x, int y);
bool sni_context_menu(size_t index, int x, int y);
/* Fetch the item's DBusMenu layout asynchronously; sni_pump reports
 * the change when entries are ready. */
bool sni_menu_request(size_t index);
size_t sni_menu_count(void);
const sni_menu_entry *sni_menu_get(size_t index);
bool sni_menu_click(size_t index);

#endif
