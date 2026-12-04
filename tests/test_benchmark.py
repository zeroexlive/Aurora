#!/usr/bin/env python3
"""Fast unit tests for benchmark calculations; no X server needed."""

import importlib.util
import pathlib

path = pathlib.Path(__file__).with_name("benchmark.py")
spec = importlib.util.spec_from_file_location("aurora_benchmark", path)
benchmark = importlib.util.module_from_spec(spec)
spec.loader.exec_module(benchmark)

assert benchmark.parse_resolution("1920x1080") == (1920, 1080)
assert benchmark.percentile([1, 2, 3, 4], 0.95) == 4
assert benchmark.summarize([3, 1, 2]) == {
    "count": 3, "median": 2, "min": 1, "max": 3}
assert benchmark.parse_proc_stat(
    "123 (aurora native) S 1 2 3 4 5 6 7 8 9 10 11 12") == 23
values = benchmark.parse_key_value_kib(
    "Rss: 100 kB\nPss: 80 kB\nPrivate_Clean: 10 kB\n")
assert values == {"Rss": 100, "Pss": 80, "Private_Clean": 10}

start = {
    "cpu_ticks": 100, "rss_kib": 1000, "pss_kib": 900,
    "uss_kib": 800, "voluntary_context_switches": 10,
    "involuntary_context_switches": 2,
}
end = {
    "cpu_ticks": 150, "rss_kib": 1100, "pss_kib": 950,
    "uss_kib": 850, "voluntary_context_switches": 30,
    "involuntary_context_switches": 4,
}
metrics = benchmark.interval_metrics(start, end, 2.0)
assert metrics["rss_kib_delta"] == 100
assert metrics["voluntary_context_switches_per_second"] == 10

assert benchmark.workload_commands("idle", 10) == []
assert benchmark.workload_commands("wallpaper", 5) == [
    "wallpaper fit", "wallpaper stretch", "wallpaper center",
    "wallpaper fill", "wallpaper fit"]
assert len(benchmark.workload_commands("mixed", 13)) == 13
assert benchmark.latency_summary([1.0, 2.0, 3.0])["p95"] == 3.0

series = benchmark.memory_series_summary([
    {"rss_kib": 100, "pss_kib": 90},
    {"rss_kib": 130, "pss_kib": 120},
    {"rss_kib": 110, "pss_kib": 100}])
assert series["peak_pss_kib"] == 120
assert series["final_pss_kib"] == 100

runs = [{
    "resolution": "1280x800",
    "startup_ms": 50,
    "profiles": [{
        "profile": "lite",
        "processes": {"core": metrics},
        "workload": {"name": "mixed", "operations": 13,
                     "latency_ms": {"samples": [2.0, 4.0]}},
        "ipc_ping_ms": {"samples": [1.0, 2.0, 3.0]},
    }],
}]
summary = benchmark.aggregate(runs)
assert summary["1280x800"]["startup_ms"]["median"] == 50
assert summary["1280x800"]["profiles"]["lite"]["ipc_ping_ms"]["p95"] == 3.0
workload = summary["1280x800"]["profiles"]["lite"]["workload"]
assert workload["name"] == "mixed"
assert workload["operations"]["median"] == 13
assert workload["latency_ms"]["median"] == 3.0

totals = benchmark.session_totals({
    "core": {"cpu_percent_one_core": 0.5, "rss_kib": 100,
             "pss_kib": 90, "uss_kib": 80},
    "xvfb": {"cpu_percent_one_core": 9.0, "rss_kib": 999,
             "pss_kib": 999, "uss_kib": 999},
    "aurora-files": {"cpu_percent_one_core": 0.25, "rss_kib": 50,
                     "pss_kib": 40, "uss_kib": 30},
})
assert totals["cpu_percent_one_core"] == 0.75
assert totals["pss_kib"] == 130
assert totals["processes"] == ["aurora-files", "core"]

print("benchmark harness tests passed")
