#include "display.h"

#include <stdlib.h>
#include <string.h>

static bool same_geometry(const display_output *a,
                          const display_output *b)
{
    return a->x == b->x && a->y == b->y &&
           a->width == b->width && a->height == b->height;
}

bool display_layout_normalize(const display_output *outputs, size_t count,
                              display_layout *layout)
{
    if (!outputs || !layout)
        return false;
    memset(layout, 0, sizeof *layout);
    for (size_t i = 0; i < count && layout->count < DISPLAY_MAX_OUTPUTS;
         i++) {
        const display_output *output = &outputs[i];
        if (output->width <= 0 || output->height <= 0 ||
            output->width > 32768 || output->height > 32768)
            continue;
        bool duplicate = false;
        for (size_t j = 0; j < layout->count; j++) {
            if (same_geometry(&layout->outputs[j], output)) {
                duplicate = true;
                if (output->primary)
                    layout->outputs[j].primary = true;
                if (layout->outputs[j].mm_width <= 0)
                    layout->outputs[j].mm_width = output->mm_width;
                if (layout->outputs[j].mm_height <= 0)
                    layout->outputs[j].mm_height = output->mm_height;
                break;
            }
        }
        if (!duplicate)
            layout->outputs[layout->count++] = *output;
    }
    if (!layout->count)
        return false;

    size_t primary = layout->count;
    for (size_t i = 0; i < layout->count; i++)
        if (layout->outputs[i].primary) {
            primary = i;
            break;
        }
    if (primary == layout->count) {
        primary = 0;
        for (size_t i = 0; i < layout->count; i++) {
            const display_output *output = &layout->outputs[i];
            if (output->x <= 0 && output->y <= 0 &&
                output->x + output->width > 0 &&
                output->y + output->height > 0) {
                primary = i;
                break;
            }
        }
    }
    layout->primary = primary;
    for (size_t i = 0; i < layout->count; i++)
        layout->outputs[i].primary = i == primary;

    int left = layout->outputs[0].x;
    int top = layout->outputs[0].y;
    int right = left + layout->outputs[0].width;
    int bottom = top + layout->outputs[0].height;
    for (size_t i = 1; i < layout->count; i++) {
        const display_output *output = &layout->outputs[i];
        if (output->x < left)
            left = output->x;
        if (output->y < top)
            top = output->y;
        if (output->x + output->width > right)
            right = output->x + output->width;
        if (output->y + output->height > bottom)
            bottom = output->y + output->height;
    }
    layout->union_x = left;
    layout->union_y = top;
    layout->union_width = right - left;
    layout->union_height = bottom - top;
    return true;
}

static bool parse_int(const char **cursor, int *value)
{
    char *end = NULL;
    long parsed = strtol(*cursor, &end, 10);
    if (end == *cursor || parsed < -32768 || parsed > 32768)
        return false;
    *value = (int)parsed;
    *cursor = end;
    return true;
}

bool display_layout_parse(const char *text, display_layout *layout)
{
    if (!text || !*text)
        return false;
    display_output outputs[DISPLAY_MAX_OUTPUTS];
    size_t count = 0;
    const char *cursor = text;
    while (*cursor) {
        if (count >= DISPLAY_MAX_OUTPUTS)
            return false;
        display_output output = {0};
        if (!parse_int(&cursor, &output.width) || *cursor++ != 'x' ||
            !parse_int(&cursor, &output.height))
            return false;
        if (*cursor == '+' || *cursor == '-') {
            if (!parse_int(&cursor, &output.x))
                return false;
            if (*cursor != '+' && *cursor != '-')
                return false;
            if (!parse_int(&cursor, &output.y))
                return false;
        }
        if (*cursor == '@') {
            cursor++;
            if (!parse_int(&cursor, &output.mm_width) ||
                *cursor++ != 'x' ||
                !parse_int(&cursor, &output.mm_height))
                return false;
        }
        if (*cursor == '*') {
            output.primary = true;
            cursor++;
        }
        outputs[count++] = output;
        if (*cursor == ',') {
            cursor++;
            if (!*cursor)
                return false;
        } else if (*cursor) {
            return false;
        }
    }
    return display_layout_normalize(outputs, count, layout);
}

