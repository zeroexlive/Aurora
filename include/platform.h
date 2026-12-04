#ifndef AURORA_PLATFORM_H
#define AURORA_PLATFORM_H
#include <stdbool.h>
#include <stddef.h>
typedef struct aurora_platform aurora_platform;
aurora_platform *platform_open(bool surfaces, bool desktop);
int platform_fd(aurora_platform *p);
void platform_events(aurora_platform *p);
int platform_timeout(aurora_platform *p);
const char *platform_motion_status(aurora_platform *p);
bool platform_motion_set(aurora_platform *p,const char *value);
void platform_tick(aurora_platform *p);
bool platform_launcher_open(aurora_platform *p);
bool platform_launcher_toggle(aurora_platform *p);
void platform_toggle(aurora_platform *p);
unsigned long platform_workspace(aurora_platform *p);
const char *platform_profile(aurora_platform *p);
bool platform_set_profile(aurora_platform *p,const char *name);
bool platform_popup(aurora_platform *p);
bool platform_wallpaper_mode(aurora_platform *p,const char *mode);
const char *platform_wallpaper_status(aurora_platform *p);
bool platform_widgets(aurora_platform*p,const char*mode);
const char*platform_widgets_status(aurora_platform*p);
bool platform_notifications(aurora_platform*,const char*);
bool platform_dnd(aurora_platform *p);
bool platform_mission(aurora_platform *p);
/* Keyboard focus across panel/dock; returns focus name. */
const char *platform_focus_move(aurora_platform *p, int delta);
bool platform_focus_activate(aurora_platform *p);
bool platform_pin(aurora_platform *p, const char *id, bool pinned);
size_t platform_pin_count(aurora_platform *p);
size_t platform_sni_count(aurora_platform *p);
void platform_display_status(aurora_platform *p, char *out, size_t cap);
void platform_reload_settings(aurora_platform *p);
const char *platform_theme(aurora_platform *p);
const char *platform_accent(aurora_platform *p);
bool platform_palette(aurora_platform *p,const char *key,const char *value);
void platform_close(aurora_platform *p);
#endif
