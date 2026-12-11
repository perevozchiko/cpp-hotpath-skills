---
name: cpp-alloc-hunt
description: Finds and removes hidden heap allocations in C++ hot paths (per-frame, per-request, per-item), measures allocation counts before and after, and applies fixes such as reserve, reuse, small-buffer types, arenas and pools. Use when a profile shows malloc/new/free high, when the user asks to reduce allocations, GC-like stutter, memory churn or fragmentation, or wants zero allocations per frame or per message.
license: MIT
metadata:
  author: perevozchiko
  version: "0.1"
---

# Hunt down heap allocations

Allocation cost is rarely the `malloc` itself; it is lock contention in the
allocator, cache pollution, fragmentation on long-running processes and
mobile devices, and unpredictable spikes. The target is usually "zero
allocations in steady state" for the hot loop.

## Step 1. Count, do not guess

Pick the cheapest method that works:

1. **In-process counter** (any platform, no tools): include
   `assets/alloc_counter.hpp` in exactly one translation unit of a test or
   benchmark binary. It replaces global `operator new/delete` and lets you
   write:
   ```cpp
   allocc::Scope s;            // starts counting
   run_one_frame();
   std::printf("allocs: %zu, bytes: %zu\n", s.allocs(), s.bytes());
   ```
   Put the scope around one steady-state iteration (not the first, which
   warms caches and grows containers).
2. **heaptrack** (Linux): `heaptrack ./app` then `heaptrack_print` sorted by
   "most calls to allocation functions". Best for finding call sites.
3. **valgrind massif / dhat**: `valgrind --tool=dhat ./app` shows allocation
   sites with counts and lifetimes (short-lived = good reuse candidates).
4. **Instruments Allocations** (macOS/iOS), **Android Studio memory
   profiler / heapprofd** (Android), **VS Diagnostic Tools** (Windows).

Record the baseline: allocations per iteration and bytes per iteration.

## Step 2. Map each allocation site to its pattern

| Pattern | Typical source | Fix |
|---|---|---|
| Container rebuilt each iteration | local `std::vector`/`std::string` in loop | hoist out, `clear()` keeps capacity |
| Growth reallocations | `push_back` without `reserve` | `reserve(expected)` or keep a member buffer |
| Temporary strings | `+` chains, `std::to_string`, `substr`, `ostringstream` | `std::string_view`, `append` into a reused buffer, `std::to_chars`, `fmt::format_to` into a buffer |
| Node containers | `std::map`, `std::list`, `std::unordered_map` inserts | sorted `std::vector`, flat map, `reserve` on unordered, or a pool allocator |
| Type erasure | `std::function` with big captures, `std::any` | template parameter, function_ref, or capture by pointer |
| Shared ownership churn | `make_shared` per message/entity | pass references; reuse objects; intrusive or index handles |
| Polymorphic objects per item | `make_unique<Derived>` per event | `std::variant` in a vector, or per-type arrays |
| Exceptions | `throw` on hot path (allocates the exception) | error codes / `expected` |

## Step 3. Apply the smallest fix that reaches the target

Prefer, in order: reuse and `reserve` -> value types and `string_view` ->
small-buffer containers (`boost::container::small_vector`, `absl::InlinedVector`,
LLVM `SmallVector`) -> arena/monotonic allocation
(`std::pmr::monotonic_buffer_resource` reset per frame/request) -> object pools.

Arena per frame pattern:

```cpp
std::array<std::byte, 64 * 1024> frame_mem;
std::pmr::monotonic_buffer_resource arena(frame_mem.data(), frame_mem.size(),
                                          std::pmr::null_memory_resource());
std::pmr::vector<Hit> hits(&arena);   // all frame-temporary data
// ... at frame end: hits goes out of scope, arena.release()
```
Use `null_memory_resource()` as upstream only when you want overflow to throw
loudly in testing; in production use the default upstream.

Watch for lifetime bugs: pointers into an arena must not outlive the reset;
`clear()`-and-reuse keeps old capacity forever (call `shrink_to_fit` on rare
large spikes).

## Step 4. Re-measure and report

Report per site: before/after allocations per iteration, bytes, and any time
change from `cpp-microbench` or the profiler. Example:

```
Steady-state frame: 1,240 allocs / 96 KB  ->  3 allocs / 0.4 KB
Remaining 3: logger (only when a warning fires) - left as is.
```

Do not claim time savings without a measurement; fewer allocations almost
always help on mobile, but say "expected", not "measured", until timed.
