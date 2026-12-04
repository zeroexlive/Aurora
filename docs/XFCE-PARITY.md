# Aurora vs Xfce parity checklist

Audit date: 2026-12-04. Scope: Xfce 4.20-era complete desktop —
core components (xfwm4, xfdesktop, xfce4-panel, xfce4-session,
xfce4-settings, xfconf, Thunar, xfce4-appfinder, xfce4-power-manager,
xfce4-notifyd, garcon/exo) plus common goodies and bundled apps
(xfce4-terminal, Mousepad, Ristretto, Parole, Xarchiver, Catfish,
xfce4-taskmanager, xfce4-screenshooter, xfce4-clipman, Xfburn,
xfce4-dict, Orage-class calendar, panel plugins).

Aurora is alpha. The X11 session is the supported desktop; Openbox
is an external window manager, not Aurora code. Wayland is an
experimental layer-shell client for wlroots compositors, not a
session. Many rows below are therefore Partial even where a first
implementation exists and is tested in Xvfb or under sway headless:
real Openbox/display-manager login, real hardware, and long-running
sessions remain unverified (see `docs/HARDENING-0.90.md`).

Status meanings:

- **Done** — implemented and tested within its stated scope.
- **Partial** — exists but incomplete, optional, unverified on real
  hardware/session, or missing the settings/UI half.
- **Missing** — no Aurora implementation.
- **External dependency** — provided by a component Aurora relies on
  but does not ship or control.

Priority: P0 = needed for a credible daily desktop, P1 = important
parity, P2 = goodies/polish, P3 = niche or later.

## Summary counts

| Status | Rows |
| --- | ---: |
| Done | 4 |
| Partial | 130 |
| Missing | 48 |
| External dependency | 4 |
| Total | 186 |

The honest reading: Aurora has a broad alpha shell (panel, dock,
launcher, controls, notifications, tray, Files, settings pages,
clipboard, screenshot, locker, power actions) but is not yet a
complete Xfce-class desktop. The largest gaps are bundled
applications, panel/plugin/taskbar
depth, display/input/shortcut settings, network/Bluetooth/audio
pickers, portals/polkit/secrets/printing, localization, and
real-session verification.

## 1. Session, window manager, compositor

Xfce reference: xfce4-session, xfwm4 with themes, workspaces,
compositor, session save/restore, logout dialog.

| Feature | Status | Aurora evidence | Gap | Priority / next |
| --- | --- | --- | --- | --- |
| Login session entry | Partial | `session/aurora-native.desktop`, `session/register.sh`, CMake installs xsessions entry for `/usr` prefix | Real display-manager login unverified; per-user install required first | P0: verify LightDM/GDM login in a VM |
| Session supervisor and crash restart | Partial | `session/aurora-session` supervises WM and shell, up to 3 shell attempts, private IPC runtime | No service ordering, no graceful app shutdown coordination, crash recovery unverified in real login | P0: logout/crash injection tests |
| Window management | External dependency | Openbox default, xfwm4 optional in `session/aurora-session` | Aurora ships no WM; tiling, focus, placement, decorations are Openbox behavior | P0: decide keep Openbox or grow WM; document clearly |
| Window decoration themes | External dependency | Openbox themes apply to windows | No Aurora theme picker for decorations; shell palette does not restyle Openbox | P1: decoration theme choice in Appearance |
| Compositor effects | Missing | XShape rounded clipping in `platform/x11/shape.c`; no compositor required | No shadows, transparency, blur, vsync control, window previews from compositor | P1: optional compositor detection and glass fallback design |
| Workspaces | Partial | Panel workspace indicator, Mission Control in `platform/x11/mission.c`, EWMH via WM | No workspace create/delete/rename UI, no per-workspace wallpaper, Wayland none | P1: workspace management UI |
| Alt-Tab window switcher | External dependency | Openbox provides it | No Aurora switcher, no thumbnails, not configurable in Aurora settings | P2: rely on WM or add switcher later |
| Session save and restore | Partial | Logout saves open windows (class/workspace); opt-in `session-restore=on` relaunches matching apps at login | No window geometry/state restore | P2: geometry |
| Logout dialog | Partial | `aurora-logout`: lock/log out/suspend/hibernate/restart/shut down with confirmation via shell IPC + logind | No user switching | P2: switch user |
| User switching and multi-seat | Missing | None | No switch-user, no guest session, no multi-seat handling | P3: logind ActivateSession integration |

## 2. Desktop, wallpaper, widgets

Xfce reference: xfdesktop wallpaper (per monitor, slideshow,
gradients), desktop icons with settings, right-click menu.

