#ifndef AURORA_DISPLAY_H
#define AURORA_DISPLAY_H

#include <stdbool.h>
#include <stddef.h>

#define DISPLAY_MAX_OUTPUTS 8

typedef struct {
    int x;
    int y;
    int width;
    int height;
    int mm_width;
    int mm_height;
    bool primary;
} display_output;

typedef struct {
    display_output outputs[DISPLAY_MAX_OUTPUTS];
    size_t count;
    size_t primary;
    int union_x;
    int union_y;
    int union_width;
    int union_height;
} display_layout;

/*
 * Normalize raw outputs: drop invalid geometry, deduplicate clones
 * with identical geometry, choose exactly one primary (explicit flag,
 * else the output containing 0,0, else the first), and compute the
 * union bounds. Returns false when no usable output remains.
 */
bool display_layout_normalize(const display_output *outputs, size_t count,
                              display_layout *layout);

/*
 * Parse a test/layout override such as
 * "1920x1080+0+0@527x296,1280x1024+1920+0*"
 * where @MMxMM is physical size and * marks the primary output.
 */
bool display_layout_parse(const char *text, display_layout *layout);

bool display_layout_equal(const display_layout *a,
                          const display_layout *b);
const display_output *display_primary(const display_layout *layout);

/* Average horizontal/vertical DPI, or 0 when physical size is unknown. */
int display_output_dpi(const display_output *output);

/* Nearest 25% scale bucket from 100% to 250%; unknown DPI is 100%. */
int display_scale_percent(int dpi);

/*
 * EWMH _NET_WM_STRUT_PARTIAL values for a top panel and bottom dock
 * anchored to the primary output. Ranges are in root coordinates.
 */
void display_panel_strut(const display_layout *layout, int panel_height,
                         unsigned long strut[12]);
/* Panel strut for any output, for per-output panels. */
void display_output_panel_strut(const display_output *output,
                                int panel_height,
                                unsigned long strut[12]);
/* Bottom-anchored panel variants. */
void display_panel_strut_at(const display_layout *layout,
                            int panel_height, bool bottom,
                            unsigned long strut[12]);
void display_output_panel_strut_at(const display_output *output,
                                   int panel_height, bool bottom,
                                   const display_layout *layout,
                                   unsigned long strut[12]);
void display_dock_strut(const display_layout *layout, int dock_width,
                        int dock_height, int bottom_margin,
                        unsigned long strut[12]);

#endif
