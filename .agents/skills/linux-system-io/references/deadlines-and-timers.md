# I/O deadlines and timer integration

## Define time before retry policy

Choose CLOCK_MONOTONIC for active elapsed budgets, CLOCK_BOOTTIME when suspend time must count, and CLOCK_REALTIME for calendar targets that require a clock-change policy. Do not subtract unrelated clock domains. Check target support and arithmetic range; representation/resolution is not a wakeup-latency guarantee. See [clock_gettime](https://man7.org/linux/man-pages/man2/clock_gettime.2.html).

Compute an overall deadline once, then derive remaining time before retrying waits. Preserve the same target after interruptions unless the requirement explicitly defines a resetting idle/per-operation timeout. Convert and round timeout units deliberately; check expiry before narrowing to the wait API's integer range. Readiness and EINTR do not by themselves identify timeout completion.

## Linux timerfd

For fd-based expiration delivery, select supported clock/flags and check creation/arming. A normal successful read returns a uint64_t expiration count, potentially greater than one. Check returned size, account for overflow and choose a backlog policy. Handle nonblocking EAGAIN and interruption; absolute realtime timers need an explicit clock-change policy, including documented cancellation/zero-read cases. Release the last owned reference on teardown. See [timerfd](https://man7.org/linux/man-pages/man2/timerfd_create.2.html).

Timer expiration and the time application code runs are different observations. A count of delivered events is not automatically a count of expirations or processed tasks. Pick catch-up/skip behavior from requirements.

## Signals and waits

If shutdown or timeout uses a signal flag, establish masks before checking the state and use an atomic mask-and-wait interface such as pselect/ppoll where appropriate. A flag alone does not wake an arbitrary blocking call. See [pselect](https://man7.org/linux/man-pages/man2/select.2.html), [ppoll](https://man7.org/linux/man-pages/man2/poll.2.html). Process/thread mask and handler lifetime belong with their owning lifecycle design.

For a self-pipe or signalfd, inspect the signal ownership policy before integrating it. Do not install process-wide handlers or replace a process alarm implicitly in library code. Teaching examples that own SIGALRM are not caller-state-preserving timeout wrappers.

Check delayed handling, interrupted waits and bounded completion when validating. Never change the system clock to manufacture a test as an implicit step. Internal deadline checks do not guarantee hard realtime termination if scheduling or output blocks.
