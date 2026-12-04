#ifndef AURORA_NOTIFICATIONS_H
#define AURORA_NOTIFICATIONS_H

#include <stdbool.h>
#include <stdint.h>
#include <time.h>

#define NOTIFY_MAX 32
#define NOTIFY_ACTIONS_MAX 4

typedef struct {
    uint32_t id;
    char app[64];
    char summary[128];
    char body[256];
    char icon[128];
    char sender[128];
    char action_ids[NOTIFY_ACTIONS_MAX][64];
    char action_labels[NOTIFY_ACTIONS_MAX][64];
    unsigned action_count;
    unsigned urgency; /* 0 low, 1 normal, 2 critical */
    bool resident;
    bool transient;
    time_t expires;
    bool active;
} notice;

typedef struct {
    notice items[NOTIFY_MAX];
    unsigned count;
    uint32_t next;
    bool dnd;
    unsigned revision;
    uint32_t incoming;
    bool history_loading;
} notification_store;

typedef struct {
    const char *icon;
    const char *sender;
    const char *const *actions; /* id,label pairs, NULL-terminated */
    unsigned urgency;
    bool resident;
    bool transient;
} notification_options;

uint32_t notification_add(notification_store *store, uint32_t replace,
                          const char *app, const char *summary,
                          const char *body, int timeout_ms, time_t now);
uint32_t notification_add_full(notification_store *store,
                               uint32_t replace, const char *app,
                               const char *summary, const char *body,
                               int timeout_ms, time_t now,
                               const notification_options *options);
bool notification_close(notification_store *store, uint32_t id);
void notification_expire(notification_store *store, time_t now);
void notification_clear(notification_store *store);
/* Strip simple markup tags and decode basic entities in place. */
void notification_strip_markup(char *text);

void notification_start(notification_store *store);
void notification_pump(void);
void notification_stop(void);
void notification_signal(uint32_t id, unsigned reason);
void notification_action_signal(uint32_t id, const char *action_key);

#endif
