#ifndef AURORA_SHELL_MODEL_H
#define AURORA_SHELL_MODEL_H
#include <stdbool.h>

/* Shared shell model: surface kinds, geometry, hit testing and
 * state shared by the X11 shell and the Wayland layer-shell
 * client. No X11 or Wayland types appear here; each platform maps
 * these values onto its own protocol (EWMH struts/window types on
 * X11, layer/anchor/exclusive-zone on Wayland). */

#define SHELL_DOCK_SLOTS 5
#define SHELL_DOCK_WIDTH 350
#define SHELL_DOCK_HEIGHT 82
#define SHELL_DOCK_MARGIN 8
#define SHELL_PANEL_HEIGHT 36
#define SHELL_LAUNCHER_MAX_WIDTH 800
#define SHELL_LAUNCHER_MAX_HEIGHT 600

typedef enum {
    SHELL_SURFACE_BACKGROUND = 0,
    SHELL_SURFACE_PANEL,
    SHELL_SURFACE_DOCK,
    SHELL_SURFACE_LAUNCHER,
    SHELL_SURFACE_CONTROLS,
    SHELL_SURFACE_TOAST,
    SHELL_SURFACE_COUNT
} shell_surface_kind;

/* Anchor bits; values intentionally match zwlr_layer_surface_v1
 * anchor so the Wayland client can pass them through, but the
 * model does not depend on that protocol. */
enum {
    SHELL_ANCHOR_TOP = 1,
    SHELL_ANCHOR_BOTTOM = 2,
    SHELL_ANCHOR_LEFT = 4,
    SHELL_ANCHOR_RIGHT = 8
};

typedef enum {
    SHELL_KEYBOARD_NONE = 0,
    SHELL_KEYBOARD_EXCLUSIVE = 1,
    SHELL_KEYBOARD_ON_DEMAND = 2
} shell_keyboard_mode;

typedef struct {
    int x, y, width, height;
    unsigned anchor;
    int exclusive_zone; /* -1: ignore, 0: none, >0: reserve */
    shell_keyboard_mode keyboard;
    bool input; /* false: empty input region */
} shell_surface_layout;

/* Keyboard focus order across panel and dock. */
typedef enum {
    SHELL_FOCUS_LAUNCHER = 0,
    SHELL_FOCUS_CONTROLS,
    SHELL_FOCUS_NOTIFICATIONS,
    SHELL_FOCUS_DOCK_0,
    SHELL_FOCUS_COUNT = SHELL_FOCUS_DOCK_0 + SHELL_DOCK_SLOTS
} shell_focus_item;

typedef struct {
    bool launcher_open;
    bool controls_open;
    int dock_active; /* slot index or -1 */
    unsigned workspace;
    bool dnd;
    int focus; /* shell_focus_item or -1 */
} shell_state;

const char *shell_surface_name(shell_surface_kind kind);
extern const char *const shell_dock_names[SHELL_DOCK_SLOTS];
/* Layout one surface on an output of the given logical size.
 * scale_percent is the UI scale bucket (100 = unscaled). */
shell_surface_layout shell_layout(shell_surface_kind kind,
                                  int output_width, int output_height,
                                  int scale_percent);
/* Dock slot at surface-local coordinates, or -1. */
int shell_dock_hit(int x, int y, int width, int height);
void shell_state_init(shell_state *state);
bool shell_state_toggle_launcher(shell_state *state);
int shell_focus_move(shell_state *state, int delta);
const char *shell_focus_name(int focus);
/* Activate a dock slot; returns true when the launcher should
 * toggle (slot 0 is the launcher slot, as on X11). */
bool shell_state_dock_activate(shell_state *state, int slot);

#endif