| Feature | Status | Aurora evidence | Gap | Priority / next |
| --- | --- | --- | --- | --- |
| Wallpaper image and fit modes | Partial | `platform/x11/wallpaper.c`, PNG and optional JPEG, fill/fit/stretch/center, mode persisted; slideshow rotation over installed wallpapers (Settings General, off/5/15/30/60 min) | Image path not chosen in a picker and not persisted as a setting; fresh GitHub clone lacks `assets/wallpaper.png` | P0: wallpaper picker with persisted path |
| Per-monitor wallpaper | Partial | Per-output desktop surfaces in X11 and Wayland preview | Same image everywhere; no per-output choice | P2: per-output wallpaper setting |
| Slideshow, solid color, gradient | Partial | Timed rotation over installed wallpapers (off/5/15/30/60 min); solid navy and vertical gradient wallpaper modes (Settings General) | No color picker for solid/gradient | P2: color picker |
| Desktop icons | Partial | `core/desktop_icons.c`: Desktop folder (XDG user dirs) grid, folders/files/.desktop launchers, select + double-click open, live rescan on folder change | No drag/drop, rename, delete, device icons, custom positions | P1: desktop icon context menu and drag |
| Desktop icon settings | Partial | `desktop-icons` on/off in Settings General and `aurora-settings` | No size, arrange, sort, single/double click options | P2: icon size and click options |
| Desktop context menu | Partial | Basic desktop menu in X11 shell | No create folder/file, paste, display settings, open terminal here | P1: full desktop menu |
| Desktop widgets | Partial | `platform/x11/widgets.c`: clock, calendar, CPU/RAM/disk/network | Fixed position, dark opaque cards, bitmap text, no weather/media cards as in mockup | P0: bento widget redesign, see UI gap section |
| Widget editor and layout | Missing | Widgets on/off setting only | No add/remove/move/resize, no per-widget options | P1: widget layout mode |
| Drag and drop to desktop | Missing | None | Cannot drop files/apps onto desktop or dock | P1: XDND support in shell and Files |

## 3. Panel, plugins, taskbar, tray, clock, dock

Xfce reference: xfce4-panel with plugin API, tasklist, pager,
clock, systray/statusnotifier, launcher plugins, panel preferences.

| Feature | Status | Aurora evidence | Gap | Priority / next |
| --- | --- | --- | --- | --- |
| Panel | Partial | X11 panel and per-output panels, top/bottom position setting with matching struts; Wayland panel surface | Fixed height/layout, no panel autohide | P1: panel height/autohide |
| Panel customization | Partial | Settings Panel page: position, dock size/autohide, clock format, taskbar on/off | No add/remove panels, length, opacity, background options | P2: panel appearance options |
| Panel plugin API | Missing | Built-in indicators only | Third parties cannot add panel plugins; no plugin directory or loader | P1: design small plugin protocol or accept built-ins only |
| Taskbar window buttons | Partial | `platform/x11/taskbar.c`: panel window buttons with icon/title, active/minimized/urgent states, click activate, click-active minimize, middle-click close, overflow count | No grouping options, right-click menu, all-workspaces option, urgent flashing | P1: taskbar context menu and options |
| Workspace pager | Partial | Panel workspace number/indicator | No miniature pager with window rectangles, no scroll switching setting | P2: pager widget |
| Clock | Partial | Panel clock X11 (12h/24h setting) and Wayland, widget clock/calendar | No timezone, seconds, date tooltip | P2: clock options |
| Calendar popup | Partial | Panel clock click opens calendar app | Not a popover surface | P2: popover |
| Legacy system tray | Partial | XEmbed tray in `platform/x11/tray.c`, up to 4 icons | Overflow, balloon messages, ARGB visuals, real-app verification missing | P1: overflow and real client tests |
| StatusNotifier tray | Partial | `core/sni.c` watcher/host, panel icons, Activate/ContextMenu | Max items bounded, icon pixmap edge cases, keyboard path missing | P1: keyboard tray navigation |
| DBusMenu | Partial | Top-level menu rendering and clicked events | Submenu expansion not implemented; not on Wayland | P1: recursive DBusMenu |
| Status indicators | Partial | Controls popup shows Wi-Fi, Bluetooth, volume, brightness, battery, media | Panel itself lacks rich status icons and quick toggles | P0: status icon cluster matching mockup |
| Dock with pins and running apps | Partial | `platform/x11/dock.c`, `core/pins.c`, PNG/SVG icons, grouping, hover zoom, small/normal/large size setting | Fixed slot model, no position options | P2: dock position |
| Dock autohide and overflow | Partial | `dock-autohide` setting: hides after 3s, reappears at bottom edge, strut released | No intellihide, magnification options, overflow menu | P2: intellihide |

## 4. Launcher, menu, appfinder, overview

Xfce reference: xfce4-appfinder, Whisker-style menu, garcon menu
spec, menu editor, recent/favorites.

| Feature | Status | Aurora evidence | Gap | Priority / next |
| --- | --- | --- | --- | --- |
| App launcher grid and search | Partial | `platform/x11/launcher.c`, ranked search, real icons, pagination | 3-column cards vs mockup 5-column grid; no category pills; bitmap text in places | P0: launcher redesign |
| Categories | Partial | Category recorded and searchable | No visible category filter UI | P0: category pills |
| Appfinder and run command | Partial | `aurora-appfinder`: ranked app search, `>` run-command with shell-free argv parsing and private history | No icons in list, no terminal-run option | P2: icons |
| Hierarchical start menu | Missing | Launcher is the only menu | No classic menu tree, places, recent documents | P2: optional menu mode |
| Favorites and recent apps | Partial | Persistent pins in dock | No recent apps, no favorite ordering UI | P2: recent/favorites in launcher |
| Menu editor | Missing | None | Cannot edit categories, hide apps, create launchers graphically | P2: launcher editor |
| Desktop entry compliance | Partial | OnlyShowIn/NotShowIn, localized names, unescaping, TryExec, Hidden/NoDisplay | DBusActivatable launch, Terminal handling, field codes need more verification | P1: spec test fixtures |
| Flatpak and Snap entries | Partial | XDG application dirs are scanned | Exported entries unverified; no portal or permission integration | P2: test with Flatpak exports |
| Mission Control overview | Partial | `platform/x11/mission.c`, keyboard navigation, workspace filter | Title cards only, no live thumbnails, no drag between workspaces | P1: thumbnails where compositor allows |

