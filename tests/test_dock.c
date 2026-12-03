#include "dock.h"
#include <assert.h>
#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <X11/Xutil.h>
int main(void){assert(dock_hit(0,0)==-1);assert(dock_hit(12,10)==0);assert(dock_hit(12+4*65,10)==4);assert(dock_hit(349,10)==-1);Display*d=XOpenDisplay(NULL);assert(d);Window root=DefaultRootWindow(d),w=XCreateSimpleWindow(d,root,0,0,50,50,0,0,0);XClassHint c={.res_name="firefox",.res_class="Firefox"};XSetClassHint(d,w,&c);XChangeProperty(d,root,XInternAtom(d,"_NET_CLIENT_LIST_STACKING",False),XA_WINDOW,32,PropModeReplace,(unsigned char*)&w,1);XSync(d,False);Window found[DOCK_COUNT];dock_scan(d,root,found);assert(found[1]==w);assert(found[0]==None);XDestroyWindow(d,w);XCloseDisplay(d);return 0;}
