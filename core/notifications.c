#include "notifications.h"
#include <stdio.h>
#include <string.h>
uint32_t notification_add(notification_store*s,uint32_t replace,const char*a,const char*t,const char*b,int ms,time_t now){unsigned i=0;for(;i<s->count;i++)if(s->items[i].id==replace&&s->items[i].active)break;uint32_t id=i<s->count?replace:0;if(!id){if(s->count==NOTIFY_MAX){if(s->items[NOTIFY_MAX-1].active)notification_signal(s->items[NOTIFY_MAX-1].id,4);}else s->count++;memmove(s->items+1,s->items,(s->count-1)*sizeof(notice));i=0;do { id=++s->next; }while(!id);}notice*n=&s->items[i];*n=(notice){.id=id,.active=true,.expires=ms==0?0:now+(ms<0?5:((long)ms+999)/1000)};snprintf(n->app,sizeof n->app,"%s",a);snprintf(n->summary,sizeof n->summary,"%s",t);snprintf(n->body,sizeof n->body,"%s",b);s->revision++;s->incoming=id;return id;}
bool notification_close(notification_store*s,uint32_t id){for(unsigned i=0;i<s->count;i++)if(s->items[i].id==id&&s->items[i].active){s->items[i].active=false;s->revision++;return true;}return false;}
void notification_expire(notification_store*s,time_t now){for(unsigned i=0;i<s->count;i++)if(s->items[i].active&&s->items[i].expires&&s->items[i].expires<=now){notification_close(s,s->items[i].id);notification_signal(s->items[i].id,1);}}
void notification_clear(notification_store*s){for(unsigned i=0;i<s->count;i++)if(s->items[i].active)notification_signal(s->items[i].id,2);s->count=0;s->revision++;}
#ifndef AURORA_GIO
void notification_start(notification_store*s){(void)s;}
void notification_pump(void){}
void notification_stop(void){}
void notification_signal(uint32_t id,unsigned reason){(void)id;(void)reason;}
#endif