## 5. File manager, trash, volumes, archives, search

Xfce reference: Thunar with tabs, custom actions, archive plugin,
trash, removable media, network browsing, bulk rename, properties.

| Feature | Status | Aurora evidence | Gap | Priority / next |
| --- | --- | --- | --- | --- |
| Browse grid and list | Done | `apps/files.c` grid/list, navigation, hidden files, places | Alpha polish and large-directory performance unproven | P1: performance test with many files |
| Tabs | Done | Up to 8 tabs, Ctrl+T/W/Tab in `apps/files.c` | No tab drag, restore, or split view | P2: split view |
| Multi-select copy and move | Partial | `core/fileops.c` recursive copy/move, progress, conflict refusal, multi-select | No cancel, undo, overwrite/merge/rename conflict dialog | P0: conflict dialog and cancel |
| Rename, new folder, trash | Partial | Rename without overwrite, mkdir, Delete to Trash via gio | No new file templates, duplicate, permanent delete UI | P1: templates and duplicate |
| Trash view, restore, empty | Partial | Freedesktop home trash (`core/trash.c`), Trash place, R restores, Empty with confirmation, multi-select trash | No per-volume trash, no deletion-date column | P2: trash metadata view |
| Places and bookmarks | Partial | Home places and removable mounts in sidebar | No custom bookmarks, recent, starred, editable sidebar | P1: bookmarks file support |
| Volumes mount and eject | Partial | `core/media.c` discovers mounts under media dirs | Does not mount, unmount, eject, or prompt for encrypted volumes | P0: UDisks integration |
| Network and remote filesystems | Missing | None | No SMB/NFS/SFTP browsing, no Gigolo-style connections | P1: GVfs locations in Files |
| Archives compress and extract | Partial | Archive button: compress selection to .tar.gz, extract tar/zip with traversal/symlink validation (`core/archive.c`) | No archive browsing, no format choice | P1: browse + formats |
| Recursive search | Partial | File Search app: bounded recursive name search under home, click opens | No content search or filters | P2: filters |
| Thumbnails | Partial | PNG thumbnails with bounded cache in Files | No JPEG/video/PDF thumbnails, no shared thumbnail cache spec | P1: JPEG and freedesktop thumbnail cache |
| Properties and permissions | Partial | Press i in Files: name, type, size, mode, owner, modified in status line | No editable permissions, open-with, emblems dialog | P1: properties dialog |
| Open With and MIME choice | Partial | Opens via xdg-open | No Open With menu, no default-app choice from Files | P0: Open With dialog |
| Drag and drop | Missing | None | No drag between Files windows, desktop, dock, or other apps | P1: XDND in Files |
| Undo and redo | Partial | Ctrl+Z in Files restores last trashed batch | No undo for rename/move, no redo | P2: operation journal |

## 6. Settings categories

Xfce reference: xfce4-settings with Appearance, Desktop, Display,
Keyboard, Mouse, Window Manager, Panel, Session, Power, etc.,
backed by xfconf.

| Feature | Status | Aurora evidence | Gap | Priority / next |
| --- | --- | --- | --- | --- |
| Settings app shell | Partial | `apps/settings.c` pages General, Privacy, Display, Input, Keys, Network, Audio, About; transactional apply in `core/settings.c` | No settings search, no sidebar categories like Xfce, pointer-only | P0: categorized settings with search |
| Appearance settings | Partial | Settings Theme page: light/dark, accent, icon/GTK/cursor/font/wallpaper pickers plus GUI import file picker | No preview thumbnails | P1: previews, see section 7 |
| Desktop settings | Partial | Wallpaper mode, widgets on/off | No wallpaper image, desktop icons, menu settings | P0: desktop page |
| Display settings | Partial | Output/DPI/scale report, screen blank minutes | No resolution, refresh, rotation, arrangement, mirroring apply | P0: RandR configuration with revert |
| Input settings | Partial | Pointer speed, key repeat applied via Xlib | No touchpad, acceleration profile, button mapping, tablet | P1: libinput/XInput settings |
| Keyboard shortcuts | Partial | Default global shortcuts grabbed by shell, listed in Settings Keys | No editor/conflict detection | P1: editor |
| Network settings | Partial | Network page shows interfaces/state; controls toggle Wi-Fi | No connection editor, VPN, hotspot, proxy | P1: NetworkManager editor integration |
| Audio settings | Partial | Audio page lists devices; controls volume/mute | No device/profile selection, per-app volume, mic test | P1: PulseAudio/PipeWire device UI |
| Power settings | Partial | Screen blank, idle suspend, battery warnings | No lid, AC/battery profiles, sleep button, critical action | P1: full power page |
| Accessibility settings | Missing | Motion on/off only | No large text, contrast, sticky keys, screen reader toggle | P1: accessibility page |
| Session and autostart settings | Partial | Autostart window lists entries, click toggles via user Hidden override | No add/edit entry, no delay | P2: entry editor |
| Default applications | Partial | Settings Apps page writes mimeapps.list defaults for browser/mail/files/text/images/PDF/media from installed desktop entries | No terminal default, no per-type editor | P1: terminal + per-type |
| About | Partial | About page exists | No version detail, hardware, graphics, license info | P2: richer About |

