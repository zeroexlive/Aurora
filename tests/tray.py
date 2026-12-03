import os,sys,subprocess,tempfile,time,shutil
if not shutil.which('Xvfb'): sys.exit(77)
with tempfile.TemporaryDirectory() as d:
    xv=subprocess.Popen(['Xvfb','-displayfd','1','-screen','0','1280x800x24','-nolisten','tcp'],stdout=subprocess.PIPE,text=True)
    env=dict(os.environ,DISPLAY=':'+xv.stdout.readline().strip(),XDG_RUNTIME_DIR=d,XDG_CONFIG_HOME=d,AURORA_WALLPAPER=os.path.join(os.path.dirname(__file__),'../assets/wallpaper.png'))
    p=client=None
    try:
        p=subprocess.Popen([sys.argv[1],'--desktop'],env=env)
        client=subprocess.Popen([sys.argv[3]],env=env,stdout=subprocess.PIPE,text=True)
        assert client.stdout.readline().strip()=='DOCKED'
        subprocess.check_call([sys.argv[2],'quit'],env=env)
        assert p.wait(timeout=5)==0
        assert client.communicate(timeout=5)[0].strip()=='SURVIVED'
        assert client.returncode==0
    finally:
        for proc in (client,p,xv):
            if proc and proc.poll() is None: proc.terminate();proc.wait(timeout=5)
