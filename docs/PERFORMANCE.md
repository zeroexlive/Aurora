# Aurora performance measurement

Aurora 0.25 starts with a repeatable core benchmark before making
hardware or optimization claims. The harness is `tests/benchmark.py`;
its calculation helpers are covered by the `benchmark-harness` CTest.

## Scope

The benchmark starts `aurora-native --desktop` in isolated Xvfb with a
fresh temporary HOME and XDG config/cache/data/runtime directories. It
does not inherit a session D-Bus address. With `--wm nested`, the
minimal EWMH test WM from `tests/nested_wm.c` is started first.

This is a **core-process** measurement. It is not a full login session,
does not include Openbox or another production WM, user applications,
NetworkManager, audio services, a compositor, or physical GPU/display
timing. Xvfb and test-WM memory/CPU are reported separately in the JSON
so they are not silently attributed to Aurora.

## Metrics

- **Startup:** process launch to the first successful direct IPC ping.
  The IPC socket is created before platform initialization, so this
  includes display/surface/wallpaper/launcher initialization needed
  before the event loop answers.
- **Idle CPU:** `utime + stime` delta over the sample. 100% means one
  logical CPU, not the whole machine.
- **Memory:** end-of-sample RSS, PSS and USS from
  `/proc/<pid>/smaps_rollup` when available. PSS is the preferred
  comparison number because shared library pages are apportioned.
- **Context switches:** voluntary and involuntary deltas per second.
  This is a wakeup proxy, not an exact wakeup count.
- **IPC ping:** direct Unix-socket connect/send/reply round trips after
  the sample, summarized as median/p95/max. It excludes
  `aurora-ctl` process startup.
- **Workload:** `--workload idle|surfaces|wallpaper|status|mixed|window-churn|files|notifications`
  spreads `--workload-operations` operations across the sample.
  IPC workload latency is the synchronous command round trip, including
  shell work done before replying. `mixed` cycles launcher, controls,
  Mission Control, notifications, wallpaper modes and status.
  `window-churn` launches and terminates minimal test clients; its
  latency is client launch to mapped-window banner, while shell
  CPU/memory are sampled around the whole window. `files` copies a
  100-file, 6.4 MiB fixture tree through production `fileops` per
  operation. `notifications` sends synchronous Notify calls on a
  private session bus. `--workload-seconds` limits active work within
  a longer sample for soak tests, and `--memory-sample-seconds`
  records a core RSS/PSS/USS time series.
- **Environment:** kernel, architecture, CPU model, logical CPUs,
  total RAM, binary sizes, selected CMake cache values, and the Git
  commit/dirty state are recorded in every JSON report.

Each run is a fresh Xvfb/WM/core process set. Reports retain raw runs
and summarize startup and per-profile metrics with count/median/min/max.
Use medians for comparisons; do not compare a single run.

## Commands

Xlib baseline:

```sh
python3 tests/benchmark.py build-x11 \
  --runs 3 \
  --resolution 1280x800 --resolution 1920x1080 \
  --seconds 5 --settle-seconds 0.5 --ping-samples 50 \
  --wm nested \
  --output docs/benchmark-0.25-xlib.json
```

CUI baseline:

```sh
python3 tests/benchmark.py build-cui \
  --runs 3 \
  --resolution 1280x800 --resolution 1920x1080 \
  --seconds 5 --settle-seconds 0.5 --ping-samples 50 \
  --wm nested \
  --output docs/benchmark-0.25-cui.json
```

Workload example:

```sh
python3 tests/benchmark.py build-x11 \
  --runs 3 --resolution 1920x1080 --profile balanced \
  --seconds 10 --settle-seconds 0.5 --ping-samples 50 \
  --wm nested --workload mixed --workload-operations 80 \
  --output docs/benchmark-0.25-mixed-xlib.json
```

The legacy form `tests/benchmark.py BUILD_DIR [SECONDS]` still works,
but new reports should use explicit runs/resolutions and `--output`.

## Budgets

The proposed core RSS budgets from the engineering handoff remain:

| Profile | Core RSS budget | Idle CPU target |
| --- | ---: | ---: |
| Lite | 60 MiB | below 1% of one logical CPU |
| Balanced | 100 MiB | below 2% of one logical CPU |
| Ultra | 160 MiB | below 3% of one logical CPU |

