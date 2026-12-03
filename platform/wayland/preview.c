/* Experimental layer-shell client, not a compositor or full Aurora session. */
#include <wayland-client.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/mman.h>
#include <signal.h>
#include <errno.h>
#include <poll.h>
#include "palette.h"
/* Version 1 wire interface subset. All request positions are retained;
 * get_popup is never used. Based on wlr-layer-shell-unstable-v1. */
static const struct wl_interface layer_surface_interface;
static const struct wl_interface *get_types[]={&layer_surface_interface,&wl_surface_interface,&wl_output_interface,NULL,NULL};
static const struct wl_message shell_requests[]={{"get_layer_surface","no?ous",get_types}};
static const struct wl_interface layer_shell_interface={"zwlr_layer_shell_v1",1,1,shell_requests,0,NULL};
static const struct wl_interface *popup_types[]={NULL};
static const struct wl_message surface_requests[]={
 {"set_size","uu",NULL},{"set_anchor","u",NULL},{"set_exclusive_zone","i",NULL},
 {"set_margin","iiii",NULL},{"set_keyboard_interactivity","u",NULL},
 {"get_popup","o",popup_types},{"ack_configure","u",NULL},{"destroy","",NULL}};
static const struct wl_message surface_events[]={{"configure","uuu",NULL},{"closed","",NULL}};
static const struct wl_interface layer_surface_interface={"zwlr_layer_surface_v1",1,8,surface_requests,2,surface_events};
struct app;
struct layer {struct app *app; struct wl_surface *surface; struct wl_proxy *role; unsigned kind,w,h; int configured;};
struct app {struct wl_display *display; struct wl_registry *registry; struct wl_compositor *compositor; struct wl_shm *shm; struct wl_proxy *shell; struct layer layers[3]; int failed; unsigned pending; size_t bytes;};
static volatile sig_atomic_t stop;
static void on_signal(int sig){(void)sig;stop=1;}
struct allocation {struct app *app; size_t bytes;};
static void buffer_release(void *data,struct wl_buffer *buffer){struct allocation *b=data;b->app->pending--;b->app->bytes-=b->bytes;free(b);wl_buffer_destroy(buffer);}
static const struct wl_buffer_listener buffer_listener={.release=buffer_release};
static uint32_t blend(uint32_t a,uint32_t b,unsigned k){uint32_t c=0xff000000;for(unsigned s=0;s<24;s+=8)c|=((((a>>s)&255)*(255-k)+((b>>s)&255)*k)/255)<<s;return c;}
static int render(struct layer *l,unsigned w,unsigned h){
 if(!w||!h||w>8192||h>8192||(uint64_t)w*h>16000000||l->app->pending>=12)return -1;
 size_t len=(size_t)w*h*4; if(len>128u*1024u*1024u-l->app->bytes)return -1;
 FILE *f=tmpfile();if(!f)return -1;int fd=fileno(f);
 if(ftruncate(fd,(off_t)len)){fclose(f);return -1;}
 uint32_t *p=mmap(NULL,len,PROT_READ|PROT_WRITE,MAP_SHARED,fd,0);if(p==MAP_FAILED){fclose(f);return -1;}
 for(unsigned y=0;y<h;y++)for(unsigned x=0;x<w;x++){
  uint32_t c=aurora_colors.surface;
  if(l->kind==0)c=blend(aurora_colors.bg,aurora_colors.primary,(unsigned)(((uint64_t)x*160/w+(uint64_t)y*95/h)));
  else if(l->kind==1){if(y>=h-2)c=aurora_colors.border;else if(x>=10&&x<34&&y>=8&&y<32)c=aurora_colors.primary;}
  else {unsigned cell=x/64,dx=x%64;if(cell<5&&dx>=10&&dx<54&&y>=9&&y<49)c=cell%2?aurora_colors.tonal:aurora_colors.primary;}
  p[(size_t)y*w+x]=c|0xff000000;
 }
 struct wl_shm_pool *pool=wl_shm_create_pool(l->app->shm,fd,(int32_t)len);
 struct wl_buffer *buf=pool?wl_shm_pool_create_buffer(pool,0,(int32_t)w,(int32_t)h,(int32_t)(w*4),WL_SHM_FORMAT_XRGB8888):NULL;
 if(pool)wl_shm_pool_destroy(pool);
 munmap(p,len);fclose(f);if(!buf)return -1;
 /* The server retains its own reference after attach; release destroys proxy. */
 struct allocation *b=malloc(sizeof *b);if(!b){wl_buffer_destroy(buf);return -1;}
 *b=(struct allocation){l->app,len};
 if(wl_buffer_add_listener(buf,&buffer_listener,b)<0){free(b);wl_buffer_destroy(buf);return -1;}
 l->app->pending++;l->app->bytes+=len;
 wl_surface_attach(l->surface,buf,0,0);wl_surface_damage(l->surface,0,0,(int32_t)w,(int32_t)h);wl_surface_commit(l->surface);return 0;
}
static void configure(void *data,struct wl_proxy *role,uint32_t serial,uint32_t w,uint32_t h){
 struct layer *l=data;wl_proxy_marshal_flags(role,6,NULL,1,0,serial);
 if(!w)w=l->w;
 if(!h)h=l->h;
 if(render(l,w,h)<0){fprintf(stderr,"Wayland buffer allocation/configuration failed\n");l->app->failed=1;stop=1;return;}l->configured=1;
}
static void closed(void *data,struct wl_proxy *role){(void)data;(void)role;stop=1;}
struct layer_listener {void (*configure)(void*,struct wl_proxy*,uint32_t,uint32_t,uint32_t);void (*closed)(void*,struct wl_proxy*);};
static const struct layer_listener listener={configure,closed};
static void global(void *data,struct wl_registry *r,uint32_t name,const char *iface,uint32_t version){
 struct app *a=data;(void)version;
 if(!strcmp(iface,"wl_compositor")&&!a->compositor)a->compositor=wl_registry_bind(r,name,&wl_compositor_interface,1);
 else if(!strcmp(iface,"wl_shm")&&!a->shm)a->shm=wl_registry_bind(r,name,&wl_shm_interface,1);
 else if(!strcmp(iface,"zwlr_layer_shell_v1")&&!a->shell)a->shell=wl_registry_bind(r,name,&layer_shell_interface,1);
}
static void removed(void *data,struct wl_registry *r,uint32_t name){(void)data;(void)r;(void)name;}
static const struct wl_registry_listener registry_listener={global,removed};
static int create_layer(struct app *a,unsigned kind){
 struct layer *l=&a->layers[kind];l->app=a;l->kind=kind;l->w=kind==2?320:640;l->h=kind==0?480:kind==1?40:58;
 l->surface=wl_compositor_create_surface(a->compositor);if(!l->surface)return -1;
 l->role=wl_proxy_marshal_flags(a->shell,0,&layer_surface_interface,1,0,NULL,l->surface,NULL,kind==0?0u:2u,"aurora-preview");if(!l->role)return -1;
 if(wl_proxy_add_listener(l->role,(void (**)(void))&listener,l)<0)return -1;
 wl_proxy_marshal_flags(l->role,0,NULL,1,0,kind==2?320u:0u,kind==0?0u:l->h);
 wl_proxy_marshal_flags(l->role,1,NULL,1,0,kind==0?15u:kind==1?13u:2u);
 wl_proxy_marshal_flags(l->role,2,NULL,1,0,kind==0?-1:kind==1?40:0);
 /* Visual preview only: empty input region avoids intercepting existing shell. */
 struct wl_region *region=wl_compositor_create_region(a->compositor);if(!region)return -1;
 wl_surface_set_input_region(l->surface,region);wl_region_destroy(region);wl_surface_commit(l->surface);return 0;
}
int main(int argc,char **argv){
 int probe=argc==2&&!strcmp(argv[1],"--probe");if(argc!=1&&!probe){fprintf(stderr,"usage: aurora-wayland-preview [--probe]\n");return 2;}
 struct app a={0};a.display=wl_display_connect(NULL);if(!a.display){fprintf(stderr,"No Wayland connection\n");return 1;}
 a.registry=wl_display_get_registry(a.display);if(!a.registry||wl_registry_add_listener(a.registry,&registry_listener,&a)<0||wl_display_roundtrip(a.display)<0)goto fail;
 if(!a.compositor||!a.shm||!a.shell){fprintf(stderr,"Required compositor, SHM or layer-shell global missing\n");goto fail;}
 if(probe){puts("Wayland compositor, SHM and layer-shell available");wl_display_disconnect(a.display);return 0;}
 palette_apply(0x9853e7,false);signal(SIGINT,on_signal);signal(SIGTERM,on_signal);
 for(unsigned i=0;i<3;i++)if(create_layer(&a,i)<0)goto fail;
 while(!stop){
  if(wl_display_dispatch_pending(a.display)<0){a.failed=1;break;}
  if(stop)break;
  int flushed=wl_display_flush(a.display);
  if(flushed<0&&errno!=EAGAIN){a.failed=1;break;}
  struct pollfd fd={.fd=wl_display_get_fd(a.display),.events=POLLIN|(flushed<0?POLLOUT:0)};
  int ready=poll(&fd,1,200);
  if(ready<0){if(errno==EINTR)continue;a.failed=1;break;}
  if(fd.revents&(POLLERR|POLLHUP|POLLNVAL)){a.failed=1;break;}
  if(fd.revents&POLLIN){if(wl_display_dispatch(a.display)<0){a.failed=1;break;}}
 }
 for(unsigned i=0;i<3;i++){struct layer *l=&a.layers[i];if(l->role)wl_proxy_marshal_flags(l->role,7,NULL,1,WL_MARSHAL_FLAG_DESTROY);if(l->surface)wl_surface_destroy(l->surface);}
 wl_display_flush(a.display);wl_display_disconnect(a.display);return a.failed?1:0;
 fail:wl_display_disconnect(a.display);return 1;
}
