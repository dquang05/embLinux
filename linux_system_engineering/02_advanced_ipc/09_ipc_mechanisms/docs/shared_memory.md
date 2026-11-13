# Shared Memory & Memory Mapping

Shared memory allows cooperating processes to establish a common region of memory to exchange data without incurring kernel data-copying overhead.

---

## 1. Core Concepts & Taxonomy
- **Mechanism**: A region of physical memory pages is mapped into the virtual address spaces of two or more processes.
- **Performance**: Shared memory can avoid intermediate payload copies, but is not universally fastest. Ordinary accesses need no explicit transfer syscall; page faults, allocation, reclaim and synchronization can still involve the kernel. Performance depends on workload and publication protocol.
- **Responsibility**: Because the kernel provides no implicit mutual exclusion or data-boundary serialization (unlike pipes or message queues), communicating processes **must explicitly synchronize** concurrent access using mutexes, semaphores, or atomic operations.

---

## 2. Memory Mapping (`mmap`) & The Four Mapping Types

The Linux kernel provides `mmap()` to map files or devices into memory. Every memory mapping is categorized along two orthogonal axes:
1. **Sharing**: `MAP_SHARED` vs `MAP_PRIVATE`
2. **Backing Source**: File-backed vs Anonymous (`MAP_ANONYMOUS`)

This creates **Four Core Quadrants**:

```text
               |  File-backed Mapping            |  Anonymous Mapping (MAP_ANONYMOUS)
---------------+---------------------------------+--------------------------------------
MAP_SHARED     |  1. Shared File-backed          |  3. Shared Anonymous
               |  - Backed by regular disk file  |  - No disk file (RAM/swap only)
               |  - Changes visible to others    |  - Shared across fork()
               |  - Updates flushed to disk      |  - Fast IPC between related procs
---------------+---------------------------------+--------------------------------------
MAP_PRIVATE    |  2. Private File-backed         |  4. Private Anonymous
               |  - Backed by disk file          |  - No disk file (zero-initialized)
               |  - Copy-On-Write (COW) on write |  - Completely isolated to process
               |  - Used for binaries & .so libs |  - Backend for malloc() (large chunks)
```

