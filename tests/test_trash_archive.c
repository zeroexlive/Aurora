#define _POSIX_C_SOURCE 200809L
#include "archive.h"
#include "trash.h"

#include <assert.h>
#include <limits.h>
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
    char dir[] = "/tmp/aurora-trash-XXXXXX";
    assert(mkdtemp(dir));
    char data[PATH_MAX];
    snprintf(data, sizeof data, "%s/data", dir);
    setenv("XDG_DATA_HOME", data, 1);

    char file[PATH_MAX];
    snprintf(file, sizeof file, "%.4000s/hello world.txt", dir);
    write_file(file, "hello");
    assert(trash_put(file));
    assert(access(file, F_OK) != 0);
    char trash_dir[PATH_MAX];
    assert(trash_files_dir(trash_dir, sizeof trash_dir, false));
    char trashed[PATH_MAX];
    snprintf(trashed, sizeof trashed, "%.4000s/hello world.txt",
             trash_dir);
    assert(access(trashed, F_OK) == 0);
    /* Restore refuses overwrite, then succeeds. */
    write_file(file, "new");
    assert(!trash_restore("hello world.txt"));
    unlink(file);
    assert(trash_restore("hello world.txt"));
    assert(access(file, F_OK) == 0);

    /* Duplicate names get unique trash entries. */
    assert(trash_put(file));
    write_file(file, "again");
    assert(trash_put(file));
    snprintf(trashed, sizeof trashed, "%.4000s/hello world.txt.1",
             trash_dir);
    assert(access(trashed, F_OK) == 0);
    assert(trash_empty() == 2);
    assert(access(trashed, F_OK) != 0);

    /* Archives: compress, extract, traversal refused. */
    char src[PATH_MAX];
    snprintf(src, sizeof src, "%s/doc.txt", dir);
    write_file(src, "contents");
    const char *names[] = {"doc.txt"};
    char archive[PATH_MAX];
    snprintf(archive, sizeof archive, "%s/out.tar.gz", dir);
    assert(archive_is_archive(archive));
    assert(archive_compress(dir, names, 1, archive));
    assert(!archive_compress(dir, names, 1, archive));
    char dest[PATH_MAX];
    snprintf(dest, sizeof dest, "%s/extracted", dir);
    assert(archive_extract(archive, dest));
    char extracted[PATH_MAX];
    snprintf(extracted, sizeof extracted, "%.4000s/doc.txt", dest);
    FILE *f = fopen(extracted, "r");
    assert(f);
    char buf[64] = "";
    assert(fgets(buf, sizeof buf, f));
    fclose(f);
    assert(!strcmp(buf, "contents"));
    assert(!archive_extract(archive, dest));

    /* Evil tar with ../ entry must be refused. */
    char evil[PATH_MAX];
    snprintf(evil, sizeof evil, "%s/evil.tar", dir);
    char cmd[PATH_MAX * 2];
    snprintf(cmd, sizeof cmd,
             "cd %s && tar -cf %s --transform 's|doc.txt|../evil.txt|' doc.txt 2>/dev/null",
             dir, evil);
    if (system(cmd) == 0) {
        char evil_dest[PATH_MAX];
        snprintf(evil_dest, sizeof evil_dest, "%s/evil-out", dir);
        assert(!archive_extract(evil, evil_dest));
    }
    puts("trash/archive ok");
    return 0;
}
