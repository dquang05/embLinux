# Core Concepts: Time, Clocks, Timers & Sleeping in Linux

## Reading Limits
- **Syntax.txt (TLPI)**: Chapter 10 (*Time*) from line **11572** to **12932**.
- **Syntax.txt (TLPI)**: Chapter 23 (*Timers and Sleeping*) from line **26736** to **28544**.

---

## 1. Overview & Architectural Scope

In Linux systems programming, time management bifurcates into two fundamental domains:
1. **Time Measurement**: Tracking calendar time (wall-clock time), monotonic intervals (elapsed time without discontinuous jumps), and process execution time (CPU duration consumed in user vs. kernel mode).
2. **Time Scheduling (Timers & Sleep)**: Suspending threads for precise intervals, enforcing I/O timeouts, and arming periodic or single-shot alarms through signals, worker threads, or file descriptors.

Modern Linux provides multiple layers of timing APIs—from legacy System V/BSD primitives (`time`, `gettimeofday`, `setitimer`, `sleep`) to standard POSIX.1b interfaces (`clock_gettime`, `clock_nanosleep`, `timer_create`), culminating in the Linux-specific `timerfd` subsystem that unifies timers with kernel event loops (`epoll`).

---

## 2. Pillar 1: Time Representation & Conversion

### 2.1 Calendar Time & Epoch
UNIX represents calendar time internally as seconds elapsed since the **Epoch**: `00:00:00, 1 January 1970 UTC`.

- **`time_t`**: Integer type representing seconds since Epoch.
  - Width depends on libc, ABI and configuration, not CPU bitness alone. A legacy signed time32 ABI reaches its maximum at **19 January 2038 03:14:07 UTC** (**Y2038**).
  - Modern time64 ABIs also exist on 32-bit targets. On supported glibc configurations `_TIME_BITS=64` (since glibc 2.34, with `_FILE_OFFSET_BITS=64` where required) selects time64. Check target support; neither timestamp arithmetic nor calendar conversion has an unlimited range.
- **`struct timeval`**: Microsecond representation units (used by `gettimeofday()` and `setitimer()`):
  ```c
  struct timeval {
      time_t      tv_sec;     /* Seconds since Epoch */
      suseconds_t tv_usec;    /* Microseconds (long int) */
  };
  ```
- **`struct timespec`**: Nanosecond representation units (used by POSIX clocks, `nanosleep()`, and `timerfd`):
  ```c
  struct timespec {
      time_t tv_sec;          /* Seconds */
      long   tv_nsec;         /* Nanoseconds (0 - 999,999,999) */
  };
  ```

### 2.2 Time Conversion Flowchart
Linux distinguishes between Epoch scalar values and **Broken-Down Time** (`struct tm`), which splits time into human calendar units (year, month, day, hour, minute, second).

```
                      +-----------------------------+
                      |   time_t / struct timeval   |
                      |       (Calendar Time)       |
                      +-----------------------------+
                        |        ^              |
             gmtime()   |        |              | ctime()
            localtime() |        | mktime()     |
                        v        |              v
             +----------------------+    +-------------------------+
             |      struct tm       |    | Fixed Format String:    |
             |  (Broken-down time)  |    | "Wed Jun 8 14:22:34\n\0"|
             +----------------------+    +-------------------------+
                  |            ^
        asctime() |            | strptime()
        strftime()|            |
                  v            |
             +----------------------+
             |   Formatted String   |
             | (Custom / Localized) |
             +----------------------+
```

### 2.3 Broken-Down Time Structure (`struct tm`)
```c
struct tm {
    int tm_sec;    /* Seconds (0-60, allowing 1 leap second) */
    int tm_min;    /* Minutes (0-59) */
    int tm_hour;   /* Hours (0-23) */
    int tm_mday;   /* Day of the month (1-31) */
    int tm_mon;    /* Month (0-11, where 0 = January) */
    int tm_year;   /* Years since 1900 (e.g., 2026 -> 126) */
    int tm_wday;   /* Day of week (0-6, where 0 = Sunday) */
    int tm_yday;   /* Day of year (0-365, 0 = 1 Jan) */
    int tm_isdst;  /* Daylight Saving: >0 (in effect), 0 (not), <0 (auto-detect) */
};
```

