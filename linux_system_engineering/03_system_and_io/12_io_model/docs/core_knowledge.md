# Core Knowledge: I/O Systems & Linux I/O Models

This document outlines the essential concepts that every Embedded Linux and Systems Engineer must master when designing high-performance I/O applications, network daemons, and low-latency device interfaces.

---

## 1. Hardware I/O Foundations & Coordination Mechanisms

Every computer system balances two fundamental workloads: **Computation** and **Input/Output (I/O)**. In modern network servers, databases, and embedded edge devices, I/O latency and throughput dominate overall application performance.

### 1.1 CPU - Device Controller Communication: Port I/O vs. Memory-Mapped I/O (MMIO)
- **Port I/O (Isolated I/O)**: The CPU uses dedicated machine instructions (e.g., `in` and `out` on x86 architectures) to address a distinct hardware I/O port address space separate from physical RAM.
- **Memory-Mapped I/O (MMIO - Modern Standard)**:
  - Device controller registers are mapped directly into physical system memory address space.
  - The CPU accesses device registers through an architecture-specific mapped interface. Driver accessors, ordering/barriers and device rules matter; arbitrary user-space pointer dereferencing is not a portable MMIO recipe.
- **Four Standard Registers of a Device Controller**:
  1. `data-in`: Read by the host to receive input data from the hardware.
  2. `data-out`: Written by the host to transmit output data to the hardware.
  3. `status`: Read by the host to inspect flags (`busy`, `command-ready`, `error`).
  4. `control`: Written by the host to issue commands, set duplex mode, or configure device parameters.

### 1.2 Three I/O Coordination Mechanisms
| Mechanism | Coordination | Costs and qualifications |
| --- | --- | --- |
| Hardware busy polling | Repeated device-status reads | Consumes CPU; detection latency depends on polling/access cost, never universally zero |
| Interrupt-driven I/O | Device interrupts, deferred work as appropriate | Interrupt/deferred-work architecture and NAPI policies depend on device/kernel |
| DMA | Device/controller moves data to/from memory | CPU still configures transfers and handles completion/coherency; number of interrupts is not universally one |

---

## 2. Linux Two-Tier Buffering Architecture

The following diagram is for **buffered regular-file I/O through a libc stream**. Direct `read`/`write` bypass libc buffering. Pipes use kernel pipe buffers; sockets use transport buffers, not this disk page-cache pipeline. `FILE *` is a stream wrapper, while an fd names an open file description.

```
+--------------------------------------------------------------------+
| User Space: Standard C Library (stdio) Buffering                   |
| Functions: printf(), fprintf(), fputs(), fread(), fwrite()         |
| Managed by: glibc (FILE* structure allocated in heap / memory)     |
+---------------------------------+----------------------------------+
                                  | System Calls: read(), write()
                                  v
+--------------------------------------------------------------------+
| Kernel Space: Buffer Cache (Page Cache)                            |
| Managed by: Linux Kernel (RAM pages, Dirty Page tracking)          |
+---------------------------------+----------------------------------+
                                  | Disk I/O: pdflush / flusher / fsync
                                  v
+--------------------------------------------------------------------+
| Physical Storage: NVMe / SSD / Flash NAND / HDD                    |
+--------------------------------------------------------------------+
```

### 2.1 User-Space Buffering (`stdio`)
- **Primary Goal**: Reduce syscall transitions by aggregating small I/O operations into larger contiguous blocks.
- **Three Buffering Modes (`setvbuf`)**:
  - `_IONBF` (Unbuffered): Operations are immediately passed to system calls (Default for `stderr`).
  - `_IOLBF` (Line-buffered): Data is buffered until a newline `\n` is encountered or buffer capacity is reached (Default for terminal `stdout`).
  - `_IOFBF` (Fully-buffered): May flush at capacity, on checked `fflush`/`fclose`, or normal `exit`; it is typically used for nonterminal streams. Exact sizes/defaults depend on the implementation.
