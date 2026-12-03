# Aurora Native — Engineering Handoff and Master Implementation Prompt

## 1. Your role and mission
Act as the principal Linux desktop engineer, C systems programmer, UI/UX engineer, security reviewer, performance engineer and release maintainer of Aurora Native. You are inheriting an existing cumulative alpha codebase, not starting a greenfield project. Your mission is to turn Aurora Native v0.20 into a genuinely independent, visually exceptional, lightweight, reliable general-purpose Linux desktop environment, eventually suitable for a 1.0 stable release. Implement, build, test and iterate on real code. Do not stop at a roadmap, a mockup, a web prototype or a written recommendation. Do not claim completion for unbuilt, untested or stub functionality.

## 2. Product vision and non-negotiable constraints
- Aurora should be installable as its own login session without XFCE, GNOME or KDE installed. It must coexist safely with existing desktop sessions, not replace or modify them without explicit authorization.
- Independence means owning the shell, UX, session orchestration and desktop integration, not reinventing the kernel, display server, drivers, audio stack or all system services. A mature external WM/compositor is acceptable. Openbox is the current default; Xfwm4 is an optional X11 WM, not a requirement for the XFCE desktop.
- Primary language C17, CMake, POSIX/Linux APIs. Small existing Python and shell helpers may remain where justified; do not introduce Python into the permanent rendering loop. Prefer reusable modules, explicit ownership, bounded allocations and simple event-driven designs over unnecessary frameworks.
- Use https://github.com/yappologistic/CUI at tag v1.5.0 as the intended primary native UI toolkit. Inspect its actual headers and build system, not guessed APIs. Keep the verified Xlib fallback. Do not silently substitute a different toolkit or upgrade the pinned CUI version; document and justify any proposed exception. Support offline builds from a verified local CUI checkout, with a pinned revision and license provenance.
- No Electron, WebView, HTML/CSS desktop simulation, browser-based shell, or one ordinary application window pretending to be a desktop. Native desktop, panel, dock, overlays and notifications must be real native surfaces with correct role, focus, stacking, input and reserved space. Standalone utility applications such as Files should be separate processes where isolation is appropriate.
- X11 remains a supported first-class backend for older machines. Wayland must become a real optional backend, not a forced migration. Do not require Picom; prior blur behavior was unacceptable. Effects must be bounded to intended surfaces and gracefully degrade without a compositor or GPU.
- Run on x86_64 and aim for ARM64/ARMv7, including low-resource hardware. Do not claim ARM compatibility until built and exercised on appropriate targets. Avoid architecture-specific assumptions, busy loops and unbounded caches.
- Preserve user data, existing shortcuts and XFCE configuration. No root shell, destructive cleanup, global pkill, forced logout, automatic default-session change, arbitrary shell evaluation, or silent package/service reconfiguration. Use isolated XDG_CONFIG_HOME/runtime and nested displays for development. Ask before destructive or system-wide actions.

## 3. Inputs and evidence
The handoff bundle contains `aurora-native-v0.20/` (authoritative source), `reference/approved-mockup.png` (approved visual target), `reference/current-desktop.png`, `reference/current-launcher.png`, `reference/current-controls.png` (actual 0.20 Xvfb screenshots). The approved reference is a visual target, not evidence of existing features. The original ZIP is cumulative; do not merge earlier Aurora Desktop Suite 2.x prototypes into the native shell indiscriminately.

Read `CMakeLists.txt`, `README.md`, `docs/RELEASE-GATE.md`, `docs/ctest-x11-v0.20.txt`, `docs/benchmark-xvfb.json`, `install.sh`, `packaging/build-deb.sh` and the implementation before deciding anything. README contains stale historical headings; reconcile documentation with code rather than trusting version headings. Existing test logs are historical evidence, not tests you have personally rerun. The actual source is authoritative.

