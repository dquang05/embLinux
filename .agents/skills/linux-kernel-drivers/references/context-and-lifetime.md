# Context and lifetime

## Context determines permissible operations

- Identify the execution context of each callback and every accessor to shared state: task context, worker, timer, hard/threaded IRQ or another subsystem callback. Identify lock ordering and whether the path can sleep. A callback name or the existence of a mutex alone is not a proof of context.
- Use kernel synchronization primitives. For shared state accessed only from sleepable task paths, a mutex is often appropriate; protect the complete invariant, not just an individual load or store. An atomic counter does not automatically serialize a multi-field command or hardware transaction.
- Usercopy, sleepable allocation and many bus operations can sleep. Do not perform them while holding a raw spinlock, with interrupts disabled or in another atomic context. Check the target lock rules, including PREEMPT_RT differences; do not mechanically replace a mutex with `spin_lock_irqsave()` to make an IRQ path appear safe. Defer work where the subsystem requires it.
- Select allocator/GFP flags from the actual context and required guarantee. `GFP_KERNEL` can sleep; changing to `GFP_ATOMIC` does not cure an incorrect context or guarantee success. Bound sizes and handle failures. Kernel allocation and device/MMIO/DMA mappings have different contracts from user-space malloc/mmap.

## Publication and failure

Map acquisition, publication, access and release separately for device numbers, cdev, class/device objects, per-device state, hardware resources and asynchronous callbacks. APIs may return negative errno, NULL or `ERR_PTR`; use the documented test and preserve meaningful errors such as deferred probe where applicable.

Initialize callback-visible state and synchronization before publication. `cdev_add()` makes a device live immediately, even before a convenient `/dev` node exists. Later registration failure must handle users that may already have entered; removing the name alone is insufficient. A readiness gate needs a valid object and a lifetime protocol beneath it.

Unwind only successful acquisitions with their matching releases. Reverse acquisition order is a useful starting point, but dependencies and already-published users determine when each object can actually be freed. Prefer subsystem-supported managed resources where suitable; do not manually release a managed resource through an incompatible ownership path.

## Removal and outstanding users

- Distinguish module exit from bus unbind/hot removal. `.owner = THIS_MODULE` protects module code for normal open-file use; it does not pin a removable device's resources. Forced module removal is not a supported lifetime strategy.
- Mark the device unavailable under the appropriate synchronization and stop new entry through its publication interfaces. Specify how existing callbacks observe removal and what error or completion policy they get.
- `cdev_del()` prevents new opens but already-open file operations remain callable. Retain referenced state until its final user is gone, and synchronize hardware access against removal. Separately account for a callback already entering/opening; a reference acquired from an unprotected stale pointer is too late.
- Stop producers of asynchronous work, prevent requeue, then synchronize or cancel outstanding IRQ/work/timer activity using the target subsystem's rules before releasing resources it can touch. Do not wait while holding a lock needed by the activity being drained. Wake blocked users as required by the removal protocol.
- `devm_*` cleanup happens on probe failure/detach; it does not give open files a reference to managed memory or keep hardware valid after detach. Separate retained software state from resources that become unavailable on removal when their lifetimes differ. Do not rely on an unbounded wait for an application to close as the default unbind design.

For an authorized runtime check, consider concurrent opens, an open FD held across unbind, partial startup failure and pending work during removal when those mechanisms exist. Static review can reason about these paths; a host mock cannot prove real kernel lifetime safety. Use target facilities such as lockdep or KASAN when available and useful, without treating clean output as proof of all schedules.

## Authoritative sources

- [Lock types and their rules](https://docs.kernel.org/locking/locktypes.html): context, nesting and PREEMPT_RT semantics.
- [Memory allocation guide](https://docs.kernel.org/core-api/memory-allocation.html): allocator and GFP choices.
- [Char-device publication](https://docs.kernel.org/6.1/core-api/kernel-api.html#c.cdev_add) and [removal](https://docs.kernel.org/6.1/core-api/kernel-api.html#c.cdev_del): immediate reachability and surviving open files in a versioned baseline.
- [Managed device resources](https://docs.kernel.org/driver-api/driver-model/devres.html): automatic release and its limits.
- [Driver binding](https://docs.kernel.org/driver-api/driver-model/binding.html): per-device probe/removal rather than one global module lifecycle.
