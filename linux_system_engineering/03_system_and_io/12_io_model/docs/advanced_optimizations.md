# Advanced Optimizations & High-Performance I/O Patterns

This document covers specialized I/O optimization techniques in the Linux Kernel, tailored for high-concurrency architectures (C10K / C1000K), real-time streaming services, and memory-constrained embedded systems.

---

## 1. Direct I/O (`O_DIRECT`): Bypassing the Kernel Page Cache

### 1.1 When to Use Direct I/O
Linux Page Cache accelerates most standard applications by caching file data in RAM. Direct I/O can help in measured workloads such as these; it is not automatically faster:
1. **Custom Database / Storage Engines (MySQL InnoDB, RocksDB, PostgreSQL)**: These engines maintain specialized user-space buffer pools with customized caching and eviction algorithms (e.g., adaptive LRU). Routing through Page Cache results in **Double Caching**, wasting physical RAM.
2. **Bulk Streaming Transfers**: Streaming multi-gigabyte media files or performing raw disk imaging. Pouring these one-pass workloads through Page Cache evicts active, latency-critical pages of other applications (Page Thrashing).

### 1.2 Strict Memory Alignment Restrictions
Linux/file/filesystem-specific constraints can apply to buffer address, file
offset and transfer length. They can vary or be absent. Misaligned requests can
fail with EINVAL or fall back to buffered I/O, depending on the implementation.
Where supported, Linux statx with STATX_DIOALIGN (since 6.1, filesystem-dependent)
reports file-specific requirements; otherwise consult the target filesystem.
A 4096-byte alignment is an example assumption, not a universal discovered value.

The following **opt-in** standalone excerpt uses a private owned directory and
an exclusively created file, initializes every byte and fails safely if the
example alignment/O_DIRECT combination is unsupported. No pre-existing path is
opened, resized or unlinked. Run only in a disposable private workspace, without
privileges; no durability or performance conclusion follows.

```c
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

int main(void) {
    char directory[] = "/tmp/mod12-direct-XXXXXX";
    int dirfd = -1, fd = -1, created = 0, result = EXIT_FAILURE;
    void *buffer = NULL;
    if (mkdtemp(directory) == NULL) { perror("mkdtemp"); return result; }
    dirfd = open(directory, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (dirfd == -1) { perror("open directory"); goto cleanup; }
    fd = openat(dirfd, "sample", O_RDWR | O_CREAT | O_EXCL | O_DIRECT | O_CLOEXEC, 0600);
    if (fd == -1) { perror("openat O_DIRECT (may be unsupported)"); goto cleanup; }
    created = 1;
    int error = posix_memalign(&buffer, 4096, 4096);
    if (error != 0) { fprintf(stderr, "posix_memalign: %s\n", strerror(error)); goto cleanup; }
    memset(buffer, 'D', 4096);
    ssize_t n;
    do { n = write(fd, buffer, 4096); } while (n == -1 && errno == EINTR);
    /* A short direct write can alter alignment requirements for a continuation;
       this finite lab diagnoses failure instead of blindly retrying the tail. */
    if (n != 4096) {
        if (n == -1) perror("write O_DIRECT (alignment/support may differ)");
        else fprintf(stderr, "Unexpected short O_DIRECT write\n");
        goto cleanup;
    }
    unsigned char observed[4096];
    /* Read through a separate buffered handle after the direct operation ends. */
    if (close(fd) == -1) { fd = -1; perror("close direct file"); goto cleanup; }
    fd = -1;
    fd = openat(dirfd, "sample", O_RDONLY | O_CLOEXEC);
    if (fd == -1) { perror("openat verification"); goto cleanup; }
    size_t used = 0;
    while (used < sizeof(observed)) {
        n = read(fd, observed + used, sizeof(observed)-used);
        if (n == -1 && errno == EINTR) continue;
        if (n <= 0) { fprintf(stderr, "Verification read failed/EOF\n"); goto cleanup; }
        used += (size_t)n;
    }
    if (memcmp(buffer, observed, sizeof(observed)) != 0) {
        fprintf(stderr, "Verification mismatch\n"); goto cleanup;
    }
    result = EXIT_SUCCESS;
cleanup:
    free(buffer);
    if (fd != -1 && close(fd) == -1) { perror("close file"); result = EXIT_FAILURE; }
    if (created && unlinkat(dirfd, "sample", 0) == -1) { perror("unlinkat"); result = EXIT_FAILURE; }
    if (dirfd != -1 && close(dirfd) == -1) { perror("close directory"); result = EXIT_FAILURE; }
    if (rmdir(directory) == -1) { perror("rmdir"); result = EXIT_FAILURE; }
    return result;
}
```

