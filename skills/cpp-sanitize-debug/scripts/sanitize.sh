#!/usr/bin/env bash
# Usage: sanitize.sh <asan|ubsan|tsan|msan|valgrind> file.cpp [more.cpp ...] [-- program args]
# Builds the given sources with the chosen checker and runs the program once.
set -uo pipefail
if [ $# -lt 2 ]; then
  echo "usage: $0 <asan|ubsan|tsan|msan|valgrind> file.cpp [more.cpp ...] [-- args]" >&2; exit 2
fi
mode=$1; shift
srcs=(); args=()
while [ $# -gt 0 ]; do
  if [ "$1" = "--" ]; then shift; args=("$@"); break; fi
  srcs+=("$1"); shift
done
CXX=${CXX:-$(command -v clang++ || command -v g++)}
STD=${STD:--std=c++20}
out=$(mktemp -d "${TMPDIR:-/tmp}/cpp-san.XXXXXX")
bin="$out/app"
common=(-g -O1 -fno-omit-frame-pointer "$STD" -pthread)
case "$mode" in
  asan)  flags=(-fsanitize=address,undefined); export ASAN_OPTIONS=${ASAN_OPTIONS:-detect_leaks=1:abort_on_error=0:detect_stack_use_after_return=1}; export UBSAN_OPTIONS=${UBSAN_OPTIONS:-print_stacktrace=1};;
  ubsan) flags=(-fsanitize=undefined -fno-sanitize-recover=undefined); export UBSAN_OPTIONS=${UBSAN_OPTIONS:-print_stacktrace=1};;
  tsan)  flags=(-fsanitize=thread); export TSAN_OPTIONS=${TSAN_OPTIONS:-second_deadlock_stack=1};;
  msan)  flags=(-fsanitize=memory -fsanitize-memory-track-origins); CXX=$(command -v clang++) || { echo "msan needs clang++" >&2; exit 3; };;
  valgrind) flags=(); common=(-g -O0 "$STD" -pthread);;
  *) echo "unknown mode: $mode" >&2; exit 2;;
esac
build() {
  echo "== build: $1 ${common[*]} ${flags[*]} ${srcs[*]}"
  "$1" "${common[@]}" "${flags[@]}" "${srcs[@]}" -o "$bin" 2>"$out/build.log"
}
if ! build "$CXX"; then
  # Sanitizer runtimes are often missing for one compiler (e.g. clang without compiler-rt).
  other=""
  case "$CXX" in *clang*) other=$(command -v g++ || true);; *) other=$(command -v clang++ || true);; esac
  if [ -n "$other" ] && [ "$mode" != msan ]; then
    echo "== first compiler failed ($(grep -m1 -E 'error|cannot find' "$out/build.log")), retrying with $other"
    CXX=$other; build "$CXX" || { cat "$out/build.log" >&2; echo "build failed" >&2; exit 4; }
  else
    cat "$out/build.log" >&2; echo "build failed" >&2; exit 4
  fi
fi
echo "== run"
if [ "$mode" = valgrind ]; then
  valgrind --error-exitcode=99 --leak-check=full --track-origins=yes "$bin" "${args[@]}"
else
  "$bin" "${args[@]}"
fi
rc=$?
echo "== exit code: $rc (non-zero after a report means the checker found a problem)"
exit $rc
