---
name: cpp-crash-triage
description: Turns a C++ crash into a root cause - symbolicates raw stack traces and addresses (addr2line, llvm-symbolizer, atos, ndk-stack), analyzes core dumps and minidumps with gdb/lldb, decodes signals and exception codes, groups crash reports by signature and points to the likely bug. Use when the user pastes a crash log, stack trace, tombstone, core dump, minidump, SIGSEGV/SIGABRT/EXC_BAD_ACCESS, or asks why a C++ app or game crashed in production.
license: MIT
metadata:
  author: perevozchiko
  version: "0.1"
---

# C++ crash triage

## Step 1. Identify what you have

- **Raw addresses** (`#03 pc 0x1a2b3c libgame.so`, `0x0000000100a4c3d0`):
  need symbolication with the exact build's debug symbols.
- **Core dump / minidump**: full post-mortem with gdb/lldb or a minidump
  tool (Crashpad/Breakpad `minidump_stackwalk`).
- **Already symbolicated trace**: go to Step 3.

Always ask for (or find) the exact build: version, commit, and its unstripped
binary or symbol files (`.debug`, `.dSYM`, `.pdb`, `.sym`). Symbols from a
different build give confident but wrong function names.

## Step 2. Symbolicate

- Linux: `addr2line -Cfipe ./app.debug 0x4011a6 ...` or
  `llvm-symbolizer --obj=./app.debug 0x4011a6`. For shared libraries use the
  offset inside the library (`pc` in Android tombstones is already an offset).
- Android: `ndk-stack -sym obj/local/arm64-v8a -dump tombstone.txt`, or
  `llvm-symbolizer --obj=libgame.so <pc>` with the unstripped `.so`.
- Apple: `atos -arch arm64 -o App.dSYM/Contents/Resources/DWARF/App -l <load_address> <address>`;
  match UUIDs with `dwarfdump --uuid`.
- Windows: open the `.dmp` in Visual Studio or WinDbg (`!analyze -v`) with
  the matching `.pdb` on the symbol path.
- Core dump: `gdb ./app core` then `bt full`, `info threads`,
  `thread apply all bt`, `frame N`, `info locals`, `p *this`. For the fault
  address and instruction: `p $_siginfo._sifields._sigfault.si_addr`,
  `x/i $pc`, `info registers`.
  Getting a core on Linux: `ulimit -c unlimited`, check
  `/proc/sys/kernel/core_pattern` (systemd: `coredumpctl gdb`). For a crash
  you can reproduce, `gdb -batch -ex run -ex bt --args ./app args` is quicker.
- Optimized builds show `<optimized out>` and fold inline frames: read
  registers and disassembly, use `addr2line -i` for inline frames, or rebuild
  with `-Og -g` to reproduce.
  LLDB: `lldb ./app -c core`, `bt all`, `frame variable`.

## Step 3. Read the crash

Decode the signal or code first:
- `SIGSEGV` / `EXC_BAD_ACCESS (KERN_INVALID_ADDRESS)`: bad pointer. Look at
  the fault address: near 0 (null + member offset), small odd values
  (uninitialized), `0xdeadbeef`/`0xfeeefeee`/`0xcdcdcdcd` patterns (freed or
  uninitialized debug heap memory), high addresses that look like data
  (corruption/use-after-free).
- `SIGABRT`: deliberate abort - read the message above the trace:
  `std::terminate` (uncaught exception or `noexcept` violation), assertion,
  `free(): invalid pointer`/`double free` (heap corruption, often earlier),
  `pure virtual method called` (call during construction/destruction or after
  delete).
- `SIGBUS`: misaligned access or truncated mmapped file.
- `SIGILL`/`EXC_BAD_INSTRUCTION`: CPU feature not available (compiled with a
  too-new `-march`), or `__builtin_trap` from UB like falling off the end of a
  non-void function.
- Stack overflow: very deep repeating frames.

Then walk the stack from the top frame that belongs to the project (not the
standard library or allocator). Ask: which object was used, who owns it,
could it have been destroyed, moved from, resized, or touched by another
thread? Check other threads' stacks for concurrent access to the same object.

## Step 4. Many reports: group them

Build a signature per report: signal + top 3 project frames (strip
addresses and template arguments). Count by signature and by app version,
device/OS. A new signature that appears with one version points to a change
in that release; a signature spread over many unrelated frames points to
heap corruption - reproduce with `cpp-sanitize-debug`.

## Step 5. Report

```
Crash: <signal/code> at <function> (file:line), build <version, or commit + compiler + flags>
Likely cause: <one or two sentences, marked Confirmed or Hypothesis>
Evidence: <fault address pattern, frames, locals, thread state>
Next step: <a fix, or how to reproduce: sanitizer, test input, logging to add>
```
Confirmed means the bad value was observed (debugger, sanitizer or log) and
the code path that produced it is identified; anything else is a Hypothesis.
Never present a hypothesis as the confirmed cause.
