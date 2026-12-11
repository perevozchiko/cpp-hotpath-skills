---
name: cpp-perf-review
description: Reviews C++ code or a diff for real performance problems on hot paths (needless copies, hidden allocations, bad container choice, virtual/indirect calls in tight loops, O(n^2) patterns, lock and I/O on hot paths) and ranks findings by expected impact with evidence. Use when the user asks to review C++ for performance, speed up a function, check a PR for perf regressions, or asks "why is this slow".
license: MIT
metadata:
  author: perevozchiko
  version: "0.1"
---

# C++ performance review

Goal: find the few changes that actually move the needle, not a list of
micro-nits. A good review names 1-5 findings, each with why it costs time,
how much it probably costs, and the smallest fix.

## Step 1. Find out what is hot before judging

Ask or infer, in this order:
1. Is there a profile, benchmark or trace? If yes, review only the functions in
   its top entries and their callees. Say so.
2. If not, look for structural hot-path signals: code called per frame, per
   packet, per item, per pixel, inside `for`/`while` over large ranges,
   callbacks, comparators, hash functions, serializers, render/update loops.
3. Code that runs once (startup, config parsing, error paths) gets at most one
   finding, and only if it is egregious (seconds, not microseconds).

If nothing is clearly hot and there is no profile, say that the review is
speculative and recommend the `cpp-profile-hotspots` skill first.

Estimate n (element counts, calls per second or per frame) from the callers
and tests. Whether a pattern matters depends on n, so state the n you assumed.

If the code builds, a 5-minute benchmark with `cpp-microbench` turns
"Likely" into "Measured". Do that for the top finding before guessing.

## Step 2. Walk the checklist on hot code only

Order is roughly by how often each item matters in practice.

**Algorithmic**
- Nested loops over the same or related containers (O(n^2)), `find`/`count`
  on a vector inside a loop, repeated `erase` from the front/middle of a vector,
  re-sorting already sorted data, recomputing invariants each iteration.
- Linear lookup where a sorted vector + `lower_bound` or a hash map fits.

**Allocations** (see `cpp-alloc-hunt` for a full hunt)
- Containers created inside loops, or built and returned on every call or
  every frame, instead of reused (`clear()` keeps capacity).
- `push_back` without `reserve` when the size is known or bounded.
- `std::string` built with `+` chains, `std::to_string`, `ostringstream` on hot
  paths; `std::function` holding large captures; `shared_ptr` creation per item.
- `std::map`/`std::set`/`std::list`/`std::unordered_map` with node allocation
  per insert where a flat or pre-sized structure fits.

**Copies**
- Pass-by-value of non-trivial types that are only read; range-for by value
  (`for (auto x : vec)` with non-trivial `x`); returning a member container by
  value from a getter called in a loop; lambda captures by value of big objects.
- `std::move` on a `const` object (silent copy); `return std::move(local);`
  (blocks NRVO; plain `return local;` already moves); missing `noexcept` on move constructors of
  types stored in `std::vector` (vector copies on growth instead of moving).

**Indirection and dispatch**
- Virtual calls, `std::function` calls, or function pointers per element in a
  tight loop over many small objects; `dynamic_cast` in loops.
- Pointer chasing: vectors of `unique_ptr`/`shared_ptr` iterated every frame
  (cache misses dominate). See `cpp-data-layout`.

**Synchronization and I/O**
- Mutex lock per element instead of per batch; atomics hammered by many threads
  on one cache line; logging, `std::endl`, `printf` or file I/O in hot loops.

**Compiler-hostile code**
- Aliasing that blocks vectorization (writing through `T*` while reading
  another `T*` of the same type, `char*` writes), exceptions used for control
  flow, out-of-line tiny functions across TUs without LTO, `-O0`/debug builds
  being measured.

## Step 3. Estimate impact honestly

For each finding give a confidence label and an impact level
(high: likely more than ~5% of the hot path or frame budget; medium: ~1-5%;
low: below ~1%). Confidence labels:
- **Measured**: you have numbers (profile/benchmark).
- **Likely**: the pattern is on a clearly hot path with a known large cost
  (allocation per item, O(n^2) with n in thousands, cache miss per element).
- **Possible**: small or uncertain; mention only if cheap to fix.

Rules of thumb you may quote as estimates, never as facts about this code:
heap allocation ~20-100 ns, uncontended mutex lock/unlock ~15-25 ns,
L1 hit ~1 ns, main-memory miss ~60-100 ns, virtual call ~1-3 ns when
predicted but blocks inlining and vectorization.

## Step 4. Report

Use this shape:

```
Hot path: <function/loop and why it is hot>

1. [Likely, high] <one-line problem>  (file:line)
   Why: <mechanism, one or two sentences>
   Fix: <smallest code change, shown as a short diff or snippet>
   Verify: <how to measure it: benchmark name, profiler counter, or test>

Assumed n: <element counts / call rates you assumed>
Not looked at: <areas skipped>
Next measurement: <the single most useful one>
```

If there was no profile, say "speculative review" on the first line. Do not rewrite whole functions unless asked. Keep behavior
identical; call out any fix that changes semantics (ordering, iterator
validity, exception guarantees, thread safety).

## Do not

- Do not report style issues (`auto`, naming, `emplace_back` vs `push_back`
  with no measurable difference) as performance findings.
- Do not recommend `inline`, `register`, manual loop unrolling or
  `likely/unlikely` without a profile showing the spot is hot.
- Do not claim a speedup number you did not measure.
