---
name: linux-memory-management
description: Implement, review, or repair Linux user-space allocation ownership, size/alignment handling, mmap/munmap, COW, page protections, memory locking, residency and advice. Use for allocation/VM contracts; not shared-memory publication protocols, diagnostic-only profiling, or kernel/driver allocators.
---

# Linux memory management

Lead when the task concerns allocation or virtual-memory behavior and resource lifetime. Keep ISO C/C++, POSIX, Linux and allocator implementation assumptions distinct. Use the target project's build system and error policy.

## Workflow

1. Identify the requested behavior, target language standard, libc/kernel/ABI and memory mechanism. Map size/capacity, alignment, ownership, borrowers and release point; distinguish object lifetime from mapped address range and physical residency.
2. For heap, stack-backed or aligned storage, resizing and cleanup, read [allocation and lifetime](references/allocations.md). Check size arithmetic before allocation and preserve ownership on failure.
3. For mapping creation/teardown, file extent, private/shared behavior or COW, read [mapping contracts](references/mappings.md). Track the returned base, logical length, mapped range and backing-object lifetime separately.
4. For page protections, locks, residency or advice, read the relevant sections of [VM controls](references/vm-controls.md). Establish page geometry and the required guarantee before selecting flags; advisory success is not a performance or realtime guarantee.
5. Make the smallest authorized change that preserves these contracts. Check the actual API return convention. Unwind only resources acquired, and quiesce users before release, resize or protection changes. Verify consequential or uncertain semantics against the linked authoritative documentation for the actual target.
6. Validate applicable size boundaries, allocation failures, retained data after resizing, mapping offsets/lengths and cleanup using private, bounded fixtures. Use focused diagnostics when useful and available. Distinguish code reasoning, injected failures and native observations; no clean run proves every lifetime or interleaving correct.

Report ownership/geometry assumptions, actual checks and untested platform/failure paths. Do not infer a leak from RSS alone or infer physical COW copies from isolated values. Avoid routine execution of allocator corruption, deliberate invalid access, memory exhaustion or unsafe teaching labs.

## Boundaries and references

Resolve references relative to the actual skill directory, including through symlinks. This bundle needs no learning-repository layout or knowledge index. Optional examples must be inspected for assumptions and review limits before adapting them.

Use linux-ipc-networking, when available, for shared-memory publication, synchronization-object lifetime and peer protocols; a shared mapping alone does not establish ordering. Use linux-concurrency for actual shared-state/reclamation coordination across threads, and linux-process-control for fork/exec/reaping ownership. Add only concerns present in the task.

Use linux-debugging as the primary workflow when the deliverable is diagnostic evidence about an unexplained crash, leak or allocation peak; this skill supports a localized allocation/VM repair. File transaction durability and ordinary descriptor I/O can require linux-system-io. No complementary skill is mandatory for a simple single-domain task.

Kernel allocators, device/MMIO/DMA mappings, garbage-collector/custom-allocator architecture, NUMA/huge-page tuning and security/latency certification are outside this skill's current coverage.
