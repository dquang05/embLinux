# Chapter 12: I/O Systems & Linux I/O Models

## Objectives
- Master the hardware and kernel foundations of I/O Systems: Memory-Mapped I/O (MMIO), Polling, Interrupts (Top-half/Bottom-half, NAPI), and Direct Memory Access (DMA).
- Deeply understand Linux Two-Tier Buffering: User-space (`stdio`) buffering vs. Kernel Buffer Cache (Page Cache), and avoid classic pitfalls like mixing `printf()` with `write()`.
- Distinguish Synchronized I/O Data Integrity (`fdatasync()`, `O_DSYNC`) from File Integrity (`fsync()`, `O_SYNC`), and master fine-grained sliding flushes using `sync_file_range()`.
- Understand the 4 standard I/O models: Blocking, Non-blocking (`O_NONBLOCK`), I/O Multiplexing, and Asynchronous I/O (AIO).
- Compare and contrast I/O Multiplexing primitives: `select()`, `poll()`, and `epoll()`, understanding operation/workload-dependent costs and kernel interest/ready structures.
- Master `epoll` architecture: Level-Triggered (LT) vs. Edge-Triggered (ET), implementing the canonical non-blocking loop with `EAGAIN` handling and preventing starvation.
- Understand registration rearming and application ownership in multi-threaded architectures using `EPOLLONESHOT`, and study signal/I/O coordination using `epoll_pwait()` and the Self-Pipe Trick / `signalfd`.
- Apply specialized high-performance I/O optimizations: Direct I/O (`O_DIRECT`) memory alignment, cache tuning with `posix_fadvise()`, and Vectored I/O (`readv`/`writev`).

## References
- **OSC (Operating System Concepts)**:
  - Chapter 12: I/O Systems (I/O Hardware, Port I/O vs. MMIO, Polling, Interrupts, DMA, Application I/O Interface, Kernel I/O Subsystem, Transforming I/O Requests to Hardware Operations, Power Management)
- **TLPI (The Linux Programming Interface)**:
  - Chapter 13: File I/O Buffering (Kernel Buffering, stdio Buffering, `setvbuf`, `fflush`, `fsync`, `fdatasync`, `sync_file_range`, `O_SYNC`, `posix_fadvise`, Direct I/O `O_DIRECT`)
  - Chapter 63: Alternative I/O Models (I/O Multiplexing `select` and `poll`, Readiness Semantics, Signal-Driven I/O, `epoll` API, Level-Triggered vs. Edge-Triggered, `EPOLLONESHOT`, `pselect`, `ppoll`, `epoll_pwait`, Self-Pipe Trick)

## Documentation Guide
- [Core Concepts & Taxonomy](docs/concepts.md)
- [Core Foundations: Hardware, Buffering, Readiness & epoll](docs/core_knowledge.md)
- [Advanced Optimizations: Direct I/O, sync_file_range, ET Starvation & Multi-Threading](docs/advanced_optimizations.md)

## Source Code Demonstrations (`src/`)

| File | Description | Key APIs Used |
| :--- | :--- | :--- |
| `01_blocking_vs_nonblocking.c` | Compares blocking read vs. non-blocking read using pipes, demonstrating `O_NONBLOCK` toggling via `fcntl()` and handling `EAGAIN`/`EWOULDBLOCK`. | `pipe()`, `read()`, `write()`, `fcntl(F_GETFL/F_SETFL, O_NONBLOCK)` |
| `02_select_demo.c` | Demonstrates I/O multiplexing across multiple pipes with `select()`, showing `fd_set` manipulation macros and timeout handling. | `select()`, `FD_ZERO()`, `FD_SET()`, `FD_ISSET()` |
| `03_poll_demo.c` | Monitors multiple child worker pipes using an array of `struct pollfd`, highlighting separation of `events` and `revents` and `POLLHUP` detection. | `poll()`, `struct pollfd`, `POLLIN`, `POLLHUP` |
| `04_epoll_demo.c` | Demonstrates the Linux `epoll` API and clearly contrasts Level-Triggered (LT) vs. Edge-Triggered (`EPOLLET`) notification with the canonical `EAGAIN` draining loop. | `epoll_create1()`, `epoll_ctl()`, `epoll_wait()`, `EPOLLET` |

## Build and Run Instructions

### 1. Compile All Demos
From this directory, run:
```bash
make
```
All binaries will be built into the `build/` directory with strict compiler flags (`-Wall -Wextra -Werror -g`).

### 2. Run Individual Demonstrations
```bash
# Run Blocking vs. Non-blocking demo
./build/01_blocking_vs_nonblocking

# Run select() multiplexing demo
./build/02_select_demo

# Run poll() multiplexing demo
./build/03_poll_demo

# Run epoll() LT vs ET demo
./build/04_epoll_demo
```

### 3. Clean Build Artifacts
```bash
make clean
```


## Protocols, failure policy and limits

All four independent sources request POSIX.1-2008; no shared helper/header is
added. `make CC=clang`, direct targets and clean parallel builds are supported by
order-only build-directory prerequisites. Build/test in a fresh temporary copy
when preserving the existing ignored build artifacts.

- **01:** A small ACK pipe separates phases. First, a blocking descriptor reads
  the exact first payload. The writer then holds its data end open while waiting
  for permission, so the parent's nonblocking probe genuinely returns EAGAIN.
  After ACK, two 128-byte blocks (A then B) form a 256-byte stream; all bytes and
  EOF are validated regardless of read/write chunk boundaries. A checked relative
  nanosleep only paces display and resumes its remainder on EINTR; it never
  publishes data or establishes a message boundary. Poll avoids busy waiting.
- **02:** select monitors two nonblocking producer streams, checks FD_SETSIZE
  before FD_SET, reconstructs fd_set and the 1.5s per-iteration idle timeout, and
  validates each fixed payload through EOF. A separate five-second loop budget
  is a laboratory limit, not a reinterpretation of select's relative timeout.
- **03:** poll monitors three nonblocking producer streams; POLLIN or HUP triggers
  draining, and only validated EOF retires a stream. ERR/NVAL fail accurately;
  HUP may coexist with unread data. The outer loop checks a five-second budget.
- **04:** One owned pipe demonstrates LT repeated readiness, then ET's lack of a
  guaranteed repeat for old unread data and nonblocking drain to EAGAIN. A timeout
  in the ET probe is an observation, not a claim that future events require an
  empty-to-nonempty transition. All ten bytes in each phase are checked.

Parents normalize SIGCHLD to preserve exact-child wait ownership and ignore
SIGPIPE so failed writes can report EPIPE. Every created child PID is tracked;
local failure closes owned descriptors, cancels only unreaped owned children and
reaps those exact PIDs. Exit/signal status and required cleanup errors fail the
program; success banners require successful protocol and cleanup. Child _exit
releases residual descriptors on child-local failure. Linux close is not retried.
These are standalone single-threaded demonstrations, not caller-state-preserving
libraries or a generic process supervisor. Selected blocking reads/writes/waits,
main-flow output, scheduling/suspension and repeated signals can still delay
termination; validate under an external timeout. Internal budgets are not hard
realtime guarantees. Short finite payloads fit an ordinary pipe; no high-volume
backpressure or production networking claim is made.

The O_DIRECT guide's corrected private-file excerpt is opt-in and may fail on an
unsupported filesystem/alignment; never run the earlier public-path example.
Documentation-only hardware, storage, AIO and worker discussions do not require
new permanent demonstrations. Curriculum sections have not been relocated.

See the [review history and limitations](../../review-status.md); review is not exhaustive verification.
compilation and selected tests do not prove exhaustive correctness or portability.