---

## 2. Fine-Grained Asynchronous Flushing: `sync_file_range()`

Standard `fsync()` blocks the calling thread while synchronously writing all dirty data and metadata to disk, with latency depending on device, filesystem, outstanding work and configuration.

Linux provides `sync_file_range()` for fine-grained flushing of specific byte intervals:
```c
#define _GNU_SOURCE
#include <fcntl.h>

int sync_file_range(int fd, off_t offset, off_t nbytes, unsigned int flags);
```

### Control Flags
- `SYNC_FILE_RANGE_WRITE`: Initiates writeout of dirty pages in `[offset, offset + nbytes]` but may block, for example on request-queue limits; it is not a guaranteed nonblocking call.
- `SYNC_FILE_RANGE_WAIT_BEFORE`: Waits for previously queued write operations on this byte range to complete before initiating a new write.
- `SYNC_FILE_RANGE_WAIT_AFTER`: Waits for newly scheduled write operations to fully complete.

> [!TIP]
> **Sliding Flush for Embedded Dashcams & Video Recorders:**
> Range writeback may smooth a measured workload, but cannot promise no stalls or frame drops. It does not synchronize all metadata or volatile device caches and is not a replacement for fsync/fdatasync durability. Filesystem/platform behavior and all return values matter.

---

## 3. Active Kernel Cache Management: `posix_fadvise()`

Embedded targets often operate with constrained RAM (128MB to 512MB). Streaming can put pressure on the page cache; cache use alone does not imply OOM, and advice cannot guarantee prevention.

Applications use `posix_fadvise()` to guide kernel caching behavior:
```c
#include <fcntl.h>

int posix_fadvise(int fd, off_t offset, off_t len, int advice);
```
- **`POSIX_FADV_DONTNEED`**: Informs the kernel that pages in this range will **not be accessed again**. This is advisory: Linux attempts to discard eligible pages. Partial pages and dirty/unwritten pages need special care; eviction is not guaranteed.
- **`POSIX_FADV_SEQUENTIAL`**: On Linux this commonly increases (documented as doubling) the read-ahead window, subject to filesystem behavior; not a portable mandated effect.
- **`POSIX_FADV_WILLNEED`**: Advises prefetch; resource limits and filesystem behavior can reduce or ignore the request. Check the direct error-number return from posix_fadvise.

---

## 4. Vectored I/O (Scatter-Gather: `readv` & `writev`)

Vectored I/O lets one call describe disjoint header/payload buffers, avoiding an
application concatenation buffer. One call is not necessarily a complete transfer.
The following pseudocode advances private iovec copies after positive short
writes (skip zero-length entries before calling):

```text
while unconsumed iovecs remain:
    n = writev(fd, remaining_iovecs)
    if n < 0 and errno == EINTR: retry
    if n < 0 and errno is EAGAIN/EWOULDBLOCK:
        retain remaining_iovecs; resume on writable readiness under a deadline
    else if n <= 0: fail (zero progress is an error)
    else:
        remove fully consumed entries
        advance the next entry's base/length by any partially consumed bytes
```

readv can likewise fill only part of the described buffers. Check returned byte
counts, EOF and errors. Pipe/FIFO writes no larger than PIPE_BUF have the relevant
noninterleaving guarantee; larger writes may interleave and nonblocking writes
can be short. Respect descriptor-specific atomicity contracts (including regular
files), and do not infer message boundaries for a stream socket. A protocol still
needs framing and application ownership; retries are separate calls.

---

## 5. Zero-Copy Transfers: `sendfile()` and `splice()`

