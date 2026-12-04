#define _POSIX_C_SOURCE 200809L
#include "autostart.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static void write_file(const char *path, const char *text)
{
    FILE *f = fopen(path, "w");
    assert(f);
    fputs(text, f);
    fclose(f);
}

int main(void)
{
    char dir[] = "/tmp/aurora-auto-XXXXXX";
    assert(mkdtemp(dir));
    setenv("XDG_CONFIG_HOME", dir, 1);
    char sub[512], path[600];
    snprintf(sub, sizeof sub, "%s/autostart", dir);
    mkdir(sub, 0700);
    snprintf(path, sizeof path, "%s/chat.desktop", sub);
    write_file(path, "[Desktop Entry]\nName=Chat\nExec=chat\n");
    snprintf(path, sizeof path, "%s/sync.desktop", sub);
    write_file(path,
               "[Desktop Entry]\nName=Sync\nHidden=true\n");
    setenv("AURORA_AUTOSTART_SYSTEM_DIR", "/nonexistent", 1);

    autostart_entry entries[8];
    assert(autostart_scan(entries, 8) == 2);
    assert(!strcmp(entries[0].name, "Chat") && entries[0].enabled);
    assert(!strcmp(entries[1].name, "Sync") && !entries[1].enabled);

    assert(autostart_set_enabled("chat.desktop", false));
    assert(autostart_scan(entries, 8) == 2);
    assert(!entries[0].enabled);
    assert(autostart_set_enabled("chat.desktop", true));
    assert(autostart_scan(entries, 8) == 2);
    assert(entries[0].enabled);
    assert(!autostart_set_enabled("../evil.desktop", true));
    puts("autostart ok");
    return 0;
}
