# Services and shutdown

- **Traditional daemonization:** examine sessions/controlling terminals, startup-status reporting, cwd/umask, inherited and standard descriptors, logging and cooperative shutdown. Explain which detachment steps are conventions or application policies; do not claim single-fork session leadership prevents all later terminal acquisition. Bound tests and track descendants that escape the original process group.

- **systemd services:** prefer foreground execution with a matching Type and main-process model. Review readiness versus executable invocation, ordering versus dependency activation, restart/exit status, termination/timeouts and stream/journal assumptions. Distinguish non-installing unit verification from real manager behavior. Do not infer authorization to install/activate services from unit design or review work.

- **Signals and lifecycle:** distinguish disposition from per-thread masks; check inherited masks, async-signal safety, EINTR and shutdown wakeups. A flag does not wake arbitrary blocking I/O, and standard signals may coalesce. For multithreaded signal delivery or fork, coordinate process ownership with thread-state constraints rather than assuming handlers or atfork repair inherited locks.
