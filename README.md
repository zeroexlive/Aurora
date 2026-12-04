# Aurora Native — complete-desktop work in progress

Aurora is an alpha, independent, lightweight Linux desktop
(X11 session with Openbox; experimental Wayland layer-shell
client for wlroots compositors). The goal is a complete
Xfce-class desktop with Aurora's own shell and visual identity.
The honest feature-by-feature checklist against Xfce, including
what is Done/Partial/Missing, is `docs/XFCE-PARITY.md`.

Install on Ubuntu/Debian as your normal user:

```sh
sudo apt install build-essential cmake pkg-config libx11-dev \
  libxext-dev libpng-dev libglib2.0-dev libxft-dev \
  libfontconfig1-dev libcairo2-dev python3 xvfb openbox dbus-x11 x11-utils
bash install.sh
```

This installs into `~/.local` and does not replace your existing
desktop. Keep your current session as a fallback; Aurora is
alpha and a real display-manager login is not yet verified.

Settings → Apps chooses default browser, mail, file manager,
text editor, image, PDF, and media applications (written to
the standard `mimeapps.list`). Settings → Panel controls panel position (top by default, or
bottom; right-clicking the panel also toggles it), dock
size and autohide, 12h/24h panel clock, and taskbar buttons.

Bundled utilities: `aurora-utilities calc|notes [file]|tasks|image <file>`
(calculator, text editor/notes, task manager, image viewer),
each with a desktop entry. `aurora-logout` offers lock/log out/suspend/hibernate/
restart/shut down with confirmation; logout saves open windows
and `session-restore=on` in the Aurora config relaunches them
at next login. `aurora-appfinder` searches installed applications; prefix
with `>` to run a command directly (shell-free, with history).

Files has a Trash place (R restores, Empty clears with
confirmation) and an Archive button that compresses the
selection to `.tar.gz` or extracts tar/zip archives after
validating entries against path traversal.

Desktop icons come from your Desktop folder (XDG user dirs):
click to select, double-click to open (folders in Aurora Files,
files and `.desktop` launchers via `xdg-open`); toggle them in
Settings → General. The panel has taskbar window buttons for the
current workspace: click to activate, click the active window to
minimize it, middle-click to close.

## Third-party icons, themes, fonts, cursors, wallpapers

`aurora-appearance` installs assets from a directory, a loose
font/wallpaper file, or a `.tar`/`.tar.gz`/`.tar.xz`/`.zip`
archive into your user XDG locations (never system dirs), with
archive traversal/symlink rejection and size caps:

```sh
aurora-appearance install ~/Downloads/Papirus.tar.gz
aurora-appearance install ~/Downloads/MyTheme.zip
aurora-appearance install ~/Downloads/Inter.ttf
aurora-appearance list
aurora-appearance use icons Papirus
aurora-appearance use gtk MyTheme
aurora-appearance use fonts Inter
aurora-appearance use wallpapers ~/Pictures/wall.png
aurora-appearance current
aurora-appearance remove icons Papirus --yes
aurora-ctl reload-settings   # apply to the running shell
```

You can also import and pick assets in Aurora Settings → Theme:
"Import theme/font..." opens a file picker (starting in
Downloads) for archives, fonts, wallpapers, or a theme folder,
selects the installed asset, and Apply makes it live.
Selecting an icon/GTK/cursor theme or font enables Aurora's
opt-in XSETTINGS publishing so GTK/Qt apps follow; no other
desktop's configuration is written. Wallpapers must be PNG or
JPEG; fonts TTF/OTF/TTC. SVG icons render through librsvg when
it is installed at runtime (`librsvg2-2` on Ubuntu); without it
they fall back to procedural tiles. The shell renders text through
Xft/fontconfig when available, so installed fonts apply to
Aurora surfaces.

# Aurora Native 0.18 Alpha — Wayland foundation