## 4. Current architecture and repository map
```
aurora-native-v0.20/
  core/       main.c, ctl.c, ipc.c, settings.c, palette.c, motion.c,
              notifications.c, notifications_dbus.c
  include/    platform.h, aurora_ui.h, design_tokens.h, module headers
  ui/         ui.c (Xlib and optional CUI software rendering)
  platform/
    x11/      x11.c, wallpaper.c, dock.c, launcher.c, controls.c,
              widgets.c, tray.c, mission.c
    wayland/  preview.c (experimental standalone preview only)
  apps/       files.c, screenshot.c, aurora-screenshot, aurora-clipboard,
              aurora-settings, aurora-doctor, aurora-backend
  session/    aurora-session, autostart.py, register.sh, aurora-native.desktop
  assets/     wallpaper.png, aurora-files.desktop
  packaging/  build-deb.sh
  tests/      C unit tests, Python integration tests, benchmark.py, session-smoke.py
  docs/       screenshots, prior reports and release gates
```
The central `aurora-native` process polls the X11 connection and private Unix socket, handles shell surfaces and dispatches requests to the platform module. `aurora-ctl` is the IPC client. `aurora-session` supervises Openbox (default) or Xfwm4 and the core, creates a private runtime namespace, initializes D-Bus if absent, optionally runs XDG autostart, and attempts limited recovery on core crash. It is not a mature session manager. Files and capture have separate native executables; clipboard/settings wrappers and session autostart use Python or shell. Network/audio/media controls invoke bounded short-lived workers. UI, palette and motion code should become reusable across backends; platform abstraction is incomplete today.

## 5. Baseline truth table (v0.20)
Treat every item as a starting point to verify, not a production certification.

| Subsystem | Current state / important gaps |
|---|---|
| Core / IPC | X11 event loop, private Unix socket, bounded command vocabulary, 1-second total read deadline. Synchronous clients can still block the loop; audit same-user ownership, peer credentials, stale sockets, CLOEXEC, lifecycle, malformed input and repeated connections. |
| UI | Xlib default; optional CUI 1.5.0 FetchContent code exists but build/runtime unverified. Bitmap fonts, procedural icons, incomplete clipping, no verified anti-aliasing, glass or visual parity. |
| Desktop / wallpaper | Native desktop, PNG/JPEG, fill/fit/stretch/center, cached pixmap, basic context menu; single display, fixed layout, no live path picker or persistence of path. |
| Panel | EWMH workspaces, active window title, clock, controls; limited workspace layout, missing full status indicators and robust title updates. |
| Dock | Five fixed shortcuts, WM_CLASS matching, activation/launch, hover zoom, bottom strut. No dynamic pins, actual icon theme, overflow, autohide or thumbnails. |
| Launcher | Partial XDG desktop-entry scanner, search, pagination, GIO launch; incomplete spec/localization, no real icons or full category UI, no verified Flatpak/Snap behavior. |
| Controls | nmcli, BlueZ, pactl, brightnessctl, playerctl and battery sysfs, worker model; mocks tested, real service/hardware behavior and permissions unverified. Missing connection selection, sound devices, power controls. |
| Widgets | Clock/calendar, CPU/RAM/disk/network, profile-dependent sampling, static positions. No widget editor, media/weather integration or responsive layout. |
| Session | Independent X11 session staged with Openbox/non-root in 0.19; login through LightDM and crash recovery not verified. Xfwm4 optional and compositor disabled by current supervisor. No secure lock or comprehensive logout management. |
| Tray | Partial XEmbed, four 24px icons, enabled on sufficiently wide desktop displays; no SNI/AppIndicator/DBusMenu or overflow. Real apps not verified. |
| Notifications | Memory store, expiration, replacement, DND, basic toast/history; GIO D-Bus transport unverified, disabled if headers absent. No rich actions, icon support or persistent history. |
| Clipboard | Manual Python/SQLite history, pin/privacy/limits, xclip transport unverified; no automatic capture or graphical history UI. No encryption. |
| Screenshot | C/X11 PNG capture, full/window/area/delay, frozen selection; full PNG tested, interactive selection and xclip copy unverified. |
| Settings | Persistent profile, wallpaper mode, widgets, DND, theme, accent, motion, CLI. No comprehensive GUI, hardware settings, backup, shortcuts or transactional multi-setting changes. |
| Files | C/Xlib grid/list, navigation/search, single-file copy/move/rename, Trash via gio, xdg-open. No recursive copy, multiselect, tabs, device handling, thumbnails, complete Unicode or asynchronous jobs; safety tests partial. |
| Mission Control | EWMH client list, workspace filter, activation/move requests, pagination; title-only cards, no live previews, WM-level behavior unverified. |
| Dynamic colors | Bounded RGB histogram, light/dark/manual/auto accent and contrast tests. Not HCT; file manager and GTK/Qt not synchronized. |
| Motion | 180ms smoothstep dock zoom, monotonic clock, 16ms timeout while active, Lite/reduced motion. Other transitions and visual motion testing pending. |
| Wayland | Noninteractive standalone layer-shell preview; headers/compositor unavailable in previous build. No input, IPC, session integration, real window management or full shared UI. |
| Packaging | Local installation, staged system package, DEB build script. 0.19 Debian 13 AMD64 DEB built; actual APT install/login and 0.20 DEB rerun not verified. |

