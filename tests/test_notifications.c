#include "notifications.h"
#include <assert.h>
int main(void){notification_store s={0};uint32_t a=notification_add(&s,0,"app","title","body",1000,10);assert(a&&s.count==1);assert(notification_add(&s,a,"app","changed","body",2000,10)==a);notification_expire(&s,11);assert(s.items[0].active);notification_expire(&s,12);assert(!s.items[0].active);for(int i=0;i<40;i++)notification_add(&s,0,"a","b","c",0,10);assert(s.count==NOTIFY_MAX);notification_clear(&s);assert(!s.count);return 0;}
