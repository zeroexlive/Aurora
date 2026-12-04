#!/usr/bin/env python3
"""Repeatable Aurora benchmark in isolated Xvfb.

Default mode measures the aurora-native core process, with Xvfb and
the optional minimal test WM reported separately. --session adds a
private D-Bus session bus and the standalone Files, Settings and
Clipboard GUI apps for a full-session-stack breakdown; the minimal
test WM still stands in for Openbox, which is unavailable in some
environments, and that limitation is recorded in the report.
CPU percentages use one logical CPU as 100%.
"""

import argparse
import datetime
import json
import os
import pathlib
import platform
import re
import select
import shutil
import socket
import statistics
import subprocess
import sys
import tempfile
import threading
import time

PROFILES = ("lite", "balanced", "ultra")
WORKLOAD_COMMANDS = {
    "idle": (),
    "surfaces": (
        "launcher", "launcher", "toggle", "toggle",
        "mission", "mission",
        "notifications toggle", "notifications toggle",
    ),
    "wallpaper": (
        "wallpaper fit", "wallpaper stretch",
        "wallpaper center", "wallpaper fill",
    ),
    "status": ("status",),
    "window-churn": (),
    "files": (),
    "notifications": (),
}
WORKLOAD_COMMANDS["mixed"] = (
    WORKLOAD_COMMANDS["surfaces"] + WORKLOAD_COMMANDS["wallpaper"] +
    WORKLOAD_COMMANDS["status"])
WORKLOADS = tuple(WORKLOAD_COMMANDS)
SOURCE = pathlib.Path(__file__).resolve().parents[1]


def parse_resolution(value):
    match = re.fullmatch(r"([0-9]+)x([0-9]+)", value)
    if not match:
        raise argparse.ArgumentTypeError(
            f"resolution must look like 1280x800: {value!r}")
    width, height = (int(part) for part in match.groups())
    if not (320 <= width <= 7680 and 240 <= height <= 4320):
        raise argparse.ArgumentTypeError(
            f"resolution out of supported range: {value!r}")
    return width, height


def percentile(values, fraction):
    if not values:
        return None
    ordered = sorted(values)
    index = max(0, min(len(ordered) - 1,
                       int(round(fraction * (len(ordered) - 1)))))
    return ordered[index]


def summarize(values):
    clean = [value for value in values if value is not None]
    if not clean:
        return None
    return {
        "count": len(clean),
        "median": round(statistics.median(clean), 3),
        "min": round(min(clean), 3),
        "max": round(max(clean), 3),
    }


def parse_proc_stat(text):
    fields = text.rsplit(")", 1)[1].split()
    # fields[0] is state (field 3); utime/stime are fields 14/15.
    return int(fields[11]) + int(fields[12])


def parse_key_value_kib(text):
    values = {}
    for line in text.splitlines():
        if ":" not in line:
            continue
        key, value = line.split(":", 1)
        parts = value.split()
        if parts and parts[0].isdigit():
            values[key.strip()] = int(parts[0])
    return values


def process_sample(pid):
    proc = pathlib.Path("/proc") / str(pid)
    cpu_ticks = parse_proc_stat((proc / "stat").read_text())
    status = parse_key_value_kib((proc / "status").read_text())
    rss = status.get("VmRSS")
    pss = None
    uss = None
    try:
        smaps = parse_key_value_kib((proc / "smaps_rollup").read_text())
    except (FileNotFoundError, PermissionError):
        smaps = {}
    if smaps:
        rss = smaps.get("Rss", rss)
        pss = smaps.get("Pss")
        private = [smaps.get("Private_Clean"), smaps.get("Private_Dirty")]
        if all(value is not None for value in private):
            uss = sum(private)
    return {
        "cpu_ticks": cpu_ticks,
        "rss_kib": rss,
        "pss_kib": pss,
        "uss_kib": uss,
        "voluntary_context_switches":
            status.get("voluntary_ctxt_switches"),
        "involuntary_context_switches":
            status.get("nonvoluntary_ctxt_switches"),
    }


