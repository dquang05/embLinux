# Chapter: Socket

## Objectives
- Compare TCP, UDP and local socket semantics with finite loopback exercises.

## References
- [Detailed module documentation](docs/) and [source examples](src/).
- [Knowledge index and task routes](../../knowledge-index.md).

## Usage Instructions

Read the two documents in `docs/`. On Linux, build the four independent C examples:

```sh
make
# Equivalent: make all
# One executable only:
make build/01_tcp_server
```

TCP uses two terminals. Start the one-connection server first:

```sh
./build/01_tcp_server
```

It prints `PORT=<number>` and waits up to five seconds for a connection. In the second terminal, replace `<number>` with that actual port immediately:

```sh
./build/02_tcp_client <number>
```

The client always connects to `127.0.0.1`, sends a known request and verifies its echo. Expected success: `TCP client verified 15 echoed bytes.` and a server verification line, both exit zero. The server then closes its connection/listener and exits; it does not fork or stay in the background. If entering commands manually takes longer than the accept timeout, rerun the server to get a fresh port.

The two self-contained examples need no server terminal:

```sh
./build/03_udp_loopback
./build/04_unix_socketpair
make clean
```

UDP verifies two separate 14- and 15-byte datagrams from its owned loopback sender. UNIX socketpair verifies a 15-byte echo without creating or deleting any filesystem pathname. Each program closes its owned descriptors on ordinary success/failure. `make clean` removes the known example executables and removes an empty build directory; unrelated files there are retained.

Payloads are limited to 256 bytes. Linux socket timeouts are five seconds per operation, not a total request deadline; slow peers or scheduling can extend a transaction. SIGPIPE is explicitly ignored so stream write failures can report EPIPE. No example contacts external services, accepts a remote host argument, binds a public interface or requires root. Run builds/tests from an isolated copy if preserving repository artifacts is important.

A sandbox may deny socket/bind/connect/send with EPERM. Such a run is blocked, not a successful transport test. Expected-output descriptions above require a permitted Linux environment; see the Prompt 13 validation report for the actual tested results. No network configuration changes or privileges are needed or authorized by these commands.
