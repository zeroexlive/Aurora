#!/usr/bin/env python3
"""Primary-output layout test using a simulated two-output framebuffer."""
import os
import shutil
import socket
import subprocess
import sys
import tempfile
import time

SHELL, CTL, WM = sys.argv[1:4]
if not shutil.which("Xvfb"):
    print("SKIP: Xvfb not found")
    sys.exit(77)


def free_display():
    for n in range(240, 300):
        if not os.path.exists(f"/tmp/.X{n}-lock"):
            return n
    raise RuntimeError("no free X display")


def wait_socket(path, shell):
    for _ in range(100):
        if os.path.exists(path):
            try:
                with socket.socket(socket.AF_UNIX) as s:
                    s.settimeout(0.2)
                    s.connect(path)
                    s.sendall(b"ping\n")
                    if s.recv(64).startswith(b"OK"):
                        return
            except OSError:
                pass
        if shell.poll() is not None:
            raise AssertionError(
                f"shell exited {shell.returncode}: {shell.stderr.read()}")
        time.sleep(0.05)
    raise AssertionError("shell IPC socket never answered")


def ctl(env, command):
    return subprocess.run([CTL, command], env=env, text=True,
                          capture_output=True, timeout=5).stdout


def props(env, name):
    result = subprocess.run([WM, "props", name], env=env, text=True,
                            capture_output=True, timeout=5)
    assert result.returncode == 0, result.stderr
    return result.stdout


display = free_display()
with tempfile.TemporaryDirectory(prefix="aurora-display-") as tmp:
    env = dict(os.environ)
    env.update({
        "DISPLAY": f":{display}",
        "HOME": tmp,
        "XDG_CONFIG_HOME": os.path.join(tmp, "config"),
        "XDG_CACHE_HOME": os.path.join(tmp, "cache"),
        "XDG_DATA_HOME": os.path.join(tmp, "data"),
        "XDG_RUNTIME_DIR": os.path.join(tmp, "run"),
        "AURORA_DISPLAY_LAYOUT":
            "1280x800+0+0@286x179,1280x800+1280+0@286x179*",
    })
    os.makedirs(env["XDG_RUNTIME_DIR"], mode=0o700)
    for key in ("DBUS_SESSION_BUS_ADDRESS", "SESSION_MANAGER",
                "DESKTOP_SESSION", "XDG_SESSION_DESKTOP"):
        env.pop(key, None)
    xvfb = subprocess.Popen(
        ["Xvfb", f":{display}", "-screen", "0", "2560x800x24",
         "-nolisten", "tcp"],
        stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    wm = shell = None
    try:
        time.sleep(0.4)
        wm = subprocess.Popen([WM, "wm"], env=env,
                              stdout=subprocess.DEVNULL,
                              stderr=subprocess.DEVNULL)
        time.sleep(0.3)
        shell = subprocess.Popen([SHELL, "--desktop"], env=env,
                                 stdout=subprocess.DEVNULL,
                                 stderr=subprocess.PIPE, text=True)
        wait_socket(os.path.join(env["XDG_RUNTIME_DIR"],
                                 "aurora-native", "control.sock"), shell)
        status = ctl(env, "status")
        assert "outputs=2" in status, status
        assert "panels=2" in status, status
        assert "primary=1280x800+1280+0" in status, status
        assert "scale=125" in status, status

        panel = props(env, "Aurora Panel")
        assert "x=1280 y=0 width=1280 height=45" in panel, panel
        assert ("_NET_WM_STRUT_PARTIAL=0,0,45,0,0,0,0,0,1280,2559,0,0"
                in panel), panel
        dock = props(env, "Aurora Dock")
        assert "x=1701 y=687 width=438 height=103" in dock, dock
        assert ("_NET_WM_STRUT_PARTIAL=0,0,0,113,0,0,0,0,0,0,1701,2138"
                in dock), dock
        desktop = props(env, "Aurora Desktop")
        assert "x=1280 y=0 width=1280 height=800" in desktop, desktop
        panel2 = props(env, "Aurora Panel 1")
        assert "x=0 y=0 width=1280 height=45" in panel2, panel2
        assert ("_NET_WM_STRUT_PARTIAL=0,0,45,0,0,0,0,0,0,1279,0,0"
                in panel2), panel2
        desktop2 = props(env, "Aurora Desktop 1")
        assert "x=0 y=0 width=1280 height=800" in desktop2, desktop2
    finally:
        for proc in (shell, wm, xvfb):
            if proc and proc.poll() is None:
                proc.terminate()
                try:
                    proc.wait(timeout=3)
                except subprocess.TimeoutExpired:
                    proc.kill()
print("display layout test passed")
