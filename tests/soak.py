#!/usr/bin/env python3
"""Long-running soak: shell under Xvfb + test WM, mixed IPC ops,
memory sampled periodically. Usage: soak.py build_dir [seconds]"""
import json, os, subprocess, sys, tempfile, time
from pathlib import Path

build = Path(sys.argv[1]).resolve()
seconds = int(sys.argv[2]) if len(sys.argv) > 2 else 600
root = Path(tempfile.mkdtemp(prefix="aurora-soak-"))
env = dict(os.environ, HOME=str(root), XDG_CONFIG_HOME=str(root / "config"),
           XDG_RUNTIME_DIR=str(root / "runtime"))
(root / "runtime").mkdir(mode=0o700)
xvfb = subprocess.Popen(["Xvfb", "-displayfd", "1", "-screen", "0",
                         "1920x1080x24", "-nolisten", "tcp"],
                        stdout=subprocess.PIPE, text=True)
env["DISPLAY"] = ":" + xvfb.stdout.readline().strip()
wm = subprocess.Popen([str(build / "nested-wm"), "wm"], env=env)
shell = subprocess.Popen([str(build / "aurora-native"), "--desktop"], env=env)
ops = ["launcher", "launcher", "toggle", "toggle", "mission", "mission",
       "focus-next", "status", "notifications toggle",
       "notifications toggle"]
samples = []
start = time.time()
try:
    time.sleep(3)
    i = 0
    while time.time() - start < seconds:
        if shell.poll() is not None:
            raise SystemExit(f"shell exited rc={shell.returncode}")
        op = ops[i % len(ops)].split()
        subprocess.run([str(build / "aurora-ctl")] + op, env=env,
                       capture_output=True, timeout=10)
        i += 1
        if i % 10 == 0:
            pss = rss = 0
            for line in Path(f"/proc/{shell.pid}/smaps_rollup").read_text().splitlines():
                if line.startswith("Pss:"): pss = int(line.split()[1])
                if line.startswith("Rss:"): rss = int(line.split()[1])
            samples.append({"t": round(time.time() - start), "pss_kib": pss,
                            "rss_kib": rss})
            print(samples[-1], flush=True)
        time.sleep(1)
finally:
    shell.terminate(); wm.terminate(); xvfb.terminate()
report = {"seconds": seconds, "operations": i, "samples": samples,
          "pss_first_kib": samples[0]["pss_kib"] if samples else None,
          "pss_last_kib": samples[-1]["pss_kib"] if samples else None,
          "pss_max_kib": max(s["pss_kib"] for s in samples) if samples else None}
out = Path("docs/benchmark-0.90-soak-xlib.json")
out.write_text(json.dumps(report, indent=2) + "\n")
print(json.dumps(report))
