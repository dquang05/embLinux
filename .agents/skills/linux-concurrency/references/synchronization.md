# Synchronization contracts

These are scoped engineering checks, not a proof of correctness. Verify consequential or uncertain contracts against authoritative sources for the actual target.

Trace conflicting accesses and synchronization relationships. C/C++ data races cause undefined behavior, not merely lost increments; a matching result proves nothing. Choose atomics and memory orders only with justified ordering relationships. Fences do not repair racy ordinary accesses or instantly broadcast every update; cache coherence is not software synchronization.

Check mutex ownership, critical sections, lock ordering and deadlock risks under the actual resource model. Semaphores can support mutual exclusion but do not have mutex ownership semantics. Condition waits require a predicate protected by the associated mutex, checked in a loop after reacquisition; a wakeup does not guarantee the predicate is true.
