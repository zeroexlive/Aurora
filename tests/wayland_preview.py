import os, subprocess, sys, time

# Requires a running wlroots-based compositor (layer-shell).
# Skips (77) when no Wayland display is available.
if not os.environ.get("WAYLAND_DISPLAY"):
    sys.exit(77)
preview = sys.argv[1]
injector = sys.argv[2] if len(sys.argv) > 2 else None
probe = subprocess.run([preview, "--probe"], capture_output=True, text=True, timeout=10)
print(probe.stdout.strip())
if probe.returncode != 0:
    print(probe.stderr.strip(), file=sys.stderr)
    sys.exit(1)
proc = subprocess.Popen([preview], stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
time.sleep(1)
if proc.poll() is not None:
    print(proc.stderr.read().strip(), file=sys.stderr)
    sys.exit(1)
if injector and os.path.exists(injector):
    inj = subprocess.run([injector], capture_output=True, text=True, timeout=15)
    print(inj.stdout.strip())
    if inj.returncode != 0:
        print(inj.stderr.strip(), file=sys.stderr)
        proc.terminate()
        sys.exit(1)
    # Injected click focuses the dock; injected Escape quits the preview.
    try:
        out, err = proc.communicate(timeout=5)
    except subprocess.TimeoutExpired:
        proc.terminate()
        out, err = proc.communicate(timeout=5)
        print("preview did not quit on injected Escape", file=sys.stderr)
        print(out, err, file=sys.stderr)
        sys.exit(1)
    print(out.strip())
    for needle in ("pointer enter dock", "pointer button", "dock slot 0", "launcher open", "clipboard selection: aurora-clipboard-test", "keyboard key", "Escape pressed"):
        if needle not in out:
            print(f"missing {needle!r} in preview log", file=sys.stderr)
            sys.exit(1)
    if proc.returncode != 0:
        print(err.strip(), file=sys.stderr)
        sys.exit(1)
else:
    proc.terminate()
    if proc.wait(timeout=5) != 0:
        print(proc.stderr.read().strip(), file=sys.stderr)
        sys.exit(1)
import tempfile
shot = os.path.join(tempfile.mkdtemp(), "shot.ppm")
r = subprocess.run([preview, "--screenshot", shot], capture_output=True, text=True, timeout=15)
print(r.stdout.strip())
if r.returncode != 0 or not os.path.exists(shot) or os.path.getsize(shot) < 1000:
    print(r.stderr.strip(), file=sys.stderr)
    sys.exit(1)
with open(shot, "rb") as f:
    header = f.read(20)
if not header.startswith(b"P6\n1280 800"):
    print(f"bad screenshot header {header!r}", file=sys.stderr)
    sys.exit(1)
print("wayland preview ok")