- **Core Functions**:
  - `setvbuf(FILE *stream, char *buf, int mode, size_t size)`: Configures buffering; must be invoked before any I/O on the stream.
  - `fflush(FILE *stream)`: Submits buffered stream output to its underlying descriptor (may block/fail); only a buffered regular file normally enters the page cache. It is not a persistence barrier.
  - `fileno(FILE *stream)`: Borrows the underlying descriptor (`fd`); it does not duplicate it. Do not independently close it while the stream owns it.
  - `fdopen(int fd, const char *mode)`: Creates a `FILE*` wrapper without duplicating the descriptor. On success `fclose()` closes it; on failure the caller still owns the fd. Modes must be compatible with the descriptor.
- **Mixed-handle pitfall**: For fully buffered redirected stdout, `printf("A\n"); write(STDOUT_FILENO, "B\n", 2);` can appear to produce B then A, but uncoordinated stream/descriptor access is not a portable output-order contract. Coordinate linked handles before switching; input/positioned streams have additional positioning rules.

A deterministic standalone output fragment (inside `main`, with `<stdio.h>`, `<unistd.h>`, `<errno.h>` included) uses checked stream flush before descriptor output. It assumes no other writer/repositioning and leaves stdout ownership with the runtime:

```c
if (printf("A\n") < 0 || fflush(stdout) == EOF) return 1;
const char bytes[] = "B\n";
size_t sent = 0;
while (sent < sizeof(bytes) - 1) {
    ssize_t n = write(STDOUT_FILENO, bytes + sent, sizeof(bytes) - 1 - sent);
    if (n == -1 && errno == EINTR) continue;
    if (n <= 0) return 1;
    sent += (size_t)n;
}
```

