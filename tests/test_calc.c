#include "calc.h"

#include <assert.h>
#include <math.h>
#include <stdio.h>

int main(void)
{
    double v;
    assert(calc_eval("2+3*4", &v) && v == 14);
    assert(calc_eval("(2+3)*4", &v) && v == 20);
    assert(calc_eval("2^10", &v) && v == 1024);
    assert(calc_eval("sqrt(144)+abs(-3)", &v) && v == 15);
    assert(calc_eval("10%3", &v) && v == 1);
    assert(calc_eval("-5+pi", &v) && fabs(v - -1.858407) < 1e-5);
    assert(!calc_eval("1/0", &v));
    assert(!calc_eval("2+", &v));
    assert(!calc_eval("hello", &v));
    assert(!calc_eval("", &v));
    puts("calc ok");
    return 0;
}
