# ARM verification (emulation)

Aurora was cross-compiled and exercised for ARM64 and ARMv7 on
2026-12-04. This is **emulation evidence, not real-hardware
support**: no ARM board, GPU, display, or login session was
involved, and performance numbers under qemu-user would not be
meaningful, so none are claimed.

## Method

- Compiler: `zig cc` 0.17.1 (checksum-verified tarball) targeting
  `aarch64-linux-musl` and `arm-linux-musleabihf`.
- Sysroots: Alpine Linux v3.21 `aarch64` and `armv7` packages
  (86 packages each, dependency-resolved from `APKINDEX`),
  including X11/Xext, libpng, libjpeg-turbo, glib/GIO, Wayland,
  xorgproto and musl headers. The build is therefore a musl build;
  a glibc distribution build is not proven by this run.
- Emulator: qemu-user-static 7.2.0 (`qemu-aarch64-static`,
  `qemu-arm-static`) with `-L <sysroot>`.
- Toolchain files: `cmake/toolchains/zig-aarch64.cmake` and
  `cmake/toolchains/zig-armv7.cmake`. They read `AURORA_ZIG`,
  `AURORA_SYSROOT` and optionally `AURORA_EMULATOR` from the
  environment; `PKG_CONFIG_SYSROOT_DIR`/`PKG_CONFIG_LIBDIR` must
  point pkg-config at the sysroot.

Example:

```sh
export AURORA_ZIG=/path/to/zig
export AURORA_SYSROOT=/path/to/sysroot-aarch64
export AURORA_EMULATOR=/path/to/qemu-aarch64-static
export PKG_CONFIG_SYSROOT_DIR="$AURORA_SYSROOT"
export PKG_CONFIG_LIBDIR="$AURORA_SYSROOT/usr/lib/pkgconfig:$AURORA_SYSROOT/usr/share/pkgconfig"
cmake -S . -B build-aarch64 \
  -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/zig-aarch64.cmake \
  -DCMAKE_BUILD_TYPE=MinSizeRel -DAURORA_USE_CUI=OFF
cmake --build build-aarch64 --parallel 2
```

## Results

Both targets built the full Xlib configuration, including JPEG
wallpaper support, XShape clipping, GIO notifications/SNI, the
Wayland preview, and all standalone apps (`aurora-native`,
`aurora-ctl`, Files, Settings, Clipboard GUI, capture, locker).

Unit tests run under qemu-user via CTest's cross-compiling
emulator: 13/13 passed on each architecture (display-layout,
utf8-text, dock-pins, icon-theme, launcher-index, media, fileops,
ipc, battery, settings-transaction, notifications-store,
dynamic-palette, motion-engine). The controls worker test was run
manually under qemu with mock `nmcli`/`bluetoothctl`/`pactl`/
`brightnessctl`/`playerctl` and passed on both architectures;
its CTest wrapper launches the target binary directly, which
cannot work cross-architecture.

The shell itself was exercised on both architectures: the ARM
`aurora-native --desktop` and ARM test WM ran under qemu-user
against host Xvfb, and ARM `aurora-ctl` completed
`ping`/`status`/`launcher`/`launcher`/`quit` with the shell
exiting cleanly (rc 0).

## Portability fixes found by this work

- Clipboard GUI, locker, settings app and xsettings-check relied
  on the host compiler's default X11 include path; they now use
  `${X11_INCLUDE_DIR}` explicitly.
- Files rename used glibc's `renameat2` declaration, which musl
  does not provide; it now calls the `renameat2` syscall directly
  with `RENAME_NOREPLACE`, preserving no-overwrite semantics.

## Remaining

- Real ARM64/ARMv7 hardware: boot/login session, GPU/display,
  input, power, and performance measurement.
- glibc-based distribution build (e.g. Debian arm64/armhf).
- CUI renderer cross-build (this run was Xlib only).
- Python integration tests under emulation (they launch target
  binaries directly).
