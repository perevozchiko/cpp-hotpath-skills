# HotPath: C++ performance skills for Claude Code

Eleven free [Agent Skills](https://agentskills.io/specification) that make
Claude Code work like a senior C++ performance engineer: measure first, find
the real hotspot, fix it, prove it with numbers.

| Skill | What it does |
|---|---|
| `cpp-perf-review` | Reviews hot code or a diff and ranks real performance problems by impact, with fixes and how to verify them |
| `cpp-profile-hotspots` | Runs perf, callgrind, Instruments, simpleperf or Tracy and turns the profile into a ranked hotspot list (`scripts/profile.sh`) |
| `cpp-microbench` | Writes benchmarks that do not lie and compares before/after against noise (`assets/minibench.hpp`, `scripts/compare.py`) |
| `cpp-alloc-hunt` | Counts and removes hidden heap allocations per frame or per request (`assets/alloc_counter.hpp`) |
| `cpp-data-layout` | Padding, hot/cold split, AoS to SoA, contiguous storage with handles, false sharing |
| `cpp-frame-budget` | Reviews game, simulation or control loops for spikes and over-budget frames, including mobile thermal limits |
| `cpp-concurrency-review` | Races, deadlocks, memory orders, lock contention, verified with ThreadSanitizer |
| `cpp-sanitize-debug` | ASan, UBSan, TSan, MSan, valgrind: from "random crash" to root cause (`scripts/sanitize.sh`) |
| `cpp-crash-triage` | Symbolicates stack traces, reads core dumps and minidumps, groups crash reports |
| `cpp-build-time` | Finds the headers and templates that slow the build and fixes them (`scripts/time_trace_summary.py`) |
| `qt-cpp-threading` | QObject thread affinity, QThread patterns, GUI-thread freezes in Qt C++ |

## Install

All projects:
```
git clone https://github.com/perevozchiko/cpp-hotpath-skills
mkdir -p ~/.claude/skills
cp -r cpp-hotpath-skills/skills/* ~/.claude/skills/
```
One project (shared with your team through git):
```
mkdir -p .claude/skills && cp -r cpp-hotpath-skills/skills/* .claude/skills/
```
Restart Claude Code. Skills load when your request matches their description,
for example "profile this", "why is this loop slow", "we get random crashes in
release", "the build takes 20 minutes". The repository also has
`.claude-plugin/plugin.json` for use as a Claude Code plugin.

## Requirements

Linux or macOS for the scripts (bash, python3). Each skill names the tools it
uses (perf, valgrind, clang, gdb/lldb, Qt) and falls back to other tools or to
review-only mode when one is missing.

## Try it on the examples

`examples/` holds small programs with planted bugs and performance problems;
`examples/RESULTS.md` lists what each skill and script found on them.

```
g++ -std=c++17 -O2 examples/bench_find.cpp -o a && g++ -std=c++17 -O2 -DVARIANT_B examples/bench_find.cpp -o b
./a --json > before.json && ./b --json > after.json
python3 skills/cpp-microbench/scripts/compare.py before.json after.json

bash skills/cpp-sanitize-debug/scripts/sanitize.sh asan examples/uaf_bug.cpp
bash skills/cpp-sanitize-debug/scripts/sanitize.sh tsan examples/race.cpp
g++ -std=c++17 -O2 -g examples/hot_loop.cpp -o hot && bash skills/cpp-profile-hotspots/scripts/profile.sh callgrind ./hot
```

## License

MIT, see [LICENSE](LICENSE).
