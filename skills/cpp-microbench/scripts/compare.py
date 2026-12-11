#!/usr/bin/env python3
"""Compare two Google-Benchmark-style JSON files (also minibench --json output).

Usage: compare.py before.json after.json
Uses median aggregates when present, otherwise the median of raw iterations.
A change is reported as 'noise' if |change| < 2 * max(relative spread of either run).
"""
import json
import statistics
import sys

TO_NS = {"ns": 1.0, "us": 1e3, "ms": 1e6, "s": 1e9}


def load(path):
    with open(path) as f:
        data = json.load(f)
    raw, med, sd = {}, {}, {}
    for b in data.get("benchmarks", []):
        name = b.get("run_name") or b["name"]
        name = name.split("_median")[0].split("_mean")[0].split("_stddev")[0].split("_cv")[0]
        t = float(b.get("real_time", b.get("cpu_time", 0.0))) * TO_NS.get(b.get("time_unit", "ns"), 1.0)
        kind = b.get("aggregate_name") if b.get("run_type") == "aggregate" else None
        if kind == "median":
            med[name] = t
            if "stddev" in b:
                sd[name] = float(b["stddev"]) * TO_NS.get(b.get("time_unit", "ns"), 1.0)
        elif kind == "stddev":
            sd[name] = t
        elif kind is None:
            raw.setdefault(name, []).append(t)
    out = {}
    for name in set(raw) | set(med):
        if name in med:
            m = med[name]
            s = sd.get(name, statistics.stdev(raw[name]) if len(raw.get(name, [])) > 1 else 0.0)
        else:
            m = statistics.median(raw[name])
            s = statistics.stdev(raw[name]) if len(raw[name]) > 1 else 0.0
        out[name] = (m, s / m if m else 0.0)
    return out


def fmt(ns):
    for unit, k in (("s", 1e9), ("ms", 1e6), ("us", 1e3)):
        if ns >= k:
            return f"{ns / k:.2f} {unit}"
    return f"{ns:.2f} ns"


def main():
    if len(sys.argv) != 3:
        print(__doc__)
        return 2
    a, b = load(sys.argv[1]), load(sys.argv[2])
    names = [n for n in a if n in b]
    if not names:
        print("no common benchmark names")
        return 1
    w = max(len(n) for n in names)
    print(f"{'benchmark':<{w}}  {'before':>12}  {'after':>12}  {'change':>8}  verdict")
    for n in sorted(names):
        (ma, ra), (mb_, rb) = a[n], b[n]
        change = (mb_ - ma) / ma * 100 if ma else 0.0
        threshold = 2 * max(ra, rb) * 100
        if abs(change) < max(threshold, 1.0):
            verdict = "noise"
        else:
            verdict = "faster" if change < 0 else "SLOWER"
        print(f"{n:<{w}}  {fmt(ma):>12}  {fmt(mb_):>12}  {change:+7.1f}%  {verdict}")
    only = sorted(set(a) ^ set(b))
    if only:
        print("only in one file:", ", ".join(only))
    return 0


if __name__ == "__main__":
    sys.exit(main())
