#ifndef AURORA_DOCK_H
#define AURORA_DOCK_H
#include <X11/Xlib.h>
#include <stdbool.h>
#define DOCK_COUNT 5
#define DOCK_WIDTH 350
#define DOCK_HEIGHT 82
extern const char *const dock_names[DOCK_COUNT];
int dock_hit(int x,int y);
void dock_scan(Display *d,Window root,Window *windows);
bool dock_activate(Display *d,Window root,Window win,int index);
#endif
