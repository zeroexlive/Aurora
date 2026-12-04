#include "design_tokens.h"
#include "widgets.h"
#include "font.h"
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <sys/statvfs.h>
#include <stdlib.h>
static double now(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec+t.tv_nsec/1e9;}
void widgets_sample(widget_stats*s){double t=now();FILE*f=fopen("/proc/stat","r");unsigned long long a,b,c,d,e,g,h,i;if(f){if(fscanf(f,"cpu %llu %llu %llu %llu %llu %llu %llu %llu",&a,&b,&c,&d,&e,&g,&h,&i)==8){uint64_t total=a+b+c+d+e+g+h+i,idle=d+e;if(s->total&&total>s->total&&idle>=s->idle&&idle-s->idle<=total-s->total)s->cpu=(int)(100.0*(1.0-(double)(idle-s->idle)/(total-s->total)));else s->cpu=-1;s->total=total;s->idle=idle;}fclose(f);}else s->cpu=-1;
 f=fopen("/proc/meminfo","r");unsigned long long total=0,avail=0;bool got_avail=false;char line[512];if(f){while(fgets(line,sizeof line,f)){if(sscanf(line,"MemTotal: %llu",&a)==1)total=a;if(sscanf(line,"MemAvailable: %llu",&a)==1){avail=a;got_avail=true;}}fclose(f);}s->ram=total&&got_avail&&avail<=total?(int)(100.0*(total-avail)/total):-1;struct statvfs fs;s->disk=statvfs("/",&fs)==0&&fs.f_blocks&&fs.f_bfree<=fs.f_blocks?(int)(100.0*(fs.f_blocks-fs.f_bfree)/fs.f_blocks):-1;
 uint64_t rx=0,tx=0;f=fopen("/proc/net/dev","r");bool valid=false;if(f){while(fgets(line,sizeof line,f)){char *colon=strchr(line,':');if(!colon)continue;*colon=0;char name[64];if(sscanf(line,"%63s",name)!=1||!strcmp(name,"lo"))continue;if(sscanf(colon+1,"%llu %llu %llu %llu %llu %llu %llu %llu %llu",&a,&b,&c,&d,&e,&g,&h,&i,&total)==9){rx+=a;tx+=total;valid=true;}}fclose(f);}s->rx=s->tx=-1;if(valid&&s->last>0&&t>s->last&&rx>=s->bytes_rx&&tx>=s->bytes_tx){s->rx=(rx-s->bytes_rx)/(t-s->last);s->tx=(tx-s->bytes_tx)/(t-s->last);}s->bytes_rx=rx;s->bytes_tx=tx;s->last=valid?t:0;}