## 7. Appearance: themes, icons, fonts, cursors, third-party install

Xfce reference: Appearance settings choose GTK theme, icon theme,
font, cursor; themes installed by packages or extracted into
`~/.themes`, `~/.icons`, `~/.local/share/fonts` and then selectable.

Update 2026-12-04: `aurora-appearance` installs third-party icon
themes, GTK themes, cursor themes, fonts, and wallpapers from a
directory, loose file, or `.tar`/`.tar.gz`/`.tar.xz`/`.zip`
archive into user XDG locations, with traversal/symlink/device
rejection, size/entry caps, staged atomic install, and
list/use/remove/current commands. The Settings Theme page picks
among installed assets and imports new ones through a built-in
file picker (starts in Downloads; archives, fonts, wallpapers, or
a theme folder; auto-replaces an existing same-name install and
selects the result for Apply); selection writes the Aurora settings keys,
enables opt-in XSETTINGS publishing, and the shell reloads icon
cache, font, wallpaper, and XSETTINGS live. Shell text renders
through Xft/fontconfig when available, so installed fonts apply
to Aurora surfaces. Remaining gaps: no preview thumbnails,
XPM icons still fall back, and cursor
changes apply to newly launched apps/session rather than every
running surface.

| Feature | Status | Aurora evidence | Gap | Priority / next |
| --- | --- | --- | --- | --- |
| Light/dark and accent | Partial | `core/palette.c` dynamic palette, AA-tested contrast | Shell only; apps and Files not fully synchronized | P1: propagate palette to all Aurora apps |
| GTK theme selection | Partial | Settings Theme picker + `aurora-appearance use gtk`, XSETTINGS/GTK_THEME when opt-in | No preview; running GTK apps may need restart | P1: preview |
| Icon theme use | Partial | Freedesktop lookup with inheritance, PNG decode + SVG rasterization, bounded cache | XPM-only icons fall back to procedural tiles | P2: XPM decode |
| Cursor theme selection | Partial | Settings Theme picker + `aurora-appearance use cursor`, XCURSOR_THEME export | No size choice or live apply to running surfaces | P1: cursor size + live apply |
| Font selection | Partial | Settings Theme picker; shell/widgets text via Xft/fontconfig (`platform/x11/font.c`), XSETTINGS Gtk/FontName | No size UI; Files/Settings/toast still bitmap | P1: size + scalable text everywhere |
| Install icon theme | Partial | `aurora-appearance install` (dir/tar/zip, validated index.theme, safe extraction) | Settings import picker; no preview | P2: preview |
| Install GTK theme | Partial | `aurora-appearance install` validates gtk-2.0/3.0/4.0 | Settings import picker; no preview | P2: preview |
| Install cursor theme | Partial | `aurora-appearance install` validates cursors/ or cursor index | Settings import picker; no preview | P2: preview |
| Install fonts | Partial | `aurora-appearance install` ttf/otf/ttc + fc-cache refresh; remove supported | Settings import picker; no preview | P2: preview |
| Theme store or browse | Missing | None | No online catalog, screenshots, ratings, updates | P2: optional catalog after local import works |
| Wallpaper install and picker | Partial | `aurora-appearance install/use wallpapers` (PNG/JPEG), Settings picker, live shell reload | No preview grid or per-monitor wallpaper | P1: preview grid |
| SVG icon rendering | Partial | `core/svg_icon.c`: librsvg via dlopen + Cairo, bounded size/file, aspect-fit; shell, dock, desktop icons, taskbar, Wayland preview | Needs cairo dev at build and librsvg runtime; XPM still falls back; no currentColor recoloring | P2: XPM or symbolic recolor |
| HiDPI and icon scaling | Partial | UI scale 100-250 percent, icon size/scale lookup, Xft text scales | Files/Settings/toast bitmap; fractional scale incomplete | P1: scalable text everywhere |

Importer behavior implemented in `apps/aurora-appearance` and
covered by `tests/test_appearance.py`: accepts directories, loose
font/wallpaper files, `.tar`, `.tar.gz`/`.tgz`, `.tar.xz`, and
`.zip`; rejects absolute/traversal paths, symlinks, hardlinks,
devices, duplicate entries, and oversize archives; validates
asset markers; installs into `~/.local/share/icons`,
`~/.local/share/themes`, `~/.local/share/fonts`, and
`~/.local/share/backgrounds/aurora`; never runs archive scripts;
refreshes the font cache. Still missing: preview/author display
and one-click rollback in a GUI.

## 8. Notifications

Xfce reference: xfce4-notifyd with themes, actions, Do Not Disturb,
per-application settings, log.

| Feature | Status | Aurora evidence | Gap | Priority / next |
| --- | --- | --- | --- | --- |
| Notification daemon | Partial | `core/notifications_dbus.c` owns org.freedesktop.Notifications when GIO built | Optional build dependency; ownership conflicts need real-session tests | P1: make GIO required or fallback explicit |
| Toasts with actions and urgency | Partial | Actions, urgency, resident/transient, DND bypass for critical | Rich image data, markup, sound, keyboard action path missing | P1: keyboard actions and images |
| History center | Partial | In-memory history, latest entries shown, clear command | No search, grouping, per-app filter | P2: grouped history |
| Do Not Disturb | Done | DND setting and IPC, critical bypass | No schedule or per-app exceptions | P2: DND schedule |
| Per-application settings | Missing | None | Cannot mute or configure individual apps | P2: per-app rules |
| Icon, image, markup handling | Partial | Icon names recorded, markup stripped safely | No image-data pixmaps, no safe markup rendering | P2: image-data support |
| Persistent history | Partial | Bounded private log (200) restored at shell start; clear wipes it; transient excluded; opt-out in Settings Privacy | No per-app history rules | P3: per-app rules |