This cumulative release retains the X11 desktop/session. It adds a separate **experimental, noninteractive Wayland layer-shell preview**, not a full Wayland shell or compositor. `aurora-backend detect` reports display environment variables (not a connectivity check). `aurora-backend x11 --desktop` explicitly runs the existing X11 core. `aurora-backend wayland-preview --probe` checks the Wayland registry for wl_compositor, wl_shm and zwlr_layer_shell_v1. `aurora-backend wayland-preview` explicitly creates a gradient background, top panel (40 logical pixels, requests exclusive zone), and bottom dock (320 x 58). These are decorative, input-transparent surfaces; no application launch, real wallpaper, IPC, window management, keyboard, notification service, tray, or session registration in the Wayland preview. Shared C palette engine is reused with fixed violet seed. No automatic switching of existing sessions. Do not start a second shell on your daily compositor; use a nested disposable compositor supporting wlr-layer-shell, e.g. Sway, with an isolated configuration. GNOME/KDE support cannot be assumed. Stop the preview with Ctrl+C in its terminal. XWayland app support depends on compositor configuration.

Build: install `pkg-config libwayland-dev` (Wayland client >= 1.20), then `AURORA_USE_CUI=OFF AURORA_USE_WAYLAND=ON bash install.sh`. If headers are absent, CMake skips the preview; `AURORA_USE_WAYLAND=OFF` explicitly excludes it. Existing X11 dependencies are still required. The implementation uses version 1 layer-shell wire descriptors, SHM buffers and configure/ack/commit; reference: https://wayland.app/protocols/wlr-layer-shell-unstable-v1 . No continuous drawing; render on configure. Bounds: at most 16 million pixels per buffer, 12 pending buffers and 128 MiB of pending pixel allocations. No multimonitor or HiDPI support. Wayland compilation and compositor execution **not verified** (development headers and compositor absent). The Xlib build with -Werror and 12/12 CTest tests passed, including display-environment detection. CUI and GIO remain unverified. No claim of Wayland production readiness. Next: compile and exercise preview under nested compositor, replace direct protocol descriptions with generated bindings, then build proper backend abstraction and interactive shell integration.

# Aurora Native 0.17 Alpha — Motion Engine

Runtime palette shared by native panel, dock, launcher, controls, desktop widgets, notifications and Mission Control. The wallpaper decoder supplies a bounded sample (at most 4096 pixels); a 512-bin RGB histogram selects the most populated sufficiently colorful bin, with violet fallback. The seed is cached in memory. Light/dark palettes use RGB mixing and WCAG contrast calculation for primary/text. This is not Material Color Utilities or a complete accessibility certification. Some decorative colors remain fixed. File manager remains on its original independent palette. No GTK/Qt theme changes, graphical theme picker, live wallpaper path changes or compositor blur. Settings persist in the existing private config directory. Run inside Aurora: `aurora-settings set theme light`, `aurora-settings set theme dark`, `aurora-settings set accent 1177aa`, `aurora-settings set accent auto`. Accent values are six hex digits without # or auto. Automatic extraction occurs at desktop startup; without a wallpaper violet is used. Xlib strict MinSizeRel build and all ten CTest tests passed, including persistence and palette contrast tests. CUI and GIO development backend still unverified. No visual inspection performed for this release. Use separate XDG_CONFIG_HOME for test sessions.

# Aurora Native 0.15 Alpha — Mission Control

Open via `aurora-ctl mission` or right-click Aurora logo in the panel. Uses the same X11 connection and process as the shell. Displays up to eight workspace tabs and 256 EWMH clients in the selected workspace, excluding dock, desktop, notifications and skip-taskbar windows. Click a window card to request workspace switch and activation; right-click requests move to next workspace. Escape closes, Page Up/Down paginate. Requires EWMH window manager; no live thumbnails, workspace creation/deletion, global shortcuts, Unicode typography or multi-monitor support. Cards are title-only, not screenshots. Xlib build tested; CUI and GIO remain unverified. Activation/move requests require real WM testing.

# Aurora Native 0.14 Alpha — Aurora Files

