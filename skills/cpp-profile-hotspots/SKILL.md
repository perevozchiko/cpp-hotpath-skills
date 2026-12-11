---
name: cpp-profile-hotspots
description: Profiles a C++ program to find where time actually goes, using perf, valgrind/callgrind, Instruments, simpleperf (Android) or Tracy, then turns the profile into a ranked list of hotspots with next steps. Use when the user asks to profile C++ code, find a bottleneck, explain a slow run, read perf or callgrind output, or before any optimization work without measurements.
license: MIT
metadata:
  author: perevozchiko
  version: "0.1"
---

# Profile C++ hotspots

Never optimize from intuition when a profile is one command away.

## Step 1. Build a profilable binary

Profile an optimized build with symbols and frame pointers. Debug builds
give misleading profiles.

- GCC/Clang: `-O2 -g -fno-omit-frame-pointer` (add `-mno-omit-leaf-frame-pointer`
  on x86-64 Clang for better leaf stacks).
- CMake: `-DCMAKE_BUILD_TYPE=RelWithDebInfo -DCMAKE_CXX_FLAGS="-fno-omit-frame-pointer"`.
- MSVC: Release with `/Zi` and `/DEBUG` linker flag, then use VTune,
  Superluminal or the Visual Studio profiler.
- Keep LTO/PGO settings the same as production when the user cares about
  production numbers.

## Step 2. Make the workload representative and repeatable

- Use the same input every run; fix random seeds; run long enough
  (at least ~2-5 s of the interesting phase).
- If startup dominates but is not the question, profile only the phase that
  matters (perf: `--delay`, callgrind: `--toggle-collect=func` or
  `CALLGRIND_START_INSTRUMENTATION` macros).

## Step 3. Pick the tool

| Situation | Tool |
|---|---|
| Linux, perf available | `bash scripts/profile.sh perf ./app args` |
| Linux, no perf (containers, CI) | `bash scripts/profile.sh callgrind ./app args` |
| macOS / iOS | Instruments Time Profiler (`xcrun xctrace record --template 'Time Profiler' --launch -- ./app`) |
| Android NDK | `simpleperf record` via `app_profiler.py`, then `report_html.py` |
| Game/real-time loop, per-frame view | Tracy or Optick zones around systems |
| Windows | VTune, Superluminal, WPA/ETW |

`scripts/profile.sh` builds nothing; it runs the binary under the chosen
profiler and prints the top functions by self and inclusive cost.

Callgrind counts instructions, not time. It is deterministic and good for
before/after comparisons, but blind to cache misses and I/O waits unless you
add `--cache-sim=yes`. Say this when you use it.

## Step 4. Read the profile correctly

1. Look at **inclusive** cost first to find the subsystem, then **self** cost
   to find the code that burns cycles.
2. Separate "hot because slow" from "hot because called a lot": check call
   counts (callgrind gives them; perf needs `-g` and the caller graph).
3. Look for allocator symbols (`malloc`, `operator new`, `_int_malloc`,
   `free`), `memcpy`/`memmove`, string functions, locking
   (`pthread_mutex_lock`, `futex`), and exception machinery
   (`__cxa_throw`, `_Unwind_*`) in the top 20. Each points to a different
   skill: `cpp-alloc-hunt`, `cpp-perf-review`, `cpp-concurrency-review`.
4. Flat profiles (no function above ~5%) usually mean cache misses or
   dispatch overhead spread everywhere: suggest `perf stat -e
   cache-misses,cycles,instructions` and `cpp-data-layout`.
5. Time in the kernel or waiting (`perf` shows `[k]`, low CPU usage) means
   I/O or contention, not computation.

## Step 5. Report

```
Workload: <command, input, duration, build flags>
Tool: <tool and mode>

Top hotspots
1. <function>  self 31% / incl 44%  (<calls> calls)  -> <likely cause>
2. ...

Next step: <one concrete action and the skill or tool to use>
```

Keep the list to the items that sum to most of the time. Quote numbers
exactly as the tool printed them.
