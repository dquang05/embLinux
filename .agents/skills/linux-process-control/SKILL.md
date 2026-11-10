---
name: linux-process-control
description: Implement, review, or debug Linux C/C++ process lifecycles, fork/exec/reaping, traditional daemons, systemd service units, and process-level signal shutdown; not general threading or socket protocol design.
---

# Linux process control

Identify process relationships, startup/completion policy, resource ownership and the target project's constraints. Keep the workflow proportional to the task; distinguish POSIX contracts, Linux behavior, systemd policy and historical daemon conventions.

## Locate relevant knowledge

The skill location, knowledge base and target project are distinct. Resolve the actual `SKILL.md` path, following symlinks when accessible (for example with `realpath`). For the canonical layout `<embLinux-root>/.agents/skills/linux-process-control/SKILL.md`, ascend from the resolved skill directory through `skills` and `.agents` to `<embLinux-root>`, then open `linux_system_engineering/knowledge-index.md`. Confirm that layout and access; never infer the knowledge base from the target project's working directory.

Read the index's current review status for each selected module. Reviewed material is not exhaustively verified; not-reviewed material is provisional and must not silently become authoritative guidance. Select only relevant documents/examples: process creation and ownership in `04_process`, daemon/service lifecycle in `06_systemd_and_daemons`, signal details in `07_signal` when needed. These are discovery names, not fixed status assertions. Verify important or uncertain contracts against authoritative API sources.

If canonical resolution, layout or sandbox access fails, disclose the unavailable source, do not substitute similarly named target-project files, and do not claim it was read. Continue from independently available knowledge where appropriate, checking uncertain contracts. Knowledge-base access is not an unconditional prerequisite for useful work.

## Perform the task

- **Process creation:** trace fork/exec relationships, exact-child wait/reaping, inherited descriptors, exit status and cleanup ownership. Check actual API return contracts, applicable EINTR/EOF/partial-I/O behavior, and failure paths; successful launch is not continuing health.
- **Traditional daemonization:** examine sessions/controlling terminals, startup-status reporting, cwd/umask, inherited and standard descriptors, logging and cooperative shutdown. Explain which detachment steps are conventions or application policies; do not claim single-fork session leadership prevents all later terminal acquisition. Bound tests and track descendants that escape the original process group.
- **systemd services:** prefer foreground execution with a matching Type and main-process model. Review readiness versus executable invocation, ordering versus dependency activation, restart/exit status, termination/timeouts and stream/journal assumptions. Distinguish non-installing unit verification from real manager behavior. Do not infer authorization to install/activate services from unit design or review work.
- **Signals and lifecycle:** distinguish disposition from per-thread masks; check inherited masks, async-signal safety, EINTR and shutdown wakeups. A flag does not wake arbitrary blocking I/O, and standard signals may coalesce. For multithreaded signal delivery or fork, coordinate process ownership with thread-state constraints rather than assuming handlers or atfork repair inherited locks.

Use the target project's instructions and build system. Run focused, bounded validation when authorized; report commands, evidence level, unsupported targets and untested paths. Native builds, selected runs and syntax checks establish different facts.

## Ownership boundaries

Use `linux-concurrency` as the primary workflow for threads, shared state, synchronization, atomics, deadlocks and cancellation when available. Both domains matter for multithreaded fork, process-directed signals in threaded servers, and process shutdown affecting worker ownership. The complementary skill is not required for ordinary single-threaded process work. Socket protocols, unrelated filesystem/kernel work and general algorithms are outside this skill's primary scope. Do not merge skills or create one per knowledge chapter.
