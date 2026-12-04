#include "desktop_icons.h"

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

bool desktop_icons_dir(char *buf, size_t cap)
{
    const char *override = getenv("AURORA_DESKTOP_DIR");
    if (override && *override) {
        if (strlen(override) >= cap)
            return false;
        strcpy(buf, override);
        return true;
    }
    const char *home = getenv("HOME");
    if (!home || !*home)
        return false;
    /* XDG user dirs: XDG_DESKTOP_DIR="$HOME/Desktop" */
    const char *config = getenv("XDG_CONFIG_HOME");
    char path[1024];
    int n = config && *config
                ? snprintf(path, sizeof path, "%s/user-dirs.dirs",
                           config)
                : snprintf(path, sizeof path,
                           "%s/.config/user-dirs.dirs", home);
    if (n > 0 && (size_t)n < sizeof path) {
        FILE *f = fopen(path, "r");
        if (f) {
            char line[1024];
            while (fgets(line, sizeof line, f)) {
                const char *key = "XDG_DESKTOP_DIR=";
                if (strncmp(line, key, strlen(key)))
                    continue;
                char *value = line + strlen(key);
                if (*value == '"')
                    value++;
                char *end = value + strlen(value);
                while (end > value &&
                       (end[-1] == '"' || end[-1] == '\n' ||
                        end[-1] == '\r'))
                    *--end = '\0';
                const char *prefix = "$HOME";
                size_t plen = strlen(prefix);
                int written;
                if (!strncmp(value, prefix, plen) &&
                    (value[plen] == '/' || !value[plen]))
                    written = snprintf(buf, cap, "%s%s", home,
                                       value + plen);
                else
                    written = snprintf(buf, cap, "%s", value);
                fclose(f);
                return written > 0 && (size_t)written < cap &&
                       buf[0] == '/';
            }
            fclose(f);
        }
    }
    n = snprintf(buf, cap, "%s/Desktop", home);
    return n > 0 && (size_t)n < cap;
}

static const char *extension(const char *name)
{
    const char *dot = strrchr(name, '.');
    return dot && dot != name ? dot + 1 : "";
}

static bool has_ext(const char *name, const char *const *exts)
{
    const char *ext = extension(name);
    for (int i = 0; exts[i]; i++)
        if (!strcasecmp(ext, exts[i]))
            return true;
    return false;
}

static void guess_icon(desktop_icon *icon)
{
    static const char *const images[] = {"png", "jpg", "jpeg",
                                         "gif",  "webp", "svg",
                                         "bmp",  NULL};
    static const char *const audio[] = {"mp3", "ogg", "flac",
                                        "wav", "m4a", NULL};
    static const char *const video[] = {"mp4", "mkv", "webm",
                                        "avi", "mov", NULL};
    static const char *const archives[] = {"zip", "tar", "gz",
                                           "xz",  "bz2", "7z",
                                           "rar", NULL};
    static const char *const docs[] = {"pdf", "doc", "docx",
                                       "odt", "xls", "xlsx",
                                       "ppt", "pptx", NULL};
    const char *name = icon->name;
    if (icon->is_dir)
        strcpy(icon->icon, "folder");
    else if (has_ext(name, images))
        strcpy(icon->icon, "image-x-generic");
    else if (has_ext(name, audio))
        strcpy(icon->icon, "audio-x-generic");
    else if (has_ext(name, video))
        strcpy(icon->icon, "video-x-generic");
    else if (has_ext(name, archives))
        strcpy(icon->icon, "package-x-generic");
    else if (has_ext(name, docs))
        strcpy(icon->icon, "x-office-document");
    else
        strcpy(icon->icon, "text-x-generic");
}

