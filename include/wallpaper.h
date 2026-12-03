#ifndef WALLPAPER_H
#define WALLPAPER_H
#include <X11/Xlib.h>
#include <stdbool.h>
#include <stdint.h>
typedef struct wallpaper wallpaper;
wallpaper *wallpaper_load(const char *path);
uint32_t wallpaper_accent(const wallpaper *p);
void wallpaper_free(wallpaper *p);
bool wallpaper_mode_valid(const char *mode);
Pixmap wallpaper_render(Display *d, Window w, const wallpaper *p, int width, int height, const char *mode);
#endif