### 2.4 Critical Conversion APIs & Reentrancy
| Function | Input $\rightarrow$ Output | Reentrant Safe Variant | Notes |
|:---|:---|:---|:---|
| `time(NULL)` | Epoch seconds | *Thread-safe* | Fast fallback for whole-second checks. |
| `gettimeofday(&tv, NULL)` | Sub-second calendar time | *Thread-safe* | Microsecond units, not an accuracy guarantee; `tz` argument is obsolete (always pass `NULL`). |
| `ctime(&t)` | `time_t` $\rightarrow$ string | `ctime_r(&t, buf)` | Static buffer! Overwritten by subsequent calls or other time functions. |
| `gmtime(&t)` | `time_t` $\rightarrow$ UTC `struct tm` | `gmtime_r(&t, &tm)` | Static buffer return; non-reentrant. |
| `localtime(&t)` | `time_t` $\rightarrow$ Local `struct tm` | `localtime_r(&t, &tm)` | Applies timezone and DST rules. Static buffer return. |
| `mktime(&tm)` | Local `struct tm` $\rightarrow$ `time_t` | *Thread-safe* | **Normalizes out-of-range fields** (e.g. `sec = 125` increments `min` by 2). Invaluable for date arithmetic. |
| `asctime(&tm)` | `struct tm` $\rightarrow$ string | `asctime_r(&tm, buf)` | Static buffer return. |
| `strftime(buf, sz, fmt, &tm)` | `struct tm` $\rightarrow$ Custom string | *Thread-safe* | Format specifiers: `%F` (`YYYY-MM-DD`), `%T` (`HH:MM:SS`), `%Z` (Timezone). |
| `strptime(str, fmt, &tm)` | String $\rightarrow$ `struct tm` | *Thread-safe* | Parses date/time text; initialize unset fields first. For `mktime` DST inference, set `tm_isdst = -1` if the input does not specify it; zero means standard time. |

> [!WARNING]
> The classical functions `ctime()`, `gmtime()`, `localtime()`, and `asctime()` return pointers to **shared static memory** within glibc. Calls to one function will silently overwrite the return values of earlier calls. In multi-threaded applications, **always use the `_r` reentrant variants** (`localtime_r`, `gmtime_r`, `ctime_r`, `asctime_r`).

### 2.5 Timezones & Locales
- **Timezone Storage**: Stored as binary compiled rules in `/usr/share/zoneinfo/` (compiled via `zic(8)`). Local default is determined by symlink `/etc/localtime`.
- **`TZ` Environment Variable**: Overrides process timezone:
  - Relative file path: `TZ=":Asia/Ho_Chi_Minh"` or `TZ=":Europe/Berlin"`.
  - Direct POSIX rule string: `TZ="CET-1:00:00CEST-2:00:00,M3.5.0,M10.5.0"`.
  - Process initializes timezone data via `tzset()`.
- **Locales (`setlocale`)**: Governs language and date formatting conventions (`LC_TIME`).
  - To respect environmental locale in `strftime()`, call:
    ```c
    setlocale(LC_ALL, "");
    ```

### 2.6 Updating the System Clock
- **`settimeofday(const struct timeval *tv, NULL)`**: Sets calendar time abruptly. Requires `CAP_SYS_TIME` capability. Abrupt step changes can break build systems (`make`), log correlation, and database commit logs.
- **`adjtime(struct timeval *delta, struct timeval *olddelta)`**: Smoothly slews the system clock by slightly speeding up or slowing down clock ticks (typically at 1 second per 2000 seconds on Linux) until `delta` is eliminated. Prevents backward time jumps.
- **`adjtimex()`**: Linux-specific system call utilized by NTP daemons (e.g., `chrony`, `ntpd`) for phase-locked loop synchronization.

