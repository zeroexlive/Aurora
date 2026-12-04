#include "shell_model.h"
#include <assert.h>
#include <string.h>

int main(void) {
    shell_surface_layout bg = shell_layout(SHELL_SURFACE_BACKGROUND, 1280, 800, 100);
    assert(bg.width == 1280 && bg.height == 800);
    assert(bg.exclusive_zone == -1 && !bg.input);
    assert(bg.keyboard == SHELL_KEYBOARD_NONE);

    shell_surface_layout panel = shell_layout(SHELL_SURFACE_PANEL, 1280, 800, 100);
    assert(panel.height == SHELL_PANEL_HEIGHT);
    assert(panel.exclusive_zone == SHELL_PANEL_HEIGHT);
    assert(panel.anchor == (SHELL_ANCHOR_TOP | SHELL_ANCHOR_LEFT | SHELL_ANCHOR_RIGHT));
    assert(panel.input);

    shell_surface_layout dock = shell_layout(SHELL_SURFACE_DOCK, 1280, 800, 100);
    assert(dock.width == SHELL_DOCK_WIDTH && dock.height == SHELL_DOCK_HEIGHT);
    assert(dock.x == (1280 - SHELL_DOCK_WIDTH) / 2);
    assert(dock.y == 800 - SHELL_DOCK_HEIGHT - SHELL_DOCK_MARGIN);
    assert(dock.keyboard == SHELL_KEYBOARD_ON_DEMAND);

    shell_surface_layout dock125 = shell_layout(SHELL_SURFACE_DOCK, 1280, 800, 125);
    assert(dock125.width == 650 && dock125.height == 110);

    shell_surface_layout small = shell_layout(SHELL_SURFACE_DOCK, 300, 200, 100);
    assert(small.width == 300 && small.x == 0 && small.y >= 0);

    shell_surface_layout launcher = shell_layout(SHELL_SURFACE_LAUNCHER, 1280, 800, 100);
    assert(launcher.width == 800 && launcher.height == 600);
    assert(launcher.x == 240 && launcher.y == 100);
    shell_surface_layout launcher_small = shell_layout(SHELL_SURFACE_LAUNCHER, 640, 480, 100);
    assert(launcher_small.width == 620 && launcher_small.height == 400);

    assert(shell_dock_hit(0, 0, 350, 82) == 0);
    assert(shell_dock_hit(349, 81, 350, 82) == 4);
    assert(shell_dock_hit(175, 41, 350, 82) == 2);
    assert(shell_dock_hit(-1, 0, 350, 82) == -1);
    assert(shell_dock_hit(350, 0, 350, 82) == -1);
    assert(shell_dock_hit(0, 82, 350, 82) == -1);

    shell_state state;
    shell_state_init(&state);
    assert(!state.launcher_open && state.dock_active == -1);
    assert(shell_state_dock_activate(&state, 0));
    assert(state.launcher_open && state.dock_active == 0);
    assert(shell_state_dock_activate(&state, 0));
    assert(!state.launcher_open);
    assert(!shell_state_dock_activate(&state, 3));
    assert(state.dock_active == 3 && !state.launcher_open);
    assert(!shell_state_dock_activate(&state, 9));
    assert(shell_state_toggle_launcher(&state) && state.launcher_open);

    assert(state.focus == -1);
    assert(shell_focus_move(&state, 1) == SHELL_FOCUS_LAUNCHER);
    assert(shell_focus_move(&state, 1) == SHELL_FOCUS_CONTROLS);
    assert(shell_focus_move(&state, -1) == SHELL_FOCUS_LAUNCHER);
    assert(shell_focus_move(&state, -1) == SHELL_FOCUS_COUNT - 1);
    assert(!strcmp(shell_focus_name(state.focus), "Settings"));
    assert(!strcmp(shell_focus_name(-1), "none"));

    assert(!strcmp(shell_surface_name(SHELL_SURFACE_DOCK), "dock"));
    assert(!strcmp(shell_surface_name((shell_surface_kind)99), "unknown"));
    return 0;
}
