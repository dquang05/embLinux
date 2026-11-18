---
name: linux-filesystem
description: Implement, review, or repair Linux user-space pathname resolution, file/directory namespace operations, links, permissions/ACLs/xattrs and inotify state tracking; not byte-transfer loops, generic fd readiness/deadlines, or filesystem administration.
---

# Linux filesystem

Lead when the task concerns which filesystem object a name selects, how names or metadata change, or how an application observes those changes. Choose by the requested behavior, not the incidental presence of open(), an fd or poll().

## Workflow

1. Identify the required operation, target libc/kernel/filesystem, caller credentials, starting directory and ownership. Establish overwrite, symlink and traversal policies where relevant; distinguish a trusted private tree from names another actor can replace. Preserve the project's build and abstractions.
2. For lookup, links, directory traversal, creation, rename or removal, read [paths and objects](references/paths-and-objects.md). Specify whether the operation targets a name, a symlink itself, or an already-open object. Keep observation separate from atomic mutation.
3. For mode, umask, ACLs or extended attributes, read [permissions and metadata](references/permissions-and-metadata.md). Define the intended effective access or metadata preservation, and check platform/library support before choosing an API.
4. For change tracking, read [change notifications](references/change-notifications.md). Decide whether the application follows an object or a name, then define watch lifetime and recovery when observations become incomplete.
5. Make the smallest authorized change. Check consequential or uncertain semantics against the linked API documentation for the actual target. An unavailable feature needs an explicit compatibility decision; never silently weaken a required lookup, no-overwrite or metadata guarantee.
6. Validate relevant object identities, final names, effective permissions/metadata and watcher recovery using private owned fixtures and bounded runs. Exercise only the error/race cases material to the change; distinguish source reasoning, simulated events and native observations. A scan or finite run does not prove a snapshot or every concurrent mutation safe.

Report changed behavior, lookup/ownership assumptions, actual checks and material unsupported or untested paths. Do not apply recursive permission changes or deletion to existing user data as an implicit experiment.

## Boundaries and references

Resolve bundled references relative to this skill directory, including through symlinks. No curriculum layout or knowledge index is required; read only references needed for the task.

linux-system-io, when available, owns byte progress, fd/stdio close and buffering rules, readiness dispatch, deadlines and file/directory storage synchronization. This skill owns namespace replacement semantics, not the fsync sequence for crash durability. Use both only when the deliverable actually combines these concerns; a simple lookup, metadata change or watcher does not require loading the I/O skill.

For an epoll-based watcher, use this skill for event meaning, watch state and rescan policy, and linux-system-io for dispatch and progress. A plain file copy uses linux-system-io unless link/traversal/metadata policy is part of the task. Use linux-debugging for diagnostic-only investigations, linux-memory-management for mapping/VM contracts and linux-ipc-networking for peer protocols, when those concerns are present.

Kernel/VFS implementation, mount/storage administration, filesystem repair, general backup/synchronization frameworks, file-locking protocols and full security-policy audits are outside current coverage. Do not infer them from the skill's name.
