#ifndef AURORA_CONTROLS_H
#define AURORA_CONTROLS_H
#include <stdbool.h>
typedef struct { int wifi, bluetooth, volume, mute, brightness, battery; char media[96]; } control_state;
typedef struct { int fd; control_state state; bool busy; } controls;
void controls_init(controls *c);
bool controls_request(controls *c,int action,int value,int xfd);
bool controls_poll(controls *c);
void controls_close(controls *c);
/* action: 0 refresh, 1 wifi, 2 bluetooth, 3 volume, 4 brightness, 5 mute, 6 play/pause, 7 previous, 8 next */
#endif
