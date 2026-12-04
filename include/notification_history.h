#ifndef AURORA_NOTIFICATION_HISTORY_H
#define AURORA_NOTIFICATION_HISTORY_H

#include "notifications.h"

#include <stdbool.h>
#include <stddef.h>

/*
 * Persistent notification history: bounded private log
 * (timestamp, app, summary, body) surviving shell restarts.
 * Transient notices are never recorded.
 */

#define NOTIFICATION_HISTORY_MAX 200

bool notification_history_append(const notice *item, time_t now);
size_t notification_history_load(notification_store *store);
bool notification_history_clear(void);

#endif
