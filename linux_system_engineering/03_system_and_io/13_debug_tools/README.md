# Chapter 13: Linux Debug Tools & Profiling

## Objectives

- Observe syscall counts/system CPU and elapsed blocking time separately with strace; understand ltrace's dynamically visible library-call scope.
- Inspect functions, locals, stack frames and disassembly with GDB; distinguish evidence from a guaranteed crash signature.
- Diagnose heap access/lifetime errors with Memcheck and distinguish leaked, live, peak and temporary allocations with heap profilers.
- Use Helgrind to inspect observed synchronization and potential lock-order problems without equating warnings with actual deadlock proof.
- Budget instrumentation overhead for the workload, version and target; no universal production-overhead guarantee applies.

## Documentation guide

- [Core Concepts & Taxonomy](docs/concepts.md)
- [GDB Crash Analysis Labs](docs/gdb_crash_labs.md)
- [Valgrind Memcheck Memory Debugging](docs/valgrind_tutorial.md)
- [Valgrind Helgrind Thread & Concurrency Debugging](docs/valgrind_thread_tutorial.md)
- [Heaptrack Memory & Peak Consumption Profiling](docs/heaptrack_labs.md)

The existing intentional faulty snippets remain for source/diagnostic study.
They are separate from the safe default build and the practical sequence below.
Older addresses, frame/line numbers and sample reports are **illustrative** unless
an identified captured run is explicitly cited. See the [review history and limitations](../../review-status.md); review is not exhaustive verification.

## Four independent practical labs

| Target | Safe default and modes | Teaching objective / expected result |
|---|---|---|
| `build/01_inspection_lab` | Default reading35; numeric0..1000; explicit `abort` | `inspect_reading` adds7, prints42 for default, returns0. Invalid input returns2. Opt-in abort raises SIGABRT; no memory corruption is needed. |
| `build/02_trace_lab` | Finite owned pipe and one exact child | Verifies14 bytes and EOF, returns0. Child delays about60ms to make an elapsed blocking read observable; scheduler/tool overhead affects measurements. |
| `build/03_memory_lab` | `clean` default, `leak`, `churn`, `peak` | Clean frees four256-byte blocks; leak intentionally loses1024 owned bytes; churn makes16 immediate pairs; peak holds eight4096-byte blocks then frees. All modes normally return0; allocation failure returns1. |
| `build/04_thread_lab` | `sync` default; `order` opt-in | Sync joins two workers and prints10000. Order takes A/B then B/A in one thread and returns0; Helgrind can warn even though there is no concurrent circular wait. |

All are standalone C programs, with no shared helper framework or external data
files. Defaults contain no deliberate UB, leak, deadlock or crash. `make` only
builds; it never runs the experiments. The order mode is defined behavior, not
a racy implementation. These are new small fixtures, not copies of earlier
modules. The pipe example assumes a standalone Linux process, sets its SIGCHLD
policy for exact reaping and ignores SIGPIPE to report write failures.

## Disposable workspace and bounds

Start from this module directory. Copy authored files only, excluding stale
repository build artifacts:

```bash
lab_dir=$(mktemp -d /tmp/mod13-labs-XXXXXX)
cp -a Makefile README.md docs src "$lab_dir/"
cd "$lab_dir"
# Only this uniquely created directory belongs to the exercise.
trap 'rm -rf -- "$lab_dir"' EXIT
make CC=gcc -j4
# Alternatively: make clean; make CC=clang -j4
# A fresh direct target is supported: make build/01_inspection_lab
```

`-g -O0` is the default teaching configuration, not an exact source/instruction
mapping guarantee. Thread target04 adds `-pthread`. For optimized inspection use,
for example, `gcc -g -Og src/01_inspection_lab.c -o build/inspection_og`.
Optimized-out/reordered/inlined state can differ from the source presentation.

Define this Bash helper for **unattended batch runtime/tool commands**. It captures output until exit and cannot provide visible interactive prompts:

```bash
lab_run() (
    ulimit -c 0                 # no ordinary core files
    ulimit -t 10                # finite CPU budget
    ulimit -n 128               # finite descriptor budget
    ulimit -f 1024              # bound regular output/profile files (shell units)
    status=0
    timeout --signal=TERM --kill-after=1s 15s "$@" \
        >"$lab_dir/stdout.log" 2>"$lab_dir/stderr.log" || status=$?
    cat "$lab_dir/stdout.log" "$lab_dir/stderr.log"
    exit "$status"
)
```

