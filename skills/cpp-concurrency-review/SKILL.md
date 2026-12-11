---
name: cpp-concurrency-review
description: Reviews multithreaded C++ for data races, deadlocks, lock contention, wrong atomic memory orders, false sharing, unsafe lifetime across threads and condition-variable misuse, and verifies findings with ThreadSanitizer where possible. Use when the user asks to review threaded or async C++ code, debug a race, a hang or a deadlock, use atomics or lock-free structures, or speed up code limited by locking.
license: MIT
metadata:
  author: perevozchiko
  version: "0.1"
---

# Concurrency review for C++

Correctness first, then contention. A fast race is still a bug.

## Step 1. Map the shared state

Before reading line by line, write down:
- Every object reachable from more than one thread (globals, singletons,
  members of objects passed to threads, captured references in lambdas
  given to `std::thread`, thread pools, callbacks, timers).
- For each: which threads read it, which write it, and what protects it
  (mutex, atomic, single-thread ownership, immutable after publish).

Anything shared, written by someone, and not protected is a data race and
undefined behavior, even if "it works".

## Step 2. Correctness checklist

- **Races**: unprotected shared writes; `bool` flags without `std::atomic`;
  reading a container while another thread inserts; `std::shared_ptr` copies
  are atomic, but the pointee is not.
- **Lifetime**: thread or callback outliving the object it captured (`this`
  captured in an async task, detached threads, references to locals);
  destructor running while a worker still uses the object. Fix: join in the
  destructor, `weak_ptr` checks, or explicit stop + join.
- **Deadlocks**: two mutexes locked in different orders (use `std::scoped_lock`
  for multiple), calling callbacks or user code while holding a lock,
  re-locking a non-recursive mutex, waiting on a future inside a pool thread
  of the same pool.
- **Condition variables**: waiting without a predicate (spurious wakeups),
  setting the condition without holding the mutex, notify before the waiter
  exists with no state to check.
- **Atomics and memory order**: `relaxed` used to publish data (needs
  `release` store / `acquire` load); check-then-act on separate atomics
  (needs CAS or a lock); ABA in lock-free stacks; mixing atomic and non-atomic
  access to the same object.
- **Double-checked locking** hand-rolled instead of function-local statics
  or `std::call_once`.

## Step 3. Performance checklist

- Lock held across I/O, allocation, logging or long computation; lock per
  item instead of per batch; one global mutex for unrelated data (split it).
- Many threads incrementing one atomic counter (use per-thread counters and
  sum, or `fetch_add` on padded shards).
- False sharing between per-thread data (see `cpp-data-layout`).
- Busy-waiting spin loops without `pause`/yield or backoff, especially on
  mobile.
- Creating threads per task instead of using a pool.

## Step 4. Verify with ThreadSanitizer

Build a test or the app with TSan and run the scenario:

```
clang++ -std=c++20 -O1 -g -fsanitize=thread -fno-omit-frame-pointer ... -o app_tsan
TSAN_OPTIONS="halt_on_error=1 second_deadlock_stack=1" ./app_tsan
```
(`bash ../cpp-sanitize-debug/scripts/sanitize.sh tsan file.cpp` does this for one file.)

TSan finds races that actually happen during the run; run the code path
that shares data, several times. Read a report as: the two stacks are the two
conflicting accesses; the "previous write/read" stack plus "thread created
at" tell you which thread owns what. TSan cannot be combined with ASan in one
build. It does not see races inside code it did not instrument (prebuilt
libraries).

## Step 5. Report

For each finding: the shared object, the threads involved, the interleaving
that breaks it (a short timeline), severity (crash/corruption, wrong result,
performance), the fix, and whether TSan confirmed it. Do not propose
lock-free rewrites unless contention is measured and the simple lock-based
fix is insufficient.
