#ifndef AURORA_WIDGETS_H
#define AURORA_WIDGETS_H
#include <X11/Xlib.h>
#include <stdbool.h>
#include <stdint.h>
typedef struct { int cpu,ram,disk; double rx,tx; uint64_t total,idle,bytes_rx,bytes_tx; double last; } widget_stats;
void widgets_sample(widget_stats *s);
void widgets_draw(Display *d,Drawable dst,GC gc,int width,int height,const widget_stats *s,bool lite);
#endif
