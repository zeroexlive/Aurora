#include "motion.h"
#include <assert.h>
#include <math.h>
int main(void){motion m={.to=40};motion_target(&m,48,100,180);assert(motion_active(&m,100));assert(motion_value(&m,100)==40);assert(motion_value(&m,190)==44);assert(motion_value(&m,280)==48);assert(!motion_active(&m,280));motion_target(&m,40,190,180);assert(motion_value(&m,190)==44);assert(motion_value(&m,370)==40);motion_target(&m,48,400,0);assert(motion_value(&m,400)==48);assert(!motion_active(&m,400));return 0;}
