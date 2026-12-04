"""0.20.1 exit-gate check: shell under a real (minimal EWMH) WM.

Starts Xvfb, the test WM in nested_wm.c, then aurora-native
--desktop. Exercises panel/launcher/workspace/mission input with
synthetic X events, checks EWMH properties and struts, and saves
screenshots next to the build directory when AURORA_SHOT_DIR is set.
Synthetic events bypass pointer routing, so corner hit-testing is
covered separately by the rounded-shape test.
"""
import os, shutil, subprocess, sys, tempfile, time

if not shutil.which('Xvfb') or not shutil.which('ffmpeg'):
    sys.exit(77)

native, ctl_bin, helper = sys.argv[1], sys.argv[2], sys.argv[3]
shot_dir = os.environ.get('AURORA_SHOT_DIR')
label = os.environ.get('AURORA_SHOT_LABEL', 'nested')

with tempfile.TemporaryDirectory() as d:
    env = dict(os.environ, XDG_RUNTIME_DIR=d, XDG_CONFIG_HOME=d,
               AURORA_WALLPAPER=os.path.join(
                   os.path.dirname(__file__), '../assets/wallpaper.png'))
    xv = subprocess.Popen(['Xvfb', '-displayfd', '1', '-screen', '0',
                           '1280x800x24', '-nolisten', 'tcp'],
                          stdout=subprocess.PIPE,
                          stderr=subprocess.DEVNULL, text=True)
    env['DISPLAY'] = ':' + xv.stdout.readline().strip()
    procs = []

    def start(args, **kw):
        p = subprocess.Popen(args, env=env, **kw)
        procs.append(p)
        return p

    def ctl(*cmd):
        return subprocess.check_output([ctl_bin, *cmd], env=env,
                                       text=True).strip()

    def help_out(*args):
        return subprocess.check_output([helper, *args], env=env,
                                       text=True).strip()

    def shot(name):
        if not shot_dir:
            return
        os.makedirs(shot_dir, exist_ok=True)
        subprocess.run(['ffmpeg', '-y', '-loglevel', 'error', '-f',
                        'x11grab', '-video_size', '1280x800', '-i',
                        env['DISPLAY'], '-frames:v', '1',
                        os.path.join(shot_dir,
                                     f'{label}-{name}.png')],
                       check=True)

    def wait_status(fragment, timeout=3.0):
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
        wm = start([helper, 'wm'], stdout=subprocess.PIPE, text=True)
        assert wm.stdout.readline().strip() == 'WM READY'
        assert help_out('rootprop', '_NET_NUMBER_OF_DESKTOPS') == \
            '_NET_NUMBER_OF_DESKTOPS=4'

        shell = start([native, '--desktop'],
                      stdout=subprocess.DEVNULL, stderr=subprocess.PIPE,
                      text=True)
        for _ in range(100):
            if os.path.exists(d + '/aurora-native/control.sock'):
                break
            time.sleep(0.05)
        status = wait_status('workspace=0')
        assert 'wallpaper=fill' in status, status
        time.sleep(0.5)
        shot('desktop')

        # EWMH surface roles and struts under the WM.
        panel = help_out('props', 'Aurora Panel')
        assert '_NET_WM_WINDOW_TYPE_DOCK' in panel, panel
        assert '_NET_WM_STRUT_PARTIAL=0,0,36,0' in panel, panel
        dock = help_out('props', 'Aurora Dock')
        assert '_NET_WM_WINDOW_TYPE_DOCK' in dock, dock
        assert '_NET_WM_STRUT_PARTIAL=0,0,0,96' in dock, dock
        desktop = help_out('props', 'Aurora Desktop')
        assert '_NET_WM_WINDOW_TYPE_DESKTOP' in desktop, desktop
        workarea = help_out('rootprop', '_NET_WORKAREA')
        assert workarea.startswith('_NET_WORKAREA=0,36,1280,'), workarea

        # Panel input: Controls pill toggles the popup.
        help_out('click', 'Aurora Panel', '1230', '18')
        wait_status('popup=open')
        shot('controls')
        help_out('click', 'Aurora Panel', '1230', '18')
        wait_status('popup=closed')

        # Panel input: Aurora button opens launcher; typing + Escape.
        help_out('click', 'Aurora Panel', '60', '18')
        wait_status('launcher=open')
        for ch in 'libre':
            help_out('key', 'Aurora Launcher', ch)
            time.sleep(0.05)
        time.sleep(0.3)
        shot('launcher')
        shape = help_out('shape', 'Aurora Launcher')
        assert 'bounding_rects=0' not in shape, shape
        help_out('key', 'Aurora Launcher', 'Escape')
        wait_status('launcher=closed')

        # A normal application window managed by the WM.
        client = start([helper, 'client', 'Test App', 'testapp'],
                       stdout=subprocess.PIPE, text=True)
        client_line = client.stdout.readline().strip()
        assert client_line.startswith('CLIENT 0x'), client_line
        client_id = int(client_line.split()[1], 16)
        time.sleep(0.5)
        active = help_out('rootprop', '_NET_ACTIVE_WINDOW')
        assert active == f'_NET_ACTIVE_WINDOW={client_id}', active
        shot('client')

        # Workspace switch via panel pills hides/shows the client.
        help_out('click', 'Aurora Panel', '295',
                 '18')
        wait_status('workspace=1')
        time.sleep(0.3)
        props = help_out('props', 'Test App')
        assert 'map=unmapped' in props, props
        help_out('click', 'Aurora Panel', '265', '18')
        wait_status('workspace=0')
        time.sleep(0.3)
        props = help_out('props', 'Test App')
        assert 'map=viewable' in props, props

        # Mission Control lists the client; clicking its card
        # activates it and closes Mission Control.
        assert ctl('mission') == 'OK mission toggled'
        time.sleep(0.5)
        mission = help_out('props', 'Aurora Mission Control')
        assert 'map=viewable' in mission, mission
        shot('mission')
        help_out('click', 'Aurora Mission Control', '100', '130')
        time.sleep(0.5)
        mission = help_out('props', 'Aurora Mission Control')
        assert 'map=unmapped' in mission, mission
        active = help_out('rootprop', '_NET_ACTIVE_WINDOW')
        assert active == f'_NET_ACTIVE_WINDOW={client_id}', active

        # Right-click a launcher tile pins it to the dock and
        # persists; right-clicking the dock slot unpins it.
        help_out('click', 'Aurora Panel', '60', '18')
        wait_status('launcher=open')
        time.sleep(0.3)
        help_out('click', 'Aurora Launcher', '268', '140', '3')
        wait_status('pins=1')
        pins_file = os.path.join(d, 'aurora-native', 'pins')
        assert os.path.exists(pins_file)
        with open(pins_file) as f:
            assert f.read().strip().endswith('.desktop')
        help_out('key', 'Aurora Launcher', 'Escape')
        wait_status('launcher=closed')
        time.sleep(0.3)
        shot('pinned-dock')
        help_out('click', 'Aurora Dock', '40', '40', '3')
        wait_status('pins=0')

        # Dock hover motion does not crash; clean quit leaves the
        # WM and the application window alive.
        help_out('motion', 'Aurora Dock', '40', '40')
        time.sleep(0.3)
        assert ctl('quit') == 'OK stopping'
        assert shell.wait(timeout=3) == 0
        assert wm.poll() is None
        assert client.poll() is None
        print('Nested WM: EWMH roles/struts/workarea, panel, launcher '
              'typing, workspace switch, mission activation and '
              'clean quit passed')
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