def interval_metrics(start, end, elapsed):
    ticks_per_second = os.sysconf("SC_CLK_TCK")
    result = {
        "cpu_percent_one_core": round(
            100.0 * (end["cpu_ticks"] - start["cpu_ticks"])
            / ticks_per_second / elapsed, 3),
        "rss_kib": end["rss_kib"],
        "pss_kib": end["pss_kib"],
        "uss_kib": end["uss_kib"],
    }
    for key in ("rss_kib", "pss_kib", "uss_kib"):
        result[key + "_delta"] = (
            None if start[key] is None or end[key] is None
            else end[key] - start[key])
    for key in ("voluntary_context_switches",
                "involuntary_context_switches"):
        result[key + "_per_second"] = (
            None if start[key] is None or end[key] is None
            else round((end[key] - start[key]) / elapsed, 3))
    return result


SESSION_APPS = ("aurora-files", "aurora-settings-app",
                "aurora-clipboard-gui")


def session_totals(process_metrics):
    """Sum interval metrics across session processes, excluding Xvfb."""
    totals = {}
    included = [name for name in process_metrics if name != "xvfb"]
    for key in ("cpu_percent_one_core", "rss_kib", "pss_kib", "uss_kib"):
        values = [process_metrics[name][key] for name in included]
        totals[key] = (None if any(value is None for value in values)
                       else round(sum(values), 3))
    totals["processes"] = sorted(included)
    return totals


def ipc_command(socket_path, command, timeout=2.0):
    started = time.monotonic()
    with socket.socket(socket.AF_UNIX, socket.SOCK_STREAM) as client:
        client.settimeout(timeout)
        client.connect(str(socket_path))
        client.sendall((command + "\n").encode())
        chunks = []
        while True:
            chunk = client.recv(4096)
            if not chunk:
                break
            chunks.append(chunk)
            if b"\n" in chunk:
                break
    reply = b"".join(chunks).decode(errors="replace").strip()
    return reply, (time.monotonic() - started) * 1000.0


def workload_commands(name, operations):
    sequence = WORKLOAD_COMMANDS[name]
    if not sequence or operations <= 0:
        return []
    return [sequence[index % len(sequence)]
            for index in range(operations)]


def latency_summary(samples):
    return {
        "samples": samples,
        "count": len(samples),
        "median": (round(statistics.median(samples), 3)
                   if samples else None),
        "p95": (round(percentile(samples, 0.95), 3)
                if samples else None),
        "max": max(samples) if samples else None,
    }


def create_files_fixture(root):
    fixture = root / "files-fixture"
    payload = bytes(range(256)) * 256  # 64 KiB
    for directory in range(10):
        path = fixture / f"dir-{directory:02d}"
        path.mkdir(parents=True)
        for index in range(10):
            (path / f"file-{index:02d}.bin").write_bytes(payload)
    (fixture / "link-to-first").symlink_to("dir-00/file-00.bin")
    return fixture


