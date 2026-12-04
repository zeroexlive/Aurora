#include "font.h"
#include "settings.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef AURORA_HAVE_XFT
#include <X11/Xft/Xft.h>

#define FONT_CACHE_MAX 16

typedef struct {
    Display *display;
    int pixel_size;
    XftFont *font;
} font_entry;

static font_entry cache[FONT_CACHE_MAX];
static size_t cache_count;

void aurora_font_reload(void)
{
    for (size_t i = 0; i < cache_count; i++)
        if (cache[i].font)
            XftFontClose(cache[i].display, cache[i].font);
    memset(cache, 0, sizeof cache);
    cache_count = 0;
}

static void family_name(char *out, size_t cap)
{
    const char *value = getenv("AURORA_FONT");
    char saved[SETTINGS_VALUE_MAX];
    if ((!value || !*value) &&
        settings_read("font", saved, sizeof saved))
        value = saved;
    if (!value || !*value)
        value = "Sans";
    size_t copy = strlen(value);
    if (copy >= cap)
        copy = cap - 1;
    memcpy(out, value, copy);
    out[copy] = '\0';
    /* Strip a trailing size ("Inter 11" -> "Inter") and any
     * fontconfig pattern separators from the family part. */
    size_t n = strlen(out);
    while (n > 0 && isspace((unsigned char)out[n - 1]))
        out[--n] = '\0';
    char *space = strrchr(out, ' ');
    if (space && space[1]) {
        bool numeric = true;
        for (const char *p = space + 1; *p; p++)
            if (!isdigit((unsigned char)*p) && *p != '.')
                numeric = false;
        if (numeric)
            *space = '\0';
    }
    for (char *p = out; *p; p++)
        if (*p == ':' || *p == '=')
            *p = ' ';
    if (!*out)
        snprintf(out, cap, "Sans");
}

static XftFont *font_for(Display *display, int pixel_size)
{
    if (pixel_size < 6)
        pixel_size = 6;
    if (pixel_size > 96)
        pixel_size = 96;
    for (size_t i = 0; i < cache_count; i++)
        if (cache[i].display == display &&
            cache[i].pixel_size == pixel_size)
            return cache[i].font;
    if (cache_count >= FONT_CACHE_MAX)
        aurora_font_reload();

    char family[160];
    family_name(family, sizeof family);
    char pattern[256];
    snprintf(pattern, sizeof pattern,
             "%s:pixelsize=%d:antialias=true:hinting=true",
             family, pixel_size);
    XftFont *font =
        XftFontOpenName(display, DefaultScreen(display), pattern);
    if (!font) {
        snprintf(pattern, sizeof pattern,
                 "Sans:pixelsize=%d:antialias=true", pixel_size);
        font = XftFontOpenName(display, DefaultScreen(display),
                               pattern);
    }
    cache[cache_count].display = display;
    cache[cache_count].pixel_size = pixel_size;
    cache[cache_count].font = font;
    cache_count++;
    return font;
}

bool aurora_font_draw(Display *display, Drawable drawable, int x,
                      int baseline_y, int pixel_size, uint32_t rgb,
                      const char *utf8)
{
    if (!display || !utf8 || !*utf8)
        return false;
    XftFont *font = font_for(display, pixel_size);
    if (!font)
        return false;
    int screen = DefaultScreen(display);
    XftDraw *draw = XftDrawCreate(display, drawable,
                                  DefaultVisual(display, screen),
                                  DefaultColormap(display, screen));
    if (!draw)
        return false;
    XRenderColor render = {
        .red = (unsigned short)(((rgb >> 16) & 255) * 257),
        .green = (unsigned short)(((rgb >> 8) & 255) * 257),
        .blue = (unsigned short)((rgb & 255) * 257),
        .alpha = 0xffff,
    };
    XftColor color;
    bool ok = XftColorAllocValue(display,
                                 DefaultVisual(display, screen),
                                 DefaultColormap(display, screen),
                                 &render, &color);
    if (ok) {
        XftDrawStringUtf8(draw, &color, font, x, baseline_y,
                          (const FcChar8 *)utf8,
                          (int)strlen(utf8));
        XftColorFree(display, DefaultVisual(display, screen),
                     DefaultColormap(display, screen), &color);
    }
    XftDrawDestroy(draw);
    return ok;
}

int aurora_font_measure(Display *display, int pixel_size,
                        const char *utf8)
{
    if (!display || !utf8)
        return -1;
    XftFont *font = font_for(display, pixel_size);
    if (!font)
        return -1;
    XGlyphInfo extents;
    XftTextExtentsUtf8(display, font, (const FcChar8 *)utf8,
                       (int)strlen(utf8), &extents);
    return extents.xOff;
}

#else /* !AURORA_HAVE_XFT */

void aurora_font_reload(void) {}

bool aurora_font_draw(Display *display, Drawable drawable, int x,
                      int baseline_y, int pixel_size, uint32_t rgb,
                      const char *utf8)
{
    (void)display;
    (void)drawable;
    (void)x;
    (void)baseline_y;
    (void)pixel_size;
    (void)rgb;
    (void)utf8;
    return false;
}

int aurora_font_measure(Display *display, int pixel_size,
                        const char *utf8)
{
    (void)display;
    (void)pixel_size;
    (void)utf8;
    return -1;
}

#endif
