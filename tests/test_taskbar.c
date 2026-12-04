#include "taskbar.h"

#include <assert.h>
#include <stdio.h>

int main(void)
{
    int x, w;
    /* Wide panel: buttons after workspace pills, before clock. */
    assert(taskbar_button_rect(1920, 3, 0, &x, &w));
    assert(x == TASKBAR_X && w == 135);
    assert(taskbar_button_rect(1920, 3, 2, &x, &w));
    assert(x + w <= 1920 / 2 - 124);
    assert(taskbar_hit(1920, 3, TASKBAR_X + 5) == 0);
    assert(taskbar_hit(1920, 3, TASKBAR_X + 141 + 5) == 1);
    assert(taskbar_hit(1920, 3, 100) == -1);
    assert(taskbar_hit(1920, 3, 1900) == -1);

    /* Many windows shrink buttons but stay usable. */
    assert(taskbar_button_rect(1920, 8, 0, &x, &w));
    assert(w == 47); /* icon-only when crowded */

    /* Narrow panels get no taskbar rather than overlap. */
    assert(!taskbar_button_rect(900, 2, 0, &x, &w));
    assert(taskbar_hit(900, 2, 500) == -1);
    assert(!taskbar_button_rect(1920, 0, 0, &x, &w));
    assert(!taskbar_button_rect(1920, 2, 2, &x, &w));

    puts("taskbar geometry tests passed");
    return 0;
}