These are budgets, not measurements. A separate full-session budget
still needs measurement on a real session with a production WM and
services.

## 2026-12-04 baseline

Environment: Ubuntu VM, Linux 7.0.0-44-generic, x86_64, AMD EPYC
9D25 host CPU with 4 logical CPUs exposed, about 7.7 GiB RAM,
MinSizeRel builds, Xvfb, minimal EWMH test WM, 3 fresh runs per
resolution, 5-second idle sample per profile.

Median results (Balanced profile for memory/ping; idle CPU was the
same median in Lite, Balanced and Ultra):

| Renderer | Resolution | Startup median (range) | Core RSS / PSS / USS | Idle CPU | IPC ping median / p95 |
| --- | --- | ---: | ---: | ---: | ---: |
| Xlib | 1280x800 | 262.6 ms (251.2–273.2) | 14,736 / 12,121 / 11,172 KiB | 0.0% | 0.030 / 0.063 ms |
| Xlib | 1920x1080 | 330.2 ms (287.3–423.0) | 14,776 / 12,247 / 11,272 KiB | 0.0% | 0.031 / 0.067 ms |
| CUI | 1280x800 | 291.9 ms (279.0–340.3) | 23,084 / 20,472 / 19,476 KiB | 0.0% | 0.031 / 0.065 ms |
| CUI | 1920x1080 | 340.8 ms (319.5–369.8) | 23,632 / 20,931 / 19,864 KiB | 0.0% | 0.034 / 0.089 ms |

Interpretation:

- Both renderers are far below the proposed core RSS budgets in this
  idle Xvfb scope.
- CUI used about 8.4–8.5 MiB more PSS than Xlib. Its median startup
  was 11–29 ms higher, but run ranges overlap and the shared host is
  noisy, so startup should not be treated as a precise renderer delta.
- `0.0%` idle CPU means no whole scheduler tick was recorded during
  each five-second sample; it does not mean literally zero work.
  Voluntary context switches were 1.0–1.8 per second, consistent with
  the shell's one-second idle poll plus periodic widget sampling.
- Binary sizes in this baseline were 163,344 bytes for Xlib
  `aurora-native` and 530,280 bytes for CUI `aurora-native`.

Raw reports:

- `docs/benchmark-0.25-xlib.json`
- `docs/benchmark-0.25-cui.json`

The historical `docs/benchmark-xvfb.json` is a five-second, core-only,
no-WM sample from an earlier build. It is not directly comparable to
this baseline because the current shell has more subsystems, the test
WM is present, startup/memory definitions are broader, and the host is
different.

## 2026-12-04 long-idle and workload results

Balanced profile, 1920x1080, Xvfb, minimal EWMH test WM. Long idle is
one 60-second run per renderer. Mixed and window-churn are medians of
three 10-second runs. Mixed performs 80 operations per run (8/second);
window churn launches/terminates 40 test clients per run (4/second).

| Workload | Renderer | Core CPU | Core RSS / PSS | PSS delta | Operation latency median / p95 |
| --- | --- | ---: | ---: | ---: | ---: |
| Long idle 60s | Xlib | 0.017% | 14,964 / 12,089 KiB | +3 KiB | — |
| Long idle 60s | CUI | 0.017% | 23,544 / 20,639 KiB | -299 KiB | — |
| Mixed | Xlib | 15.7% | 20,640 / 17,775 KiB | +5,675 KiB | 1.37 / 72.95 ms |
| Mixed | CUI | 19.8% | 37,708 / 34,852 KiB | +14,530 KiB | 3.11 / 80.94 ms |
| Window churn | Xlib | 0.30% | 14,956 / 12,223 KiB | -12 KiB | 4.12 / 9.95 ms |
| Window churn | CUI | 4.30% | 23,668 / 20,965 KiB | -4 KiB | 4.08 / 5.90 ms |

Interpretation:

- Long idle is stable: one scheduler tick in 60 seconds for both
  renderers and no meaningful memory growth.
- Mixed workload CPU and p95 latency are dominated by repeated
  wallpaper-mode rendering at 1920x1080. End-of-sample memory is
  higher than idle, especially CUI (+14.2 MiB PSS delta median),
  consistent with retained allocator/surface buffers after repeated
  renders; this needs a longer soak to distinguish retained cache
  from a leak.
