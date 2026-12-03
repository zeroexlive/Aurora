# Aurora Native baseline audit

Date: 2026-12-04
Baseline: v0.20 handoff source, imported at the repository root.
Environment checked: Ubuntu 24.04.5 x86_64, GCC 13.3.0, CMake 3.28.3,
X11 1.8.7, libpng 1.6.43, GIO 2.80.0, Wayland client 1.22.0.
JPEG development files were not available in this environment and the
package archive could not be reached, so the full CMake build could not
be configured here. That is an environment blocker, not a test pass.

Reference and current-implementation screenshots are kept outside the
repository as design reference. The only PNG kept in the repository is
`assets/wallpaper.png`, the default wallpaper asset.

## What was verified in this audit

- Every C source file except `platform/x11/wallpaper.c` (which needs
  `jpeglib.h`) passes a strict syntax check with
  `-std=c17 -Wall -Wextra -Wpedantic -Werror` and the project's POSIX
  feature macros. That includes `core/notifications_dbus.c` against the
  installed GIO headers and `platform/wayland/preview.c` against the
  installed Wayland client headers. This is compile checking only; it
  does not prove D-Bus or Wayland runtime behavior.
- These test areas were built and run directly and passed:
  dynamic palette, motion engine, notifications store, launcher index,
  controls worker, clipboard store, backend selection, files safety,
  and screenshot capture.
- Not rerun here: integration, XEmbed tray, and settings persistence,
  because they need the full `aurora-native` binary, which needs the
  JPEG development files to link. Historical logs report 12/12 CTest
  tests passing for v0.20; those logs are evidence about the earlier
  environment, not this one.

## Module inventory

- `core/` — entry point and event loop (`main.c`), IPC client and
  transport (`ctl.c`, `ipc.c`), settings, palette, motion,
  notification store and its GIO D-Bus transport.
- `ui/` — shared surface renderer; Xlib by default, optional CUI
  software rendering behind `AURORA_USE_CUI`.
- `platform/x11/` — desktop, panel, dock, launcher, controls, widgets,
  tray, mission control, wallpaper loading.
- `platform/wayland/` — experimental noninteractive layer-shell
  preview only.
- `apps/` — Files and screenshot capture in C; clipboard, settings,
  doctor, backend and screenshot wrappers as scripts.
- `session/` — session supervisor, autostart helper, login-session
  registration.
- `tests/` — C unit tests and Python integration tests.
- `packaging/` — DEB build script. `install.sh` — user-local install.

## Findings, by severity

### High

- No license file exists in the repository. Do not assume a project
  license or redistribute assets until the owner chooses one and asset
  provenance is recorded.
- The CUI renderer path was unverified at audit time. Resolved
  2026-12-04 (AUR-101/AUR-102): built against pinned CUI v1.5.0 and
  run in Xvfb; Xlib fallback verified. CUI parity with the approved
  mockup is still not claimed — corners, icons and widget text lag.
- Session safety is incomplete: no secure lock screen, no
  comprehensive logout/power management, and display-manager login
  plus crash recovery are unverified.

### Medium

- Much of the C is compressed into very long lines (the largest single
  line is several thousand characters). This makes review, diffs and
  safe edits harder and hides control flow. Reformatting should be
  done file by file with tests, not as one giant rewrite.
- `platform/x11/controls.c` used `popen`/`system` with fixed command
  strings. Resolved 2026-12-04 (AUR-106): direct argv execution with
  per-child deadlines, no shell.
- IPC is synchronous: a slow or repeated client can delay the X11
  event loop, despite the total read deadline.
- The launcher implements only part of the desktop-entry spec:
  no localized names, no real icon theme lookup, incomplete
  OnlyShowIn/NotShowIn handling, and no verified Flatpak/Snap behavior.
- Notifications, tray, clipboard and screenshot interactive paths
  have partial protocol coverage; see the handoff truth table in
  `AGENTS.md` for the per-subsystem gaps.
- README version headings are stale and cumulative. The current
  version heading should lead, with history clearly marked as history.

### Low

- Duplicate screenshot PNGs existed in two folders; reference images
  are now kept outside the repository.
- The historical benchmark is core-only, five seconds, Xvfb without a
  window manager. It must not be quoted as full-session performance.

## Visual gap against the approved mockup

Current surfaces have the purple/pink identity, widgets, launcher,
dock and control center, but use opaque dark cards, bitmap-style text
and procedural icons. The mockup needs anti-aliased typography, real
application icons, softer tonal/glass surfaces, rounded native
clipping with matching hit regions, and Bento-style cards. No fake
sample values may be shown in the running desktop.

## Next step

Milestone 0.20.1: get a reproducible full build (including JPEG, GIO,
Wayland and CUI variants), then rendering and typography improvements
with screenshot regression checks. See `docs/ROADMAP.md`.
