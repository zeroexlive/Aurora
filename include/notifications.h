#ifndef AURORA_NOTIFICATIONS_H
#define AURORA_NOTIFICATIONS_H
#include <stdbool.h>
#include <stdint.h>
#include <time.h>
#define NOTIFY_MAX 32
typedef struct { uint32_t id; char app[64],summary[128],body[256]; time_t expires; bool active; } notice;
typedef struct {notice items[NOTIFY_MAX]; unsigned count; uint32_t next; bool dnd; unsigned revision, incoming;} notification_store;
uint32_t notification_add(notification_store*,uint32_t,const char*,const char*,const char*,int,time_t);
bool notification_close(notification_store*,uint32_t);
void notification_expire(notification_store*,time_t);
void notification_clear(notification_store*);
void notification_start(notification_store*);
void notification_pump(void);
void notification_stop(void);
void notification_signal(uint32_t,unsigned);
#endif
