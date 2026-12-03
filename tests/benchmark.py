#!/usr/bin/env python3
"""Measure core only in isolated Xvfb; no physical hardware controls."""
import os, sys, time, subprocess, tempfile, pathlib, json

def sample(pid):
    p=pathlib.Path('/proc')/str(pid)
    stat=(p/'stat').read_text().rsplit(')',1)[1].split()
    rss=next(int(s.split()[1]) for s in (p/'status').read_text().splitlines() if s.startswith('VmRSS:'))
    return int(stat[11])+int(stat[12]),rss

build=pathlib.Path(sys.argv[1]).resolve(); source=pathlib.Path(__file__).resolve().parents[1]
seconds=float(sys.argv[2]) if len(sys.argv)>2 else 10
result=[]
with tempfile.TemporaryDirectory() as d:
    env=dict(os.environ,XDG_RUNTIME_DIR=d,XDG_CONFIG_HOME=d,AURORA_WALLPAPER=str(source/'assets/wallpaper.png'))
    env.pop('AURORA_IPC_RUNTIME',None)
    xv=subprocess.Popen(['Xvfb','-displayfd','1','-screen','0','1280x800x24','-nolisten','tcp'],stdout=subprocess.PIPE,text=True)
    p=None
    try:
        env['DISPLAY']=':'+xv.stdout.readline().strip()
        start=time.monotonic();p=subprocess.Popen([str(build/'aurora-native'),'--desktop'],env=env)
        def ctl(*args):return subprocess.check_output([str(build/'aurora-ctl'),*args],env=env,text=True,stderr=subprocess.DEVNULL).strip()
        for i in range(100):
            try:
                if ctl('ping')=='OK pong':break
            except subprocess.CalledProcessError:pass
            time.sleep(.025)
        else:raise RuntimeError('startup failed')
        startup=round((time.monotonic()-start)*1000)
        for profile in ('lite','balanced','ultra'):
            ctl('profile',profile);time.sleep(.4)
            t=time.monotonic();a,r=sample(p.pid);time.sleep(seconds);b,r2=sample(p.pid)
            result.append(dict(profile=profile,rss_kib=r2,cpu_percent=round(100*(b-a)/os.sysconf('SC_CLK_TCK')/(time.monotonic()-t),3)))
        ctl('quit');p.wait(timeout=5)
        print(json.dumps(dict(startup_ms=startup,display='Xvfb 1280x800x24, no WM',sample_seconds=seconds,core_only=True,results=result),indent=2))
    finally:
        if p and p.poll() is None:p.terminate();p.wait(timeout=5)
        xv.terminate();xv.wait(timeout=5)
