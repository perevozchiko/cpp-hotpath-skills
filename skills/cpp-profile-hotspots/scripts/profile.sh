#!/usr/bin/env bash
# Usage: profile.sh <perf|callgrind> <binary> [args...]
# Runs the binary under a profiler and prints the top functions.
set -euo pipefail
if [ $# -lt 2 ]; then
  echo "usage: $0 <perf|callgrind> <binary> [args...]" >&2; exit 2
fi
mode=$1; shift
out=$(mktemp -d "${TMPDIR:-/tmp}/cpp-profile.XXXXXX")
case "$mode" in
  perf)
    command -v perf >/dev/null || { echo "perf not found; try: $0 callgrind ..." >&2; exit 3; }
    perf record -F 999 -g -o "$out/perf.data" -- "$@" >/dev/null
    echo "== self cost =="
    perf report -i "$out/perf.data" --no-children --sort symbol --stdio 2>/dev/null | grep -v '^#' | grep '%' | head -25
    echo "== inclusive cost =="
    perf report -i "$out/perf.data" --children --sort symbol --stdio 2>/dev/null | grep -v '^#' | grep '%' | head -25
    ;;
  callgrind)
    command -v valgrind >/dev/null || { echo "valgrind not found" >&2; exit 3; }
    valgrind --tool=callgrind --callgrind-out-file="$out/cg.out" "$@" >/dev/null 2>"$out/vg.log" || { cat "$out/vg.log" >&2; exit 4; }
    echo "== self cost (instructions) =="
    callgrind_annotate "$out/cg.out" 2>/dev/null | sed -n '/file:function/,$p' | head -25
    echo "== inclusive cost (instructions) =="
    callgrind_annotate --inclusive=yes "$out/cg.out" 2>/dev/null | sed -n '/file:function/,$p' | head -25
    ;;
  *) echo "unknown mode: $mode" >&2; exit 2;;
esac
echo "raw data kept in $out"
