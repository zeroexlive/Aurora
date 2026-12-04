# 0.90 hardening review

Started 2026-12-04. 0.90 means feature freeze, packaging and
upgrade validation on fresh systems, display-manager login,
uninstall/rollback, accessibility and long-running session
tests. This document records what is verified, what was fixed
during the review, and what still blocks the gate. A skipped
test is never counted as passed.

## Verified 2026-12-04

- Strict Xlib build: zero compiler warnings.
- Full Xlib CTest suite: 32/33 passed, `integration` skipped
  (no `xprop` on the VM). `sni-tray` timed out once under load
  and passed on rerun in 1.16s; it remains a known timing flake.
- ASan+UBSan build (Debug, Xlib): zero warnings after the fix
  below; 31/32 tests passed with leak detection off,
  `wayland-preview` skipped (no compositor in that run); the
  14 unit tests also pass with leak detection on.
- DESTDIR install: 16 files, including session script,
  wallpaper, Files desktop entry and all standalone apps after
  the install fix below.

## Fixed during this review

- `apps/files.c`: tab-close used `snprintf` with overlapping
  source/destination (`-Wrestrict`); now `memmove`.
- `aurora-locker` and `aurora-settings-app` were built but had
  no install rule, so an installed session had no locker or
  native settings app; both are now installed to `bin`.

## Blockers for the 0.90 gate

- No project license chosen; asset provenance unrecorded.
  Packaging/distribution cannot proceed honestly without it.
- `assets/wallpaper.png` is still not on GitHub (text-only
  snapshot pushes); a fresh clone has no wallpaper.
- Real Openbox session and display-manager login unverified
  (VM has no Openbox/Xephyr); locker successful-unlock path
  unproven without a real account password.
- No uninstall/rollback path beyond package-manager removal;
  `install.sh` (user-local) has no matching uninstall.
- Accessibility: no screen-reader/AT-SPI support, no
  high-contrast or reduced-motion verification beyond the
  existing motion settings.
- Long-running session: longest soak is 70 seconds; no
  hour-scale or multi-day session test.
- Real hardware: ARM verified only under qemu-user with
  musl/Alpine sysroots; no real ARM hardware, glibc build, or
  physical multi-monitor/GPU run.
- Version still reports 0.20.0 in CMake; bump only when the
  gate criteria above are actually met.
- Known flakes: `sni-tray`, `nested-wm`, `settings-app`,
  `settings-persistence`, `notifications-dbus` occasionally
  time out under load and pass on rerun.
