---
name: linux-debugging
description: Investigate Linux user-space crashes, hangs, syscall or library-call behavior, memory leaks, allocation peaks, and synchronization warnings using bounded GDB, tracing, Valgrind or Heaptrack evidence; not prose edits, kernel/driver debugging, unbounded fault experiments, or a claim that clean tool output proves correctness.
---

# Linux debugging and diagnostic evidence

Lead the investigation when the deliverable is reproducible diagnostic evidence, tool choice or interpretation. For an already localized synchronization repair use `linux-concurrency`; process lifecycle repair uses `linux-process-control`; framing/publication repair uses `linux-ipc-networking`, when available. Supporting diagnostics do not automatically become the primary workflow for ordinary source implementation. Diagnosis-only work does not authorize source corrections.

## Locate relevant knowledge

Resolve the actual `SKILL.md` path, following accessible symlinks (for example with `realpath`). Confirm `<embLinux-root>/.agents/skills/linux-debugging/SKILL.md`; ascend through `linux-debugging`, `skills` and `.agents` to the knowledge-base root. Read `linux_system_engineering/knowledge-index.md` **first**, including current review state. Never derive that root from the target project's cwd or substitute similarly named target-project files. If resolution/layout/access fails, disclose unavailable references and continue with independently available authoritative knowledge where appropriate; access is not an unconditional prerequisite for useful diagnosis.

Module13 owns diagnostic method. Read `linux_system_engineering/03_system_and_io/13_debug_tools/README.md` for current lab modes, supervision and interactive/batch procedures before launching its fixtures. All paths here are relative to the resolved knowledge-base root. Reviewed source is not production-ready or exhaustively verified. Distinguish POSIX, Linux/GNU behavior and kernel/libc/tool-version assumptions; verify uncertain contracts against authoritative sources.

## Establish the investigation and choose tools

1. Record symptom versus expected behavior, exact source/build/configuration, relevant ABI/libc/kernel and compiler/tool versions. Separate reported history from newly observed evidence. Identify the authorized target and choose a minimal safe owned reproduction; do not attach to unrelated processes, delete user evidence or broaden a request for diagnosis into implementation.
2. Choose the tool for the question, not for a dramatic failure. Check availability/compatibility and diagnostic access before relying on it. An unavailable tool or permission denial is an environment limitation, not evidence that the target passed. Do not implicitly install packages, alter ptrace/kernel/security policy or retry identical blocked operations indefinitely.

| Question | Tool / canonical reference |
| --- | --- |
| Stack, breakpoint, local state, control flow | GDB; `linux_system_engineering/03_system_and_io/13_debug_tools/docs/gdb_crash_labs.md` |
| Syscall activity/failure and elapsed blocking observations | strace; Module13 README (CPU summaries are not elapsed I/O latency) |
| Visible library-call boundaries | ltrace; Module13 README (inlined/static/hidden calls may not appear) |
| Executed invalid access and allocation/ownership diagnostics | Valgrind Memcheck; `linux_system_engineering/03_system_and_io/13_debug_tools/docs/valgrind_tutorial.md` |
| Observed synchronization and lock ordering | Helgrind; `linux_system_engineering/03_system_and_io/13_debug_tools/docs/valgrind_thread_tutorial.md` |
| Live allocation timelines/peaks | Heaptrack/Massif; `linux_system_engineering/03_system_and_io/13_debug_tools/docs/heaptrack_labs.md` and Module13 README |
| Source/runtime instrumentation | Relevant ASan/UBSan/TSan where compiler/runtime/platform compatible; `linux_system_engineering/03_system_and_io/13_debug_tools/docs/concepts.md`. A startup incompatibility is not a source-bug diagnosis. |

3. Use fresh source copies and the target build system; preserve source identity and original evidence. Bound wall/CPU/output/core behavior as appropriate, track owned children/descriptors/files, and inspect cleanup. Human interactive GDB requires visible terminal streams; log-captured `lab_run` is for unattended `gdb --batch`/other batch commands. Respect the README interactive single-nonforking-inferior restriction and forced-kill cleanup caveat. Do not execute historical corruption, recursive exhaustion, OOM or uncontrolled deadlock to match illustrative output.

Safe-default fixtures, selected only for the needed question:

- `linux_system_engineering/03_system_and_io/13_debug_tools/src/01_inspection_lab.c`: bounded parsing/stack inspection; explicit abort is opt-in, not default.
- `linux_system_engineering/03_system_and_io/13_debug_tools/src/02_trace_lab.c`: finite owned pipe/exact-child trace fixture, not a caller-state-preserving library.
- `linux_system_engineering/03_system_and_io/13_debug_tools/src/03_memory_lab.c`: clean default; opt-in finite leak/churn/peak. Inspect actual modes and distinguish owned allocation from tool/runtime totals.
- `linux_system_engineering/03_system_and_io/13_debug_tools/src/04_thread_lab.c`: checked sync default; single-thread `order` mode may warn without concurrent deadlock.

Historical buggy snippets are negative/source-study examples, never implementation templates. Opt-in modes still need authorization appropriate to the actual task and bounds; their presence does not authorize unsafe experiments.

## Interpret evidence and route the repair

- Separate tool exit from target exit, startup failure from observed target failure, signal termination from normal exit, and a warning from a demonstrated defect. Inspect command/status/output together, not a single “clean” line.
- A lock-order warning describes observed acquisition relationships; actual deadlock requires relevant wait/ownership evidence. Matching counters or clean Helgrind/TSan output does not cover all schedules/custom primitives.
- Requested/live/peak allocation bytes are not RSS or physical residency. Separate application-owned blocks from runtime/library allocations. In observed Heaptrack1.5.0 behavior recorder/analyzer temporary counts can differ; a site's contribution at the whole-record/global peak need not equal its independent high-water mark. Profiles alone do not prove OOM behavior or production performance.
- Instrumentation perturbs timing/visibility. Trace CPU summaries, per-call elapsed observations and process wall time are different quantities, especially across threads/processes. Preserve tool/version/permission limitations rather than treating absence of output as absence of behavior.
- Use the index's actual mechanism references for the underlying contract: process/child ownership, thread lifetime, signals, IPC, VM, clocks or stdio/readiness. Do not copy a full mechanism tutorial here or invent an unavailable kernel/driver/board workflow.

For an authorized repair, apply its domain's invariants and repeat the smallest relevant positive/negative check on final source bytes. For diagnosis-only requests, report the proposed next step without modifying source. Preserve failures and successful reruns separately. Handoff: source/build identity, command/flags, versions, actual tool and target outcomes where observable, relevant output, interpretation, cleanup result and untested cases. Static reasoning, controlled fault injection, native runs and live-agent observations are different evidence classes. No clean diagnostic output establishes universal correctness, security, race freedom or portability.