---

## 3. Pillar 2: Process Time & Kernel Software Clocks

### 3.1 Process Execution Time (CPU Time)
Process time measures the CPU execution duration consumed by a process rather than wall-clock time:
- **User CPU Time (`utime`)**: Time spent running user-space instructions.
- **System CPU Time (`stime`)**: Time spent inside kernel space servicing system calls and page faults on behalf of the process.

```c
#include <sys/times.h>

struct tms {
    clock_t tms_utime;  /* User CPU time used by caller */
    clock_t tms_stime;  /* System CPU time used by caller */
    clock_t tms_cutime; /* User CPU time of all waited-for children */
    clock_t tms_cstime; /* System CPU time of all waited-for children */
};

clock_t times(struct tms *buf);
```

- **Clock Ticks**: Values in `struct tms` are returned in **clock ticks**. Convert to seconds by dividing by `sysconf(_SC_CLK_TCK)`:
  $$\text{User Seconds} = \frac{\text{tms\_utime}}{\text{sysconf(\_SC\_CLK\_TCK)}}$$
  On Linux x86/ARM, `sysconf(_SC_CLK_TCK)` is typically fixed at `100` (`USER_HZ`).
- **`clock()`**: Simpler ANSI C helper returning total CPU time (`utime + stime`) measured in units of `CLOCKS_PER_SEC` (standardized by POSIX at `1,000,000`):
  $$\text{Total CPU Seconds} = \frac{\text{clock()}}{\text{(double)CLOCKS\_PER\_SEC}}$$

### 3.2 The Kernel Software Clock (Jiffies) & High-Resolution Timers
- **Jiffy**: The granularity of the kernel's internal software clock, incremented once per timer interrupt at frequency `HZ` (configurable at kernel build: 100, 250, 300, or 1000 Hz; 1ms to 10ms per tick).
- **High-Resolution Timers (`CONFIG_HIGH_RES_TIMERS`)**:
  - In modern Linux (kernels $\ge$ 2.6.21), the kernel implements **hrtimers** driven by hardware timers (APIC, TSC, HPET, ARM Generic Timer).
  - Decouples timer granularity from the jiffy rate when supported. Nanosecond representation does not imply nanosecond accuracy or wakeup latency. `clock_getres()` reports clock resolution, not an execution deadline guarantee.

**Timing vocabulary**: representation gives units; resolution is distinguishable clock granularity; accuracy is closeness to a reference. Timer expiration makes notification eligible, while delivery and thread execution can be delayed. Scheduling latency is that delay; jitter is its variation. Periodic phase drift is cumulative displacement from intended phase, distinct from oscillator/rate error.

---

## 4. Pillar 3: Classical Interval Timers & Sleep APIs

### 4.1 Classical Interval Timers (`setitimer`, `alarm`)
Linux provides three distinct per-process interval timers via `setitimer()`:

```c
#include <sys/time.h>

int setitimer(int which, const struct itimerval *new_value, struct itimerval *old_value);
```

| Type (`which`) | Countdown Mechanism | Signal Delivered | Typical Use Case |
|:---|:---|:---|:---|
| `ITIMER_REAL` | Real (wall-clock) time | `SIGALRM` | Real-time timeouts and periodic ticks. |
| `ITIMER_VIRTUAL` | User-mode CPU time only | `SIGVTALRM` | Profiling user-space computation. |
| `ITIMER_PROF` | User + System CPU time | `SIGPROF` | Statistical CPU profilers (e.g., `gprof`). |

```c
struct itimerval {
    struct timeval it_interval; /* Periodic repeat interval (0 = single-shot) */
    struct timeval it_value;    /* Initial expiration delay (0 = disarm) */
};
```

