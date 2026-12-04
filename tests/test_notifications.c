#define _POSIX_C_SOURCE 200809L
#include "notification_history.h"
#include "notifications.h"

#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

int main(void)
{
    char dir[] = "/tmp/aurora-notify-XXXXXX";
    assert(mkdtemp(dir));
    setenv("XDG_DATA_HOME", dir, 1);
    notification_store s = {0};
    uint32_t a =
        notification_add(&s, 0, "app", "title", "body", 1000, 10);
    assert(a && s.count == 1);
    assert(notification_add(&s, a, "app", "changed", "body", 2000,
                            10) == a);
    notification_expire(&s, 11);
    assert(s.items[0].active);
    notification_expire(&s, 12);
    assert(!s.items[0].active);
    for (int i = 0; i < 40; i++)
        notification_add(&s, 0, "a", "b", "c", 0, 10);
    assert(s.count == NOTIFY_MAX);

    /* Persistent history: reload into a fresh store. */
    notification_store restored = {0};
    size_t loaded = notification_history_load(&restored);
    assert(loaded > 0 && restored.count == loaded);
    assert(loaded == NOTIFY_MAX);
    assert(!strcmp(restored.items[loaded - 1].summary, "b"));

    notification_clear(&s);
    assert(!s.count);
    notification_store after_clear = {0};
    assert(notification_history_load(&after_clear) == 0);
    return 0;
}
