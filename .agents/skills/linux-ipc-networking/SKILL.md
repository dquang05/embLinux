---
name: linux-ipc-networking
description: Select, implement, review, or debug Linux user-space pipes, FIFOs, message queues, shared-memory publication, and TCP/UDP/UNIX socket protocols involving framing, peer lifetime, synchronization, backpressure, or cleanup; not kernel networking, generic file I/O, pure VM mechanics, or ordinary thread synchronization.
---

# Linux IPC and networking

Establish the communication contract before choosing an API. Use this skill for peer protocols and communication-mechanism decisions. For a diagnostic evidence-gathering task, use `linux-debugging` when available; for a localized protocol repair, keep this skill primary. A request for ordinary fork/reaping, pthread synchronization, file copying, pure COW, standalone timers or generic readiness is not by itself an IPC task.

## Locate the knowledge base

Resolve the actual `SKILL.md` path, following accessible symlinks (for example with `realpath`). Confirm the canonical layout `<embLinux-root>/.agents/skills/linux-ipc-networking/SKILL.md`; ascend through `linux-ipc-networking`, `skills` and `.agents` to `<embLinux-root>`. Open `linux_system_engineering/knowledge-index.md` **first**. Do not derive this root from the target project's cwd or substitute similarly named target-project files.

Read the index's current review state, then only the selected mechanism's docs/source. Reviewed examples are not exhaustively verified or production-ready. If resolution/layout/access fails, disclose the unavailable source and continue with independently available authoritative API knowledge when appropriate; knowledge-base access is not an unconditional prerequisite. Distinguish POSIX contracts from Linux/GNU extensions, kernel/libc/version behavior and the target ABI. Verify consequential or uncertain contracts against authoritative sources.

All concrete paths below are relative to the resolved **knowledge-base root**, not to this skill directory or the target cwd:

| Task | Canonical explanation | Scoped example |
| --- | --- | --- |
| Socket domains/types, transport semantics | `linux_system_engineering/02_advanced_ipc/08_socket/docs/concepts.md` | `linux_system_engineering/02_advanced_ipc/08_socket/src/04_unix_socketpair.c` (finite local exchange, not a listener framework) |
| Pipe/FIFO lifecycle and byte streams | `linux_system_engineering/02_advanced_ipc/09_ipc_mechanisms/docs/pipes.md` | `linux_system_engineering/02_advanced_ipc/09_ipc_mechanisms/src/09_fifo_demo.c` (owned finite FIFO exercise) |
| Message queues and mechanism comparison | `linux_system_engineering/02_advanced_ipc/09_ipc_mechanisms/docs/message_passing.md` | `linux_system_engineering/02_advanced_ipc/09_ipc_mechanisms/src/05_posix_mq_demo.c` (finite priority-message exercise) |
| Shared publication and creator ownership | `linux_system_engineering/02_advanced_ipc/09_ipc_mechanisms/docs/shared_memory.md` | `linux_system_engineering/02_advanced_ipc/09_ipc_mechanisms/src/07_posix_shm_demo.c` (one-shot semaphore publication, not a general queue) |
| Local stream framing and exact peer completion | `linux_system_engineering/02_advanced_ipc/09_ipc_mechanisms/docs/sockets_and_rpc.md` | `linux_system_engineering/02_advanced_ipc/09_ipc_mechanisms/src/10_socketpair_demo.c` (bounded NUL-delimited parent/child request/reply) |

These are educational patterns to adapt. RPC/D-Bus/TLS mentions are not evidence of a tested implementation. Do not copy source without checking its standalone signal policy, failure policy, payload limits and caller responsibilities.

## Decide and implement

1. Identify participants, process/thread relationships, trust boundaries, same-host versus network scope, byte-stream versus message requirements, payload sizes, capacity/backpressure, peer lifetime, shutdown and timeout expectations. Use those requirements, not a universal “fastest IPC” claim, to compare pipes/FIFOs, socket types, queues and shared memory.
2. Map ownership separately for creator/name, each open handle/descriptor, child and shared synchronization object. Distinguish SysV IDs from descriptors and named objects. Prefer exclusive creation when claiming a new named resource; a collision does not authorize truncation/reuse/unlink of another object. Unlink removes a name with resource-specific lifetime semantics; it is not immediate revocation of existing handles. Unwind only acquired resources after partial startup.
3. Define the protocol's invariants: bounded accumulation/framing, complete expected payload, ordering/publication, capacity and peer-failure behavior. One stream read is not a message. Handle positive short transfers, EOF/truncated frames and errors according to the actual API; apply EINTR/EAGAIN retries only when appropriate and preserve progress/deadlines. Establish SIGPIPE/EPIPE policy without silently imposing process-wide signal changes in a library. Reliable transport or a successful send is not a receiver-processing acknowledgement.
4. For shared memory, prove writer-before-reader publication and synchronization-object lifetime; shared bytes alone supply neither readiness nor mutual exclusion. A semaphore token is not mutex ownership. Do not destroy/unmap state while another participant can use it. For mmap protections/COW mechanics consult the index's Module10 reference rather than inferring physical page copying from isolated values.
5. For socket/FIFO readiness consult `linux_system_engineering/03_system_and_io/12_io_model/docs/core_knowledge.md`: nonblocking progress, stale readiness, EOF/HUP, LT/ET draining/rearm and fairness remain there. Consult `linux_system_engineering/03_system_and_io/11_time_and_timers/docs/concepts.md` for clock domains and whole-transaction versus per-operation/idle budgets. Readiness is permission to attempt progress, not completion; retries must not accidentally reset a total budget.
6. Use the target project's build system, language/ABI and ownership model. `linux-process-control` owns ordinary fork/exec/reaping/service lifecycle; if this task creates children, retain exact-child status/cleanup ownership. `linux-concurrency` owns actual threaded shared state/cancellation. Consult those skills when available and relevant, without requiring them for a simple single-domain exchange. Kernel networking/drivers are outside this userspace capability.

## Validate the chosen contract

Choose relevant checks, not every check for every API: strict target build, positive exchange/data assertions, fragmented I/O, EOF/truncated and oversized frames, capacity/backpressure, peer failure, named-object collision, publication ordering, cleanup after partial startup and bounded waits. Use fresh owned fixtures, exact child/handle tracking and external execution bounds where needed. Respect unavailable facilities and task authorization; do not install packages or alter security settings as an implicit validation step.

Report actual commands, source snapshot and outcomes, distinguishing static reasoning, synthetic fault injection, native runs and diagnostic evidence. Preserve unsupported platform/failure/scheduling limits. Passing finite educational tests does not establish a production protocol, universal durability or all-interleaving correctness.
