#define _POSIX_C_SOURCE 200809L
#include "slideshow.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

int main(void)
{
    char dir[] = "/tmp/aurora-slide-XXXXXX";
    assert(mkdtemp(dir));
    setenv("XDG_DATA_HOME", dir, 1);
    char sub[512];
    snprintf(sub, sizeof sub, "%s/backgrounds", dir);
    mkdir(sub, 0700);
    snprintf(sub, sizeof sub, "%s/backgrounds/aurora", dir);
    mkdir(sub, 0700);
    const char *names[] = {"b.png", "a.jpg", "notes.txt"};
    for (int i = 0; i < 3; i++) {
        char path[600];
        snprintf(path, sizeof path, "%s/%s", sub, names[i]);
        FILE *f = fopen(path, "w");
        assert(f);
        fclose(f);
    }
    char paths[8][1024];
    assert(slideshow_scan(paths, 8) == 2);
    assert(strstr(paths[0], "a.jpg"));
    char next[1024];
    assert(slideshow_next(paths[0], next, sizeof next) == 1);
    assert(strstr(next, "b.png"));
    assert(slideshow_next(next, next, sizeof next) == 0);
    puts("slideshow ok");
    return 0;
}
