# Character-device I/O

## Define the interface

- Separate a byte stream, a finite readable value and a command interface. Specify maximum request size, encoding, newline/NUL treatment, exact command grammar, overflow handling, zero-length behavior and partial-transfer policy. A prefix comparison is not exact command validation unless the protocol deliberately accepts a suffix.
- Define whether state is shared per device or private to an open file. For multi-device drivers, keep independent device state unless sharing is intentional. Specify consistency per operation or per open snapshot; a lock around each read does not preserve one snapshot across multiple reads.
- Prefer an appropriate existing subsystem interface for a new design. If a character interface is required, keep its read/write or ioctl ABI explicit rather than inventing extra commands from an illustrative expected-output log.

## User buffers and results

1. Treat `__user` pointers as untrusted; do not dereference them or pass them to ordinary string/memory routines. Use the target kernel's uaccess helpers and check their actual return convention: `copy_from_user()` and `copy_to_user()` return bytes **not** copied, not negative errno. They may fault and sleep.
2. Validate size arithmetic and bounds before allocating, copying or indexing. A counted write need not contain a terminator; text parsing needs a bounded kernel buffer and explicit termination. Avoid unbounded or request-sized stack storage.
3. For an all-or-nothing command, copy and validate the whole request into kernel-owned storage before committing shared state or hardware changes. A usercopy failure must not leave an unintended partially applied command. Stream interfaces may instead report committed partial progress under their documented contract.
4. Kernel callbacks return negative errno for failure, not `-1` plus libc `errno`. Distinguish zero progress/fault from partial progress and return the count actually accepted or delivered. Helpers have their own partial-copy rules; do not overwrite a meaningful result with the originally requested count.
5. Keep usercopy and other potentially sleeping operations out of atomic regions. A mutex can cover usercopy in a sleepable callback, but evaluate latency and lock dependencies. Moving a copy outside the lock requires preserving the intended state snapshot or transaction semantics.

## Offsets and open-file state

For a finite value, support bounded short reads, advance `*ppos` by delivered bytes and return zero at the end. Where suitable, `simple_read_from_buffer()` supplies bounded offset/usercopy handling for a prepared kernel buffer; it does not supply synchronization or per-open snapshots.

Define whether a successful write resets the file position and whether seeking is meaningful. Use an appropriate nonseekable/open/llseek policy rather than accepting inconsistent offsets. Duplicated descriptors or inherited descriptors can share an open file description and its position; independently opened files are a different case.

If `.open` stores device state in `file->private_data`, acquire a valid lifetime reference through the publication/removal protocol and release it in `.release`. Assigning a raw pointer or taking a mutex after the object was freed is not lifetime protection. See [context and lifetime](context-and-lifetime.md).

## Focused checks

Choose relevant cases: empty/initial read, one-byte and split reads through EOF, a second open, write-then-read offsets, maximum/oversized input, embedded NUL/newline policy, exact command rejection, range overflow, usercopy failure and concurrent operations. Verify unchanged state on rejected atomic commands. A host parser fixture cannot verify real uaccess or VFS callback behavior; label that limit.

## Binary ioctl interfaces

When the task exposes an ioctl, define its request and payload as an ABI. Use the correct `_IO*` direction and data type, fixed-width fields and explicit bounds; do not trust an arbitrary encoded size as permission to copy that many bytes. New unknown commands normally return `-ENOTTY`; distinguish that convention from a documented existing ABI or an assignment's malformed-payload error contract.

Copy bounded input into kernel-owned storage and validate/use that same copy. `memdup_user()` returns `ERR_PTR` on allocation or copy failure: check `IS_ERR()`/`PTR_ERR()` before use and release a successful allocation on all later exits. Copying once avoids a second fetch from mutable user memory; it does not make concurrent user writes atomic. If coherent publication is needed, define that protocol separately. Binary payloads need no string terminator; `_nul` helpers and arbitrary checksums are not generic TOCTOU defenses.

Check 32/64-bit layout and pointer conversion deliberately. `compat_ptr_ioctl` fits pointer arguments with a genuinely compatible payload layout; do not apply pointer conversion to scalar arguments or assume native `long`, pointers or padding have a stable ABI. Initialize any output padding before copying it to userspace.

## Authoritative sources

- [Kernel uaccess overview](https://docs.kernel.org/kernel-hacking/hacking.html#copy-to-user-copy-from-user-get-user-put-user): return conventions and sleepability; inspect target headers/helpers for exact behavior.
- [Linux 6.1 kernel API](https://docs.kernel.org/6.1/core-api/kernel-api.html#char-devices): char-device registration contracts, with a versioned baseline rather than a promise of cross-version compatibility.
- [Ioctl interfaces](https://docs.kernel.org/6.1/driver-api/ioctl.html) and [memdup_user implementation](https://github.com/torvalds/linux/blob/v6.1/mm/util.c): ABI/compatibility rules and the allocation/copy error contract.
- Target tree: `include/linux/uaccess.h`, `include/linux/fs.h` and `fs/libfs.c` for the actual callback and buffer-helper implementations.