This helper is for disposable single-owner foreground labs; GNU timeout controls
its owned foreground process group. Do not use `--foreground` for a test that
needs descendant cleanup. It is not a general daemon supervisor. Inspect any
failure; timeout124/forced termination, signal termination, target failure and
tool diagnostic statuses have different meanings. Profile-file/output limits
can themselves cause a tool failure. No memory exhaustion, unbounded recursion,
original corruption, manual-only deadlock stopping or unrelated-process attach
is needed for the practical labs. Core routing may use a privileged collector;
this sequence does not request a core or modify system core settings.

### Interactive GDB in an owned terminal

For a human terminal session, keep stdin/stdout/stderr attached to that terminal; do not use `lab_run`. This bounded launcher is for a single non-forking inferior in the disposable workspace, not a daemon/descendant supervisor:

```bash
lab_gdb() (
    ulimit -c 0
    ulimit -t 60
    ulimit -n 128
    ulimit -f 1024
    timeout --foreground --signal=TERM --kill-after=2s 120s \
        gdb -q -nx -ex 'set confirm off' -ex 'set disable-randomization off' "$@"
)
lab_gdb --args ./build/01_inspection_lab
```

At the visible `(gdb)` prompt: `break inspect_reading`, `run`, `next`, `next`, `info locals`, `bt`, `continue`, then `quit`. This safe default has no deliberate fault. Quit before the deadline; GDB normally tears down its inferior. GNU timeout's `--foreground` permits terminal input but does not supervise descendants. If the debugger is forcibly killed, stop and check/clean only the inferior launched in this owned session; never attach to or kill unrelated PIDs. Use the batch workflow below for unattended checks, and do not launch forked/daemon targets through this interactive helper. Historical corruption/recursion snippets remain opt-in source studies, outside default practice; stopping before the faulty instruction is preferred over executing it.

## Build → safe baseline → observe → diagnose → compare

```bash
lab_run ./build/01_inspection_lab
lab_run ./build/02_trace_lab
lab_run ./build/03_memory_lab clean
lab_run ./build/04_thread_lab sync
```

Expected safe values: corrected42,14 verified pipe bytes, zero owned live bytes,
and count10000. A required operation's failure must return nonzero. Sources
check owned allocations and partial initialization; pthread create tracks only
valid handles and joins created workers. A failed lock/unlock/join deliberately
ends the entire process instead of reading uncertain results or destroying live
mutexes. This failure policy is distinct from cooperative production shutdown.
Blocking reads/waits/output or repeated signals still require external bounds.

### GDB: inspect a safe stack and locals

```bash
lab_run gdb -q -nx --batch \
    -ex 'set disable-randomization off' -ex 'break inspect_reading' \
    -ex run -ex next -ex next -ex bt -ex 'info locals' \
    -ex 'print reading' -ex 'disassemble inspect_reading' -ex continue \
    --args ./build/01_inspection_lab
# Optional explicit signal experiment, supervised with core dumps disabled:
lab_run gdb -q -nx --batch -ex 'set disable-randomization off' \
    -ex run -ex 'bt 8' --args ./build/01_inspection_lab abort
```

At the safe return statement, expect reading35, calibration7 and corrected42 for
this unoptimized source. Actual line mapping/frame availability varies. GDB may
return0 after reporting a target's SIGABRT; that is a debugger result, not a
normal target exit. Use `info threads` / `thread apply all bt` for owned threaded
targets when needed. Watchpoints depend on target/hardware resources and the
watched object's lifetime; they are not universal race detection.

### strace and ltrace: boundaries and time

```bash
lab_run strace -f -T -e trace=pipe,pipe2,read,write,close,wait4,clock_nanosleep ./build/02_trace_lab
lab_run strace -f -c ./build/02_trace_lab
# Supported by strace6.8; check your installed help/version for -w:
lab_run strace -f -c -w ./build/02_trace_lab
# Optional installed ltrace; dynamic symbol visibility/build flags affect output:
lab_run ltrace -f -e 'puts+printf+read+write+pipe+fork+waitpid' ./build/02_trace_lab
```

