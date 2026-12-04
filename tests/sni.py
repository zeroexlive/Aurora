"""SNI tray check on a private session bus under Xvfb."""
import os, shutil, subprocess, sys, tempfile, time

if not shutil.which('Xvfb') or not shutil.which('dbus-daemon'):
    sys.exit(77)

native, ctl_bin, helper, item_bin = sys.argv[1:5]

with tempfile.TemporaryDirectory() as d:
    env = dict(os.environ, XDG_RUNTIME_DIR=d, XDG_CONFIG_HOME=d,
               AURORA_WALLPAPER=os.path.join(
                   os.path.dirname(__file__), '../assets/wallpaper.png'))
    xv = subprocess.Popen(['Xvfb', '-displayfd', '1', '-screen', '0',
                           '1280x800x24', '-nolisten', 'tcp'],
                          stdout=subprocess.PIPE,
                          stderr=subprocess.DEVNULL, text=True)
    env['DISPLAY'] = ':' + xv.stdout.readline().strip()
    bus = subprocess.Popen(['dbus-daemon', '--session',
                            '--print-address=1', '--nofork'],
                           stdout=subprocess.PIPE, text=True)
    env['DBUS_SESSION_BUS_ADDRESS'] = bus.stdout.readline().strip()
    procs = []

    def start(args, **kw):
        p = subprocess.Popen(args, env=env, **kw)
        procs.append(p)
        return p

    def ctl(*cmd):
        return subprocess.check_output([ctl_bin, *cmd], env=env,
                                       text=True).strip()

    def wait_status(fragment, timeout=5.0):
        deadline = time.time() + timeout
        status = ''
        while time.time() < deadline:
            try:
                status = ctl('status')
            except subprocess.CalledProcessError:
                time.sleep(0.05)
                continue
            if fragment in status:
                return status
            time.sleep(0.05)
        raise AssertionError(f'{fragment!r} not in status: {status}')

    try:
        shell = start([native, '--desktop'],
                      stdout=subprocess.DEVNULL,
                      stderr=subprocess.PIPE, text=True)
        for _ in range(100):
            if os.path.exists(d + '/aurora-native/control.sock'):
                break
            time.sleep(0.05)
        wait_status('sni=0')

        item = start([item_bin], stdout=subprocess.PIPE, text=True)
        assert item.stdout.readline().strip() == 'REGISTERED'
        wait_status('sni=1')

        # Watcher properties via gdbus when available.
        if shutil.which('gdbus'):
            out = subprocess.check_output(
                ['gdbus', 'call', '--session', '--dest',
                 'org.kde.StatusNotifierWatcher', '--object-path',
                 '/StatusNotifierWatcher', '--method',
                 'org.freedesktop.DBus.Properties.Get',
                 'org.kde.StatusNotifierWatcher',
                 'RegisteredStatusNotifierItems'],
                env=env, text=True)
            assert 'StatusNotifierItem' in out, out

        # Click the SNI icon in the panel (left of XEmbed host).
        subprocess.check_call(
            [helper, 'click', 'Aurora Panel', str(1280 - 360 - 13),
             '18'], env=env)
        line = item.stdout.readline().strip()
        assert line == 'Activate', line

        # Right-click opens the DBusMenu; click Quit (third entry).
        subprocess.check_call(
            [helper, 'click', 'Aurora Panel', str(1280 - 360 - 13),
             '18', '3'], env=env)
        time.sleep(0.7)
        subprocess.check_call(
            [helper, 'click', 'Aurora Tray Menu', '60', '74'],
            env=env)
        line = item.stdout.readline().strip()
        assert line == 'MenuEvent 3 clicked', line

        # Item disappearance unregisters it.
        item.terminate()
        item.wait(timeout=3)
        wait_status('sni=0')

        assert ctl('quit') == 'OK stopping'
        assert shell.wait(timeout=3) == 0
        print('SNI watcher/host registration, activation and '
              'unregistration passed')
    finally:
        for p in reversed(procs):
            if p.poll() is None:
                p.terminate()
                try:
                    p.wait(timeout=3)
                except subprocess.TimeoutExpired:
                    p.kill()
        bus.terminate()
        bus.wait(timeout=3)
        xv.terminate()
        xv.wait(timeout=3)
