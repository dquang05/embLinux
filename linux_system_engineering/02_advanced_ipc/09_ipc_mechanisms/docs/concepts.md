# Core Concepts: Ipc Mechanisms

## Reading Limits
- **OS.txt**: Chapters 3.4 to 3.8 are from line **8145** to **9840**.
- **Syntax.txt**: Chapters 43 to 48 are from line **47241** to **54521**.
- **Syntax.txt**: Chapters 51 to 54 are from line **56555** to **59518**.

Do not overwrite the content above
## 1. Shared Memory
- **Essence**: Cooperating processes share a memory region. Fastest IPC as it avoids kernel intervention after setup.
- **Pros**: High performance, zero-copy data exchange.
- **Cons**: Requires manual synchronization (e.g., semaphores/mutexes) by the programmer to avoid race conditions.
- **Details**: [shared_memory.md](shared_memory.md)

## 2. Message Passing
- **Essence**: Processes exchange messages via `send()` and `receive()` primitives. Kernel manages communication.
- **Pros**: Easier to implement distributed systems, no shared memory conflicts.
- **Cons**: Slower due to kernel involvement (system calls) and data copying.
- **Details**: [message_passing.md](message_passing.md)

## 3. Pipes
- **Essence**: A conduit allowing two processes to communicate.
- **Ordinary Pipes**: One unidirectional byte stream. Related processes commonly inherit descriptors across fork; unrelated processes can also communicate if the descriptors are passed to them.
- **Named Pipes (FIFOs)**: One unidirectional byte stream, no parent-child relationship needed. The filesystem node persists until unlink; buffered data does not persist across closes/reboots. Two channels can implement a two-way protocol.
- **Details**: [pipes.md](pipes.md)

## 4. Client-Server Communication (Sockets & RPC)
- **Sockets**: Endpoints whose addressing depends on the domain (e.g. IP/port or AF_UNIX pathname/abstract name). The type determines byte-stream versus datagram/record semantics.
- **RPC (Remote Procedure Call)**: High-level IPC. Abstracts network calls to look like local function calls. Handles parameter marshaling automatically.
- **Details**: [sockets_and_rpc.md](sockets_and_rpc.md)

## 5. IPC Taxonomy & Properties
- **Categories**: IPC is divided into **Communication** (data transfer, shared memory), **Synchronization** (semaphores, locks), and **Signals**.
- **Persistence**:
  - **Process persistence**: Object exists only as long as held open by a process (Pipes, FIFOs, Sockets).
  - **Kernel persistence**: Object exists until explicitly deleted or system reboots (Message Queues, Semaphores, Shared Memory).
  - **File-system persistence**: Object retains information across reboots (Memory-mapped files).
- **Keys and Identifiers (System V IPC)**:
  - Objects are accessed via system-wide identifiers. Keys (`key_t`), sometimes derived using `ftok()`, are lookup values. `IPC_PRIVATE` is a special constant key requesting a new object, not a unique generated key; the returned identifier names that object.
  - To prevent stale connections when a server restarts, the kernel algorithm guarantees that when a new IPC object is created, its identifier will be different from recently deleted objects, even if the same key is reused.

## 6. Synchronization Facilities
- **Semaphores**: Kernel-maintained integer used to manage exclusive access to shared resources (System V and POSIX).
- **File Locks**: Explicitly coordinate operations on the same file (`flock()`, `fcntl()`).
- **Details**: [semaphores.md](semaphores.md)
