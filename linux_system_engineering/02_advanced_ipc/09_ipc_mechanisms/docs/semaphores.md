# Semaphores

System V Semaphores are an IPC mechanism used for synchronization rather than data transfer. They are kernel-maintained integers with values >= 0.

## 1. System V Semaphores Overview
- Semaphores are allocated in **sets** (groups). You can operate on one or multiple semaphores atomically.
- **Operations Supported**:
  - Add to a value (releases a resource).
  - Subtract from a value (reserves a resource). If the result would be < 0, the process blocks.
  - Wait for the value to equal 0. Blocks if the value != 0.
- **Associated Data Structure**: `semid_ds` (contains timestamps, permissions, number of semaphores).
- **System Calls**:
  - `semget()`: Creates a new set or opens an existing one.
  - `semctl()`: Control operations (`SETVAL`, `GETVAL`, `IPC_RMID`, etc.). Requires a custom `union semun` defined by the user for certain calls.
  - `semop()`: Performs one or more operations atomically using an array of `struct sembuf`.

## 2. Semaphore Initialization Race Condition
System V Semaphores separate creation (`semget`) and initialization (`semctl`). If multiple peer processes attempt to create and initialize the semaphore concurrently, a race condition occurs.
- **Creation and publication**: Only the successful `IPC_CREAT | IPC_EXCL` creator initializes the values. `SETVAL`/`SETALL` update `sem_ctime`, but **do not set `sem_otime`**. After all initialization succeeds, the creator must perform a successful value-preserving `semop()` to publish initialization through `sem_otime`.
- For a semaphore initialized to 1, an atomic two-operation array `{sem_num=0, sem_op=-1}` followed by `{sem_num=0, sem_op=+1}` leaves the value at 1 and sets `sem_otime`. For a semaphore known to be zero, a successful wait-for-zero (`sem_op=0`) is another value-preserving publication operation. Check the operation result; do not announce readiness after failure.
- Other unrelated peers may poll `semctl(IPC_STAT)` for nonzero `sem_otime`, with a finite deadline, paced retries and error handling (including a creator that dies before publication). A successful publication must follow **all** initialization, not a partially initialized set.
- The supplied `IPC_PRIVATE` examples initialize before fork; children cannot reach the set until that initialization has completed, so they do not need this unrelated-peer discovery protocol.

## 3. SEM_UNDO and Process Termination
If a process reserves a semaphore and unexpectedly terminates, it can leave the resource unavailable without a recovery protocol.
- Using the `SEM_UNDO` flag with `semop()` tells the kernel to track the process's adjustments (in a `semadj` variable) and automatically revert them upon termination.

## 4. Binary Semaphores for Mutual Exclusion
A common protocol built on System V Semaphores; semaphores do not enforce mutex-style owner-only release.
- Value `1` = Available/Free.
- Value `0` = Reserved/In-use.
- **Reserve (P/Wait/Down)**: `semop` with `-1`.
- **Release (V/Post/Up)**: `semop` with `+1`.

## 5. POSIX Semaphores
POSIX Semaphores provide a simpler API compared to System V Semaphores and come in two types: Named (accessible by unrelated processes via a name starting with `/`) and Unnamed (residing in shared memory for processes or threads).
- **Key Differences from System V**:
  - **Single Operations**: `sem_wait()` and `sem_post()` operate on just one semaphore at a time, incrementing or decrementing by exactly 1.
  - **Simpler Initialization**: Named semaphores are created and initialized atomically using `sem_open()`, avoiding the race condition inherent in System V Semaphores.
  - **Reference Counted**: Safe deletion via `sem_close()` and `sem_unlink()`.
  - No wait-for-zero operation.
- **Named Semaphores API**:
  - `sem_open()`: Creates/opens a named semaphore; the initial value is applied only on creation, not when opening an existing object.
  - `sem_wait()`: Decrements the semaphore. Blocks if value is 0.
  - `sem_post()`: Increments the semaphore.
  - `sem_close()`: Closes the semaphore for the calling process.
  - `sem_unlink()`: Removes the semaphore name and marks it for deletion.
- **Linux Specifics**:
  - Named semaphores are created as small POSIX shared memory objects in `/dev/shm` (names prefixed with `sem.`).


## 6. Example failure and lifetime policy

A failed reserve/wait does not grant access or justify a matching release. Check every protocol-critical acquire/post, retry EINTR as appropriate and report other errors. Example 03 keeps balanced SEM_UNDO on acquire and release, and deliberately permits either process to acquire first. Example 04 uses tokens for writer/reader publication without blindly applying SEM_UNDO to notification counts. Both use Linux `semtimedop()` with a three-second monotonic budget recomputed after interruption.

Examples 06–08 use `sem_timedwait()` with a single three-second absolute CLOCK_REALTIME deadline retained on EINTR. A backwards wall-clock change can extend a POSIX timed wait. Parents also bound child completion; the parent waits in examples 06/08 retain this realtime-clock limitation. These are finite laboratory examples, not hard realtime supervisors. No sleep determines correctness.

Named semaphore examples use per-invocation exclusive creation and early unlink; the inherited handles remain valid. Only successful initialization is destroyed, and example 08 destroys shared unnamed semaphores only after confirming the child has been reaped. On local protocol failure a parent cancels its exact owned child before cleanup. SIGKILL/crash of the parent is outside the cooperative cleanup promise.

Contracts: [semctl(2)](https://man7.org/linux/man-pages/man2/semctl.2.html), [semop(2)](https://man7.org/linux/man-pages/man2/semop.2.html), [sem_wait(3)](https://man7.org/linux/man-pages/man3/sem_wait.3.html), [sem_open(3)](https://man7.org/linux/man-pages/man3/sem_open.3.html).
