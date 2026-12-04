/* Test-only virtual input injector for wlroots compositors.
 * Moves a virtual pointer to the preview dock, clicks it, then
 * sends a virtual 'q' key. Requires zwlr_virtual_pointer_manager_v1
 * and zwp_virtual_keyboard_manager_v1 (sway exposes both). */
#include <wayland-client.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/mman.h>
#include <xkbcommon/xkbcommon.h>
#include "wlr-virtual-pointer-unstable-v1-client-protocol.h"
#include "virtual-keyboard-unstable-v1-client-protocol.h"
#include "wlr-data-control-unstable-v1-client-protocol.h"

struct app {
    struct wl_display *display;
    struct wl_seat *seat;
    struct zwlr_virtual_pointer_manager_v1 *pointer_manager;
    struct zwp_virtual_keyboard_manager_v1 *keyboard_manager;
    struct zwlr_data_control_manager_v1 *data_manager;
};
static void global(void *data, struct wl_registry *r, uint32_t name,
                   const char *iface, uint32_t version) {
    struct app *a = data;
    (void)version;
    if (!strcmp(iface, wl_seat_interface.name) && !a->seat)
        a->seat = wl_registry_bind(r, name, &wl_seat_interface, 1);
    else if (!strcmp(iface, zwlr_virtual_pointer_manager_v1_interface.name))
        a->pointer_manager = wl_registry_bind(
            r, name, &zwlr_virtual_pointer_manager_v1_interface, 1);
    else if (!strcmp(iface, zwlr_data_control_manager_v1_interface.name))
        a->data_manager = wl_registry_bind(
            r, name, &zwlr_data_control_manager_v1_interface, 1);
    else if (!strcmp(iface, zwp_virtual_keyboard_manager_v1_interface.name))
        a->keyboard_manager = wl_registry_bind(
            r, name, &zwp_virtual_keyboard_manager_v1_interface, 1);
}
static void global_remove(void *data, struct wl_registry *r, uint32_t name) {
    (void)data; (void)r; (void)name;
}
static void source_send(void *data, struct zwlr_data_control_source_v1 *source,
                        const char *mime, int32_t fd) {
    (void)data; (void)source; (void)mime;
    const char *text = "aurora-clipboard-test\n";
    ssize_t ignored = write(fd, text, strlen(text)); (void)ignored;
    close(fd);
}
static void source_cancelled(void *data, struct zwlr_data_control_source_v1 *source) {
    (void)data; zwlr_data_control_source_v1_destroy(source);
}
static const struct zwlr_data_control_source_v1_listener source_listener = {
    .send = source_send, .cancelled = source_cancelled
};
static const struct wl_registry_listener registry_listener = {
    .global = global, .global_remove = global_remove
};

int main(void) {
    struct app a = { 0 };
    a.display = wl_display_connect(NULL);
    if (!a.display) { fprintf(stderr, "no Wayland connection\n"); return 1; }
    struct wl_registry *registry = wl_display_get_registry(a.display);
    wl_registry_add_listener(registry, &registry_listener, &a);
    wl_display_roundtrip(a.display);
    if (!a.seat || !a.pointer_manager || !a.keyboard_manager) {
        fprintf(stderr, "virtual pointer/keyboard globals missing "
                "seat=%d pointer=%d keyboard=%d\n",
                !!a.seat, !!a.pointer_manager, !!a.keyboard_manager);
        return 1;
    }
    if (a.data_manager) {
        struct zwlr_data_control_device_v1 *device =
            zwlr_data_control_manager_v1_get_data_device(a.data_manager, a.seat);
        struct zwlr_data_control_source_v1 *source =
            zwlr_data_control_manager_v1_create_data_source(a.data_manager);
        zwlr_data_control_source_v1_add_listener(source, &source_listener, NULL);
        zwlr_data_control_source_v1_offer(source, "text/plain;charset=utf-8");
        zwlr_data_control_device_v1_set_selection(device, source);
        wl_display_roundtrip(a.display);
        usleep(300000);
    }
    struct zwlr_virtual_pointer_v1 *pointer =
        zwlr_virtual_pointer_manager_v1_create_virtual_pointer(
            a.pointer_manager, a.seat);
    /* Dock slot 0: 350x82 dock anchored bottom-center of 1280x800. */
    zwlr_virtual_pointer_v1_motion_absolute(pointer, 0, 500, 750, 1280, 800);
    zwlr_virtual_pointer_v1_frame(pointer);
    wl_display_roundtrip(a.display);
    usleep(200000);
    zwlr_virtual_pointer_v1_button(pointer, 0, 0x110, 1); /* BTN_LEFT */
    zwlr_virtual_pointer_v1_frame(pointer);
    wl_display_roundtrip(a.display);
    usleep(200000);
    zwlr_virtual_pointer_v1_button(pointer, 0, 0x110, 0);
    zwlr_virtual_pointer_v1_frame(pointer);
    wl_display_roundtrip(a.display);
    usleep(300000);

    struct zwp_virtual_keyboard_v1 *keyboard =
        zwp_virtual_keyboard_manager_v1_create_virtual_keyboard(
            a.keyboard_manager, a.seat);
    struct xkb_context *ctx = xkb_context_new(XKB_CONTEXT_NO_FLAGS);
    struct xkb_keymap *keymap = ctx
        ? xkb_keymap_new_from_names(ctx, NULL, XKB_KEYMAP_COMPILE_NO_FLAGS)
        : NULL;
    char *map = keymap
        ? xkb_keymap_get_as_string(keymap, XKB_KEYMAP_FORMAT_TEXT_V1) : NULL;
    if (!map) { fprintf(stderr, "keymap compile failed\n"); return 1; }
    size_t size = strlen(map) + 1;
    FILE *f = tmpfile();
    if (!f || fwrite(map, 1, size, f) != size) return 1;
    fflush(f);
    zwp_virtual_keyboard_v1_keymap(keyboard,
                                   WL_KEYBOARD_KEYMAP_FORMAT_XKB_V1,
                                   fileno(f), (uint32_t)size);
    wl_display_roundtrip(a.display);
    usleep(200000);
    zwp_virtual_keyboard_v1_key(keyboard, 0, 1, 1); /* KEY_ESC */
    wl_display_roundtrip(a.display);
    usleep(200000);
    zwp_virtual_keyboard_v1_key(keyboard, 0, 1, 0);
    wl_display_roundtrip(a.display);
    usleep(300000);
    fclose(f);
    free(map);
    xkb_keymap_unref(keymap);
    xkb_context_unref(ctx);
    zwp_virtual_keyboard_v1_destroy(keyboard);
    zwlr_virtual_pointer_v1_destroy(pointer);
    wl_display_disconnect(a.display);
    puts("injected pointer click and escape key");
    return 0;
}
