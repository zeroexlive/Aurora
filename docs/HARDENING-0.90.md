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

- Uninstall: `uninstall.sh` removes exactly the files in the
  CMake install manifest under the prefix (dry-run supported,
  unsafe prefixes refused, user config preserved). Verified
  2026-12-04 in a temp prefix: 17 installed files removed, an
  unrelated file in the same directory kept.

## Blockers for the 0.90 gate

- No project license chosen; asset provenance unrecorded.
  Packaging/distribution cannot proceed honestly without it.
- `assets/wallpaper.png` is still not on GitHub (text-only
  snapshot pushes); a fresh clone has no wallpaper.
- Real Openbox session and display-manager login unverified
  (VM has no Openbox/Xephyr); locker successful-unlock path
  unproven without a real account password.
- Rollback beyond uninstall: no versioned backup of a previous
  user-local install; package-manager rollback untested.
- Accessibility: contrast now AA-tested (docs/ACCESSIBILITY.md);
  still no screen-reader/AT-SPI support, high-contrast theme,
  or keyboard-only panel/dock/tray path.
- Long-running session: 10-minute mixed-operation soak
  (`tests/soak.py`, 593 IPC operations, Xvfb + test WM,
  2026-12-04) showed PSS falling from 7,306 KiB to 3,643 KiB
  with a flat ~3,969 KiB plateau for the final minutes
  (`docs/benchmark-0.90-soak-xlib.json`); no growth trend in
  that window. Hour-scale/multi-day and real-session soaks
  remain. Note: the soak ran without a wallpaper (isolated
  HOME), so wallpaper-surface memory is not covered.
- Real hardware: ARM verified only under qemu-user with
  musl/Alpine sysroots; no real ARM hardware, glibc build, or
  physical multi-monitor/GPU run.
- Version still reports 0.20.0 in CMake; bump only when the
  gate criteria above are actually met.
- Known flakes: `sni-tray`, `nested-wm`, `settings-app`,
  `settings-persistence`, `notifications-dbus` occasionally
  time out under load and pass on rerun.
