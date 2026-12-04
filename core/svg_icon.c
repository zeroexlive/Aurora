/*
 * SVG icon rasterization via librsvg (dlopen) + Cairo.
 *
 * librsvg development headers are not assumed: the few entry
 * points used are declared here and resolved at runtime from
 * librsvg-2.so.2. Without librsvg or Cairo support compiled in,
 * svg_icon_render() returns false and callers fall back.
 */
#include "svg_icon.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#ifdef AURORA_HAVE_CAIRO
#include <cairo.h>
#include <dlfcn.h>

/* Minimal librsvg ABI (stable since 2.46 for these symbols). */
typedef struct RsvgHandle RsvgHandle;
typedef struct {
    double x, y, width, height;
} RsvgRectangle;
typedef RsvgHandle *(*rsvg_new_from_file_fn)(const char *, void **);
typedef int (*rsvg_render_document_fn)(RsvgHandle *, cairo_t *,
                                       const RsvgRectangle *,
                                       void **);
typedef void (*rsvg_get_intrinsic_fn)(RsvgHandle *, int *, double *,
                                      int *, double *, int *,
                                      RsvgRectangle *);
typedef void (*g_object_unref_fn)(void *);
typedef void (*g_error_free_fn)(void *);

static void *rsvg_library;
static rsvg_new_from_file_fn rsvg_new_from_file_p;
static rsvg_render_document_fn rsvg_render_document_p;
static rsvg_get_intrinsic_fn rsvg_get_intrinsic_p;
static g_object_unref_fn g_object_unref_p;
static g_error_free_fn g_error_free_p;
static bool rsvg_tried;

static bool load_rsvg(void)
{
    if (rsvg_tried)
        return rsvg_library != NULL;
    rsvg_tried = true;
    rsvg_library = dlopen("librsvg-2.so.2", RTLD_NOW | RTLD_LOCAL);
    if (!rsvg_library)
        return false;
    /* POSIX dlsym returns void*; copy through memcpy to stay
     * within ISO C pointer-conversion rules. */
    void *sym;
    sym = dlsym(rsvg_library, "rsvg_handle_new_from_file");
    memcpy(&rsvg_new_from_file_p, &sym, sizeof sym);
    sym = dlsym(rsvg_library, "rsvg_handle_render_document");
    memcpy(&rsvg_render_document_p, &sym, sizeof sym);
    sym = dlsym(rsvg_library,
                "rsvg_handle_get_intrinsic_dimensions");
    memcpy(&rsvg_get_intrinsic_p, &sym, sizeof sym);
    sym = dlsym(rsvg_library, "g_object_unref");
    memcpy(&g_object_unref_p, &sym, sizeof sym);
    sym = dlsym(rsvg_library, "g_error_free");
    memcpy(&g_error_free_p, &sym, sizeof sym);
    if (!rsvg_new_from_file_p || !rsvg_render_document_p ||
        !g_object_unref_p) {
        dlclose(rsvg_library);
        rsvg_library = NULL;
        return false;
    }
    return true;
}

bool svg_icon_available(void)
{
    return load_rsvg();
}

bool svg_icon_render(const char *path, int size,
                     unsigned char **rgba_out)
{
    if (!path || !rgba_out || size < 8 || size > 512)
        return false;
    *rgba_out = NULL;
    struct stat st;
    if (stat(path, &st) || !S_ISREG(st.st_mode) ||
        st.st_size <= 0 || st.st_size > 4 * 1024 * 1024)
        return false;
    if (!load_rsvg())
        return false;
    void *error = NULL;
    RsvgHandle *handle = rsvg_new_from_file_p(path, &error);
    if (!handle) {
        if (error && g_error_free_p)
            g_error_free_p(error);
        return false;
    }
    /* Fit the intrinsic aspect ratio inside the square, centered. */
    double vw = size, vh = size;
    if (rsvg_get_intrinsic_p) {
        int has_w = 0, has_h = 0, has_viewbox = 0;
        double iw = 0, ih = 0;
        RsvgRectangle viewbox = {0, 0, 0, 0};
        rsvg_get_intrinsic_p(handle, &has_w, &iw, &has_h, &ih,
                             &has_viewbox, &viewbox);
        double aw = has_w && iw > 0 ? iw
                    : has_viewbox && viewbox.width > 0
                        ? viewbox.width
                        : 0;
        double ah = has_h && ih > 0 ? ih
                    : has_viewbox && viewbox.height > 0
                        ? viewbox.height
                        : 0;
        if (aw > 0 && ah > 0) {
            if (aw > ah)
                vh = size * ah / aw;
            else
                vw = size * aw / ah;
        }
    }
    cairo_surface_t *surface =
        cairo_image_surface_create(CAIRO_FORMAT_ARGB32, size, size);
    if (cairo_surface_status(surface) != CAIRO_STATUS_SUCCESS) {
        cairo_surface_destroy(surface);
        g_object_unref_p(handle);
        return false;
    }
    cairo_t *cr = cairo_create(surface);
    RsvgRectangle viewport = {(size - vw) / 2, (size - vh) / 2, vw,
                              vh};
    error = NULL;
    int rendered =
        rsvg_render_document_p(handle, cr, &viewport, &error);
    if (error && g_error_free_p)
        g_error_free_p(error);
    cairo_destroy(cr);
    g_object_unref_p(handle);
    if (!rendered ||
        cairo_surface_status(surface) != CAIRO_STATUS_SUCCESS) {
        cairo_surface_destroy(surface);
        return false;
    }
    cairo_surface_flush(surface);
    const unsigned char *src = cairo_image_surface_get_data(surface);
    int stride = cairo_image_surface_get_stride(surface);
    if (!src) {
        cairo_surface_destroy(surface);
        return false;
    }
    unsigned char *rgba = malloc((size_t)size * size * 4);
    if (!rgba) {
        cairo_surface_destroy(surface);
        return false;
    }
    /* Cairo ARGB32 is premultiplied native-endian; emit RGBA. */
    for (int y = 0; y < size; y++) {
        const uint32_t *row =
            (const uint32_t *)(src + (size_t)y * stride);
        for (int x = 0; x < size; x++) {
            uint32_t pixel = row[x];
            unsigned a = pixel >> 24;
            unsigned r = (pixel >> 16) & 0xff;
            unsigned g = (pixel >> 8) & 0xff;
            unsigned b = pixel & 0xff;
            unsigned char *d =
                rgba + 4 * ((size_t)y * size + x);
            if (a > 0 && a < 255) {
                r = r * 255 / a;
                g = g * 255 / a;
                b = b * 255 / a;
                if (r > 255)
                    r = 255;
                if (g > 255)
                    g = 255;
                if (b > 255)
                    b = 255;
            }
            d[0] = (unsigned char)r;
            d[1] = (unsigned char)g;
            d[2] = (unsigned char)b;
            d[3] = (unsigned char)a;
        }
    }
    cairo_surface_destroy(surface);
    *rgba_out = rgba;
    return true;
}
#else
bool svg_icon_available(void)
{
    return false;
}

bool svg_icon_render(const char *path, int size,
                     unsigned char **rgba_out)
{
    (void)path;
    (void)size;
    if (rgba_out)
        *rgba_out = NULL;
    return false;
}
#endif