/* Read Name=/Icon= from a .desktop file's [Desktop Entry]. */
static void parse_desktop_file(desktop_icon *icon)
{
    FILE *f = fopen(icon->path, "r");
    if (!f)
        return;
    char line[512];
    bool in_entry = false;
    while (fgets(line, sizeof line, f)) {
        size_t len = strlen(line);
        while (len && (line[len - 1] == '\n' ||
                       line[len - 1] == '\r'))
            line[--len] = '\0';
        if (line[0] == '[') {
            in_entry = !strcmp(line, "[Desktop Entry]");
            continue;
        }
        if (!in_entry)
            continue;
        if (!strncmp(line, "Name=", 5) && line[5])
            snprintf(icon->name, sizeof icon->name, "%.127s",
                     line + 5);
        else if (!strncmp(line, "Icon=", 5) && line[5])
            snprintf(icon->icon, sizeof icon->icon, "%.127s",
                     line + 5);
    }
    fclose(f);
}

static int icon_compare(const void *a, const void *b)
{
    const desktop_icon *x = a, *y = b;
    if (x->is_dir != y->is_dir)
        return x->is_dir ? -1 : 1;
    return strcasecmp(x->name, y->name);
}

size_t desktop_icons_scan(desktop_icon *out, size_t cap)
{
    if (!out || !cap)
        return 0;
    if (cap > DESKTOP_ICON_MAX)
        cap = DESKTOP_ICON_MAX;
    char dir[1024];
    if (!desktop_icons_dir(dir, sizeof dir))
        return 0;
    DIR *handle = opendir(dir);
    if (!handle)
        return 0;
    size_t count = 0;
    struct dirent *entry;
    while ((entry = readdir(handle)) && count < cap) {
        if (entry->d_name[0] == '.')
            continue;
        desktop_icon *icon = &out[count];
        memset(icon, 0, sizeof *icon);
        int n = snprintf(icon->path, sizeof icon->path, "%s/%s",
                         dir, entry->d_name);
        if (n < 0 || (size_t)n >= sizeof icon->path)
            continue;
        struct stat st;
        if (stat(icon->path, &st))
            continue;
        icon->is_dir = S_ISDIR(st.st_mode);
        snprintf(icon->name, sizeof icon->name, "%.127s",
                 entry->d_name);
        icon->is_app =
            !icon->is_dir &&
            !strcasecmp(extension(entry->d_name), "desktop");
        guess_icon(icon);
        if (icon->is_app) {
            strcpy(icon->icon, "application-x-executable");
            parse_desktop_file(icon);
        }
        count++;
    }
    closedir(handle);
    qsort(out, count, sizeof *out, icon_compare);
    return count;
}

bool desktop_icon_cell(size_t index, int width, int height,
                       int *x, int *y)
{
    int top = 52; /* below the panel */
    int rows = (height - top - 116) / DESKTOP_ICON_CELL_H;
    if (rows < 1)
        rows = 1;
    size_t col = index / (size_t)rows;
    size_t row = index % (size_t)rows;
    int cx = width - 16 - (int)(col + 1) * DESKTOP_ICON_CELL_W;
    if (cx < 368) /* keep clear of the widget column */
        return false;
    *x = cx;
    *y = top + (int)row * DESKTOP_ICON_CELL_H;
    return true;
}

int desktop_icon_hit(size_t count, int width, int height, int x,
                     int y)
{
    for (size_t i = 0; i < count; i++) {
        int cx, cy;
        if (!desktop_icon_cell(i, width, height, &cx, &cy))
            continue;
        if (x >= cx && x < cx + DESKTOP_ICON_CELL_W &&
            y >= cy && y < cy + DESKTOP_ICON_CELL_H)
            return (int)i;
    }
    return -1;
}

bool desktop_icon_open(const desktop_icon *icon)
{
    if (!icon || !icon->path[0])
        return false;
    pid_t pid = fork();
    if (pid < 0)
        return false;
    if (pid == 0) {
        setsid();
        if (icon->is_dir)
            execlp("aurora-files", "aurora-files", icon->path,
                   (char *)NULL);
        execlp("xdg-open", "xdg-open", icon->path, (char *)NULL);
        _exit(127);
    }
    return true;
}
