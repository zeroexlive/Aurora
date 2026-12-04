#include "aurora_ui.h"
#include "taskbar.h"
#include "design_tokens.h"
#include "dock.h"
#include "icons.h"
#include "svg_icon.h"
#include "font.h"
#include "text.h"
#include <X11/Xutil.h>
#include <png.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#ifdef AURORA_CUI
#include <cui/cui.h>
#include <cui/cui_render.h>
#endif
#define ICON_CACHE_MAX 64
typedef struct {
 char *name;
 int size;
 unsigned char *rgba;
 int w,h;
 bool failed;
#ifdef AURORA_CUI
 cui_texture texture;
#endif
} icon_entry;
struct aurora_ui { Display*d; Window w; int width,height; int scale; GC gc; Pixmap buffer; Visual *visual;
 icon_entry icons[ICON_CACHE_MAX]; int icon_count;
#ifndef AURORA_CUI
 XFontStruct *small,*large;
#endif
#ifdef AURORA_CUI
 cui_ctx *ctx; cui_sw_renderer *renderer; unsigned char *pixels; XImage *image;
#endif
};
static unsigned long channel(unsigned v,unsigned long mask){if(!mask)return 0;unsigned shift=0;while(!(mask&1)){mask>>=1;shift++;}return ((v*mask+127)/255)<<shift;}
static unsigned long pixel(aurora_ui*u,uint32_t c){return channel((c>>16)&255,u->visual->red_mask)|channel((c>>8)&255,u->visual->green_mask)|channel(c&255,u->visual->blue_mask);}
#ifndef AURORA_CUI
static void ink(aurora_ui*u,uint32_t c){XSetForeground(u->d,u->gc,pixel(u,c));}
#endif
static int sc(aurora_ui*u,int v){return (v*u->scale+50)/100;}
static void rect(aurora_ui*u,int x,int y,int w,int h,int r,uint32_t c){x=sc(u,x);y=sc(u,y);w=sc(u,w);h=sc(u,h);r=sc(u,r);if(w<=0||h<=0)return;if(r>w/2)r=w/2;if(r>h/2)r=h/2;
#ifdef AURORA_CUI
 cui_draw_rect(u->ctx,(cui_rect){x,y,w,h},(cui_corners){r,r,r,r},CUI_RGB(c));
#else
 ink(u,c); if(!r){XFillRectangle(u->d,u->buffer,u->gc,x,y,(unsigned)w,(unsigned)h);return;}int a=2*r;XFillRectangle(u->d,u->buffer,u->gc,x+r,y,(unsigned)(w-a),(unsigned)h);XFillRectangle(u->d,u->buffer,u->gc,x,y+r,(unsigned)w,(unsigned)(h-a));XFillArc(u->d,u->buffer,u->gc,x,y,a,a,0,360*64);XFillArc(u->d,u->buffer,u->gc,x+w-a,y,a,a,0,360*64);XFillArc(u->d,u->buffer,u->gc,x,y+h-a,a,a,0,360*64);XFillArc(u->d,u->buffer,u->gc,x+w-a,y+h-a,a,a,0,360*64);
#endif
}
static void label(aurora_ui*u,int x,int y,int size,uint32_t c,const char*s){x=sc(u,x);y=sc(u,y);size=sc(u,size);
 char clean[512];
#ifdef AURORA_CUI
 text_sanitize(clean,sizeof clean,s);
 cui_draw_text(u->ctx,CUI_FONT_MEDIUM,(float)size,(cui_vec2){x,y},CUI_RGB(c),clean,(int)strlen(clean));
#else
 text_sanitize(clean,sizeof clean,s);
 if(aurora_font_draw(u->d,u->buffer,x,y+size-2,size,c,clean))return;
 text_ascii(clean,sizeof clean,s);
 XFontStruct *font=size>=20?u->large:u->small;if(font)XSetFont(u->d,u->gc,font->fid);ink(u,c);XDrawString(u->d,u->buffer,u->gc,x,y+(font?font->ascent:12),clean,(int)strlen(clean));
#endif
}
typedef struct { aurora_ui *ui; int size; } measure_ctx;
static float measure_label(void *ctx,const char *text){
 measure_ctx *m=ctx;
#ifdef AURORA_CUI
 return cui_measure_text(m->ui->ctx,CUI_FONT_MEDIUM,(float)m->size,
                         text,(int)strlen(text)).width;
#else
 int measured=aurora_font_measure(m->ui->d,m->size,text);
 if(measured>=0)return (float)measured;
 XFontStruct *font=m->size>=20?m->ui->large:m->ui->small;
 if(font)return (float)XTextWidth(font,text,(int)strlen(text));
 return (float)strlen(text)*7.0f;
#endif
}
/* Label truncated by measured width with an ellipsis, never
 * splitting a UTF-8 sequence. */
