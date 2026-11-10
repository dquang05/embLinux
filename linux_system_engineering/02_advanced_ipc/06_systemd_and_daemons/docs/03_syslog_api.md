# Diagnostic logging with syslog

## API and destination

A detached program still needs diagnostics when its standard streams are
redirected. The [traditional example](../src/01_simple_daemon.c) uses the C
syslog API; the [foreground service](../src/02_systemd_service.c) instead writes
ordinary stdout/stderr messages. Neither design requires printing to a terminal.

`openlog(ident, options, facility)` configures identity and defaults.
`syslog(priority, format, ...)` emits a formatted message. `closelog()` releases
logging resources; it does not shut down the system logger. These calls return
void, so successful execution provides no per-message delivery acknowledgement.
The example initializes logging after descriptor cleanup and closes it during
normal shutdown. Its literal `"demo_daemon"` identifier remains valid throughout
logging. Do not pass an identifier whose backing storage expires.

The facility categorizes origin; `LOG_DAEMON` fits this teaching example.
Severity expresses urgency, from `LOG_EMERG`, `LOG_ALERT`, `LOG_CRIT`, `LOG_ERR`,
`LOG_WARNING`, `LOG_NOTICE`, `LOG_INFO` to `LOG_DEBUG`. A priority can combine a
facility and severity with bitwise OR; otherwise the configured default facility
applies. `LOG_PID` requests including the PID. Routing and filtering are the
logger's policy, so low-priority heartbeat messages may be filtered.

## Formatting and errors

Use fixed format strings and matching argument types, for example:

```c
openlog("example", LOG_PID, LOG_DAEMON);
syslog(LOG_INFO, "completed items: %u", count); /* count is unsigned int */
closelog();
```

Never use untrusted text as the format string. Use `syslog(LOG_ERR, "%s", text)`
when logging data. On implementations supporting `%m` (including glibc), it
expands the message for the errno value associated with the call. Save errno
immediately after a failed API operation if intervening calls could change it.
`%m` consumes no argument and should not be assumed portable to every formatting
API or implementation. The example avoids relying on it.

A generic alternative in ordinary main flow is:

```c
int saved_errno = errno; /* immediately after failure */
syslog(LOG_ERR, "operation failed: %s", strerror(saved_errno));
```

This requires the appropriate headers and is still unsuitable in an async
signal handler. Syslog is not async-signal-safe. The examples notify main with
a flag and leave logging there.

## System logging infrastructure

The library API and the logging service are different components. A Linux
installation might receive syslog through a local socket into journald, a
separate syslog daemon, or a combination with forwarding. Availability, rate
limits, filtering, persistence, permissions and forwarding vary. A missing or
misconfigured receiver may mean messages are lost. Calling `openlog` is not a
health check for that infrastructure. This module does not install or reconfigure
any logging service and does not claim journal receipt from API calls alone.

For a systemd foreground service, `StandardOutput=journal` and
`StandardError=journal` connect standard streams to the journal. The sample unit
sets these explicitly rather than relying on host defaults. Its executable
also runs directly in a terminal or with redirection, without journald.
Line buffering makes newline-terminated stdout messages visible during normal
execution; explicit flushing checks final output. Broken pipes and unavailable
sinks remain real output failures, not durable delivery guarantees.

When a unit actually exists in a manager, `journalctl -u
educational-foreground.service` is read-only inspection subject to local journal
permissions and retention. It will not find a service merely because its source
unit is present in this repository. Direct executable tests observe captured
output without asserting anything about journal storage.

## References consulted

- [syslog(3)](https://man7.org/linux/man-pages/man3/syslog.3.html).
- [signal-safety(7)](https://man7.org/linux/man-pages/man7/signal-safety.7.html).
- Local `man 5 systemd.exec`, standard stream configuration.
