#include "wallpaper.h"
#include "palette.h"
#include <X11/Xutil.h>
#include <stdio.h>
#include <stdlib.h>
#include <malloc.h>
#include <string.h>
#include <stdint.h>
#include <png.h>
#ifdef AURORA_HAVE_JPEG
#include <setjmp.h>
#include <jpeglib.h>
#endif
struct wallpaper {unsigned w,h; unsigned char *rgb;};
static bool valid(unsigned w,unsigned h){return w&&h&&w<=8192&&h<=8192&&(uint64_t)w*h<=24000000;}
void wallpaper_free(wallpaper*p){if(p){free(p->rgb);free(p);}}
#ifdef AURORA_HAVE_JPEG
struct jpeg_state {struct jpeg_decompress_struct c; struct jpeg_error_mgr err; jmp_buf jump; wallpaper *p;};
static void jpeg_fail(j_common_ptr c){struct jpeg_state *s=c->client_data;longjmp(s->jump,1);}
static wallpaper *load_jpeg(FILE*f){struct jpeg_state*s=calloc(1,sizeof *s);if(!s)return NULL;s->c.err=jpeg_std_error(&s->err);s->err.error_exit=jpeg_fail;s->c.client_data=s;if(setjmp(s->jump)){jpeg_destroy_decompress(&s->c);wallpaper_free(s->p);free(s);return NULL;}jpeg_create_decompress(&s->c);jpeg_stdio_src(&s->c,f);jpeg_read_header(&s->c,TRUE);if(!valid(s->c.image_width,s->c.image_height))goto fail;s->c.out_color_space=JCS_RGB;jpeg_start_decompress(&s->c);s->p=calloc(1,sizeof(wallpaper));if(!s->p)goto fail;s->p->w=s->c.output_width;s->p->h=s->c.output_height;s->p->rgb=malloc((size_t)s->p->w*s->p->h*3);if(!s->p->rgb)goto fail;while(s->c.output_scanline<s->c.output_height){JSAMPROW row=s->p->rgb+(size_t)s->c.output_scanline*s->p->w*3;jpeg_read_scanlines(&s->c,&row,1);}jpeg_finish_decompress(&s->c);wallpaper*p=s->p;jpeg_destroy_decompress(&s->c);free(s);return p;fail:jpeg_destroy_decompress(&s->c);wallpaper_free(s->p);free(s);return NULL;}
#else
/* Built without libjpeg: JPEG wallpapers are unavailable, PNG still works. */
static wallpaper *load_jpeg(FILE *f){(void)f;return NULL;}
#endif
wallpaper *wallpaper_load(const char*path){FILE*f=fopen(path,"rb");if(!f)return NULL;unsigned char sig[8];size_t n=fread(sig,1,8,f);rewind(f);wallpaper*p=NULL;if(n==8&&!png_sig_cmp(sig,0,8)){png_image im={0};im.version=PNG_IMAGE_VERSION;if(png_image_begin_read_from_stdio(&im,f)&&valid(im.width,im.height)){im.format=PNG_FORMAT_RGB;p=calloc(1,sizeof *p);if(p){p->w=im.width;p->h=im.height;p->rgb=malloc(PNG_IMAGE_SIZE(im));png_color bg={41,30,70};if(!p->rgb||!png_image_finish_read(&im,&bg,p->rgb,0,NULL)){wallpaper_free(p);p=NULL;}}}png_image_free(&im);}else if(n>=2&&sig[0]==255&&sig[1]==216)p=load_jpeg(f);fclose(f);return p;}
bool wallpaper_mode_valid(const char*m){return m&&(!strcmp(m,"fill")||!strcmp(m,"fit")||!strcmp(m,"stretch")||!strcmp(m,"center")||!strcmp(m,"solid")||!strcmp(m,"gradient"));}
static unsigned long channel(unsigned v,unsigned long mask){if(!mask)return 0;unsigned shift=0;while(!(mask&1)){mask>>=1;shift++;}return ((v*mask+127)/255)<<shift;}
Pixmap wallpaper_render(Display*d,Window w,const wallpaper*p,int width,int height,const char*mode){if((!p&&strcmp(mode,"solid")&&strcmp(mode,"gradient"))||!valid(width,height)||!wallpaper_mode_valid(mode))return None;int screen=DefaultScreen(d);Visual*v=DefaultVisual(d,screen);if(v->class!=TrueColor)return None;XImage*im=XCreateImage(d,v,DefaultDepth(d,screen),ZPixmap,0,NULL,width,height,32,0);if(!im)return None;im->data=calloc((size_t)im->bytes_per_line,height);if(!im->data){XDestroyImage(im);return None;}double sx=p?(double)width/p->w:1,sy=p?(double)height/p->h:1;if(!strcmp(mode,"fill"))sx=sy=sx>sy?sx:sy;else if(!strcmp(mode,"fit"))sx=sy=sx<sy?sx:sy;else if(!strcmp(mode,"center"))sx=sy=1;double ox=p?(width-p->w*sx)/2:0,oy=p?(height-p->h*sy)/2:0;for(int y=0;y<height;y++)for(int x=0;x<width;x++){double fx=(x+.5-ox)/sx-.5,fy=(y+.5-oy)/sy-.5;unsigned r=41,g=30,b=70;if(!strcmp(mode,"solid")){r=35;g=42;b=94;}else if(!strcmp(mode,"gradient")){double t=height>1?(double)y/(height-1):0;r=(unsigned)(35+90*t);g=(unsigned)(42+20*t);b=(unsigned)(94+60*t);}if(p&&strcmp(mode,"solid")&&strcmp(mode,"gradient")&&fx>=-.5&&fy>=-.5&&fx<p->w-.5&&fy<p->h-.5){unsigned ix=(unsigned)(fx+.5),iy=(unsigned)(fy+.5);const unsigned char*q=p->rgb+3*((size_t)iy*p->w+ix);r=q[0];g=q[1];b=q[2];}XPutPixel(im,x,y,channel(r,v->red_mask)|channel(g,v->green_mask)|channel(b,v->blue_mask));}Pixmap pix=XCreatePixmap(d,w,width,height,DefaultDepth(d,screen));GC gc=XCreateGC(d,pix,0,NULL);XPutImage(d,pix,gc,im,0,0,0,0,width,height);XFreeGC(d,gc);XDestroyImage(im);malloc_trim(0);return pix;}

uint32_t wallpaper_accent(const wallpaper *p){return p?palette_extract(p->rgb,(size_t)p->w*p->h):0x9853e7;}