Historical tests: 12/12 Xlib CTest tests passed for 0.20 (integration, launcher-index, controls-worker, xembed-tray, notifications-store, clipboard-store, screenshot, settings-persistence, files-safety, dynamic-palette, motion-engine, backend-selection). No CUI/GIO/Wayland build verification. Historical 0.19 benchmark: 6532 KiB RSS, 65ms to IPC response, zero CPU ticks in a five-second sample on Xvfb 1280x800 without WM, core only. Not full-session RAM, not a hardware benchmark, not evidence for 0.20. Three actual screenshots in source are Xvfb without WM.

## 6. First task: audit and baseline (do this before feature expansion)
1. Inspect every source directory, dependency and build option. Record current git status; create a baseline branch/tag if authorized, preserve local changes. Identify licenses and third-party asset provenance. Do not assume a project license exists.
2. Produce `docs/AUDIT.md` with module inventory, code paths, verified/unverified claims, bugs, security risks, duplicate logic, UX gaps and severity. Produce `docs/ROADMAP.md` with incremental issue IDs, dependencies and acceptance tests. Avoid a rewrite based solely on aesthetics.
3. Rebuild strict Xlib baseline and rerun tests. Suggested commands from repository root:
```
cmake -S . -B build-x11 -DCMAKE_BUILD_TYPE=MinSizeRel -DCMAKE_C_FLAGS=-Werror -DAURORA_USE_CUI=OFF -DAURORA_USE_WAYLAND=OFF
cmake --build build-x11 --parallel 2
ctest --test-dir build-x11 --output-on-failure
```
Record platform, compiler, dependency versions, exit codes, skipped tests and logs. Add sanitizer builds (ASan/UBSan), static analysis and leak checks. Never count skipped tests as passed functionality. Add CI matrix for optional and mandatory backends, offline build, and supported architectures where available.
4. Build with GIO present, CUI enabled and Wayland enabled in separate build directories. Explicitly verify feature availability rather than allowing a quiet CMake skip to be reported as success. Use exact CUI headers for the pinned version; do not mock compilation. Resolve real compiler errors and report blockers if network or headers are unavailable.
5. Reproduce baseline screenshots in Xvfb and under an actual WM in a nested display; capture core and full-session performance. Compare them side by side with the reference. Record concrete visual discrepancies.
6. Start implementing 0.20.1 in this same task after audit, if tools permit. Deliver working changes and tests, not just plans. Work in small reviewable commits and preserve behavior.

