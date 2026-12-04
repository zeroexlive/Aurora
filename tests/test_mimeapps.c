#define _POSIX_C_SOURCE 200809L
#include "mimeapps.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

int main(void)
{
    char dir[] = "/tmp/aurora-mimeapps-XXXXXX";
    assert(mkdtemp(dir));
    setenv("XDG_CONFIG_HOME", dir, 1);

    char out[128];
    assert(!mimeapps_default("text/html", out, sizeof out));
    assert(!mimeapps_valid_id("../evil.desktop"));
    assert(!mimeapps_valid_id("noext"));
    assert(mimeapps_valid_id("org.mozilla.firefox.desktop"));

    const char *browser[] = {"x-scheme-handler/http",
                             "x-scheme-handler/https", "text/html"};
    assert(mimeapps_set(browser, 3, "firefox.desktop"));
    assert(mimeapps_default("text/html", out, sizeof out));
    assert(!strcmp(out, "firefox.desktop"));
    assert(mimeapps_default("x-scheme-handler/https", out,
                            sizeof out));

    /* Pre-existing unrelated sections survive a rewrite. */
    char path[512];
    snprintf(path, sizeof path, "%s/mimeapps.list", dir);
    FILE *f = fopen(path, "a");
    assert(f);
    fputs("[Added Associations]\ntext/plain=old.desktop;\n", f);
    fclose(f);
    const char *text[] = {"text/plain"};
    assert(mimeapps_set(text, 1, "gedit.desktop"));
    assert(mimeapps_default("text/plain", out, sizeof out));
    assert(!strcmp(out, "gedit.desktop"));
    assert(mimeapps_default("text/html", out, sizeof out));
    assert(!strcmp(out, "firefox.desktop"));
    f = fopen(path, "r");
    assert(f);
    char content[4096];
    size_t n = fread(content, 1, sizeof content - 1, f);
    content[n] = '\0';
    fclose(f);
    assert(strstr(content, "[Added Associations]"));
    assert(strstr(content, "text/plain=old.desktop;"));

    /* Replacement does not duplicate the key. */
    assert(mimeapps_set(browser, 3, "chromium.desktop"));
    assert(mimeapps_default("text/html", out, sizeof out));
    assert(!strcmp(out, "chromium.desktop"));
    struct stat st;
    assert(stat(path, &st) == 0);
    assert((st.st_mode & 0777) == 0600);

    assert(!mimeapps_set(browser, 3, "bad id.desktop"));
    const char *bad[] = {"not a mime"};
    assert(!mimeapps_set(bad, 1, "firefox.desktop"));
    unlink(path);
    rmdir(dir);
    puts("mimeapps ok");
    return 0;
}
