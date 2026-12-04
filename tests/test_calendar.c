#define _POSIX_C_SOURCE 200809L
#include "calendar.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

int main(void)
{
    assert(calendar_days_in_month(2026, 12) == 31);
    assert(calendar_days_in_month(2024, 2) == 29);
    assert(calendar_days_in_month(2026, 2) == 28);
    assert(calendar_days_in_month(2026, 13) == 0);
    /* 2026-12-01 is a Tuesday (Monday=0). */
    assert(calendar_first_weekday(2026, 12) == 1);
    char dir[] = "/tmp/aurora-cal-XXXXXX";
    assert(mkdtemp(dir));
    setenv("XDG_DATA_HOME", dir, 1);
    assert(calendar_event_add(2026, 12, 4, "Release Aurora"));
    assert(calendar_event_add(2026, 12, 4, "Call Lucas"));
    assert(!calendar_event_add(2026, 2, 30, "Bad"));
    char titles[4][128];
    assert(calendar_events_for(2026, 12, 4, titles, 4) == 2);
    assert(!strcmp(titles[0], "Release Aurora"));
    assert(calendar_events_for(2026, 12, 5, titles, 4) == 0);
    puts("calendar ok");
    return 0;
}