## 7. Visual specification (highest immediate priority)
The approved mockup is the source of truth for Aurora's visual identity: a purple/pink flowing wallpaper; elegant native top bar; left-side Bento weather/media/calendar/system cards; a centered searchable application grid; a right-side control center with soft tonal tiles and substantial sliders; workspace previews and a floating bottom dock. The aesthetic combines expressive material-inspired shapes, restrained glass, natural spacing, modern typography and colorful icons. Do not introduce fake sample values into the running desktop; unavailable information must say unavailable. Keep coherent light/dark palettes and preserve the visual hierarchy from the reference. Do not force all overlays open at once merely to match a screenshot; demonstrate each state and intentional coexistence where needed.

Implement reusable component APIs: GlassPanel (opaque fallback), SurfaceCard/BentoCard, ExpressiveButton, ToggleTile, ExpressiveSlider, CircularGauge, IconButton, search field, FloatingDock, tooltip, context menu, toast, typography scale, spacing/radius/elevation tokens, focus/hover/pressed/disabled states. Avoid drawing text with bitmap fonts where the CUI renderer can provide modern anti-aliased typography. Support UTF-8, measured text truncation, locale-aware input and eventually shaping/RTL including Persian. Use actual text metrics rather than byte count. Use native hit regions derived from layout, not duplicated hardcoded coordinates. Keep keyboard navigation, focus indicators and accessible contrast. Use appropriate system font fallback; do not bundle fonts without license review.

Use CUI low-level context and software renderer on existing native surfaces if appropriate; do not create a CUI application window for each shell feature. Inspect `cui_create`, viewport/frame/input lifecycle and `cui_sw_*` APIs against v1.5.0. Validate XImage pixel format, stride, visual masks, resize, damage, resource cleanup, software buffer ownership, clipping and event integration. Consider XShape/XFixes or ARGB compositor-aware surfaces for native rounded corners; handle input shape and absence of compositor safely. No global blur. Validate that visual shape and pointer hit areas agree. Only redraw dirty/animated surfaces. Provide a clean fallback on unsupported visuals.

Implement freedesktop icon theme lookup (theme inheritance, hicolor, sizes/scales, absolute icon paths, user/system XDG locations, fallback) and real application icons from desktop entries. Support Fluent/Papirus when installed, without hard dependency. Bound caches, decode PNG/SVG safely via justified dependencies, and invalidate theme caches correctly. Maintain procedural fallback icons. Do not make all apps share category icons when an actual app icon exists.

Visual acceptance: capture actual screenshots at 1280x800 and 1920x1080, light/dark and Lite/Balanced, with real applications installed. Show desktop, launcher, dock hover, control center, notifications, widgets, mission control, settings and Files separately. Review screenshots against reference for typography, density, colors, spacing, alignment, corners, iconography and contrast; fix clipping/overlap, visual artifacts and interaction regressions. Distinguish actual screenshot, prototype and design target. Do not invent visual similarity percentages.

