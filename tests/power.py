"""Power confirmation flow against a fake login1 on a private bus."""
import os, shutil, subprocess, sys, tempfile, time

if not shutil.which('Xvfb') or not shutil.which('dbus-daemon'):
    sys.exit(77)

native, ctl_bin, fake_bin = sys.argv[1:4]

with tempfile.TemporaryDirectory() as d:
    env = dict(os.environ, XDG_RUNTIME_DIR=d, XDG_CONFIG_HOME=d,
               AURORA_LOGIND_BUS='session',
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

    def ctl(*cmd):
        return subprocess.run([ctl_bin, *cmd], env=env, text=True,
                              capture_output=True).stdout.strip()

    try:
        fake = subprocess.Popen([fake_bin], env=env,
                                stdout=subprocess.PIPE, text=True)
        procs.append(fake)
        assert fake.stdout.readline().strip() == 'READY'
        shell = subprocess.Popen([native, '--desktop'], env=env,
                                 stdout=subprocess.DEVNULL,
                                 stderr=subprocess.DEVNULL)
        procs.append(shell)
        for _ in range(100):
            if os.path.exists(d + '/aurora-native/control.sock'):
                break
            time.sleep(0.05)

        # Confirm without arming is rejected.
        assert ctl('power-confirm').startswith('ERR')
        # Arm, then confirm executes via logind.
        assert ctl('power', 'suspend') == \
            'OK confirm suspend within 10s'
        assert ctl('power-confirm') == 'OK power action requested'
        assert fake.stdout.readline().strip() == \
            'Suspend interactive=1'
        # Unknown action rejected.
        assert ctl('power', 'explode').startswith('ERR')

        assert ctl('quit') == 'OK stopping'
        assert shell.wait(timeout=3) == 0
        print('power confirmation flow passed')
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
