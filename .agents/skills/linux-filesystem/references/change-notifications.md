# Filesystem change tracking

## Own the instance and watch state

Define whether the application follows an existing object or the current occupant of a name. For name replacement, consider watching the parent and reconciling that entry. Keep instance-fd ownership separate from watch descriptors; a wd is not a readable fd. Select inotify_init1 flags for the application, commonly IN_CLOEXEC and IN_NONBLOCK in a dispatcher. Check resource-limit failures without silently changing host limits. See [instance creation](https://man7.org/linux/man-pages/man2/inotify_init1.2.html).

Track watches per instance and object. Adding a watch through another hard-link name can return an existing wd and modify its mask; do not assume independent subscriptions. Define mask merging and retirement when multiple application users share an instance. See [adding watches](https://man7.org/linux/man-pages/man2/inotify_add_watch.2.html).

## Decode and reconcile

Parse complete variable-length records using checked header/name bounds and safe alignment; advance by header size plus len, including padding. Validate a terminator within len before string use. Process mask bits as combinations. Names may already be stale.

Events can coalesce: counts are not operation counts. Rename cookies associate pairs that need not be adjacent or share a read; allow unmatched moves. Directory watching is not recursive: add watches and scan new subtrees, accounting for changes during setup. IN_Q_OVERFLOW (wd == -1) invalidates event completeness: rescan/rebuild required state or report failure. Retire/reconcile IN_IGNORED and IN_UNMOUNT. Old queued events can outlive a watch; rebuild the instance if identifier reuse makes their attribution ambiguous. See [inotify semantics](https://man7.org/linux/man-pages/man7/inotify.7.html).

A rescan is reconciliation, not an atomic snapshot. Choose retry/degradation behavior from the application's consistency requirement. Event arrival does not mean content is complete or durable. Network, pseudo-filesystem and mmap-mediated changes have notification limitations; verify suitability for the target. See [inotify limitations](https://man7.org/linux/man-pages/man7/inotify.7.html).

## Validate the state contract

For a watcher change, select relevant private-fixture cases: replace a watched name, rename into/out of scope, lose a watch or rebuild after overflow. Compare resulting application state with the intended tree; do not require an exact incidental log sequence. Simulated overflow exercises a recovery path without proving native queue overflow. Keep runs bounded without sleep-based correctness assumptions. Dispatcher draining, fairness and deadlines belong to linux-system-io when actual event-loop work is needed.
