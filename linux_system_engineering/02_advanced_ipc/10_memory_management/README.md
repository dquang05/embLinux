# Chapter 10: Memory Management

## Objectives
- Master the underlying mechanisms of Linux memory management: Virtual Memory, Memory Management Unit (MMU), and Paging.
- Understand Demand Paging, Page Fault handling, and the Copy-On-Write (COW) mechanism during process creation.
- Deeply understand how heap allocation functions (`malloc`, `free`, `realloc`, `calloc`) operate under the hood using `brk()` / `sbrk()` and anonymous `mmap()`.
- Investigate heap metadata layout and study how intentional buffer overruns/underruns can corrupt allocator control headers, with undefined and possibly crashing outcomes.
- Master Memory Mappings (`mmap`): Anonymous vs. File-backed, Shared (`MAP_SHARED`) vs. Private (`MAP_PRIVATE`), and zero-copy Memory-Mapped I/O.
- Apply specialized virtual memory operations: Memory Pinning (`mlock`/`mlockall`), Kernel Access Hints (`madvise`), Page Residency Inspection (`mincore`), and Synchronous Flushing (`msync`).

## References
- **OSC (Operating System Concepts)**:
  - Chapter 9: Main Memory (Address Binding, Logical vs. Physical Address Space, Swapping, Paging, Page Table Structure)
  - Chapter 10: Virtual Memory (Demand Paging, Copy-on-Write, Page Replacement Algorithms, Allocation of Frames, Thrashing, Memory Compression, Kernel Allocators)
- **TLPI (The Linux Programming Interface)**:
  - Chapter 7: Memory Allocation (`brk`, `sbrk`, `malloc`, `free`, `realloc`, `alloca`)
  - Chapter 49: Memory Mappings (`mmap`, `munmap`, `msync`, `mprotect`, Anonymous mappings)
  - Chapter 50: Virtual Memory Operations (`mlock`, `mlockall`, `mincore`, `madvise`, `posix_madvise`)
- **Cross-References**:
  - Chapter 04: Process Creation & Memory Layout ([04_process](../../01_foundation/04_process))
  - Chapter 09: Interprocess Communication & Shared Memory ([09_ipc_mechanisms](../09_ipc_mechanisms))

## Documentation Guide
- [Core Concepts & Taxonomy](docs/concepts.md)
- [Core Foundations: Virtual Memory, Allocation APIs & mmap](docs/core_knowledge.md)
- [Advanced Optimizations: Kernel Internals & Virtual Memory Operations](docs/advanced_optimizations.md)

## Source Code Demonstrations (`src/`)

| File | Description | Key APIs Used |
| :--- | :--- | :--- |
| `malloc_metadata_corruption.c` | Intentionally unsafe lab: queries `sbrk`, then performs undefined pre-object metadata reads/writes under allocator/ABI assumptions. No particular crash is guaranteed; compile/review only in routine acceptance. | `sbrk()`, `malloc()`, `free()` |
| `mlock_mincore_demo.c` | Observes mincore residency snapshots before/after writes, supplies an advisory access hint, and attempts to lock a small mapped range against swapping. Lock failure is intentionally nonfatal; cleanup errors fail the program. | `mmap()`, `mincore()`, `madvise()`, `mlock()`, `munlock()`, `munmap()`, `sysconf()` |
| `mmap_ipc_demo.c` | Demonstrates shared anonymous parent/child IPC. Successful exact-child completion orders the parent read; checks child status and cleanup. No ordinary persistent backing file or durable commit test. | `mmap(MAP_SHARED \| MAP_ANONYMOUS)`, `fork()`, `waitpid()`, `munmap()` |

## Build and Run Instructions

### 1. Compile All Demos
From this directory, run:
```bash
make clean
make
```

All compiled binaries will be output into the `build/` directory:
- `build/malloc_metadata_corruption`
- `build/mlock_mincore_demo`
- `build/mmap_ipc_demo`

### 2. Run Demonstrations

#### Demo 1: Shared Anonymous Memory Mapping IPC
```bash
./build/mmap_ipc_demo
```

#### Demo 2: Virtual Memory Operations (`mlock`, `madvise`, `mincore`)
```bash
./build/mlock_mincore_demo
```
*(Note: Pinning large memory regions with `mlock()` may require elevated permissions depending on `ulimit -l` limits).*

#### Demo 3: Intentionally Unsafe Malloc Metadata Laboratory (opt-in only)

Routine acceptance **compiles and reviews this program but does not execute it**. The pointer arithmetic and metadata read before the malloc object already invoke ISO C undefined behavior; the later corruption is not the first invalid operation. Layout depends on allocator, glibc version, ABI and compiler. No signal, message, crash timing or normal-return outcome is guaranteed, and absence of a crash does not establish correctness.

If deliberately studying this unsafe lab, first use a disposable, unprivileged VM/container with no sensitive files. The following Bash/GNU-timeout recipe copies only the binary into a new private directory, disables core dumps and bounds CPU/address space/output/runtime. Resource limits and a temporary directory are **not a security sandbox**. Do not use sudo, run it against another process, or turn this into an automatic test:

```bash
(
    mod10_lab_dir=$(mktemp -d /tmp/emb10-unsafe.XXXXXX) || exit 1
    trap 'rm -f -- "$mod10_lab_dir/malloc_metadata_corruption"; rmdir -- "$mod10_lab_dir"' EXIT
    cp -- ./build/malloc_metadata_corruption "$mod10_lab_dir/" || exit 1
    cd -- "$mod10_lab_dir" || exit 1
    ulimit -c 0 || exit 1
    ulimit -t 2 || exit 1
    ulimit -v 262144 || exit 1
    ulimit -f 1024 || exit 1
    if timeout --kill-after=1s 3s ./malloc_metadata_corruption; then
        printf '%s\n' 'Returned 0; the intentional UB is still not defined behavior.'
    else
        mod10_lab_status=$?
        printf 'Unsafe lab exit status: %s (no particular outcome guaranteed)\n' "$mod10_lab_status"
    fi
)
```

The trap removes only the copied binary and its newly created directory. This recipe was documented, not executed as acceptance evidence.

## Example contracts and limits

`mmap_ipc_demo` retains a fixed 4096-byte buffer; that is not a claim about every architecture's page size. MAP_SHARED retains shared updates after fork. The parent reads only after its exact child exited successfully; this one-shot completion order is sufficient here, without a semaphore or msync. The program restores default SIGCHLD wait ownership, retries interrupted waitpid, and releases its mapping on parent-local/child failures. A checked pre-fork stdout flush avoids duplicated headers in captured output. No process-supervision framework or in-program deadline is introduced; external suspension or a blocked output sink can still stall this finite demonstration, so validation uses a supervisor timeout.

`mlock_mincore_demo` attempts to lock ten system pages, checks unlock only if locking succeeded, and always attempts unmap after observation/cleanup errors. A cleanup failure is diagnosed and returns nonzero; process exit also releases these mappings/locks. mincore is a snapshot, not proof that every mapping starts nonresident. Sanitizers may intercept mlock/munlock as no-ops, so sanitizer success is not native locking evidence.

For a single target use `make build/mmap_ipc_demo`; clean parallel builds use `make -j4` or `make -j8`. Each target has an order-only dependency on its actual output directory; no-op builds and directory timestamp changes do not require recompilation. Programs use the required Linux/glibc feature namespace and remain three independent executables. The unchanged learning scope includes documentation-only VM operations; no new file-backed persistence or guard-page program is added. See the [review history and limitations](../../review-status.md); review is not exhaustive verification.
