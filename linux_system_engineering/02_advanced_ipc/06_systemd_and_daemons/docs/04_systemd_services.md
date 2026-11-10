# Foreground services under systemd

## Application and manager responsibilities

A service unit describes how systemd starts, tracks and stops a service.
The application still owns its initialization, work, errors and graceful cleanup.
The [foreground example](../src/02_systemd_service.c) stays in its original
process, prints heartbeats once per second, and exits successfully after SIGTERM
or SIGINT. It does not fork, call setsid, create PID files or require libsystemd.
The manager can track this main PID directly and also manages the unit's control
group. The [traditional example](../src/01_simple_daemon.c) has a different
launch protocol and should not be substituted into this foreground unit.

## Reading the sample unit

The only [sample unit](../examples/systemd/educational-foreground.service) uses:

- `[Unit]`: human-readable `Description` and, when needed, dependencies.
- `[Service]`: execution, restart, output, credentials and stop policy.
- `[Install]`: `WantedBy=multi-user.target`, describing enable-time links. It
  neither enables the unit itself nor creates a runtime ordering guarantee.

`ExecStart=/opt/embLinux/bin/02_systemd_service` is an **illustrative deployment
path**, not an assertion that a binary exists there. For any later deployment,
an operator must choose an appropriate absolute executable path and make the
binary and parent directories accessible to the service identity. This module
only builds `build/02_systemd_service`. Studying or verifying the unit requires
no installation. `ExecStart` has systemd's command parsing rules, not an implicit
shell; shell operators cannot be added expecting shell interpretation.

`WorkingDirectory=/` makes the starting directory explicit. An application
needing configuration can use `Environment=NAME=value` or suitable configuration
files, but environment settings are not a secure secret-storage mechanism.
This program needs no configuration or writable state.

## Startup types and readiness

| Type | Start milestone | Matching program |
| --- | --- | --- |
| `simple` | Manager has forked the main process, before executing the binary | Foreground program; start success does not establish exec success |
| `exec` | Main executable was successfully invoked | Foreground program; application initialization may still fail afterward |
| `forking` | Initial process exits following self-daemonization | Legacy forking daemon; reliable main PID identification may need a PID file |
| `notify` | Application sends the required readiness notification | Program implementing the manager's notification protocol |

The sample selects `Type=exec`, supported by the local systemd 255 used for
verification. Check the target version before deploying on older distributions;
`simple` has weaker launch acknowledgement. Neither type proves application
readiness or long-term health. `notify` is useful when dependents must wait for
real initialization, but setting it on this example would wait for a message
that it never sends. No sd_notify integration is included. `forking` is
inappropriate for this non-forking foreground executable.

`Restart=on-failure` requests restart after qualifying failures, such as a
nonzero exit code, subject to manager rules and start rate limits. A normal
SIGTERM handled by this program produces exit zero. A manager-requested stop
does not trigger an automatic restart merely because restart policy is set.
`RestartSec=2s` avoids an immediate tight retry loop; it is not a health check.

## Dependencies and shutdown

`After=other.service` orders jobs when both are scheduled; it does not pull the
other unit in. `Wants=` requests another unit with weaker failure coupling.
`Requires=` establishes stronger requirement relationships, whose effects also
depend on ordering and activation state. Neither automatically implies
`After=`. This heartbeat example needs no network or database dependency.

With no `ExecStop`, the sample relies on systemd's normal signal-based stop.
`TimeoutStopSec=5s` bounds the manager's configured graceful wait;
`KillMode=control-group` covers processes belonging to the unit, with forced
termination normally following the timeout. The program has no descendants and
cooperatively handles SIGTERM. These settings are not a hard real-time
termination guarantee for tasks stuck in the kernel. A successful unit check
cannot establish the behavior of a live manager.

## Logging and introductory hardening

Both output streams explicitly use `journal`. Defaults can be overridden by
manager configuration, so avoid universal claims about inherited output.
Journal access, retention, filtering and forwarding depend on host policy.
Direct terminal execution still uses the same stdio calls normally.

`DynamicUser=yes` requests a temporary unprivileged identity for this stateless
system service. `NoNewPrivileges=yes` restricts acquisition of privileges via
exec. Neither setting requires the application to be root. For a real service,
consider a dedicated `User=` where stable file ownership is required and assess
filesystem restrictions such as `ProtectSystem=` against actual write needs.
Hardening settings require compatibility testing; they do not replace correct
resource ownership or application error handling.

## Study without installing

From an **isolated copy** of this module:

```sh
make -j4
./build/02_systemd_service
# In another terminal, signal the exact PID printed by this instance:
# kill -TERM <that-pid>
systemd-analyze --help
systemd-analyze --generators=no --man=no verify examples/systemd/educational-foreground.service
```

The verifier checks unit configuration without installing it. The illustrative
ExecStart may produce a missing-executable error; distinguish that from invalid
syntax. Verification does not execute the application, prove journal capture,
exercise dynamic credentials, or establish real systemd integration. A temporary
unit copy pointing at an isolated test binary can separate path existence from
configuration validation. No host directories need changing.

On an existing managed service, `systemctl status`, `systemctl show` and
`systemctl cat`, and `journalctl -u`, are read-only inspections. In contrast,
start, stop, restart, enable and daemon-reload change manager state. They are
outside this module's validation procedure; no such actions are performed here.

## References actually consulted

Local packaged systemd 255 manual pages were consulted: `man 5 systemd.service`,
`man 5 systemd.unit`, `man 5 systemd.exec`, `man 5 systemd.kill`; also
`systemd-analyze --help`. The corresponding online latest-manual pages below
were attempted but timed out, so their current contents were **not** verified:

- [systemd.service](https://www.freedesktop.org/software/systemd/man/latest/systemd.service.html)
- [systemd.unit](https://www.freedesktop.org/software/systemd/man/latest/systemd.unit.html)
- [systemd.exec](https://www.freedesktop.org/software/systemd/man/latest/systemd.exec.html)
- [systemd.kill](https://www.freedesktop.org/software/systemd/man/latest/systemd.kill.html)
