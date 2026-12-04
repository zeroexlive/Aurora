#ifndef AURORA_CALENDAR_H
#define AURORA_CALENDAR_H

#include <stdbool.h>
#include <stddef.h>

int calendar_days_in_month(int year, int month); /* month 1-12 */
/* Weekday of the 1st, Monday=0 .. Sunday=6. */
int calendar_first_weekday(int year, int month);

/* Events stored as "YYYY-MM-DD<TAB>title" lines, private file. */
bool calendar_event_add(int year, int month, int day,
                        const char *title);
size_t calendar_events_for(int year, int month, int day,
                           char titles[][128], size_t cap);

#endif
