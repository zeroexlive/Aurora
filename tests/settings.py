import os, sys, tempfile, subprocess, shutil, time, pathlib
if not shutil.which('Xvfb'): sys.exit(77)
with tempfile.TemporaryDirectory() as d:
    env=dict(os.environ,XDG_RUNTIME_DIR=d,XDG_CONFIG_HOME=d,AURORA_WALLPAPER=str(pathlib.Path(__file__).resolve().parent.parent/'assets/wallpaper.png'))
    for key in ('AURORA_PROFILE','AURORA_WALLPAPER_MODE','AURORA_IPC_RUNTIME'): env.pop(key,None)
    xv=subprocess.Popen(['Xvfb','-displayfd','1','-screen','0','1024x768x24','-nolisten','tcp'],stdout=subprocess.PIPE,text=True)
    env['DISPLAY']=':'+xv.stdout.readline().strip()
    p=None
    def ctl(*args): return subprocess.check_output([sys.argv[2],*args],env=env,text=True).strip()
    def start():
        proc=subprocess.Popen([sys.argv[1],'--desktop'],env=env)
        for _ in range(100):
            if os.path.exists(d+'/aurora-native/control.sock'): return proc
            if proc.poll() is not None: raise RuntimeError('shell exited')
            time.sleep(.03)
        proc.terminate();proc.wait();raise RuntimeError('startup timeout')
    try:
        p=start()
        for command in [('profile','lite'),('wallpaper','fit'),('widgets','off'),('notifications','dnd-on'),('theme','light'),('accent','1177aa'),('motion','off')]: assert ctl(*command).startswith('OK')
        assert ctl('quit')=='OK stopping';assert p.wait(timeout=4)==0
        root=pathlib.Path(d)/'aurora-native'
        for k,v in dict(profile='lite',wallpaper='fit',widgets='off',dnd='on',theme='light',accent='1177aa',motion='off').items():
            assert (root/k).read_text()==v+'\n'
            assert (root/k).stat().st_mode & 0o777==0o600
        p=start(); status=ctl('status');assert all(s in status for s in ('profile=lite','wallpaper=fit','widgets=off','dnd=on','theme=light','accent=1177aa','motion=off'))
        assert ctl('quit')=='OK stopping';assert p.wait(timeout=4)==0
        (root/'profile').write_text('invalid\n');p=start();assert 'profile=balanced' in ctl('status')
        assert ctl('quit')=='OK stopping';assert p.wait(timeout=4)==0
        print('settings persistence, private permissions and invalid value fallback passed')
    finally:
        if p and p.poll() is None: p.terminate();p.wait(timeout=4)
        xv.terminate();xv.wait(timeout=4)
