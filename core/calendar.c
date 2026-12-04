#define _POSIX_C_SOURCE 200809L
#include "calendar.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

int calendar_days_in_month(int year, int month)
{
    static const int days[] = {31, 28, 31, 30, 31, 30,
                               31, 31, 30, 31, 30, 31};
    if (month < 1 || month > 12)
        return 0;
    if (month == 2 &&
        ((year % 4 == 0 && year % 100 != 0) || year % 400 == 0))
        return 29;
    return days[month - 1];
}

int calendar_first_weekday(int year, int month)
{
    /* Sakamoto's algorithm, Sunday=0; convert to Monday=0. */
    static const int t[] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
    if (month < 3)
        year--;
    int sunday = (year + year / 4 - year / 100 + year / 400 +
                  t[month - 1] + 1) %
                 7;
    return (sunday + 6) % 7;
}

static bool events_path(char *out, size_t size, bool create_dir)
{
    const char *data = getenv("XDG_DATA_HOME");
    const char *home = getenv("HOME");
    char dir[PATH_MAX];
    int written;
    if (data && data[0] == '/')
        written = snprintf(dir, sizeof dir, "%s/aurora-native",
                           data);
    else if (home && home[0] == '/')
        written = snprintf(dir, sizeof dir,
                           "%s/.local/share/aurora-native", home);
    else
        return false;
    if (written < 0 || (size_t)written >= sizeof dir)
        return false;
    if (create_dir) {
        char copy[PATH_MAX];
        snprintf(copy, sizeof copy, "%s", dir);
        for (char *c = copy + 1; *c; c++)
            if (*c == '/') {
                *c = '\0';
                mkdir(copy, 0700);
                *c = '/';
            }
        mkdir(dir, 0700);
    }
    written = snprintf(out, size, "%.4000s/events", dir);
    return written > 0 && (size_t)written < size;
}

bool calendar_event_add(int year, int month, int day,
                        const char *title)
{
    if (!title || !*title || strlen(title) >= 128 ||
        strchr(title, '\n') || strchr(title, '\t') ||
        day < 1 || day > calendar_days_in_month(year, month))
        return false;
    char path[PATH_MAX];
    if (!events_path(path, sizeof path, true))
        return false;
    FILE *f = fopen(path, "a");
    if (!f)
        return false;
    fprintf(f, "%04d-%02d-%02d\t%s\n", year, month, day, title);
    return fclose(f) == 0;
}

size_t calendar_events_for(int year, int month, int day,
                           char titles[][128], size_t cap)
{
    char path[PATH_MAX];
    if (!events_path(path, sizeof path, false))
        return 0;
    FILE *f = fopen(path, "r");
    if (!f)
        return 0;
    char prefix[16];
    snprintf(prefix, sizeof prefix, "%04d-%02d-%02d\t", year, month,
             day);
    size_t count = 0;
    char line[256];
    while (count < cap && fgets(line, sizeof line, f)) {
        if (strncmp(line, prefix, strlen(prefix)))
            continue;
        line[strcspn(line, "\r\n")] = '\0';
        snprintf(titles[count++], 128, "%s",
                 line + strlen(prefix));
    }
    fclose(f);
    return count;
}
