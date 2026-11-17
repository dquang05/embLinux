# Readiness and event-loop progress

## Choose by object and workload

Readiness is an observation of whether an operation can proceed without the relevant wait, including EOF/error conditions. It does not reserve input or output capacity. Configure nonblocking I/O where the dispatcher must not stall; still handle stale readiness and short transfers.

select requires fd numbers within the target fd_set range, rebuilding modified sets for each call and supplying maxfd + 1. Recompute timeout state appropriately. Avoid assuming FD_SETSIZE can be raised portably. See [select/pselect](https://man7.org/linux/man-pages/man2/select.2.html).

poll supplies per-entry revents; handle error/hangup/invalid-fd states rather than inspecting only requested normal bits. Data and HUP can coexist; drain buffered stream bytes according to the protocol before interpreting EOF. Regular-file readiness is not a storage-latency/completion guarantee. See [poll/ppoll](https://man7.org/linux/man-pages/man2/poll.2.html).

## Linux epoll

Choose persistent registration for its actual workload, not a universal speed claim. For ET use nonblocking operations, drain until EAGAIN or retain application-ready state for later service. A quota without retained readiness can strand old unread bytes. Fair scheduling among ready objects prevents one busy descriptor dominating dispatch.

Keep write interest aligned with pending output; permanent writable interest can busy-loop. EPOLLONESHOT needs deliberate rearming. Track application-object lifetime separately from integer fd reuse; retiring one object must invalidate cached events before its storage can be reused. Consider duplicate handles when removing registrations. See [epoll](https://man7.org/linux/man-pages/man7/epoll.7.html).

## Relevant validation

Check partial consumption, data together with EOF/HUP, no-progress nonblocking attempts, removal during an event batch and fairness under bounded busy input as applicable. Compare actual payloads/counts and terminal state, not log order. A finite LT/ET demonstration does not establish a complete server, all failure paths or cross-target behavior.
