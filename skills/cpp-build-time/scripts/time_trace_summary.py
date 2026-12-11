#!/usr/bin/env python3
"""Aggregate clang -ftime-trace JSON files.

Usage: time_trace_summary.py <build_dir_or_json_files...> [--top N]
Prints: slowest translation units, headers with the highest total parse time
(summed over all TUs), and the most expensive template instantiations.
"""
import json
import os
import sys
from collections import defaultdict


def find_traces(paths):
    for p in paths:
        if os.path.isfile(p) and p.endswith(".json"):
            yield p
        elif os.path.isdir(p):
            for root, _, files in os.walk(p):
                for f in files:
                    if f.endswith(".json") and not f.startswith("compile_commands"):
                        yield os.path.join(root, f)


def main(argv):
    top = 15
    if "--top" in argv:
        i = argv.index("--top")
        top = int(argv[i + 1])
        argv = argv[:i] + argv[i + 2:]
    if not argv:
        print(__doc__)
        return 2
    tu_time = {}
    headers = defaultdict(lambda: [0.0, 0])
    templates = defaultdict(lambda: [0.0, 0])
    n = 0
    for path in find_traces(argv):
        try:
            with open(path) as f:
                data = json.load(f)
        except (OSError, ValueError):
            continue
        events = data.get("traceEvents") if isinstance(data, dict) else None
        if not events:
            continue
        total = 0.0
        found = False
        for e in events:
            name, dur = e.get("name"), e.get("dur", 0) / 1000.0
            detail = (e.get("args") or {}).get("detail", "")
            if name == "Total ExecuteCompiler":
                total, found = dur, True
            elif name == "Source" and detail:
                headers[detail][0] += dur
                headers[detail][1] += 1
            elif name in ("InstantiateClass", "InstantiateFunction") and detail:
                templates[detail][0] += dur
                templates[detail][1] += 1
        if found:
            tu_time[path[:-5]] = total
            n += 1
    if not n:
        print("no clang -ftime-trace files found")
        return 1
    print(f"{n} translation units, total compile time {sum(tu_time.values()) / 1000:.1f} s\n")
    print("Slowest translation units (ms):")
    for tu, t in sorted(tu_time.items(), key=lambda x: -x[1])[:top]:
        print(f"  {t:10.1f}  {tu}")
    print("\nHeaders by total parse time across TUs (ms, times included):")
    for h, (t, c) in sorted(headers.items(), key=lambda x: -x[1][0])[:top]:
        print(f"  {t:10.1f}  x{c:<4} {h}")
    print("\nTemplate instantiations by total time (ms, count):")
    for name, (t, c) in sorted(templates.items(), key=lambda x: -x[1][0])[:top]:
        print(f"  {t:10.1f}  x{c:<4} {name[:110]}")
    print("\nNote: nested events overlap, so header and template times can exceed TU totals.")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