Native C17/Xlib file browser, independent of Thunar. Launch `aurora-files [directory]` or the Files dock shortcut. The installed desktop entry is discoverable when ~/.local/bin is on PATH. Grid/list, home places, hidden files, current-directory search, navigation, mkdir, rename without overwrite, Trash confirmation via `gio trash`, file opening via `xdg-open`, single regular-file copy and same-filesystem cut/paste. Ctrl+C/X/V are internal to this window, F2 rename, Delete trash, F5 refresh, Ctrl+F search, Enter open, Backspace parent, Page Up/Down pagination. Double-click opens. Requires Linux renameat2 support. No default MIME associations modified. File operations are synchronous, no recursive copy, no permanent delete, no tabs or multiselect, no thumbnail/Unicode rendering, no device management. Sidebar uses conventional home subdirectories, not localized XDG paths. Trash request is asynchronous, refresh to verify. Use only on test data for now. Xlib renderer with shared design colors, not CUI. Nine CTest tests passed with -Werror, plus window creation and WM_CLASS checked in Xvfb. Interactive editing, real trash and desktop launch not tested. CUI and GIO notification backend remain unverified.

# Aurora Native 0.13 Alpha — Settings Manager

## New in 0.13

Persistent preferences for profile, wallpaper scaling mode, widgets and DND. Stored separately under `$XDG_CONFIG_HOME/aurora-native` (default `~/.config/aurora-native`), private directory and files, validated enumerated values and atomic replacement. Existing XFCE configuration is untouched. Environment overrides for profile and wallpaper mode take precedence on startup. `aurora-settings show` lists saved preferences; `aurora-settings set profile lite` applies and persists via IPC; `aurora-settings reset` applies defaults to a running desktop (not transactional). Run commands inside the Aurora session to reach its private IPC socket. Settings changed through the existing controls and desktop menu are also persisted. Save errors are reported in stderr or IPC. Test sessions should set a separate XDG_CONFIG_HOME to avoid sharing preferences. Concurrent sessions share preferences by default (last write wins).

No graphical settings app, wallpaper path persistence, display/input configuration, global shortcuts, backup/restore or theme switching yet. Xlib build tested; CUI and real D-Bus service remain unverified.

# Aurora Native 0.11 Alpha — Notification Service


Standalone X11 shell prototype. This cumulative release includes the desktop wallpaper, panel, dock, popup, performance profiles and IPC from 0.5. No XFCE desktop services are required by the shell itself; an EWMH-compatible window manager is recommended. No existing XFCE settings or autostart files are changed.

## Build and test

Ubuntu/Debian dependencies: `build-essential cmake git libx11-dev libpng-dev python3 xvfb x11-utils xserver-xephyr libglib2.0-bin`. Optional: `libjpeg-dev` for JPEG wallpapers (without it, CMake warns and PNG wallpapers still work), `libglib2.0-dev` for the GIO notification service, `libwayland-dev` for the experimental Wayland preview.

Run `AURORA_USE_CUI=OFF bash install.sh` as your normal user for the Xlib backend. `bash install.sh` attempts the optional CUI 1.5.0 backend (network access required to fetch CUI). For an offline CUI build from a local checkout at the pinned v1.5.0 tag, configure with `-DAURORA_USE_CUI=ON -DAURORA_CUI_SOURCE_DIR=/path/to/CUI`. The installer builds, runs CTest, then installs into `~/.local`.

Verified 2026-12-04 (Ubuntu 24.04, GCC 13.3, CMake 3.28, MinSizeRel): strict Xlib build (`-Werror`), CUI v1.5.0 build, and Wayland-preview build all compile; 11 of 12 CTest tests pass in each, with the integration test skipped because `xprop` is absent in that environment. Both renderers were run in Xvfb at 1280x800 (`renderer=xlib` and `renderer=cui-software`); the CUI build gives anti-aliased text at roughly 464 KiB binary / 26 MiB PSS versus 109 KiB / 10 MiB PSS for Xlib in that smoke test. GIO and Wayland code compile, but D-Bus runtime behavior and a real Wayland compositor run remain unverified.

## Try in isolation

