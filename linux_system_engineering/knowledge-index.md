# Linux systems knowledge index

All links resolve relative to this file. Topics for modules marked `not-reviewed` are discovery hints based on their names and file inventory, not claims about their contents or correctness. Capability owners are routing hints, not a guarantee that a corresponding skill is installed.

Status: `not-reviewed` means no documented technical review is known; `reviewed` means review and approved corrections were completed but verification is not exhaustive; `verified` is reserved for individual claims backed by explicit evidence, not entire modules. A reviewed module can contain unverified claims and intentional simplifications.

| Module | Topics and candidate capability | Documentation and examples | Status |
| --- | --- | --- | --- |
| [01_linux_basic_knowledge](01_foundation/01_linux_basic_knowledge/) | Linux basics; owner: cross-cutting/unassigned | [concepts](01_foundation/01_linux_basic_knowledge/docs/concepts.md), [main.c](01_foundation/01_linux_basic_knowledge/src/main.c) | not-reviewed |
| [02_c_programming_and_libraries](01_foundation/02_c_programming_and_libraries/) | C, libraries, dynamic loading, error handling; owner: cross-cutting/unassigned | [concepts](01_foundation/02_c_programming_and_libraries/docs/concepts.md), [src](01_foundation/02_c_programming_and_libraries/src/), [include](01_foundation/02_c_programming_and_libraries/include/) | not-reviewed |
| [03_file_system](01_foundation/03_file_system/) | VFS, links, I/O, ACL, inotify; owner: linux-system-io | [docs](01_foundation/03_file_system/docs/), [src](01_foundation/03_file_system/src/) | not-reviewed |
| [04_process](01_foundation/04_process/) | process lifecycle, exec, wait, descriptors, scheduling; owner: linux-process-control | [detailed entries below](#04_process) | reviewed |
| [05_thread](01_foundation/05_thread/) | threads, synchronization, deadlocks, pthreads; owner: linux-concurrency | [docs](01_foundation/05_thread/docs/), [src](01_foundation/05_thread/src/) | reviewed |
| [06_systemd_and_daemons](02_advanced_ipc/06_systemd_and_daemons/) | systemd, daemon; owner: linux-process-control candidate | [concepts](02_advanced_ipc/06_systemd_and_daemons/docs/concepts.md), [daemon example](02_advanced_ipc/06_systemd_and_daemons/src/01_simple_daemon.c) | reviewed |
| [07_signal](02_advanced_ipc/07_signal/) | signals, masks, sigaction, signalfd; owner: linux-process-control for lifecycle signals | [concepts](02_advanced_ipc/07_signal/docs/concepts.md), [src](02_advanced_ipc/07_signal/src/) | reviewed |
| [08_socket](02_advanced_ipc/08_socket/) | sockets, distributed systems; owner: linux-ipc-networking | [docs](02_advanced_ipc/08_socket/docs/), [src directory](02_advanced_ipc/08_socket/src/) | reviewed |
| [09_ipc_mechanisms](02_advanced_ipc/09_ipc_mechanisms/) | pipes, semaphores, shared memory, messages, sockets; owner: linux-ipc-networking | [docs](02_advanced_ipc/09_ipc_mechanisms/docs/), [src](02_advanced_ipc/09_ipc_mechanisms/src/) | reviewed |
| [10_memory_management](02_advanced_ipc/10_memory_management/) | memory, mmap, mlock; owner: linux-system-io candidate | [docs](02_advanced_ipc/10_memory_management/docs/), [src](02_advanced_ipc/10_memory_management/src/) | reviewed |
| [11_time_and_timers](03_system_and_io/11_time_and_timers/) | time, POSIX timers, timerfd; owner: linux-system-io candidate | [concepts](03_system_and_io/11_time_and_timers/docs/concepts.md), [src](03_system_and_io/11_time_and_timers/src/) | reviewed |
| [12_io_model](03_system_and_io/12_io_model/) | blocking I/O, select, poll, epoll; owner: linux-system-io | [docs](03_system_and_io/12_io_model/docs/), [src](03_system_and_io/12_io_model/src/) | reviewed |
| [13_debug_tools](03_system_and_io/13_debug_tools/) | GDB, Valgrind, heaptrack; owner: linux-debugging | [docs](03_system_and_io/13_debug_tools/docs/), [src directory](03_system_and_io/13_debug_tools/src/) | reviewed |

## Task-oriented routes

[linux-process-control](../.agents/skills/linux-process-control/SKILL.md), [linux-concurrency](../.agents/skills/linux-concurrency/SKILL.md), [linux-ipc-networking](../.agents/skills/linux-ipc-networking/SKILL.md) and [linux-debugging](../.agents/skills/linux-debugging/SKILL.md) are installed repository skills. IPC/networking guides communication-mechanism and peer-protocol decisions; debugging guides bounded diagnostic investigation and evidence interpretation. The linux-system-io owner hints remain uninstalled candidates. Repository installation and pilot validation do not establish automatic activation behavior. Use this table directly for tasks outside those skills; one skill per module is unnecessary. Read selected contracts and source assumptions, then verify them for the target project/platform. Review-state entries above remain canonical.

| Task | Canonical explanation | Representative source | Preconditions / scope |
| --- | --- | --- | --- |
| File names, links, byte I/O | [docs](01_foundation/03_file_system/docs/2_universal_io.md) | [source](01_foundation/03_file_system/src/file_io_demo.c) | Start with FILE/fd ownership; private fixtures, checked byte counts/EOF. |
| Fork child lifecycle | [docs](01_foundation/04_process/docs/process_creation_execution.md) | [source](01_foundation/04_process/src/process_management.c) | Installed linux-process-control; exact-child reaping, exec and inherited fd ownership. |
| Bounded synchronization | [docs](01_foundation/05_thread/docs/02_synchronization.md) | [source](01_foundation/05_thread/src/04_producer_consumer.c) | Installed linux-concurrency; finite non-canceling SPSC, not general shutdown. |
| Daemon or foreground service | [docs](02_advanced_ipc/06_systemd_and_daemons/docs/04_systemd_services.md) | [source](02_advanced_ipc/06_systemd_and_daemons/src/02_systemd_service.c) | linux-process-control; inspect unit versus actual activation separately. |
| Signals and safe notification | [docs](02_advanced_ipc/07_signal/docs/concepts.md) | [source](02_advanced_ipc/07_signal/src/05_signalfd_sync.c) | linux-process-control for lifecycle; per-thread masks/Linux signalfd scope. |
| Socket/transport choice | [docs](02_advanced_ipc/08_socket/docs/concepts.md) | [source](02_advanced_ipc/08_socket/src/04_unix_socketpair.c) | Reliable transport differs from processing acknowledgement; finite local fixture. |
| IPC mechanism selection | [docs](02_advanced_ipc/09_ipc_mechanisms/docs/message_passing.md) | [source](02_advanced_ipc/09_ipc_mechanisms/src/07_posix_shm_demo.c) | Compare with shared-memory guide below; object creator/publication/cleanup, not just speed. |
| MAP_PRIVATE / COW / shared memory | [docs](02_advanced_ipc/10_memory_management/docs/core_knowledge.md) | [source](02_advanced_ipc/09_ipc_mechanisms/src/08_anonymous_shm_demo.c) | 10 owns VM/protection mechanics;09 demonstrates value isolation, not physical copies. |
| Timeout plus I/O | [docs](03_system_and_io/11_time_and_timers/docs/concepts.md) | [source](03_system_and_io/11_time_and_timers/src/02_blocking_timeout_alarm.c) | Clock domains, atomic masks/waits and managed-signal policy; readiness depth in12. |
| Readiness API choice | [docs](03_system_and_io/12_io_model/docs/core_knowledge.md) | [source](03_system_and_io/12_io_model/src/04_epoll_demo.c) | Nonblocking progress/EOF/HUP, LT/ET/fairness; controlled pipes, not a full server. |
| Leak / peak memory diagnosis | [docs](03_system_and_io/13_debug_tools/docs/valgrind_tutorial.md) | [source](03_system_and_io/13_debug_tools/src/03_memory_lab.c) | Owned bytes versus runtime/RSS; opt-in leak, scoped diagnostics. |
| Lock-order warning diagnosis | [docs](03_system_and_io/13_debug_tools/docs/valgrind_thread_tutorial.md) | [source](03_system_and_io/13_debug_tools/src/04_thread_lab.c) | Concurrency skill for synchronization; single-thread order warning is not deadlock. |
| Interactive or unattended debugging | [docs](03_system_and_io/13_debug_tools/README.md) | [source](03_system_and_io/13_debug_tools/src/01_inspection_lab.c) | Visible terminal lab_gdb versus captured lab_run --batch; intentional faults opt-in. |

For IPC compare [shared-memory publication](02_advanced_ipc/09_ipc_mechanisms/docs/shared_memory.md) with message passing; for profiling use [Heaptrack metric boundaries](03_system_and_io/13_debug_tools/docs/heaptrack_labs.md). The [Module 12 timer/signal integration](03_system_and_io/12_io_model/docs/core_knowledge.md) is later event-loop depth, not a circular prerequisite for11. Intentional race/allocator-UB/crash examples are diagnostics, never production templates. No skill creation or metadata change accompanies these routes.

## 04_process

Status: **reviewed**, not verified. The previous Codex report records a technical review and approved corrections, compilation with `-Wall -Wextra -Werror -g`, passing normal runtime tests, and a passing clean parallel build. Selected EOF, `EINTR`, `EPIPE`, and exec failure paths remain untested. These are reported results, not independent verification during index creation.

Read only what the task needs:

- [Process concepts](01_foundation/04_process/docs/concepts.md): process lifecycle, IPC, job control, and scheduling overview.
- [Process creation and execution](01_foundation/04_process/docs/process_creation_execution.md): `fork`, COW, `vfork`, `clone`, `exec`, descriptors, and `system`.
- [CPU scheduling](01_foundation/04_process/docs/cpu_scheduling.md): scheduling and priorities.
- [Process resources](01_foundation/04_process/docs/process_resources.md): resource usage and limits.
- [process_management.c](01_foundation/04_process/src/process_management.c): `fork`, `execve`, `waitpid`, and status example.
- [ipc_pipe.c](01_foundation/04_process/src/ipc_pipe.c): parent-child pipe example.
- [Makefile](01_foundation/04_process/Makefile) and [module README](01_foundation/04_process/README.md): local build and module entry point.

Do not promote a claim to `verified` without recording its scope and supporting evidence separately.

## 05_thread

Status: **reviewed**, not verified. Independent technical and post-correction review completed; the user approved this status. Approved findings were corrected, clarified, or explicitly preserved/excluded. Prior validation records native GCC/Clang compilation, selected runtime and analysis tests, and clean parallel builds. The deliberate data-race example remains intentionally unsafe and has undefined behavior. Platform, schedule, instrumentation and error-path limitations remain; these results are not exhaustive correctness or cross-target guarantees. No new runtime verification was performed during this index update.

Read only what the task needs:

- [Threads and concurrency](01_foundation/05_thread/docs/01_threads_and_concurrency.md): thread models, lifecycle issues, signals and fork constraints.
- [Synchronization](01_foundation/05_thread/docs/02_synchronization.md): memory ordering, mutexes, semaphores and condition-variable alternatives.
- [Deadlocks](01_foundation/05_thread/docs/03_deadlocks.md): resource-model assumptions, lock ordering, safe states and graph cycles.
- [Pthreads API](01_foundation/05_thread/docs/04_pthreads_api.md): lifecycle, ownership, cancellation and Linux implementation boundaries.
- [Thread creation](01_foundation/05_thread/src/01_thread_creation.c): argument lifetime, checked join and heap-result ownership.
- [Intentional data race](01_foundation/05_thread/src/02_data_race.c): unsafe teaching example; never a race-free implementation template.
- [Mutex counter](01_foundation/05_thread/src/03_mutex_sync.c): protected increments and process-wide failure policy.
- [Producer-consumer](01_foundation/05_thread/src/04_producer_consumer.c): finite, non-canceling single-producer/single-consumer buffer with predicate loops.
- [Makefile](01_foundation/05_thread/Makefile): module build flags and output-directory prerequisites.

## 06_systemd_and_daemons

Status: **reviewed**, not verified. Independent review and approved corrections/clarifications addressed DAE-001 through DAE-013, including broken stdout pipes. Four technical documents accompany the traditional daemon and foreground service examples. Native GCC/Clang strict builds, parallel builds, selected daemon lifecycle/failure tests, foreground SIGTERM and broken-pipe regressions, unit-file configuration checks, and internal links were validated. No actual systemd deployment/activation or journald integration was confirmed. Error paths, scheduling and supervision are not exhaustively tested; cross-target compatibility is not guaranteed.

## 07_signal

Status: **reviewed**, not verified. Independent source/build/runtime review accepted the resolution of SIG-001 through SIG-012. Five teaching examples cover asynchronous flags, standard-signal masks/pending/coalescing, SA_SIGINFO with bounded self-pipe notification, queued realtime signals via sigwaitinfo, and Linux signalfd. Native GCC/Clang builds and selected signal/mask/metadata/acceptance tests support the corrections. Notification is bounded/best-effort; no exhaustive signal-race or scheduler proof, production-readiness claim, or cross-architecture/libc guarantee is made.

## 08_socket

Status: **reviewed**, not verified. Independent review accepted MOD08-001 through MOD08-013, corrected TCP/UDP/UNIX documentation, four practical C programs and their shared local helper header. Native GCC/Clang builds and Makefile dependency/incremental checks passed. Separately reported independent runtime tests succeeded for TCP loopback echo, UDP datagrams and UNIX socketpair in another environment; Codex did not reproduce those successes, and its Prompt 13 runtime attempts were blocked by EPERM. No stress/load, adverse-scheduling, broad network-failure or alternate-target guarantee is made.

## 09_ipc_mechanisms

Status: **reviewed**, not verified. User-reported independent source/document review accepted all 18 Prompt 16 corrections, normal compilation/runtime of all ten examples, GCC/Clang C11/C17 strict compilation (40/40), and concurrency/FIFO repeat testing. All 18 approved file hashes matched before promotion. Codex's separately reported Prompt 16 runtime matrix (140/140 expected outcomes) is Codex-produced evidence, not fully independently reproduced; no new Module 09 execution occurred during promotion. Architecture/libc/kernel coverage is not exhaustive; some POSIX semaphore timeouts use CLOCK_REALTIME, abrupt parent termination has no universal cleanup guarantee, and synthetic fault injection does not establish naturally occurring kernel failure reproduction.

## 10_memory_management

Status: **reviewed**, not verified. User-reported independent ChatGPT source/documentation review accepted MOD10-001–012 and two additional Prompt 18 observations with limitations. All eight approved corrected file hashes matched before promotion. Independent GCC/Clang C11/C17 strict compilation passed 12/12; normal execution of the two safe examples and 40 repeated mmap IPC runs passed. Codex separately reported 27/27 expected runtime outcomes, including synthetic failures; these were not all independently reproduced. The intentional allocator metadata UB lab was compile/source-reviewed, not executed. Remaining limitations include one-shot wait without an internal watchdog, incomplete architecture/libc/kernel coverage, and non-exhaustive failure/memory-safety validation. No new Module 10 runtime tests were performed during promotion.

## 11_time_and_timers

Status: **reviewed**, not verified. User-reported independent ChatGPT review accepted MOD11-001–011 with limitations after reviewing four C sources, Makefile, README and concepts. All seven approved file hashes matched before promotion. Independent GCC/Clang C11/C17 strict compilation passed 16/16; normal runs of all four examples and blocked/ignored signal scenarios for Programs 02/03 passed. Codex separately reported 72 expected runtime outcomes, including controlled and synthetic tests; these were not all independently reproduced by ChatGPT. The standalone alarm example replaces its process alarm; signal examples assume a single thread and no outside sender using managed signals. Internal budgets are not hard realtime guarantees; architecture/libc/kernel and adverse scheduling coverage is incomplete, and synthetic failures do not establish naturally occurring kernel failure reproduction. LeakSanitizer was environment-blocked; ASan/UBSan reruns passed with leak detection disabled. No new Module 11 runtime tests were performed during promotion.

## 12_io_model

Status: **reviewed**, not verified. User-reported independent ChatGPT source/document review accepted MOD12-001–024 with limitations; all nine approved authored-file hashes matched before promotion. Independent GCC/Clang C11/C17 strict compilation passed 16/16, clean direct-target builds 8/8 and normal executions 8/8. Codex separately reported the Prompt 22 matrix of 195/195 command assertions, controlled scheduling and synthetic API/status failures, and 20 ASan/UBSan runtime cases with LeakSanitizer disabled; ChatGPT did not independently reproduce that entire matrix. Prompt 23 separately records 80 repeated native runs, selected lifecycle/failure checks and normal-path Memcheck diagnostics. These finite single-threaded Linux teaching examples have no production, hard realtime, cross-platform or power-loss durability guarantee: internal progress budgets do not replace external supervision, interleavings/descriptor reuse/abrupt termination are not exhaustively tested, and O_DIRECT was tested on one environment only.

## 13_debug_tools

Status: **reviewed**, not verified. User-reported independent ChatGPT acceptance after Prompt 25 covers MOD13-001–016 and four permanent debugging labs; all 11 approved SHA-256 hashes matched before promotion. Prior reports record GCC/Clang builds and selected normal runs, GDB/strace, Valgrind Memcheck/Helgrind/Massif, Heaptrack 1.5.0 clean/leak/churn/peak modes and ltrace 0.7.3 parent/child tracing. TSan was runtime/environment-incompatible. Heaptrack recorder/analyzer temporary counts can differ; a site’s contribution at the whole-process peak is not its independent peak, and runtime/library allocations differ from application-owned allocations. Selected diagnostics do not establish exhaustive memory, race, security or platform verification. No new Module 13 runtime validation occurred during promotion.