def run_workload(socket_path, name, operations, seconds,
                 client_binary=None, env=None, build=None, root=None,
                 profile="balanced"):
    """Run a workload spread across the sample window.

    IPC workloads measure synchronous command round trips, which
    include the shell work done before it replies. Window churn
    measures test-client process launch to its mapped-window banner,
    then terminates the client; shell CPU/memory are sampled by the
    caller around the whole window.
    """
    if name == "idle" or operations <= 0:
        time.sleep(seconds)
        return {"name": name, "operations": 0,
                "latency_ms": latency_summary([])}
    interval = seconds / operations
    if name == "notifications":
        if build is None:
            raise RuntimeError("notifications workload needs build dir")
        result = subprocess.run(
            [str(build / "test-notify-client"), "burst",
             str(operations), str(max(0, int(interval * 1000)))],
            env=env, text=True, capture_output=True,
            timeout=seconds + 10)
        if result.returncode != 0:
            raise RuntimeError(
                f"notification burst failed: {result.stderr.strip()}")
        samples = [float(line.split()[1])
                   for line in result.stdout.splitlines()
                   if line.startswith("LATENCY ")]
        if len(samples) != operations:
            raise RuntimeError(
                f"notification burst returned {len(samples)} samples")
        return {"name": name, "operations": operations,
                "latency_ms": latency_summary(samples)}
    samples = []
    for index in range(operations):
        started = time.monotonic()
        if name == "files":
            if build is None or root is None:
                raise RuntimeError("files workload needs build/root")
            destination = root / f"files-output-{profile}-{index}"
            result = subprocess.run(
                [str(build / "benchmark-fileops"),
                 str(root / "files-fixture"), str(destination)],
                env=env, text=True, capture_output=True, timeout=30)
            if result.returncode != 0:
                raise RuntimeError(
                    f"files copy failed: {result.stderr.strip()}")
        elif name == "window-churn":
            if client_binary is None:
                raise RuntimeError("window-churn needs nested-wm client")
            client = subprocess.Popen(
                [str(client_binary), "client",
                 f"Benchmark {index}", "AuroraBenchmark"],
                env=env, stdout=subprocess.PIPE,
                stderr=subprocess.DEVNULL, text=True)
            try:
                banner = read_line_with_timeout(
                    client.stdout, 5, "benchmark client")
                if not banner.startswith("CLIENT "):
                    raise RuntimeError(
                        f"unexpected client banner: {banner!r}")
            finally:
                stop_process(client)
        else:
            command = workload_commands(name, operations)[index]
            reply, _ = ipc_command(socket_path, command, timeout=5)
            if reply.startswith("ERR"):
                raise RuntimeError(
                    f"workload command {command!r} failed: {reply!r}")
        samples.append(round((time.monotonic() - started) * 1000.0, 3))
        remaining = interval - (time.monotonic() - started)
        if remaining > 0:
            time.sleep(remaining)
    return {"name": name, "operations": operations,
            "latency_ms": latency_summary(samples)}


def start_memory_sampler(pid, interval, started):
    samples = []
    stop = threading.Event()

    def sample():
        while not stop.is_set():
            try:
                current = process_sample(pid)
            except (FileNotFoundError, ProcessLookupError):
                break
            samples.append({
                "elapsed_seconds": round(time.monotonic() - started, 3),
                "rss_kib": current["rss_kib"],
                "pss_kib": current["pss_kib"],
                "uss_kib": current["uss_kib"],
            })
            stop.wait(interval)

    thread = threading.Thread(target=sample, daemon=True)
    thread.start()
    return stop, thread, samples


def memory_series_summary(samples):
    if not samples:
        return None
    return {
        "samples": len(samples),
        "peak_rss_kib": max(sample["rss_kib"] for sample in samples
                            if sample["rss_kib"] is not None),
        "peak_pss_kib": max(sample["pss_kib"] for sample in samples
                            if sample["pss_kib"] is not None),
        "final_rss_kib": samples[-1]["rss_kib"],
        "final_pss_kib": samples[-1]["pss_kib"],
    }


def wait_for_startup(socket_path, process, timeout=10.0):
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        if process.poll() is not None:
            raise RuntimeError(
                f"aurora-native exited during startup ({process.returncode})")
        try:
            reply, _ = ipc_command(
                socket_path, "ping",
                timeout=max(0.05, deadline - time.monotonic()))
        except (FileNotFoundError, ConnectionRefusedError):
            time.sleep(0.002)
            continue
        if reply == "OK pong":
            return
        raise RuntimeError(f"unexpected startup ping reply: {reply!r}")
    raise RuntimeError("aurora-native startup timed out")


def read_line_with_timeout(stream, timeout, description):
    ready, _, _ = select.select([stream], [], [], timeout)
    if not ready:
        raise RuntimeError(f"timed out waiting for {description}")
    line = stream.readline()
    if not line:
        raise RuntimeError(f"{description} exited before becoming ready")
    return line.strip()


