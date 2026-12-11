# Test runs (2026-12-11, Ubuntu 24.04, g++ 13.3, clang 18.1)

| Example | Skill / script | Result |
|---|---|---|
| `alloc_frame.cpp` | cpp-alloc-hunt `alloc_counter.hpp` | before: 10 allocs, 8184 bytes per frame; after reuse + reserve: 0 allocs |
| `bench_find.cpp` | cpp-microbench `minibench.hpp` + `compare.py` | linear find vs binary search: -62% at n=64, -99% at n=4096 (above noise); same build vs itself: -1..-3%, reported as noise |
| `uaf_bug.cpp` | cpp-sanitize-debug `sanitize.sh asan` | heap-use-after-free at line 9 (reference kept across push_back) |
| `uaf_bug.cpp` | `sanitize.sh ubsan` | signed integer overflow at line 11 |
| `uaf_bug.cpp` | `sanitize.sh valgrind` | Invalid read of size 4 |
| `race.cpp` | `sanitize.sh tsan` | data race at line 9 |
| `hot_loop.cpp` | cpp-profile-hotspots `profile.sh callgrind` | top self cost: std::find inside the O(n*m) loop (57%), then float formatting and malloc from per-entity strings |
| `hot_loop.cpp` | cpp-perf-review (blind run by a fresh Claude session) | found all planted issues: O(n*m) search + pass-by-value (measured 1370 us/frame), string churn (869 us/frame), virtual calls correctly rated low |
| `qt_worker.cpp` | qt-cpp-threading (blind run) | found all four planted bugs: QThread subclass slot/timer trap, widget touched from worker, wait() blocking GUI, leaked thread |
| crash program | cpp-crash-triage (blind run, gdb) | null member dereference confirmed from fault address 0x0 and registers |
| 4 TUs with `-ftime-trace` | cpp-build-time `time_trace_summary.py` | slowest TUs, heaviest headers (`<thread>`, `<string>`) and template instantiations listed |

Found during testing and fixed: a dangling `[&]` capture in the benchmark example
(now listed as a trap in cpp-microbench), scripts failing on mounts without exec
permission (skills now call them via `bash`), and missing clang sanitizer runtimes
(`sanitize.sh` now retries with g++).
