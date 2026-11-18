# Mapping contracts

## Geometry and lifecycle

For mmap use a nonzero length, compatible fd/protections and page-aligned file offset; detect MAP_FAILED rather than NULL. Obtain the target page size instead of assuming 4096. Track logical data length separately from page-rounded coverage and preserve the returned base for cleanup. Check rounding/addition arithmetic. Closing the mapped file descriptor after successful creation does not unmap it; munmap has separate lifetime and error handling.

Prefer kernel-selected addresses unless fixed placement is required. MAP_FIXED can replace existing mappings; do not treat an observed address-space gap as ownership. Consult the target flag/version contract for no-replace or reserved-address designs. See [POSIX mapping geometry and lifecycle](https://man7.org/linux/man-pages/man3/mmap.3p.html) and [Linux mmap/munmap](https://man7.org/linux/man-pages/man2/mmap.2.html).

Do not retain borrowers after unmapping or reuse a cached object pointer after its range is retired. Coordinate all users before changing the range. Track cleanup after partial setup without hiding the original failure; a failed cleanup is a distinct outcome. A larger virtual range alone does not extend the logical input or construct C++ objects.

## Private, shared and backing-file behavior

MAP_PRIVATE writes are private and do not update the backing file; it is not a promised immutable snapshot of later file changes. MAP_SHARED permits shared updates but supplies neither application synchronization nor a durable transaction. COW is an implementation mechanism for eligible private mappings, not a requirement to copy every page on fork or every write. Shared mappings retain their shared attributes across fork.

Establish the backing extent and a policy for concurrent resize. Access to a page beyond the mapped file's end can cause SIGBUS; page rounding does not make arbitrary extra bytes valid input. See [mmap mapping semantics and signals](https://man7.org/linux/man-pages/man2/mmap.2.html).

## Visibility, ordering and persistence

For communication, establish writer-before-reader publication and teardown ownership with the protocol's synchronization mechanism. Do not use msync as a mutex or readiness notification. A finite parent/child example that reads only after successful child completion is not a reusable shared queue.

For shared file mappings, checked MS_SYNC waits for requested writeback; it is not a whole-transaction or power-loss protocol. On current Linux, MS_ASYNC does not initiate additional writeback. Anonymous shared-memory exchange has no ordinary persistent backing file to flush. See [msync](https://man7.org/linux/man-pages/man2/msync.2.html). If persistence is required, account separately for file/directory metadata, ordering, filesystem/device guarantees and error reporting.

Validate applicable offset/extent boundaries, access within the intended range, private/shared behavior and cleanup. Use owned temporary files; do not truncate someone else's backing file or deliberately provoke a fault as an implicit acceptance check. Matching values demonstrate a scoped observation, not physical page sharing, copy counts or zero-cost access.
