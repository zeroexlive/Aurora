#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
if [[ $(id -u) == 0 ]]; then echo 'Build as regular user' >&2; exit 1; fi
root=$(pwd); tmp=$(mktemp -d); trap 'rm -rf -- "$tmp"' EXIT
cmake -S . -B "$tmp/build" -DCMAKE_BUILD_TYPE=MinSizeRel -DCMAKE_INSTALL_PREFIX=/usr -DAURORA_USE_CUI=OFF -DAURORA_USE_WAYLAND=OFF
cmake --build "$tmp/build" --parallel 2
ctest --test-dir "$tmp/build" --output-on-failure
DESTDIR="$tmp/pkg" cmake --install "$tmp/build"
mkdir -p "$tmp/debian" "$tmp/pkg/DEBIAN"
cat > "$tmp/debian/control" <<'EOF'
Source: aurora-native
Section: x11
Priority: optional
Maintainer: Aurora Local Build <local@localhost>
Package: aurora-native
Architecture: any
Description: Experimental Aurora desktop shell
EOF
cd "$tmp"
args=(); for bin in aurora-native aurora-ctl aurora-files aurora-capture; do args+=("-e$tmp/pkg/usr/bin/$bin"); done
libs=$(dpkg-shlibdeps -l"/usr/lib/$(dpkg-architecture -qDEB_HOST_MULTIARCH)" -O "${args[@]}" | sed -n 's/^shlibs:Depends=//p')
[[ -n "$libs" ]]
arch=$(dpkg --print-architecture)
cat > "$tmp/pkg/DEBIAN/control" <<EOF
Package: aurora-native
Version: 0.20.0~alpha1
Architecture: $arch
Maintainer: Aurora Local Build <local@localhost>
Section: x11
Priority: optional
Depends: $libs, openbox, x11-utils, dbus, python3, libglib2.0-bin, xdg-utils, xterm | x-terminal-emulator
Recommends: xclip, xdg-user-dirs, libnotify-bin, pulseaudio-utils, brightnessctl, playerctl, bluez, network-manager
Description: Aurora Native experimental X11 desktop shell
 Includes desktop surfaces, panel, dock, file manager and session supervisor.
 Alpha software; not intended to replace a stable desktop for critical work.
EOF
mkdir -p "$root/dist"
dpkg-deb --root-owner-group --build "$tmp/pkg" "$root/dist/aurora-native_0.20.0~alpha1_${arch}.deb"
