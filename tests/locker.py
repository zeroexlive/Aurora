#!/usr/bin/env python3
"""Locker must stay locked after a wrong password (fail closed)."""
import os
import subprocess
import sys
import tempfile
import time

build = sys.argv[1]
display = ":93"
xvfb = subprocess.Popen(
    ["Xvfb", display, "-screen", "0", "1280x800x24"],
    stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
time.sleep(0.6)
env = dict(os.environ, DISPLAY=display,
           AURORA_PAM_SERVICE="aurora-nonexistent-service")
locker = subprocess.Popen([os.path.join(build, "aurora-locker")],
                          env=env)
try:
    time.sleep(1.0)
    assert locker.poll() is None, "locker exited early"
    helper = os.path.join(build, "nested-wm")
    for key in ("w", "r", "o", "n", "g", "Return"):
        subprocess.run([helper, "key", "Aurora Locker", key],
                       env=env, check=False, timeout=10)
        time.sleep(0.15)
    time.sleep(1.5)
    assert locker.poll() is None, \
        "locker unlocked with a wrong password"
    print("locker fail-closed test passed")
finally:
    locker.terminate()
    xvfb.terminate()
