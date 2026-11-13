# Core Foundations: Linux Memory Management

This document details the fundamental memory management concepts and APIs required for Embedded Linux and Systems Engineering.

---

## 1. Memory Architecture & Paging Mechanisms

### 1.1 Memory Management Unit (MMU)
- The **MMU** is a hardware component residing between the CPU core and physical memory.
- In this MMU-based Linux user-space model, programs use **Virtual Addresses**. The MMU translates mapped accesses using page tables; mapping a virtual range does not alone establish that all of its pages already reside in RAM.
- If a process attempts to access a virtual address outside its mapped address space or violates permissions (e.g., writing to read-only code segment), the MMU raises a hardware exception, translated by the Linux kernel into a `SIGSEGV` (Segmentation Fault).

### 1.2 Paging (Fixed-Size Allocation)
- **Frames and Pages**:
  - Physical memory is partitioned into fixed-size blocks called **Frames** (Page Frames).
  - Virtual memory is divided into blocks of identical size called **Pages** (commonly 4KB on x86/ARM, though configurable on some architectures to 16KB or 64KB).
- **Paging and Fragmentation**:
  - Base virtual pages can map noncontiguous physical frames, reducing the need for contiguous physical allocations. This does not eliminate physical fragmentation for higher-order allocations such as huge pages.
  - Minor **Internal Fragmentation** remains, limited to unused space within the final allocated page of a region.

### 1.3 Demand Paging
- Linux commonly uses **Demand Paging** (lazy population). A new mapping may reserve virtual space before allocating private physical pages; anonymous reads may initially use a shared zero page. Prefaulting, locking, existing file-cache pages and mapping flags can change residency before an explicit application access.
- **Page Fault Handling Lifecycle**:
  1. CPU references a virtual address whose Page Table Entry (PTE) has its "Present" bit cleared (0).
  2. MMU raises a hardware **Page Fault** trap to the OS kernel.
  3. The kernel validates the address against the process's Virtual Memory Areas (VMAs, represented by `vm_area_struct`).
  4. If invalid, the kernel delivers `SIGSEGV` to terminate the process.
  5. For a valid access, the kernel resolves the demand fault as needed: for example zero-fill anonymous memory, map an already cached page, or load file/swap contents. A page fault does not necessarily perform disk I/O. It updates the relevant mapping/protection state. COW write-protection faults are discussed separately below.
  6. The CPU restarts the faulting instruction transparently.

### 1.4 Copy-On-Write (COW)
- Linux commonly implements inherited **eligible private writable mappings** with COW after `fork()`, rather than immediately copying their full contents. Page tables and other process state still require work: fork is not instantaneous or cost-free.
- While such a physical page is shared for COW, write protection can trap the first write. The kernel may create a private copy or reuse an exclusively owned page when possible; subsequent writes to an already private writable page do not necessarily copy again.
- Page granularity depends on the architecture and mapping (including huge pages); 4 KiB is only a common base-page example.
- **`MAP_SHARED` retains shared-update semantics across fork.** It is not converted into private COW storage. Truly read-only mappings also do not become writable merely because an access faults.
- This matches the process-lifecycle summary in Module 04 and the private/shared distinction in Module 09. The current `mmap_ipc_demo` demonstrates the shared case, not a measurement of physical COW page sharing.

---

## 2. Dynamic Memory Allocation APIs

### 2.1 Heap Management via `brk()` and `sbrk()`
- A traditional program-break heap is a contiguous virtual range, often illustrated as growing upwards from `.bss`. An allocator can also use separate mappings/arenas; this diagram is not a universal layout for every allocation or ABI.
- The upper boundary of the heap is designated as the **Program Break**.
- Program-break interfaces (libc declarations; `sbrk()` is not a separate Linux system call):
  - `int brk(void *end_data_segment);`: Sets the program break to an absolute virtual address.
  - `void *sbrk(intptr_t increment);`: Adjusts the program break by an offset (increment). Passing `0` returns the current program break.
- Expanding a virtual range commonly defers data-page backing until faults; locking, prefaulting and configuration can change this. Virtual size and physical residency are distinct.

### 2.2 Heap Allocator: `malloc()` and `free()`
- On glibc, the allocator commonly obtains storage using the program-break heap and anonymous mappings (ptmalloc). ISO C specifies allocation behavior, not this implementation, its layout or its choice of kernel API.
- **Chunk Metadata**:
  - A typical glibc chunk has internal header information such as size/state flags. Layout and placement depend on allocator, version and ABI; they are not a public allocation API contract.
  - The returned pointer designates the allocated object. Computing/reading a word before it is outside defined ISO C object bounds, even if a particular allocator happens to place a header there.
