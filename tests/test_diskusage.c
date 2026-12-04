#define _POSIX_C_SOURCE 200809L
#include "diskusage.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

int main(void)
{
    disk_entry entries[DISKUSAGE_MAX];
    size_t count = diskusage_scan(entries, DISKUSAGE_MAX);
    assert(count > 0);
    bool root = false;
    for (size_t i = 0; i < count; i++) {
        assert(entries[i].total >= entries[i].used);
        if (!strcmp(entries[i].mount, "/"))
            root = true;
    }
    assert(root);
    char dir[] = "/tmp/aurora-disk-XXXXXX";
    assert(mkdtemp(dir));
    char path[512];
    snprintf(path, sizeof path, "%s/file", dir);
    FILE *f = fopen(path, "w");
    assert(f);
    fputs("1234567890", f);
    fclose(f);
    assert(diskusage_dir_size(dir) == 10);
    puts("diskusage ok");
    return 0;
}
