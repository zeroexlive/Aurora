"""Notifications D-Bus check on a private session bus under Xvfb."""
import os, shutil, subprocess, sys, tempfile, time

if not shutil.which('Xvfb') or not shutil.which('dbus-daemon'):
    sys.exit(77)

native, ctl_bin, helper, client_bin = sys.argv[1:5]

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

    try:
        shell = start([native, '--desktop'],
                      stdout=subprocess.DEVNULL,
                      stderr=subprocess.PIPE, text=True)
        for _ in range(100):
            if os.path.exists(d + '/aurora-native/control.sock'):
                break
            time.sleep(0.05)
        assert 'OK' in ctl('status')
        time.sleep(0.5)  # let the D-Bus name be acquired

        client = start([client_bin], stdout=subprocess.PIPE,
                       text=True)
        caps = client.stdout.readline().strip()
        assert caps.startswith('CAPS'), caps
        assert 'actions' in caps and 'body' in caps, caps
        notify = client.stdout.readline().strip()
        assert notify.startswith('NOTIFY '), notify
        notice_id = notify.split()[1]
        time.sleep(0.5)

        # Open notification history and click the first action.
        assert ctl('notifications', 'toggle') == \
            'OK notifications changed'
        time.sleep(0.5)
        subprocess.check_call(
            [helper, 'click', 'Aurora Notifications', '60', '120'],
            env=env)
        line = client.stdout.readline().strip()
        assert line == f'ActionInvoked {notice_id} default', line
        line = client.stdout.readline().strip()
        assert line == f'NotificationClosed {notice_id} 2', line

        assert ctl('quit') == 'OK stopping'
        assert shell.wait(timeout=3) == 0
        print('Notifications capabilities, actions and close '
              'signals passed')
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
