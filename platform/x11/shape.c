#include "shape.h"

#ifdef AURORA_HAVE_XSHAPE
#include <X11/extensions/shape.h>
#endif

bool shape_available(Display *d)
{
#ifdef AURORA_HAVE_XSHAPE
    int event_base = 0, error_base = 0;
    return d && XShapeQueryExtension(d, &event_base, &error_base);
#else
    (void)d;
    return false;
#endif
}

bool shape_rounded(Display *d, Window window,
                   int x, int y, int width, int height, int radius)
{
#ifdef AURORA_HAVE_XSHAPE
    if (!d || !window || width <= 0 || height <= 0)
        return false;
    if (!shape_available(d))
        return false;
    if (radius < 0)
        radius = 0;
    if (radius > width / 2)
        radius = width / 2;
    if (radius > height / 2)
        radius = height / 2;

    int win_w = x + width;
    int win_h = y + height;
    if (win_w <= 0 || win_h <= 0)
        return false;
    Pixmap mask = XCreatePixmap(d, window, (unsigned)win_w,
                                (unsigned)win_h, 1);
    if (!mask)
        return false;
    GC gc = XCreateGC(d, mask, 0, NULL);
    if (!gc) {
        XFreePixmap(d, mask);
        return false;
    }
    XSetForeground(d, gc, 0);
    XFillRectangle(d, mask, gc, 0, 0, (unsigned)win_w, (unsigned)win_h);
    XSetForeground(d, gc, 1);
    if (radius == 0) {
        XFillRectangle(d, mask, gc, x, y,
                       (unsigned)width, (unsigned)height);
    } else {
        int diameter = radius * 2;
        XFillRectangle(d, mask, gc, x + radius, y,
                       (unsigned)(width - diameter), (unsigned)height);
        XFillRectangle(d, mask, gc, x, y + radius,
                       (unsigned)width, (unsigned)(height - diameter));
        XFillArc(d, mask, gc, x, y,
                 (unsigned)diameter, (unsigned)diameter, 0, 360 * 64);
        XFillArc(d, mask, gc, x + width - diameter, y,
                 (unsigned)diameter, (unsigned)diameter, 0, 360 * 64);
        XFillArc(d, mask, gc, x, y + height - diameter,
                 (unsigned)diameter, (unsigned)diameter, 0, 360 * 64);
        XFillArc(d, mask, gc, x + width - diameter,
                 y + height - diameter,
                 (unsigned)diameter, (unsigned)diameter, 0, 360 * 64);
    }
    XShapeCombineMask(d, window, ShapeBounding, 0, 0, mask, ShapeSet);
    XShapeCombineMask(d, window, ShapeInput, 0, 0, mask, ShapeSet);
    XFreeGC(d, gc);
    XFreePixmap(d, mask);
    XFlush(d);
    return true;
#else
    (void)d;
    (void)window;
    (void)x;
    (void)y;
    (void)width;
    (void)height;
    (void)radius;
    return false;
#endif
}