static void label_fit(aurora_ui*u,int x,int y,int size,uint32_t c,
                      const char*s,int max_width){
 char fitted[512];
 measure_ctx m={u,sc(u,size)};
#ifdef AURORA_CUI
 text_fit(fitted,sizeof fitted,s,(float)sc(u,max_width),measure_label,&m,false);
#else
 text_fit(fitted,sizeof fitted,s,(float)sc(u,max_width),measure_label,&m,false);
#endif
 label(u,x,y,size,c,fitted);
}
/* Small vector pictograms, shared by the Xlib and CUI drawing paths.
 * Coordinates are normalized to a 24-point icon grid. */
static void icon_box(aurora_ui*u,int x,int y,int z,int a,int b,int w,int h,int r,uint32_t c){
 rect(u,x+a*z/24,y+b*z/24,(w*z+23)/24,(h*z+23)/24,r*z/24,c);
}
static void icon_line(aurora_ui*u,int x,int y,int z,int a,int b,int d,int e,uint32_t c){
 int dx=abs(d-a),dy=abs(e-b),n=dx>dy?dx:dy;if(!n)n=1;
 for(int k=0;k<=n;k++)icon_box(u,x,y,z,a+(d-a)*k/n,b+(e-b)*k/n,2,2,1,c);
}
static void pictogram(aurora_ui*u,int x,int y,int z,int kind,uint32_t fg,uint32_t bg){
 #define B(a,b,w,h,r,c) icon_box(u,x,y,z,a,b,w,h,r,c)
 #define L(a,b,d,e) icon_line(u,x,y,z,a,b,d,e,fg)
 switch(kind){
 case 0: B(2,5,9,6,2,fg);B(2,8,20,13,3,fg);B(4,10,16,2,1,bg);break;
 case 1: B(2,2,20,20,10,fg);B(4,4,16,16,8,bg);B(8,3,8,18,4,fg);B(10,4,4,16,2,bg);B(3,10,18,2,1,fg);break;
 case 2: B(1,3,22,18,4,fg);B(3,5,18,14,2,bg);L(6,8,10,12);L(10,12,6,16);B(13,15,5,2,1,fg);break;
 case 3: L(8,5,2,11);L(2,11,8,17);L(15,5,21,11);L(21,11,15,17);L(13,4,10,19);break;
 case 4: B(3,3,18,18,6,fg);B(0,9,24,6,2,fg);B(9,0,6,24,2,fg);B(7,7,10,10,5,bg);B(10,10,4,4,2,fg);break;
 case 5: B(2,3,20,18,3,fg);B(4,5,16,14,1,bg);B(6,6,4,4,2,fg);L(5,17,11,11);L(11,11,15,15);L(15,15,19,10);break;
 case 6: B(9,4,3,15,1,fg);B(9,4,12,3,1,fg);B(18,4,3,12,1,fg);B(3,15,9,7,4,fg);B(12,12,9,7,4,fg);break;
 case 7: B(3,2,18,20,3,fg);B(5,7,14,13,1,bg);for(int j=0;j<3;j++)B(7,9+j*3,10,1,0,fg);break;
 default: for(int j=0;j<4;j++)B(3+j%2*10,3+j/2*10,8,8,2,fg);break;
 }
 #undef B
 #undef L
}
static int category_icon(const char *c){
 if(!strcmp(c,"Network"))return 1;
 if(!strcmp(c,"Development"))return 3;
 if(!strcmp(c,"System")||!strcmp(c,"Settings"))return 4;
 if(!strcmp(c,"Graphics"))return 5;
 if(!strcmp(c,"AudioVideo"))return 6;
 if(!strcmp(c,"Office"))return 7;
 return 8;
}
/* Real application icons from the freedesktop icon theme, decoded
 * from PNG or rasterized from SVG and cached per surface. XPM-only
 * icons and lookup failures return false so callers keep the
 * procedural pictogram. */
