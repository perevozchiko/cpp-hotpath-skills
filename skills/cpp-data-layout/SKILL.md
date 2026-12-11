---
name: cpp-data-layout
description: Improves cache behavior of C++ data structures - struct padding and field order, hot/cold splitting, array-of-structs to struct-of-arrays, replacing pointer-chasing containers with contiguous storage and index handles, and avoiding false sharing. Use when a profile is flat or dominated by cache misses, when iterating many small objects is slow, when the user asks about data-oriented design, SoA/AoS, struct size, alignment or memory layout.
license: MIT
metadata:
  author: perevozchiko
  version: "0.1"
---

# Cache-friendly data layout

On modern CPUs a main-memory miss costs about as much as a hundred simple
instructions. When a loop touches many objects, the layout decides the speed.

## Step 1. Confirm memory is the problem

- `perf stat -e cycles,instructions,cache-misses,L1-dcache-load-misses ./app`:
  IPC (instructions/cycles) well below ~1 on a compute loop, or a high miss
  rate, points to layout. On machines without perf, use
  `valgrind --tool=cachegrind` (simulated, but good for before/after).
- Find the loop: which containers does it iterate, and which fields does it
  actually read and write per element?

## Step 2. Measure the struct

- Print sizes and offsets: `static_assert(sizeof(T) == N)` in a test, or
  `pahole -C T ./binary` (from dwarves), or Clang
  `-Xclang -fdump-record-layouts`, or compile with `-Wpadded` for one TU.
- Compute bytes **used per iteration** vs bytes **loaded per iteration**
  (whole cache lines of 64 bytes). A loop reading 8 bytes out of a 96-byte
  struct wastes ~90% of bandwidth.

## Step 3. Apply the fix that matches the access pattern

1. **Reorder fields** largest-alignment first to remove padding. Free win,
   no API change. Keep `bool`s and small enums together.
2. **Hot/cold split**: move rarely used fields (names, debug info, config)
   into a separate struct referenced by index or pointer.
3. **AoS -> SoA** when loops read few fields of many elements:
   ```cpp
   // before: std::vector<Particle> with pos, vel, color, name, ...
   struct Particles {            // after: one array per hot field
     std::vector<float> x, y, z, vx, vy, vz;
     std::vector<Color> color;  // touched by render only
   };
   ```
   This also makes the update loop trivially vectorizable. Keep AoS when code
   mostly accesses whole objects one at a time.
4. **Kill pointer chasing**: `std::vector<std::unique_ptr<T>>`, `std::list`,
   `std::map`, trees of heap nodes iterated every frame -> contiguous
   `std::vector<T>` plus stable integer handles (index + generation) instead
   of pointers. Use `std::variant` or per-type arrays instead of a vector of
   base-class pointers.
5. **Sort for locality**: sort entities by the key the loop branches on
   (type, material, state) to make branches predictable and data sequential.
6. **False sharing**: per-thread counters or queues written by different
   threads on the same cache line -> `alignas(std::hardware_destructive_interference_size)`
   (or `alignas(64)`; 128 on Apple M-series/some ARM).

## Step 4. Check you did not break things

- Handles must detect stale use (generation counter).
- Pointers/references into a `std::vector` are invalidated on growth; say so
  wherever you replace node containers.
- Binary formats, network structs and ABI-visible types must not be
  reordered: check for `memcpy`, serialization, `#pragma pack`, and public
  headers before touching field order.

## Step 5. Report

Show the struct before/after with sizes (`sizeof`, bytes touched per element),
the expected effect, and the measured change from `cpp-microbench` or
`perf stat`. Mark anything not measured as expected.
