# Investigation and tool selection

1. Record symptom versus expected behavior, exact source/build/configuration, relevant ABI/libc/kernel and compiler/tool versions. Separate reported history from newly observed evidence. Identify the authorized target and choose a minimal safe owned reproduction; do not attach to unrelated processes, delete user evidence or broaden a request for diagnosis into implementation.
2. Choose the tool for the question, not for a dramatic failure. Check availability/compatibility and diagnostic access before relying on it. An unavailable tool or permission denial is an environment limitation, not evidence that the target passed. Do not implicitly install packages, alter ptrace/kernel/security policy or retry identical blocked operations indefinitely.

| Question | Tool / limitation |
| --- | --- |
| Stack, breakpoints, local state, control flow | GDB |
| Syscall activity/failure and blocking observations | strace; CPU summaries are not elapsed I/O latency |
| Visible library-call boundaries | ltrace; inlined/static/hidden calls may not appear |
| Invalid access and allocation ownership | Valgrind Memcheck |
| Observed synchronization and lock ordering | Helgrind |
| Live allocation timelines/peaks | Heaptrack/Massif |
| Source/runtime instrumentation | ASan/UBSan/TSan when compatible; startup incompatibility is not a source-bug diagnosis |

3. Use fresh source copies and the target build system; preserve source identity and original evidence. Bound wall/CPU/output/core behavior as appropriate, track owned children/descriptors/files, and inspect cleanup. Human interactive GDB requires visible terminal streams; captured execution should use batch commands. Before using any optional lab wrapper, inspect its documented inferior/supervision restrictions and forced-kill cleanup limitations. Do not execute historical corruption, recursive exhaustion, OOM or uncontrolled deadlock to match illustrative output.
