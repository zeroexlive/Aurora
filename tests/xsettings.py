"""Opt-in XSETTINGS toolkit integration check under Xvfb."""
import os, shutil, subprocess, sys, tempfile, time

if not shutil.which('Xvfb'):
    sys.exit(77)

native, ctl_bin, check_bin = sys.argv[1:4]

with tempfile.TemporaryDirectory() as d:
    config = os.path.join(d, 'aurora-native')
    os.makedirs(config, mode=0o700)
    env = dict(os.environ, XDG_RUNTIME_DIR=d, XDG_CONFIG_HOME=d,
               AURORA_WALLPAPER=os.path.join(
                   os.path.dirname(__file__), '../assets/wallpaper.png'))
    xv = subprocess.Popen(['Xvfb', '-displayfd', '1', '-screen', '0',
                           '1280x800x24', '-nolisten', 'tcp'],
                          stdout=subprocess.PIPE,
                          stderr=subprocess.DEVNULL, text=True)
    env['DISPLAY'] = ':' + xv.stdout.readline().strip()
    procs = []

    def write_setting(key, value):
        path = os.path.join(config, key)
        with open(path, 'w') as f:
            f.write(value + '\n')
        os.chmod(path, 0o600)

    def run_shell():
        shell = subprocess.Popen([native, '--desktop'], env=env,
                                 stdout=subprocess.DEVNULL,
                                 stderr=subprocess.DEVNULL)
        procs.append(shell)
        for _ in range(100):
            if os.path.exists(d + '/aurora-native/control.sock'):
                break
            time.sleep(0.05)
        time.sleep(0.3)
        return shell

    def stop_shell(shell):
        subprocess.check_call([ctl_bin, 'quit'], env=env,
                              stdout=subprocess.DEVNULL)
        assert shell.wait(timeout=3) == 0
        procs.remove(shell)
        sock = d + '/aurora-native/control.sock'
        if os.path.exists(sock):
            os.unlink(sock)

    def check():
        return subprocess.check_output([check_bin], env=env,
                                       text=True)

    try:
        # Default: integration off, selection unowned.
        shell = run_shell()
        assert check().strip() == 'none', check()
        stop_shell(shell)

        # Opted in with explicit theme choices.
        write_setting('toolkit-integration', 'on')
        write_setting('gtk-theme', 'Adwaita')
        write_setting('icon-theme', 'Humanity')
        write_setting('cursor-theme', 'default')
        write_setting('font', 'Sans 11')
        shell = run_shell()
        out = check()
        for fragment in ('Net/ThemeName', 'Adwaita',
                         'Net/IconThemeName', 'Humanity',
                         'Gtk/FontName', 'Sans 11',
                         'Gtk/CursorThemeName'):
            assert fragment in out, (fragment, out)
        stop_shell(shell)
        print('XSETTINGS opt-in on/off passed')
    finally:
        for p in reversed(procs):
            if p.poll() is None:
                p.terminate()
                try:
                    p.wait(timeout=3)
                except subprocess.TimeoutExpired:
                    p.kill()
        xv.terminate()
        xv.wait(timeout=3)
