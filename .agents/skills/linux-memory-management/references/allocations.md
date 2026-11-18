# Allocation and lifetime

## Size and ownership

Map each owner, borrowed/interior pointer and release point, including partial construction. Check signed input before conversion, count multiplication, metadata/terminator addition and growth arithmetic before allocation. Bound requests by the application contract, not merely the integer type's maximum. A zero-element case needs an explicit policy.

malloc storage is initially uninitialized; calloc zeroes bytes and checks its own count multiplication, not calculations performed before the call. For nonzero realloc, keep the original owner until success: failure leaves its allocation valid. Preserve needed offsets before resizing and rebuild borrowed/interior pointers from the new base after success; treat old aliases as invalid. Handle empty-buffer release explicitly instead of depending on realloc(p, 0), whose behavior varies across standards/libcs. See [malloc/calloc/free](https://man7.org/linux/man-pages/man3/malloc.3.html) and the [POSIX realloc contract (2017)](https://man7.org/linux/man-pages/man3/realloc.3p.html).

Release only owned storage through the matching family: free for C allocation, munmap for mappings, appropriate delete/deleter for C++ objects. Respect C++ construction/destruction and RAII in integrations. Returned/retained data must outlive its consumers. Clearing one owner does not repair outstanding aliases or make shared reclamation safe.

## Alignment and temporary storage

Separate language/object alignment, requested API alignment and page alignment. For posix_memalign, alignment is a power of two and a multiple of sizeof(void *); it returns an error number directly, not through errno, and successful storage is released with free. Check the return before using the output. See [posix_memalign](https://man7.org/linux/man-pages/man3/posix_memalign.3.html). Other aligned-allocation interfaces have their own size/availability rules; do not substitute them blindly.

Stack arrays, VLAs and alloca need bounded sizes and valid escape lifetimes. alloca is an extension, not ordinary heap storage; no free or normal heap-allocation failure contract applies. Prefer a mechanism that can satisfy the task's size/failure requirements rather than an unbounded automatic buffer. Do not prescribe one allocator or language feature for every project.

## Implementation assumptions and evidence

Allocator headers, bin/tcache layout and the threshold between heap growth and mappings are implementation details, not object APIs. Never inspect allocator metadata by reading before a returned pointer. Invalid accesses remain undefined even when they appear to work.

free need not immediately reduce RSS. Linux overcommit can separate successful reservation from later resource availability. Distinguish requested/live application bytes, allocator-retained storage and resident memory before choosing a repair; [malloc notes](https://man7.org/linux/man-pages/man3/malloc.3.html) document relevant Linux/libc behavior.

Choose tests for the changed contract: empty/small/boundary sizes, checked arithmetic, resize preservation and partial-failure cleanup. Controlled failure injection tests application handling; it does not reproduce every natural ENOMEM/OOM condition. Do not exhaust system memory to manufacture a result.