## 9. Power, locker, screensaver

Xfce reference: xfce4-power-manager, xfce4-screensaver locker,
lid/AC/battery policies, power profiles.

| Feature | Status | Aurora evidence | Gap | Priority / next |
| --- | --- | --- | --- | --- |
| Power actions | Partial | logind Can checks and actions with two-step confirmation in `core/power.c` | No graphical dialog; real polkit prompts unverified | P0: power dialog plus real session test |
| Battery indicator and warnings | Partial | Sysfs battery, warnings at 20/10/5 percent | No time estimate, history, per-device batteries | P1: UPower integration |
| Idle blank and suspend | Partial | Screen blank setting, optional idle suspend | No idle inhibitor handling for video/presentation | P1: logind idle inhibitors |
| Lid and AC policies | Missing | None | No lid-close, AC vs battery, sleep button actions | P1: power policy settings |
| Power profiles | Missing | Performance profile is shell-only | No power-profiles-daemon or TLP integration | P2: profile switching |
| Brightness | Partial | brightnessctl in controls worker | No keyboard brightness keys, per-display, night dimming | P1: brightness keys and OSD |
| Screen locker | Partial | `apps/locker.c` fullscreen grab, PAM via dlopen, fail closed | Successful unlock and display-manager session unproven | P0: prove unlock on real account/VM |
| Screensaver | Partial | Clock screensaver (gradient, drifting clock) after idle timeout, Settings Display toggle | One theme, no lock delay/message | P2: themes |
| Lock on suspend and lid | Missing | None | Suspend may resume unlocked depending on system | P0: lock-before-suspend hook |

## 10. Display, input, keyboard, mouse, accessibility

Xfce reference: Display settings with profiles, Keyboard layout
and shortcuts, Mouse/Touchpad, Accessibility settings.

| Feature | Status | Aurora evidence | Gap | Priority / next |
| --- | --- | --- | --- | --- |
| Multi-output and hotplug | Partial | Runtime XRandR discovery, per-output surfaces, relayout | Physical multi-monitor and GPU unverified | P0: real hardware test |
| Resolution, refresh, rotation | Missing | Outputs reported in status/settings | Cannot change mode, rotation, position, primary, mirroring | P0: display configuration with timed revert |
| Scaling and DPI | Partial | DPI buckets and AURORA_UI_SCALE override | Fractional scaling, per-output scale, text scaling incomplete | P1: fractional and per-output scale |
| Night light and color profiles | Missing | None | No blue-light filter, ICC, gamma, calibration | P2: night light |
| Keyboard layout | Partial | Settings Input layout picker (us/ir/de/fr/es/ru/ara/tr) applied via setxkbmap at startup/reload; panel layout indicator | No variants, compose, multi-layout switching | P1: multi-layout |
| Key repeat | Partial | Key repeat on/off setting | No delay/rate sliders | P2: repeat sliders |
| Global shortcuts | Partial | Super+D/E/L, Ctrl+Alt+T, Print via XGrabKey | Fixed set, Wayland none | P1: editor |
| Mouse and touchpad | Partial | Pointer speed slow/normal/fast | No acceleration, natural scroll, tap-to-click, disable while typing | P1: touchpad settings |
| Tablet, touch, gestures | Missing | Wayland pointer/keyboard only | No touch, stylus, gestures, on-screen keyboard | P2: touch and OSK |
| Screen reader and AT-SPI | Missing | `docs/ACCESSIBILITY.md` inventory | Shell exposes no accessibility tree | P1: AT-SPI for shell surfaces |
| High contrast and large text | Missing | AA contrast tested, UI scaling exists | No high-contrast theme or text-only scaling | P1: high-contrast palette |
| Motor aids | Missing | None | No sticky/slow/bounce keys, dwell click, mouse keys | P2: accessibility input aids |
| Keyboard navigation | Partial | Launcher, Mission, Files, panel/dock focus order | Tray and notification actions unreachable; X11 focus underline not drawn | P1: complete focus paths |
| Contrast and reduced motion | Partial | Palette AA tests, motion off setting | No system reduced-motion signal, color-blind guarantee | P2: follow system settings |

## 11. Network, Bluetooth, audio, media

Xfce reference: usually NetworkManager applet, Blueman, PulseAudio
plugin/pavucontrol-class tools integrated with panel and settings.

