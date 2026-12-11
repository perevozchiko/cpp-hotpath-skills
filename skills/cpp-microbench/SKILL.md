---
name: cpp-microbench
description: Writes and runs trustworthy C++ microbenchmarks (Google Benchmark or a bundled header-only harness), avoids dead-code elimination and warm-up traps, and compares before/after runs with noise taken into account. Use when the user wants to benchmark a C++ function, compare two implementations, prove an optimization helped, or check a performance regression.
license: MIT
metadata:
  author: perevozchiko
  version: "0.1"
---

# C++ microbenchmarks you can trust

A benchmark answers one question: "is B faster than A for this input, by how
much, and is the difference bigger than the noise?" Anything else is a guess.

## Step 1. Choose the harness

- Project already uses Google Benchmark, nanobench or Catch2 BENCHMARK: use it.
- Otherwise use the bundled `assets/minibench.hpp` (single header, C++17,
  no dependencies). It prints Google-Benchmark-compatible JSON so
  `scripts/compare.py` works with both.

## Step 2. Write the benchmark correctly

- Benchmark the real function with realistic sizes. Use 2-4 sizes that span
  the production range (for example 16, 1k, 100k elements), because cache
  effects change the winner.
- Build inputs **outside** the timed region. If the function mutates its
  input, restore it outside timing or time a batch on a fresh copy and say so.
- Keep results alive: pass them to `DoNotOptimize` (Google Benchmark:
  `benchmark::DoNotOptimize`, minibench: `mb::do_not_optimize`). Call
  `ClobberMemory`/`mb::clobber()` when the effect is only a memory write.
- Do not let the compiler see constant inputs: read sizes from runtime values
  or pass through `DoNotOptimize` first.
- Compile with the production flags (at least `-O2`, same `-march`), never
  a debug build. Note the compiler and version.

Minimal minibench example:

```cpp
#include "minibench.hpp"
#include <algorithm>
#include <vector>

int main(int argc, char** argv) {
  mb::Runner r(argc, argv);
  for (std::size_t n : {1000u, 100000u}) {
    std::vector<int> base(n);
    for (std::size_t i = 0; i < n; ++i) base[i] = int((i * 2654435761u) % 1000003);
    r.add("sort/" + std::to_string(n), [base](mb::State& s) {  // by value: runs later
      std::vector<int> v;
      while (s.keep_running()) {
        s.pause(); v = base; s.resume();
        std::sort(v.begin(), v.end());
        mb::do_not_optimize(v.data());
      }
    });
  }
  return r.run();
}
```

## Step 3. Run it so the numbers mean something

- Quiet machine: no other heavy processes; laptops on power; if possible pin
  the CPU (`taskset -c 2 ./bench`) and set the governor to `performance`.
- Run each variant at least 5 repetitions
  (`--benchmark_repetitions=10 --benchmark_report_aggregates_only=true` or
  minibench `--reps=10`) and compare **medians**, not means.
- Save results to files: `./bench --json > before.json`, apply the change,
  rebuild, `./bench --json > after.json`.

## Step 4. Compare

```
python3 scripts/compare.py before.json after.json
```

It prints per-benchmark median times, the change in percent, and marks a
change as `noise` when it is smaller than 2x the larger relative spread of the
two runs. Report changes marked `noise` as "no measurable difference".

## Step 5. Report

State: machine/CPU if known, compiler and flags, sizes, median before/after,
change in %, and whether it is above noise. If the speedup only shows at one
size, say so. Remind the user that a microbenchmark win must still show up in
the real workload (profile again with `cpp-profile-hotspots`).

## Common traps to check in existing benchmarks

- Result unused, so the whole loop was optimized away (suspiciously ~0 ns).
- Allocation or input generation inside the timed loop dominating the time.
- Same tiny input every iteration: everything sits in L1 and branch
  predictors memorize it; production data does not.
- Comparing runs from different builds, machines or power states.
- Benchmark lambdas registered in a loop that capture loop locals by
  reference (`[&]`): they run later, after the locals are destroyed, and
  measure garbage. Capture inputs by value or keep them alive outside the loop.
