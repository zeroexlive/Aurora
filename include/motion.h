#ifndef AURORA_MOTION_H
#define AURORA_MOTION_H
#include <stdbool.h>
#include <stdint.h>
typedef struct { double from, to; uint64_t start; unsigned duration; } motion;
uint64_t motion_now(void);
double motion_value(const motion *m, uint64_t now);
bool motion_active(const motion *m, uint64_t now);
void motion_target(motion *m, double target, uint64_t now, unsigned duration);
#endif
