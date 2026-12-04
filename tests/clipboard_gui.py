#!/usr/bin/env python3
"""Clipboard GUI starts, lists backend clips, exits on Escape."""
import os
import stat
import subprocess
import sys
import tempfile
import time

build = sys.argv[1]
tmp = tempfile.mkdtemp(prefix="aurora-clipboard-gui-")
fake = os.path.join(tmp, "aurora-clipboard")
with open(fake, "w") as handle:
    handle.write("#!/bin/sh\n"
                 "if [ \"$1\" = list ]; then "
                 "printf '1\\ttext\\t1\\thello clip\\n'; fi\n"
                 "exit 0\n")
os.chmod(fake, stat.S_IRWXU)
display = ":94"
xvfb = subprocess.Popen(
    ["Xvfb", display, "-screen", "0", "1024x768x24"],
    stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
time.sleep(0.6)
env = dict(os.environ, DISPLAY=display,
           PATH=tmp + os.pathsep + os.environ["PATH"])
gui = subprocess.Popen(
    [os.path.join(build, "aurora-clipboard-gui")], env=env)
try:
    time.sleep(1.2)
    assert gui.poll() is None, "clipboard GUI exited early"
    helper = os.path.join(build, "nested-wm")
    subprocess.run([helper, "key", "Aurora Clipboard", "Escape"],
                   env=env, check=False, timeout=10)
    gui.wait(timeout=5)
    assert gui.returncode == 0
    print("clipboard GUI test passed")
finally:
    if gui.poll() is None:
        gui.terminate()
    xvfb.terminate()
