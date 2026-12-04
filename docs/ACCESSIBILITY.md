# Accessibility review

Reviewed 2026-12-04 for the 0.90 gate. This is an honest
inventory, not a conformance claim.

## Contrast (WCAG AA, 4.5:1 for text)

- `palette_apply` already adjusts the primary color until text
  on it reaches 4.5:1 in both themes.
- The static default palette did not: white on the default
  primary `0x9853e7` measured 4.44:1. Fixed by darkening the
  default primary to `0x8f4ae0` (4.97:1).
- Default pairs measured: text/bg 15.35, text/surface 8.99,
  muted/bg 10.58, muted/surface 6.20, ink/tonal 10.67.
  Muted text must not be placed on tonal (1.08:1); current
  surfaces use ink on tonal.
- `tests/test_palette.c` now asserts AA for the static default,
  gray seeds, and saturated accent hues in both themes,
  including muted-on-bg/surface.

## Keyboard

- Launcher: type to search, Enter launches, Escape closes
  (X11 and Wayland).
- Mission Control: arrow keys/Tab move selection with visible
  highlight, Enter activates.
- Files: Ctrl+T/W/Tab tabs, Ctrl+A/C/X/V, F2 rename, Delete
  trash, F5 refresh, arrows in screenshot selection.
- Screenshot: arrows nudge/resize, Enter accept, Escape cancel.
- Panel/dock focus navigation added 2026-12-04: shared focus
  order launcher -> controls -> notifications -> dock slots in
  the shell model. Wayland: Tab/Right/Left move with a visible
  focus underline, Enter activates. X11: `aurora-ctl
  focus-next|focus-prev|focus-activate` for WM key bindings.
- Gaps: no keyboard path to tray items or notification
  actions; settings app is pointer-driven; X11 focus underline
  not drawn yet (state tracked, activation works).

## Motion and scaling

- Motion can be disabled in settings (`motion=off`); Lite
  profile reduces animation. No system reduced-motion signal
  is read.
- UI scaling 100-250% applies to shell and standalone apps;
  bitmap X fonts do not grow with scale (spacing does).

## Not present

- No AT-SPI/screen-reader support; shell surfaces expose no
  accessibility tree.
- No high-contrast theme, color-blind-safe palette guarantee,
  or large-text mode beyond UI scaling.
- No sticky/slow keys, dwell click, or other motor aids
  (input settings cover pointer speed and key repeat only).
