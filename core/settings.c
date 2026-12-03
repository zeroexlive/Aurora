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
static bool valid(const char*k,const char*v){
 if(!strcmp(k,"theme"))return !strcmp(v,"light")||!strcmp(v,"dark");
 if(!strcmp(k,"accent"))return palette_accent_valid(v);
 if(!strcmp(k,"profile"))return !strcmp(v,"lite")||!strcmp(v,"balanced")||!strcmp(v,"ultra");
 if(!strcmp(k,"wallpaper"))return !strcmp(v,"fill")||!strcmp(v,"fit")||!strcmp(v,"stretch")||!strcmp(v,"center");
 if(!strcmp(k,"motion"))return !strcmp(v,"on")||!strcmp(v,"off");
 if(!strcmp(k,"widgets")||!strcmp(k,"dnd")||!strcmp(k,"toolkit-integration"))return !strcmp(v,"on")||!strcmp(v,"off");
 if(!strcmp(k,"gtk-theme")||!strcmp(k,"icon-theme")||!strcmp(k,"cursor-theme")){
  if(!*v)return false;
  for(const char*p=v;*p;p++){bool ok=(*p>='A'&&*p<='Z')||(*p>='a'&&*p<='z')||(*p>='0'&&*p<='9')||*p=='.'||*p=='_'||*p=='-';if(!ok)return false;}
  return true;
 }
 if(!strcmp(k,"font")){
  if(!*v)return false;
  for(const char*p=v;*p;p++){bool ok=(*p>='A'&&*p<='Z')||(*p>='a'&&*p<='z')||(*p>='0'&&*p<='9')||*p==' '||*p=='.'||*p=='_'||*p=='-';if(!ok)return false;}
  return true;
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
static bool key_ok(const char*k){return !strcmp(k,"motion")||!strcmp(k,"theme")||!strcmp(k,"accent")||!strcmp(k,"profile")||!strcmp(k,"wallpaper")||!strcmp(k,"widgets")||!strcmp(k,"dnd")||!strcmp(k,"toolkit-integration")||!strcmp(k,"gtk-theme")||!strcmp(k,"icon-theme")||!strcmp(k,"cursor-theme")||!strcmp(k,"font");}
bool settings_read(const char*k,char*out,size_t cap){
 if(!key_ok(k)||cap<2)return false;
 int d=directory();if(d<0)return false;int f=openat(d,k,O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC);close(d);if(f<0)return false;
 struct stat st;char b[32];ssize_t n=-1;if(!fstat(f,&st)&&S_ISREG(st.st_mode)&&st.st_uid==getuid()&&!(st.st_mode&077))n=read(f,b,sizeof b-1);close(f);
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