1. Stop any previous Aurora instance with `~/.local/bin/aurora-ctl quit` if running.
2. Start `Xephyr :90 -screen 1280x800 -nolisten tcp` in one terminal.
3. In another terminal, optionally start an EWMH-compatible WM on that display (e.g. `DISPLAY=:90 xfwm4 --sm-client-disable --compositor=off &`).
4. Run `DISPLAY=:90 ~/.local/bin/aurora-native --desktop`.
5. Click the Aurora logo/text at the panel's left edge, or run `~/.local/bin/aurora-ctl launcher` in another terminal. Type to filter, Backspace to erase, Enter to launch the first visible result, Page Up/Down to browse, Escape to close. Click cards to launch. Controls and launcher are mutually exclusive. `aurora-ctl status` reports launcher state.
6. `aurora-ctl quit` stops the shell. Close Xephyr afterwards.

## Launcher implementation

- One native undecorated EWMH utility surface, in the same process/event loop as the desktop, dock and panel.
- Scans `XDG_DATA_HOME/applications` and `XDG_DATA_DIRS` application folders, honoring user overrides, Hidden, NoDisplay, and TryExec for basic desktop entries. Nested folders supported, capped at 4096 records. Refreshes on opening.
- Search by name, desktop ID and coarse category, ASCII case-insensitive; twelve results per page. Uses base Name rather than localized variants.
- Launches using `gio launch <absolute desktop-file path>` via fork/exec, not a shell. The request being accepted does not guarantee app launch success. Desktop entries are executable application definitions: use trusted entries only.
- Initial-letter color tiles, not real icon themes; fixed dock shortcuts retained. Full desktop-entry specification, DBus-only apps, OnlyShowIn/NotShowIn, Unicode/IME input, dynamic pinning and app icon integration remain future work. Flatpak/Snap entries may be indexed if exported to XDG_DATA_DIRS, not verified here.
- Fixed geometry, one display, minimum 640x480 for launcher. No actual blur or live thumbnails. Real WM behavior and visual parity with the approved mockup are unverified.

## Commands

`aurora-ctl ping`, `status`, `launcher`, `toggle`, `quit`, `profile lite|balanced|ultra`, `wallpaper fill|fit|stretch|center`.

`AURORA_WALLPAPER=/absolute/path.png` and `AURORA_WALLPAPER_MODE=fill` may be set at startup.

## Verification

GCC with -Werror, Xlib backend; CTest integration with Xvfb (surface properties, IPC, launcher/popup switching, wallpaper modes, cleanup) and launcher index test (search, user overrides, Hidden/NoDisplay/TryExec). Application launch on a real desktop, CUI build and Xfwm4 interaction are not verified. No benchmark performed.

## Native 0.7 — Control Center
The native popup now provides Wi-Fi, Bluetooth, brightness, volume, mute,
MPRIS media controls, battery capacity, and shell performance profiles.
Click sliders to set values. Refresh queries current state; actions also query
state again. Unknown services are shown as unavailable. Commands run in a
short-lived child with bounded command timeouts, not in the X11 event loop.
Optional runtime tools: network-manager (nmcli), bluez, pulseaudio-utils,
brightnessctl, playerctl, coreutils. No root required; authorization is handled
by the system. Be aware that radio/audio/brightness changes affect the host
system even when testing in Xephyr. No power actions or desktop theme changes
are implemented yet. No automatic periodic service polling. Command failures
are reflected only through the refreshed state, not detailed error messages.
Tested with Xlib and mocked service commands; CUI build and real hardware
integration are not verified. Single-display fixed-size popup.

## Desktop widgets (0.8)
Native desktop clock, calendar, CPU/RAM/root filesystem utilization and aggregate non-loopback network traffic. No Conky or extra daemon. Xlib widget overlay works independently of the optional CUI renderer. CPU and network need two samples; unavailable values show --. Balanced/Ultra sample every 3 seconds; Lite every 10 seconds and hides the calendar. Calendar is omitted on short screens. `aurora-ctl widgets off` or `on` toggles the widgets for the running session. Widgets are fixed-position, opaque, not draggable; no music/weather widget yet. No system configuration changes.

