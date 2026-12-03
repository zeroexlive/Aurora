#!/bin/sh
# Run as root only to install a fixed, system-owned session descriptor.
set -eu
[ "$(id -u)" = 0 ] || { echo 'Run with sudo' >&2; exit 1; }
install -d -m 755 /usr/share/xsessions
case "${1:-}" in
 --remove) rm -f /usr/share/xsessions/aurora-native.desktop /usr/local/bin/aurora-session-login;;
 '') [ ! -e /usr/share/xsessions/aurora-native.desktop ] || { echo 'Entry exists; remove it first.' >&2; exit 1; }
 install -d -m 755 /usr/local/bin
 [ ! -e /usr/local/bin/aurora-session-login ] || exit 1
 cat > /usr/local/bin/aurora-session-login <<'WRAPPER'
#!/bin/sh
exec "$HOME/.local/bin/aurora-session" --autostart
WRAPPER
 chmod 755 /usr/local/bin/aurora-session-login
 cat > /usr/share/xsessions/aurora-native.desktop <<'ENTRY'
[Desktop Entry]
Name=Aurora Native (Alpha)
Comment=Independent Aurora X11 desktop session
Exec=/usr/local/bin/aurora-session-login
Type=Application
DesktopNames=Aurora;
ENTRY
 chmod 644 /usr/share/xsessions/aurora-native.desktop;;
 *) exit 2;;
esac
