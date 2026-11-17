---
name: linux-concurrency
description: Implement, review, or debug Linux user-space C/POSIX threads and C++ concurrency integrations involving shared state, races, mutexes, condition variables, deadlocks, or cancellation; not general process control or single-threaded C++.
---

# Linux concurrency

Establish the requested thread model, shared-state ownership, synchronization invariants and completion policy. Keep changes proportional to the task; preserve intentional teaching examples when working on educational code.

## Workflow

1. Identify expected behavior, participating threads, target C/C++ standard, libc and platform. Map shared mutable state, argument/result lifetimes and resource owners. State the invariants before changing synchronization.
2. For shared accesses, atomics, locks or condition variables, read [synchronization contracts](references/synchronization.md). Trace synchronization relationships and predicates; matching output is not evidence of race freedom.
3. For worker creation/completion, partial startup, shutdown, cancellation, signals, multithreaded fork or C++ integration, read the relevant paragraphs in [lifecycle and boundary cases](references/lifecycle-edge-cases.md). Establish when workers have finished before releasing shared resources.
4. Check consequential or uncertain API and language contracts against authoritative sources for the actual target. Apply the target project's instructions and build system.
5. Run focused static analysis, bounded runtime checks, sanitizers or Valgrind when useful and authorized. Check tool compatibility without automatically installing tools. Report actual commands, assumptions, unsupported targets and untested failure paths. Passing native runs or clean diagnostic output do not prove correctness across all schedules or targets.

## Scope and references

Resolve bundled references relative to the actual skill directory, including when installed through a symlink. They do not require an embLinux checkout or knowledge index. Read only references relevant to the task.

An available learning repository can supply optional examples. Inspect their assumptions and review status before adapting them. A deliberately racy example is not a template; a finite non-canceling bounded buffer does not implement general shutdown. Missing optional examples do not block the task.

Use `linux-process-control`, when available, for ordinary fork/exec/reaping and process lifecycle. Coordinate both skills only for actual process/thread boundaries. Socket protocols, unrelated filesystem/kernel work and ordinary single-threaded C++ are outside this skill's primary scope.
