#include "settings.h"
#include "palette.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>
#include <limits.h>
#include <strings.h>
static bool valid(const char*k,const char*v){
 if(!strcmp(k,"theme"))return !strcmp(v,"light")||!strcmp(v,"dark");
 if(!strcmp(k,"accent"))return palette_accent_valid(v);
 if(!strcmp(k,"profile"))return !strcmp(v,"lite")||!strcmp(v,"balanced")||!strcmp(v,"ultra");
 if(!strcmp(k,"wallpaper"))return !strcmp(v,"fill")||!strcmp(v,"fit")||!strcmp(v,"stretch")||!strcmp(v,"center")||!strcmp(v,"solid")||!strcmp(v,"gradient");
 if(!strcmp(k,"motion"))return !strcmp(v,"on")||!strcmp(v,"off");
 if(!strcmp(k,"widgets")||!strcmp(k,"desktop-icons")||!strcmp(k,"dnd")||!strcmp(k,"toolkit-integration")||!strcmp(k,"key-repeat")||!strcmp(k,"dock-autohide")||!strcmp(k,"taskbar")||!strcmp(k,"notification-history"))return !strcmp(v,"on")||!strcmp(v,"off");
 if(!strcmp(k,"screensaver"))return !strcmp(v,"off")||!strcmp(v,"5")||!strcmp(v,"10")||!strcmp(v,"30");
 if(!strcmp(k,"pointer-speed"))return !strcmp(v,"slow")||!strcmp(v,"normal")||!strcmp(v,"fast");
 if(!strcmp(k,"idle-action"))return !strcmp(v,"off")||!strcmp(v,"suspend");
 if(!strcmp(k,"panel-position"))return !strcmp(v,"top")||!strcmp(v,"bottom");
 if(!strcmp(k,"dock-size"))return !strcmp(v,"small")||!strcmp(v,"normal")||!strcmp(v,"large");
 if(!strcmp(k,"panel-clock"))return !strcmp(v,"24h")||!strcmp(v,"12h");
 if(!strcmp(k,"keyboard-layout")){const char*ok[]={"us","ir","de","fr","es","ru","ara","tr",NULL};for(int i=0;ok[i];i++)if(!strcmp(v,ok[i]))return true;return false;}
 if(!strcmp(k,"screensaver-mode"))return !strcmp(v,"off")||!strcmp(v,"clock");
 if(!strcmp(k,"wallpaper-slideshow"))return !strcmp(v,"off")||!strcmp(v,"5")||!strcmp(v,"15")||!strcmp(v,"30")||!strcmp(v,"60");
 if(!strcmp(k,"gtk-theme")||!strcmp(k,"icon-theme")||!strcmp(k,"cursor-theme")){
  size_t n=strlen(v);if(!n||n>96||!strcmp(v,".")||!strcmp(v,".."))return false;
  for(const char*p=v;*p;p++){bool ok=(*p>='A'&&*p<='Z')||(*p>='a'&&*p<='z')||(*p>='0'&&*p<='9')||*p==' '||*p=='.'||*p=='_'||*p=='-'||*p=='+';if(!ok)return false;}
  return true;
 }
 if(!strcmp(k,"font")){
  size_t n=strlen(v);if(!n||n>128)return false;
  for(const char*p=v;*p;p++){bool ok=(*p>='A'&&*p<='Z')||(*p>='a'&&*p<='z')||(*p>='0'&&*p<='9')||*p==' '||*p=='.'||*p=='_'||*p=='-'||*p==','||*p=='+';if(!ok)return false;}
  return true;
 }
 if(!strcmp(k,"wallpaper-path")){
  size_t n=strlen(v);if(n<5||n>=SETTINGS_VALUE_MAX||v[0]!='/')return false;
  for(const char*p=v;*p;p++)if((unsigned char)*p<32||*p==127)return false;
  const char*dot=strrchr(v,'.');if(!dot)return false;
  return !strcasecmp(dot,".png")||!strcasecmp(dot,".jpg")||!strcasecmp(dot,".jpeg");
 }
 return false;
}
static int directory(void){
 const char *base=getenv("XDG_CONFIG_HOME"),*home=getenv("HOME");char path[PATH_MAX];
 if(!base||base[0]!='/'){if(!home||home[0]!='/')return -1;int n=snprintf(path,sizeof path,"%s/.config",home);if(n<0||(size_t)n>=sizeof path)return -1;base=path;}
 if(mkdir(base,0700)&&errno!=EEXIST)return -1;
 int parent=open(base,O_RDONLY|O_DIRECTORY|O_CLOEXEC);if(parent<0)return -1;
 if(mkdirat(parent,"aurora-native",0700)&&errno!=EEXIST){close(parent);return -1;}
 int fd=openat(parent,"aurora-native",O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);close(parent);struct stat st;
 if(fd<0)return -1;
 if(fstat(fd,&st)||st.st_uid!=getuid()||(st.st_mode&077)){close(fd);return -1;}return fd;
}
static bool key_ok(const char*k){return !strcmp(k,"motion")||!strcmp(k,"theme")||!strcmp(k,"accent")||!strcmp(k,"profile")||!strcmp(k,"wallpaper")||!strcmp(k,"widgets")||!strcmp(k,"desktop-icons")||!strcmp(k,"dnd")||!strcmp(k,"toolkit-integration")||!strcmp(k,"gtk-theme")||!strcmp(k,"icon-theme")||!strcmp(k,"cursor-theme")||!strcmp(k,"font")||!strcmp(k,"screensaver")||!strcmp(k,"pointer-speed")||!strcmp(k,"key-repeat")||!strcmp(k,"idle-action")||!strcmp(k,"wallpaper-path")||!strcmp(k,"panel-position")||!strcmp(k,"dock-size")||!strcmp(k,"dock-autohide")||!strcmp(k,"panel-clock")||!strcmp(k,"taskbar")||!strcmp(k,"wallpaper-slideshow")||!strcmp(k,"screensaver-mode")||!strcmp(k,"keyboard-layout")||!strcmp(k,"notification-history");}
bool settings_read(const char*k,char*out,size_t cap){
 if(!key_ok(k)||cap<2)return false;
 int d=directory();if(d<0)return false;int f=openat(d,k,O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC);close(d);if(f<0)return false;
 struct stat st;char b[SETTINGS_VALUE_MAX];ssize_t n=-1;if(!fstat(f,&st)&&S_ISREG(st.st_mode)&&st.st_uid==getuid()&&!(st.st_mode&077))n=read(f,b,sizeof b-1);close(f);
 if(n<=0||n>=(ssize_t)sizeof b-1)return false;
 b[n]=0;if(b[n-1]=='\n')b[--n]=0;if(strlen(b)!=(size_t)n||!valid(k,b)||(size_t)n>=cap)return false;memcpy(out,b,(size_t)n+1);return true;
}
bool settings_write(const char*k,const char*v){
 if(!valid(k,v))return false;
 int d=directory();if(d<0)return false;char tmp[64];int f=-1;
 for(unsigned i=0;i<100;i++){snprintf(tmp,sizeof tmp,".tmp-%ld-%u",(long)getpid(),i);f=openat(d,tmp,O_WRONLY|O_CREAT|O_EXCL|O_CLOEXEC,0600);if(f>=0||errno!=EEXIST)break;}
 if(f<0){close(d);return false;}size_t len=strlen(v);bool ok=write(f,v,len)==(ssize_t)len&&write(f,"\n",1)==1&&fsync(f)==0;
 if(close(f))ok=false;
 if(ok)ok=renameat(d,tmp,d,k)==0;
 if(!ok)unlinkat(d,tmp,0);
 close(d);return ok;
}

