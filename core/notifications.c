#include "notifications.h"
#include "notification_history.h"

#include <stdio.h>
#include <string.h>

void notification_strip_markup(char *text)
{
    char *read = text, *write = text;
    while (*read) {
        if (*read == '<') {
            char *close = strchr(read, '>');
            if (close) {
                read = close + 1;
                continue;
            }
        }
        if (*read == '&') {
            static const struct {
                const char *entity;
                char replacement;
            } entities[] = {
                {"&amp;", '&'}, {"&lt;", '<'}, {"&gt;", '>'},
                {"&quot;", '"'}, {"&apos;", '\''},
            };
            bool matched = false;
            for (size_t i = 0;
                 i < sizeof entities / sizeof *entities; i++) {
                size_t len = strlen(entities[i].entity);
                if (!strncmp(read, entities[i].entity, len)) {
                    *write++ = entities[i].replacement;
                    read += len;
                    matched = true;
                    break;
                }
            }
            if (matched)
                continue;
        }
        *write++ = *read++;
    }
    *write = '\0';
}

uint32_t notification_add_full(notification_store *store,
                               uint32_t replace, const char *app,
                               const char *summary, const char *body,
                               int timeout_ms, time_t now,
                               const notification_options *options)
{
    unsigned index = 0;
    for (; index < store->count; index++)
        if (store->items[index].id == replace &&
            store->items[index].active)
            break;
    uint32_t id = index < store->count ? replace : 0;
    if (!id) {
        if (store->count == NOTIFY_MAX) {
            if (store->items[NOTIFY_MAX - 1].active)
                notification_signal(store->items[NOTIFY_MAX - 1].id, 4);
        } else {
            store->count++;
        }
        memmove(store->items + 1, store->items,
                (store->count - 1) * sizeof(notice));
        index = 0;
        do {
            id = ++store->next;
        } while (!id);
    }
    notice *item = &store->items[index];
    *item = (notice){
        .id = id,
        .active = true,
        .urgency = 1,
        .expires = timeout_ms == 0
                       ? 0
                       : now + (timeout_ms < 0
                                    ? 5
                                    : ((long)timeout_ms + 999) / 1000),
    };
    snprintf(item->app, sizeof item->app, "%s", app ? app : "");
    snprintf(item->summary, sizeof item->summary, "%s",
             summary ? summary : "");
    snprintf(item->body, sizeof item->body, "%s", body ? body : "");
    notification_strip_markup(item->summary);
    notification_strip_markup(item->body);
    if (options) {
        if (options->icon)
            snprintf(item->icon, sizeof item->icon, "%s",
                     options->icon);
        if (options->sender)
            snprintf(item->sender, sizeof item->sender, "%s",
                     options->sender);
        item->urgency = options->urgency > 2 ? 2 : options->urgency;
        item->resident = options->resident;
        item->transient = options->transient;
        if (options->actions) {
            for (size_t i = 0;
                 options->actions[i] && options->actions[i + 1] &&
                 item->action_count < NOTIFY_ACTIONS_MAX;
                 i += 2) {
                snprintf(item->action_ids[item->action_count],
                         sizeof item->action_ids[0], "%s",
                         options->actions[i]);
                snprintf(item->action_labels[item->action_count],
                         sizeof item->action_labels[0], "%s",
                         options->actions[i + 1]);
                item->action_count++;
            }
        }
    }
    if (item->resident)
        item->expires = 0;
    store->revision++;
    store->incoming = id;
    if (!store->history_loading && !replace)
        notification_history_append(item, now);
    return id;
}

uint32_t notification_add(notification_store *store, uint32_t replace,
                          const char *app, const char *summary,
                          const char *body, int timeout_ms, time_t now)
{
    return notification_add_full(store, replace, app, summary, body,
                                 timeout_ms, now, NULL);
}

bool notification_close(notification_store *store, uint32_t id)
{
    for (unsigned i = 0; i < store->count; i++) {
        if (store->items[i].id == id && store->items[i].active) {
            store->items[i].active = false;
            store->revision++;
            return true;
        }
    }
    return false;
}

void notification_expire(notification_store *store, time_t now)
{
    for (unsigned i = 0; i < store->count; i++) {
        notice *item = &store->items[i];
        if (item->active && item->expires && item->expires <= now) {
            uint32_t id = item->id;
            notification_close(store, id);
            notification_signal(id, 1);
        }
    }
}

void notification_clear(notification_store *store)
{
    for (unsigned i = 0; i < store->count; i++)
        if (store->items[i].active)
            notification_signal(store->items[i].id, 2);
    store->count = 0;
    store->revision++;
    notification_history_clear();
}

#ifndef AURORA_GIO
void notification_start(notification_store *store) { (void)store; }
void notification_pump(void) {}
void notification_stop(void) {}
void notification_signal(uint32_t id, unsigned reason)
{
    (void)id;
    (void)reason;
}
void notification_action_signal(uint32_t id, const char *action_key)
{
    (void)id;
    (void)action_key;
}
#endif