def stop_process(process, timeout=3.0):
    if process is None or process.poll() is not None:
        return
    process.terminate()
    try:
        process.wait(timeout=timeout)
    except subprocess.TimeoutExpired:
        process.kill()
        process.wait(timeout=timeout)


def run_once(build, resolution, profiles, seconds, settle, ping_samples,
             use_wm, workload="idle", workload_operations=40,
             workload_seconds=None, memory_sample_seconds=0,
             session=False):
    width, height = resolution
    with tempfile.TemporaryDirectory(prefix="aurora-benchmark-") as temp:
        root = pathlib.Path(temp)
        env = dict(os.environ)
        for key in ("AURORA_IPC_RUNTIME", "AURORA_PROFILE",
                    "DBUS_SESSION_BUS_ADDRESS", "WAYLAND_DISPLAY",
                    "XDG_SESSION_DESKTOP", "XDG_CURRENT_DESKTOP"):
            env.pop(key, None)
        env.update({
            "HOME": str(root),
            "XDG_RUNTIME_DIR": str(root),
            "XDG_CONFIG_HOME": str(root / "config"),
            "XDG_CACHE_HOME": str(root / "cache"),
            "XDG_DATA_HOME": str(root / "data"),
            "AURORA_WALLPAPER": str(SOURCE / "assets" / "wallpaper.png"),
            "LANG": "C.UTF-8",
        })
        if session:
            env["PATH"] = os.pathsep.join(
                [str(build), str(SOURCE / "apps"),
                 env.get("PATH", "")])
            env["XDG_CURRENT_DESKTOP"] = "Aurora"
            env["XDG_SESSION_DESKTOP"] = "aurora"
        xvfb = None
        wm = None
        bus = None
        core = None
        session_apps = {}
        if workload == "files":
            create_files_fixture(root)
        stderr_path = root / "aurora-native.stderr"
        try:
            xvfb = subprocess.Popen(
                ["Xvfb", "-displayfd", "1", "-screen", "0",
                 f"{width}x{height}x24", "-nolisten", "tcp"],
                stdout=subprocess.PIPE, stderr=subprocess.DEVNULL,
                text=True)
            display = read_line_with_timeout(xvfb.stdout, 5, "Xvfb")
            env["DISPLAY"] = ":" + display

            if workload == "notifications" or session:
                bus = subprocess.Popen(
                    ["dbus-daemon", "--session", "--print-address=1",
                     "--nofork"],
                    stdout=subprocess.PIPE, stderr=subprocess.DEVNULL,
                    text=True)
                env["DBUS_SESSION_BUS_ADDRESS"] = \
                    read_line_with_timeout(bus.stdout, 5, "D-Bus daemon")
            if use_wm:
                wm = subprocess.Popen(
                    [str(build / "nested-wm"), "wm"], env=env,
                    stdout=subprocess.PIPE, stderr=subprocess.DEVNULL,
                    text=True)
                ready = read_line_with_timeout(wm.stdout, 5, "test WM")
                if ready != "WM READY":
                    raise RuntimeError(f"unexpected test WM banner: {ready!r}")

            with stderr_path.open("wb") as stderr:
                started = time.monotonic()
                core = subprocess.Popen(
                    [str(build / "aurora-native"), "--desktop"], env=env,
                    stdout=subprocess.DEVNULL, stderr=stderr)
                socket_path = root / "aurora-native" / "control.sock"
                wait_for_startup(socket_path, core)
                startup_ms = (time.monotonic() - started) * 1000.0
                status, _ = ipc_command(socket_path, "status")
                if session:
                    for name in SESSION_APPS:
                        session_apps[name] = subprocess.Popen(
                            [str(build / name)], env=env,
                            stdout=subprocess.DEVNULL,
                            stderr=subprocess.DEVNULL)
                    time.sleep(1.0)
                    for name, process in session_apps.items():
                        if process.poll() is not None:
                            raise RuntimeError(
                                f"session app {name} exited "
                                f"({process.returncode})")

                profile_results = []
                for profile in profiles:
                    reply, _ = ipc_command(socket_path, f"profile {profile}")
                    if reply != "OK profile changed":
                        raise RuntimeError(
                            f"profile {profile} failed: {reply!r}")
                    if settle:
                        time.sleep(settle)
                    processes = {"core": core, "xvfb": xvfb}
                    if wm is not None:
                        processes["test_wm"] = wm
                    if bus is not None:
                        processes["dbus_daemon"] = bus
                    processes.update(session_apps)
                    starts = {name: process_sample(process.pid)
                              for name, process in processes.items()}
                    sample_started = time.monotonic()
                    sampler = None
                    if memory_sample_seconds:
                        sampler = start_memory_sampler(
                            core.pid, memory_sample_seconds,
                            sample_started)
                    active_seconds = (workload_seconds
                                      if workload_seconds is not None
                                      else seconds)
                    workload_result = run_workload(
                        socket_path, workload, workload_operations,
                        active_seconds,
                        client_binary=(build / "nested-wm"
                                       if workload == "window-churn"
                                       else None),
                        env=env, build=build, root=root,
                        profile=profile)
                    remaining = seconds - (
                        time.monotonic() - sample_started)
                    if remaining > 0:
                        time.sleep(remaining)
                    elapsed = time.monotonic() - sample_started
                    memory_series = []
                    if sampler is not None:
                        sampler[0].set()
                        sampler[1].join(timeout=2)
                        memory_series = sampler[2]
                    ends = {name: process_sample(process.pid)
                            for name, process in processes.items()}

                    ping_ms = []
                    for _ in range(ping_samples):
                        reply, latency = ipc_command(socket_path, "ping")
                        if reply != "OK pong":
                            raise RuntimeError(
                                f"ping failed during benchmark: {reply!r}")
                        ping_ms.append(round(latency, 3))

                    process_metrics = {
                        name: interval_metrics(
                            starts[name], ends[name], elapsed)
                        for name in processes
                    }
                    profile_results.append({
                        "profile": profile,
                        "sample_seconds": round(elapsed, 3),
                        "processes": process_metrics,
                        "session_total_excluding_xvfb":
                            session_totals(process_metrics),
                        "workload": workload_result,
                        "memory_series": memory_series,
                        "memory_series_summary":
                            memory_series_summary(memory_series),
                        "ipc_ping_ms": latency_summary(ping_ms),
                    })

                reply, _ = ipc_command(socket_path, "quit")
                if reply != "OK stopping":
                    raise RuntimeError(f"quit failed: {reply!r}")
                core.wait(timeout=5)
                if core.returncode != 0:
                    raise RuntimeError(
                        f"aurora-native exited with {core.returncode}")
                core = None

            return {
                "resolution": f"{width}x{height}",
                "startup_ms": round(startup_ms, 3),
                "status": status,
                "profiles": profile_results,
            }
        except Exception:
            if stderr_path.exists():
                tail = stderr_path.read_text(errors="replace")[-2000:].strip()
                if tail:
                    print(f"aurora-native stderr:\n{tail}", file=sys.stderr)
            raise
        finally:
            for process in session_apps.values():
                stop_process(process)
            stop_process(core)
            stop_process(wm)
            stop_process(bus)
            stop_process(xvfb)


