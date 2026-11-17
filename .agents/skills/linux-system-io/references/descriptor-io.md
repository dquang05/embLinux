# Descriptor I/O and ownership

## Choose and own the handle

Identify whether the object is a regular file, pipe, terminal, socket or special descriptor. Read and error semantics vary by object. Distinguish an fd number, its underlying open file description, and a FILE stream's user-space buffering. Duplicated handles may share offset/status state; do not assume independent file positions.

fileno borrows a stream's descriptor. fdopen wraps without duplicating it: transfer close ownership only after successful wrapping; otherwise the caller retains the descriptor. Coordinate linked stream/descriptor use and buffering, or use one interface consistently. Check output, flush and close failures. See [fdopen](https://man7.org/linux/man-pages/man3/fdopen.3.html).

## Preserve progress

- For a positive read/write result, advance by the returned byte count. A short transfer is progress, not automatically failure or a complete application record.
- For regular files and pipes/stream sockets with a nonzero read request, zero denotes EOF. Terminals, zero-size requests and special descriptors require their specific contract.
- On EINTR, follow that operation's contract and retain progress already returned. On EAGAIN/EWOULDBLOCK, arrange a readiness wait or return control rather than spinning.
- Preserve the remaining output buffer across calls. Treat an unexpected zero-progress write explicitly; an unbounded retry can hang.
- Define error/partial-output behavior. A sequence of successful partial writes is not an atomic record or transaction. Signal/EPIPE policy must fit the owning application, especially when editing a library.

Contracts: [read](https://man7.org/linux/man-pages/man2/read.2.html), [write](https://man7.org/linux/man-pages/man2/write.2.html).

## Cleanup and persistence

Unwind only acquired resources and avoid a second close through a stale fd number. On Linux do not retry close after an error: the number may already be available for reuse. Record close errors; do not silently promote them to success. Other operating systems need their own close contract. See [close](https://man7.org/linux/man-pages/man2/close.2.html).

For regular-file persistence, distinguish libc flush, successful write and checked storage synchronization. fsync covers file data/metadata; fdatasync can omit metadata unnecessary to retrieve the data. File creation/rename durability may also require synchronizing the appropriate directory. Check filesystem/device assumptions; a successful test run does not demonstrate power-loss durability. See [fsync/fdatasync](https://man7.org/linux/man-pages/man2/fsync.2.html).

Use disposable files when validating output or persistence steps. Do not truncate a user's file or run system-wide sync as an implicit experiment.
