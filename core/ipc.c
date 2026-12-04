#define _GNU_SOURCE
#include "ipc.h"
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <poll.h>
#include <time.h>
#include <sys/types.h>
int ipc_path(char *out,size_t cap){
 const char *base=getenv("AURORA_IPC_RUNTIME"); if(!base||!*base)base=getenv("XDG_RUNTIME_DIR"); char dir[256]; struct stat st;
 if(!base||!*base||stat(base,&st)||st.st_uid!=getuid()||!S_ISDIR(st.st_mode)||(st.st_mode&077)) {errno=EPERM;return -1;}
 int n=snprintf(dir,sizeof dir,"%s/aurora-native",base);if(n<0||(size_t)n>=sizeof dir){errno=ENAMETOOLONG;return -1;}
 if(mkdir(dir,0700)&&errno!=EEXIST)return -1;
 if(lstat(dir,&st)||!S_ISDIR(st.st_mode)||st.st_uid!=getuid()||(st.st_mode&077)){errno=EPERM;return -1;}
 n=snprintf(out,cap,"%s/control.sock",dir);if(n<0||(size_t)n>=cap){errno=ENAMETOOLONG;return -1;}return 0;
}
static int endpoint(const char *path,int server){
 struct sockaddr_un a={.sun_family=AF_UNIX}; if(strlen(path)>=sizeof a.sun_path){errno=ENAMETOOLONG;return -1;}strcpy(a.sun_path,path);
 int fd=socket(AF_UNIX,SOCK_STREAM|SOCK_CLOEXEC,0);if(fd<0)return -1;struct timeval t={.tv_sec=1};setsockopt(fd,SOL_SOCKET,SO_RCVTIMEO,&t,sizeof t);setsockopt(fd,SOL_SOCKET,SO_SNDTIMEO,&t,sizeof t);
 if(server){mode_t old=umask(077);int r=bind(fd,(struct sockaddr*)&a,sizeof a);umask(old);if(r<0){close(fd);return -1;}if(listen(fd,8)<0){int e=errno;close(fd);unlink(path);errno=e;return -1;}}
 else if(connect(fd,(struct sockaddr*)&a,sizeof a)<0){close(fd);return -1;}
 return fd;
}
int ipc_peer_is_self(int fd){
 struct ucred cred; socklen_t len=sizeof cred;
 if(getsockopt(fd,SOL_SOCKET,SO_PEERCRED,&cred,&len))return 0;
 return cred.uid==getuid();
}
int ipc_listen(const char *path){
 struct stat st;
 if(lstat(path,&st)==0){
  /* Never follow or replace a symlink or foreign file. */
  if(!S_ISSOCK(st.st_mode)||st.st_uid!=getuid()){errno=EPERM;return -1;}
  int probe=endpoint(path,0);
  if(probe>=0){close(probe);errno=EADDRINUSE;return -1;}
  if(errno!=ECONNREFUSED)return -1;
  unlink(path); /* stale socket from a crashed instance */
 }
 return endpoint(path,1);
}int ipc_connect(const char *path){return endpoint(path,0);}
static long long monotonic_ms(void){struct timespec t;if(clock_gettime(CLOCK_MONOTONIC,&t))return -1;return (long long)t.tv_sec*1000+t.tv_nsec/1000000;}
int ipc_read(int fd,char *out,size_t cap){
 size_t n=0;long long start=monotonic_ms();if(start<0)return -1;
 while(n+1<cap){long long now=monotonic_ms();if(now<0||now-start>=1000)return -1;
  struct pollfd p={.fd=fd,.events=POLLIN};int ready=poll(&p,1,(int)(1000-(now-start)));
  if(ready<0&&errno==EINTR)continue;
  if(ready<=0||!(p.revents&POLLIN))return -1;
  char c;ssize_t r=recv(fd,&c,1,MSG_DONTWAIT);if(r<0&&(errno==EINTR||errno==EAGAIN))continue;
  if(r<=0||c==0)return -1;
  if(c=='\n'){out[n]=0;return 0;}out[n++]=c;
 }return -1;
}
int ipc_write(int fd,const char *s){size_t n=strlen(s);while(n){ssize_t r=send(fd,s,n,MSG_NOSIGNAL);if(r<0&&errno==EINTR)continue;if(r<=0)return -1;s+=r;n-=(size_t)r;}return 0;}