| Feature | Status | Aurora evidence | Gap | Priority / next |
| --- | --- | --- | --- | --- |
| Wi-Fi status and toggle | Partial | nmcli via controls worker in `platform/x11/controls.c` | Real hardware and permissions unverified | P1: NetworkManager D-Bus |
| Wi-Fi network picker | Missing | Toggle only | No scan list, password prompt, enterprise auth | P0: network picker |
| Wired, VPN, hotspot, proxy | Missing | Network page is informational | No connection management | P1: connection editor |
| Bluetooth toggle | Partial | bluetoothctl via controls worker | No device list or state detail | P1: BlueZ D-Bus |
| Bluetooth pairing | Missing | None | No pair, trust, connect, audio device handling | P0: Bluetooth device UI |
| Volume and mute | Partial | pactl via controls worker, sliders in controls | Real PipeWire/PulseAudio session unverified | P1: native audio API |
| Audio devices and profiles | Missing | Audio page lists cards | No output/input selection, profiles, ports | P0: device picker |
| Microphone control | Missing | None | No mic volume, mute, level, privacy indicator | P1: mic controls and indicator |
| Media controls | Partial | playerctl MPRIS in controls | No album art, seek, player picker | P2: richer media card |
| Control center state | Partial | Wi-Fi/Bluetooth/volume/brightness/battery/media rows | Tiles and sliders do not match mockup; some rows informational | P0: control center redesign |
| Airplane mode | Missing | Separate radio toggles only | No rfkill master toggle | P2: airplane toggle |

## 12. Clipboard and screenshot

Xfce reference: xfce4-clipman history, xfce4-screenshooter with
region/window/fullscreen, delay, upload/edit actions.

| Feature | Status | Aurora evidence | Gap | Priority / next |
| --- | --- | --- | --- | --- |
| Clipboard history | Partial | `apps/aurora-clipboard` backend and `apps/clipboard.c` GUI | Capture is explicit/opt-in; xclip transport limits | P1: XFixes capture with consent |
| Automatic capture | Partial | Opt-in capture and private mode | Not a resident manager by default; Wayland data-control only in preview | P1: session clipboard service |
| Search, pin, delete | Partial | Pin/delete/prune in backend, GUI list | Search is CLI grep; no image preview polish | P2: GUI search and previews |
| Screenshot region/full/window | Partial | `apps/screenshot.c` selection, full, window, keyboard nudge | Interactive path needs real WM verification; Wayland PPM only | P1: PNG and portal path |
| Delay and copy to clipboard | Partial | Delay flag and clipboard copy supported | No preview, annotate, save-as dialog | P2: screenshot preview actions |
| Screen recording | Missing | None | No video capture | P2: recorder via portal/ffmpeg |
| OCR and annotation | Missing | None | No text extraction or markup | P3: annotation tool |

## 13. Bundled applications and goodies

Xfce reference: terminal, Mousepad, Ristretto, Parole, Xarchiver,
Catfish, task manager, dictionary, calendar, burner, plus distro
defaults for calculator, PDF, software center.

| Feature | Status | Aurora evidence | Gap | Priority / next |
| --- | --- | --- | --- | --- |
| Terminal emulator | External dependency | DEB depends on xterm or x-terminal-emulator; dock launches generic terminal | No Aurora terminal, tabs, profiles, dropdown | P0: bundle or formally depend on a terminal |
| Text editor | Partial | `aurora-utilities notes [file]`: edit/save text files | No syntax highlighting/tabs/find | P1: find/replace |
| Image viewer | Partial | `aurora-utilities image <file>`: PNG/JPEG fit view | No zoom/rotate/gallery | P2: zoom |
| Media player | Missing | MPRIS control of external players only | No Parole-class audio/video player | P2: media player or dependency |
| Archive manager | Partial | Files Archive action covers create/extract | No standalone Xarchiver-class GUI | P2: archive browser |
| Task manager | Partial | `aurora-utilities tasks`: process list by memory, End task (SIGTERM) | No CPU graph/priority | P2: CPU% |
| Calculator | Partial | `aurora-utilities calc`: expression evaluator with sqrt/abs/pi | No history/conversions | P3: history |
| Calendar and clock app | Partial | `aurora-utilities calendar`: month view, live clock, per-day events | No reminders/recurrence | P2: reminders |
| Dictionary | Missing | None | No xfce4-dict equivalent | P3: dictionary |
| PDF and document viewer | Missing | Opens via xdg-open if installed | No bundled viewer | P2: viewer or dependency |
| Software center | Missing | None | No install/remove apps, updates UI | P1: integrate distro store or PackageKit |
| Disk usage and partitions | Partial | Disk Usage app: mount usage bars + home folder size | No SMART/partition editing | P3: partition tool |
| Disc burner | Missing | None | No Xfburn equivalent | P3: burner |
| Notes | Partial | Notes utility with Ctrl+S save | No sticky desktop notes | P3: sticky |
| System monitor | Partial | Widgets CPU/RAM/disk/network | No history graphs, sensors, per-process detail | P2: monitor app |
| Diagnostics | Partial | `apps/aurora-doctor` reports runtime utilities | No GUI, log viewer, crash reports | P2: diagnostics page |

## 14. MIME, defaults, autostart, portals, polkit, secrets, printing

Xfce reference: exo preferred applications, MIME editor, autostart
editor, polkit agent from distro, keyring, portals, CUPS printing.