- **`alarm(unsigned int seconds)`**: Simplified, single-shot `ITIMER_REAL` wrapper.
- **Shared Timer Conflict**: On Linux, `alarm()` and `setitimer(ITIMER_REAL, ...)` manipulate the **same underlying kernel timer**. Setting one overwrites any active timer established by the other.

### 4.2 Pattern: Enforcing Timeouts on Blocking System Calls
An alarm delivers `SIGALRM`; it does not cancel an arbitrary future `read()`.
The naïve `alarm(5); read(...)` pattern can lose its timeout if the signal is
handled before the read begins. Disabling `SA_RESTART` affects only documented
restartable interfaces; it does not guarantee interruption of every wait.
`EINTR` can come from another signal and is not by itself proof of timeout.

Program 02 uses the following finite, single-threaded protocol:

1. Block `SIGALRM`, save the previous mask/disposition, reject an already-pending
   instance, and install a handler that only assigns a `volatile sig_atomic_t` flag.
2. Arm the one-shot alarm while the signal is blocked. Outside the wait the flag
   cannot change asynchronously. `pselect()` atomically installs a mask with
   `SIGALRM` unblocked and waits for pipe readiness or a signal. On return it
   restores the blocked mask, so an alarm already pending before entry is safe.
3. Check the alarm flag after `EINTR`; unrelated interruptions retry with a
   recomputed monotonic budget. Read the pipe nonblocking after readiness and
   distinguish data, `EAGAIN`, `EINTR`, EOF and fatal errors.
4. Cancel the alarm and consume any late owned pending notification while blocked,
   then restore the disposition and mask. Cleanup failures fail the demonstration.

Case A expects an alarm notification on an empty pipe; that expected timeout is a
successful *demonstration outcome*. Case B verifies the complete fixed payload
and cancels its alarm. A separate three-second monotonic budget detects a missing
notification; it does not promise hard realtime completion. This standalone
process assumes no outside sender uses `SIGALRM` and owns its process alarm.
A prior active alarm is replaced; this is not a drop-in library preserving timers.

---

### 4.3 Sleep APIs: Low vs. High Resolution
- **`sleep(unsigned int seconds)`**:
  - Suspends execution for whole seconds. Returns `0` on completion, or remaining unslept seconds if interrupted by an unmasked signal.
  - *Portability Pitfall*: On older UNIX platforms, `sleep()` was implemented via `alarm()` and `SIGALRM`. Never mix `sleep()` with `alarm()` or `setitimer()`.
- **`nanosleep(const struct timespec *req, struct timespec *rem)`**:
  - Nanosecond request units; effective granularity and scheduling latency depend on the implementation.
  - Standard specifies it **must not** be implemented via signals; it does not consume the process alarm timer; timer signals can still interrupt it.
  - If interrupted by a signal, returns `-1` with `errno = EINTR`. The remaining duration is written into `rem`, allowing restart loops:
    ```c
    int result;
    while ((result = nanosleep(&req, &rem)) == -1 && errno == EINTR) {
        req = rem; /* Relative restart may accumulate phase delay. */
    }
    if (result == -1) {
        perror("nanosleep");
        return EXIT_FAILURE;
    }
    ```

---

## 5. Pillar 4: POSIX Clocks & High-Resolution Timers (POSIX.1b)

POSIX.1b introduced clocks with nanosecond representation and multiple dynamic interval timers. These still have clock, scheduling and resource limitations. Compile with `-lrt` on older glibc.

### 5.1 POSIX Clock Types (`clockid_t`)

```c
#include <time.h>

int clock_gettime(clockid_t clk_id, struct timespec *tp);
int clock_getres(clockid_t clk_id, struct timespec *res);
int clock_settime(clockid_t clk_id, const struct timespec *tp);
```

