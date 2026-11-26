---
name: linux-kernel-drivers
description: Implement, review, or repair Linux kernel modules and basic device drivers involving Kbuild, platform/Device Tree GPIO integration, I2C client transactions, character-device interfaces, uaccess, execution context, synchronization, or device lifetime. Use for kernel-side driver contracts; not user-space builds, POSIX threading, or a complete hardware/subsystem implementation guide.
---

# Linux kernel drivers

Use the target kernel's interfaces and project conventions. Keep kernel code, its user-space client, and hardware-specific requirements distinct. This foundation does not prescribe a board, directory layout, or character device when an established subsystem interface fits better.

## Workflow

1. Identify the requested behavior, review/build/runtime deliverables, target kernel/BSP, architecture, configuration and toolchain. If the target is unspecified, state the compatibility assumption; do not claim compatibility with an arbitrary installed or vendor kernel.
2. For module builds, cross-builds or API compatibility, read [target and Kbuild](references/target-and-kbuild.md). Use the target's prepared build tree and inspect its headers; ordinary executable/shared-library recipes do not build kernel modules.
3. For character-device callbacks, commands or user buffers, read [character-device I/O](references/character-device-io.md). Define bounds, return values, partial-transfer behavior, offsets/EOF and consistency before implementing the interface.
4. For registration, shared state, allocation, asynchronous activity or teardown, read [context and lifetime](references/context-and-lifetime.md). Map callback context, publication points, owners and outstanding users. Prevent access to unready or retired resources; cleanup order alone does not prove lifetime safety.
5. Implement the smallest change consistent with the target subsystem. Use kernel APIs rather than libc, pthreads or user-space device-node access inside a driver. Check each API's actual error convention and follow the project's kernel style; do not import personal user-space build flags or documentation policy automatically.
6. Validate the applicable contract: boundary/partial I/O, concurrent users, startup failure and removal with outstanding users. Match checks to available facilities and the requested deliverable; review-only work need not invent build files. Distinguish static reasoning, target compilation, host fixtures, kernel runtime and hardware observations. If injecting faults, confirm that the intended path was reached.

Report the target assumptions, actual checks and material untested paths. Use module loading/unloading, binding changes, overlays and hardware I/O only in an environment authorized for those operations. A successful build or assignment score does not establish safe removal, all interleavings or hardware correctness.

## Boundaries and references

Resolve references relative to this skill directory, including through symlinks. No curriculum paths, assignment answers or submission workflow are dependencies.

For platform/Device Tree GPIO integration, read [platform, DT and GPIO](references/platform-dt-gpio.md); for kernel I2C clients, read [I2C transactions and state](references/i2c-clients.md). Consult the target tree's subsystem documentation, bindings and device datasheet for board-specific details; do not invent kernel APIs from a user-space example.

Use c-cpp-build for a separate user-space client when relevant. The user-space linux-concurrency, linux-memory-management and linux-debugging workflows do not define kernel locking, allocation or debugging semantics. Advanced IRQ/DMA/MMIO, power management and subsystem-specific architectures require additional target-specific guidance; this bundle is not a complete kernel debugging or hardening workflow.
