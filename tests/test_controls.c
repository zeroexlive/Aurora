#include "controls.h"
#include <assert.h>
#include <unistd.h>
#include <string.h>
#include <signal.h>
static void wait_result(controls*c){for(int i=0;i<500;i++){if(controls_poll(c))return;usleep(10000);}assert(!"worker timeout");}
int main(void){signal(SIGCHLD,SIG_IGN);controls c;controls_init(&c);assert(c.state.wifi==-1);assert(!controls_request(&c,9,0,-1));assert(!controls_request(&c,3,101,-1));assert(controls_request(&c,0,0,-1));assert(!controls_request(&c,0,0,-1));wait_result(&c);assert(c.state.wifi==1);assert(c.state.bluetooth==0);assert(c.state.volume==42);assert(c.state.brightness==65);assert(c.state.mute==0);assert(!strcmp(c.state.media,"Test song"));assert(controls_request(&c,3,55,-1));wait_result(&c);assert(c.state.volume==55);controls_close(&c);return 0;}