| Feature | Status | Aurora evidence | Gap | Priority / next |
| --- | --- | --- | --- | --- |
| MIME associations | Partial | `core/mimeapps.c` preserves unrelated mimeapps.list sections; category defaults in Settings | No full per-type MIME editor | P1: per-type editor |
| Default browser/mail/terminal | Partial | Browser and mail defaults via mimeapps.list | No terminal default (no standard MIME type) | P2: helper config |
| Autostart | Partial | `session/autostart.py` XDG subset with Hidden/OnlyShowIn/TryExec | No GUI, no delay, no full spec, errors silent | P1: autostart editor |
| Polkit agent | Missing | logind interactive actions rely on external agent | Aurora ships no authentication agent; prompts may not appear | P0: bundle or depend on agent, verify |
| Secrets and keyring | Missing | None | No Secret Service provider or unlock integration | P1: gnome-keyring/kwallet integration |
| xdg-desktop-portal | Missing | Wayland uses wlroots-native clipboard/screencopy | No portal backend for screenshot, file chooser, settings, inhibit | P0: portal backend |
| Printing and scanning | Missing | None | No printer setup, queue, scan UI | P1: CUPS integration |
| UDisks and GVfs | Partial | Media discovery, gio trash and launch | No mount/eject, remote mounts, trash backend depth | P0: UDisks/GVfs in Files |
| Flatpak and Snap | Partial | Desktop entries scanned from XDG dirs | No permissions, portal, update integration | P2: sandbox app support |
| XDG user directories | Partial | Screenshot dir and conventional places | No localized user-dirs management | P2: user dirs settings |
| GTK/Qt integration | Partial | Opt-in XSETTINGS, GTK_THEME and XCURSOR_THEME export | Off by default; Qt platform theme, dark preference sync incomplete | P1: portal settings sync |
| Recent files | Partial | Recent Files app reads recently-used.xbel, click opens | Not in launcher/Files sidebar yet | P2: sidebar place |
| Trash specification | Partial | gio trash for delete | No trash info, restore, empty, per-volume trash | P0: full trash implementation |

## 15. Localization and text

Xfce reference: full translations, locale formats, RTL, input
methods through distro, localized settings.

| Feature | Status | Aurora evidence | Gap | Priority / next |
| --- | --- | --- | --- | --- |
| UI translations | Missing | English strings in shell and apps | No gettext, no translation files | P1: i18n framework |
| Locale formats | Missing | Clock and dates are fixed format | No locale date/time/number/unit formats | P1: locale-aware formatting |
| Localized app names | Done | Launcher reads localized Name/GenericName/Keywords with fallback | Aurora own UI still English | P1: translate Aurora strings |
| RTL and text shaping | Missing | UTF-8 sanitization and truncation in `core/text.c` | No bidi, shaping, Persian/Arabic rendering guarantee | P1: shaping library integration |
| Input methods | Missing | UTF-8 launcher input | No IBus/Fcitx, compose, dead keys guarantee | P1: IME support |
| Spellcheck | Missing | None | No dictionary or spellcheck in apps | P3: with editor |
| Date, time, timezone settings | Missing | Clock display only | No NTP, timezone, format settings | P2: date/time page |

## 16. Wayland

Xfce 4.20 reference: experimental Wayland for most components via
libxfce4windowing, external Labwc/Wayfire compositor, xfwm4 not
ported. Aurora is comparable in being experimental, but narrower:
a wlroots layer-shell preview, not a session.

| Feature | Status | Aurora evidence | Gap | Priority / next |
| --- | --- | --- | --- | --- |
| Layer-shell shell surfaces | Partial | `platform/wayland/preview.c` background/panel/dock/launcher/controls/toast under sway | Preview binary, not session; content still catching up with X11 | P1: promote to session component |
| Seat input | Partial | Pointer/keyboard via xkbcommon, virtual-input tested | Cursor rendering, touch, gestures, key repeat untested | P1: real-device input |
| Outputs and hotplug | Partial | wl_output tracking, per-output background/panel, hotplug verified in sway | Fractional scale and transform incomplete | P2: fractional scale |
| Launcher, tray, controls, notifications | Partial | Real launcher entries/icons, SNI tray, controls surface, toast | No notification history, DBusMenu, Files/settings integration | P1: Wayland parity slices |
| Clipboard and screenshot | Partial | data-control and screencopy wlroots protocols | No portal path; screenshot PPM in preview | P1: portal clipboard/screenshot |
| Portals | Missing | Documented in `docs/WAYLAND.md` | No xdg-desktop-portal backend | P0: portal backend |
| Window and workspace management | Missing | Compositor owns windows | No workspace protocol, window list, Mission Control | P1: ext-workspace/foreign-toplevel |
| Wayland session entry | Missing | No wayland-sessions entry or supervisor | Cannot log into Aurora Wayland from display manager | P1: session entry for wlroots compositors |
| Fractional scale and touch | Missing | Integer wl_output scale only | No fractional-scale, touch, tablet | P2: protocol additions |

## 17. Packaging, distribution, quality

Xfce reference: distro packages and metapackages, translations,
documentation, long-term maintenance, upgrade paths.

