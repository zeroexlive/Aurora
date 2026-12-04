/* Copy a fixture tree once through production fileops for benchmarks. */
#include "fileops.h"

#include <stdio.h>

int main(int argc, char **argv)
{
    if (argc != 3) {
        fprintf(stderr, "usage: %s SOURCE DESTINATION\n", argv[0]);
        return 2;
    }
    if (!fileops_copy(argv[1], argv[2], NULL, NULL)) {
        fprintf(stderr, "copy failed: %s -> %s\n", argv[1], argv[2]);
        return 1;
    }
    return 0;
}
