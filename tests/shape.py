import os, sys, subprocess, shutil
if not shutil.which('Xvfb'):
    sys.exit(77)
xv = subprocess.Popen(['Xvfb', '-displayfd', '1', '-screen', '0',
                       '640x480x24', '-nolisten', 'tcp'],
                      stdout=subprocess.PIPE, text=True)
try:
    env = dict(os.environ, DISPLAY=':' + xv.stdout.readline().strip())
    sys.exit(subprocess.run([sys.argv[1]], env=env).returncode)
finally:
    xv.terminate()
    xv.wait(timeout=5)
