#define _GNU_SOURCE
/* Aurora Files: native X11 browser. No shell interpolation or permanent delete. */
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <unistd.h>
#include "design_tokens.h"
#include "fileops.h"
#include "media.h"
#include "ui_scale.h"
#include <png.h>
#include <stdint.h>
typedef struct {char *name; bool dir; bool marked; uint32_t *thumb; int thumb_state;} Entry;
static Entry *items; static size_t count,offset; static int selected=-1,anchor=-1;
static char path[PATH_MAX], status[256], query[256], edit[256], clip[64][PATH_MAX]; static size_t clip_count;
static bool hidden,grid=true,cut; static char tabs[8][PATH_MAX]; static int tab_count=1,tab_active; static int mode; /* 1 search, 2 mkdir, 3 rename, 4 trash confirm */
static Display *d; static Window w; static GC gc; static XFontStruct *font; static Atom close_atom; static int width=900,height=560,scale=100;
static const char *places[]={"Home","Desktop","Documents","Downloads","Pictures","Music","Videos"};
static void msg(const char*s){snprintf(status,sizeof status,"%s",s);}
static void err(void){msg(strerror(errno));}
static int join(char*out,const char*a,const char*b){int n=snprintf(out,PATH_MAX,"%s%s%s",a,strcmp(a,"/")?"/":"",b);if(n<0||n>=PATH_MAX){errno=ENAMETOOLONG;return -1;}return 0;}
static int cmp(const void*a,const void*b){const Entry*x=a,*y=b;return x->dir!=y->dir?(x->dir?-1:1):strcasecmp(x->name,y->name);}
static void clear(void){for(size_t i=0;i<count;i++){free(items[i].name);free(items[i].thumb);}free(items);items=NULL;count=0;selected=-1;offset=0;}
static bool matches(const char*s){size_t n=strlen(query);if(!n)return true;for(;*s;s++)if(!strncasecmp(s,query,n))return true;return false;}
static void scan(void){DIR *dir=opendir(path);if(!dir){err();return;}clear();struct dirent *e;while((e=readdir(dir))){if(!strcmp(e->d_name,".")||!strcmp(e->d_name,"..")||(!hidden&&e->d_name[0]=='.')||!matches(e->d_name))continue;if(count>=10000){msg("Directory limited to 10000 entries");break;}char p[PATH_MAX];struct stat st;if(join(p,path,e->d_name))continue;char *name=strdup(e->d_name);if(!name){msg("Out of memory");break;}Entry *n=realloc(items,(count+1)*sizeof *n);if(!n){free(name);msg("Out of memory");break;}items=n;items[count++]=(Entry){name,stat(p,&st)==0&&S_ISDIR(st.st_mode),false,NULL,0};}closedir(dir);if(count)qsort(items,count,sizeof *items,cmp);}
static void go(const char*p){char resolved[PATH_MAX];if(!realpath(p,resolved)){err();return;}DIR *dir=opendir(resolved);if(!dir){err();return;}closedir(dir);snprintf(path,sizeof path,"%s",resolved);snprintf(tabs[tab_active],PATH_MAX,"%s",resolved);query[0]=0;msg("");scan();}
static void up(void){char p[PATH_MAX];snprintf(p,sizeof p,"%s",path);char *s=strrchr(p,'/');if(s==p)s[1]=0;else if(s)*s=0;go(p);}
static bool chosen(char *p){return selected>=0&&(size_t)selected<count&&!join(p,path,items[selected].name);}
static void run(const char *cmd,const char *arg,const char *arg2){pid_t p=fork();if(!p){close(ConnectionNumber(d));if(arg2)execlp(cmd,cmd,arg,arg2,(char*)NULL);else execlp(cmd,cmd,arg,(char*)NULL);_exit(127);}if(p<0)err();}
static void open_item(void){char p[PATH_MAX];if(!chosen(p))return;if(items[selected].dir)go(p);else run("xdg-open",p,NULL);}
static bool valid(const char*s){return *s&&strcmp(s,".")&&strcmp(s,"..")&&!strchr(s,'/');}
/* Exclusive destination; copy regular files only, no symlink following. */
static int copy_file(const char*src,const char*dst){int in=open(src,O_RDONLY|O_NOFOLLOW|O_NONBLOCK);if(in<0)return -1;struct stat st;if(fstat(in,&st)||!S_ISREG(st.st_mode)){close(in);errno=EINVAL;return -1;}int out=open(dst,O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW,st.st_mode&0777);if(out<0){close(in);return -1;}char buf[65536];int rc=0;ssize_t n;while((n=read(in,buf,sizeof buf))>0){ssize_t off=0;while(off<n){ssize_t z=write(out,buf+off,(size_t)(n-off));if(z<=0){rc=-1;break;}off+=z;}if(rc)break;}if(n<0)rc=-1;if(close(out))rc=-1;close(in);if(rc){int e=errno;unlink(dst);errno=e;}return rc;}
static void draw(void);
static void paste_progress(const char *path,size_t done,void *data){(void)path;(void)data;snprintf(status,sizeof status,"Copying... %zu items",done);draw();}
static void paste(void){if(!clip_count){msg("Copy or cut items first");return;}size_t done=0,conflicts=0,failed=0;for(size_t i=0;i<clip_count;i++){char dst[PATH_MAX];if(join(dst,path,strrchr(clip[i],'/')+1)){failed++;continue;}bool ok=cut?fileops_move(clip[i],dst,paste_progress,NULL):fileops_copy(clip[i],dst,paste_progress,NULL);if(ok)done++;else if(errno==EEXIST)conflicts++;else failed++;}if(cut&&done)clip_count=0;snprintf(status,sizeof status,"Pasted %zu, %zu conflicts (not overwritten), %zu failed",done,conflicts,failed);scan();}
static void begin(int m){mode=m;edit[0]=0;if(m==3&&selected>=0)snprintf(edit,sizeof edit,"%s",items[selected].name);}
#ifndef RENAME_NOREPLACE
#define RENAME_NOREPLACE 1
#endif
/* renameat2 wrapper: musl has no libc declaration, use the syscall. */
static int rename_noreplace(const char *src,const char *dst){
#ifdef SYS_renameat2
 return (int)syscall(SYS_renameat2,AT_FDCWD,src,AT_FDCWD,dst,RENAME_NOREPLACE);
#else
 (void)src;(void)dst;errno=ENOSYS;return -1;
#endif
}
static void apply(void){char src[PATH_MAX],dst[PATH_MAX];int m=mode;mode=0;if(m==1){snprintf(query,sizeof query,"%s",edit);scan();return;}if(m==4){if(chosen(src)){run("gio","trash",src);msg("Trash requested; refresh to check result");}return;}if(!valid(edit)||join(dst,path,edit)){msg("Invalid name");return;}if(m==2){if(mkdir(dst,0755))err();else msg("Folder created");}else if(m==3&&chosen(src)){/* Linux no-replace rename via renameat2 */if(rename_noreplace(src,dst))err();else msg("Renamed");}scan();}
static int sc(int v){return aurora_scale_px(scale,v);}
static void fill(int x,int y,int a,int b,unsigned long c){if(a<=0||b<=0)return;XSetForeground(d,gc,c);XFillRectangle(d,w,gc,sc(x),sc(y),(unsigned)sc(a),(unsigned)sc(b));}
static void text(int x,int y,const char*s,unsigned long c,int limit){char b[512];size_t n=strlen(s);if(limit<0)limit=0;if(n>(size_t)limit)n=(size_t)limit;if(n>=sizeof b)n=sizeof b-1;for(size_t i=0;i<n;i++)b[i]=(unsigned char)s[i]<32?'?':s[i];XSetForeground(d,gc,c);XDrawString(d,w,gc,sc(x),sc(y),b,(int)n);}
static void button(int x,int y,int a,const char*s){fill(x,y,a,30,AURORA_SURFACE);text(x+8,y+20,s,AURORA_TEXT,40);}
static int cols(void){int c=(width-180)/142;return grid?(c>0?c:1):1;}
static int rows(void){int r=(height-133)/(grid?90:28);return r>0?r:1;}
static size_t capacity(void){return (size_t)cols()*rows();}
static bool is_png(const char*n){size_t l=strlen(n);return l>4&&!strcasecmp(n+l-4,".png");}
static void load_thumb(Entry*e){e->thumb_state=2;char p[PATH_MAX];if(join(p,path,e->name))return;struct stat st;if(stat(p,&st)||st.st_size>16*1024*1024)return;FILE*f=fopen(p,"rb");if(!f)return;png_structp png=png_create_read_struct(PNG_LIBPNG_VER_STRING,NULL,NULL,NULL);png_infop info=png?png_create_info_struct(png):NULL;if(!png||!info){fclose(f);return;}if(setjmp(png_jmpbuf(png))){png_destroy_read_struct(&png,&info,NULL);fclose(f);free(e->thumb);e->thumb=NULL;return;}png_init_io(png,f);png_read_info(png,info);png_uint_32 w,h;int depth,type;png_get_IHDR(png,info,&w,&h,&depth,&type,NULL,NULL,NULL);if(!w||!h||w>8192||h>8192){png_destroy_read_struct(&png,&info,NULL);fclose(f);return;}png_set_expand(png);png_set_strip_16(png);png_set_add_alpha(png,0xff,PNG_FILLER_AFTER);png_set_bgr(png);png_read_update_info(png,info);e->thumb=calloc(42*32,sizeof(uint32_t));if(!e->thumb){png_destroy_read_struct(&png,&info,NULL);fclose(f);return;}png_bytep row=malloc(png_get_rowbytes(png,info));for(png_uint_32 y=0;y<h;y++){png_read_row(png,row,NULL);int ty=(int)(y*32/h);for(int tx=0;tx<42;tx++){png_uint_32 sx=(png_uint_32)(tx*w/42);memcpy(&e->thumb[ty*42+tx],row+sx*4,4);}}free(row);png_destroy_read_struct(&png,&info,NULL);fclose(f);e->thumb_state=1;}
static void draw(void){fill(0,0,width,height,AURORA_SHADOW);fill(0,0,width,45,AURORA_BG);text(16,28,"AURORA FILES",AURORA_TEXT,50);button(166,7,58,"Up");button(230,7,70,"Refresh");button(306,7,75,grid?"List":"Grid");button(387,7,82,hidden?"Hide dot":"Show dot");button(475,7,76,"Search");button(557,7,80,"New dir");button(643,7,80,"Rename");button(729,7,65,"Trash");for(int i=0;i<tab_count;i++){int tw=(width-24)/tab_count;fill(12+i*tw,54,tw-2,30,i==tab_active?AURORA_PRIMARY:AURORA_SURFACE);const char*base=strrchr(tabs[i],'/');text(20+i*tw,74,base&&base[1]?base+1:tabs[i],AURORA_TEXT,tw/7-2);}fill(12,92,145,height-130,AURORA_BG);text(22,112,"PLACES",AURORA_MUTED,20);for(int i=0;i<7;i++){fill(20,124+i*34,129,28,AURORA_SURFACE);text(28,143+i*34,places[i],AURORA_TEXT,18);}media_mount mounts[4];size_t mount_count=media_list(mounts,4);for(size_t i=0;i<mount_count;i++){int y=124+(7+(int)i)*34;if(y+28>height-40)break;fill(20,y,129,28,AURORA_TONAL);text(28,y+19,mounts[i].name,AURORA_TEXT,18);}for(size_t j=0;j<capacity()&&offset+j<count;j++){size_t i=offset+j;int x=170+(int)(j%(size_t)cols())*142,y=94+(int)(j/(size_t)cols())*(grid?90:28);fill(x,y,grid?134:width-182,grid?82:25,items[i].marked||(int)i==selected?AURORA_PRIMARY:AURORA_BG);if(grid){if(!items[i].dir&&is_png(items[i].name)){if(!items[i].thumb_state)load_thumb(&items[i]);if(items[i].thumb_state==1&&items[i].thumb){XImage*img=XCreateImage(d,DefaultVisual(d,DefaultScreen(d)),24,ZPixmap,0,(char*)items[i].thumb,42,32,32,42*4);if(img){XPutImage(d,w,gc,img,0,0,sc(x+45),sc(y+10),42,32);img->data=NULL;XDestroyImage(img);}}else fill(x+45,y+10,42,32,0x83a9e4);}else{fill(x+45,y+10,42,32,items[i].dir?AURORA_TONAL:0x83a9e4);if(items[i].dir)fill(x+45,y+5,20,10,AURORA_TONAL);}text(x+8,y+67,items[i].name,AURORA_TEXT,17);}else{text(x+8,y+17,items[i].dir?"DIR":"FILE",AURORA_MUTED,5);text(x+58,y+17,items[i].name,AURORA_TEXT,(width-240)/7);}}char b[512];snprintf(b,sizeof b,"%.120s | %zu items | %.100s | Ctrl+C/X/V copy/cut/paste | %.200s",path,count,query[0]?query:"All",status);text(16,height-13,b,AURORA_MUTED,(width-20)/7);if(mode){fill(170, height/2-55,width-190,100,AURORA_SURFACE);text(184,height/2-29,mode==1?"Search this folder":mode==2?"New folder name":mode==3?"Rename (no overwrite)":"Move selected item to Trash? Enter confirms",AURORA_TEXT,80);text(184,height/2+5,edit,AURORA_TEXT,(width-220)/7);text(184,height/2+30,"Enter / Esc",AURORA_MUTED,40);}XFlush(d);}
static void key(XKeyEvent *e){KeySym k;char b[32];int n=XLookupString(e,b,sizeof b,&k,NULL);if(mode){if(k==XK_Escape)mode=0;else if(k==XK_Return)apply();else if(k==XK_BackSpace){size_t l=strlen(edit);if(l)edit[l-1]=0;}else if(mode!=4&&n>0&&!(e->state&ControlMask)){size_t l=strlen(edit);if(l+(size_t)n<sizeof edit){memcpy(edit+l,b,(size_t)n);edit[l+n]=0;}}return;}if((e->state&ControlMask)&&k==XK_a){for(size_t i=0;i<count;i++)items[i].marked=true;snprintf(status,sizeof status,"%zu selected",count);}
else if((e->state&ControlMask)&&(k==XK_c||k==XK_x)){clip_count=0;for(size_t i=0;i<count&&clip_count<64;i++)if(items[i].marked&&!join(clip[clip_count],path,items[i].name))clip_count++;if(!clip_count&&selected>=0&&(size_t)selected<count&&!join(clip[0],path,items[selected].name))clip_count=1;if(clip_count){cut=k==XK_x;snprintf(status,sizeof status,"%s %zu item(s)",cut?"Cut":"Copied",clip_count);}}else if((e->state&ControlMask)&&k==XK_t){if(tab_count<8){snprintf(tabs[tab_count],PATH_MAX,"%s",path);tab_active=tab_count++;go(path);}}
else if((e->state&ControlMask)&&k==XK_w){if(tab_count>1){for(int i=tab_active;i<tab_count-1;i++)snprintf(tabs[i],PATH_MAX,"%s",tabs[i+1]);tab_count--;if(tab_active>=tab_count)tab_active=tab_count-1;go(tabs[tab_active]);}}
else if((e->state&ControlMask)&&k==XK_Tab){tab_active=(tab_active+1)%tab_count;go(tabs[tab_active]);}
else if((e->state&ControlMask)&&k==XK_v)paste();else if((e->state&ControlMask)&&k==XK_f)begin(1);else if(k==XK_Return)open_item();else if(k==XK_BackSpace)up();else if(k==XK_F2&&selected>=0)begin(3);else if(k==XK_Delete&&selected>=0)begin(4);else if(k==XK_F5)scan();else if(k==XK_Page_Down&&offset+capacity()<count)offset+=capacity();else if(k==XK_Page_Up)offset=offset>capacity()?offset-capacity():0;}
int main(int argc,char**argv){if(argc==4&&!strcmp(argv[1],"--test-copy")){return copy_file(argv[2],argv[3])?1:0;}d=XOpenDisplay(NULL);if(!d){fprintf(stderr,"X11 display required\n");return 1;}int s=DefaultScreen(d);scale=aurora_ui_scale_percent(d);w=XCreateSimpleWindow(d,RootWindow(d,s),30,30,sc(width),sc(height),0,0,AURORA_BG);XClassHint hint={"aurora-files","AuroraFiles"};XSetClassHint(d,w,&hint);XStoreName(d,w,"Aurora Files");XSizeHints sh={.flags=PMinSize,.min_width=sc(810),.min_height=sc(350)};XSetWMNormalHints(d,w,&sh);close_atom=XInternAtom(d,"WM_DELETE_WINDOW",False);XSetWMProtocols(d,w,&close_atom,1);gc=XCreateGC(d,w,0,NULL);font=XLoadQueryFont(d,"7x13");if(font)XSetFont(d,gc,font->fid);XSelectInput(d,w,ExposureMask|KeyPressMask|ButtonPressMask|StructureNotifyMask);const char*home=getenv("HOME");strcpy(path,"/");go(argc>1?argv[1]:home?home:"/");XMapWindow(d,w);Time last=0;int lastsel=-1;for(;;){XEvent e;XNextEvent(d,&e);if(e.type==ClientMessage&&(Atom)e.xclient.data.l[0]==close_atom)break;if(e.type==DestroyNotify)break;while(waitpid(-1,NULL,WNOHANG)>0){}if(e.type==ConfigureNotify){width=aurora_logical_px(scale,e.xconfigure.width);height=aurora_logical_px(scale,e.xconfigure.height);offset=0;}else if(e.type==KeyPress)key(&e.xkey);else if(e.type==ButtonPress&&!mode){int x=aurora_logical_px(scale,e.xbutton.x),y=aurora_logical_px(scale,e.xbutton.y);if(e.xbutton.button==4)offset=offset>capacity()?offset-capacity():0;else if(e.xbutton.button==5){if(offset+capacity()<count)offset+=capacity();}else if(e.xbutton.button==1){if(y<45){if(x>=166&&x<224)up();else if(x>=230&&x<300)scan();else if(x>=306&&x<381){grid=!grid;offset=0;}else if(x>=387&&x<469){hidden=!hidden;scan();}else if(x>=475&&x<551)begin(1);else if(x>=557&&x<637)begin(2);else if(x>=643&&x<723&&selected>=0)begin(3);else if(x>=729&&x<794&&selected>=0)begin(4);}else if(y>=54&&y<84&&x>=12){int i=(x-12)/((width-24)/tab_count);if(i>=0&&i<tab_count){tab_active=i;go(tabs[i]);}}
else if(x<157&&y>=124){int i=(y-124)/34;char p[PATH_MAX];if(i<7){if(home){if(!i)go(home);else if(!join(p,home,places[i]))go(p);}}else{media_mount mounts[4];size_t mount_count=media_list(mounts,4);if((size_t)(i-7)<mount_count)go(mounts[i-7].path);}}else if(x>=170&&y>=94&&y<94+rows()*(grid?90:28)){int col=grid?(x-170)/142:0;size_t i=offset+(size_t)((y-94)/(grid?90:28))*cols()+col;if(col<cols()&&i<count){if(e.xbutton.state&ControlMask){items[i].marked=!items[i].marked;selected=(int)i;anchor=(int)i;}else if((e.xbutton.state&ShiftMask)&&anchor>=0){size_t lo=anchor<(int)i?(size_t)anchor:i,hi=anchor<(int)i?i:(size_t)anchor;for(size_t j=0;j<count;j++)items[j].marked=j>=lo&&j<=hi;selected=(int)i;}else{for(size_t j=0;j<count;j++)items[j].marked=false;selected=(int)i;anchor=(int)i;if(lastsel==selected&&e.xbutton.time-last<400){open_item();lastsel=-1;}else lastsel=selected;last=e.xbutton.time;}}}}}draw();}clear();if(font)XFreeFont(d,font);XFreeGC(d,gc);XCloseDisplay(d);return 0;}