static bool decode_png_icon(const char *path,int size,icon_entry *entry){
 FILE *f=fopen(path,"rb");if(!f)return false;
 png_image im={0};im.version=PNG_IMAGE_VERSION;
 bool ok=false;unsigned char *src=NULL;
 if(png_image_begin_read_from_stdio(&im,f)&&im.width>0&&im.height>0&&
    im.width<=1024&&im.height<=1024&&(size_t)im.width*im.height<=1048576){
  im.format=PNG_FORMAT_RGBA;
  src=malloc(PNG_IMAGE_SIZE(im));
  if(src&&png_image_finish_read(&im,NULL,src,0,NULL)){
   int sw=(int)im.width,sh=(int)im.height;
   int dw=size,dh=size;
   if(sw>sh)dh=size*sh/sw;else dw=size*sw/sh;
   if(dw<1)dw=1;
   if(dh<1)dh=1;
   unsigned char *dst=malloc((size_t)dw*dh*4);
   if(dst){
    for(int y=0;y<dh;y++)for(int x=0;x<dw;x++){
     double fx=(x+0.5)*(double)sw/dw-0.5,fy=(y+0.5)*(double)sh/dh-0.5;
     int x0=(int)fx,y0=(int)fy;
     if(fx<0)x0=-1;
     if(fy<0)y0=-1;
     double tx=fx-x0,ty=fy-y0;
     unsigned char *d=dst+4*((size_t)y*dw+x);
     for(int c=0;c<4;c++){
      double v=0;
      for(int j=0;j<2;j++)for(int i=0;i<2;i++){
       int sx=x0+i,sy=y0+j;
       if(sx<0)sx=0;
       if(sy<0)sy=0;
       if(sx>=sw)sx=sw-1;
       if(sy>=sh)sy=sh-1;
       double weight=(i?tx:1-tx)*(j?ty:1-ty);
       v+=weight*src[4*((size_t)sy*sw+sx)+c];
      }
      d[c]=(unsigned char)(v+0.5);
     }
    }
    entry->rgba=dst;entry->w=dw;entry->h=dh;ok=true;
   }
  }
 }
 free(src);png_image_free(&im);fclose(f);return ok;
}
static void icon_entry_clear(aurora_ui *u,icon_entry *entry){
 (void)u;
#ifdef AURORA_CUI
 if(entry->texture&&u->ctx)cui_image_destroy(u->ctx,entry->texture);
#endif
 free(entry->name);free(entry->rgba);
 memset(entry,0,sizeof *entry);
}
static icon_entry *icon_lookup(aurora_ui *u,const char *name,int size){
 if(!name||!*name||size<=0)return NULL;
 for(int i=0;i<u->icon_count;i++)
  if(u->icons[i].size==size&&!strcmp(u->icons[i].name,name))
   return &u->icons[i];
 if(u->icon_count>=ICON_CACHE_MAX){
  icon_entry_clear(u,&u->icons[0]);
  memmove(&u->icons[0],&u->icons[1],
          (ICON_CACHE_MAX-1)*sizeof u->icons[0]);
  u->icon_count--;
 }
 icon_entry *entry=&u->icons[u->icon_count];
 memset(entry,0,sizeof *entry);
 entry->name=strdup(name);entry->size=size;entry->failed=true;
 if(!entry->name)return NULL;
 u->icon_count++;
 char path[4096];
 if(icon_resolve(name,size,1,path,sizeof path)){
  size_t n=strlen(path);
  if(n>4&&!strcmp(path+n-4,".png"))
   entry->failed=!decode_png_icon(path,size,entry);
  else if(n>4&&!strcmp(path+n-4,".svg")){
   unsigned char *rgba=NULL;
   if(svg_icon_render(path,size,&rgba)){
    entry->rgba=rgba;entry->w=size;entry->h=size;
    entry->failed=false;
   }
  }
 }
 return entry;
}
static bool draw_app_icon(aurora_ui *u,int x,int y,int size,
                          const char *name,uint32_t tile){
 x=sc(u,x);y=sc(u,y);size=sc(u,size);
 icon_entry *entry=icon_lookup(u,name,size);
 if(!entry||entry->failed||!entry->rgba)return false;
 int dx=x+(size-entry->w)/2,dy=y+(size-entry->h)/2;
#ifdef AURORA_CUI
 (void)tile;
 if(!entry->texture)
  entry->texture=cui_image_create(u->ctx,entry->w,entry->h,entry->rgba);
 if(!entry->texture)return false;
 cui_draw_image(u->ctx,entry->texture,
                (cui_rect){dx,dy,entry->w,entry->h},
                (cui_rect){0,0,1,1},(cui_corners){0,0,0,0},
                CUI_RGB(0xFFFFFF));
 return true;
#else
 int screen=DefaultScreen(u->d);
 XImage *image=XCreateImage(u->d,u->visual,
                            (unsigned)DefaultDepth(u->d,screen),ZPixmap,0,
                            NULL,entry->w,entry->h,32,0);
 if(!image)return false;
 image->data=calloc((size_t)image->bytes_per_line,entry->h);
 if(!image->data){XDestroyImage(image);return false;}
 unsigned tr=(tile>>16)&255,tg=(tile>>8)&255,tb=tile&255;
 for(int yy=0;yy<entry->h;yy++)for(int xx=0;xx<entry->w;xx++){
  const unsigned char *p=entry->rgba+4*((size_t)yy*entry->w+xx);
  unsigned a=p[3];
  unsigned r=(p[0]*a+tr*(255-a))/255;
  unsigned g=(p[1]*a+tg*(255-a))/255;
  unsigned b=(p[2]*a+tb*(255-a))/255;
  XPutPixel(image,xx,yy,pixel(u,(r<<16)|(g<<8)|b));
 }
 XPutImage(u->d,u->buffer,u->gc,image,0,0,dx,dy,entry->w,entry->h);
 XDestroyImage(image);
 return true;
#endif
}
static bool draw_app_icon_names(aurora_ui *u,int x,int y,int size,
                                const char *const *names,int count,
                                uint32_t tile){
 for(int i=0;i<count;i++)
  if(draw_app_icon(u,x,y,size,names[i],tile))return true;
 return false;
}
bool ui_draw_named_icon(aurora_ui *u, Window target, int x, int y,
                        int size, const char *name,
                        uint32_t tile_rgb){
 if(!u||!target)return false;
 int px=sc(u,x),py=sc(u,y),ps=sc(u,size);
 icon_entry *entry=icon_lookup(u,name,ps);
 if(!entry||entry->failed||!entry->rgba)return false;
 int screen=DefaultScreen(u->d);
 XImage *image=XCreateImage(u->d,u->visual,
                            (unsigned)DefaultDepth(u->d,screen),
                            ZPixmap,0,NULL,entry->w,entry->h,32,0);
 if(!image)return false;
 image->data=calloc((size_t)image->bytes_per_line,entry->h);
 if(!image->data){XDestroyImage(image);return false;}
 unsigned tr=(tile_rgb>>16)&255,tg=(tile_rgb>>8)&255,
          tb=tile_rgb&255;
 for(int yy=0;yy<entry->h;yy++)for(int xx=0;xx<entry->w;xx++){
  const unsigned char *p=entry->rgba+4*((size_t)yy*entry->w+xx);
  unsigned a=p[3];
  unsigned r=(p[0]*a+tr*(255-a))/255;
  unsigned g=(p[1]*a+tg*(255-a))/255;
  unsigned b=(p[2]*a+tb*(255-a))/255;
  XPutPixel(image,xx,yy,pixel(u,(r<<16)|(g<<8)|b));
 }
 XPutImage(u->d,target,u->gc,image,0,0,
           px+(ps-entry->w)/2,py+(ps-entry->h)/2,
           entry->w,entry->h);
 XDestroyImage(image);
 return true;
}
static void panel(aurora_ui*u,int x,int y,int w,int h,int r,ui_profile p){if(p!=UI_LITE)rect(u,x+2,y+3,w,h,r,AURORA_SHADOW);rect(u,x,y,w,h,r,AURORA_BORDER);rect(u,x+1,y+1,w-2,h-2,r>1?r-1:0,AURORA_SURFACE);}
static void pill(aurora_ui*u,int x,int y,int w,int h,const char*s,bool active){rect(u,x,y,w,h,h/2,active?AURORA_PRIMARY:AURORA_TONAL);label(u,x+12,y+7,13,active?AURORA_ON_PRIMARY:AURORA_INK,s);}
const char *ui_profile_name(ui_profile p){return p==UI_LITE?"lite":p==UI_ULTRA?"ultra":"balanced";}
const char *ui_backend(void){
#ifdef AURORA_CUI
 return "cui-software";
#else
 return "xlib";
#endif
}
static uint32_t blend(uint32_t a,uint32_t b,unsigned pct){uint32_t c=0;for(int s=0;s<=16;s+=8){unsigned x=(a>>s)&255,y=(b>>s)&255;c|=((x*(100-pct)+y*pct+50)/100)<<s;}return c;}
static void label_center(aurora_ui*u,int x,int y,int size,uint32_t c,const char*s,int width){char fitted[512];measure_ctx m={u,sc(u,size)};text_fit(fitted,sizeof fitted,s,(float)sc(u,width),measure_label,&m,false);int tw=(int)(measure_label(&m,fitted)*100/(u->scale?u->scale:100));label(u,x+(width-tw)/2,y,size,c,fitted);}
static void paint(aurora_ui*u,ui_surface s,const ui_state*st){int w=u->width*100/u->scale,h=u->height*100/u->scale;char clock[48],space[40];time_t now=time(NULL);struct tm t;localtime_r(&now,&t);strftime(clock,sizeof clock,st->clock_12h?"%a %d %b   %I:%M %p":"%a %d %b   %H:%M",&t);snprintf(space,sizeof space,"Workspace %lu",st->workspace+1);
 rect(u,0,0,w,h,0,AURORA_BG);
 if(s==UI_PANEL){
  for(int y=0;y<h;y+=4)rect(u,0,y,w,4,0,blend(0x232a5e,0x3a3480,40+(unsigned)(y*30/(h?h:1))));
  rect(u,0,h-1,w,1,0,0x4a4f8f);
  rect(u,8,4,28,28,10,AURORA_PRIMARY);label_center(u,8,8,17,0xffffff,"A",28);
  label(u,44,9,15,0xffffff,"Aurora");
  if(w>=700){label(u,118,10,13,0xb9c0e8,"Apps");label(u,162,10,13,0xb9c0e8,"Workspaces");
   unsigned long n=st->count>5?5:st->count;
   for(unsigned long i=0;i<n;i++){int x=252+(int)i*30;rect(u,x,7,26,22,11,i==st->workspace?AURORA_PRIMARY:0x39406e);char num[8];snprintf(num,sizeof num,"%lu",i+1);label_center(u,x,10,12,i==st->workspace?0xffffff:0xdfe4ff,num,26);}
   for(int i=0;st->taskbar_on&&i<st->taskbar_count;i++){int bx,bw;if(!taskbar_button_rect(w,(size_t)st->taskbar_count,(size_t)i,&bx,&bw))break;const struct ui_taskbar_entry*e=&st->taskbar[i];uint32_t bg=e->active?AURORA_PRIMARY:0x39406e;rect(u,bx,5,bw,26,9,bg);if(e->urgent)rect(u,bx,29,bw,3,1,0xffb84d);if(!draw_app_icon(u,bx+5,8,20,e->icon,bg))rect(u,bx+5,8,20,20,6,AURORA_TONAL);if(bw>=84)label_fit(u,bx+30,10,12,e->active?0xffffff:0xdfe4ff,e->title,bw-36);}
   if(st->taskbar_on&&st->taskbar_overflow>0){char more[16];snprintf(more,sizeof more,"+%d",st->taskbar_overflow);label(u,w/2-118,10,12,0xb9c0e8,more);}
   label_center(u,w/2-110,9,14,0xffffff,clock,220);
  }else if(w>=420)label(u,w-270,10,13,0xffffff,clock);
  if(w>=1000)for(int i=0;i<st->sni_count&&i<8;i++){int ix=w-360-26*(st->sni_count-i);if(!draw_app_icon(u,ix,6,24,st->sni_icons[i],AURORA_SURFACE))rect(u,ix,6,24,24,8,AURORA_TONAL);}
  if(w>=1000&&st->keyboard[0]){char kb[8];snprintf(kb,sizeof kb,"%s",st->keyboard);for(char*c=kb;*c;c++)if(*c>='a'&&*c<='z')*c=(char)(*c-'a'+'A');rect(u,w-160,6,40,24,12,0x39406e);label_center(u,w-160,10,12,0xffffff,kb,40);}
  rect(u,w-110,4,96,28,14,st->popup?AURORA_PRIMARY:0x39406e);label_center(u,w-110,10,13,0xffffff,"Controls",96);
 }

 else if(s==UI_DOCK){
  panel(u,3,3,w-7,h-7,40,st->profile);
  const uint32_t colors[]={0xE5B85F,0x68B7ED,0x78C7A8,0xC89CF2,0xC5C9E9};
  static const char *const dock_icons[][3]={{"system-file-manager","file-manager","folder"},{"web-browser","internet-web-browser","browser"},{"utilities-terminal","terminal",NULL},{"text-editor","accessories-text-editor","editor"},{"preferences-system","system-settings","preferences-desktop"}};
  int slot=(w-24)/DOCK_COUNT;
  for(int i=0;i<DOCK_COUNT;i++){int x=12+i*slot;int size=st->dock_sizes[i]?st->dock_sizes[i]+8:56;int ix=x+(slot-size)/2,iy=(h-size)/2-4;
   int icon_count=dock_icons[i][2]?3:2;const launch_app*pinned=st->dock_apps[i];
   bool drew=pinned?draw_app_icon(u,ix,iy,size,pinned->icon,AURORA_SURFACE):draw_app_icon_names(u,ix,iy,size,dock_icons[i],icon_count,AURORA_SURFACE);
   if(!drew){rect(u,ix,iy,size,size,14,colors[i]);pictogram(u,ix+size/5,iy+size/5,size*3/5,i,0x263044,colors[i]);}
   int dots=st->dock_windows[i]>3?3:st->dock_windows[i];
   for(int k=0;k<dots;k++)rect(u,x+slot/2-(dots*9-2)/2+k*9,h-12,7,4,2,AURORA_PRIMARY);
  }
 }
 else if(s==UI_LAUNCHER){
  panel(u,5,5,w-12,h-12,34,st->profile);
  rect(u,16,16,168,h-32,24,AURORA_TONAL);
  rect(u,32,28,44,44,22,AURORA_PRIMARY);label_center(u,32,36,24,0xffffff,"A",44);
  label(u,86,34,15,AURORA_TEXT,"Aurora");
  label(u,86,54,12,AURORA_MUTED,"Local Account");
  static const char *const cats[]={"All Apps","Office","Development","Media","System","Utilities"};
  static const char *const catq[]={"","Office","Development","AudioVideo","System","Utility"};
  for(int i=0;i<6;i++){int y=104+i*46;bool active=!strcmp(st->query,catq[i]);rect(u,28,y,144,38,19,active?AURORA_PRIMARY:AURORA_SURFACE);label(u,48,y+11,14,active?0xffffff:AURORA_INK,cats[i]);}
  label(u,32,h-44,13,AURORA_MUTED,"Sleep   Restart");
  rect(u,196,20,w-320,40,20,AURORA_TONAL);
  if(st->query[0])label_fit(u,220,32,15,AURORA_TEXT,st->query,w-380);
  else label(u,220,32,15,AURORA_MUTED,"Search apps, settings...");
  pill(u,w-100,22,76,36,"Close",false);
  label(u,196,82,16,AURORA_TEXT,st->query[0]?"Results":"Pinned Apps");
  int cw=(w-220)/4,ch=(h-230)/4;
  const uint32_t cols[]={0xE5B85F,0x68B7ED,0x78C7A8,0xC89CF2,0xC5C9E9};
  for(int i=0;i<LAUNCH_PAGE;i++){const launch_app*a=st->entries[i];if(!a)continue;int x=196+(i%4)*cw,y=112+(i/4)*ch;int iz=52;
   if(!draw_app_icon(u,x+(cw-iz)/2,y+4,iz,a->icon,AURORA_SURFACE)){rect(u,x+(cw-iz)/2,y+4,iz,iz,16,cols[i%5]);pictogram(u,x+(cw-iz)/2+iz/5,y+4+iz/5,iz*3/5,category_icon(a->category),0x263044,cols[i%5]);}
   label_center(u,x+4,y+iz+10,13,AURORA_TEXT,a->name,cw-8);
   if(st->entries_pinned[i])rect(u,x+cw-22,y+6,8,8,4,AURORA_PRIMARY);
  }
  char count[96];snprintf(count,sizeof count,"%zu apps  |  Page %zu / %zu",st->total,st->offset/LAUNCH_PAGE+1,st->total?(st->total+LAUNCH_PAGE-1)/LAUNCH_PAGE:1);
  label(u,196,h-33,13,AURORA_MUTED,count);
  pill(u,w-174,h-42,70,30,"Prev",false);pill(u,w-98,h-42,70,30,"Next",false);
 }
 else if(s==UI_POPUP){
  panel(u,5,5,w-12,h-12,34,st->profile);
  rect(u,20,14,40,40,20,AURORA_PRIMARY);label_center(u,20,22,20,0xffffff,"A",40);
  label(u,72,16,17,AURORA_TEXT,"Aurora");label(u,72,36,12,AURORA_MUTED,"Linux Desktop");
  pill(u,270,16,70,32,"Close",false);
  const control_state*c=&st->controls;char b[128];
  rect(u,20,60,154,54,20,c->wifi==1?AURORA_PRIMARY:AURORA_TONAL);label(u,34,68,15,c->wifi==1?0xffffff:AURORA_INK,"Wi-Fi");label(u,34,90,12,c->wifi==1?0xffffff:AURORA_MUTED,c->wifi<0?"Unavailable":c->wifi?"On":"Off");
  rect(u,184,60,156,54,20,c->bluetooth==1?AURORA_PRIMARY:AURORA_TONAL);label(u,198,68,15,c->bluetooth==1?0xffffff:AURORA_INK,"Bluetooth");label(u,198,90,12,c->bluetooth==1?0xffffff:AURORA_MUTED,c->bluetooth<0?"Unavailable":c->bluetooth?"On":"Off");
  rect(u,20,122,154,54,20,st->dnd?AURORA_PRIMARY:AURORA_TONAL);label(u,34,130,15,st->dnd?0xffffff:AURORA_INK,"DND");label(u,34,152,12,st->dnd?0xffffff:AURORA_MUTED,st->dnd?"On":"Off");
  rect(u,184,122,156,54,20,st->dark?AURORA_PRIMARY:AURORA_TONAL);label(u,198,130,15,st->dark?0xffffff:AURORA_INK,"Dark Mode");label(u,198,152,12,st->dark?0xffffff:AURORA_MUTED,st->dark?"On":"Off");
  rect(u,118,140,40,20,10,st->dnd?0xffffff:AURORA_BORDER);rect(u,st->dnd?140:122,143,14,14,7,st->dnd?AURORA_PRIMARY:0xffffff);
  rect(u,284,140,40,20,10,st->dark?0xffffff:AURORA_BORDER);rect(u,st->dark?306:288,143,14,14,7,st->dark?AURORA_PRIMARY:0xffffff);
  snprintf(b,sizeof b,"Brightness: %s",c->brightness<0?"Unavailable":"");if(c->brightness>=0)snprintf(b,sizeof b,"Brightness: %d%%",c->brightness);
  label(u,24,186,13,AURORA_TEXT,b);rect(u,24,204,312,28,14,AURORA_BG);if(c->brightness>=0){rect(u,24,204,312*(c->brightness>100?100:c->brightness)/100,28,14,AURORA_PRIMARY);rect(u,24+312*(c->brightness>100?100:c->brightness)/100-9,209,18,18,9,0xffffff);}
  snprintf(b,sizeof b,"Volume: %s",c->volume<0?"Unavailable":"");if(c->volume>=0)snprintf(b,sizeof b,"Volume: %d%%",c->volume);
  label(u,24,242,13,AURORA_TEXT,b);rect(u,24,260,252,28,14,AURORA_BG);if(c->volume>=0){rect(u,24,260,252*(c->volume>100?100:c->volume)/100,28,14,AURORA_PRIMARY);rect(u,24+252*(c->volume>100?100:c->volume)/100-9,265,18,18,9,0xffffff);}
  pill(u,282,260,58,28,c->mute==1?"Sound":"Mute",c->mute==1);
  label(u,24,298,12,AURORA_MUTED,"Now playing");label_fit(u,24,314,13,AURORA_TEXT,c->media[0]?c->media:"Nothing playing",312);
  pill(u,24,334,96,30,"Previous",false);pill(u,132,334,96,30,"Play/Pause",true);pill(u,240,334,96,30,"Next",false);
  if(c->battery>=0)snprintf(b,sizeof b,"Battery %d%%",c->battery);else strcpy(b,"Battery unavailable");
  label(u,22,382,12,AURORA_MUTED,st->busy?"Working...":b);
  pill(u,150,376,90,30,ui_profile_name(st->profile),false);pill(u,250,376,90,30,"Refresh",false);
  pill(u,20,414,100,32,"Lock",false);pill(u,130,414,100,32,"Settings",false);pill(u,240,414,100,32,"Power",true);
 }

 else {for(int y=0;y<h;y+=8){unsigned k=(unsigned)(y*100/(h?h:1));uint32_t c=((52+k/2)<<16)|((34+k/5)<<8)|(102+k/2);rect(u,0,y,w,8,0,c);}panel(u,24,64,w>360?300:w-48,116,AURORA_RADIUS,st->profile);label(u,42,80,13,AURORA_MUTED,"AURORA NATIVE");label(u,42,105,24,AURORA_TEXT,clock);label(u,42,148,13,AURORA_TEXT,"Desktop surface  /  0.20");}
}
#ifdef AURORA_CUI
typedef struct {aurora_ui*u;ui_surface s;ui_state st;} paint_args;
static void paint_cb(cui_ctx *ctx,cui_rect r,void *data){(void)ctx;(void)r;paint_args*a=data;paint(a->u,a->s,&a->st);}
#endif
aurora_ui *ui_create(Display*d,Window w,int width,int height){aurora_ui*u=calloc(1,sizeof*u);if(!u)return NULL;u->d=d;u->w=w;u->width=width;u->height=height;u->scale=100;int screen=DefaultScreen(d);u->visual=DefaultVisual(d,screen);if(u->visual->class!=TrueColor){free(u);return NULL;}u->gc=XCreateGC(d,w,0,NULL);
#ifdef AURORA_CUI
 u->renderer=cui_sw_create();if(!u->renderer)goto fail;cui_sw_set_threads(u->renderer,1);u->ctx=cui_create(&(cui_ctx_desc){.renderer=cui_sw_iface(u->renderer),.theme=CUI_THEME_DARK,.accent=CUI_ACCENT_VIOLET});if(!u->ctx)goto fail;u->pixels=calloc((size_t)width*height,4);if(!u->pixels)goto fail;u->image=XCreateImage(d,u->visual,(unsigned)DefaultDepth(d,screen),ZPixmap,0,NULL,width,height,32,0);if(!u->image)goto fail;u->image->data=calloc((size_t)u->image->bytes_per_line,height);if(!u->image->data)goto fail;
#else
 u->buffer=XCreatePixmap(d,w,width,height,(unsigned)DefaultDepth(d,screen));u->small=XLoadQueryFont(d,"7x13");u->large=XLoadQueryFont(d,"10x20");
#endif
 return u;
#ifdef AURORA_CUI
 fail:ui_destroy(u);return NULL;
#endif
}
void ui_set_scale(aurora_ui*u,int percent){if(!u)return;if(percent<100)percent=100;if(percent>250)percent=250;u->scale=percent;}
void ui_clear_icon_cache(aurora_ui*u){if(!u)return;for(int i=0;i<u->icon_count;i++)icon_entry_clear(u,&u->icons[i]);u->icon_count=0;}
void ui_destroy(aurora_ui*u){if(!u)return;
 for(int i=0;i<u->icon_count;i++)icon_entry_clear(u,&u->icons[i]);
 u->icon_count=0;
#ifdef AURORA_CUI
 if(u->image)XDestroyImage(u->image);
 free(u->pixels);
 if(u->ctx)cui_destroy(u->ctx);
 if(u->renderer)cui_sw_destroy(u->renderer);
#endif
 #ifndef AURORA_CUI
 if(u->small)XFreeFont(u->d,u->small);
 if(u->large)XFreeFont(u->d,u->large);
#endif
 if(u->buffer)XFreePixmap(u->d,u->buffer);
 if(u->gc)XFreeGC(u->d,u->gc);
 free(u);}
void ui_render(aurora_ui*u,ui_surface s,const ui_state*st){if(!u)return;
#ifdef AURORA_CUI
 cui_set_viewport(u->ctx,u->width,u->height,1);cui_begin_frame(u->ctx,0.016f);paint_args a={u,s,*st};cui_canvas(u->ctx,"surface",CUI_PX(u->width),CUI_PX(u->height),paint_cb,&a,sizeof a);cui_end_frame(u->ctx);cui_sw_render(u->renderer,cui_get_draw_data(u->ctx),u->pixels,u->width,u->height,u->width*4,CUI_SW_RGBA);for(int y=0;y<u->height;y++)for(int x=0;x<u->width;x++){unsigned char*p=u->pixels+4*((size_t)y*u->width+x);XPutPixel(u->image,x,y,pixel(u,((uint32_t)p[0]<<16)|((uint32_t)p[1]<<8)|p[2]));}XPutImage(u->d,u->w,u->gc,u->image,0,0,0,0,u->width,u->height);
#else
 paint(u,s,st);XCopyArea(u->d,u->buffer,u->w,u->gc,0,0,u->width,u->height,0,0);
#endif
}
