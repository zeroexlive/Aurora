/* SVG icon rasterization: real render when librsvg is present,
 * clean failure otherwise; bounds always enforced. */
#include "svg_icon.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

int main(void)
{
    char path[] = "/tmp/aurora-svg-icon-test-XXXXXX";
    int fd = mkstemp(path);
    assert(fd >= 0);
    const char *svg =
        "<svg xmlns='http://www.w3.org/2000/svg' width='48' "
        "height='24' viewBox='0 0 48 24'>"
        "<rect x='0' y='0' width='48' height='24' "
        "fill='#ff0000'/></svg>";
    assert(write(fd, svg, strlen(svg)) == (ssize_t)strlen(svg));
    close(fd);

    unsigned char *rgba = NULL;
    /* Bounds: too small, too large, missing file. */
    assert(!svg_icon_render(path, 4, &rgba) && !rgba);
    assert(!svg_icon_render(path, 1024, &rgba) && !rgba);
    assert(!svg_icon_render("/nonexistent/icon.svg", 48, &rgba));

    if (svg_icon_available()) {
        assert(svg_icon_render(path, 48, &rgba) && rgba);
        /* Center pixel is the red rect; corner is transparent
         * because the 2:1 icon is letterboxed in the square. */
        unsigned char *center = rgba + 4 * (24 * 48 + 24);
        assert(center[0] > 200 && center[1] < 60 &&
               center[2] < 60 && center[3] == 255);
        assert(rgba[3] == 0);
        free(rgba);
        rgba = NULL;
        /* Malformed SVG fails cleanly. */
        FILE *f = fopen(path, "w");
        assert(f);
        fputs("not svg at all", f);
        fclose(f);
        assert(!svg_icon_render(path, 48, &rgba) && !rgba);
        printf("svg icon render passed (librsvg present)\n");
    } else {
        assert(!svg_icon_render(path, 48, &rgba) && !rgba);
        printf("svg icon fallback passed (no librsvg)\n");
    }
    unlink(path);
    return 0;
}
