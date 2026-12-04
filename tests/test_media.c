#include "media.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

int main(void)
{
    char dir[] = "/tmp/aurora-media-test-XXXXXX";
    assert(mkdtemp(dir));
    char path[512];
    snprintf(path, sizeof path, "%s/USB-STICK", dir);
    assert(mkdir(path, 0700) == 0);
    snprintf(path, sizeof path, "%s/plain-file", dir);
    FILE *file = fopen(path, "w");
    assert(file);
    fclose(file);
    setenv("AURORA_MEDIA_DIRS", dir, 1);
    media_mount mounts[4];
    size_t count = media_list(mounts, 4);
    assert(count == 1);
    assert(!strcmp(mounts[0].name, "USB-STICK"));
    puts("media tests passed");
    return 0;
}
