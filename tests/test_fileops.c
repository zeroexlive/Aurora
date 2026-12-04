#include "fileops.h"

#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static void write_file(const char *path, const char *text)
{
    FILE *file = fopen(path, "w");
    assert(file);
    fputs(text, file);
    fclose(file);
}

static size_t progress_count;
static void progress(const char *path, size_t done, void *data)
{
    (void)path;
    (void)data;
    progress_count = done;
}

int main(void)
{
    char dir[] = "/tmp/aurora-fileops-test-XXXXXX";
    assert(mkdtemp(dir));
    char path[512];
    snprintf(path, sizeof path, "%s/src/sub", dir);
    char src[512];
    snprintf(src, sizeof src, "%s/src", dir);
    assert(mkdir(src, 0700) == 0);
    assert(mkdir(path, 0700) == 0);
    snprintf(path, sizeof path, "%s/src/sub/data.txt", dir);
    write_file(path, "hello");
    snprintf(path, sizeof path, "%s/src/link", dir);
    assert(symlink("sub/data.txt", path) == 0);

    char dst[512];
    snprintf(dst, sizeof dst, "%s/dst", dir);
    assert(fileops_copy(src, dst, progress, NULL));
    assert(progress_count >= 3);
    snprintf(path, sizeof path, "%s/dst/sub/data.txt", dir);
    FILE *file = fopen(path, "r");
    assert(file);
    char text[16] = {0};
    assert(fread(text, 1, sizeof text - 1, file) == 5);
    fclose(file);
    assert(!strcmp(text, "hello"));
    snprintf(path, sizeof path, "%s/dst/link", dir);
    struct stat st;
    assert(lstat(path, &st) == 0 && S_ISLNK(st.st_mode));

    /* Conflict: never overwrite. */
    assert(!fileops_copy(src, dst, NULL, NULL) && errno == EEXIST);
    assert(!fileops_move(src, dst, NULL, NULL) && errno == EEXIST);

    char moved[512];
    snprintf(moved, sizeof moved, "%s/moved", dir);
    assert(fileops_move(src, moved, NULL, NULL));
    assert(lstat(src, &st) != 0);
    snprintf(path, sizeof path, "%s/moved/sub/data.txt", dir);
    assert(lstat(path, &st) == 0);

    puts("fileops tests passed");
    return 0;
}