- **Vulnerability to Metadata Corruption**:
  - Out-of-bounds writes can corrupt allocator state or other data. Both the metadata inspection and corruption in the intentionally unsafe lab invoke undefined behavior; even the earlier read is not defined introspection.
  - Allocator checks may diagnose some corruption, possibly at free or later, but no particular message, signal or crash timing is guaranteed. Returning without a crash does not validate the invalid accesses. Use the README unsafe-lab boundaries; do not execute that lab in routine acceptance tests.
- **Reclaiming Behavior**:
  - `free()` may keep chunks in allocator structures (such as glibc bins/tcache) for reuse; it need not return storage to the OS immediately.
  - Depending on allocator state/tuning, storage may be returned by unmapping regions or shrinking/trimming a suitable heap range. Top-of-heap trimming thresholds are implementation parameters, not ISO C guarantees.

### 2.3 Other Allocation APIs
- **`calloc(size_t nmemb, size_t size)`**:
  - Allocates memory for an array of `nmemb` elements and initializes all bytes to zero.
- **`realloc(void *ptr, size_t size)`**:
  - For a nonzero size, resizes an allocation, possibly moving it and preserving data up to the smaller size. On allocation failure it returns NULL and leaves the original allocation valid: use a temporary pointer before replacing the owner. Avoid relying on version/standard-dependent zero-size behavior.
- **`alloca(size_t size)` (compiler/library extension, not ISO C or POSIX)**:
  - Commonly allocates in the caller's **stack frame** using a compiler built-in; exact instructions, alignment and stack-growth direction depend on the compiler/ABI.
  - Its storage is automatically reclaimed when the calling function returns, but there is no universal instruction count or timing guarantee. Large allocations may require stack probes or page faults.
  - **Rules**:
    - **Never** call `free()` on pointers returned by `alloca()`.
    - Excessive allocation easily causes **Stack Overflow**, resulting in silent stack corruption or immediate process crashes.

---

## 3. Memory Mappings (`mmap`) & IPC

### 3.1 The `mmap()` System Call
- `mmap()` creates a new mapping in the virtual address space of the calling process:
  ```c
  void *mmap(void *addr, size_t length, int prot, int flags, int fd, off_t offset);
  ```
- **Protection Flags (`prot`)**:
  - `PROT_READ`: Region can be read.
  - `PROT_WRITE`: Region can be written.
  - `PROT_EXEC`: Region can execute code.
  - `PROT_NONE`: Region cannot be accessed (useful for guard pages).

### 3.2 Classification of Mappings
1. **File-Backed Mapping**:
   - Maps a region of an opened file (`fd`) directly into virtual memory. Accessing memory corresponds to reading/writing the file.
2. **Anonymous Mapping (`MAP_ANONYMOUS`)**:
   - Has no backing file (`fd` is set to `-1`, `offset` to `0`). The kernel provides zero-initialized memory pages.
   - glibc may use anonymous mappings for large allocations. Its `M_MMAP_THRESHOLD` commonly starts at 128 KiB but can adapt or be tuned; allocator state and other settings also affect the path. Mapping-backed chunks can be released with `munmap()`. This is not a universal malloc threshold or C guarantee.

### 3.3 Sharing Attributes (`flags`)
- **`MAP_PRIVATE`**:
  - Uses Copy-On-Write. Modifications are local to the process and are never written back to the underlying file or shared with other processes.
  - Primary use case: Loading shared libraries (`.so`) and executable binaries into process memory.
- **`MAP_SHARED`**:
  - Modifications to the mapped region are visible to all processes mapping the same region.
  - For file-backed shared mappings, changes dirty the mapped file's pages and may be written back later. Shared visibility is not synchronous write-through or a durable commit. `msync(MS_SYNC)` controls mapped-file writeback completion; see the limits in the advanced guide.
  - Primary use case: High-performance shared memory IPC between related or unrelated processes.

### 3.4 Advantages of Memory-Mapped I/O
- **Zero-Copy**: Eliminates the intermediate buffer copy between kernel page cache and user-space buffers that occurs in standard `read()` / `write()` system calls.
- **Random Access Efficiency**: Avoids repeated `lseek()` calls; developers manipulate files directly via array indexing and pointer dereferences.
