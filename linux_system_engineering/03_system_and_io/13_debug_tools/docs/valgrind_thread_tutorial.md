# Valgrind Labs — Thread Concurrency & Synchronization (Helgrind)


> **Execution and evidence scope:** Use the fresh disposable workspace and
> `lab_run` supervisor in [the README](../README.md#disposable-workspace-and-bounds).
> Compile-only blocks do not authorize executing their deliberate bugs. All old
> addresses, line numbers, frame numbers, timings and reports below are
> **illustrative**, not portable predictions or newly captured tool output.
> Undefined behavior need not crash or emit a particular signal/diagnostic.
> Instrumentation changes timing. Prefer the four finite sources for practice;
> historical corruption/recursion/deadlock snippets are opt-in source studies,
> outside the default build/run sequence. See the [review history and limitations](../../../review-status.md); review is not exhaustive verification.


> **Target Audience:** Developers familiar with basic `pthread` programming who are new to Helgrind.  
> **Objective:** Through 2 hands-on labs, master using Helgrind to detect data races and deadlocks in multithreaded C programs.

---

## What is Helgrind?

**Helgrind** is a specialized Valgrind tool designed to detect synchronization errors in POSIX pthreads programs. It monitors all mutex lock/unlock operations and memory accesses to shared variables, reporting issues with exact function names and line numbers.

Helgrind detects:

| Error Category | How Helgrind Detects It |
| :--- | :--- |
| **Data Race** | Conflicting accesses in different threads, at least one non-atomic and a write, without appropriate happens-before ordering; a C data race is undefined behavior. |
| **Deadlock** | Observed inconsistent acquisition order can warn about a potential deadlock; actual circular wait needs thread-state evidence. |

---

## Environment Setup

### Installation

The following package command is a proposal requiring separate user approval and credentials; it is not an automatic lab execution step.

```bash
# Ubuntu / Debian (Helgrind is packaged inside valgrind)
sudo apt-get install valgrind

lab_run valgrind --version
```

### Compilation Flags — Recommended `-g`, Required Thread Build Configuration

```bash
gcc -g -pthread -o my_program my_program.c
#    │   │
#    │   └── Links the POSIX threads library
#    └────── Preserves DWARF debug symbols — allows Helgrind to show file names and line numbers
```

### Execution Command

```bash
# Run Helgrind to detect data races and deadlocks
lab_run valgrind --tool=helgrind ./my_program
```

### Reading Helgrind Output

```text
==619== Possible data race during read of size 4 at 0x10C014 by thread #3
                                  ↑ Error type: 4-byte read (e.g., int) raced by thread #3

==619== Locks held: none
         ↑ Thread #3 held NO locks while accessing this variable!

==619==    at 0x1091BE: increment (01_data_race.c:8)
            ↑ Line 8 inside increment() — location of the conflicting access

==619== This conflicts with a previous write of size 4 by thread #2
                                        ↑ Conflicted with an earlier WRITE by thread #2

==619==  Address 0x10c014 is 0 bytes inside data symbol "counter"
                                          ↑ Pinpoints the exact global variable "counter"
```

---

## Lab 1 — Data Race

### Learning Objectives
- Identify data race signatures via `Possible data race` and `Locks held: none`.
- Understand why `counter++` is not atomic (read-modify-write cycle).
- Accurately determine the contested variable via `data symbol "..."` in the report.

### Problem Scenario
Two concurrent threads increment a shared integer variable `counter` 100,000 times each. Expected total: 200,000.
`counter++` is a non-atomic read-modify-write at source level; its machine instruction sequence varies. The unprotected C data race is undefined behavior, not merely a promise of lost updates.

### Buggy Code — `buggy/01_data_race.c`

```c
#include <stdio.h>
#include <pthread.h>

#include <stdlib.h>
#include <string.h>

static void required(int error, const char *operation) {
    if (error) {
        fprintf(stderr, "%s: %s\n", operation, strerror(error));
        _Exit(EXIT_FAILURE); /* Uncertain lock/join ownership: end all workers. */
    }
}

int counter = 0;  // Shared global state — UNPROTECTED!

void *increment(void *arg) {
    (void)arg;
    for (int i = 0; i < 100000; i++) {
        counter++;  // BUG: Concurrent non-atomic read-modify-write!
    }
    return NULL;
}

int main(void) {
    pthread_t threads[2];
    void *(*workers[2])(void *) = {increment, increment};
    size_t created = 0;
    int failed = 0;
    for (; created < 2; ++created) {
        int error = pthread_create(&threads[created], NULL, workers[created], NULL);
        if (error) { fprintf(stderr, "pthread_create: %s\n", strerror(error)); failed = 1; break; }
    }
    for (size_t i = 0; i < created; ++i) required(pthread_join(threads[i], NULL), "join");
    if (!failed && printf("Result: %d (Expected: 200000)\n", counter) < 0) failed = 1;
    return failed || fflush(stdout) == EOF;
}
```

### Debugging Strategy
1. **Confirm the Data Race**: Run under Helgrind, inspect `Possible data race` and `Locks held: none`.
2. **Identify the Contested Symbol**: Look for `Address ... is inside data symbol "counter"`.
3. **Analyze Conflicting Threads**: Check `by thread #3` conflicting with `write ... by thread #2`.

> **Note on Data Races:** Helgrind uses the **Happens-Before** algorithm. It does not need the race to actively corrupt data during the run; it detects the *potential* for a race based on lock histories even if the program printed 200000. A clean tool run covers only the observed accesses/synchronization, not every schedule or custom primitive.

### Compilation and Execution

```bash
gcc -g -pthread -o 01_data_race 01_data_race.c
lab_run ./01_data_race
# Output may intermittently print 200000 or a corrupted smaller value
```

### Analyzing with Helgrind

```bash
lab_run valgrind --tool=helgrind ./01_data_race
```

**Helgrind Report:**
```text
==619== Helgrind, a thread error detector
==619== Command: ./01_data_race
==619==
==619== ---Thread-Announcement------------------------------------------
==619== Thread #3 was created
==619==    by 0x109235: main (01_data_race.c:16)
==619== Thread #2 was created
==619==    by 0x109218: main (01_data_race.c:15)
==619==
==619== Possible data race during read of size 4 at 0x10C014 by thread #3
==619== Locks held: none
==619==    at 0x1091BE: increment (01_data_race.c:8)
==619==
==619== This conflicts with a previous write of size 4 by thread #2
==619== Locks held: none
==619==    at 0x1091C7: increment (01_data_race.c:8)
==619==  Address 0x10c014 is 0 bytes inside data symbol "counter"
==619==
==619== ERROR SUMMARY: 2 errors from 2 contexts
```

### The Fix — `01_data_race_fixed.c`
Protect critical sections with a mutual exclusion lock (`pthread_mutex_t`).

```c
#include <stdio.h>
#include <pthread.h>

#include <stdlib.h>
#include <string.h>

static void required(int error, const char *operation) {
    if (error) {
        fprintf(stderr, "%s: %s\n", operation, strerror(error));
        _Exit(EXIT_FAILURE); /* Uncertain lock/join ownership: end all workers. */
    }
}

int counter = 0;
pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;  // FIX: Mutex lock

void *increment(void *arg) {
    (void)arg;
    for (int i = 0; i < 100000; i++) {
        required(pthread_mutex_lock(&lock), "pthread mutex operation");    // FIX: Acquire lock before access
        counter++;
        required(pthread_mutex_unlock(&lock), "pthread mutex operation");  // FIX: Release lock immediately
    }
    return NULL;
}

int main(void) {
    pthread_t threads[2];
    void *(*workers[2])(void *) = {increment, increment};
    size_t created = 0;
    int failed = 0;
    for (; created < 2; ++created) {
        int error = pthread_create(&threads[created], NULL, workers[created], NULL);
        if (error) { fprintf(stderr, "pthread_create: %s\n", strerror(error)); failed = 1; break; }
    }
    for (size_t i = 0; i < created; ++i) required(pthread_join(threads[i], NULL), "join");
    required(pthread_mutex_destroy(&lock), "destroy");
    if (!failed && printf("Result: %d (Expected: 200000)\n", counter) < 0) failed = 1;
    return failed || fflush(stdout) == EOF;
}
```

**Verification:**
```bash
gcc -g -pthread -o 01_data_race_fixed 01_data_race_fixed.c
lab_run valgrind --tool=helgrind ./01_data_race_fixed
# Output: ERROR SUMMARY: 0 errors from 0 contexts
```

---

## Lab 2 — Deadlock (Lock Order Inversion)

### Learning Objectives
- Identify deadlocks: process hangs indefinitely without crashing.
- Interpret `Exiting thread still holds N lock` in Helgrind crash/termination logs.
- Enforce the golden rule of concurrency: **Lock acquisition must follow a globally consistent hierarchy**.

### Problem Scenario
- Thread 1 acquires `lockA` $\rightarrow$ attempts to acquire `lockB`.
- Thread 2 acquires `lockB` $\rightarrow$ attempts to acquire `lockA`.
- If both threads execute concurrently, Thread 1 holds A and waits for B, while Thread 2 holds B and waits for A (Circular Wait Deadlock).

### Buggy Code — `buggy/02_deadlock.c`

```c
#include <stdio.h>
#include <pthread.h>
#include <unistd.h>

#include <stdlib.h>
#include <string.h>

static void required(int error, const char *operation) {
    if (error) {
        fprintf(stderr, "%s: %s\n", operation, strerror(error));
        _Exit(EXIT_FAILURE); /* Uncertain lock/join ownership: end all workers. */
    }
}

pthread_mutex_t lockA = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t lockB = PTHREAD_MUTEX_INITIALIZER;

void *thread1_fn(void *arg) {
    (void)arg;
    required(pthread_mutex_lock(&lockA), "pthread mutex operation");   // Thread 1: holds lockA
    printf("Thread 1: acquired lockA, waiting for lockB...\n");
    sleep(1);
    required(pthread_mutex_lock(&lockB), "pthread mutex operation");   // Blocks: Thread 2 holds lockB!
    printf("Thread 1: acquired both locks\n");
    required(pthread_mutex_unlock(&lockB), "pthread mutex operation");
    required(pthread_mutex_unlock(&lockA), "pthread mutex operation");
    return NULL;
}

void *thread2_fn(void *arg) {
    (void)arg;
    required(pthread_mutex_lock(&lockB), "pthread mutex operation");   // Thread 2: holds lockB
    printf("Thread 2: acquired lockB, waiting for lockA...\n");
    sleep(1);
    required(pthread_mutex_lock(&lockA), "pthread mutex operation");   // Blocks: Thread 1 holds lockA!
    printf("Thread 2: acquired both locks\n");
    required(pthread_mutex_unlock(&lockA), "pthread mutex operation");
    required(pthread_mutex_unlock(&lockB), "pthread mutex operation");
    return NULL;
}

int main(void) {
    pthread_t threads[2];
    void *(*workers[2])(void *) = {thread1_fn, thread2_fn};
    size_t created = 0;
    int failed = 0;
    for (; created < 2; ++created) {
        int error = pthread_create(&threads[created], NULL, workers[created], NULL);
        if (error) { fprintf(stderr, "pthread_create: %s\n", strerror(error)); failed = 1; break; }
    }
    for (size_t i = 0; i < created; ++i) required(pthread_join(threads[i], NULL), "join");
    required(pthread_mutex_destroy(&lockA), "destroy A");
    required(pthread_mutex_destroy(&lockB), "destroy B");
    if (!failed && puts("Completed!") == EOF) failed = 1;
    return failed || fflush(stdout) == EOF;
}
```

### Analyzing with Helgrind
Depending on scheduling, the intentional program may circularly wait. Do not run it without the README supervisor. Ctrl+C normally generates SIGINT; explicit SIGTERM is a different signal. A report of a held lock at termination alone does not prove deadlock:

```bash
lab_run valgrind --tool=helgrind ./02_deadlock
# Use lab_run external bounds; do not rely on a person to stop a hung tool.
```

**Helgrind Report:**
```text
==651== Process terminating with default action of signal 15 (SIGTERM)
==651== Thread #2: Exiting thread still holds 1 lock
==651==    at 0x4910100: pthread_mutex_lock (pthread_mutex_lock.c:93)
==651==    by 0x10924F: thread1_fn (02_deadlock.c:12)
==651==
==651== Thread #3: Exiting thread still holds 1 lock
==651==    at 0x4910100: pthread_mutex_lock (pthread_mutex_lock.c:93)
==651==    by 0x1092CA: thread2_fn (02_deadlock.c:23)
==651==
==651== ERROR SUMMARY: 2 errors from 2 contexts
```

### Trace Analysis
```
Thread #2 (thread1_fn):
  Holds:   lockA (line 10)
  Waiting: lockB (blocked at line 12)
            ↓
Thread #3 (thread2_fn):
  Holds:   lockB (line 20)
  Waiting: lockA (blocked at line 23)
            ↓
  → Thread #2 waits for Thread #3 to release lockB
  → Thread #3 waits for Thread #2 to release lockA
  → CIRCULAR DEPENDENCY: Neither thread can proceed!
```

### The Fix — `02_deadlock_fixed.c`
Enforce identical lock ordering (`lockA` $\rightarrow$ `lockB`) across all worker threads.

**Replacement fragment (not standalone):** Copy complete `02_deadlock.c` above to `02_deadlock_fixed.c`; replace both worker functions below. Keep its required helper, globals, tracked create/join main and post-join destruction.

```c
void *thread1_fn(void *arg) {
    (void)arg;
    required(pthread_mutex_lock(&lockA), "pthread mutex operation");   // Order: A then B
    printf("Thread 1: acquired lockA\n");
    sleep(1);
    required(pthread_mutex_lock(&lockB), "pthread mutex operation");
    printf("Thread 1: acquired both locks\n");
    required(pthread_mutex_unlock(&lockB), "pthread mutex operation");
    required(pthread_mutex_unlock(&lockA), "pthread mutex operation");
    return NULL;
}

void *thread2_fn(void *arg) {
    (void)arg;
    required(pthread_mutex_lock(&lockA), "pthread mutex operation");   // Order: A then B (CONSISTENT!)
    printf("Thread 2: acquired lockA\n");
    sleep(1);
    required(pthread_mutex_lock(&lockB), "pthread mutex operation");
    printf("Thread 2: acquired both locks\n");
    required(pthread_mutex_unlock(&lockB), "pthread mutex operation");
    required(pthread_mutex_unlock(&lockA), "pthread mutex operation");
    return NULL;
}
```

**Verification:**
```bash
gcc -g -pthread -o 02_deadlock_fixed 02_deadlock_fixed.c
lab_run valgrind --tool=helgrind ./02_deadlock_fixed
# Output: ERROR SUMMARY: 0 errors from 0 contexts
```

---

## Summary & Quick Reference

| Error Type | Symptoms | Helgrind Indication | Root Cause | Remediation |
| :--- | :--- | :--- | :--- | :--- |
| **Data Race** | Non-deterministic results, corrupted state | `Possible data race` + `Locks held: none` | Unsynchronized concurrent memory access | Guard all accesses with a shared `pthread_mutex_t` |
| **Potential ordering problem / actual deadlock** | Order warning or blocked threads | A held-lock-at-exit message alone is not proof; inspect wait dependencies | Actual circular wait requires relevant ownership/wait state | Consistent lock ordering prevents this class of cycle |

### Golden Rules for Embedded Multithreading
1. **Synchronization / Ownership**: Establish happens-before or exclusive ownership for conflicting accesses. A consistent mutex policy is one approach; atomics and other valid synchronization also exist.
2. **Global Lock Hierarchy**: Establish and document a strict acquisition order (e.g., Level 1 $\rightarrow$ Level 2) to eliminate deadlocks.
3. **Minimize Critical Section Scope**: Unlock as soon as data processing is complete; avoid calling blocking functions (`sleep()`, disk I/O, network calls) while holding locks.
4. **CI Integration**: Run Helgrind as part of automated unit and integration tests to catch synchronization defects before deployment.

## Finite practical diagnostic

[04_thread_lab.c](../src/04_thread_lab.c) defaults to a checked two-worker mutex
counter. A separate `order` mode takes A/B then B/A **in one thread**, so Helgrind
can warn about observed order without any concurrent circular wait. All pthread
errors are direct error numbers. Creation tracks only initialized handles;
created workers are joined before inspecting shared state/destroying locks. A
failed lock/unlock/join uses explicit whole-process failure, avoiding guesses
about unresolved ownership or completion. This is a teaching failure policy,
not a reusable cooperative shutdown framework.

```bash
lab_run ./build/04_thread_lab sync
lab_run valgrind --tool=helgrind --error-exitcode=97 ./build/04_thread_lab sync
lab_run valgrind --tool=helgrind --error-exitcode=97 ./build/04_thread_lab order
```

The last tool command is expected to report a lock-order warning/exit97 while
the target returns0. It is not evidence of an actual deadlock. Helgrind's graph
uses observed acquisitions; a first actual deadlock can block before sufficient
order edges exist. Inspect owned thread backtraces and wait/ownership relationships
where debugging is permitted. Neither matching counts nor clean instrumentation
proves race freedom across all schedules; custom synchronization may need tool
annotations. Read-only/atomic/ownership-transfer designs need not share a mutex.

[Helgrind manual](https://valgrind.org/docs/manual/hg-manual.html),
[pthread errors](https://man7.org/linux/man-pages/man7/pthreads.7.html).