bool settings_valid(const char *key, const char *value)
{
    return key_ok(key) && valid(key, value);
}

static bool settings_remove(const char *key)
{
    int d = directory();
    if (d < 0)
        return false;
    bool ok = unlinkat(d, key, 0) == 0 || errno == ENOENT;
    close(d);
    return ok;
}

bool settings_apply(const char *const *keys,
                    const char *const *values, size_t count)
{
    if (!keys || !values || count == 0 ||
        count > SETTINGS_TRANSACTION_MAX)
        return false;
    for (size_t i = 0; i < count; i++)
        if (!settings_valid(keys[i], values[i]))
            return false;

    char previous[SETTINGS_TRANSACTION_MAX][SETTINGS_VALUE_MAX];
    bool existed[SETTINGS_TRANSACTION_MAX];
    for (size_t i = 0; i < count; i++)
        existed[i] =
            settings_read(keys[i], previous[i], sizeof previous[i]);

    for (size_t i = 0; i < count; i++) {
        if (settings_write(keys[i], values[i]))
            continue;
        /* Roll back earlier keys in reverse order. */
        for (size_t j = i; j-- > 0;) {
            if (existed[j])
                settings_write(keys[j], previous[j]);
            else
                settings_remove(keys[j]);
        }
        return false;
    }

    /* Record schema version (best effort, not part of rollback). */
    int d = directory();
    if (d >= 0) {
        int f = openat(d, "schema-version",
                       O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0600);
        if (f >= 0) {
            char text[8];
            int n = snprintf(text, sizeof text, "%d\n",
                             SETTINGS_SCHEMA_VERSION);
            if (write(f, text, (size_t)n) < 0) {
            }
            close(f);
        }
        close(d);
    }
    return true;
}
