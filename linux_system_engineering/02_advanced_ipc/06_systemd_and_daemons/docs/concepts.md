# Core Concepts: Systemd and Daemons

This chapter covers the fundamentals of Daemons in Linux, the steps to manually detach a process from a terminal, how to handle initialization signals, and how logging works using the `syslog` facility, as well as the modern `systemd` approach. For detailed theory and API usage, refer to the specific topics linked below.

## 1. Daemons Overview
A traditional daemon is a background service process detached from its original controlling terminal. Services may start at boot or on demand, run with ordinary user privileges, and stop independently of system shutdown.
👉 **Deep Dive:** [Daemon Basics and Creation](01_daemon_creation.md)
- Covers traditional daemonization calls (`fork()`, `setsid()`, `umask()`, `chdir()`, descriptor handling), their API contracts, and which steps are policy choices rather than universal requirements.

## 2. Reinitializing Daemons (SIGHUP)
Some daemons define `SIGHUP` as a request to reload configuration or reopen files. This is an application convention, not a guaranteed signal meaning. Neither example implements reload; both handle SIGTERM for cooperative shutdown.
👉 **Deep Dive:** [Signal Handling in Daemons](02_daemon_signals.md)
- Explains safe signal notification, inherited masks, application-specific `SIGHUP` semantics and cooperative `SIGTERM` shutdown.

## 3. Logging Messages using syslog
A daemon can use `stdout` and `stderr` when those descriptors have useful destinations. The traditional example redirects them to `/dev/null` and uses the `syslog` API; the foreground systemd example keeps them for terminal output or journal capture.
👉 **Deep Dive:** [The syslog API](03_syslog_api.md)
- Details the usage of `openlog()`, `syslog()`, and `closelog()`, along with understanding priority levels (e.g., `LOG_ERR`, `LOG_INFO`) and facilities.

## 4. Modern Daemons with Systemd
Many modern Linux distributions use `systemd` to manage services. This significantly simplifies daemon creation because `systemd` can automatically handle backgrounding, logging, and restarting, allowing developers to write simpler foreground applications.
👉 **Deep Dive:** [Systemd Services](04_systemd_services.md)
- Explains how to write a `.service` file, the differences among `Type=simple`, `Type=exec`, `Type=forking`, and `Type=notify`, and explicit journal output configuration in the sample unit.
