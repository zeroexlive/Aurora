#include "desktop_icons.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static void touch(const char *dir, const char *name,
                  const char *content)
{
    char path[1024];
    snprintf(path, sizeof path, "%s/%s", dir, name);
    FILE *f = fopen(path, "w");
    assert(f);
    if (content)
        fputs(content, f);
    fclose(f);
}

int main(void)
{
    char dir[] = "/tmp/aurora-desktop-icons-XXXXXX";
    assert(mkdtemp(dir));
    char sub[1024];
    snprintf(sub, sizeof sub, "%s/Projects", dir);
    assert(!mkdir(sub, 0700));
    touch(dir, "notes.txt", "hello");
    touch(dir, "photo.png", "not really a png");
    touch(dir, ".hidden", "secret");
    touch(dir, "editor.desktop",
          "[Desktop Entry]\nName=My Editor\nIcon=text-editor\n"
          "Exec=editor\n");
    setenv("AURORA_DESKTOP_DIR", dir, 1);

    char resolved[1024];
    assert(desktop_icons_dir(resolved, sizeof resolved));
    assert(!strcmp(resolved, dir));

    desktop_icon icons[DESKTOP_ICON_MAX];
    size_t count = desktop_icons_scan(icons, DESKTOP_ICON_MAX);
    assert(count == 4); /* hidden file skipped */
    assert(icons[0].is_dir);
    assert(!strcmp(icons[0].name, "Projects"));
    assert(!strcmp(icons[0].icon, "folder"));
    bool saw_app = false, saw_image = false, saw_text = false;
    for (size_t i = 0; i < count; i++) {
        if (icons[i].is_app) {
            saw_app = true;
            assert(!strcmp(icons[i].name, "My Editor"));
            assert(!strcmp(icons[i].icon, "text-editor"));
        }
        if (!strcmp(icons[i].name, "photo.png")) {
            saw_image = true;
            assert(!strcmp(icons[i].icon, "image-x-generic"));
        }
        if (!strcmp(icons[i].name, "notes.txt")) {
            saw_text = true;
            assert(!strcmp(icons[i].icon, "text-x-generic"));
        }
    }
    assert(saw_app && saw_image && saw_text);

    /* Grid: right-anchored columns, clear of the widgets. */
    int x, y;
    assert(desktop_icon_cell(0, 1920, 1080, &x, &y));
    assert(x == 1920 - 16 - DESKTOP_ICON_CELL_W && y == 52);
    assert(desktop_icon_cell(1, 1920, 1080, &x, &y));
    assert(y == 52 + DESKTOP_ICON_CELL_H);
    assert(desktop_icon_hit(count, 1920, 1080, 1920 - 60, 80) ==
           0);
    assert(desktop_icon_hit(count, 1920, 1080, 960, 540) == -1);
    /* Narrow desktops refuse cells over the widget column. */
    assert(!desktop_icon_cell(30, 800, 600, &x, &y));

    unlink(sub);
    const char *names[] = {"notes.txt", "photo.png", ".hidden",
                           "editor.desktop"};
    for (int i = 0; i < 4; i++) {
        char path[1024];
        snprintf(path, sizeof path, "%s/%s", dir, names[i]);
        unlink(path);
    }
    rmdir(sub);
    rmdir(dir);
    puts("desktop icons tests passed");
    return 0;
}