## Independent session (0.9)
Install as ordinary user using `AURORA_USE_CUI=OFF bash install.sh`. Install Openbox, dbus, x11-utils, python3 and gio (libglib2.0-bin on Ubuntu). The default WM is Openbox; `AURORA_WM=xfwm4` is optional and not tested in this release. No XFCE session or panel is started by Aurora. In a separate Xephyr display, run `DISPLAY=:90 ~/.local/bin/aurora-session` (no existing WM on that display). The session runs its own private IPC namespace. A terminal launched from Aurora inherits it, and can run `aurora-ctl quit` to end the session. For an external terminal, set `AURORA_IPC_RUNTIME` to the corresponding private directory under `$XDG_RUNTIME_DIR/aurora-session.*` before calling aurora-ctl; never guess if multiple sessions exist. Closing Xephyr also ends the session. 
To register a login session, after user installation run `sudo sh session/register.sh` from the extracted source. This only creates a session descriptor and a small system launcher; it does not switch display managers or edit XFCE settings. Log out of your current desktop after saving work and select Aurora Native (Alpha) in the X11 session chooser. To remove the entry, `sudo sh session/register.sh --remove`. Each user must install Aurora in their own home before selecting this session. Keep XFCE available as a fallback. No automatic reboot or display-manager restart.
The login session enables a basic XDG Autostart subset; user entries take precedence, Hidden/OnlyShowIn/NotShowIn/TryExec are considered. No session restoration, full autostart spec support, service shutdown coordination, graphical logout button, power manager or lock screen yet. Autostart applications can affect the real machine. Nested tests disable autostart by default. Shell crashes are retried up to two times, a clean quit ends the session; WM failure ends it. Ordinary user Openbox/Xvfb launch/status/quit/cleanup tested; real LightDM login, crash recovery, XFWM and CUI backend not verified.

## Native 0.10 — XEmbed system tray

The native panel hosts up to four legacy XEmbed icons (24 x 24) in the same shell process. Enabled only in `--desktop` mode on displays at least 1000 pixels wide. Existing tray selection owners are respected; no selection is stolen. Foreign windows are added to the X11 save set and reparented to the root on normal shutdown. The client handles its own click/menu interactions. Only root-parented icon windows are accepted; overflow, balloon messages, focus negotiation, ARGB visual support, StatusNotifierItem/AppIndicator and DBusMenu are not implemented. Telegram/Lark compatibility is not verified. The optional CUI renderer remains unverified. Four CTest tests passed with Xlib and GCC -Werror, including a real Xvfb synthetic client docking and surviving shutdown. No changes to XFCE settings or new background daemon.

## Native 0.11 — Notifications
Install `pkg-config libglib2.0-dev` on Ubuntu before building to enable GIO D-Bus support. Without GIO, the shell still builds but cannot receive desktop notifications. In desktop mode the service attempts to acquire org.freedesktop.Notifications without replacing or queueing behind an existing owner. In Xephyr with a shared session bus, use `dbus-run-session -- env DISPLAY=:90 ~/.local/bin/aurora-session` to isolate notifications from the host. Open Notification Center by right-clicking Controls or `aurora-ctl notifications toggle` from a terminal inside the Aurora session. Other commands: `notifications dnd-on`, `notifications dnd-off`, `notifications clear`. DND suppresses toasts but retains history. Toasts are plain Xlib text, no markup or actions; click to hide. History keeps 32 records in memory, displays the latest five, and is cleared on exit. Expiry closes active notices but retains history. No SNI, persistence, rich images, Unicode text shaping, urgency handling, action buttons or fully verified protocol compatibility. GIO backend and actual desktop notifications could not be compiled/tested in the build environment; Xlib fallback and five CTest tests (including store logic and center IPC) verified. No changes to XFCE.

## Native 0.12 — Clipboard and screenshot (incremental alpha)

Build/install as before (`AURORA_USE_CUI=OFF bash install.sh`). Optional runtime tools: `xclip`, `xdg-user-dirs`. No global shortcut changes. Screenshot is a short-lived X11 helper, not a resident process; the core can request it via `aurora-ctl screenshot` in desktop mode. Launch from a terminal within the Aurora session (with its DISPLAY and IPC environment). The IPC reply only confirms fork, not capture completion.