### 2.1 Shared File-backed Mapping (`MAP_SHARED`)
- **How it works**: Maps a file on the file system into the process virtual address space.
- **Behavior**: `MAP_SHARED` permits shared updates to the same mapped region. Cooperating processes still need synchronization/publication ordering; visibility is not durable storage. Dirty file pages are subject to filesystem writeback policy.
- **Writeback**: `msync()` with `MS_SYNC` requests mapped-file writeback and waits for completion; check 0 versus -1/errno. POSIX describes `MS_ASYNC` as scheduling writeback, but on Linux since 2.6.19 it is effectively a no-op for scheduling because dirty pages are tracked independently. Neither shared visibility nor this call alone proves transaction/power-loss durability; anonymous shared mappings have no ordinary persistent file. See [Module 10 msync](../../10_memory_management/docs/advanced_optimizations.md), [Module 12 durability](../../../03_system_and_io/12_io_model/docs/core_knowledge.md) and [msync(2)](https://man7.org/linux/man-pages/man2/msync.2.html).

### 2.2 Private File-backed Mapping (`MAP_PRIVATE` & Copy-On-Write)
- **Contract**: `MAP_PRIVATE` modifications are private to the writing process and are not written back to the file. Writes require `PROT_WRITE`; a fault does not grant permission to modify a truly read-only mapping.
- **COW**: Linux can share eligible pages until a write-protection fault requires private writable storage. It may copy or reuse a page depending on mapping/page ownership; later writes to an already private writable page need not copy again. This is not a claim that every write allocates a page.
- Keep this operational shared/private distinction for IPC. [Module 10 VM/COW mechanics](../../10_memory_management/docs/core_knowledge.md) provides the deeper treatment; [Module 04 fork](../../../01_foundation/04_process/docs/process_creation_execution.md) covers inheritance. Value isolation in an example is not a measurement of physical page sharing/copying.

### 2.3 Shared Anonymous Mapping (`MAP_SHARED | MAP_ANONYMOUS`)
- **How it works**: Allocates memory not backed by any file. The `fd` parameter to `mmap()` is passed as `-1` (with `offset = 0`).
- **Legacy Alternative**: On older UNIX/BSD systems lacking `MAP_ANONYMOUS`, opening `/dev/zero` read/write and mapping it with `MAP_SHARED` achieves the exact same behavior.
- **IPC Mechanics**:
  - Memory is initialized to zero.
  - The mapping must be created **before** calling `fork()`.
  - Upon `fork()`, the child process inherits the memory mapping, and both parent and child share the same physical pages. Writes by parent or child are immediately visible to both.
  - Ceases to exist when all processes unmap it (`munmap()`) or terminate. No files are left on disk.

### 2.4 Private Anonymous Mapping (`MAP_PRIVATE | MAP_ANONYMOUS`)
- **How it works**: Allocates a private, zero-filled memory block isolated to the calling process.
- **Primary Use Case**: Memory allocators like `glibc` `malloc()` use this for allocations exceeding `MMAP_THRESHOLD` (typically $\ge 128$ KB) to avoid fragmentation of the process data segment (heap / `brk()`).

---

## 3. POSIX Shared Memory

POSIX Shared Memory provides a file-descriptor-based interface conforming to POSIX standards, creating objects in a memory-backed file system (`tmpfs`).

- **API Lifecycle**:
  - `shm_open()`: Creates or opens a named shared memory object (names conventionally begin with `/`). Returns a file descriptor.
  - `ftruncate()`: Sets the initial size of the shared memory object (newly created objects have size 0).
  - `mmap()`: Maps the object into virtual memory using `MAP_SHARED`.
  - `munmap()`: Detaches the mapping from the process address space.
  - `close()`: Closes the file descriptor.
  - `shm_unlink()`: Removes the object name from the system. The memory persists until all processes close and unmap it.
- **Linux Implementation Details**:
  - Objects are stored under the `/dev/shm` virtual filesystem (`tmpfs`).
  - You can inspect active POSIX shared memory segments with `ls -la /dev/shm` and remove orphaned segments with `rm /dev/shm/<name>`.
  - Standard file operations like `fstat()`, `fchmod()`, and `fchown()` apply directly.

---

## 4. System V Shared Memory & `IPC_PRIVATE`

System V Shared Memory uses keys (`key_t`) and integer IPC identifiers (`shmid`).

- **API Lifecycle**:
  - `shmget()`: Allocates or locates a segment.
  - `shmat()`: Attaches the segment into the calling process address space.
  - `shmdt()`: Detaches the segment.
  - `shmctl()`: Control commands (`IPC_RMID` to mark for deletion, `IPC_STAT`, `SHM_LOCK`).
- **The True Meaning of `IPC_PRIVATE`**:
  - A common misconception is that `IPC_PRIVATE` allocates "private unshared memory".
  - In reality, `IPC_PRIVATE` (defined as `(key_t) 0`) instructs `shmget()` to **always create a brand-new shared memory segment** and return its identifier (`shmid`). The key remains the special constant `IPC_PRIVATE`; it is not a newly generated unique lookup key or a privacy guarantee.
  - It is specifically intended for **cooperating related processes** (parent-child). The parent creates the segment using `IPC_PRIVATE`, calls `fork()`, and the child inherits the `shmid` (or attaches to it), sharing the memory segment completely.
- **Addressing and Relocation**:
  - Since different processes may attach the same shared memory segment at different virtual memory addresses, **storing absolute pointers inside shared memory is unsafe**.
  - Always store **relative byte offsets** or array indexes when constructing linked lists, trees, or queue structures in shared memory.

---

## 5. Synchronization Inside Shared Memory

Because shared bytes provide no implicit publication or mutual exclusion protocol, processes must coordinate access to shared structures:

1. **POSIX Unnamed Semaphores (`sem_t`)**:
   - Resides directly inside the shared memory structure.
   - Initialized via `sem_init(sem_t *sem, int pshared, unsigned int value)`.
   - **Crucial Parameter**: Setting `pshared = 1` tells the kernel that this semaphore is shared between processes (rather than threads within the same process).
2. **Process-Shared Pthread Mutexes**:
   - `pthread_mutexattr_setpshared(&attr, PTHREAD_PROCESS_SHARED)`.
   - `pthread_mutex_init(&shm->mutex, &attr)`.
3. **Atomic Operations & Lock-free Rings**:
   - Using C11 atomics (`stdatomic.h`) or GCC built-ins for single-producer single-consumer (SPSC) circular ring buffers.


## 6. One-shot publication and creator ownership in the examples

Example 07 exclusively creates unique POSIX shm and semaphore names. It resizes only the object it created, maps it, unlinks its owned names early, and closes the shm descriptor once the mapping keeps the object alive. The child inherits the mapping and semaphore handle. A name collision fails without truncating, opening for reuse or unlinking another object.

Its readiness semaphore starts at **zero**. The parent finishes writing and then posts; only a successful reader wait permits reading. A semaphore initialized to one would provide mutual exclusion but would not establish writer-before-reader readiness. No scheduling delay substitutes for publication. Example 04 similarly checks each writer/reader token operation. Example 08 uses process-shared unnamed semaphores in shared anonymous memory and checks publication/peer failure; its output demonstrates private-write isolation rather than inspecting physical page copies.

Each process releases its own mapping/handles. The creator unwinds successful allocations on setup/fork failure, and the parent reaps its exact child before synchronization-object destruction. A failed cleanup call is reported and makes the example fail; an OS refusal to remove an owned object cannot be repaired by deleting unrelated objects.

Contracts: [shm_open(3)](https://man7.org/linux/man-pages/man3/shm_open.3.html), [sem_wait(3)](https://man7.org/linux/man-pages/man3/sem_wait.3.html).
