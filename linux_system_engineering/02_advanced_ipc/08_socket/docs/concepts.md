# Core Concepts: Sockets and Network Programming

This section focuses on core concepts, the operational mechanisms of APIs, and how to design servers using Sockets in C/C++ programming on Linux.

## 1. Overview of Networks and Distributed Systems
Before diving deep into Socket programming, it is crucial to understand their operating environment (LAN/WAN architecture, TCP/UDP protocols, concepts of DNS, ARP, and distributed system design models).

> [!NOTE]
> This is foundational knowledge on network system design, helping you create overall architectural solutions when building distributed software.
> Please refer to the detailed documentation: **[Network and Distributed Systems Overview](distributed_systems_overview.md)**.

## 2. Socket Architecture and API Functions (From the TLPI Book)

### 2.1 Communication Domains (UNIX vs IPv4/IPv6)
- **`AF_UNIX` (UNIX Domain):** Used for local communication between processes on the same machine (IPC). A socket may be unnamed or use a pathname (`struct sockaddr_un`); Linux also supports abstract names.
  - **Characteristics:** Data transmission, even using Datagrams (`SOCK_DGRAM`), provides reliable, ordered datagram transport on Linux. Calls can still fail, and a too-small receive buffer can discard application data; transport reliability is not a processing acknowledgement.
  - **Abstract Namespace:** (Linux only) If the first character of `sun_path` is `\0`, the socket is created in memory without generating a physical file.
- **`AF_INET` / `AF_INET6` (Internet Domain):** Communication over IPv4/IPv6 networks. Uses an IP address and Port pair (using `struct sockaddr_in` or `sockaddr_in6` structures).

### 2.2 Socket Types (Stream vs Datagram)
- **Stream Sockets (`SOCK_STREAM`, commonly TCP in the Internet domain):**
  - Transmits data as a byte-stream, with no message boundaries.
  - Connection-oriented: Requires establishing a connection prior to transmission.
  - Reliable ordered transport with retransmission; connection failures still occur, and successful send does not prove that the peer application processed the data.
- **Datagram Sockets (`SOCK_DGRAM`, commonly UDP in the Internet domain):**
  - Transmits via independent packets (datagrams), preserving message boundaries.
  - Connectionless.
  - Unreliable: Packets can be lost, duplicated, or arrive out of order.