When streaming static files over network sockets:
- **Traditional Model**: `read(disk_fd, buf) -> write(socket_fd, buf)` moves data through an application buffer, normally requiring a kernel-to-user and user-to-kernel transfer. Device/internal copies are a separate matter.
- **Zero-Copy Model (`sendfile`)**:
  ```c
  #include <sys/sendfile.h>
  ssize_t sendfile(int out_fd, int in_fd, off_t *offset, size_t count);
  ```
  sendfile avoids the application-buffer round trip. Exact physical copies, DMA paths and performance depend on filesystem, kernel and hardware; no fixed copy count is promised. Check short transfers, EAGAIN/EINTR and errors, and retain the buffer/file lifetime required by the API.

---

## 6. Starvation Prevention in Edge-Triggered Mode (`EPOLLET`)

With edge triggering, service until EAGAIN **or** retain known-ready work in an application queue. Old unread bytes alone need not cause another event; additional writes can notify without an entirely empty-to-nonempty transition.

### The Starvation Vulnerability:
If a client sends an unending data stream (e.g., continuous bulk upload), the thread remains stuck in the `while (read)` loop, starving thousands of other connected clients.

### Architectural Solution: User-Space Ready Queue & Round-Robin Budget
1. Impose a maximum byte quota per iteration (e.g., 64KB per socket).
2. If more data remains after consuming 64KB (i.e., not yet `EAGAIN`), do not continue reading immediately; append the descriptor to a user-space Ready Queue.
3. Service other ready sockets in a round-robin schedule.
4. On the next event loop iteration, call `epoll_wait(timeout = 0)` to poll new events, then continue draining backlog descriptors.

---

## 7. Multi-Threaded Event Loop with `EPOLLONESHOT`

Multiple workers still need an application policy for connection state, buffers,
close, and ownership. `EPOLLONESHOT` disables **one registration** after notification
until EPOLL_CTL_MOD rearms it. It is not a mutex, does not cover other users or
duplicate registrations, and does not universally eliminate every herd/race.

### The `EPOLLONESHOT` Primitive
- The current owner finishes or safely retains its I/O/state before handing off.
- Rearm the intended registration with checked EPOLL_CTL_MOD; coordinate rearm,
  close and object lifetime so another owner cannot access freed state.
- Duplicate descriptors for one open file description can have distinct registrations.
  See Module 05 for locking/ownership fundamentals; this is not a thread-pool implementation.

```c
struct epoll_event ev = {0};
ev.events = EPOLLIN | EPOLLET | EPOLLONESHOT;
ev.data.fd = client_fd;
if (epoll_ctl(epfd, EPOLL_CTL_MOD, client_fd, &ev) == -1) {
    /* report failure and retire the owned registration/connection state */
}
```

---

## 8. Open File Description Semantics in `epoll`

Registration identity combines the **descriptor number and open file description**.
`dup`/`fork` references can keep an OFD alive; duplicated numbers can be registered
separately with different masks/data. Closing one fd does not necessarily remove
its registration while other OFD references survive. Explicit EPOLL_CTL_DEL before
closing the registered fd avoids that ambiguity; check its result. Automatic
removal occurs when the relevant OFD references are all closed. A saved data.fd
can name a closed or reused number: do not dereference stale application state
or blindly dispatch using an old numeric value. Event-batch and object lifetimes
still require an ownership policy.

## Contracts

[open/O_DIRECT](https://man7.org/linux/man-pages/man2/open.2.html),
[posix_memalign](https://man7.org/linux/man-pages/man3/posix_memalign.3.html),
[sync_file_range](https://man7.org/linux/man-pages/man2/sync_file_range.2.html),
[posix_fadvise](https://man7.org/linux/man-pages/man2/posix_fadvise.2.html),
[readv/writev](https://man7.org/linux/man-pages/man2/readv.2.html),
[sendfile](https://man7.org/linux/man-pages/man2/sendfile.2.html),
[epoll](https://man7.org/linux/man-pages/man7/epoll.7.html),
[epoll_ctl](https://man7.org/linux/man-pages/man2/epoll_ctl.2.html).