`-c` normally aggregates system CPU time; `-T` and supported `-c -w` observe
elapsed syscall intervals including waiting. These are instrumented observations,
not exact unperturbed latency. A syscall trace is not every application action;
PLT/library-call tracing can miss inlined, static, internal or otherwise invisible
calls. Launch/attach may need ptrace permission even for an owned target.

### Memcheck, Helgrind and Massif

```bash
lab_run valgrind --leak-check=full --show-leak-kinds=all --error-exitcode=97 ./build/03_memory_lab clean
lab_run valgrind --leak-check=full --show-leak-kinds=all --error-exitcode=97 ./build/03_memory_lab leak
lab_run valgrind --tool=helgrind --error-exitcode=97 ./build/04_thread_lab sync
lab_run valgrind --tool=helgrind --error-exitcode=97 ./build/04_thread_lab order
lab_run valgrind --tool=massif --massif-out-file="$lab_dir/massif.out" ./build/03_memory_lab peak
lab_run ms_print "$lab_dir/massif.out"
```

Memcheck leak and Helgrind order are expected diagnostic commands (tool97,
target0), not clean-program results. Clean selected runs do not prove correctness
across all paths/schedules. Massif is a Valgrind heap profiler with snapshots and
visualization options; Memcheck is a different tool. Profiler byte accounting can
include overhead/libc allocations and does not equal total RSS/cgroup memory.

### Heaptrack: leaked, temporary and peak are separate metrics

```bash
lab_run heaptrack ./build/03_memory_lab clean
# Read the exact generated filename printed by this installed version.
# Assign profile to that owned filename, then analyze it (no wildcard/extension assumption):
lab_run heaptrack_print "$profile"
# Repeat recording and filename assignment separately for leak, churn and peak.
```

Temporary means immediately followed by free, not every eventual free. Use
actual leaked/live-at-end metrics for leaks; clean deferred frees need not be
100% temporary. Do not infer RSS or an OOM event from requested live allocation
bytes. Time, memory, disk and analysis overhead are workload/configuration/tool
version dependent; no fixed production-overhead guarantee is made.

## Tool requirements and permission boundaries

Check installed versions/help. GDB, strace and ltrace may encounter ptrace
restrictions. Request narrowly scoped execution permission for an owned target;
do not change Yama, seccomp, AppArmor, core_pattern or other global policies.
Do not attach to arbitrary PIDs or user services. Missing tools are different
from denied tools. On Ubuntu/Debian, `sudo apt-get install heaptrack ltrace` is
an installation **proposal requiring separate user approval**, not a lab step.
Do not run it automatically. No perf lesson/counter experiment is needed here.

Historical Prompt24 snapshot (superseded tool availability below): Prompt24 observed GDB15.1 and strace6.8 succeed after scoped Codex execution
escalation; their sandbox attempts reported ptrace EPERM. Memcheck/Helgrind/Massif
results and exact commands are in the Prompt24 reports. Heaptrack/ltrace runtime
validation is pending: the approved installation required an interactive sudo
password, and the user elected to leave it pending. The guides describe their
contracts without claiming captured local Heaptrack/ltrace output at that time.

[Prompt25 validation](../../../.agents/reports/prompt25-heaptrack-ltrace-validation.md) subsequently recorded Heaptrack1.5.0 clean/leak/churn/peak and ltrace0.7.3 parent/child tracing on the unchanged accepted sources. See the [handoff](../../../.agents/reports/prompt25-final-handoff.md) for version-specific recorder/analyzer/peak/runtime-allocation limits. Those selected results are not new validation of every tool/version or the Prompt27 documentation bytes.

## References and clean-up

[Official GDB](https://sourceware.org/gdb/current/onlinedocs/gdb.html/),
[Valgrind tools](https://valgrind.org/docs/manual/manual.html),
[strace manual](https://man7.org/linux/man-pages/man1/strace.1.html),
[ltrace manual](https://man7.org/linux/man-pages/man1/ltrace.1.html),
[Heaptrack](https://github.com/KDE/heaptrack).

TLPI Appendix A supplies tracing background; the detailed documents preserve
existing crash/heap/thread lessons. Use compiler/debugger manuals for actual
version/ABI contracts rather than handwritten book notes as authority.
`make clean` removes only this copy's `./build`; exiting the disposable shell
runs the trap for its task-owned directory. Keep any desired profiles elsewhere
only deliberately; never use broad process kills or clean unrelated paths.