- `aurora-screenshot`: frozen-screen region selection; drag, Enter saves, Escape cancels. F selects full screen, W selects the previously active window (fallback full screen when unavailable). Arrow keys move; Shift+arrows resize.
- `aurora-screenshot --full`, `--window`, `--delay 5 --full`, `--no-clipboard` supported. Output defaults to XDG Pictures/Screenshots, or `AURORA_SCREENSHOT_DIR`. Saved PNG remains if clipboard copy fails. One X11 screen; no Wayland support. X11 screen capture is not isolated from other apps on that display.
- `aurora-clipboard capture|list|copy ID|pin ID|delete ID|private|resume|status|clear --confirm`. Manual capture only; no automatic recorder. PNG and UTF-8 supported via xclip; history local, unencrypted, under `$XDG_DATA_HOME/aurora-native/clipboard` (default `~/.local/share`). Private prevents new captures, not access to existing history. Clear deletes history and enables private mode. `preview ID` writes a temporary PNG path; delete it manually when finished. Search via `aurora-clipboard list | grep -i -- 'query'`. Pinned items survive age/count pruning, content budget 64 MiB. Never store passwords or tokens. No GUI clipboard surface, notification integration, or default keyboard shortcuts yet.

Validation: strict GCC MinSizeRel Xlib build and 7 CTest tests passed, including PNG capture at 640x480 in Xvfb and five clipboard store unit cases. xclip absent in build environment, so actual X11 clipboard transfers, interactive selection, CUI and GIO D-Bus remain unverified. Earlier v0.11 functionality remains in source. No claim of visual parity with approved mockup.

## 0.17 Motion Engine

The native dock now interpolates icon sizes from 40 to 48 pixels using a
180 ms smoothstep curve on CLOCK_MONOTONIC. Retargeting starts from the
current interpolated value. The event loop requests a 16 ms poll timeout
only while motion is active; otherwise it retains its previous 1000 ms timeout.
Integer size changes trigger rendering. Lite or `motion off` disables zoom.

Use `aurora-settings set motion off` or `aurora-settings set motion on`
from the running session. The preference persists across restarts.
`aurora-ctl status` reports the configured motion preference (Lite overrides it).

Verified: Xlib MinSizeRel build with -Werror, all 11 CTest tests including
motion interpolation, retargeting, immediate mode and settings persistence.
Actual pointer-driven visual animation has not been verified. Launcher/popup
transitions, spring curves, palette interpolation, compositor effects and
Wayland remain future work. CUI and GIO D-Bus builds remain unverified.

## 0.19 Alpha — compatibility and release engineering
Xlib remains the default. New `aurora-doctor` reports available runtime utilities; `tests/benchmark.py BUILD_DIR [SECONDS]` measures core RSS and CPU ticks in isolated Xvfb. The 0.25 benchmark harness also records repeated startup, PSS/USS, idle CPU, context switches, IPC latency, environment and methodology; see `docs/PERFORMANCE.md`. The X11 shell discovers connected outputs through runtime libXrandr when available, anchors desktop/panel/dock/overlays to the primary output, publishes per-monitor strut ranges, reports output count/primary geometry/DPI/scale in `aurora-ctl status`, and relayouts when the output set changes; secondary outputs do not yet get their own panel/dock/desktop surface. `tests/session-smoke.py PREFIX` exercises a staged session (non-root). Build a distribution-native DEB using `bash packaging/build-deb.sh` (requires dpkg-dev and build dependencies). See `docs/RELEASE-GATE.md` before installation. This is not a stable release.

## 0.20 Alpha — Visual overhaul (first increment)
- Shared procedural pictograms replace letter placeholders in Dock and category cards in Launcher; the panel logo and search field have graphical symbols.
- Launcher card icon size adapts to available card height; labels are bounded to the card width. Existing hit regions and event handling are unchanged.
- No new runtime dependency or persistent process. The CUI path shares these drawing helpers but has NOT been compiled or run in this environment. Xlib remains default; anti-aliased typography, real application icon theme lookup, rounded native window clipping, compositor blur and full reference matching remain open.
- Strict Xlib build and 12/12 regression tests passed. Three screenshots captured at 1280x800 in Xvfb without a window manager. These are actual output, not mockups. GIO/Wayland builds and interactive visual behavior on real hardware remain unverified. Historical benchmark and DEB reports describe 0.19 only; not rerun here.