On success the fragment submits A then B; flushing is not a storage persistence barrier. Prefer using one I/O interface per stream where possible. See [GNU libc linked channels](https://sourceware.org/glibc/manual/2.26/html_node/Linked-Channels.html), [fdopen(3)](https://man7.org/linux/man-pages/man3/fdopen.3.html) and the [early FILE/fd bridge](../../../01_foundation/03_file_system/docs/2_universal_io.md).

### 2.2 Kernel-Space Buffering (Page Cache)
- A buffered regular-file write commonly dirties page-cache pages, but may block for allocation, throttling, writeback or synchronization. Positive short writes and errors remain possible; return does not by itself imply storage durability.
- Kernel flusher/writeback policies depend on configuration, filesystem and pressure; no fixed latency follows from this overview.

---

## 3. Storage Synchronization: Data Integrity vs. File Integrity

POSIX and Linux distinguish two levels of persistence guarantees when writing to persistent storage:
1. **Synchronized I/O Data Integrity**: Ensures that the file's data bytes and the *minimum essential metadata required to retrieve that data* (e.g., file size, block/extent pointers) are committed to physical media. Metadata unnecessary for subsequent retrieval need not be synchronized.
2. **Synchronized I/O File Integrity**: Synchronizes file data and associated file metadata (including timestamps), subject to filesystem/device contracts and checked error results. This is not a guarantee for every filesystem object.

### 3.1 Comparison of Synchronization APIs
| API / Flag | Scope | Integrity Level | Execution Behavior |
| :--- | :--- | :--- | :--- |
| **`fsync(fd)`** | Single file | **File Integrity** | Blocks until all file data and full inode metadata are persisted to media. |
| **`fdatasync(fd)`** | Single file | **Data Integrity** | Synchronizes data plus retrieval-critical metadata (for example an updated file size); no universal hardware-latency saving. |
| **`sync()`** | Entire OS | System-wide | Linux waits for system-wide filesystem data/metadata writeback; POSIX historically permits merely scheduling. Avoid a global sync experiment here. |
| **`O_SYNC`** | Open flag | **File Integrity** | Writes have synchronized file-integrity completion semantics; not necessarily a literal fsync call. |
| **`O_DSYNC`** | Open flag | **Data Integrity** | Writes have synchronized data-integrity completion semantics; not necessarily a literal fdatasync call. |

A successful file `fsync` does not necessarily persist its directory entry. Where creation/rename durability is required, synchronize the appropriate parent directory separately and check errors; filesystem/device guarantees still matter. Neither API justifies a universal disk-seek or power-loss claim.

---

## 4. The Four Canonical I/O Models

```
1. Blocking I/O:
   Process ---> [ System Call: read() ] ---------------------> (Sleep in Wait Queue)
                                                                       | Data arrives
   Process <--- [ Return with data     ] <---------------------+ (Wake up)

2. Non-blocking I/O:
   Process ---> [ System Call: read() ] ---> Data ready? NO ---> Returns EAGAIN immediately.
   Process ---> [ System Call: read() ] ---> Data ready? YES --> Copies data & returns.

3. I/O Multiplexing (select / poll / epoll):
   Process ---> [ epoll_wait()        ] ---------------------> (Sleep until ANY fd is ready)
                                                                       | FD ready
   Process <--- [ Returns ready FDs    ] <---------------------+ (Wake up)
   Process ---> [ read(fd)            ] ---------------------> Nonblocking read if the application configured that mode; readiness itself does not change flags.

4. Asynchronous I/O (POSIX AIO / io_uring):
   Process ---> [ aio_read()          ] ---> Request submitted (check submission result).
   Process continues other execution...
   Process <--- [ Signal / Completion  ] <--- Completion result reports bytes/error; success is not inferred from submission.
```

POSIX AIO is an asynchronous **completion API**; the current Linux/glibc implementation uses user-space helper threads. Linux io_uring is a distinct kernel submission/completion interface. Check submission and completion separately. These differ from readiness notification, after which the application still performs I/O. No io_uring example is required here.

---

## 5. File Descriptor Readiness Semantics

According to SUSv3: A file descriptor is considered **Ready** if an I/O operation on it **will not block**, regardless of whether data is actually transferred.

- **Regular Files**: select/poll conventionally report immediate readiness, including at EOF; this does not guarantee cache residency or low storage latency. Linux epoll generally rejects regular-file registration with `EPERM`. Choose the API by object type; readiness APIs are not disk-completion interfaces.
- **Sockets and Pipes**:
  - **Readable (`POLLIN` / `EPOLLIN`)**:
    - Data is present in the socket receive buffer.
    - A listening socket can have a pending connection; readiness can become stale, so nonblocking accept/I/O needs EAGAIN handling.
    - After peer write shutdown/close, queued bytes remain readable before read returns zero. A pipe reaches EOF after all writer references close **and** buffered bytes are exhausted. HUP and data may coexist.
  - **Writable (`POLLOUT` / `EPOLLOUT`)**:
    - Sufficient space exists in the socket send buffer.
    - A nonblocking connect has reached a completion/error condition; inspect `getsockopt(SOL_SOCKET, SO_ERROR)` before declaring success.
  - **Hangup & Errors**:
    - `POLLRDHUP` / `EPOLLRDHUP` (Linux 2.6.17+): Peer closed connection or shut down writing.
    - `POLLHUP` / `EPOLLHUP`: Hangup occurred on the channel.
    - `POLLERR` / `EPOLLERR`: Asynchronous error condition detected (e.g., TCP RST).

Readiness is an observation, not reserved data/capacity: another consumer or a state change can invalidate it. Writable readiness does not promise an entire large write; handle short progress, EAGAIN, EINTR and errors. Even readiness-driven nonblocking syscalls are synchronous calls, not asynchronous completions.

---

## 6. Comparing `select()`, `poll()`, and `epoll()`

### 6.1 Architectural Differences
| Feature | `select()` | `poll()` | `epoll()` |
| :--- | :--- | :--- | :--- |
| **Max Descriptors** | Capped by `FD_SETSIZE` (1024) | Dynamic array, bounded by process/system limits | Bounded by descriptor/watch/memory limits |
| **Data Structure** | Bitmasks (`fd_set`) | Array of `struct pollfd` | Red-Black Tree + Ready Doubly Linked List |
| **Parameter Passing**| Value-result (overwritten by kernel; requires loop re-initialization) | Separate `events` (in) and `revents` (out) | Configured once via `epoll_ctl()`; wait via `epoll_wait()` |
| **Time Complexity** | $\mathcal{O}(N)$ (scans 0 to `max_fd`) | $\mathcal{O}(N)$ (scans input array) | Persistent interests; costs depend on operation and ready set |
| **Notification Mode**| Level-Triggered only | Level-Triggered only | Both Level-Triggered and Edge-Triggered |
| **Invalid FD Report**| Returns `-1` with `EBADF` | Flags `POLLNVAL` on exact element | Depends on duplicate OFD references; explicit DEL may be needed |

### 6.2 Why `select()` and `poll()` Fail to Scale (The C10K Bottleneck)
1. **Memory Copy Overhead**: Every call transfers data structures describing all $N$ descriptors from user space to kernel space and back.
2. **Kernel Iteration Cost**: The kernel must traverse all $N$ descriptors to register with wait queues and poll device states.
3. **User-Space Scanning Overhead**: After the call returns, user space must loop over all $N$ descriptors to test which ones are ready.
$\rightarrow$ Scanning many idle descriptors can matter, but a descriptor count does not imply a CPU percentage. epoll avoids resubmitting/scanning the complete interest list per wait; registration, ready-event delivery and user dispatch have different costs. Workload, ready fraction, churn and implementation matter; epoll is not always faster.

---

## 7. The Linux `epoll` API

`epoll` can scale well with many mostly idle descriptors by **recording an in-kernel Interest List across calls**, dispatching only ready descriptors via a dedicated **Ready List**.

### 7.1 Core System Calls
```c
#include <sys/epoll.h>

// 1. Create an epoll instance (returns an epoll file descriptor)
int epoll_create1(int flags); // Recommended flag: EPOLL_CLOEXEC

// 2. Add, modify, or remove descriptors in the Interest List
int epoll_ctl(int epfd, int op, int fd, struct epoll_event *event);
// op: EPOLL_CTL_ADD, EPOLL_CTL_MOD, EPOLL_CTL_DEL

// 3. Block waiting for I/O events from the Ready List
int epoll_wait(int epfd, struct epoll_event *events, int maxevents, int timeout);
```

### 7.2 Event Structures
```c
struct epoll_event {
    uint32_t     events;  /* Event bitmask: EPOLLIN, EPOLLOUT, EPOLLET, EPOLLONESHOT... */
    epoll_data_t data;    /* User data union */
};

typedef union epoll_data {
    void        *ptr;     /* Pointer to custom connection context struct */
    int          fd;      /* File descriptor */
    uint32_t     u32;
    uint64_t     u64;
} epoll_data_t;
```

---

## 8. Level-Triggered (LT) vs. Edge-Triggered (ET)

Understanding this distinction is critical for robust server architecture:

```
Scenario: 100 bytes of data arrive at a socket. The application reads only 20 bytes.
- Level-Triggered (Default):
  Kernel check: "80 bytes remain in buffer" -> Next epoll_wait() immediately returns READY again.
- Edge-Triggered (EPOLLET):
  Old unread bytes alone do not guarantee another event. A wait may time out
  or stall if the application forgets that the descriptor remains ready.
  Additional activity (including writes while data remains) may notify again.
```

### 8.1 The Canonical Non-Blocking Edge-Triggered Loop Pattern
A common robust `EPOLLET` policy is:
1. Configure data descriptors for nonblocking I/O so draining cannot stall the dispatcher.
2. Service until EAGAIN/EWOULDBLOCK or retain application-ready state for later service. With byte quotas, keep undrained descriptors in a ready queue; do not simply wait for a new edge. Stop write service when the application output queue is empty.

```c
// Canonical read loop for EPOLLET:
while (1) {
    ssize_t bytes_read = read(fd, buf, sizeof(buf));
    if (bytes_read == -1) {
        if (errno == EAGAIN || errno == EWOULDBLOCK) {
            // All available kernel buffer data drained; safe to resume epoll_wait()
            break;
        }
        if (errno == EINTR) continue;
        perror("read error");
        close(fd); /* Also retire its registration/application state. */
        break;
    } else if (bytes_read == 0) {
        // Peer disconnected cleanly (EOF)
        close(fd);
        break;
    }
    // Process the received 'bytes_read' payload...
}
```

---

## 9. Signal and I/O Synchronization (Self-Pipe Trick & Atomic APIs)

### 9.1 The Classic Signal Race Condition
When an application monitors both signals (`SIGINT`, `SIGTERM`) and I/O descriptors:
- If a signal arrives *after* checking a termination flag but *before* calling `select()` / `epoll_wait()`, the call blocks indefinitely and the signal event is lost.

### 9.2 Atomic Waiting Primitives (`pselect`, `ppoll`, `epoll_pwait`)
Keep managed signals blocked **before** checking shared notification state. Build
a wait mask that permits the desired delivery. `pselect`, `ppoll` or `epoll_pwait`
atomically installs that temporary mask during its wait and restores the old
mask on return. Recheck state after EINTR; an unrelated signal is not evidence of
the event being awaited. Installing a handler alone does not unblock a signal.
Threaded applications need a deliberate per-thread mask policy.

```c
int epoll_pwait(int epfd, struct epoll_event *events, int maxevents,
                int timeout, const sigset_t *sigmask);
```

### 9.3 The Self-Pipe Trick (and `signalfd`)

A plain `pipe(pfd)` is blocking. Before exposing its write end to a handler, set
**both** ends nonblocking with checked F_GETFL/F_SETFL preserving flags, and set
close-on-exec with checked F_GETFD/F_SETFD (or Linux pipe2 with O_NONBLOCK and
O_CLOEXEC). Keep descriptor ownership stable while handlers can run.

The handler saves errno, sets a small sig_atomic_t state flag and attempts one
bounded async-signal-safe write. A full pipe (EAGAIN) must never block/retry in
the handler; the pipe already carries a wakeup, while a sticky state/loss flag
preserves the application-level indication. Other write failures need a bounded
fallback such as periodic main-loop state checks; do not promise one byte for
every signal. Standard signals can coalesce before delivery.

Main monitors/drains the read end, checks flags and performs all formatting.
Block the managed signals before tearing down handler-visible descriptors.
Linux signalfd is another option: block its selected signals in all relevant
threads and accept notifications synchronously through its fd. It does not make
standard signals queue or turn readiness into completed work.

For full fundamentals see [Module 07](../../../02_advanced_ipc/07_signal/docs/concepts.md)
and for the atomic alarm wait see [Module 11](../../11_time_and_timers/docs/concepts.md).
These are cross-references, not a new self-pipe program.

### 9.4 Contracts and example limits

[read](https://man7.org/linux/man-pages/man2/read.2.html),
[poll](https://man7.org/linux/man-pages/man2/poll.2.html),
[select](https://man7.org/linux/man-pages/man2/select.2.html),
[epoll](https://man7.org/linux/man-pages/man7/epoll.7.html),
[fsync](https://man7.org/linux/man-pages/man2/fsync.2.html),
[AIO](https://man7.org/linux/man-pages/man7/aio.7.html).

The four finite sources validate known bytes, not arbitrary text. Programs 02/03
check a five-second progress budget in their outer loops, independently of idle
wait timeouts. Scheduler delays, synchronous stdout, blocking child waits and
Program 01's initial blocking read still need an external supervisor deadline.
No deterministic realtime or production server guarantee follows.
