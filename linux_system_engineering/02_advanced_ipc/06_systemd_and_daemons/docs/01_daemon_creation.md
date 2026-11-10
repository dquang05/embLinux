# Traditional daemon creation

## Two execution models

A traditional Unix daemon detaches from the environment that launched it and
usually serves requests or performs background work. Starting at boot, running
as root and living until shutdown are common possibilities, not defining
requirements. An interactive foreground process normally retains its launching
terminal and shell job-control relationships. A foreground service can instead
be launched and supervised by systemd without detaching itself.

The [traditional example](../src/01_simple_daemon.c) explicitly detaches. The
[foreground example](../src/02_systemd_service.c) deliberately keeps its process
identity. These are separate executables; neither is a universal daemon library.

## Processes, groups and sessions

A process belongs to a process group, which belongs to a session. Shell job
control uses process groups; a controlling terminal belongs to a session.
`fork()` returns the child PID to the parent, zero to the child, or -1 on failure.
Both resulting processes continue after the call. Descriptors are copied and
refer to the same open file descriptions, so offsets and status flags can be
shared. This example starts single-threaded; its post-fork library calls must
not be copied into a child of a multithreaded application without further work.

`setsid()` fails for a process group leader. A newly forked child is not that
leader, so the example calls it in the child. Success makes the child session
leader and process group leader of a new session with no controlling terminal.
It does not promise that the session leader can never acquire one later. A
traditional second fork leaves the final child a non-session-leader, preventing
ordinary terminal opens from giving it a controlling terminal. This example
keeps one fork and never opens a terminal after detachment. Code extended to
open terminals should consider `O_NOCTTY` and its platform's terminal rules.

## Startup acknowledgement

The parent waits on a small pipe for an explicit `R` byte. The child sends it
only after `setsid`, directory change, descriptor handling and stop-signal setup.
A failure byte, EOF, unexpected data or poll error means failure. A monotonic
five-second deadline survives `EINTR`; on failure the parent kills and reaps its
still-owned child. Cleanup reaping depends on normal kernel progress: SIGKILL
cannot immediately remove a task stuck in uninterruptible kernel sleep.

The write end is preserved during descriptor cleanup and closed after the
acknowledgement. SIGPIPE is ignored so a missing reader yields a write error
rather than an unexplained signal death. The parent prints the exact child PID
on success. This is a startup snapshot, not proof of continuing health: the
child can fail immediately afterward. It is not a supervision protocol or a
replacement for systemd readiness notification. Early diagnostics use stderr;
after redirection the parent still reports failure but may not receive a
step-specific diagnostic.

## Descriptors, directory and permissions

Standard streams are redirected to `/dev/null` with checked `open` and `dup2`.
Having no controlling terminal does not itself invalidate stdout or stderr;
they could point to files, pipes, sockets or the journal. This example chooses
to discard those streams and use syslog after detachment.

Other descriptors may otherwise retain files, pipes or sockets unexpectedly.
This Linux example enumerates `/proc/self/fd`, preserving its scan descriptor,
standard streams and temporary startup pipe. Enumeration is bounded at 65,536
entries; absence of procfs or exceeding that bound fails startup. It opens
logging afterward. This avoids a resource-limit scan that could miss already
open high descriptors after a limit was lowered. It is Linux-specific, depends
on normal procfs behavior, and is not a portable POSIX descriptor-management
routine. The program is single-threaded and has no handler that opens FDs.

Changing to `/` avoids retaining the launch directory and gives relative paths
a predictable base; an application may legitimately need a different directory.
`umask(077)` restricts permissions removed from future creation requests. It does
not change existing files. Historical `umask(0)` removes that restriction and
can expose future files when callers request broad modes. Neither value is
mandatory for daemonization; this example creates no persistent files.

## Lifetime and limits

SIGTERM or explicitly sent SIGINT sets a flag; main logs and returns success.
There is no reload implementation, PID file, automatic restart or persistent
supervisor. After parent exit the child is adopted by an appropriate reaper
(possibly a Linux subreaper), not necessarily host PID 1. Detachment is not
privilege separation. Under systemd prefer the foreground executable, whose
main PID is directly tracked; self-daemonization requires matching service
configuration and complicates status tracking.

See [signals](02_daemon_signals.md), [logging](03_syslog_api.md) and
[systemd](04_systemd_services.md).

## References consulted

- [daemon(7)](https://man7.org/linux/man-pages/man7/daemon.7.html), traditional and modern conventions.
- [setsid(2)](https://man7.org/linux/man-pages/man2/setsid.2.html), session API contract.
- Local `man 2 fork`, especially descriptor inheritance and the multithreaded-child restriction.
