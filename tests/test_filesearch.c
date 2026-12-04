#define _POSIX_C_SOURCE 200809L
#include "filesearch.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

int main(void)
{
    char dir[] = "/tmp/aurora-search-XXXXXX";
    assert(mkdtemp(dir));
    char path[512];
    snprintf(path, sizeof path, "%s/docs", dir);
    mkdir(path, 0700);
    snprintf(path, sizeof path, "%s/docs/Report.pdf", dir);
    FILE *f = fopen(path, "w");
    assert(f);
    fclose(f);
    snprintf(path, sizeof path, "%s/.hidden", dir);
    mkdir(path, 0700);
    snprintf(path, sizeof path, "%s/.hidden/report.txt", dir);
    f = fopen(path, "w");
    assert(f);
    fclose(f);
    char paths[8][1024];
    assert(filesearch(dir, "report", paths, 8) == 1);
    assert(strstr(paths[0], "Report.pdf"));
    assert(filesearch(dir, "", paths, 8) == 0);
    puts("filesearch ok");
    return 0;
}
