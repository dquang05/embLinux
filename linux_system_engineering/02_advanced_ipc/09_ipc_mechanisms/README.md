# Chapter 09: Interprocess Communication (IPC) Mechanisms

## Objectives
- Master all major Linux Interprocess Communication mechanisms: Pipes, FIFOs, Message Queues, Semaphores, Shared Memory, and Sockets.
- Contrast POSIX and System V IPC paradigms and understand when to choose each.
- Understand deep memory mapping concepts: Shared vs Private mappings, Anonymous vs File-backed mappings, and Copy-On-Write (COW).
- Build bidirectional full-duplex communication channels using `socketpair()`.

## References
- **TLPI (The Linux Programming Interface)**:
  - Chapters 43–48: Pipes, FIFOs, and System V IPC (Message Queues, Semaphores, Shared Memory)
  - Chapters 51–54: POSIX IPC (POSIX Message Queues, Semaphores, Shared Memory)
  - Chapter 49–50: Memory Mappings (`mmap`)
- **OSC (Operating System Concepts)**:
  - Chapter 3.4 – 3.8: IPC Models (Shared Memory and Message Passing)
- **Cross-Reference**:
  - Chapter 08: Sockets and Network Programming ([08_socket](../08_socket/docs/concepts.md))

## Documentation Guide
- [Core Concepts & Taxonomy](docs/concepts.md)
- [Pipes and Named Pipes (FIFOs)](docs/pipes.md)
- [Message Passing (System V & POSIX Message Queues)](docs/message_passing.md)
- [Semaphores & Synchronization (System V & POSIX)](docs/semaphores.md)
- [Shared Memory & Memory Mapping (Anonymous, COW, POSIX, SysV)](docs/shared_memory.md)
- [Sockets & IPC Comparison Matrix](docs/sockets_and_rpc.md)

## Source Code Demonstrations (`src/`)

| File | Description | Key APIs Used |
| :--- | :--- | :--- |
| `01_pipe_demo.c` | Unidirectional anonymous pipe between parent and child | `pipe()`, `read()`, `write()` |
| `02_msgq_demo.c` | System V Message Queue with typed message passing | `msgget()`, `msgsnd()`, `msgrcv()`, `msgctl()` |
| `03_sem_demo.c` | System V Semaphore set with `SEM_UNDO` | `semget()`, `semctl()`, `semop()` |
| `04_shm_demo.c` | System V Shared Memory (`IPC_PRIVATE`) with semaphores | `shmget()`, `shmat()`, `shmdt()`, `shmctl()` |
| `05_posix_mq_demo.c`| POSIX Message Queue with priority ordering | `mq_open()`, `mq_send()`, `mq_receive()`, `mq_unlink()` |
| `06_posix_sem_demo.c`| POSIX Named Semaphore for mutual exclusion | `sem_open()`, `sem_wait()`, `sem_post()`, `sem_unlink()` |
| `07_posix_shm_demo.c`| POSIX Shared Memory object backed by `/dev/shm` | `shm_open()`, `ftruncate()`, `mmap()`, `munmap()` |
| `08_anonymous_shm_demo.c`| Anonymous Shared Memory, private/shared value isolation & process-shared unnamed semaphore | `mmap(MAP_SHARED/PRIVATE \| MAP_ANONYMOUS)`, `sem_init(pshared=1)` |
| `09_fifo_demo.c` | Named Pipe (FIFO) stream IPC with filesystem node | `mkfifo()`, `open()`, `read()`, `write()`, `unlink()` |
| `10_socketpair_demo.c`| Full-duplex bidirectional stream IPC between related processes | `socketpair(AF_UNIX, SOCK_STREAM)`, `read()`, `write()` |

## Build and Run Instructions

To compile all examples into the `build/` directory:
```bash
make clean
make
```

To run the demos:
```bash
./build/08_anonymous_shm_demo
./build/09_fifo_demo
./build/10_socketpair_demo
```


## Execution and failure policy

These are standalone Linux parent/child teaching programs. Build with GCC or `make CC=clang`; each C file produces one executable. Output targets depend on the output directory, including direct targets such as `make build/09_fifo_demo`. Linux-specific sources explicitly request GNU extensions; other sources request POSIX.1-2008. The default flags retain `-Wall -Wextra -Werror -g`, `-pthread` and `-lrt`.

- Examples 02/05 enqueue both messages before fork and use nonblocking queue operations. This makes typed selection/priority deterministic without an unavailable-producer wait.
- Examples 03/04 use Linux timed semaphore operations; 06/07/08 use POSIX timed semaphore waits. Acquisitions/publications are checked; failed acquisition never permits protected access. Example 07 uses a zero-initialized readiness event, not sleep-based ordering.
- Examples 05/06/07 create per-invocation names with `O_CREAT | O_EXCL` and permissions 0600. Names include PID and a timestamp; they are not secrets. A collision fails safely. Successfully created names are unlinked early and inherited handles/mappings keep objects alive. No pre-existing object is reused, resized or removed.
- Example 09 creates a private 0700 temporary directory and its own 0600 FIFO. It validates three bounded NUL-delimited packets across combined/split reads. Only the parent cleans the paths it created.
- Example 10 validates bounded NUL-delimited request/reply frames and handles short I/O, EOF, EINTR and EPIPE. Example 01 bounds and validates its fixed pipe payload before string output.

Each program restores the default SIGCHLD disposition before creating its child, so an inherited ignored disposition cannot silently auto-reap it. Parents wait for the exact child PID, retry interrupted waits, inspect exit/signal status and propagate failures. A local protocol error cancels/reaps that child before cleanup. A five-second monotonic child-completion watchdog is a laboratory policy; scheduling delays may cause an intentional failure. FIFO/socket frame budgets and semaphore waits are three seconds. POSIX sem_timedwait uses CLOCK_REALTIME, so backwards wall-clock changes can extend that wait (including the parent's waits in 06/08). No hard realtime or survival of arbitrary parent SIGKILL/system failure is promised. SysV objects and the FIFO directory can require owner-directed recovery after such an abrupt parent death; the examples never sweep global IPC tables or delete unknown paths.

No timing sleep is required for successful communication or a particular process acquisition order. On supported normal execution all owned resources are released; cleanup failures are diagnosed and return nonzero. The examples assume the configured Linux IPC facilities/limits are available and do not require elevated privileges. See the [review history and limitations](../../review-status.md); successful builds and selected tests are not exhaustive verification.