| Clock ID | Characteristics | Settable? | Best Practice Use Case |
|:---|:---|:---|:---|
| **`CLOCK_REALTIME`** | System-wide wall-clock time since Epoch | Yes (`CAP_SYS_TIME`) | User timestamps, calendar logs. **Usually avoid for elapsed-time measurement** (subject to NTP step corrections and manual adjustments). |
| **`CLOCK_MONOTONIC`** | Nondecreasing elapsed time; consecutive reads may match; excludes suspend; subject to frequency adjustments | No | **Default clock for benchmarking, timeouts, and state machines.** Monotonic and immune to wall-clock resets. |
| **`CLOCK_BOOTTIME`** | Linux suspend-aware monotonic time, includes time suspended; not the same as waking the machine | No | Deadlines that should include suspend duration. |
| **`CLOCK_MONOTONIC_RAW`** | Hardware oscillator time unaffected by NTP frequency slewing | No | Raw clock-rate measurements; no NTP rate discipline, excludes suspend. Not supported by every sleep/timer API. |
| **`CLOCK_PROCESS_CPUTIME_ID`** | Total CPU time consumed by all threads in process | No | Process CPU-duration measurement; query actual clock resolution. |
| **`CLOCK_THREAD_CPUTIME_ID`** | CPU execution duration of the calling thread | No | Profiling thread workloads and identifying thread contention. |
| **`CLOCK_REALTIME_COARSE` / `CLOCK_MONOTONIC_COARSE`** | Fast in-kernel jiffy-level clock reads | No | High-throughput logging where avoiding hardware clock read overhead (VDSO) matters more than sub-millisecond precision. |

### 5.2 Absolute Sleep (`clock_nanosleep`) & Periodic Phase Control
The classical relative `nanosleep()` suffers from **Sleep Drift**:
When a process executes relative sleeps in a loop, preemption between sleep intervals and rounding up during signal restarts causes delays to accumulate:

$$\text{Actual Total Time} > \sum \text{Requested Intervals}$$

`clock_nanosleep()` can avoid this accumulation via **`TIMER_ABSTIME`**:

```c
struct timespec deadline;
if (clock_gettime(CLOCK_MONOTONIC, &deadline) == -1) {
    perror("clock_gettime");
    return EXIT_FAILURE;
}

for (;;) { /* Excerpt: a real demonstration should bound its iteration count. */
    /* Advance once per task, assuming tv_sec remains representable. */
    deadline.tv_nsec += 10000000L;
    if (deadline.tv_nsec >= 1000000000L) {
        deadline.tv_sec++;
        deadline.tv_nsec -= 1000000000L;
    }
    int error;
    do {
        error = clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME,
                                &deadline, NULL);
    } while (error == EINTR); /* Same target on every retry. */
    if (error != 0) {
        fprintf(stderr, "clock_nanosleep: %s\n", strerror(error));
        return EXIT_FAILURE; /* Direct error number, not errno. */
    }
    do_periodic_task();
}
```

> [!TIP]
> With `TIMER_ABSTIME`, if a signal interrupts `clock_nanosleep()`, there is no need to calculate remaining time. Simply re-invoke the call with the exact same `deadline`. An already-past target returns immediately. This excerpt uses a catch-up policy: execute each task in order, even if late; slow work can cause back-to-back tasks. Absolute phase targets prevent accumulated relative-sleep/restart delay, but cannot eliminate scheduling latency, missed deadlines, oscillator error or jitter. For an indefinitely running scheduler, check seconds-field overflow and select a skip/catch-up policy explicitly. The excerpt needs `<time.h>`, `<errno.h>`, `<stdio.h>`, `<stdlib.h>`, `<string.h>` and an appropriate POSIX feature namespace.

---

### 5.3 POSIX Interval Timers (`timer_create`, `timer_settime`)
Unlike `setitimer()`, which is limited to 1 timer per type per process, POSIX interval timers allow **multiple independent timers**, subject to kernel resources. On Linux each timer reserves queued-signal accounting and is constrained by `RLIMIT_SIGPENDING`; handle `timer_create()` failures.