def aggregate(runs):
    summary = {}
    resolutions = sorted({run["resolution"] for run in runs})
    for resolution in resolutions:
        matching = [run for run in runs if run["resolution"] == resolution]
        entry = {
            "startup_ms": summarize(
                [run["startup_ms"] for run in matching]),
            "profiles": {},
        }
        profile_names = []
        for run in matching:
            for profile in run["profiles"]:
                if profile["profile"] not in profile_names:
                    profile_names.append(profile["profile"])
        for profile_name in profile_names:
            profiles = [profile for run in matching
                        for profile in run["profiles"]
                        if profile["profile"] == profile_name]
            processes = {}
            process_names = sorted({
                name for profile in profiles
                for name in profile["processes"]})
            for process_name in process_names:
                metrics = [profile["processes"][process_name]
                           for profile in profiles]
                processes[process_name] = {
                    key: summarize([metric[key] for metric in metrics])
                    for key in (
                        "cpu_percent_one_core", "rss_kib", "pss_kib",
                        "uss_kib", "rss_kib_delta", "pss_kib_delta",
                        "uss_kib_delta",
                        "voluntary_context_switches_per_second",
                        "involuntary_context_switches_per_second")
                }
            ping_samples = [sample for profile in profiles
                            for sample in profile["ipc_ping_ms"]["samples"]]
            workload_samples = [
                sample for profile in profiles
                for sample in profile.get("workload", {})
                .get("latency_ms", {}).get("samples", [])]
            entry["profiles"][profile_name] = {
                "processes": processes,
                "session_total_excluding_xvfb": {
                    key: summarize([
                        (profile.get(
                            "session_total_excluding_xvfb") or {})
                        .get(key) for profile in profiles])
                    for key in ("cpu_percent_one_core", "rss_kib",
                                "pss_kib", "uss_kib")
                },
                "workload": {
                    "name": profiles[0].get("workload", {}).get(
                        "name", "idle"),
                    "operations": summarize([
                        profile.get("workload", {}).get("operations")
                        for profile in profiles]),
                    "latency_ms": {
                        key: value for key, value in
                        latency_summary(workload_samples).items()
                        if key != "samples"},
                },
                "memory_series_summary": {
                    key: summarize([
                        (profile.get("memory_series_summary") or {})
                        .get(key) for profile in profiles])
                    for key in ("samples", "peak_rss_kib",
                                "peak_pss_kib", "final_rss_kib",
                                "final_pss_kib")
                },
                "ipc_ping_ms": {
                    "count": len(ping_samples),
                    "median": (round(statistics.median(ping_samples), 3)
                               if ping_samples else None),
                    "p95": (round(percentile(ping_samples, 0.95), 3)
                            if ping_samples else None),
                    "max": max(ping_samples) if ping_samples else None,
                },
            }
        summary[resolution] = entry
    return summary


