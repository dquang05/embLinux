---
name: linux-debugging
description: Investigate Linux user-space crashes, hangs, syscall or library-call behavior, memory leaks, allocation peaks, and synchronization warnings using bounded GDB, tracing, Valgrind or Heaptrack evidence; not prose edits, kernel/driver debugging, unbounded fault experiments, or a claim that clean tool output proves correctness.
---

# Linux debugging and diagnostic evidence

Lead the investigation when the deliverable is reproducible diagnostic evidence, tool choice or interpretation. For an already localized synchronization repair use `linux-concurrency`; process lifecycle repair uses `linux-process-control`; framing/publication repair uses `linux-ipc-networking`, when available. Supporting diagnostics do not automatically become the primary workflow for ordinary source implementation. Diagnosis-only work does not authorize source corrections.

## Workflow

1. Establish the symptom, authorized target and evidence needed. Read [investigation and tool selection](references/investigation.md) before running diagnostics.
2. Use a minimal owned reproduction and bounded execution. Preserve source identity, original evidence and cleanup ownership. Optional learning labs must be inspected before execution; historical faults are not production templates or authorization for experiments.
3. Read [evidence interpretation](references/evidence.md) for the collected tool output; distinguish target outcomes from tool/environment failures.
4. For an authorized repair, apply its domain invariants and repeat the smallest relevant check on final source. Diagnosis-only tasks produce evidence and proposed next steps without source corrections.

## References

Resolve bundled references relative to the actual skill directory, including through symlinks. They do not require a learning repository or index. Read only relevant material. Distinguish POSIX, Linux/GNU and implementation-specific contracts; verify consequential or uncertain behavior against authoritative sources for the actual target. Optional educational examples require inspecting their assumptions and review status before adapting them.