```c
#include <signal.h>
#include <time.h>

int timer_create(clockid_t clockid, struct sigevent *sevp, timer_t *timerid);
int timer_settime(timer_t timerid, int flags,
                  const struct itimerspec *new_value, struct itimerspec *old_value);
int timer_gettime(timer_t timerid, struct itimerspec *curr_value);
int timer_delete(timer_t timerid);
```

#### Flexible Notification via `struct sigevent`:
```c
struct sigevent {
    int          sigev_notify; /* Notification method */
    int          sigev_signo;  /* Timer expiration signal */
    union sigval sigev_value;  /* User data passed to signal or thread */
    /* ... thread handler union ... */
};
```

1. **`SIGEV_SIGNAL`**: Generates a signal (standard or real-time signal `SIGRTMIN..SIGRTMAX`). The user payload `sigev_value` is made available to `sigaction` handlers through `siginfo_t.si_value` or via `sigwaitinfo()`.
2. **`SIGEV_THREAD`**: Invokes a callback as if in a new thread (`sigev_notify_function`). Ordinary thread synchronization, callback lifetime and shared-state rules still apply; it is not an asynchronous signal handler.
3. **`SIGEV_THREAD_ID` (Linux-specific)**: Directs the expiration signal to a specific kernel Thread ID (`gettid()`). Essential for multi-threaded runtime architectures.
4. **`SIGEV_NONE`**: Arm timer silently; status is queried synchronously using `timer_gettime()`.

Program 03 deliberately blocks its chosen realtime signal before creating/arming
the timer, normalizes an inherited ignored disposition, and accepts notifications
with `sigtimedwait()` in ordinary execution context. It validates `SI_TIMER` and
the cookie, checks `timer_getoverrun()`, and counts five **notifications**, not
necessarily five expirations. No asynchronous handler or `pause()` race remains.
A two-second relative wait timeout is capped by a repeatedly checked five-second
monotonic budget. `sigtimedwait()` does not use the timer clock selection; this is
not a hard monotonic overall deadline (scheduling and output may delay progress).
On teardown the timer is disarmed/deleted, a remaining owned signal is consumed
while blocked, then disposition/mask restored. If deletion or draining fails, the
signal stays blocked until this standalone process exits. Initially pending
selected signals are rejected; no outside sender may use this demo signal.

Linux `timer_create()` accepts documented clocks including REALTIME, MONOTONIC,
process/thread CPU clocks, BOOTTIME (since 2.6.39), REALTIME_ALARM and BOOTTIME_ALARM
(since 3.0, requiring `CAP_WAKE_ALARM`), and TAI (since 3.10), subject to kernel
support. RAW and COARSE query clocks are not automatically valid timer clocks.
The timer is initially disarmed; `timer_settime` with flags zero uses a relative
initial delay, and `TIMER_ABSTIME` selects an absolute initial expiration.

#### Struct `itimerspec`:
```c
struct itimerspec {
    struct timespec it_interval; /* Periodic repeat interval (0 = single-shot) */
    struct timespec it_value;    /* Initial expiration deadline (0 = disarm) */
};
```

### 5.4 Handling Timer Overruns (`timer_getoverrun`)
If a periodic timer expires multiple times while its notification signal is blocked or delayed due to CPU scheduling contention:
- At most one notification signal is queued **per POSIX timer**, even when the selected signal is realtime. This differs from ordinary realtime signal queueing.
- Additional expirations before delivery/acceptance contribute to the **overrun counter**; one notification plus its overruns represents those expirations. Counters have finite range.
- When the signal is finally accepted, retrieve missed ticks via:
  ```c
  int overruns = timer_getoverrun(timerid);
  /* or non-standard Linux field in siginfo_t: si->si_overrun */
  ```

---

## 6. Pillar 5: Linux `timerfd` Subsystem & Event-Loop Integration

