#ifndef AURORA_MISSION_H
#define AURORA_MISSION_H
#include <X11/Xlib.h>
#include <stdbool.h>
typedef struct { Display *d; Window root, win; GC gc; int x,y,w,h; unsigned long space,count; Window items[256]; int n,page,selected; bool open; } mission;
void mission_init(mission *,Display *,Window,int,int,int,int);
void mission_resize(mission *,int,int,int,int);
void mission_close(mission *);
void mission_toggle(mission *);
void mission_refresh(mission *);
bool mission_event(mission *,XEvent *);
#endif
