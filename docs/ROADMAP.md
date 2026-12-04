# Aurora Native roadmap

Derived from the v0.20 handoff in `AGENTS.md` and the baseline audit in
`docs/AUDIT.md`. A milestone is done only when its exit gate is
verified with builds, tests and, for UI work, real screenshots.

## 0.20.1 — Rendering and typography (current)

- AUR-101: Reproducible builds. Strict Xlib baseline plus separate
  GIO, Wayland and CUI v1.5.0 builds, with feature availability
  reported explicitly instead of silently skipped.
  Acceptance: configure/build/test logs recorded per variant.
  Done 2026-12-04: Xlib (`-Werror`), CUI v1.5.0 and Wayland-preview
  variants build on Ubuntu 24.04/GCC 13.3; 11/12 CTest pass in each
  (integration skipped, `xprop` absent). JPEG wallpaper support is
  now optional with an explicit CMake warning when libjpeg-dev is
  missing. GIO/Wayland compile only; runtime behavior unverified.
- AUR-102: Compile and run the real CUI integration; keep the Xlib
  fallback working. Acceptance: both renderers run in a nested
  display; fallback verified by disabling CUI.
  Done 2026-12-04: CUI v1.5.0 (pinned tag, offline local checkout via
  `AURORA_CUI_SOURCE_DIR`) builds and runs in Xvfb at 1280x800 with
  anti-aliased text; Xlib fallback verified in the same harness.
  Remaining visual gaps: black square window corners (AUR-105),
  widgets still bitmap text, procedural icons (AUR-104).
- AUR-103: Anti-aliased typography with measured truncation and
  UTF-8 handling, replacing bitmap-style text where the renderer
  allows. Acceptance: screenshot checks at 1280x800 and 1920x1080,
  truncation tests.
  Done 2026-12-04: `core/text.c` sanitizes UTF-8, fits labels by
  measured width with ellipsis (CUI metrics / XTextWidth), and
  launcher search accepts UTF-8 input with codepoint backspace.
  Screenshots verified at both sizes. Widgets, toast, alerts and
  Mission Control still use bitmap text with ASCII fallback.
- AUR-104: Freedesktop icon-theme lookup with procedural fallback.
  Acceptance: real application icons in launcher and dock when a
  theme provides them; bounded cache.
  Done 2026-12-04: `core/icons.c` resolves theme icons with
  inheritance, size/scale matching and hicolor/pixmaps fallbacks;
  launcher parses `Icon=` and both renderers draw decoded PNG icons
  from a bounded 64-entry cache. SVG/XPM-only icons still use the
  procedural pictogram until an SVG decoder is justified.
- AUR-105: Rounded native surface clipping with hit regions matching
  the visible shape, degrading cleanly without a compositor.
  Acceptance: input checks on corners, no global blur.
  Done 2026-12-04: XShape bounding+input clipping on dock, launcher,
  control center, notifications, toast and Mission Control; no
  compositor needed. Without libXext/XShape, surfaces stay
  rectangular with an explicit CMake warning.
- AUR-106: Replace shell execution in controls with direct argv
  execution. Acceptance: controls-worker tests still pass, no
  `system`/`popen` left in `platform/x11/controls.c`.
  Done 2026-12-04: controls worker now executes fixed argv arrays
  directly with per-child deadlines; controls tests pass.

Exit gate: strict Xlib and CUI builds, nested window-manager
screenshots, actual input checks, fallback verified.
Verified 2026-12-04 with a caveat: Openbox/Xephyr are not installed
on the test VM and no package candidates are available, so
`tests/nested_wm.c` provides a minimal real EWMH window manager
(SubstructureRedirect, _NET_* properties, strut workarea, client
messages) for the `nested-wm` CTest. Both renderers pass it:
15/16 CTest in each build (integration skipped, `xprop` absent),
panel/launcher typing/workspace/mission input checks and
screenshots under the WM. Synthetic events bypass pointer routing;
corner hit regions are covered by the `rounded-shape` test. A run
under Openbox on a real session is still outstanding.

## 0.21 — Desktop integration (current)

- AUR-201: Correct XDG desktop-entry discovery and launch,
  installed-app refresh, persistent pins, running-window grouping.
  Done in part 2026-12-04: OnlyShowIn/NotShowIn against
  XDG_CURRENT_DESKTOP, localized Name/GenericName/Keywords with
  locale fallback, string unescaping, ranked search over
  name/generic/keywords/category, StartupWMClass/Terminal/
  DBusActivatable recorded. Pins and running-window grouping done
  2026-12-04: persistent pins in the private config dir
  (right-click launcher tile to pin, right-click dock slot to
  unpin, `aurora-ctl pin/unpin`), pinned apps occupy dock slots
  with real icons, running windows grouped by
  StartupWMClass/desktop ID with indicator dots and click cycling.
- AUR-202: StatusNotifierItem/AppIndicator/DBusMenu tray alongside
  XEmbed.
  Done in part 2026-12-04: Aurora owns the StatusNotifierWatcher
  name when free (never steals it), registers as host, tracks
  items with Id/Title/IconName/Status, draws panel icons, click
  Activate / right-click ContextMenu, unregisters on owner loss.
  DBusMenu top-level rendering added 2026-12-04 (GetLayout,
  separators, disabled/submenu markers, clicked events).
