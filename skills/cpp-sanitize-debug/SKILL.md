---
name: cpp-sanitize-debug
description: Diagnoses C++ memory errors and undefined behavior (use-after-free, buffer overflow, uninitialized reads, leaks, signed overflow, bad casts, data races) by building with AddressSanitizer, UndefinedBehaviorSanitizer, ThreadSanitizer or MemorySanitizer, or running valgrind, then reads the report back to the root cause and proposes a minimal fix. Use when C++ code crashes randomly, behaves differently between debug and release or between compilers, corrupts memory, leaks, or the user asks to run sanitizers.
license: MIT
metadata:
  author: perevozchiko
  version: "0.1"
---

# Find memory bugs and UB with sanitizers

Random crashes in C++ are almost always memory errors or undefined
behavior. Sanitizers turn "random" into a stack trace at the first bad access.

## Step 1. Pick the sanitizer from the symptom

| Symptom | Start with |
|---|---|
| Crash, corrupted data, works in debug not release | ASan + UBSan |
| Different results across compilers/optimization levels | UBSan, then ASan |
| Hang, flaky multithreaded behavior | TSan |
| Garbage values, "uninitialized" suspicions | MSan (Clang, Linux, whole program instrumented) or valgrind memcheck |
| Memory grows | ASan with `detect_leaks=1` (LeakSanitizer) |
| No rebuild possible (closed binary) | valgrind memcheck |

ASan and TSan cannot be combined; UBSan combines with either.

## Step 2. Build and run

For a single file or small test, use the script:

```
bash scripts/sanitize.sh asan path/to/file.cpp [-- program args]
bash scripts/sanitize.sh ubsan path/to/file.cpp
bash scripts/sanitize.sh tsan path/to/file.cpp
bash scripts/sanitize.sh valgrind path/to/file.cpp
```

For a project, add flags to the build:
- CMake: `-DCMAKE_BUILD_TYPE=Debug -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer -g -O1"` and the same in `CMAKE_EXE_LINKER_FLAGS`.
- MSVC: `/fsanitize=address` (ASan only).
- Android NDK: `-fsanitize=address` with HWASan on arm64 devices is preferred
  (`-fsanitize=hwaddress`); iOS/Xcode: scheme -> Diagnostics -> Address
  Sanitizer.

Useful runtime options:
`ASAN_OPTIONS=detect_leaks=1:abort_on_error=1:detect_stack_use_after_return=1`,
`UBSAN_OPTIONS=print_stacktrace=1:halt_on_error=1`.

Run the exact scenario that reproduces the bug, plus the existing tests.

## Step 3. Read the report

- **ASan**: first line names the error (`heap-use-after-free`,
  `heap-buffer-overflow`, `stack-use-after-scope`...). Then three stacks:
  the bad access, where the memory was allocated, and where it was freed.
  The bug is usually the gap between "freed" and "used": who kept a pointer
  or reference past the owner's lifetime?
- **UBSan**: `runtime error: <kind>` with file:line. Signed overflow,
  misaligned access, invalid enum/bool values, null dereference, out-of-range
  shifts.
- **TSan**: two conflicting accesses with stacks; see `cpp-concurrency-review`.
- **valgrind**: "Invalid read/write of size N" with the access stack and the
  block's alloc/free stacks; "Conditional jump depends on uninitialised
  value(s)" with `--track-origins=yes` for the origin.

## Step 4. Fix the cause, not the symptom

Typical root causes: iterator or reference kept across `push_back`/`erase`;
`string_view`/`span` to a temporary; returning a reference to a local;
lambda capturing by reference and running later; double ownership (two
`unique_ptr`/raw `delete`); off-by-one in index math; reading a struct
field never initialized on one constructor path.

Propose the smallest fix, explain the lifetime or invariant it restores,
and rerun the same sanitizer to show the report is gone. If the fix touches
ownership design, say so and offer the bigger refactor separately.

## Step 5. Report

Show: the sanitizer command, the key report lines (error kind and the top
frames of each stack, not the whole log), the root cause in one or two
sentences, the fix, and the clean rerun.
