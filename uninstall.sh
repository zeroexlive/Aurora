#!/usr/bin/env bash
# Remove a user-local Aurora install made by install.sh.
#
# Usage: bash uninstall.sh [--dry-run] [prefix] [manifest]
#   prefix   install prefix (default: $HOME/.local)
#   manifest CMake install_manifest.txt (default: build/install_manifest.txt)
#
# Only files listed in the manifest and located under the prefix
# are removed. User configuration (~/.config/aurora-native) and
# data are preserved. System package installs must be removed
# with the package manager, not this script.
set -euo pipefail
cd -- "$(dirname -- "$0")"
# AURORA_UNINSTALL_ALLOW_ROOT=1 exists for disposable test containers.
if [ "$(id -u)" = 0 ] && [ "${AURORA_UNINSTALL_ALLOW_ROOT:-}" != 1 ]; then
  echo 'Run as regular user, not root.' >&2; exit 1
fi

dry_run=0
if [ "${1:-}" = "--dry-run" ]; then dry_run=1; shift; fi
prefix="${1:-$HOME/.local}"
manifest="${2:-build/install_manifest.txt}"

case "$prefix" in
  /|/usr|/usr/local|"$HOME"|"")
    echo "Refusing unsafe prefix: $prefix" >&2; exit 1 ;;
esac
if [ ! -f "$manifest" ]; then
  echo "Manifest not found: $manifest" >&2
  echo "Rebuild/reinstall first, or pass the manifest path." >&2
  exit 1
fi

removed=0
while IFS= read -r path || [ -n "$path" ]; do
  [ -n "$path" ] || continue
  case "$path" in
    "$prefix"/*) ;;
    *) echo "Skipping path outside prefix: $path" >&2; continue ;;
  esac
  if [ -f "$path" ] || [ -L "$path" ]; then
    if [ "$dry_run" = 1 ]; then
      echo "would remove $path"
    else
      rm -f -- "$path"
      echo "removed $path"
    fi
    removed=$((removed + 1))
  fi
done < "$manifest"

if [ "$dry_run" = 0 ]; then
  rmdir --ignore-fail-on-non-empty \
    "$prefix/share/aurora-native" "$prefix/share/applications" \
    "$prefix/share/xsessions" "$prefix/share" "$prefix/bin" 2>/dev/null || true
fi
echo "$removed file(s) $([ "$dry_run" = 1 ] && echo 'would be ' || true)removed from $prefix"
echo "User configuration preserved: ${XDG_CONFIG_HOME:-$HOME/.config}/aurora-native"
