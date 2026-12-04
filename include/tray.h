#ifndef AURORA_TRAY_H
#define AURORA_TRAY_H
#include <X11/Xlib.h>
#include <stdbool.h>
#define TRAY_MAX 4
typedef struct { Display *d; Window root,host,icons[TRAY_MAX]; Atom selection,opcode,xembed,info; bool owned; int scale; } tray;
void tray_init(tray*,Display*,Window,Window,int,int);
void tray_resize(tray*,int,int);
bool tray_event(tray*,XEvent*);
void tray_close(tray*);
#endif