- Window churn shows a renderer difference in shell CPU: CUI redraws
  on client-list changes cost about 4.3% of one core at four
  clients/second, versus 0.3% for Xlib. Client launch latency itself
  is similar.
- These are synthetic Xvfb workloads, not user-session traces.

Raw reports:

- `docs/benchmark-0.25-long-idle-xlib.json`
- `docs/benchmark-0.25-long-idle-cui.json`
- `docs/benchmark-0.25-mixed-xlib.json`
- `docs/benchmark-0.25-mixed-cui.json`
- `docs/benchmark-0.25-window-churn-xlib.json`
- `docs/benchmark-0.25-window-churn-cui.json`

## 2026-12-04 soak, Files and notification results

Balanced profile, 1920x1080, Xvfb, minimal EWMH test WM.

Soak is one run per renderer: 10 seconds of mixed workload
(80 operations), then 60 seconds idle, with core memory sampled every
5 seconds. Files is the median of three 10-second runs, 20 fixture
copies per run. Notifications is one 30-second run, 20 synchronous
Notify calls.

| Workload | Renderer | Core CPU | Core PSS | Operation latency median / p95 |
| --- | --- | ---: | ---: | ---: |
| Soak final | Xlib | 2.24% over 70s | 17,807 KiB | 1.31 / 68.05 ms |
| Soak final | CUI | 2.87% over 70s | 34,934 KiB | 3.53 / 74.66 ms |
| Files copy | Xlib | 0.10% shell | 12,261 KiB | 12.38 / 21.42 ms |
| Files copy | CUI | 0.0% shell | 20,916 KiB | 7.58 / 14.93 ms |
| Notifications | Xlib | 0.10% | 12,570 KiB | 503 / 989 ms |
| Notifications | CUI | 0.13% | 21,276 KiB | 503 / 988 ms |

Interpretation:

- Soak memory rises during the first 5 seconds of mixed work, then
  stays flat for the remaining 65 seconds in both renderers
  (Xlib 17,882 to 17,810 KiB PSS; CUI 34,979 to 34,945 KiB). That is
  retained allocator/surface buffers, not a continuing leak in this
  window. It does not prove hour-scale stability.
- Files copy latency includes helper process startup plus copying
  100 files / 6.4 MiB through production `fileops`. Xlib/CUI shell
  builds share that code; the latency difference is host noise, not
  a renderer effect. Shell CPU/memory stay at idle levels.
- Notification latency was dominated by the shell's 1-second poll:
  D-Bus was pumped in `platform_tick`, so a synchronous Notify waited
  uniformly for the next tick (median about 0.5s, p95 about 1s).
  CPU and memory cost were negligible. This was fixed the same day
  by exposing GLib main-context sources to the shell poll loop
  (`core/glib_loop.c`); see below.

Raw reports:

- `docs/benchmark-0.25-soak-xlib.json`
- `docs/benchmark-0.25-soak-cui.json`
- `docs/benchmark-0.25-files-xlib.json`
- `docs/benchmark-0.25-files-cui.json`
- `docs/benchmark-0.25-notifications-xlib.json`
- `docs/benchmark-0.25-notifications-cui.json`

### Notification latency after GLib poll integration

Three runs per renderer, 20 Notify calls over 2 seconds each:

| Renderer | Core CPU | Core PSS | Notify latency median / p95 |
| --- | ---: | ---: | ---: |
| Xlib | 0.50% | 12,469 KiB | 0.95 / 1.43 ms |
| CUI | 0.50% | 21,143 KiB | 1.00 / 1.35 ms |

Raw reports: `docs/benchmark-0.25-notifications-fixed-xlib.json` and
`docs/benchmark-0.25-notifications-fixed-cui.json`. SNI tray traffic
shares the same GLib context and wakeup path.

## Remaining 0.25 measurement work

- Hour-scale soak and Files GUI interaction/thumbnail workloads.
- Frame/input latency on a real display; Xvfb cannot establish this.
- Full-session breakdown with Openbox and real services.
- ARM64/ARMv7 measurements on real targets or clearly labelled
  emulation. No ARM result is claimed by this baseline.
