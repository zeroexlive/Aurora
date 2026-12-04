#define _POSIX_C_SOURCE 200809L
#include "recent.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

int main(void)
{
    char dir[] = "/tmp/aurora-recent-XXXXXX";
    assert(mkdtemp(dir));
    setenv("XDG_DATA_HOME", dir, 1);
    char path[512];
    snprintf(path, sizeof path, "%s/recently-used.xbel", dir);
    FILE *f = fopen(path, "w");
    assert(f);
    fputs("<?xml version=\"1.0\"?>\n<xbel>\n"
          "<bookmark href=\"file:///home/u/old.txt\"/>\n"
          "<bookmark href=\"https://example.com/x\"/>\n"
          "<bookmark href=\"file:///home/u/my%20doc.pdf\"/>\n"
          "</xbel>\n",
          f);
    fclose(f);
    char paths[8][1024];
    assert(recent_scan(paths, 8) == 2);
    assert(!strcmp(paths[0], "/home/u/my doc.pdf"));
    assert(!strcmp(paths[1], "/home/u/old.txt"));
    puts("recent ok");
    return 0;
}
