---
name: cpp-build-time
description: Measures and reduces C++ compile and link times - finds the most expensive headers, templates and translation units with clang -ftime-trace, then applies include hygiene, forward declarations, pimpl, precompiled headers, unity builds, extern templates, ccache and faster linkers. Use when the user complains about slow builds, long incremental rebuilds, heavy headers, CI build time, or asks to speed up compilation or linking of a C++ project.
license: MIT
metadata:
  author: perevozchiko
  version: "0.1"
---

# Faster C++ builds

Two different problems: **full build time** (CI, clean builds) and
**incremental rebuild time** (edit one header, rebuild half the project).
Ask which one hurts, then measure that one.

## Step 1. Measure

1. Baseline wall time of the build the user cares about, with the same
   parallelism (`cmake --build build -j N`, `ninja -j N`). Note cache state.
2. Per-TU cost:
   - Ninja: `ninja -C build -t compdb` + timings from `.ninja_log`
     (`ninjatracing` turns it into a Chrome trace).
   - Clang: add `-ftime-trace` (and optionally
     `-ftime-trace-granularity=50`) to compile flags. Each `.o` gets a
     `.json` next to it. Then run:
     ```
     python3 scripts/time_trace_summary.py build/
     ```
     It aggregates all traces and prints the most expensive headers (by
     total parse time across TUs), template instantiations and the slowest TUs.
   - GCC: `-ftime-report` per TU (less detailed).
3. Incremental cost of a header: count how many TUs include it
   (`ninja -t deps`, or grep the compile_commands with `-H` output) times its
   parse cost.

## Step 2. Fix in order of payoff

1. **Caching and tooling** (no code changes): `ccache`/`sccache`
   (`CMAKE_CXX_COMPILER_LAUNCHER=ccache`), Ninja instead of Make, a faster
   linker (`-fuse-ld=lld` or `mold` on Linux), split debug info
   (`-gsplit-dwarf`) for faster links, enough parallelism vs RAM.
2. **Heavy headers in widely included headers**: replace includes with
   forward declarations; move implementation-only includes into `.cpp`;
   split "everything" headers; use `<iosfwd>` instead of `<iostream>`;
   avoid including `<windows.h>`, `<regex>`, big JSON or math libraries in
   public headers.
3. **Pimpl / opaque types** for classes whose private members drag in heavy
   headers and change often.
4. **Templates**: `extern template class Foo<int>;` + one explicit
   instantiation TU for heavily reused instantiations; move non-dependent
   code out of templates; avoid deep recursive metaprogramming where
   `if constexpr` or fold expressions do the job.
5. **Precompiled headers** (`target_precompile_headers`) for stable,
   heavy third-party headers only. Never put frequently edited project headers
   in a PCH.
6. **Unity builds** (`CMAKE_UNITY_BUILD=ON`, batch size 8-16) for clean/CI
   builds; watch for name clashes in anonymous namespaces and `static`
   functions.
7. **Include-what-you-use** or clang-include-cleaner to remove unused
   includes at scale.

## Step 3. Verify and report

Rebuild with the same settings, compare wall time and the top-10 list from
`time_trace_summary.py`. Report before/after for the build type the user
cares about, and list changes that affect API/ABI (pimpl, moved
declarations) separately so they can be reviewed.
