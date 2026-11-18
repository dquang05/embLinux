# VM controls

Read only the section relevant to the requested guarantee. Check page-size/range arithmetic and API-specific alignment first; byte allocations can share pages with unrelated objects.

## Protection and guards

mprotect changes protections on pages covering its range and requires a page-aligned starting address. Use pages the application owns for the purpose; aligning a small heap object's address down can affect other allocations. Check the result before treating a new protection as active; consult partial-failure semantics before assuming the old protections remain intact. A guard page protects only accesses that reach it; it cannot detect every C/C++ out-of-bounds access or make undefined behavior deterministic. See [Linux mprotect](https://man7.org/linux/man-pages/man2/mprotect.2.html) and the [POSIX partial-failure contract](https://man7.org/linux/man-pages/man3/mprotect.3p.html).

Treat protection transitions and all accesses as a coordinated lifetime design. Read/write/execute implications can be architecture-specific; request only the permissions required by the actual use, without claiming one combination provides portable isolation.

## Locking and resource policy

Successful ordinary mlock makes the covered pages resident and locks them against swapping while locked. Check results, scope and RLIMIT_MEMLOCK; on-fault modes differ from eager locking. Memory locks do not stack within a process, so overlapping library users need an ownership policy. Locks are not inherited across fork, and COW writes can introduce faults despite prior locking. See [mlock/munlock/mlockall](https://man7.org/linux/man-pages/man2/mlock.2.html).

Locking alone does not guarantee hard realtime latency or protect every copy of a secret, core dump or hibernation image. Distinguish required locking from optional best-effort optimization. Do not silently increase process limits, add capabilities or impose mlockall/munlockall on unrelated callers. Account for prefaulting, stack growth and cleanup only when the task requires those guarantees.

## Advice versus content changes

Linux madvise is not always a harmless optimization hint: MADV_DONTNEED can discard contents according to the mapping type, including zero-fill on subsequent private-anonymous access. Acceptance of access-pattern advice does not prove improved performance or future residency. See [madvise](https://man7.org/linux/man-pages/man2/madvise.2.html).

posix_madvise must preserve memory-access semantics and returns an error number directly; Linux madvise reports -1/errno. In glibc, POSIX_MADV_DONTNEED is a no-op to avoid destructive Linux semantics. Select the interface by required behavior and check the actual return convention. See [posix_madvise](https://man7.org/linux/man-pages/man3/posix_madvise.3.html).

## Residency and measurement

mincore needs a page-aligned base and one output byte per covered page; inspect bit zero. Compute that page count without overflowing a round-up expression. Its result is a snapshot that can become stale, not a guarantee about a future access. See [mincore](https://man7.org/linux/man-pages/man2/mincore.2.html).

Distinguish a cache miss, TLB miss and OS page fault; a page fault need not require disk I/O. Mapping size is not resident memory. Do not infer physical COW copies from separate process values, exact allocator state from RSS or a universal benefit from a huge-page/locality claim.

For targeted validation use small owned mappings and report actual native results, limit/permission failures and instrumentation differences. Sanitizer behavior is not native locking evidence. Never change system VM policy or run an exhaustion/corruption experiment merely to match tutorial output.
