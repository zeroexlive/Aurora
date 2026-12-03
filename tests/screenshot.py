import os,sys,subprocess,tempfile,shutil,struct
if not shutil.which('Xvfb'):sys.exit(77)
with tempfile.TemporaryDirectory() as d:
    xv=subprocess.Popen(['Xvfb','-displayfd','1','-screen','0','640x480x24','-nolisten','tcp'],stdout=subprocess.PIPE,text=True)
    try:
        env=dict(os.environ,DISPLAY=':'+xv.stdout.readline().strip(),AURORA_SCREENSHOT_DIR=d)
        subprocess.run([sys.argv[1],'--full','--no-clipboard'],env=env,check=True,timeout=5)
        from pathlib import Path
        p,=Path(d).glob('*.png');b=p.read_bytes();assert b[:8]==b'\x89PNG\r\n\x1a\n';assert struct.unpack('>II',b[16:24])==(640,480);assert p.stat().st_mode&0o077==0
    finally:xv.terminate();xv.wait(timeout=5)
