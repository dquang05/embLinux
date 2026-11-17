# Chapter 11: Time, Clocks, Timers & Sleeping

This chapter covers time management, clocks, interval timers, and sleep mechanisms in Linux systems programming, synthesizing foundational POSIX standards and Linux-specific kernel innovations.

---

## 1. Objectives

- **Master Time Representations**: Understand calendar time (Epoch, `time_t`, `struct timeval`, `struct timespec`, and `Y2038`), broken-down time (`struct tm`), and thread-safe conversion APIs (`localtime_r`, `strftime`, `strptime`).
- **Understand Kernel Software Clocks & Jiffies**: Differentiate between user CPU time and system CPU time (`times()`, `clock()`), and explore how high-resolution timers (`CONFIG_HIGH_RES_TIMERS`) decouple timer precision from software jiffy ticks.
- **Implement Classical UNIX Timers & Sleep**: Master `setitimer()`, `alarm()`, `sleep()`, and `nanosleep()`, including signal-aware I/O timeouts and interface-specific restart behavior.
- **Utilize Modern POSIX Clocks & Timers**: Leverage `clock_gettime()` with `CLOCK_MONOTONIC` for elapsed time resilient to realtime steps (with frequency adjustment and suspend limitations), use `clock_nanosleep()` with `TIMER_ABSTIME`, and deploy POSIX interval timers (`timer_create()`) with signal and thread notifications (`SIGEV_SIGNAL`, `SIGEV_THREAD`).
- **Integrate Timers with Event Loops via `timerfd`**: Employ Linux-specific `timerfd_create()` and `timerfd_settime()` to monitor timers as standard file descriptors inside `epoll` event loops.

---

## 2. References

- **The Linux Programming Interface (TLPI)**:
  - Chapter 10: *Time* (Lines 11572 – 12932)
  - Chapter 23: *Timers and Sleeping* (Lines 26736 – 28544)

---

## 3. Directory Structure

```text
11_time_and_timers/
├── README.md               # Chapter overview and quick reference
├── Makefile                # Build automation (-Wall -Wextra -Werror -g -lrt -pthread)
├── docs/
│   └── concepts.md         # Comprehensive theoretical synthesis and API guide
├── include/                # Header definitions
└── src/                    # Practical C source implementations
    ├── 01_calendar_and_cpu_time.c   # Wall-clock, monotonic benchmarking & CPU times
    ├── 02_blocking_timeout_alarm.c  # Alarm + atomic pselect wait + nonblocking read
    ├── 03_posix_periodic_timer.c    # POSIX real-time timer (timer_create + overruns)
    └── 04_timerfd_epoll_loop.c      # Linux timerfd integrated with epoll event loop
```

---

## 4. Documentation Guide

- Read the complete theoretical synthesis in **[docs/concepts.md](docs/concepts.md)**:
  - **Pillar 1**: Time Representation & Conversion (`time_t`, `struct tm`, timezones, locales, smooth clock slewing via `adjtime`).
  - **Pillar 2**: Process Time & Hardware Timing (`tms`, `sysconf(_SC_CLK_TCK)`, jiffies, and `hrtimers`).
  - **Pillar 3**: Classical Timers & Sleep (`setitimer`, `alarm`, `sleep`, `nanosleep`, blocking I/O timeouts).
  - **Pillar 4**: POSIX Clocks & Dynamic Timers (`clock_gettime`, `TIMER_ABSTIME`, `timer_create`, `timer_getoverrun`).
  - **Pillar 5**: Linux `timerfd` Subsystem & Event-Loop Integration (`epoll`).
  - **Comparison Matrix**: Detailed breakdown comparing all timing mechanisms.

---

## 5. Practical Applications & Build Instructions

### Compilation
All programs are compiled using strict flags (`-Wall -Wextra -Werror -g`) with realtime and threading libraries (`-lrt -pthread`):

```bash
cd linux_system_engineering/03_system_and_io/11_time_and_timers
make
```

### Running Practical Demos

1. **Calendar Time, Monotonic & CPU Benchmarking**:
   ```bash
   ./build/01_calendar_and_cpu_time
   ```
   *Demonstrates thread-safe `localtime_r()`, `strftime()`, `CLOCK_MONOTONIC` elapsed duration, and user/system CPU accounting ticks via `times()` and `USER_HZ`.*

2. **Blocking I/O Timeout with `alarm()`**:
   ```bash
   ./build/02_blocking_timeout_alarm
   ```
   *Demonstrates a one-shot alarm with SIGALRM blocked outside an atomic `pselect()` wait, a flag-only handler, and nonblocking pipe reads. Case A expects timeout; Case B verifies data before timeout. Unrelated EINTR retries retain the monotonic budget; EOF/fatal errors fail.*

3. **POSIX Real-Time Interval Timer (`timer_create`)**:
   ```bash
   ./build/03_posix_periodic_timer
   ```
   *Demonstrates `CLOCK_MONOTONIC` POSIX timer creation, SIGEV_SIGNAL (`SIGRTMIN+1`), synchronous `sigtimedwait()` acceptance, payload verification and checked `timer_getoverrun()`. Five notifications are counted; overruns are additional expirations. No asynchronous handler runs.*

4. **Linux `timerfd` Event-Loop Integration (`epoll`)**:
   ```bash
   ./build/04_timerfd_epoll_loop
   ```
   *Demonstrates modern zero-signal timer polling inside an `epoll_wait()` event loop by reading 8-byte expiration counters directly from `timerfd`.*


## Example policy and limitations

These four independent Linux programs request `_GNU_SOURCE` before headers and
build with GCC or `make CC=clang`. Direct targets and clean parallel builds depend
on the actual output directory; directory timestamps do not trigger rebuilds.
No header/helper framework is used. Existing ignored binaries may be stale;
validation builds and runs use fresh temporary copies.

Programs 02/03 save and establish signal masks/dispositions, reject pre-existing
pending selected signals, and assume a single thread and no outside sender using
the demo signal. Program 02 owns/replaces the process alarm. Late owned
notifications are consumed while blocked before restoring state. If notification
cleanup is uncertain, the selected signal remains blocked until process exit.
Program 03 uses relative signal waits (up to two seconds each) with a checked
five-second monotonic budget; these are not hard realtime overall deadlines.
Program 02 has a three-second checked budget per case and Program 04 a
five-second checked budget. Scheduler delays and blocked stdout may extend exit;
use an external supervisor timeout when testing. Error and cleanup failures
return nonzero and suppress success banners. On Linux a failed close is not retried.

Nanosecond fields specify representation, not nanosecond clock accuracy or wakeup
latency. MONOTONIC is nondecreasing, frequency-adjusted, and excludes suspend;
BOOTTIME includes suspend. Each timer API supports a specific clock subset.
Timer counts are bounded by kernel/descriptor/resource limits, and POSIX signal
timers may overrun with at most one pending signal per timer. The notes discuss
CPU clocks, sleep and thread notification APIs beyond the four demonstrations;
no dedicated program is required for every API.

See the [review history and limitations](../../review-status.md); review is not exhaustive verification.
Compilation and selected runs do not establish exhaustive correctness or
cross-architecture/libc/kernel guarantees.