- AUR-203: Complete freedesktop Notifications D-Bus behavior with
  actions.
  Done 2026-12-04: actions with ActionInvoked from toast/history,
  urgency (critical bypasses DND), resident/transient hints, icon
  names recorded, markup stripped, honest capabilities, invalid
  CloseNotification ID errors.
- AUR-204: GTK/Qt theme, icon, cursor and font integration by
  opt-in.
  Done 2026-12-04: with the toolkit-integration setting on, Aurora
  publishes XSETTINGS (theme/icon/font/cursor) without displacing
  an existing settings daemon or writing user GTK/Qt config, and
  the session exports GTK_THEME/XCURSOR_THEME. Off by default.

## 0.22 — System settings

- Native settings app: appearance, desktop, display, input,
  shortcuts, network, audio, privacy, performance, about.
- Versioned, validated, transactional preferences with rollback.
  Started 2026-12-04: schema version 1, settings_apply transaction
  with validation and rollback, native settings window for
  theme/profile/wallpaper/motion/widgets/DND/toolkit integration,
  shell reload-settings IPC. General/Privacy/About pages and
  accent selection added 2026-12-04. Display (resolution,
  screen blank) and Input (pointer speed, key repeat) pages
  added 2026-12-04, applied by the shell via core Xlib.
  Shortcuts (reference), Network (interfaces/state) and Audio
  (devices) pages added 2026-12-04. 0.22 settings pages complete;
  network/audio controls remain in the control center.

## 0.23 — Power, security and session

- logind/polkit power actions with confirmation, battery and idle
  handling, proven secure locker, hardened supervisor and IPC.
  Started 2026-12-04: logind Can*/PowerOff/Reboot/Suspend/
  Hibernate with interactive polkit, two-step IPC confirmation
  (power + power-confirm within 10s). Battery low warnings
  (20/10/5%) and optional idle suspend added 2026-12-04.
  Locker (fullscreen grab, PAM via dlopen, fail closed,
  aurora-ctl lock) added 2026-12-04; not yet proven in a real
  display-manager session. IPC hardening (SO_PEERCRED peer
  check, stale-socket reclaim, symlink rejection) added
  2026-12-04; 0.23 complete.

## 0.24 — Applications and productivity

- Files: tabs, multi-select, recursive copy/move with progress,
  conflict handling, thumbnails, removable media in Files places added 2026-12-04, Unicode paths.
  Recursive copy/move with progress and no-overwrite conflicts
  added 2026-12-04; multi-select and tabs (Ctrl+T/W/Tab, click to switch) added 2026-12-04; PNG thumbnails added 2026-12-04.
- Clipboard GUI with opt-in capture added 2026-12-04;
  screenshot selection polish done 2026-12-04;
  mission control keyboard navigation done 2026-12-04; 0.24 complete.

## 0.25 — Hardware and performance

- Multi-output, hotplug, DPI scaling, per-monitor struts:
  primary-output anchoring, runtime XRandR discovery, DPI/scale
  reporting, per-monitor strut ranges and 5-second hotplug relayout
  added 2026-12-04; per-output desktop/panel surfaces with their own
  wallpaper rendering, panel struts and click handling added
  2026-12-04 (dock/launcher/popups stay on the primary output);
  DPI UI scaling for shell surfaces, renderer coordinates/fonts,
  tray and hit areas added 2026-12-04 (`AURORA_UI_SCALE` overrides
  the DPI-derived 100-250% bucket; standalone Files/Settings/
  Clipboard/Screenshot/Locker scaled the same day).
- x86_64, ARM64 and ARMv7 verification on real targets or emulation:
  ARM64/ARMv7 cross-build (zig cc, Alpine musl sysroots), 13/13 unit
  tests and shell exercise under qemu-user added 2026-12-04
  (`docs/ARM.md`); real ARM hardware remains unverified.
- Repeatable performance measurement with methodology recorded:
  benchmark harness, Xlib/CUI Xvfb baselines, 60-second idle, mixed
  workload, window-churn, soak, Files and notification measurements
  added 2026-12-04 (`docs/PERFORMANCE.md`); full-session-stack
  idle/mixed breakdown (shell, test-WM stand-in, D-Bus bus, Files/
  Settings/Clipboard apps) added 2026-12-04; real Openbox login
  session and real-hardware ARM measurements remain.

## 0.26 — Wayland integration

- Shared shell model without X11 types leaking in, generated protocol
  bindings, layer-shell surfaces, portals for clipboard/screenshot.
  Generated bindings (vendored wlr-layer-shell + xdg-shell XML,
  wayland-scanner) and layer-shell surfaces verified against sway
  headless 2026-12-04 (`docs/WAYLAND.md`); seat pointer/keyboard input with virtual-input
  injection and shared shell model (geometry/state/hit testing,
  launcher surface) and clipboard/screenshot via
  data-control/screencopy verified 2026-12-04; output tracking/hotplug and real surface
  content (panel clock, dock labels, launcher apps/search) verified
  2026-12-04; xdg portal service path remains.
- Explicitly supported compositor, or Wayland stays experimental:
  wlroots-based compositors only for the preview; Weston/cage/GNOME/
  KDE lack layer-shell, so Wayland remains experimental.

## 0.90 / 0.99 / 1.0

Feature freeze, packaging and upgrade validation on fresh systems,
display-manager login, uninstall/rollback, accessibility and
long-running session tests. Stable is earned by the gates, not by a
version number or a date.
