#include "motion.h"
#include <time.h>
uint64_t motion_now(void){struct timespec t;if(clock_gettime(CLOCK_MONOTONIC,&t))return 0;return (uint64_t)t.tv_sec*1000+(uint64_t)t.tv_nsec/1000000;}
bool motion_active(const motion*m,uint64_t now){return m->duration&&m->from!=m->to&&(now<m->start||now-m->start<m->duration);}
double motion_value(const motion*m,uint64_t now){if(!motion_active(m,now))return m->to;double t=now<=m->start?0:(double)(now-m->start)/m->duration;double e=t*t*(3-2*t);return m->from+(m->to-m->from)*e;}
void motion_target(motion*m,double target,uint64_t now,unsigned duration){double current=motion_value(m,now);*m=(motion){.from=current,.to=target,.start=now,.duration=duration};}
