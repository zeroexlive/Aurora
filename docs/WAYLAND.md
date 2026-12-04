# Wayland integration (0.26, in progress)

Aurora's Wayland support is an experimental layer-shell client,
`aurora-wayland-preview`. It is not a compositor and not a full
Aurora session; the X11 session remains the supported desktop.

## Supported compositor

Explicitly supported for the preview: **wlroots-based compositors**
exposing `zwlr_layer_shell_v1` (sway, labwc, Wayfire, Hyprland
class). Verified 2026-12-04 against sway running headless
(pixman renderer, 1280x800 HEADLESS-1 output, Alpine sway/wlroots
0.18 binaries under the musl loader on the x86_64 VM):

- `--probe` reported `layer-shell-v4 xdg-wm-base-v5 seat=1
  outputs=1` and exited 0.
- The preview created background (wallpaper gradient), top panel
  (40px, exclusive zone 40) and bottom dock layer surfaces,
  rendered SHM buffers, stayed up, and exited cleanly on SIGTERM.

Not supported: Weston (no layer-shell protocol) and cage (kiosk,
xdg-shell only; `--probe` correctly failed there with the missing
global named). GNOME/KDE compositors do not expose layer-shell
either, so Wayland stays experimental until Aurora either targets
wlroots compositors only or grows its own compositor.

## Protocol bindings

Bindings are generated at build time by `wayland-scanner` from
vendored XML in `protocols/`:

- `wlr-layer-shell-unstable-v1.xml` (wlr-protocols, permissive
  license in the file header)
- `xdg-shell.xml` (wayland-protocols, permissive license in the
  file header)
- `wlr-virtual-pointer-unstable-v1.xml` and
  `virtual-keyboard-unstable-v1.xml` (test injector only)

The previous hand-written wire-interface subset is gone. If
`wayland-scanner` or wayland-client development files are missing,
CMake skips the preview with a status message.

## Shared shell model

`include/shell_model.h` / `core/shell_model.c` hold surface kinds,
layout (size/anchor/exclusive zone/keyboard mode/input policy),
dock hit testing and shell state with no X11 or Wayland types.
The Wayland preview builds its background/panel/dock/launcher
surfaces from the model (real Aurora geometry: 36px panel,
350x82 dock), dock slot 0 toggles a launcher layer surface, and
the X11 side takes its dock/panel constants from the same model
(`include/dock.h`, `include/design_tokens.h`). Unit coverage:
CTest `shell-model`. Layout uses each output's real tracked size.

## Bug found by real-compositor testing

Sway sends repeated layer-surface configures at the same size.
The preview re-rendered on each one; because the compositor still
holds the previous buffer, pending buffers accumulated until the
12-buffer cap failed the client. It now skips re-rendering when
the configured size is unchanged.

## Input

Seat handling added 2026-12-04: the preview binds `wl_seat`,
tracks capabilities, and attaches pointer/keyboard listeners as
they appear. The background surface keeps an empty input region;
panel and dock receive pointer input, and the dock requests
on-demand keyboard interactivity (layer-shell v4). Pointer button
presses toggle the dock highlight; keyboard input is decoded with
xkbcommon from the compositor keymap, and `q`/Escape quits.

Verified under sway headless with virtual input injection
(`tests/wayland_inject.c`, using
`zwlr_virtual_pointer_manager_v1` and
`zwp_virtual_keyboard_manager_v1`): pointer entered the dock at
160,28, button press/release arrived, keyboard focus entered the
dock after the click, and the injected `q` key was decoded and
quit the preview cleanly. Note `seat-caps=0` in `--probe` output
on headless sway: no physical devices exist until a virtual
device is created, so capabilities arrive later.

## Surface content