bool display_layout_equal(const display_layout *a,
                          const display_layout *b)
{
    if (!a || !b || a->count != b->count || a->primary != b->primary)
        return false;
    for (size_t i = 0; i < a->count; i++) {
        const display_output *left = &a->outputs[i];
        const display_output *right = &b->outputs[i];
        if (!same_geometry(left, right) ||
            left->mm_width != right->mm_width ||
            left->mm_height != right->mm_height ||
            left->primary != right->primary)
            return false;
    }
    return true;
}

const display_output *display_primary(const display_layout *layout)
{
    if (!layout || !layout->count || layout->primary >= layout->count)
        return NULL;
    return &layout->outputs[layout->primary];
}

int display_output_dpi(const display_output *output)
{
    if (!output || output->mm_width <= 0 || output->mm_height <= 0)
        return 0;
    double dpi_x = output->width * 25.4 / output->mm_width;
    double dpi_y = output->height * 25.4 / output->mm_height;
    double dpi = (dpi_x + dpi_y) / 2.0;
    if (dpi < 24 || dpi > 1200)
        return 0;
    return (int)(dpi + 0.5);
}

int display_scale_percent(int dpi)
{
    if (dpi <= 0)
        return 100;
    int percent = dpi * 100 / 96;
    int bucket = ((percent + 12) / 25) * 25;
    if (bucket < 100)
        bucket = 100;
    if (bucket > 250)
        bucket = 250;
    return bucket;
}

void display_output_panel_strut_at(const display_output *output,
                                   int panel_height, bool bottom,
                                   const display_layout *layout,
                                   unsigned long strut[12])
{
    memset(strut, 0, 12 * sizeof *strut);
    if (!output || panel_height <= 0)
        return;
    if (bottom) {
        int union_bottom = layout ? layout->union_y +
                                        layout->union_height
                                  : output->y + output->height;
        int value = union_bottom - (output->y + output->height) +
                    panel_height;
        if (value < 0)
            value = 0;
        strut[3] = (unsigned long)value;
        strut[10] = (unsigned long)(output->x > 0 ? output->x : 0);
        strut[11] =
            (unsigned long)(output->x + output->width - 1);
        return;
    }
    int top = output->y + panel_height;
    if (top < 0)
        top = 0;
    strut[2] = (unsigned long)top;
    strut[8] = (unsigned long)(output->x > 0 ? output->x : 0);
    strut[9] = (unsigned long)(output->x + output->width - 1);
}

void display_panel_strut(const display_layout *layout, int panel_height,
                         unsigned long strut[12])
{
    display_output_panel_strut_at(display_primary(layout),
                                  panel_height, false, layout, strut);
}

void display_panel_strut_at(const display_layout *layout,
                            int panel_height, bool bottom,
                            unsigned long strut[12])
{
    display_output_panel_strut_at(display_primary(layout),
                                  panel_height, bottom, layout,
                                  strut);
}

void display_output_panel_strut(const display_output *output,
                                int panel_height,
                                unsigned long strut[12])
{
    display_output_panel_strut_at(output, panel_height, false, NULL,
                                  strut);
}

void display_dock_strut(const display_layout *layout, int dock_width,
                        int dock_height, int bottom_margin,
                        unsigned long strut[12])
{
    memset(strut, 0, 12 * sizeof *strut);
    const display_output *primary = display_primary(layout);
    if (!primary || dock_width <= 0 || dock_height <= 0)
        return;
    if (dock_width > primary->width)
        dock_width = primary->width;
    int dock_x = primary->x + (primary->width - dock_width) / 2;
    int union_bottom = layout->union_y + layout->union_height;
    int primary_bottom = primary->y + primary->height;
    int bottom = union_bottom - primary_bottom + dock_height +
                 bottom_margin;
    if (bottom < 0)
        bottom = 0;
    strut[3] = (unsigned long)bottom;
    strut[10] = (unsigned long)(dock_x > 0 ? dock_x : 0);
    strut[11] = (unsigned long)(dock_x + dock_width - 1);
}
