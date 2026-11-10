# Signals and cooperative shutdown

## Disposition and delivery

A disposition selects a default action, ignoring, or a handler. A signal mask
blocks delivery and is separate from disposition. A child inherits its mask
across fork; exec preserves the mask and ignored dispositions while resetting
caught handlers. Installing a handler alone does not unblock a signal. SIGKILL
and SIGSTOP cannot be caught, ignored or blocked.

SIGTERM conventionally requests termination and permits cleanup when caught.
SIGINT normally comes from the terminal interrupt character and goes to the
terminal's foreground process group. A detached daemon is outside that original
terminal relationship; an explicit signal to its PID can still reach it.
SIGHUP originally concerns terminal hangup/session behavior. Many daemons reuse
it for configuration reload, but applications must define that behavior.
Neither example implements reload or installs a SIGHUP handler. Its actual
behavior depends on the inherited disposition and mask; with ordinary defaults
and unblocked delivery it terminates. Do not send SIGHUP expecting reload.

In a multithreaded process, dispositions are process-wide but masks are per
thread. A process-directed signal can reach an eligible unblocked thread;
thread-directed delivery selects a particular thread. Both examples are
single-threaded, so no pthread signal-routing design is needed.

## Handler setup and restrictions

The [daemon](../src/01_simple_daemon.c) and
[foreground service](../src/02_systemd_service.c) use `sigaction`, initialize
`sa_mask`, check installation errors and deliberately unblock SIGTERM/SIGINT.
They preserve unrelated inherited masks and dispositions except the daemon's
explicit SIGPIPE/SIGCHLD startup policies and the foreground service's ignored
SIGPIPE policy, which lets stdout errors reach its ordinary error path. This is an executable's policy,
not suitable for a library silently changing its caller's signals.

The handler only assigns zero to `static volatile sig_atomic_t running`.
`sig_atomic_t` supports this small communication pattern with an asynchronous
handler. It is not a general thread synchronization mechanism. Main owns all
logging, error reporting and cleanup. In particular `printf`, `malloc` and
`syslog` are inappropriate in these handlers: interruption may occur while
library state is inconsistent. More advanced handlers must restrict themselves
to documented async-signal-safe operations and preserve errno when needed.

## Interrupted operations and timing

A blocking call may fail with `EINTR`; whether it restarts depends on the API,
platform and handler flags. Do not assume every operation restarts, or retry
every interrupted call blindly. The startup pipe retries interrupted reads and
writes; its poll loop recomputes the remaining deadline. Linux `close` is not
retried because the descriptor may already have been released.

The foreground service uses `nanosleep`, resumes the remaining delay on an
unrelated interruption, and exits its wait when the stop flag is clear. The
daemon uses `sleep(2)` between heartbeats. A stop between a flag check and the
sleep can delay shutdown by one finite interval. This is an intentional teaching
simplification, not an atomic wait design or a hard real-time latency guarantee.
A flag alone cannot wake arbitrary blocking I/O. An application requiring
prompt wakeup around other waits needs an appropriate design such as blocked
signals plus `pselect`, or a carefully implemented self-pipe.

## Service manager interactions

By default systemd stopping a service uses SIGTERM, waits for termination, then
can escalate to SIGKILL after the configured stop timeout. SIGKILL bypasses
application cleanup. Restart includes stopping the old instance and starting a
new one; a handler does not implement restart itself. Our service has no reload
command and no `ExecReload`. The [sample unit](../examples/systemd/educational-foreground.service)
allows five seconds for shutdown and uses control-group termination. Direct
execution verifies cooperative termination separately from manager behavior.

## References consulted

- [sigaction(2)](https://man7.org/linux/man-pages/man2/sigaction.2.html).
- [signal-safety(7)](https://man7.org/linux/man-pages/man7/signal-safety.7.html).
- Local `man 7 signal` for dispositions, masks and signal routing.
- Local `man 5 systemd.kill` and `man 5 systemd.service` for stop semantics.