Real content added 2026-12-04: text is rendered into the SHM
buffers with FreeType/fontconfig (sans). The panel shows
"Aurora", the workspace number and a live clock; dock tiles are
labelled from the shared shell model (`shell_dock_names`, also
used by the X11 dock); the launcher lists real desktop entries
from the shared launcher index with categories and count,
typing edits the search query (Backspace works, Enter launches
the first match through the same `gio launch` path as X11,
Escape closes/quits). Verified under sway headless including a
screencopy screenshot showing panel clock and dock labels.
Wallpaper and icons added 2026-12-04: the background decodes
the PNG wallpaper (AURORA_WALLPAPER, then
~/.local/share/aurora-native/wallpaper.png, then
/usr/share/aurora-native/wallpaper.png, then assets/wallpaper.png
for development) and fills each output with center-crop;
launcher entries show their real PNG icons via the shared
icon-theme lookup with a bounded cache, and dock tiles use
generic icon names (folder/web-browser/utilities-terminal/
text-editor/preferences-system) when the theme provides PNGs,
falling back to coloured tiles (this VM's hicolor theme has no
generic PNGs, so dock tiles stay coloured here; LibreOffice's
launcher icon renders). Tray and controls added 2026-12-04: the preview runs the shared
SNI watcher/host (when GIO is available) and draws tray items in
the panel before the clock (PNG icon or "*" fallback), click
sends Activate; clicking the clock area toggles a controls
layer surface (new SHELL_SURFACE_CONTROLS in the shared model,
360x460 top-right) showing Wi-Fi/Bluetooth/volume/brightness/
battery/media state from the shared controls worker, with
Wi-Fi/Bluetooth/mute row toggles. Verified under sway + a
private session bus with the fake SNI item registered and
visible in the panel. Notifications added 2026-12-04: the preview owns
org.freedesktop.Notifications through the shared store/D-Bus
service (when GIO is available) and shows a toast layer surface
(new SHELL_SURFACE_TOAST, 340x86 top-right) with app, summary,
body and PNG icon for five seconds, honoring DND except for
critical urgency; click invokes the default action and closes
unless resident. Verified under sway + private session bus with
a gdbus Notify call rendered in a screencopy screenshot.
Notification history and DBusMenu rendering are not in the
Wayland surfaces yet.

## Outputs

`wl_output` tracking added 2026-12-04: name, current mode and
integer scale per output (up to four), `--probe` reports the
primary size, layer surfaces are created on their output with
model layout at that output's real size, and secondary outputs
get their own background+panel surfaces (dock/launcher stay
primary, as on X11). Hotplug verified under sway headless:
`swaymsg create_output` added HEADLESS-2 1920x1080 at runtime
and the preview created its background+panel surfaces without
restarting. Output removal destroys that output's surfaces.

## Clipboard and screenshot

Clipboard uses `zwlr_data_control_manager_v1` (no surface focus
needed, as a shell clipboard manager requires): the preview
receives selection offers, reads `text/plain` selections, and
sets the selection on the `c` key. Screenshot uses
`zwlr_screencopy_manager_v1`: `--screenshot file.ppm` captures
the first output to a PPM. These are the wlroots-native paths;
xdg-desktop-portal equivalents need a running portal service and
remain unimplemented. `--probe` reports `clipboard=` and
`screencopy=` availability.

Verified under sway headless 2026-12-04: the injector set the
selection to `aurora-clipboard-test` via data-control and the
preview read it back; `--screenshot` produced a 1280x800 PPM.
A flush bug was found here: the receive request must be flushed
before reading the pipe, or the source never writes.

## Test

`tests/wayland_preview.py` (CTest `wayland-preview`) probes, runs
the preview, injects a clipboard selection, dock click and `q` key,
captures a screenshot, and checks the event log when `WAYLAND_DISPLAY` is set; it skips (77) otherwise.
Run it inside a wlroots compositor session; a skipped run is not
a pass.

## Remaining for 0.26

- Real panel/dock/launcher content: surfaces use the shared
  model geometry/state but still render placeholder patterns
  instead of apps, clock, tray and search.
- Real-device input: cursor rendering, touch, gestures, key repeat.
- xdg-desktop-portal clipboard/screenshot (needs a portal
  service); wlroots-native data-control/screencopy are used.
- Fractional scale / transform handling beyond integer wl_output scale.
- Decide: wlroots-only session support vs Aurora compositor.