### 6.1 The Event-Loop Impedance Mismatch
In high-concurrency network servers and embedded event dispatchers (e.g., using `epoll`, `poll`, or `select`), handling timers presents historical architectural hurdles:
- Asynchronous signal handlers require async-signal-safe code and careful mask/wait ordering. Synchronous signal acceptance is another option; restart/interruption behavior depends on the interface.
- Worker threads (`SIGEV_THREAD`) introduce thread synchronization overhead, mutex contention, and context switching.

### 6.2 The `timerfd` Solution
The Linux `timerfd` subsystem (available since Linux 2.6.25) represents a timer as a **standard file descriptor**. When the timer expires, the file descriptor becomes **readable** (`POLLIN` / `EPOLLIN`).

```
                    +---------------------------+
                    |  Hardware Clock / Kernel  |
                    +---------------------------+
                                  |
                           Timer Expiration
                                  v
                    +---------------------------+
                    |    timerfd (Linux VFS)    |
                    | [uint64_t expiration cnt] |
                    +---------------------------+
                                  |
                      Notifies Ready List (POLLIN)
                                  v
      +-------------------------------------------------------+
      |                  epoll_wait() Loop                    |
      |                                                       |
      |  [ Socket FD ]  --> Non-blocking TCP Read / Write     |
      |  [ timerfd   ]  --> Periodic Maintenance / Keepalive  |
      |  [ signalfd  ]  --> Graceful Shutdown Handling       |
      +-------------------------------------------------------+
```

### 6.3 `timerfd` API Specification
```c
#include <sys/timerfd.h>

int timerfd_create(int clockid, int flags);
int timerfd_settime(int fd, int flags,
                    const struct itimerspec *new_value,
                    struct itimerspec *old_value);
int timerfd_gettime(int fd, struct itimerspec *curr_value);
```

- **`timerfd_create()`**:
  - `clockid`: `CLOCK_REALTIME`, `CLOCK_MONOTONIC`; Linux also supports `CLOCK_BOOTTIME` since 3.15 and `CLOCK_REALTIME_ALARM` / `CLOCK_BOOTTIME_ALARM` since 3.11. Alarm variants require `CAP_WAKE_ALARM` and can wake a suspended system; BOOTTIME alone includes suspend but does not wake it. CPU, RAW and COARSE clocks are not timerfd clocks.
  - `flags`:
    - `TFD_NONBLOCK`: Sets non-blocking I/O on the descriptor (avoids separate `fcntl()` call).
    - `TFD_CLOEXEC`: Sets close-on-exec flag (`FD_CLOEXEC`).
- **`timerfd_settime()`**:
  - Arms or disarms the timer using `struct itimerspec`.
  - Use flag `TFD_TIMER_ABSTIME` for absolute scheduling.

### 6.4 Reading Expiration Data
When `timerfd` triggers `EPOLLIN`:
```c
uint64_t expirations;
ssize_t s = read(tfd, &expirations, sizeof(uint64_t));
if (s == sizeof(uint64_t)) {
    printf("Timer fired! Missed/Accumulated ticks: %llu\n",
           (unsigned long long)expirations);
}
```
- A successful `read()` returns an 8-byte unsigned integer (`uint64_t`) indicating the number of expirations that occurred since the last `read()` or arming call.
- If no expirations have occurred:
  - In blocking mode: `read()` blocks until the next expiration.
  - In non-blocking mode (`TFD_NONBLOCK`): returns `-1` with `errno = EAGAIN`.
- Handle `EINTR` by retrying and `EAGAIN` by returning to the readiness wait; EOF, wrong sizes and other failures are errors for Program 04. Its uint64_t total uses checked addition; a backlog may cross the five-expiration target in one read.
- When finished, close the last descriptor reference to release the timer. Instances consume file descriptors and kernel resources; handle creation failures. Program 04 checks both clock queries and descriptor cleanup, prints success only after reaching its target and closing descriptors, and uses a five-second checked budget with finite epoll waits. Scheduling or blocked output can still delay exit.