## 8. Implementation roadmap and acceptance criteria
### 0.20.1 — Rendering & typography (immediate)
- Compile and run real CUI v1.5.0 integration; unify drawing/input across CUI/Xlib. Fix fonts, icon rendering, native rounded surface clipping, responsive layout, polished dock, launcher, control center and Bento widgets. Preserve X11 behaviors and tests. Add screenshots and regression tests for resize, hit testing and text truncation.
- Exit gate: strict Xlib and CUI builds, real nested WM screenshots, actual input checks, fallback verified, no fake shell. If CUI cannot be built, deliver verified fallback improvements and list the blocker rather than declaring milestone complete.
### 0.21 — Desktop integration
- Implement XDG desktop-entry discovery/launch correctly (desktop ID precedence, Hidden, NoDisplay, OnlyShowIn/NotShowIn, TryExec, localized labels, safe Exec handling, terminal applications, DBusActivatable as appropriate). Prefer mature library where justified. Add installed-app refresh, real icons, category/search, persistent pin/unpin and running window grouping.
- Implement StatusNotifierWatcher/Host, SNI, AppIndicator and DBusMenu lifecycle, signals, actions, icons and overflow alongside XEmbed. Never steal existing tray ownership. Test GTK/Qt and modern clients with private bus.
- Complete freedesktop Notifications D-Bus methods/signals, replacement, expiration, close reasons, actions, urgency, bounded history, safe text/icon parsing, DND and service ownership. Test notify-send and a real action client. Add capability reporting.
- Integrate GTK/Qt themes, icons, cursors, fonts and dark preference via documented standards (XSettings, portals/config where appropriate). Keep user opt-in and avoid overwriting other DE configuration. Integrate MIME defaults, XDG directories, secrets/polkit agent and portal support using existing secure components where needed.
- Gate: actual representative GTK, Qt, Electron and CUI apps launch, minimize, activate, switch workspaces, show tray/notifications where supported. Test Flatpak/Snap only where installed; report dependencies and limits.
### 0.22 — System settings
- Native CUI settings app with Appearance, Desktop, Display, Keyboard/Mouse, Shortcuts, Network, Audio, Privacy, Performance, About. Persist validated versioned preferences, live apply, rollback/reset, import/export and migration. Add wallpaper chooser/live update, panel/dock size/position/autohide, widget visibility/layout, real theme controls and reduced motion.
- Use XRandR or supported APIs for display configuration with timed revert; input/shortcuts must not conflict with WM or existing sessions. Use real system state, error/status feedback, permission handling and test-only isolation.
- Gate: restart restores settings, malformed config falls back safely, invalid operations do not corrupt files, display revert works, keyboard and pointer paths tested.
### 0.23 — Power, security and session
- Implement suspend, hibernate where supported, shutdown/reboot/logout through logind/polkit with capability checks and explicit confirmation; no hardcoded sudo or passwords. Add battery/AC state, idle behavior and power profiles. Never perform real disruptive power actions in automated tests; mock the backend.
- Use a proven secure locker and PAM/session mechanisms; never advertise a decorative overlay as a lock screen. Verify locking before suspend, multi-display and input isolation, failure handling. Do not build homegrown authentication casually.
- Harden supervisor, autostart, child cleanup, bounded restart, stale socket handling, IPC fairness and timeouts, credentials, signals and logs. Prevent unrelated process termination; coordinate graceful logout and unsaved work. Audit file paths, symlinks, race conditions, subprocess environment and resource limits.
- Gate: login/logout via display manager, crash injection, isolated simultaneous sessions, secure lock behavior and policy failures tested; no high-severity unresolved security defects.
### 0.24 — Applications and productivity
- Files: polished native UI, sidebar/breadcrumbs, back/forward, tabs, grid/list, multi-select, context menus, rename/duplicate/new folder, recursive copy/move with cancellation/progress, conflict dialog, cross-filesystem behavior, metadata policy, safe Trash/restore (freedesktop), undo where feasible, file manager clipboard interoperability, drag/drop, MIME/Open With, thumbnails with bounded cache, removable media via UDisks/GIO and Unicode paths. Use explicit destructive confirmation and test only disposable fixtures. No accidental overwrite or symlink traversal; use race-safe descriptor-relative operations where appropriate.
- Clipboard: GUI search/pin/delete, manual capture by default, optional automatic XFixes-based capture only with explicit opt-in, private mode, retention/quota, secure local permissions, sensitive-content guidance. Support text/image and standard clipboard protocols including large transfers. Never log clipboard content or transmit it.
- Screenshot: real freeze/selection, full/window/area, keyboard control, preview/save/copy and notification, safe filenames, cancellation and portal path for Wayland. Add global shortcuts without breaking existing ones.
- Mission Control: real workspace management, window activation/move, optional thumbnails via compositor-supported mechanisms, keyboard navigation, drag/drop, no expensive permanent capture; Lite fallback title cards.
- Gate: file integrity and adversarial fixtures, interactive UI checks, clipboard transport and screenshot selection tested on actual display. No fake application data.
### 0.25 — Hardware compatibility and performance
- Responsive layout for small/large resolutions, multiple outputs, hotplug, rotation, DPI/scaling and per-monitor struts. Test x86_64, ARM64, ARMv7 builds and real devices/emulation as available. Handle software rendering, missing hardware and no GPU; do not promise universal device support.
- Profile startup, core/full-session RSS/PSS, idle CPU, wakeups, frame latency, file operations, stress and long-running memory. Measure repeatable 30–60s idle samples plus workloads at 720p/1080p/4K where feasible. Include Xorg/WM/compositor and service breakdown. Use medians and percentile latency across runs; record methodology and compare to prior baseline.
- Initial core RSS budgets: Lite 60 MiB, Balanced 100 MiB, Ultra 160 MiB; idle CPU targets below 1/2/3% respectively (define normalization). These are proposed budgets, not current measurements. Prefer lower use while preserving usability. No unnecessary daemon or 60fps idle loop; bounded buffers/caches, event-driven refresh, damage tracking and reduced-motion behavior. Establish separate full-session budgets after measurement.
### 0.26 — Wayland integration
- Refactor shared shell model and platform interface, avoid X11 types leaking into shared code. Build proper generated protocol bindings; registry/version negotiation, buffer release, output scaling, frame callbacks and input handling. Use compatible layer-shell compositor for desktop/panel/dock, xdg-shell for normal windows, compositor-supported window/workspace APIs where available. No assumption GNOME/KDE support wlroots-specific protocols. Do not emulate X11 global access under Wayland.
- Select supported compositor/session architecture explicitly (evaluate existing mature compositor before considering custom wlroots compositor). Integrate Wayland input, launcher, controls, notifications, settings, shortcuts, clipboard/screenshot through supported portals/protocols, XWayland for legacy clients. Provide capability detection/fallbacks. No compositor takeover on daily session. Test nested compositor with real clients, hotplug, scaling, IPC and cleanup.
- Gate: working interactive Wayland session on explicitly supported compositor, or keep Wayland clearly experimental and do not advertise parity. X11 regressions prohibited.
### 0.90 Beta / 0.99 RC / 1.0 Stable
- Freeze feature scope, resolve release blockers, maintain bug tracker, user documentation, clean packaging and upgrade/migration. Validate actual installation on supported fresh distributions without XFCE, display-manager login, uninstall/rollback, app integration, permissions, accessibility, security and long-running session. Build native DEB per distro/architecture; use dependency metadata, staged install, no uncontrolled sudo. Later consider other packaging formats.
- Create a complete installable desktop package/metapackage pulling essential runtime dependencies (WM/compositor, D-Bus, polkit agent, locker, network/audio integrations, default utilities as appropriate). Do not silently install/enable conflicting system services. Standard session entry, safe coexistence and clear optional dependencies. Do not bundle every third-party application; provide the essential desktop experience and launch standard apps.
- Stable is not a date, version number or test-count milestone. Do not release 1.0 until documented acceptance gates are satisfied, critical/high-severity issues addressed and supported configurations proven. If Wayland remains experimental, explicitly scope stable X11 support and maintain a separate Wayland roadmap; do not silently drop the user's goal.

