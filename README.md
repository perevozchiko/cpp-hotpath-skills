# HotPath: free C++ skills for Claude Code

Two [Agent Skills](https://agentskills.io/specification) that stop Claude Code
from guessing about C++ performance and memory bugs:

| Skill | What it does |
|---|---|
| `cpp-microbench` | Writes microbenchmarks that do not lie (dead-code elimination, warm-up, dangling captures) and compares before/after runs against noise. Ships a single-header harness (`minibench.hpp`) and `compare.py`, which also reads Google Benchmark JSON. |
| `cpp-sanitize-debug` | Turns "random crash in release" into a stack trace: picks ASan, UBSan, TSan, MSan or valgrind from the symptom, builds and runs with `sanitize.sh`, reads the report back to the root cause. |

## Install

```
git clone https://github.com/perevozchiko/cpp-hotpath-skills
mkdir -p ~/.claude/skills
cp -r cpp-hotpath-skills/skills/* ~/.claude/skills/
```
Restart Claude Code. Then ask, for example:
"benchmark linear search against binary search for 64 and 4096 elements", or
"this crashes randomly in release, run the sanitizers on examples/uaf_bug.cpp".

## Try it on the examples

```
g++ -std=c++17 -O2 examples/bench_find.cpp -o a && g++ -std=c++17 -O2 -DVARIANT_B examples/bench_find.cpp -o b
./a --json > before.json && ./b --json > after.json
python3 skills/cpp-microbench/scripts/compare.py before.json after.json

bash skills/cpp-sanitize-debug/scripts/sanitize.sh asan examples/uaf_bug.cpp
bash skills/cpp-sanitize-debug/scripts/sanitize.sh tsan examples/race.cpp
```

## The full pack

HotPath has 9 more skills: performance review of hot paths, profiling (perf,
callgrind, Instruments, simpleperf, Tracy), allocation hunting, data layout,
frame budgets for games and control loops, concurrency review, crash triage,
build-time reduction and Qt threading. Coming soon.

## License

MIT for the two skills in this repository.
