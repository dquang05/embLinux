---
name: linux-process-control
description: Implement, review, or debug Linux C/C++ process lifecycles, fork/exec/reaping, traditional daemons, systemd service units, and process-level signal shutdown; not general threading or socket protocol design.
---

# Linux process control

Identify process relationships, startup/completion policy, resource ownership and target constraints. Keep the workflow proportional to the task.

## Workflow

- For fork/exec/wait or inherited descriptors, read [process lifecycle](references/process-lifecycle.md). Trace exact-child reaping, status and cleanup ownership.
- For daemon or systemd design, read [services and shutdown](references/services-and-shutdown.md); distinguish unit validation from live service activation.
- For signal-driven shutdown, read the signal paragraph in [services and shutdown](references/services-and-shutdown.md). Establish notification and wakeup behavior.

Use the target project's instructions and build system. Run focused, bounded validation when authorized; report commands, evidence level, unsupported targets and untested paths. Native builds, selected runs and syntax checks establish different facts.

## References and scope

Resolve bundled references relative to the actual skill directory, including through symlinks. They do not require a learning repository or index. Read only relevant material. Distinguish POSIX, Linux/GNU and implementation-specific contracts; verify consequential or uncertain behavior against authoritative sources for the actual target. Optional educational examples require inspecting their assumptions and review status before adapting them.

Use `linux-concurrency` as the primary workflow for threads, shared state, synchronization, atomics, deadlocks and cancellation when available. Both domains matter for multithreaded fork, process-directed signals in threaded servers, and process shutdown affecting worker ownership. The complementary skill is not required for ordinary single-threaded process work. Socket protocols, unrelated filesystem/kernel work and general algorithms are outside this skill's primary scope. Do not merge skills or create one per knowledge chapter.