def cpu_model():
    try:
        for line in pathlib.Path("/proc/cpuinfo").read_text().splitlines():
            if line.startswith("model name"):
                return line.split(":", 1)[1].strip()
    except OSError:
        pass
    return platform.processor() or None


def memory_total_kib():
    try:
        values = parse_key_value_kib(
            pathlib.Path("/proc/meminfo").read_text())
        return values.get("MemTotal")
    except OSError:
        return None


def cmake_cache(build):
    wanted = {
        "CMAKE_BUILD_TYPE", "CMAKE_C_COMPILER", "AURORA_USE_CUI",
        "AURORA_USE_WAYLAND", "AURORA_USE_JPEG",
    }
    result = {}
    try:
        lines = (build / "CMakeCache.txt").read_text().splitlines()
    except OSError:
        return result
    for line in lines:
        if "=" not in line or line.startswith("//"):
            continue
        key, value = line.split("=", 1)
        key = key.split(":", 1)[0]
        if key in wanted:
            result[key] = value
    return result


def git_metadata():
    def run(*args):
        try:
            return subprocess.check_output(
                ["git", "-C", str(SOURCE), *args], text=True,
                stderr=subprocess.DEVNULL).strip()
        except (OSError, subprocess.CalledProcessError):
            return None
    commit = run("rev-parse", "HEAD")
    status = run("status", "--porcelain")
    return {
        "commit": commit,
        "dirty": None if status is None else bool(status),
    }


def environment_metadata(build, use_wm, session=False):
    return {
        "generated_at": datetime.datetime.now(
            datetime.timezone.utc).isoformat(),
        "host": {
            "system": platform.system(),
            "kernel": platform.release(),
            "machine": platform.machine(),
            "cpu_model": cpu_model(),
            "logical_cpus": os.cpu_count(),
            "memory_total_kib": memory_total_kib(),
            "python": platform.python_version(),
        },
        "build": {
            "directory_name": build.name,
            "aurora_native_bytes": (build / "aurora-native").stat().st_size,
            "aurora_ctl_bytes": (build / "aurora-ctl").stat().st_size,
            "cmake_cache": cmake_cache(build),
            "git": git_metadata(),
        },
        "scope": {
            "core_only": not session,
            "display_server": "Xvfb",
            "window_manager": "aurora-test-wm" if use_wm else None,
            "full_session": session,
            "session_processes": (
                ["aurora-native", "aurora-test-wm", "dbus-daemon"]
                + list(SESSION_APPS) if session else []),
        },
    }


