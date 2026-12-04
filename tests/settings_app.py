"""Settings app check: cycle theme, apply, verify persisted value."""
import os, shutil, subprocess, sys, tempfile, time

if not shutil.which('Xvfb'):
    sys.exit(77)

app_bin, helper = sys.argv[1:3]

with tempfile.TemporaryDirectory() as d:
    config = os.path.join(d, 'aurora-native')
    os.makedirs(config, mode=0o700)
    env = dict(os.environ, XDG_RUNTIME_DIR=d, XDG_CONFIG_HOME=d)
    xv = subprocess.Popen(['Xvfb', '-displayfd', '1', '-screen', '0',
                           '1280x800x24', '-nolisten', 'tcp'],
                          stdout=subprocess.PIPE,
                          stderr=subprocess.DEVNULL, text=True)
    env['DISPLAY'] = ':' + xv.stdout.readline().strip()
    app = subprocess.Popen([app_bin], env=env,
                           stdout=subprocess.DEVNULL,
                           stderr=subprocess.DEVNULL)
    try:
        time.sleep(1.0)
        # Theme page, first row (theme light -> dark), then Apply.
        subprocess.check_call(
            [helper, 'click', 'Aurora Settings', '94', '42'], env=env)
        time.sleep(0.6)
        subprocess.check_call(
            [helper, 'click', 'Aurora Settings', '100', '86'], env=env)
        time.sleep(0.6)
        subprocess.check_call(
            [helper, 'click', 'Aurora Settings', '100', '400'],
            env=env)
        time.sleep(0.8)
        with open(os.path.join(config, 'theme')) as f:
            assert f.read().strip() == 'dark'
        with open(os.path.join(config, 'schema-version')) as f:
            assert f.read().strip() == '1'
        # Privacy page: enable DND and apply again.
        subprocess.check_call(
            [helper, 'click', 'Aurora Settings', '152', '42'], env=env)
        time.sleep(0.6)
        subprocess.check_call(
            [helper, 'click', 'Aurora Settings', '100', '86'], env=env)
        time.sleep(0.6)
        subprocess.check_call(
            [helper, 'click', 'Aurora Settings', '100', '400'],
            env=env)
        time.sleep(0.8)
        with open(os.path.join(config, 'dnd')) as f:
            assert f.read().strip() == 'on'
        # Close button exits cleanly.
        subprocess.check_call(
            [helper, 'click', 'Aurora Settings', '380', '400'],
            env=env)
        assert app.wait(timeout=3) == 0
        print('settings app apply passed')
    finally:
        if app.poll() is None:
            app.terminate()
            app.wait(timeout=3)
        xv.terminate()
        xv.wait(timeout=3)
