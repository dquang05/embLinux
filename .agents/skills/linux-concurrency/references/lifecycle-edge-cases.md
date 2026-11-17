# Lifecycle and boundary cases

These are scoped engineering checks, not a proof of correctness. Verify consequential or uncertain contracts against authoritative sources for the actual target.

Select relevant knowledge-base material and check critical contracts against authoritative API/language sources. Distinguish ISO C/C++ memory rules, POSIX requirements, Linux behavior and implementation assumptions. For C++ integrations, account for RAII, exceptions and object lifetimes across thread boundaries; do not assume POSIX cancellation behaves like ordinary C++ exception handling.

Review `pthread_create()`, `pthread_join()`, `pthread_detach()`, partial startup, shutdown and cleanup paths. Check each API's actual return contract: many pthread operations return error numbers directly rather than setting errno. A failed join does not establish termination; do not read worker results or destroy shared synchronization objects on that assumption. Distinguish intentional whole-process failure from cooperative shutdown; avoid introducing a shutdown framework without a task requirement.

Consider cancellation, signals and multithreaded fork only when relevant. Deferred cancellation still needs resource/invariant cleanup; condition waits reacquire their mutex before cancellation cleanup. Signal masks are per-thread and process-directed delivery is not broadcast. In a multithreaded fork child only the caller survives, with applicable async-signal-safe restrictions until exec; atfork is not a universal inherited-lock repair.
