#include "display.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
    display_layout layout;
    assert(display_layout_parse(
        "1280x800+0+0@286x179,1280x800+1280+0@286x179*",
        &layout));
    assert(layout.count == 2);
    assert(layout.primary == 1);
    assert(layout.union_width == 2560);
    assert(layout.union_height == 800);
    const display_output *primary = display_primary(&layout);
    assert(primary && primary->x == 1280);
    int dpi = display_output_dpi(primary);
    assert(dpi >= 112 && dpi <= 116);
    assert(display_scale_percent(dpi) == 125);
    assert(display_scale_percent(96) == 100);
    assert(display_scale_percent(192) == 200);
    assert(display_scale_percent(0) == 100);

    unsigned long strut[12];
    display_panel_strut(&layout, 36, strut);
    assert(strut[2] == 36);
    assert(strut[8] == 1280);
    assert(strut[9] == 2559);
    display_output_panel_strut(&layout.outputs[0], 36, strut);
    assert(strut[2] == 36);
    assert(strut[8] == 0);
    assert(strut[9] == 1279);
    display_panel_strut_at(&layout, 36, true, strut);
    assert(strut[3] == 36);
    assert(strut[10] == 1280);
    assert(strut[11] == 2559);
    assert(strut[2] == 0);
    display_output_panel_strut_at(&layout.outputs[0], 36, true,
                                  &layout, strut);
    assert(strut[3] == 36);
    assert(strut[10] == 0);
    assert(strut[11] == 1279);
    display_dock_strut(&layout, 350, 82, 8, strut);
    assert(strut[3] == 90);
    assert(strut[10] == 1745);
    assert(strut[11] == 2094);

    /* Clones collapse and primary falls back to the output at 0,0. */
    display_output clones[] = {
        {1280, 0, 1280, 800, 0, 0, false},
        {0, 0, 1280, 800, 0, 0, false},
        {0, 0, 1280, 800, 300, 190, false},
        {0, 0, 0, 800, 0, 0, false},
    };
    assert(display_layout_normalize(clones, 4, &layout));
    assert(layout.count == 2);
    assert(layout.primary == 1);
    assert(layout.outputs[1].mm_width == 300);

    display_layout same;
    assert(display_layout_parse("1280x800+1280+0,1280x800+0+0@300x190",
                                &same));
    assert(display_layout_equal(&layout, &same));
    assert(!display_layout_parse("1280x800+0", &same));
    assert(!display_layout_parse("", &same));

    puts("display tests passed");
    return 0;
}
