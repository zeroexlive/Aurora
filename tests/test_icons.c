#include "icons.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static void mkdirs(const char *path)
{
    char buf[1024];
    snprintf(buf, sizeof buf, "%s", path);
    for (char *p = buf + 1; *p; p++) {
        if (*p == '/') {
            *p = '\0';
            mkdir(buf, 0700);
            *p = '/';
        }
    }
    mkdir(buf, 0700);
}

static void write_file(const char *path, const char *data)
{
    char dir[1024];
    snprintf(dir, sizeof dir, "%s", path);
    char *slash = strrchr(dir, '/');
    assert(slash);
    *slash = '\0';
    mkdirs(dir);
    FILE *f = fopen(path, "w");
    assert(f);
    fputs(data, f);
    fclose(f);
}

int main(void)
{
    char tmp[] = "/tmp/aurora-icon-test-XXXXXX";
    assert(mkdtemp(tmp));
    char data[512], config[512], path[1024], out[4096];
    snprintf(data, sizeof data, "%s/data", tmp);
    snprintf(config, sizeof config, "%s/config", tmp);
    setenv("XDG_DATA_HOME", data, 1);
    setenv("XDG_DATA_DIRS", "/nonexistent-aurora-test", 1);
    setenv("XDG_CONFIG_HOME", config, 1);
    setenv("HOME", tmp, 1);
    unsetenv("AURORA_ICON_THEME");

    /* Selected theme inherits from parent; hicolor is final fallback. */
    snprintf(path, sizeof path, "%s/icons/MyTheme/index.theme", data);
    write_file(path,
               "[Icon Theme]\nName=MyTheme\nInherits=Parent\n"
               "Directories=48x48/apps,32x32/apps,scalable/apps\n"
               "[48x48/apps]\nSize=48\nType=Threshold\n"
               "[32x32/apps]\nSize=32\nType=Threshold\n"
               "[scalable/apps]\nSize=48\nMinSize=16\nMaxSize=256\n"
               "Type=Scalable\n");
    snprintf(path, sizeof path, "%s/icons/Parent/index.theme", data);
    write_file(path,
               "[Icon Theme]\nName=Parent\nDirectories=48x48/apps\n"
               "[48x48/apps]\nSize=48\nType=Threshold\n");
    snprintf(path, sizeof path, "%s/icons/hicolor/index.theme", data);
    write_file(path,
               "[Icon Theme]\nName=Hicolor\nDirectories=48x48/apps\n"
               "[48x48/apps]\nSize=48\nType=Threshold\n");

    snprintf(path, sizeof path, "%s/icons/MyTheme/32x32/apps/editor.png",
             data);
    write_file(path, "png");
    snprintf(path, sizeof path, "%s/icons/Parent/48x48/apps/editor.png",
             data);
    write_file(path, "png");
    snprintf(path, sizeof path, "%s/icons/Parent/48x48/apps/browser.svg",
             data);
    write_file(path, "svg");
    snprintf(path, sizeof path, "%s/icons/hicolor/48x48/apps/only-hicolor.png",
             data);
    write_file(path, "png");
    snprintf(path, sizeof path, "%s/icons/loose.png", data);
    write_file(path, "png");

    /* Theme selection via GTK settings. */
    snprintf(path, sizeof path, "%s/gtk-3.0/settings.ini", config);
    write_file(path, "[Settings]\ngtk-icon-theme-name=MyTheme\n");
    assert(icon_theme_name(out, sizeof out));
    assert(!strcmp(out, "MyTheme"));

    /* Exact size in the parent theme beats a closer-size miss at home:
       48 is exact in Parent, only 32 exists in MyTheme. */
    assert(icon_resolve("editor", 48, 1, out, sizeof out));
    assert(strstr(out, "Parent/48x48/apps/editor.png"));

    /* Requesting 32 finds the exact MyTheme icon. */
    assert(icon_resolve("editor", 32, 1, out, sizeof out));
    assert(strstr(out, "MyTheme/32x32/apps/editor.png"));

    /* Extension in the Icon= value is tolerated. */
    assert(icon_resolve("editor.png", 32, 1, out, sizeof out));

    /* SVG-only icons still resolve. */
    assert(icon_resolve("browser", 48, 1, out, sizeof out));
    assert(strstr(out, "browser.svg"));

    /* Hicolor fallback and unthemed fallback. */
    assert(icon_resolve("only-hicolor", 48, 1, out, sizeof out));
    assert(icon_resolve("loose", 48, 1, out, sizeof out));

    /* Absolute paths pass through when they exist. */
    snprintf(path, sizeof path, "%s/icons/loose.png", data);
    assert(icon_resolve(path, 48, 1, out, sizeof out));
    assert(!strcmp(out, path));
    assert(!icon_resolve("/nonexistent/icon.png", 48, 1, out, sizeof out));

    /* Traversal and missing icons are rejected. */
    assert(!icon_resolve("../editor", 48, 1, out, sizeof out));
    assert(!icon_resolve("a/b", 48, 1, out, sizeof out));
    assert(!icon_resolve("no-such-icon-xyz", 48, 1, out, sizeof out));

    /* Environment override wins over GTK settings. */
    setenv("AURORA_ICON_THEME", "Parent", 1);
    assert(icon_theme_name(out, sizeof out));
    assert(!strcmp(out, "Parent"));
    assert(icon_resolve("editor", 32, 1, out, sizeof out));
    assert(strstr(out, "Parent/48x48/apps/editor.png"));

    puts("Icon theme lookup, inheritance and fallbacks passed");
    return 0;
}