def parse_args(argv):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("build_dir", type=pathlib.Path)
    parser.add_argument("seconds_positional", nargs="?", type=float,
                        help="legacy positional sample seconds")
    parser.add_argument("--seconds", type=float,
                        help="idle sample seconds per profile")
    parser.add_argument("--runs", type=int, default=3,
                        help="fresh process runs per resolution (default: 3)")
    parser.add_argument("--resolution", action="append",
                        type=parse_resolution, dest="resolutions",
                        help="WIDTHxHEIGHT; repeatable (default: 1280x800)")
    parser.add_argument("--profile", action="append", choices=PROFILES,
                        dest="profiles",
                        help="profile to measure; repeatable (default: all)")
    parser.add_argument("--settle-seconds", type=float, default=0.5)
    parser.add_argument("--ping-samples", type=int, default=50)
    parser.add_argument("--workload", choices=WORKLOADS, default="idle",
                        help="workload during each sample (default: idle)")
    parser.add_argument("--workload-operations", type=int, default=40,
                        help="operations spread across each sample")
    parser.add_argument("--workload-seconds", type=float,
                        help="active workload seconds within the sample; "
                             "the remainder is idle soak")
    parser.add_argument("--memory-sample-seconds", type=float, default=0,
                        help="record core memory time series at this "
                             "interval (0 disables)")
    parser.add_argument("--wm", choices=("none", "nested"), default="none",
                        help="run the minimal EWMH test WM")
    parser.add_argument("--session", action="store_true",
                        help="full-session stack: private D-Bus bus plus "
                             "Files, Settings and Clipboard GUI apps "
                             "(requires --wm nested)")
    parser.add_argument("--output", type=pathlib.Path,
                        help="also write JSON to this path")
    args = parser.parse_args(argv)
    if args.seconds is not None and args.seconds_positional is not None:
        parser.error("give sample seconds once, not both positional and --seconds")
    args.seconds = (args.seconds if args.seconds is not None else
                    args.seconds_positional if args.seconds_positional is not None
                    else 10.0)
    args.resolutions = args.resolutions or [(1280, 800)]
    args.profiles = args.profiles or list(PROFILES)
    if not 1 <= args.runs <= 20:
        parser.error("--runs must be between 1 and 20")
    if not 0.1 <= args.seconds <= 120:
        parser.error("sample seconds must be between 0.1 and 120")
    if not 0 <= args.settle_seconds <= 10:
        parser.error("--settle-seconds must be between 0 and 10")
    if not 0 <= args.ping_samples <= 1000:
        parser.error("--ping-samples must be between 0 and 1000")
    if not 1 <= args.workload_operations <= 1000:
        parser.error("--workload-operations must be between 1 and 1000")
    if args.workload == "window-churn" and args.wm != "nested":
        parser.error("window-churn workload requires --wm nested")
    if args.session and args.wm != "nested":
        parser.error("--session requires --wm nested")
    if args.workload_seconds is not None and not \
            0.1 <= args.workload_seconds <= args.seconds:
        parser.error("--workload-seconds must be within sample seconds")
    if args.memory_sample_seconds and not \
            0.1 <= args.memory_sample_seconds <= 60:
        parser.error("--memory-sample-seconds must be 0 or 0.1..60")
    return args


