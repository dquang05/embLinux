---
name: linux-system-io
description: Implement, review, or repair Linux user-space descriptor I/O, stdio/fd ownership, select/poll/epoll loops, I/O deadlines and timerfd integration; not filesystem namespace/metadata/watch semantics, peer protocol design, pure memory mapping, kernel drivers, or general thread synchronization.
---

# Linux system I/O

Establish the I/O object's contract and required progress before choosing APIs. Use this skill when the main concern is transferring bytes, managing descriptor/stream lifetime, waiting for readiness, or integrating deadlines into an I/O loop.

## Workflow

1. Identify the object type, target libc/kernel/ABI, blocking mode, ownership and expected completion: available bytes, EOF, a byte count, timeout, or persistence. Inspect the target project's build and existing I/O abstractions.
2. For descriptor/stdio ownership, short transfers, buffering or file persistence, read [descriptor I/O](references/descriptor-io.md). Record who closes each handle and how partial progress survives retries.
3. For select/poll/epoll, read [readiness loops](references/readiness.md). Define dispatch, terminal-state handling, fairness and registration lifetime. Readiness permits an attempt; it does not complete the operation.
4. For an I/O deadline, periodic timerfd or signal-aware wait, read [deadlines and timers](references/deadlines-and-timers.md). Specify the clock, overall versus idle/per-call budget, and when the budget may legitimately reset.
5. Implement the smallest change that preserves the chosen contract. Check actual return values and target-specific behavior against the linked API documentation when consequential or uncertain. Keep POSIX, Linux and libc assumptions distinct.
6. Validate only relevant behavior: exact byte results, short progress, EOF with buffered data, interrupted/nonblocking operations, repeated readiness, timeout budget and cleanup. Use private owned fixtures and bounded runs. When using fault injection, verify that the intended fault reached the target execution path; a passing run with an injector enabled is insufficient evidence. An unavailable facility is an untested case; successful finite runs are not a proof for every schedule or storage failure.

Report changed behavior, actual checks, ownership/deadline assumptions and material untested paths. Preserve educational simplifications when the task is a teaching example; do not copy its fixed payload, signal policy or timeout into another application without checking requirements.

## Boundaries and resources

Resolve references from the actual skill directory, including through symlinks. This bundle does not require a learning repository or knowledge index.

Use linux-ipc-networking when the principal deliverable is peer framing, message exchange, shared-memory publication or transport choice. Add this skill only for actual I/O-loop concerns. Ordinary fork/exec/reaping belongs to linux-process-control; shared-state synchronization belongs to linux-concurrency; runtime evidence collection belongs to linux-debugging, when available. Do not require another skill for a simple single-domain task.

Use linux-filesystem, when available, for pathname/object selection, namespace operations, permissions/metadata and inotify state tracking. Select by the requested contract: merely opening a file or reading a notification fd does not require both skills. File/directory storage synchronization remains here; namespace replacement semantics belong there.

Pure mmap/COW/protection/allocator work, filesystem permissions/path security, kernel/MMIO/DMA, io_uring implementation and general performance tuning are outside this skill's current coverage. Do not infer those capabilities from incidental mentions in a learning chapter.
