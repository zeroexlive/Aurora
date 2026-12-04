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

The previous hand-written wire-interface subset is gone. If
`wayland-scanner` or wayland-client development files are missing,
CMake skips the preview with a status message.

## Bug found by real-compositor testing

Sway sends repeated layer-surface configures at the same size.
The preview re-rendered on each one; because the compositor still
holds the previous buffer, pending buffers accumulated until the
12-buffer cap failed the client. It now skips re-rendering when
the configured size is unchanged.

## Test

`tests/wayland_preview.py` (CTest `wayland-preview`) probes and
runs the preview for two seconds when `WAYLAND_DISPLAY` is set,
and skips (77) otherwise. Run it inside a wlroots compositor
session; a skipped run is not a pass.

## Remaining for 0.26

- Shared shell model without X11 types leaking in: the preview
  still renders its own placeholder surfaces instead of the real
  panel/dock/launcher model.
- Input: seat pointer/keyboard, focus, keyboard interactivity.
- Portals for clipboard/screenshot; data-control or portal
  clipboard, screencopy or portal screenshot.
- Output hotplug/scale handling and per-output surfaces.
- Decide: wlroots-only session support vs Aurora compositor.