A UDP application payload plus the UDP header forms a UDP datagram; the IP header and any relevant encapsulation add overhead to the IP packet carried along the path. Fragmentation risk depends on the effective path MTU, not a universal payload threshold. Size payloads below the usable MTU after IP/UDP/header and encapsulation overhead; Path MTU Discovery and conservative application sizing are relevant. Oversized messages can fail or fragment and become less robust. No fixed size guarantees fragmentation-free operation on every path. See [RFC 8085 §3.2](https://www.rfc-editor.org/rfc/rfc8085.html#section-3.2).

### 2.3 Address Structures and Core System Calls
- **`struct sockaddr`:** A generic structure used for casting when calling APIs, allowing functions to support multiple domains uniformly.
- **Main System Calls:**
  - `socket()`: Creates a new file descriptor for the socket.
  - `bind()`: Assigns a fixed address (name) to the socket (e.g., a network port or a file system path). For pathname `AF_UNIX`, cleanup requires a known application-owned path in a controlled directory and a justified stale-path policy. Check errors; never blindly unlink an arbitrary existing entry, which may be a regular file or an active socket pathname. A type check alone does not eliminate races in a shared writable directory. The practical UNIX example uses `socketpair`, requiring no pathname cleanup.
  - `listen()`: Enables passive listening mode, indicating to the kernel that this socket is dedicated to accepting connections.
  - `accept()`: (TCP Server) Accepts a connection from a client. It **creates a new file descriptor** dedicated to communicating with that specific client, while the original socket continues listening.
  - `connect()`: (TCP Client) Initiates a connection to the server. For UDP, `connect()` can be used to set a default destination address, allowing the use of `write()`/`read()` instead of `sendto()`/`recvfrom()`.
  - `socketpair()`: Allocates a pair of connected UNIX domain sockets (often used as a convenient two-way alternative to `pipe` for IPC).

### 2.4 Endianness and Address Conversion APIs
- **Network Byte Order (Endianness):** CPUs store data differently (x86 uses Little-endian). API/protocol integer fields defined in network byte order use **Big-endian**; host byte order may differ. A C cast does not swap bytes. Convert the relevant integer widths with `htons()`, `htonl()` (Host to Network) and `ntohs()`, `ntohl()` (Network to Host). Application payload serialization follows its protocol: strings and opaque bytes do not universally require endian conversion.
- **String IP Conversion:**
  - `inet_pton()`: Converts an IP from string format (`192.168.1.1`) to binary format.
  - `inet_ntop()`: Converts an IP from binary format back to string format.
- **Domain Name Resolution (Modern DNS API):** (Recommended over legacy functions like `gethostbyname`).
  - **`getaddrinfo()`:** Takes a hostname (`www.google.com`) and a service (`http` or `80`) as input, returning a list of `struct addrinfo`. Supports protocol-independent processing (both IPv4 and IPv6) transparently.
  - **`getnameinfo()`:** Reverse translates from a binary IP/Port to a hostname/service.

### 2.5 Advanced I/O Functions for Sockets
- **`recv()` and `send()`:** Similar to `read()` and `write()` but include a flags parameter controlling I/O behavior, such as the `MSG_DONTWAIT` flag (for non-blocking mode) or `MSG_PEEK` (reads data without removing it from the buffer).
- **`shutdown()`:** Closes one direction of the connection (Half-close). For example, `shutdown(fd, SHUT_WR)` signals the server that the Client has finished sending data (sending a FIN packet), but the Client can still continue to receive (`read`) responses from the server. This is very common when writing Clients.
- **`sendfile()`:** (Zero-copy feature) Allows copying directly from a disk file descriptor to a socket descriptor entirely in Kernel space, bypassing the application's buffer (User space). Offers extremely high performance for Web Servers.
- **`getsockname()` & `getpeername()`:** Retrieves the local IP and Port (especially after automatic connection to see which ephemeral port the OS assigned) or fetches the remote Client's address.

## 3. Server Design and TCP Lifecycle

### 3.1 TCP Connection Lifecycle (State Machine)
The ordinary roles have different paths (using RFC state names):

| Role | Typical path |
| --- | --- |
| Active open | `CLOSED → SYN-SENT → ESTABLISHED` after the handshake |
| Passive open | Listener remains `LISTEN`; a new connection passes `SYN-RECEIVED → ESTABLISHED` and can be accepted |
| Active close | `ESTABLISHED → FIN-WAIT-1 → FIN-WAIT-2 → TIME-WAIT → CLOSED` for the ordinary separate-FIN case |
| Passive close | `ESTABLISHED → CLOSE-WAIT → LAST-ACK → CLOSED` when the application closes after the peer FIN |

The listening descriptor remains a listener while each accepted connection has its own descriptor and connection state. Simultaneous opens/closes, resets and combined FIN/ACK timing can produce other transitions; not every socket visits every state. See [RFC 9293](https://www.rfc-editor.org/rfc/rfc9293.html), especially its state-machine and connection-open/close sections.

### 3.2 Server Models
1. **Iterative Server:** Handles clients sequentially, one by one. Suitable for UDP or very lightweight, immediate-response TCP services.
2. **Concurrent Server (Using `fork()`):**
   - The server calls `accept()` to receive a new TCP connection, then calls `fork()` to spawn a child process.
   - The parent retains the listener and closes its copy of the accepted connection descriptor after a successful fork. The child closes its inherited listener if unused, owns the accepted descriptor, and closes it after serving the request. The parent needs an explicit child-reaping policy (such as appropriate `waitpid` handling or a justified autoreaping policy). If fork fails, the parent still owns and must close or otherwise handle the accepted descriptor. This is an architecture sketch, not a complete supervisor; child exit/stdio policies depend on the program context.
   - This is a traditional model that is easy to program but incurs high process creation costs if the access volume is large (in which case Pre-forking, Multithreading, or I/O Multiplexing should be considered).
3. **`inetd` Daemon (Superserver):** Manages many network ports simultaneously. When a connection arrives, `inetd` automatically `fork()`s and `exec()`s directly into the service handling program (the program reads via `STDIN/STDOUT`). Useful for rarely used network services, helping conserve system RAM.

### 3.3 TIME_WAIT State and SO_REUSEADDR Option
- **Purpose of TIME_WAIT:** Persists for an interval of `2MSL` (Maximum Segment Lifetime). It retains connection state, allowing acknowledgement of retransmitted FIN segments, and helps keep delayed segments from an older connection from interfering with a later connection using the same endpoint tuple. It does not guarantee arrival of any individual final ACK packet.
- **`EADDRINUSE` Error:** Can occur on restart in some TIME_WAIT/binding situations, but also for live conflicting listeners and other local-address conflicts; inspect the actual bind conditions.
- **`SO_REUSEADDR`:** A common server policy that alters certain local-address reuse checks, not a universal solution. Conditions differ by implementation; Linux documents cases requiring the option in both prior and new bindings. A live conflicting listener cannot simply be displaced, and successful `setsockopt` does not ensure successful `bind`. See [socket(7)](https://man7.org/linux/man-pages/man7/socket.7.html). The ephemeral-port example does not need this option.

### 3.4 Advanced Socket Features
- **Reasons to use UDP:** Although lacking the reliability of TCP, UDP is extremely useful for applications requiring speed and rapid response (no connection setup/teardown latency, e.g., DNS), or when **Multicast / Broadcast** is mandatory (which TCP does not support).
- **File Descriptor Passing (`sendmsg` / `recvmsg`):** Through the "Ancillary Data" structure of UNIX domain sockets, a process can send a file descriptor reference (e.g., a newly `accept()`ed socket) to another process to handle. This is highly powerful when designing Server Pools.


## 4. Practical examples and their limits

See [README usage](../README.md#usage-instructions) for the actual command sequence.

- [TCP server](../src/01_tcp_server.c) binds only `127.0.0.1:0`, announces `PORT=<number>`, accepts one connection, checks a bounded request and echoes it before exit.
- [TCP client](../src/02_tcp_client.c) takes that numeric port, always connects to `127.0.0.1`, sends a known request, half-closes and verifies the complete echo. EOF frames this single-message protocol; short send/recv operations are handled in loops, not assumed to transfer a whole message.
- [UDP loopback](../src/03_udp_loopback.c) owns two ephemeral loopback endpoints, sends/receives two separate small datagrams and checks payload, sender address and sender port. UDP zero-length datagrams are valid, not EOF; no remote delivery guarantee is inferred.
- [UNIX socketpair](../src/04_unix_socketpair.c) uses an anonymous AF_UNIX stream pair in one process. It exchanges a small echo, half-closes each direction and closes both descriptors. There are no filesystem paths, blind unlink, children or background tasks.

The small [shared header](../include/socket_demo.h) handles bounded stream I/O, checked SIGPIPE ignore (ordinary EPIPE rather than default termination), descriptor cleanup and Linux socket timeouts. The examples use POSIX interfaces under a POSIX.1-2008 feature namespace; Linux SO_RCVTIMEO/SO_SNDTIMEO behavior bounds ordinary stalled accept/connect/send/receive operations. Five seconds is a per-operation wait, not a total transaction or real-time deadline. The receive limit is 256 bytes; a slow peer can prolong a multi-read transaction, so harness deadlines still matter. Connect errors, including EINTR, fail/close instead of blindly reissuing connect on an indeterminate socket.

No example forks or installs a service, contacts external hosts, binds public Internet interfaces or needs privileges. Program startup can fail under sandbox policy. Compilation, static analysis and successful socket transport are distinct evidence; no runtime success is inferred from a build. Main-flow stdout and scheduling may still block/delay completion. These examples are teaching programs, not production servers or reusable public networking frameworks.

## References

- [RFC 9293 — TCP](https://www.rfc-editor.org/rfc/rfc9293.html)
- [RFC 8085 — UDP guidelines](https://www.rfc-editor.org/rfc/rfc8085.html)
- [socket(7)](https://man7.org/linux/man-pages/man7/socket.7.html), [send(2)](https://man7.org/linux/man-pages/man2/send.2.html), [recv(2)](https://man7.org/linux/man-pages/man2/recv.2.html)
- [fork(2)](https://man7.org/linux/man-pages/man2/fork.2.html), [close(2)](https://man7.org/linux/man-pages/man2/close.2.html), [waitpid(2)](https://man7.org/linux/man-pages/man2/waitpid.2.html)
