# Core Concepts: I/O Systems & Linux I/O Models

## Reading Limits
- **OS.txt**: Chapter 12 (I/O Systems) from line **32352** to **34430**.
- **Syntax.txt**: Chapter 13 (File I/O Buffering) from line **13997** to **14950**.
- **Syntax.txt**: Chapter 63 (Alternative I/O Models) from line **70175** to **72800**.

---

This document synthesizes core concepts of **I/O Systems and Models** spanning foundational Operating System theory (OSC) to concrete Linux Kernel implementations (TLPI). The content is structured into two tiers: **Core Foundations** required for every Embedded/Systems Engineer, and **Advanced Optimizations** for high-concurrency (C10K/C1000K) and real-time streaming services.

---

## 1. Core Foundations
Essential principles required for system programming, file operations, and networking in Linux.

👉 **Detailed Guide: [core_knowledge.md](core_knowledge.md)**

**Key Takeaways:**
- Hardware busy polling, interrupts and DMA have architecture/device-specific costs; MMIO is not arbitrary portable pointer access.
- Distinguish FILE streams, descriptor operations, pipe/socket buffers, and regular-file page cache. Flush may block/fail; it is not a durability barrier.
- fsync/fdatasync and O_SYNC/O_DSYNC have distinct synchronization scopes. File sync does not by itself persist its parent directory entry.
- Blocking/nonblocking syscalls, readiness notification and asynchronous completion are different models. Current glibc POSIX AIO uses helper threads; io_uring is a separate kernel API.
- select/poll report regular-file readiness conventionally; epoll usually rejects those registrations. Readiness can mean data, EOF or error and does not reserve a complete transfer. Check SO_ERROR after nonblocking-connect completion readiness.
- select rebuilds fd_set/timeval and checks FD_SETSIZE; poll separates requested events from returned flags including HUP/ERR/NVAL. epoll has persistent interests, with operation/workload-dependent cost and finite resource limits, not universal O(1) or “always faster”.
- LT can repeat while ready. ET old unread data alone need not re-notify; drain nonblocking to EAGAIN or retain application-ready work. Additional writes may notify while old bytes remain.
- Atomic mask/wait operations need block-before-check discipline. Handler notification pipes need checked nonblocking setup and bounded failure/loss handling.

---

## 2. Advanced Optimizations & High-Performance Patterns

👉 **Detailed Guide: [advanced_optimizations.md](advanced_optimizations.md)**

**Key Takeaways:**
- O_DIRECT support/alignment are file/filesystem/kernel-specific; STATX_DIOALIGN can help where supported. Misalignment may fail or fall back; 4096 is not universal.
- sync_file_range initiates/runs range writeback and can block; it is not a comprehensive durability primitive or a frame-drop guarantee.
- posix_fadvise is advice, not immediate eviction or OOM prevention. Dirty/partial pages and filesystem support matter.
- writev/readv reduce application concatenation, but returned byte counts can be short. Pipe atomicity, stream framing and completion are separate contracts.
- sendfile avoids the application buffer; it does not promise a universal DMA path or physical copy count.
- Byte quotas and retained-ready queues can bound ET work per turn without forgetting unread data.
- EPOLLONESHOT disables a registration until checked rearm; it is not application-wide mutual exclusion.
- Epoll keys include fd number plus OFD; duplicate references, DEL, close and stale event data require explicit lifetime management.

## Prerequisites and example scope

[Module 03 descriptor basics](../../../01_foundation/03_file_system/docs/2_universal_io.md),
[Module 07 signal rules](../../../02_advanced_ipc/07_signal/docs/concepts.md),
[Module 09 byte streams and IPC lifetime](../../../02_advanced_ipc/09_ipc_mechanisms/docs/pipes.md),
and [Module 11 clocks/deadlines](../../11_time_and_timers/docs/concepts.md)
provide related foundations; their learning objectives remain in those modules.
The four existing programs are finite applications of readiness/progress rules,
not implementations of every documented advanced technique. See the [review history and limitations](../../../review-status.md); review is not exhaustive verification.