---

## 7. Comprehensive Timing Mechanism Comparison Matrix

The units below describe API representation, not accuracy or wakeup guarantees.

| Mechanism | Request units | Clock / timing domain | Multiplicity / limits | Delivery and integration |
|:---|:---|:---|:---|:---|
| `alarm()` | Whole seconds | Elapsed real time | One process alarm, shared with ITIMER_REAL | SIGALRM; one-shot |
| `setitimer()` | Microseconds | REAL elapsed, VIRTUAL user CPU, PROF user+system CPU | One per type/process | Standard signal; expirations may coalesce |
| `sleep()` | Whole seconds | Relative elapsed delay | Calling thread | Suspends thread, may return early on signal |
| `nanosleep()` | Nanoseconds | Linux MONOTONIC; POSIX specifies REALTIME but realtime steps do not alter relative duration | Calling thread | Relative sleep; EINTR remainder |
| `clock_nanosleep()` | Nanoseconds | Documented supported clocks, including MONOTONIC/REALTIME/BOOTTIME; not RAW | Calling thread | Relative or absolute; direct error-number return |
| POSIX `timer_create()` | Nanoseconds | Supported clock subset, including CPU clocks; see above | Multiple, resource/RLIMIT_SIGPENDING constrained | Signal with overruns, callback thread, or none |
| Linux `timerfd` | Nanoseconds | REALTIME/MONOTONIC/BOOTTIME and alarm variants | Multiple, descriptor/kernel resource constrained | Readable fd with uint64_t expiration count; select/poll/epoll optional |

---

## 8. Summary & Key Engineering Directives

1. **Benchmarking & Interval Measurement**: Prefer a clock chosen for the measurement, usually CLOCK_MONOTONIC for active elapsed duration. System administrators or NTP daemons can step wall-clock time backward, resulting in negative intervals. Use CLOCK_BOOTTIME when suspend time matters, CPU clocks for CPU duration, and REALTIME for calendar targets. MONOTONIC resists discontinuous realtime steps but is frequency-adjusted.
2. **Periodic Phase Targets**: When building periodic tasks, replace relative sleep loops with **`clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &target, NULL)`**.
3. **Multi-Threaded Safety**: Avoid legacy static buffer functions (`localtime`, `ctime`, `gmtime`). Always invoke their reentrant counterparts (`localtime_r`, `ctime_r`, `gmtime_r`).
4. **Asynchronous Server Architecture**: In modern event-driven engines (`epoll`), avoid signal-based timers. Use **`timerfd_create(CLOCK_MONOTONIC, TFD_NONBLOCK | TFD_CLOEXEC)`** to handle timer events uniformly alongside client socket descriptors.


## Related modules and authoritative contracts

- [Module 07 signal masks and safe acceptance](../../../02_advanced_ipc/07_signal/docs/concepts.md).
- [Module 12 readiness and multiplexing](../../12_io_model/docs/core_knowledge.md) is later-depth navigation; consult the [review history and limitations](../../../review-status.md). Review is not exhaustive certification.
- Linux man-pages: [clocks](https://man7.org/linux/man-pages/man2/clock_gettime.2.html), [absolute sleep](https://man7.org/linux/man-pages/man2/clock_nanosleep.2.html), [pselect](https://man7.org/linux/man-pages/man2/select.2.html), [signal acceptance](https://man7.org/linux/man-pages/man2/sigwaitinfo.2.html), [POSIX timer creation](https://man7.org/linux/man-pages/man2/timer_create.2.html), [overruns](https://man7.org/linux/man-pages/man2/timer_getoverrun.2.html), [timer deletion](https://man7.org/linux/man-pages/man2/timer_delete.2.html), [timerfd](https://man7.org/linux/man-pages/man2/timerfd_create.2.html), [time64 namespace](https://man7.org/linux/man-pages/man7/feature_test_macros.7.html).
