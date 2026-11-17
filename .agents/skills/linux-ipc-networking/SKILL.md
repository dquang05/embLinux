---
name: linux-ipc-networking
description: Select, implement, review, or debug Linux user-space pipes, FIFOs, message queues, shared-memory publication, and TCP/UDP/UNIX socket protocols involving framing, peer lifetime, synchronization, backpressure, or cleanup; not kernel networking, generic file I/O, pure VM mechanics, or ordinary thread synchronization.
---

# Linux IPC and networking

Establish the communication contract before choosing an API. Use this skill for peer protocols and communication-mechanism decisions. For a diagnostic evidence-gathering task, use `linux-debugging` when available; for a localized protocol repair, keep this skill primary. A request for ordinary fork/reaping, pthread synchronization, file copying, pure COW, standalone timers or generic readiness is not by itself an IPC task.

## Workflow

1. Establish participants, transport scope, stream/message semantics, payload bounds, capacity, peer lifetime and shutdown expectations.
2. Read [protocol and ownership contracts](references/protocol-contracts.md) for the selected mechanism. Define framing, publication, resource ownership and failure behavior before choosing APIs.
3. Apply the relevant checks in [validation](references/validation.md). Choose checks for the actual contract; do not apply every check to every API.
4. Use the target project's build system and actual ABI. Complementary process, concurrency and debugging skills are useful only when the task has those concerns.

## References

Resolve bundled references relative to the actual skill directory, including through symlinks. They do not require a learning repository or index. Read only relevant material. Distinguish POSIX, Linux/GNU and implementation-specific contracts; verify consequential or uncertain behavior against authoritative sources for the actual target. Optional educational examples require inspecting their assumptions and review status before adapting them.
