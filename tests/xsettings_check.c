/* Print the _XSETTINGS_SETTINGS contents, or "none". */
#include <X11/Xlib.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
    Display *display = XOpenDisplay(NULL);
    if (!display)
        return 1;
    char name[64];
    snprintf(name, sizeof name, "_XSETTINGS_S%d",
             DefaultScreen(display));
    Atom selection = XInternAtom(display, name, False);
    Window owner = XGetSelectionOwner(display, selection);
    if (owner == None) {
        puts("none");
        return 0;
    }
    Atom settings = XInternAtom(display, "_XSETTINGS_SETTINGS", False);
    Atom type;
    int format;
    unsigned long count, after;
    unsigned char *data = NULL;
    if (XGetWindowProperty(display, owner, settings, 0, 4096, False,
                           settings, &type, &format, &count, &after,
                           &data) != Success ||
        !data) {
        puts("unreadable");
        return 1;
    }
    for (unsigned long i = 0; i < count; i++)
        putchar(data[i] >= 32 && data[i] < 127 ? data[i] : '\n');
    putchar('\n');
    XFree(data);
    XCloseDisplay(display);
    return 0;
}