def main(argv=None):
    args = parse_args(sys.argv[1:] if argv is None else argv)
    build = args.build_dir.resolve()
    for name in ("aurora-native", "aurora-ctl"):
        if not (build / name).is_file():
            raise SystemExit(f"missing benchmark binary: {build / name}")
    if (args.wm == "nested" or args.workload == "window-churn") and \
            not (build / "nested-wm").is_file():
        raise SystemExit(f"missing test WM: {build / 'nested-wm'}")
    if not shutil.which("Xvfb"):
        raise SystemExit("Xvfb is required")
    if args.workload == "files" and \
            not (build / "benchmark-fileops").is_file():
        raise SystemExit(f"missing benchmark helper: {build / 'benchmark-fileops'}")
    if args.workload == "notifications":
        if not (build / "test-notify-client").is_file():
            raise SystemExit(
                f"missing notify client: {build / 'test-notify-client'}")
    if args.workload == "notifications" or args.session:
        if not shutil.which("dbus-daemon"):
            raise SystemExit("dbus-daemon is required")
    if args.session:
        for name in SESSION_APPS:
            if not (build / name).is_file():
                raise SystemExit(f"missing session app: {build / name}")

    runs = []
    for resolution in args.resolutions:
        for _ in range(args.runs):
            runs.append(run_once(
                build, resolution, args.profiles, args.seconds,
                args.settle_seconds, args.ping_samples,
                args.wm == "nested", args.workload,
                args.workload_operations, args.workload_seconds,
                args.memory_sample_seconds, args.session))

    report = {
        "schema_version": 4,
        "environment": environment_metadata(
            build, args.wm == "nested", args.session),
        "methodology": {
            "runs_per_resolution": args.runs,
            "resolutions": [f"{w}x{h}" for w, h in args.resolutions],
            "profiles": args.profiles,
            "idle_sample_seconds_per_profile": args.seconds,
            "sample_seconds_per_profile": args.seconds,
            "workload": args.workload,
            "workload_operations_per_profile": (
                0 if args.workload == "idle"
                else args.workload_operations),
            "workload_seconds_per_profile": (
                args.workload_seconds
                if args.workload_seconds is not None else args.seconds),
            "memory_sample_seconds": args.memory_sample_seconds,
            "workload_definition": (
                "operations spread evenly across the sample; IPC "
                "latency is the synchronous command round trip; "
                "window-churn latency is test-client launch to "
                "mapped-window banner, then client termination; "
                "files copies a 100-file/6.4MiB fixture tree through "
                "production fileops per operation; notifications "
                "sends Notify calls on a private session bus"),
            "settle_seconds_after_profile_change": args.settle_seconds,
            "startup_definition":
                "process launch to first successful direct IPC ping",
            "cpu_definition":
                "utime+stime delta; 100% is one logical CPU",
            "memory_definition":
                "end-of-sample /proc smaps_rollup RSS/PSS/USS when available",
            "context_switch_definition":
                "voluntary/involuntary context-switch delta per second; "
                "a wakeup proxy, not an exact wakeup count",
            "ipc_ping_definition":
                "direct Unix-socket connect/send/reply round trip after "
                "the idle sample",
            "isolation":
                "fresh temporary HOME, XDG config/cache/data/runtime, "
                "no inherited session D-Bus address",
            "session_definition": (
                "shell --desktop plus minimal EWMH test WM, private "
                "dbus-daemon session bus, and Files/Settings/"
                "Clipboard GUI apps; per-process breakdown plus "
                "session total excluding Xvfb"
                if args.session else None),
        },
        "limitations": [
            "Xvfb software display; not physical GPU or monitor timing",
            ("full-session stack with test-WM stand-in; not a "
             "display-manager login, Openbox, NetworkManager, audio "
             "services or a compositor" if args.session else
             "core process only; not a full login session"),
            "minimal test WM is not Openbox or another production WM",
            "shared-host CPU noise can affect startup and ping latency",
        ],
        "summary": aggregate(runs),
        "runs": runs,
    }
    text = json.dumps(report, indent=2) + "\n"
    if args.output:
        args.output.parent.mkdir(parents=True, exist_ok=True)
        args.output.write_text(text)
    sys.stdout.write(text)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
