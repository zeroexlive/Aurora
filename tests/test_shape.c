#include "shape.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

#ifdef AURORA_HAVE_XSHAPE
#include <X11/extensions/shape.h>

static bool rect_contains(XRectangle *rects, int count, int x, int y)
{
    for (int i = 0; i < count; i++)
        if (x >= rects[i].x && x < rects[i].x + rects[i].width &&
            y >= rects[i].y && y < rects[i].y + rects[i].height)
            return true;
    return false;
}
#endif

int main(void)
{
    Display *d = XOpenDisplay(NULL);
    if (!d)
        return 77;
    if (!shape_available(d)) {
        puts("XShape unavailable, rectangular fallback");
        XCloseDisplay(d);
        return 77;
    }
    Window root = RootWindow(d, DefaultScreen(d));
    Window win = XCreateSimpleWindow(d, root, 0, 0, 200, 120, 0, 0, 0);
    assert(shape_rounded(d, win, 5, 5, 190, 110, 24));
    XSync(d, False);
#ifdef AURORA_HAVE_XSHAPE
    int count = 0, ordering = 0;
    XRectangle *rects =
        XShapeGetRectangles(d, win, ShapeBounding, &count, &ordering);
    assert(rects && count > 0);
    assert(!rect_contains(rects, count, 5, 5));     /* clipped corner */
    assert(!rect_contains(rects, count, 194, 114)); /* clipped corner */
    assert(rect_contains(rects, count, 100, 60));   /* center */
    assert(rect_contains(rects, count, 5, 60));     /* left edge */
    XFree(rects);
    rects = XShapeGetRectangles(d, win, ShapeInput, &count, &ordering);
    assert(rects && count > 0);
    assert(!rect_contains(rects, count, 5, 5));
    assert(rect_contains(rects, count, 100, 60));
    XFree(rects);
#endif
    XDestroyWindow(d, win);
    XCloseDisplay(d);
    puts("Rounded bounding and input shapes passed");
    return 0;
}