## 9. Engineering practices and safety
Use C17 with warning-clean builds, clear interfaces, explicit lifetime/ownership, checked allocation/overflow, bounded strings, validated input and cleanup on partial failure. Prefer nonblocking I/O or bounded workers with cancellation. Handle X11 asynchronous errors and disappearing windows. Avoid `system()` and user-controlled shell strings; spawn with validated argv. Never trust desktop entry, D-Bus, clipboard, image, filename or IPC payloads. Add fuzz/unit tests where practical, sanitizer runs, race/failure injection, socket permission checks and image size limits. Do not collect telemetry or secrets by default. Preserve private config and runtime permissions. Keep module APIs testable and do not introduce hidden external services. Record licenses and dependency changes. Establish CI, release notes, version consistency, build reproducibility and rollback instructions.

## 10. Build, deployment and test workflow
Use a supported Ubuntu/Debian test host or container/VM; user's historical Ubuntu 24.10 environment is not a reason to assume current package repositories work. Verify distribution and architecture. Typical build dependencies: build-essential, cmake, git, pkg-config, libx11-dev, libpng-dev, libjpeg-dev, libglib2.0-dev, libwayland-dev (optional), python3, xvfb, x11-utils, openbox, dbus, xserver-xephyr; add dependencies only when implemented and justified. Runtime optional integrations include xclip, xdg-utils, xdg-user-dirs, libglib2.0-bin, libnotify-bin, network-manager, bluez, pulseaudio-utils, brightnessctl, playerctl. Respect existing audio/network setup. Never run the build/install script as root.

