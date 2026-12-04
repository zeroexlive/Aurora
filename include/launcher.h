#ifndef AURORA_LAUNCHER_H
#define AURORA_LAUNCHER_H

#include <stdbool.h>
#include <stddef.h>

#define LAUNCH_PAGE 15
#define LAUNCH_MAX 4096

typedef struct {
    char *id;
    char *path;
    char *name;     /* localized when available; NULL masks the entry */
    char *generic;  /* GenericName, may be NULL */
    char *keywords; /* Keywords list, may be NULL */
    char *category;
    char *icon;
    char *wm_class; /* StartupWMClass, may be NULL */
    bool terminal;
    bool dbus_activatable;
} launch_app;

typedef struct {
    launch_app *apps;
    size_t count;
} launch_index;

void launch_load(launch_index *idx);
void launch_free(launch_index *idx);
size_t launch_search(const launch_index *idx, const char *query,
                     const launch_app **out, size_t cap, size_t offset);
bool launch_run(const launch_app *app, int xfd);

#endif
