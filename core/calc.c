#include "calc.h"

#include <ctype.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    const char *p;
    bool ok;
} parser;

static double parse_expr(parser *ps);

static void skip(parser *ps)
{
    while (isspace((unsigned char)*ps->p))
        ps->p++;
}

static double parse_atom(parser *ps)
{
    skip(ps);
    if (*ps->p == '(') {
        ps->p++;
        double v = parse_expr(ps);
        skip(ps);
        if (*ps->p != ')')
            ps->ok = false;
        else
            ps->p++;
        return v;
    }
    if (*ps->p == '-') {
        ps->p++;
        return -parse_atom(ps);
    }
    if (*ps->p == '+') {
        ps->p++;
        return parse_atom(ps);
    }
    if (!strncmp(ps->p, "sqrt", 4)) {
        ps->p += 4;
        double v = parse_atom(ps);
        if (v < 0)
            ps->ok = false;
        return sqrt(v < 0 ? 0 : v);
    }
    if (!strncmp(ps->p, "abs", 3)) {
        ps->p += 3;
        return fabs(parse_atom(ps));
    }
    if (!strncmp(ps->p, "pi", 2)) {
        ps->p += 2;
        return 3.14159265358979323846;
    }
    if (*ps->p == 'e' && !isalnum((unsigned char)ps->p[1])) {
        ps->p++;
        return 2.71828182845904523536;
    }
    char *end;
    double v = strtod(ps->p, &end);
    if (end == ps->p) {
        ps->ok = false;
        return 0;
    }
    ps->p = end;
    return v;
}

static double parse_power(parser *ps)
{
    double base = parse_atom(ps);
    skip(ps);
    if (*ps->p == '^') {
        ps->p++;
        return pow(base, parse_power(ps));
    }
    return base;
}

static double parse_term(parser *ps)
{
    double v = parse_power(ps);
    for (;;) {
        skip(ps);
        if (*ps->p == '*') {
            ps->p++;
            v *= parse_power(ps);
        } else if (*ps->p == '/') {
            ps->p++;
            double d = parse_power(ps);
            if (d == 0)
                ps->ok = false;
            else
                v /= d;
        } else if (*ps->p == '%') {
            ps->p++;
            double d = parse_power(ps);
            if (d == 0)
                ps->ok = false;
            else
                v = fmod(v, d);
        } else
            return v;
    }
}

static double parse_expr(parser *ps)
{
    double v = parse_term(ps);
    for (;;) {
        skip(ps);
        if (*ps->p == '+') {
            ps->p++;
            v += parse_term(ps);
        } else if (*ps->p == '-') {
            ps->p++;
            v -= parse_term(ps);
        } else
            return v;
    }
}

bool calc_eval(const char *expression, double *result)
{
    if (!expression || !*expression)
        return false;
    parser ps = {expression, true};
    double v = parse_expr(&ps);
    skip(&ps);
    if (!ps.ok || *ps.p || !isfinite(v))
        return false;
    *result = v;
    return true;
}
