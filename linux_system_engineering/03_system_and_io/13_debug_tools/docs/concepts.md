# Core Concepts: Linux Debug Tools & Profiling


> **Execution and evidence scope:** Use the fresh disposable workspace and
> `lab_run` supervisor in [the README](../README.md#disposable-workspace-and-bounds).
> Compile-only blocks do not authorize executing their deliberate bugs. All old
> addresses, line numbers, frame numbers, timings and reports below are
> **illustrative**, not portable predictions or newly captured tool output.
> Undefined behavior need not crash or emit a particular signal/diagnostic.
> Instrumentation changes timing. Prefer the four finite sources for practice;
> historical corruption/recursion/deadlock snippets are opt-in source studies,
> outside the default build/run sequence. See the [review history and limitations](../../../review-status.md); review is not exhaustive verification.


## Reading Limits & References
- **TLPI**: Appendix A (Tracing System Calls: `strace` and `ltrace`) from line **74158** to **74253** in `Syntax.txt`.
- **GDB Crash Labs**: [gdb_crash_labs.md](gdb_crash_labs.md) (Live Debugging, Core Dumps, Stack Canary, Crash Signatures).
- **Valgrind Memcheck Labs**: [valgrind_tutorial.md](valgrind_tutorial.md) (Heap Leaks, Invalid Access, Use-After-Free, Double Free).
- **Valgrind Helgrind Labs**: [valgrind_thread_tutorial.md](valgrind_thread_tutorial.md) (Data Races, Lock Inversion Deadlocks).
- **Heaptrack Labs**: [heaptrack_labs.md](heaptrack_labs.md) (Low-overhead Heap Profiling, Peak Memory vs. Leaks).

---

This document synthesizes standard Linux diagnostics, tracing, and profiling tools. Mastering these tools enables Embedded Linux and Systems engineers to pinpoint and resolve fatal crashes (`SIGSEGV`, `SIGABRT`), memory leaks, I/O bottlenecks, and subtle multithreaded concurrency hazards.

---

## 1. Linux Debug & Profiling Tool Taxonomy

| Domain | Tools and evidence |
|---|---|
| Syscalls / visible library calls | strace, ltrace; filtered instrumented boundaries |
| Heap correctness / allocation history | Memcheck; Heaptrack and Massif with workload-dependent overhead |
| Thread diagnostics | Helgrind observed synchronization/order evidence |
| Live / post-mortem inspection | GDB symbols, frames, registers and available core state |


---

## 2. Tracing System Calls & Library Calls (TLPI Appendix A)

### 2.1 `strace` — Inspecting the User / Kernel Space Boundary
- **Mechanism**: `strace` leverages the `ptrace()` system call to observe/decode selected syscall entry/exit stops and signals. Filters, thread following, permissions and tool overhead bound what is observed.
- **Output Format**: `syscall(arguments...) = return_value [errno]`. Bitmasks, structs, pointers, and text strings are decoded into human-readable symbolic constants (e.g., `O_RDONLY`, `PROT_READ|PROT_WRITE`).
- **Essential Command-Line Options**:
  - `strace -c <command>`: **Statistical Profiling**: Aggregates call counts, error counts, and cumulative CPU time spent inside each system call. This CPU accounting is distinct from elapsed blocked I/O; use supported `-T` timing or `-c -w` wall-time summary for those observations, with tracing overhead/version caveats.
  - `strace -T <command>`: Measures individual system call execution duration with microsecond precision.
  - `strace -e trace=<set> <command>`: Filters system calls by subsystem: `-e trace=file`, `-e trace=network`, `-e trace=process`, `-e trace=ipc`, or specific calls `-e trace=open,read,write,close`.
  - `strace -p <pid>`: Attaches to a running daemon or process without restarting it.
  - `strace -f -o trace.log <command>`: Automatically traces all child processes spawned via `fork()` / `clone()`.
  - `strace -s <size> <command>`: Increases the string preview length limit (default is 32 characters).

### 2.2 `ltrace` — Dynamic Library Call Tracing
- Analogous to `strace`, but intercepts user-space shared library calls (`glibc`, `libpthread`, third-party `.so` libraries) by hooking into the **Procedure Linkage Table (PLT)**.

---

## 3. Interactive Debugging & Crash Analysis with GDB

👉 **Detailed Guide: [gdb_crash_labs.md](gdb_crash_labs.md)**

### Key Takeaways:
- **Lab Compilation**: Recommend `-g -O0`; debug symbols help interpretation, but no exact one-to-one source mapping is guaranteed. Optimized code can be debugged with missing/reordered/inlined state.
- **Core Navigation Commands**:
  - `run (r)`, `continue (c)`, `next (n)`, `step (s)`, `finish (fin)`.
  - `break (b)`: Sets breakpoints at function entry, file line, or conditional expressions (`condition N expr`).
  - `backtrace (bt)`: Displays the entire active call stack frame hierarchy at break or crash time.
  - `frame <N> (f)`: Switches context to frame $N$ to inspect caller local variables (`print`, `info locals`, `info args`).
  - `x/<count><format><unit> <addr>`: Inspects raw memory bytes on Stack or Heap.
- **Diagnosing the Three Common Crash Signatures**:
  1. **Null Pointer Dereference (`SIGSEGV`)**: A NULL argument is a clue; inspect the faulting instruction/address and available caller frames before concluding an actual invalid dereference.
  2. **Buffer Overflow & GCC Stack Canary (`SIGABRT`)**: With explicit stack protection, the compiler places/checks a guard at a build-specific location. When a function returns, if the canary has been overwritten (e.g., with `0x41414141`), a protected exit may invoke a failure routine; this mitigation does not guarantee harmless corruption or safe termination. Inspect actual disassembly and user frames.
  3. **Stack Overflow (`SIGSEGV`)**: Unbounded recursion may exhaust a configured stack; repeated frames are possible in an unoptimized build, while optimization/unwind state changes what is visible.

---

## 4. Memory Correctness Verification with Valgrind Memcheck

👉 **Detailed Guide: [valgrind_tutorial.md](valgrind_tutorial.md)**

### Key Takeaways:
- **Architecture**: Runs binaries on a synthetic CPU (VEX JIT engine), tracking allocation and validity status of every memory byte via Addressability (A-bits) and Validity (V-bits). Time/memory costs depend on workload, tool version and platform.
- **Four Memory Leak Categories**:
  - `Definitely lost`: No pointer to the allocated block remains $\rightarrow$ **Definite memory leak requiring immediate fix**.
  - `Indirectly lost`: Leaked memory referenced solely by other leaked blocks (e.g., child nodes of a lost tree or linked list).
  - `Possibly lost`: Only interior pointers reference the block.
  - `Still reachable`: Memory was never `free()`'d, but valid pointers still exist at exit (common with static/global resources).
- **Dangerous Memory Defects Detected**:
  - `Invalid read / Invalid write`: Out-of-bounds heap buffer access.
  - `Use after free`: Accessing dangling pointers after `free()`.
  - `Double free`: Invoking `free()` twice on the identical heap address.
  - `Conditional jump or move depends on uninitialised value(s)`: Branching on uninitialized variables.

---

## 5. Thread Concurrency & Synchronization with Valgrind Helgrind

👉 **Detailed Guide: [valgrind_thread_tutorial.md](valgrind_thread_tutorial.md)**

### Key Takeaways:
- **Data Races**: Conflicting accesses from different threads, at least one non-atomic and a write, without appropriate happens-before ordering are undefined behavior in C. Mutexes are one valid mechanism; atomics and other synchronization/ownership designs also exist. Helgrind uses the Happens-Before relationship to catch data races even before race-induced corruption manifests.
- **Deadlocks (Lock Order Inversion)**:
  - Thread 1 locks Mutex A $\rightarrow$ Waits for Mutex B.
  - Thread 2 locks Mutex B $\rightarrow$ Waits for Mutex A.
  - Helgrind records observed acquisition order and can warn about potential cycles. Actual deadlock needs ownership/wait evidence; first-pass detection and a particular schedule are not guaranteed.

---

## 6. High-Performance Embedded Memory Profiling with Heaptrack

👉 **Detailed Guide: [heaptrack_labs.md](heaptrack_labs.md)**

### Key Takeaways:
- **Why Heaptrack over Valgrind on Embedded Systems?**
  - Memcheck instrumentation can add substantial time/memory overhead. Budget it for the target workload; other Valgrind tools, including Massif, have different goals/costs.
  - `heaptrack` records allocation/free events and stacks, commonly through preload. Runtime, storage and analysis costs depend on workload, configuration and platform; production suitability requires measurement.
- **Peak Memory vs. Memory Leaks**:
  - An application can have **zero memory leaks**, yet still be terminated by the Linux **OOM Killer** if a transient memory spike exceeds device RAM (**Peak Memory Consumption**).
  - `heaptrack_print` pinpoints:
    - Available allocation call stacks associated with the tracked peak; this is not complete resident-memory accounting.
    - Call stacks exhibiting high allocation churn (excessive temporary allocations wasting CPU cycles).

## Practical sequence and evidence

Follow the [README](../README.md) for fresh-copy builds and four independent
programs. Separate target exit/status, expected tool diagnostics and environment
failures. Requested/live/peak heap allocation bytes are not virtual space, RSS
or complete process/cgroup memory. Heaptrack temporary means immediately freed,
not every eventually freed allocation; diagnose leaks from leaked/live-at-end
metrics. SIGKILL does not by itself prove OOM, and shell137 is not a normal
waitpid exit code. Tool availability and ptrace restrictions must be checked
without changing global security settings. See the [review history and limitations](../../../review-status.md); review is not exhaustive verification.
