#ifndef AURORA_CALC_H
#define AURORA_CALC_H

#include <stdbool.h>

/* Evaluate + - * / % ^ parentheses, sqrt/abs, pi/e. */
bool calc_eval(const char *expression, double *result);

#endif
