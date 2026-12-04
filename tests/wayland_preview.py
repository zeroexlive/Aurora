import os, subprocess, sys, time

# Requires a running wlroots-based compositor (layer-shell).
# Skips (77) when no Wayland display is available.
if not os.environ.get("WAYLAND_DISPLAY"):
    sys.exit(77)
preview = sys.argv[1]
probe = subprocess.run([preview, "--probe"], capture_output=True, text=True, timeout=10)
print(probe.stdout.strip())
if probe.returncode != 0:
    print(probe.stderr.strip(), file=sys.stderr)
    sys.exit(1)
proc = subprocess.Popen([preview], stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
time.sleep(2)
if proc.poll() is not None:
    print(proc.stderr.read().strip(), file=sys.stderr)
    sys.exit(1)
proc.terminate()
if proc.wait(timeout=5) != 0:
    print(proc.stderr.read().strip(), file=sys.stderr)
    sys.exit(1)
print("wayland preview ok")
