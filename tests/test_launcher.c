#include "launcher.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static void entry(const char *dir, const char *id, const char *data)
{
    char path[1024];
    snprintf(path, sizeof path, "%s/applications/%s", dir, id);
    FILE *file = fopen(path, "w");
    assert(file);
    fputs(data, file);
    fclose(file);
}

int main(void)
{
    char tmp[] = "/tmp/aurora-launch-test-XXXXXX";
    assert(mkdtemp(tmp));
    char user[512], sys[512], path[1024];
    snprintf(user, sizeof user, "%s/user", tmp);
    snprintf(sys, sizeof sys, "%s/sys", tmp);
    assert(!mkdir(user, 0700));
    assert(!mkdir(sys, 0700));
    snprintf(path, sizeof path, "%s/applications", user);
    assert(!mkdir(path, 0700));
    snprintf(path, sizeof path, "%s/applications", sys);
    assert(!mkdir(path, 0700));
    setenv("XDG_DATA_HOME", user, 1);
    setenv("XDG_DATA_DIRS", sys, 1);
    setenv("XDG_CURRENT_DESKTOP", "Aurora", 1);
    setenv("LANGUAGE", "fa_IR:fa", 1);
    unsetenv("LC_ALL");

    entry(sys, "a.desktop",
          "[Desktop Entry]\nType=Application\nName=Old Editor\n"
          "Exec=/bin/true\n");
    entry(user, "a.desktop",
          "[Desktop Entry]\nType=Application\nName=New Editor\n"
          "Name[fa]=ویرایشگر\nGenericName=Text Editor\n"
          "Keywords=writing;notes;\nCategories=Development;\n"
          "Icon=text-editor\nStartupWMClass=editor-app\n"
          "Exec=/bin/true\n");
    entry(sys, "b.desktop",
          "[Desktop Entry]\nType=Application\nName=Browser\n"
          "Exec=/bin/true\n");
    entry(user, "b.desktop", "[Desktop Entry]\nHidden=true\n");
    entry(sys, "c.desktop",
          "[Desktop Entry]\nType=Application\nName=Hidden utility\n"
          "NoDisplay=true\nExec=/bin/true\n");
    entry(sys, "d.desktop",
          "[Desktop Entry]\nType=Application\nName=Unavailable\n"
          "TryExec=/no/such/executable\nExec=/bin/true\n");
    entry(sys, "e.desktop",
          "[Desktop Entry]\nType=Application\nName=GNOME Only\n"
          "OnlyShowIn=GNOME;\nExec=/bin/true\n");
    entry(sys, "f.desktop",
          "[Desktop Entry]\nType=Application\nName=Not Aurora\n"
          "NotShowIn=Aurora;XFCE;\nExec=/bin/true\n");
    entry(sys, "g.desktop",
          "[Desktop Entry]\nType=Application\nName=Aurora Tool\n"
          "OnlyShowIn=Aurora;\nTerminal=true\nExec=/bin/true\n");
    entry(sys, "h.desktop",
          "[Desktop Entry]\nType=Application\n"
          "Name=Spaced\\sName\nExec=/bin/true\n");

    launch_index idx = {0};
    launch_load(&idx);
    const launch_app *out[12] = {0};
    /* Visible: a (localized), g, h. Masked/filtered: b..f. */
    assert(launch_search(&idx, "", out, 12, 0) == 3);
    assert(launch_search(&idx, "browser", out, 12, 0) == 0);
    assert(launch_search(&idx, "GNOME", out, 12, 0) == 0);
    assert(launch_search(&idx, "development", out, 12, 0) == 1);
    assert(!strcmp(out[0]->name, "ویرایشگر"));
    assert(out[0]->icon && !strcmp(out[0]->icon, "text-editor"));
    assert(out[0]->wm_class &&
           !strcmp(out[0]->wm_class, "editor-app"));
    /* GenericName and Keywords are searchable. */
    assert(launch_search(&idx, "text editor", out, 12, 0) == 1);
    assert(launch_search(&idx, "writing", out, 12, 0) == 1);
    /* Unescaped name. */
    assert(launch_search(&idx, "Spaced Name", out, 12, 0) == 1);
    /* Terminal flag recorded. */
    assert(launch_search(&idx, "Aurora Tool", out, 12, 0) == 1);
    assert(out[0]->terminal);
    launch_free(&idx);
    assert(!idx.apps && !idx.count);

    const char *names[] = {"a.desktop", "b.desktop", "c.desktop",
                           "d.desktop", "e.desktop", "f.desktop",
                           "g.desktop", "h.desktop"};
    for (size_t i = 0; i < sizeof names / sizeof *names; i++) {
        snprintf(path, sizeof path, "%s/applications/%s", sys,
                 names[i]);
        unlink(path);
        snprintf(path, sizeof path, "%s/applications/%s", user,
                 names[i]);
        unlink(path);
    }
    snprintf(path, sizeof path, "%s/applications", user);
    rmdir(path);
    snprintf(path, sizeof path, "%s/applications", sys);
    rmdir(path);
    rmdir(user);
    rmdir(sys);
    rmdir(tmp);
    puts("Launcher discovery, overrides, filtering, localization "
         "and search passed");
    return 0;
}
