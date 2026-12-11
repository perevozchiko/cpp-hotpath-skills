---
name: cpp-frame-budget
description: Reviews a real-time C++ update/render loop (games, simulations, drone or robot control loops, audio) against a frame budget - per-frame allocations, unbounded work, spikes from loading, logging, sorting or GC-like cleanup, main-thread blocking and mobile thermal limits - and proposes fixes that make frame time stable. Use when the user mentions FPS drops, stutter, hitches, jank, frame time, 16.6 ms / 33 ms budgets, tick rate, or asks to review game loop or per-frame code.
license: MIT
metadata:
  author: perevozchiko
  version: "0.1"
---

# Frame budget review for real-time C++

Average frame time matters less than the worst frames. Players and control
loops feel spikes. The goal: predictable work per frame within budget, with
headroom (aim for ~70-80% of budget on target hardware; mobile devices
throttle under heat).

Budgets: 60 FPS = 16.6 ms, 30 FPS = 33.3 ms, 120 FPS = 8.3 ms. Fixed-rate
control loops: 1 / rate.

## Step 1. Get the frame-time picture

- Ask for or capture per-frame timings: Tracy/Optick/Superluminal zones,
  engine stats, or a simple scoped timer that logs frames over budget.
- Look at the distribution: median, 99th percentile, max, and how often
  frames exceed budget. A good median with bad p99 means spikes, not
  throughput, are the problem.
- Correlate spikes with events: level/scene load, first use of an asset,
  UI open, save, network message burst, garbage cleanup, every-N-frames
  timers.

## Step 2. Walk the loop with this checklist

**Unbounded or bursty work**
- Work proportional to the number of entities/events with no cap
  (spawning 1000 things in one frame, processing the whole message queue).
  Fix: time-slice (budget N items or N ms per frame), spread over frames,
  move to a worker job.
- Periodic tasks that all fire on the same frame (every 60 frames). Fix:
  stagger by entity id.
- First-use costs: shader/pipeline compilation, texture upload, file I/O,
  JSON parsing, lazy singletons. Fix: preload or warm up during loading.

**Per-frame waste**
- Heap allocations per frame (see `cpp-alloc-hunt`; target zero in steady
  state), string formatting, logging, `std::map` lookups by string keys.
- Full sorts every frame where data barely changes (insertion sort or
  incremental update), rebuilding spatial structures from scratch.
- Polling every object every frame where events or dirty flags would do.

**Main thread blocking**
- Synchronous file/network I/O, `future.get()`, `join()`, mutexes shared
  with background threads, waiting for GPU readbacks.
- Fix: double-buffer data, use lock-free single-producer queues or job
  systems, read results next frame.

**Cleanup spikes**
- Destroying large object graphs in one frame (deep `shared_ptr` chains,
  big containers). Fix: deferred destruction queue processed with a budget.

**Mobile specifics**
- Thermal throttling: sustained 100% CPU drops clocks after minutes; test
  10-15 minute sessions, not 30 seconds.
- Big.LITTLE scheduling: heavy threads may land on little cores; check thread
  affinity/priority APIs of the platform.
- Battery: busy-wait loops and unnecessary 60 FPS in static menus.

## Step 3. Report

```
Budget: 16.6 ms (60 FPS), target device: <...>
Observed: median 11.2 ms, p99 24.8 ms, 3.1% frames over budget  (measured | estimated)

Spikes
1. <what>, <when it happens>, <cost>  ->  <fix>, <expected effect>

Steady-state waste
1. ...
```

Prefer fixes that make the cost predictable (caps, time slicing,
preloading) over fixes that only lower the average. Mark which numbers are
measured and which are estimates.
