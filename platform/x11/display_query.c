#include "display_query.h"

#include <dlfcn.h>
#include <stdlib.h>
#include <string.h>

/*
 * libXrandr development headers are not assumed. The runtime library
 * is loaded with dlopen and only the stable public ABI structures
 * needed for output geometry are declared here.
 */
typedef unsigned long rr_id;

typedef struct {
    Time timestamp;
    Time config_timestamp;
    int ncrtc;
    rr_id *crtcs;
    int noutput;
    rr_id *outputs;
    int nmode;
    void *modes;
} rr_resources;

typedef struct {
    Time timestamp;
    int x;
    int y;
    unsigned int width;
    unsigned int height;
    rr_id mode;
    unsigned short rotation;
    int noutput;
    rr_id *outputs;
    unsigned short rotations;
    int npossible;
    rr_id *possible;
} rr_crtc_info;

typedef struct {
    Time timestamp;
    rr_id crtc;
    char *name;
    int name_len;
    unsigned long mm_width;
    unsigned long mm_height;
    unsigned short connection;
    unsigned short subpixel_order;
    int ncrtc;
    rr_id *crtcs;
    int nclone;
    rr_id *clones;
    int nmode;
    int npreferred;
    rr_id *modes;
} rr_output_info;

typedef struct {
    void *handle;
    int (*query_extension)(Display *, int *, int *);
    rr_resources *(*get_resources)(Display *, Window);
    rr_crtc_info *(*get_crtc)(Display *, rr_resources *, rr_id);
    rr_output_info *(*get_output)(Display *, rr_resources *, rr_id);
    rr_id (*get_primary)(Display *, Window);
    void (*free_resources)(rr_resources *);
    void (*free_crtc)(rr_crtc_info *);
    void (*free_output)(rr_output_info *);
    bool tried;
    bool available;
} randr_api;

static randr_api randr;

static bool load_symbol(void *handle, const char *name, void *target)
{
    void *symbol = dlsym(handle, name);
    if (!symbol)
        return false;
    memcpy(target, &symbol, sizeof symbol);
    return true;
}

static bool load_randr(void)
{
    if (randr.tried)
        return randr.available;
    randr.tried = true;
    randr.handle = dlopen("libXrandr.so.2", RTLD_NOW | RTLD_LOCAL);
    if (!randr.handle)
        return false;
    bool ok =
        load_symbol(randr.handle, "XRRQueryExtension",
                    &randr.query_extension) &&
        load_symbol(randr.handle, "XRRGetCrtcInfo", &randr.get_crtc) &&
        load_symbol(randr.handle, "XRRGetOutputInfo",
                    &randr.get_output) &&
        load_symbol(randr.handle, "XRRFreeScreenResources",
                    &randr.free_resources) &&
        load_symbol(randr.handle, "XRRFreeCrtcInfo", &randr.free_crtc) &&
        load_symbol(randr.handle, "XRRFreeOutputInfo",
                    &randr.free_output);
    if (!load_symbol(randr.handle, "XRRGetScreenResourcesCurrent",
                     &randr.get_resources))
        ok = ok && load_symbol(randr.handle, "XRRGetScreenResources",
                               &randr.get_resources);
    /* Primary-output support is optional in older libXrandr. */
    load_symbol(randr.handle, "XRRGetOutputPrimary", &randr.get_primary);
    randr.available = ok;
    return ok;
}

static bool fallback_layout(Display *display, display_layout *layout)
{
    int screen = DefaultScreen(display);
    display_output output = {
        .x = 0,
        .y = 0,
        .width = DisplayWidth(display, screen),
        .height = DisplayHeight(display, screen),
        .mm_width = DisplayWidthMM(display, screen),
        .mm_height = DisplayHeightMM(display, screen),
        .primary = true,
    };
    return display_layout_normalize(&output, 1, layout);
}

bool display_query_x11(Display *display, Window root,
                       display_layout *layout)
{
    if (!display || !layout)
        return false;
    const char *override = getenv("AURORA_DISPLAY_LAYOUT");
    if (override && *override &&
        display_layout_parse(override, layout))
        return true;
    if (!load_randr())
        return fallback_layout(display, layout);
    int event_base = 0, error_base = 0;
    if (!randr.query_extension(display, &event_base, &error_base))
        return fallback_layout(display, layout);
    rr_resources *resources = randr.get_resources(display, root);
    if (!resources)
        return fallback_layout(display, layout);
    rr_id primary = randr.get_primary
                        ? randr.get_primary(display, root)
                        : 0;
    display_output outputs[DISPLAY_MAX_OUTPUTS];
    size_t count = 0;
    for (int i = 0; i < resources->noutput &&
                    count < DISPLAY_MAX_OUTPUTS;
         i++) {
        rr_id output_id = resources->outputs[i];
        rr_output_info *info =
            randr.get_output(display, resources, output_id);
        if (!info)
            continue;
        if (info->connection == 0 && info->crtc) {
            rr_crtc_info *crtc =
                randr.get_crtc(display, resources, info->crtc);
            if (crtc && crtc->mode && crtc->width && crtc->height) {
                outputs[count++] = (display_output){
                    .x = crtc->x,
                    .y = crtc->y,
                    .width = (int)crtc->width,
                    .height = (int)crtc->height,
                    .mm_width = (int)info->mm_width,
                    .mm_height = (int)info->mm_height,
                    .primary = output_id == primary,
                };
            }
            if (crtc)
                randr.free_crtc(crtc);
        }
        randr.free_output(info);
    }
    randr.free_resources(resources);
    if (!count ||
        !display_layout_normalize(outputs, count, layout))
        return fallback_layout(display, layout);
    return true;
}
