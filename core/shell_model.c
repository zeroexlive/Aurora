#include "shell_model.h"

const char *const shell_dock_names[SHELL_DOCK_SLOTS] = {
    "Files", "Browser", "Terminal", "Editor", "Settings"};

static int scaled(int value, int scale_percent) {
    if (scale_percent < 100) scale_percent = 100;
    if (scale_percent > 250) scale_percent = 250;
    return (value * scale_percent + 50) / 100;
}

const char *shell_surface_name(shell_surface_kind kind) {
    switch (kind) {
    case SHELL_SURFACE_BACKGROUND: return "background";
    case SHELL_SURFACE_PANEL: return "panel";
    case SHELL_SURFACE_DOCK: return "dock";
    case SHELL_SURFACE_LAUNCHER: return "launcher";
    case SHELL_SURFACE_CONTROLS: return "controls";
    case SHELL_SURFACE_TOAST: return "toast";
    default: return "unknown";
    }
}

shell_surface_layout shell_layout(shell_surface_kind kind,
                                  int output_width, int output_height,
                                  int scale_percent) {
    shell_surface_layout l = { 0 };
    if (output_width < 1) output_width = 1;
    if (output_height < 1) output_height = 1;
    switch (kind) {
    case SHELL_SURFACE_BACKGROUND:
        l.width = output_width;
        l.height = output_height;
        l.anchor = SHELL_ANCHOR_TOP | SHELL_ANCHOR_BOTTOM |
                   SHELL_ANCHOR_LEFT | SHELL_ANCHOR_RIGHT;
        l.exclusive_zone = -1;
        l.keyboard = SHELL_KEYBOARD_NONE;
        l.input = false;
        break;
    case SHELL_SURFACE_PANEL:
        l.width = output_width;
        l.height = scaled(SHELL_PANEL_HEIGHT, scale_percent);
        l.anchor = SHELL_ANCHOR_TOP | SHELL_ANCHOR_LEFT | SHELL_ANCHOR_RIGHT;
        l.exclusive_zone = l.height;
        l.keyboard = SHELL_KEYBOARD_NONE;
        l.input = true;
        break;
    case SHELL_SURFACE_DOCK: {
        int margin = scaled(SHELL_DOCK_MARGIN, scale_percent);
        l.width = scaled(SHELL_DOCK_WIDTH, scale_percent);
        if (l.width > output_width) l.width = output_width;
        l.height = scaled(SHELL_DOCK_HEIGHT, scale_percent);
        l.x = (output_width - l.width) / 2;
        l.y = output_height - l.height - margin;
        if (l.y < 0) l.y = 0;
        l.anchor = SHELL_ANCHOR_BOTTOM;
        l.exclusive_zone = 0;
        l.keyboard = SHELL_KEYBOARD_ON_DEMAND;
        l.input = true;
        break;
    }
    case SHELL_SURFACE_LAUNCHER: {
        int max_w = scaled(SHELL_LAUNCHER_MAX_WIDTH, scale_percent);
        int max_h = scaled(SHELL_LAUNCHER_MAX_HEIGHT, scale_percent);
        l.width = output_width > max_w + 20 ? max_w : output_width - 20;
        l.height = output_height > max_h + 50 ? max_h : output_height - 80;
        if (l.width < 1) l.width = 1;
        if (l.height < 1) l.height = 1;
        l.x = (output_width - l.width) / 2;
        l.y = (output_height - l.height) / 2;
        l.anchor = 0; /* centered by compositor/WM placement */
        l.exclusive_zone = 0;
        l.keyboard = SHELL_KEYBOARD_ON_DEMAND;
        l.input = true;
        break;
    }
    case SHELL_SURFACE_CONTROLS:
        l.width = scaled(360, scale_percent);
        l.height = scaled(460, scale_percent);
        if (l.width > output_width) l.width = output_width;
        if (l.height > output_height) l.height = output_height;
        l.x = output_width - l.width - scaled(12, scale_percent);
        l.y = scaled(SHELL_PANEL_HEIGHT + 8, scale_percent);
        l.anchor = SHELL_ANCHOR_TOP | SHELL_ANCHOR_RIGHT;
        l.exclusive_zone = 0;
        l.keyboard = SHELL_KEYBOARD_ON_DEMAND;
        l.input = true;
        break;
    case SHELL_SURFACE_TOAST:
        l.width = scaled(340, scale_percent);
        l.height = scaled(86, scale_percent);
        if (l.width > output_width) l.width = output_width;
        l.x = output_width - l.width - scaled(12, scale_percent);
        l.y = scaled(SHELL_PANEL_HEIGHT + 8, scale_percent);
        l.anchor = SHELL_ANCHOR_TOP | SHELL_ANCHOR_RIGHT;
        l.exclusive_zone = 0;
        l.keyboard = SHELL_KEYBOARD_NONE;
        l.input = true;
        break;
    default:
        break;
    }
    return l;
}

int shell_dock_hit(int x, int y, int width, int height) {
    if (width <= 0 || height <= 0 || x < 0 || y < 0 ||
        x >= width || y >= height)
        return -1;
    int slot = x * SHELL_DOCK_SLOTS / width;
    if (slot >= SHELL_DOCK_SLOTS) slot = SHELL_DOCK_SLOTS - 1;
    return slot;
}

void shell_state_init(shell_state *state) {
    state->launcher_open = false;
    state->controls_open = false;
    state->dock_active = -1;
    state->workspace = 0;
    state->dnd = false;
    state->focus = -1;
}

bool shell_state_toggle_launcher(shell_state *state) {
    state->launcher_open = !state->launcher_open;
    return state->launcher_open;
}

bool shell_state_dock_activate(shell_state *state, int slot) {
    if (slot < 0 || slot >= SHELL_DOCK_SLOTS) return false;
    state->dock_active = slot;
    if (slot == 0) {
        shell_state_toggle_launcher(state);
        return true;
    }
    return false;
}

int shell_focus_move(shell_state *state, int delta) {
    if (state->focus < 0)
        state->focus = delta < 0 ? SHELL_FOCUS_COUNT - 1 : 0;
    else {
        state->focus = (state->focus + delta) % SHELL_FOCUS_COUNT;
        if (state->focus < 0) state->focus += SHELL_FOCUS_COUNT;
    }
    return state->focus;
}

const char *shell_focus_name(int focus) {
    switch (focus) {
    case SHELL_FOCUS_LAUNCHER: return "launcher";
    case SHELL_FOCUS_CONTROLS: return "controls";
    case SHELL_FOCUS_NOTIFICATIONS: return "notifications";
    default:
        if (focus >= SHELL_FOCUS_DOCK_0 && focus < SHELL_FOCUS_COUNT)
            return shell_dock_names[focus - SHELL_FOCUS_DOCK_0];
        return "none";
    }
}
