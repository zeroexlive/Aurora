#include "controls.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <ctype.h>
#include <signal.h>
static bool readcmd(const char *cmd,char *buf,size_t n){FILE*f=popen(cmd,"r");if(!f)return false;bool ok=fgets(buf,(int)n,f)!=NULL;int r=pclose(f);if(!ok||r!=0)return false;buf[strcspn(buf,"\r\n")]=0;return true;}
static int percent(const char *s){const char*p=strchr(s,'%');if(!p)return -1;const char*q=p;while(q>s&&isdigit((unsigned char)q[-1]))q--;if(q==p)return -1;long v=strtol(q,NULL,10);return v>=0&&v<=150?(int)v:-1;}
static control_state snapshot(void){control_state s={-1,-1,-1,-1,-1,-1,"No media player"};char b[512];if(readcmd("LC_ALL=C timeout 2 nmcli radio wifi 2>/dev/null",b,sizeof b))s.wifi=!strcmp(b,"enabled")?1:!strcmp(b,"disabled")?0:-1;if(readcmd("LC_ALL=C timeout 2 bluetoothctl show 2>/dev/null | grep 'Powered:'",b,sizeof b))s.bluetooth=strstr(b,"yes")?1:strstr(b,"no")?0:-1;if(readcmd("LC_ALL=C timeout 2 pactl get-sink-volume @DEFAULT_SINK@ 2>/dev/null",b,sizeof b))s.volume=percent(b);if(readcmd("LC_ALL=C timeout 2 pactl get-sink-mute @DEFAULT_SINK@ 2>/dev/null",b,sizeof b))s.mute=strstr(b,"yes")?1:strstr(b,"no")?0:-1;if(readcmd("LC_ALL=C timeout 2 brightnessctl -m 2>/dev/null",b,sizeof b))s.brightness=percent(b);if(readcmd("LC_ALL=C timeout 2 playerctl metadata --format '{{title}}' 2>/dev/null",b,sizeof b))snprintf(s.media,sizeof s.media,"%.95s",b);if(readcmd("cat /sys/class/power_supply/BAT*/capacity 2>/dev/null",b,sizeof b)){int v=atoi(b);if(v>=0&&v<=100)s.battery=v;}return s;}
void controls_init(controls*c){*c=(controls){.fd=-1,.state={-1,-1,-1,-1,-1,-1,"Not queried"}};}
bool controls_request(controls*c,int a,int v,int xfd){if(c->busy||a<0||a>8||v<0||v>100)return false;int f[2];if(pipe(f))return false;pid_t pid=fork();if(pid<0){close(f[0]);close(f[1]);return false;}if(!pid){signal(SIGCHLD,SIG_DFL);close(f[0]);if(xfd>=0)close(xfd);char cmd[160]="";switch(a){case 1:snprintf(cmd,sizeof cmd,"timeout 3 nmcli radio wifi %s",v?"on":"off");break;case 2:snprintf(cmd,sizeof cmd,"timeout 3 bluetoothctl power %s",v?"on":"off");break;case 3:snprintf(cmd,sizeof cmd,"timeout 3 pactl set-sink-volume @DEFAULT_SINK@ %d%%",v);break;case 4:snprintf(cmd,sizeof cmd,"timeout 3 brightnessctl set %d%%",v<5?5:v);break;case 5:strcpy(cmd,"timeout 3 pactl set-sink-mute @DEFAULT_SINK@ toggle");break;case 6:strcpy(cmd,"timeout 3 playerctl play-pause");break;case 7:strcpy(cmd,"timeout 3 playerctl previous");break;case 8:strcpy(cmd,"timeout 3 playerctl next");break;}if(*cmd){int r=system(cmd);(void)r;}control_state s=snapshot();ssize_t n=write(f[1],&s,sizeof s);(void)n;close(f[1]);_exit(0);}close(f[1]);fcntl(f[0],F_SETFL,O_NONBLOCK);fcntl(f[0],F_SETFD,FD_CLOEXEC);c->fd=f[0];c->busy=true;return true;}
bool controls_poll(controls*c){if(!c->busy)return false;control_state s;ssize_t n=read(c->fd,&s,sizeof s);if(n<0&&(errno==EAGAIN||errno==EINTR))return false;if(n==(ssize_t)sizeof s)c->state=s;close(c->fd);c->fd=-1;c->busy=false;return true;}
void controls_close(controls*c){if(c->fd>=0)close(c->fd);c->fd=-1;c->busy=false;}
