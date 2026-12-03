import os,sys,subprocess,tempfile,time,shutil
if not shutil.which('Xvfb') or not shutil.which('xprop'): sys.exit(77)
with tempfile.TemporaryDirectory() as d:
    env=dict(os.environ,XDG_RUNTIME_DIR=d,XDG_CONFIG_HOME=d,AURORA_WALLPAPER=os.path.join(os.path.dirname(__file__),"../assets/wallpaper.png"))
    xv=subprocess.Popen(['Xvfb','-displayfd','1','-screen','0','1024x768x24','-nolisten','tcp'],stdout=subprocess.PIPE,stderr=subprocess.DEVNULL,text=True)
    env['DISPLAY']=':'+xv.stdout.readline().strip()
    p=None
    try:
        p=subprocess.Popen([sys.argv[1],'--desktop'],env=env)
        def ctl(*cmd): return subprocess.check_output([sys.argv[2],*cmd],env=env,text=True).strip()
        for _ in range(50):
            if os.path.exists(d+'/aurora-native/control.sock'): break
            time.sleep(.05)
        assert ctl('ping')=='OK pong'
        assert 'popup=closed' in ctl('status')
        assert 'wallpaper=fill' in ctl('status')
        assert 'widgets=on' in ctl('status')
        assert ctl('widgets','off')=='OK widgets changed'
        assert 'widgets=off' in ctl('status')
        assert ctl('widgets','on')=='OK widgets changed'
        assert 'widgets=on' in ctl('status')
        assert subprocess.run([sys.argv[2],'widgets','invalid'],env=env).returncode!=0
        for mode in ('fit','stretch','center','fill'):
            assert ctl('wallpaper',mode)=='OK wallpaper changed'
            assert 'wallpaper='+mode in ctl('status')
        assert subprocess.run([sys.argv[2],'wallpaper','invalid'],env=env).returncode!=0
        subprocess.check_call(['xprop','-root','-f','_NET_CURRENT_DESKTOP','32c','-set','_NET_CURRENT_DESKTOP','2'],env=env)
        assert 'workspace=2' in ctl('status')
        assert ctl('toggle')=='OK toggled'
        assert 'popup=open' in ctl('status')
        assert ctl('profile','lite')=='OK profile changed'
        assert 'profile=lite' in ctl('status')
        assert ctl('profile','ultra')=='OK profile changed'
        assert 'profile=ultra' in ctl('status')
        assert ctl('profile','balanced')=='OK profile changed'
        for name,kind in [('Aurora Panel','DOCK'),('Aurora Desktop','DESKTOP')]:
            out=subprocess.check_output(['xprop','-name',name,'_NET_WM_WINDOW_TYPE','_NET_WM_STATE','_NET_WM_STRUT_PARTIAL'],env=env,text=True)
            assert '_NET_WM_WINDOW_TYPE_'+kind in out and '_NET_WM_STATE_SKIP_TASKBAR' in out
            if kind=='DOCK': assert '= 0, 0, 36, 0' in out
        assert subprocess.run([sys.argv[1]],env=env,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL).returncode!=0
        out=subprocess.check_output(['xprop','-name','Aurora Dock','_NET_WM_WINDOW_TYPE','_NET_WM_STRUT_PARTIAL'],env=env,text=True)
        assert '_NET_WM_WINDOW_TYPE_DOCK' in out and '= 0, 0, 0, 90' in out
        assert ctl('launcher')=='OK launcher toggled'
        assert 'launcher=open' in ctl('status')
        out=subprocess.check_output(['xprop','-name','Aurora Launcher','_NET_WM_WINDOW_TYPE','_NET_WM_STATE'],env=env,text=True)
        assert '_NET_WM_WINDOW_TYPE_UTILITY' in out and '_NET_WM_STATE_SKIP_TASKBAR' in out
        assert ctl('toggle')=='OK toggled'
        assert 'launcher=closed' in ctl('status') and 'popup=open' in ctl('status')
        assert ctl('launcher')=='OK launcher toggled'
        assert 'launcher=open' in ctl('status') and 'popup=closed' in ctl('status')
        assert ctl('launcher')=='OK launcher toggled'
        assert 'launcher=closed' in ctl('status')
        assert ctl('notifications','toggle')=='OK notifications changed'
        assert ctl('notifications','dnd-on')=='OK notifications changed'
        assert ctl('notifications','clear')=='OK notifications changed'
        assert ctl('notifications','toggle')=='OK notifications changed'
        assert ctl('mission')=='OK mission toggled'
        out=subprocess.check_output(['xprop','-name','Aurora Mission Control','_NET_WM_WINDOW_TYPE','_NET_WM_STATE'],env=env,text=True)
        assert '_NET_WM_WINDOW_TYPE_UTILITY' in out and '_NET_WM_STATE_SKIP_TASKBAR' in out
        out=subprocess.check_output(['xwininfo','-name','Aurora Mission Control'],env=env,text=True)
        assert 'IsViewable' in out
        assert ctl('mission')=='OK mission toggled'
        out=subprocess.check_output(['xwininfo','-name','Aurora Mission Control'],env=env,text=True)
        assert 'IsUnMapped' in out
        assert ctl('quit')=='OK stopping'
        assert p.wait(timeout=3)==0
        assert not os.path.exists(d+'/aurora-native/control.sock')
        print('IPC, singleton, native desktop and dock properties, popup toggle and cleanup passed')
    finally:
        if p and p.poll() is None: p.terminate();p.wait(timeout=3)
        xv.terminate();xv.wait(timeout=3)