| Feature | Status | Aurora evidence | Gap | Priority / next |
| --- | --- | --- | --- | --- |
| User-local install | Partial | `install.sh` installs to user prefix | Alpha, build-from-source, wallpaper missing from clone | P0: fix wallpaper distribution |
| DEB package | Partial | `packaging/build-deb.sh`, version 0.20.0 alpha | CUI and Wayland disabled in DEB; install/upgrade/remove on fresh Ubuntu unverified | P0: fresh-VM package validation |
| Metapackage and dependencies | Partial | DEB Depends/Recommends Openbox, dbus, tools | No polkit agent, terminal guarantee, portal, keyring, fonts, icon theme defaults | P0: complete dependency set |
| Uninstall | Partial | `uninstall.sh` manifest-based, dry-run, preserves config | Package-manager rollback untested | P1: rollback test |
| Upgrade and migration | Missing | Settings schema version 1 only | No config migration, downgrade, backup/restore | P1: migration framework |
| License and asset provenance | Missing | `docs/HARDENING-0.90.md` blocker | No project license chosen; wallpaper provenance unrecorded | P0: choose license |
| Wallpaper in repository | Missing | Local `assets/wallpaper.png` only | Fresh clone has no default wallpaper | P0: binary-capable push or generated default |
| CI and releases | Missing | Local CTest suites, benchmark docs | No CI matrix, signed releases, changelog discipline | P1: CI for Xlib/CUI/Wayland/ARM |
| Documentation and help | Partial | README and docs directory | README headings stale; no man pages or help app | P1: user guide and man pages |
| ARM support | Partial | ARM64/ARMv7 cross-build and qemu-user tests in `docs/ARM.md` | No real ARM hardware, glibc, or CUI cross-build | P2: real device verification |
| Long-running and real hardware | Partial | Benchmarks, 70-second soak, Xvfb/sway tests | No hour-scale soak, physical GPU/multi-monitor, real login | P0: soak and hardware gates |

## Mockup vs current UI gap

The approved mockup is a light glass lavender desktop. The current
implementation is a dark opaque alpha shell. Function exists for
many surfaces, but visual parity does not. Do not claim screenshot
parity until these rows close.

| Surface | Mockup target | Current implementation | Gap severity |
| --- | --- | --- | --- |
| Overall style | Light glass lavender, soft tonal surfaces, rounded cards, airy spacing | Dark opaque purple surfaces, hard cards | High |
| Top bar | Apps and Workspaces on left, status icons and clock on right, slim floating bar | Dark panel with logo, workspace, title, tray, clock | High |
| Desktop bento | Weather, media, calendar, system cards in light bento grid | Dark widgets for clock/calendar/CPU/RAM/disk/network, fixed position | High |
| Launcher | Centered panel, search, category pills, 5-column colorful icon grid | Dark launcher, 3-column cards, no category pills | High |
| Control center | Right-side light panel, toggle tiles, large sliders, media card, lock/settings/power actions | Dark controls popup with rows and sliders, no full tile layout | High |
| Workspace previews | Visual workspace cards with window previews | Mission Control title cards, no live thumbnails | Medium |
| Dock | Wide floating dock, large colorful icons, minimal labels | Small dock, small labels, five-slot heritage, procedural fallback icons | High |
| Typography | Modern anti-aliased UI font, clear hierarchy | Bitmap tiny text on several surfaces, ASCII fallback in widgets/toast/alerts/Mission | High |
| Icons | Full-color app icons from theme everywhere | Real PNG icons where theme provides them; SVG-only themes fall back | Medium |
| Notifications | Light glass toast and history matching system style | Dark toast/history, bitmap text in places | Medium |
| Files and Settings | Same light glass design language | Independent dark palettes, bitmap text, dense rows | Medium |

UI next steps, in order: scalable anti-aliased text on every
surface; light glass palette as default with dark variant; SVG
icon rendering; top bar status cluster; launcher category pills
and 5-column grid; control center tiles/sliders/media/power;
bento widgets with real weather/media data or honest unavailable
states; wide floating dock; workspace thumbnails where the WM or
compositor allows; screenshot comparison at 1280x800 and 1920x1080
for desktop, launcher, controls, notifications, Mission, Files,
and Settings.

## Recommended implementation order

1. P0 session truth: real Openbox/display-manager login, logout
   dialog, locker unlock proof, lock-on-suspend, polkit agent,
   complete DEB dependencies, license, wallpaper in repo.
2. P0 appearance: scalable text, light glass redesign, SVG icons,
   theme/icon/cursor/font/wallpaper pickers plus safe third-party
   archive and font installation with preview/remove/rollback.
3. P0 daily desktop: desktop icons, taskbar, panel/dock settings,
   launcher categories, global shortcuts, display configuration,
   keyboard layouts, default apps/MIME, Trash restore, volumes,
   archives, Open With.
4. P0 connectivity: Wi-Fi picker, Bluetooth pairing, audio device
   picker, portal backend.
5. P1 completeness: settings search and remaining pages, Files
   search/properties/drag-drop/remote, notification keyboard
   actions, accessibility tree and high contrast, localization
   framework and RTL shaping, Wayland session entry and portals.
6. P1/P2 applications: terminal, editor, image viewer, archive
   manager, task manager, calculator, calendar, software center,
   or explicit distro dependencies for each instead of Aurora code.
7. Quality gates: CI matrix, fresh Ubuntu install/upgrade/remove,
   hour-scale soak, real multi-monitor/GPU/ARM hardware, user
   documentation.

Parity definition: Aurora matches Xfce when a fresh Ubuntu install
boots into Aurora from the display manager, a user can install and
apply third-party icon/theme/font/cursor packs from Settings, manage
files/trash/volumes/archives, configure display/input/shortcuts/
defaults, join Wi-Fi and Bluetooth, choose audio devices, receive
notifications with actions, lock and resume safely, and use bundled
or depended-upon terminal/editor/image/archive/task/calculator
apps — with screenshots matching the approved mockup language.
Until then Aurora remains an alpha shell with broad partial
coverage, not a complete Xfce replacement.
