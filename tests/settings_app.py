"""Settings app check: cycle theme, apply, verify persisted value."""
import io, os, shutil, subprocess, sys, tarfile, tempfile, time

if not shutil.which('Xvfb'):
    sys.exit(77)

app_bin, helper = sys.argv[1:3]

with tempfile.TemporaryDirectory() as d:
    config = os.path.join(d, 'aurora-native')
    os.makedirs(config, mode=0o700)
    # Appearance import fixture: icon theme tarball in Downloads,
    # aurora-appearance on PATH as an installed system would have.
    downloads = os.path.join(d, 'Downloads')
    os.makedirs(downloads)
    with tarfile.open(os.path.join(downloads, 'TestIcons.tar.gz'),
                      'w:gz') as tar:
        for name, data in (
                ('TestIcons/index.theme',
                 b'[Icon Theme]\nName=TestIcons\n'),
                ('TestIcons/48x48/apps/foo.png', b'\x89PNG')):
            info = tarfile.TarInfo(name)
            info.size = len(data)
            tar.addfile(info, io.BytesIO(data))
    bindir = os.path.join(d, 'bin')
    os.makedirs(bindir)
    shutil.copy(os.path.join(os.path.dirname(__file__), '..', 'apps',
                             'aurora-appearance'),
                os.path.join(bindir, 'aurora-appearance'))
    os.chmod(os.path.join(bindir, 'aurora-appearance'), 0o755)
    # Default-apps fixture: two browsers in the data dir.
    apps_dir = os.path.join(d, 'applications')
    os.makedirs(apps_dir)
    for app_id, name in (('aaa-browser.desktop', 'AAA Browser'),
                         ('zzz-browser.desktop', 'ZZZ Browser')):
        with open(os.path.join(apps_dir, app_id), 'w') as f:
            f.write('[Desktop Entry]\nType=Application\n'
                    f'Name={name}\nExec=true\n'
                    'MimeType=x-scheme-handler/http;text/html;\n')
    env = dict(os.environ, XDG_RUNTIME_DIR=d, XDG_CONFIG_HOME=d,
               HOME=d, XDG_DATA_HOME=os.path.join(d, '.local', 'share'), XDG_DATA_DIRS=d, PATH=bindir + ':' + os.environ['PATH'])
    xv = subprocess.Popen(['Xvfb', '-displayfd', '1', '-screen', '0',
                           '1280x800x24', '-nolisten', 'tcp'],
                          stdout=subprocess.PIPE,
                          stderr=subprocess.DEVNULL, text=True)
    env['DISPLAY'] = ':' + xv.stdout.readline().strip()
    app = subprocess.Popen([app_bin], env=env,
                           stdout=subprocess.DEVNULL,
                           stderr=subprocess.DEVNULL)
    try:
        time.sleep(2.0)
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
        # Theme page: import the icon theme from Downloads, apply.
        for x, y in ((94, 42), (530, 346), (100, 110), (340, 346)):
            subprocess.check_call(
                [helper, 'click', 'Aurora Settings', str(x), str(y)],
                env=env)
            time.sleep(0.7)
        installed = os.path.join(
            d, '.local', 'share', 'icons', 'TestIcons',
            'index.theme')
        assert os.path.exists(installed), 'theme not installed'
        subprocess.check_call(
            [helper, 'click', 'Aurora Settings', '100', '400'],
            env=env)
        time.sleep(0.8)
        with open(os.path.join(config, 'icon-theme')) as f:
            assert f.read().strip() == 'TestIcons'
        # Apps page: cycle browser choice, apply, check mimeapps.
        for x, y in ((565, 42), (100, 86), (100, 400)):
            subprocess.check_call(
                [helper, 'click', 'Aurora Settings', str(x), str(y)],
                env=env)
            time.sleep(0.7)
        with open(os.path.join(d, 'mimeapps.list')) as f:
            mimeapps = f.read()
        assert '[Default Applications]' in mimeapps
        assert 'text/html=zzz-browser.desktop;' in mimeapps, mimeapps
        assert 'x-scheme-handler/http=zzz-browser.desktop;' in mimeapps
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
