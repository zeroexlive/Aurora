#!/usr/bin/env python3
"""Run as regular user; requires installed/staged prefix and Openbox, Xvfb."""
import os,sys,subprocess,tempfile,time,pathlib
prefix=pathlib.Path(sys.argv[1]).resolve(); bins=prefix/'bin'
assert os.getuid()!=0,'Run without root'
with tempfile.TemporaryDirectory() as d:
    env=dict(os.environ,XDG_RUNTIME_DIR=d,XDG_CONFIG_HOME=d,HOME=d)
    env.pop('AURORA_IPC_RUNTIME',None);env.pop('AURORA_WALLPAPER',None);env.pop('DBUS_SESSION_BUS_ADDRESS',None)
    xv=subprocess.Popen(['Xvfb','-displayfd','1','-screen','0','1280x800x24','-nolisten','tcp'],stdout=subprocess.PIPE,text=True)
    p=None
    try:
        env['DISPLAY']=':'+xv.stdout.readline().strip()
        p=subprocess.Popen([str(bins/'aurora-session')],env=env)
        for _ in range(100):
            sockets=list(pathlib.Path(d).glob('aurora-session.*/aurora-native/control.sock'))
            if sockets:break
            if p.poll() is not None:raise RuntimeError('session ended')
            time.sleep(.05)
        else:raise RuntimeError('session timed out')
        env['AURORA_IPC_RUNTIME']=str(sockets[0].parents[1])
        def ctl(*args):return subprocess.check_output([str(bins/'aurora-ctl'),*args],env=env,text=True).strip()
        assert ctl('ping')=='OK pong'
        assert 'version=0.20' in ctl('status')
        assert 'window id #' in subprocess.check_output(['xprop','-root','_NET_SUPPORTING_WM_CHECK'],env=env,text=True)
        assert 'Aurora Desktop' in subprocess.check_output(['xwininfo','-root','-tree'],env=env,text=True)
        assert ctl('quit')=='OK stopping'
        assert p.wait(timeout=8)==0
        assert not sockets[0].exists()
        print('Staged session: Openbox, native desktop, IPC, exit and cleanup PASS')
    finally:
        if p and p.poll() is None:p.terminate();p.wait(timeout=8)
        xv.terminate();xv.wait(timeout=5)
