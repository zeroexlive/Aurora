#!/usr/bin/env bash
set -euo pipefail
cd -- "$(dirname -- "$0")"
if [ "$(id -u)" = 0 ]; then echo 'Run as regular user, not root.' >&2; exit 1; fi
cmake -S . -B build -DAURORA_USE_WAYLAND="${AURORA_USE_WAYLAND:-OFF}" -DAURORA_USE_CUI="${AURORA_USE_CUI:-OFF}" -DCMAKE_BUILD_TYPE=MinSizeRel -DCMAKE_INSTALL_PREFIX="$HOME/.local"
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
cmake --install build