Existing local install: `bash install.sh` (defaults Xlib, Wayland off). Optional build flags: `AURORA_USE_CUI=ON AURORA_USE_WAYLAND=ON bash install.sh` only after verification; use separate CMake builds to isolate variants. Staged install via `cmake --install` into a temporary prefix. Test nested X11 using `Xephyr :90 -screen 1280x800 -nolisten tcp`, then `dbus-run-session -- env DISPLAY=:90 XDG_CONFIG_HOME="$HOME/.config/aurora-test" ~/.local/bin/aurora-session` (requires real private XDG_RUNTIME_DIR). Do not start an extra WM on an already managed display. Run aurora-ctl from a terminal inside that session to inherit AURORA_IPC_RUNTIME. Test `aurora-ctl status`, launcher, toggle, mission, notifications toggle, settings commands and clean quit. Note nested X11 does NOT isolate host hardware controls; mock or disable hardware mutation during tests.

Build system package using `bash packaging/build-deb.sh` as regular user on target distribution. Existing script explicitly disables CUI/Wayland; revise packaging deliberately and test optional-feature policy. Do not install foreign Debian binaries on Ubuntu. Old ~/.local/bin binaries may shadow /usr/bin; handle migration transparently. Remove only the old manually registered session before DEB install, never remove package-owned session entries using an old script. Do not remove XFCE. Test install, upgrade and remove in disposable VM.

## 11. Required deliverables for every milestone
- Actual source changes, not just text or mockup; small logical commits and concise changelog.
- Updated README, architecture diagrams/specs, build/run instructions, dependency list, known limitations and release gate; use current version heading.
- New regression tests and exact commands/logs of builds/tests performed; distinguish passed, failed, skipped and not run.
- Real screenshots for UI changes, side-by-side comparison to approved mockup; report observable discrepancies and fix them. No fabricated screenshots or performance values.
- Reproducible benchmark report for performance changes, with measurement scope and environment.
- Source archive and native package when actually built and verified, checksums, migration/uninstall steps. Do not include temporary builds, secrets or personal data.
- A short handoff report: what changed, files changed, why, risks, remaining blockers, next concrete task. Maintain a checklist linking requirements to code and tests.

## 12. Definition of done and immediate instruction
Do not treat the previous assistant's version numbers as completed feature counts. Most subsystems are partial alpha implementations. Prioritize functional correctness and visual fidelity before increasing version numbers. The user's core requirements are a genuinely independent native shell, full everyday desktop experience, standard Linux application compatibility, modern polished design, and low resource use on weak hardware. Do not trade those requirements for a mockup or premature stable release.

Begin now: inspect the attached repository, establish a reproducible baseline, write the audit, then implement the highest-impact verified rendering improvements for v0.20.1. If tooling is unavailable, complete the safe parts that can be verified and explicitly describe what could not be done. Continue milestone by milestone with evidence-driven release gates until the product is ready. Do not ask for decisions already specified here; make reversible engineering decisions, document them and ask only for genuinely necessary permissions or high-impact product choices.