static unsigned long rgb(Display*d,unsigned v){Visual*vis=DefaultVisual(d,DefaultScreen(d));unsigned long masks[]={vis->red_mask,vis->green_mask,vis->blue_mask},p=0;for(int i=0;i<3;i++){unsigned long m=masks[i];if(!m)continue;unsigned sh=0;while(!(m&1)){m>>=1;sh++;}p|=((((v>>(16-8*i))&255)*m+127)/255)<<sh;}return p;}
static void ink(Display*d,GC gc,unsigned c){XSetForeground(d,gc,rgb(d,c));}
static void text_size(Display*d,Drawable w,GC gc,int x,int y,int size,unsigned c,const char*s){if(aurora_font_draw(d,w,x,y,size,c,s))return;ink(d,gc,c);XDrawString(d,w,gc,x,y,s,(int)strlen(s));}
static void text(Display*d,Drawable w,GC gc,int x,int y,unsigned c,const char*s){text_size(d,w,gc,x,y,13,c,s);}
static void card(Display*d,Drawable w,GC gc,int x,int y,int ww,int hh,unsigned c){ink(d,gc,c);int r=22;if(r>hh/2)r=hh/2;if(r>ww/2)r=ww/2;XFillRectangle(d,w,gc,x+r,y,ww-2*r,hh);XFillRectangle(d,w,gc,x,y+r,ww,hh-2*r);for(int i=0;i<4;i++)XFillArc(d,w,gc,x+(i%2)*(ww-2*r),y+(i/2)*(hh-2*r),2*r,2*r,0,360*64);}
static void gauge(Display*d,Drawable w,GC gc,int x,int y,int val,const char*name){ink(d,gc,AURORA_BORDER);XSetLineAttributes(d,gc,5,LineSolid,CapRound,JoinRound);XDrawArc(d,w,gc,x,y,48,48,0,360*64);if(val>=0){ink(d,gc,AURORA_PRIMARY);XDrawArc(d,w,gc,x,y,48,48,90*64,-val*360*64/100);}XSetLineAttributes(d,gc,0,LineSolid,CapButt,JoinMiter);char b[16];if(val>=0)snprintf(b,sizeof b,"%d%%",val);else strcpy(b,"--");text(d,w,gc,x+10,y+28,AURORA_INK,b);text(d,w,gc,x+10,y+65,AURORA_INK,name);}
static void rate(char*b,size_t n,double v){if(v<0)snprintf(b,n,"--");else if(v>=1048576)snprintf(b,n,"%.1f MiB/s",v/1048576);else snprintf(b,n,"%.1f KiB/s",v/1024);}
void widgets_draw(Display*d,Drawable w,GC gc,int width,int height,const widget_stats*s,bool lite)
{
    if (width < 340 || height < 480)
        return;
    time_t t = time(NULL);
    struct tm tm;
    if (!localtime_r(&t, &tm))
        return;
    char b[64];
    /* Reference-inspired hero clock + search pill, top center. */
    if (width >= 900) {
        strftime(b, sizeof b, "%H:%M", &tm);
        int mw = aurora_font_measure(d, 64, b);
        text_size(d, w, gc, (width - (mw > 0 ? mw : 170)) / 2, 120,
                  64, 0xffffff, b);
        strftime(b, sizeof b, "%A, %d %B", &tm);
        mw = aurora_font_measure(d, 16, b);
        text_size(d, w, gc, (width - (mw > 0 ? mw : 140)) / 2, 148,
                  16, 0xffffff, b);
        card(d, w, gc, width / 2 - 190, 164, 380, 38,
             AURORA_SURFACE);
        text(d, w, gc, width / 2 - 160, 188, AURORA_MUTED,
             "Search apps, files...");
    }
    if (width >= 1200 && !lite) {
        /* Flat bento row under the hero, like the reference. */
        int total = 150 + 16 + 330 + 16 + 250;
        int x = (width - total) / 2;
        int y = 224;
        card(d, w, gc, x, y, 150, 116, AURORA_PRIMARY);
        strftime(b, sizeof b, "%b", &tm);
        text(d, w, gc, x + 18, y + 28, 0xffffff, b);
        strftime(b, sizeof b, "%d", &tm);
        text_size(d, w, gc, x + 18, y + 76, 40, 0xffffff, b);
        strftime(b, sizeof b, "%a", &tm);
        text(d, w, gc, x + 18, y + 100, 0xffffff, b);
        x += 166;
        card(d, w, gc, x, y, 330, 116, AURORA_SURFACE);
        text(d, w, gc, x + 18, y + 22, AURORA_MUTED, "SYSTEM");
        gauge(d, w, gc, x + 36, y + 34, s->cpu, "CPU");
        gauge(d, w, gc, x + 141, y + 34, s->ram, "RAM");
        gauge(d, w, gc, x + 246, y + 34, s->disk, "Disk");
        x += 346;
        card(d, w, gc, x, y, 250, 116, AURORA_SURFACE);
        text(d, w, gc, x + 18, y + 22, AURORA_MUTED, "NETWORK");
        char r[32], q[32];
        rate(r, sizeof r, s->rx);
        rate(q, sizeof q, s->tx);
        snprintf(b, sizeof b, "Down %s", r);
        text(d, w, gc, x + 18, y + 52, AURORA_TEXT, b);
        snprintf(b, sizeof b, "Up   %s", q);
        text(d, w, gc, x + 18, y + 76, AURORA_TEXT, b);
        return;
    }
    int x = 24, y = 56;
    card(d, w, gc, x, y, 330, 100, AURORA_SURFACE);
    strftime(b, sizeof b, "%A, %d %B", &tm);
    text(d, w, gc, x + 18, y + 25, AURORA_MUTED, b);
    strftime(b, sizeof b, "%H:%M", &tm);
    text_size(d, w, gc, x + 18, y + 68, 34, AURORA_TEXT, b);
    y += 112;
    card(d, w, gc, x, y, 330, 116, AURORA_TONAL);
    text(d, w, gc, x + 18, y + 22, AURORA_INK, "SYSTEM OVERVIEW");
    gauge(d, w, gc, x + 36, y + 34, s->cpu, "CPU");
    gauge(d, w, gc, x + 141, y + 34, s->ram, "RAM");
    gauge(d, w, gc, x + 246, y + 34, s->disk, "Disk");
}
