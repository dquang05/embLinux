# embLinux

Linux systems programming studies, modern C++ experiments, and reusable Codex skills for personal engineering projects.

The repository combines educational material with task-oriented agent guidance. Examples and experimental components have different assumptions and validation histories; assess those before adapting them to another project.

## Repository layout

| Directory | Purpose |
| --- | --- |
| [.agents/skills/](.agents/skills/) | Reusable Linux workflows and personal C coding conventions |
| [linux_system_engineering/](linux_system_engineering/) | Archived Linux curriculum: concepts, C examples, and module-local Makefiles |
| [modern_cpp_core/](modern_cpp_core/) | C++23 experiments in concurrency, coroutines, data structures, memory, and parallel patterns |
| [C++_ConcurrencyInAction/](C++_ConcurrencyInAction/) | Notes and implementations developed while studying C++ concurrency |

The Linux curriculum is maintained as a read-only reference. Ongoing reusable guidance is developed in the skills. The C++ components remain experimental; build success and selected tests do not establish production readiness, hard realtime behavior, or correctness under every thread schedule.

## Reusable skills

Each skill contains a `SKILL.md` entry point. Focused references are bundled where needed, so the skill can be copied or installed independently of the curriculum.

| Skill | Scope |
| --- | --- |
| [linux-process-control](.agents/skills/linux-process-control/SKILL.md) | Process creation, exec, reaping, daemon/service lifecycle, and shutdown |
| [linux-concurrency](.agents/skills/linux-concurrency/SKILL.md) | Thread lifetime, shared-state ownership, synchronization, and cancellation |
| [linux-ipc-networking](.agents/skills/linux-ipc-networking/SKILL.md) | Peer protocols, framing, IPC selection, publication, backpressure, and cleanup |
| [linux-system-io](.agents/skills/linux-system-io/SKILL.md) | Descriptor/stdio I/O, readiness loops, deadlines/timerfd, and storage synchronization |
| [linux-filesystem](.agents/skills/linux-filesystem/SKILL.md) | Path/object selection, namespace operations, links, permissions/ACLs/xattrs, and inotify state tracking |
| [linux-memory-management](.agents/skills/linux-memory-management/SKILL.md) | Allocation ownership, mapping/COW, page protections, memory locking, residency, and advice |
| [linux-debugging](.agents/skills/linux-debugging/SKILL.md) | Bounded diagnostic investigations and interpretation of tool evidence |
| [personal-c-conventions](.agents/skills/personal-c-conventions/SKILL.md) | Naming, file introductions, Doxygen contracts, warning-clean builds, and a brief risk review |

The personal C profile applies when requested or explicitly adopted by a project. Existing project conventions remain authoritative for that project.

### Use across projects

Codex discovers repository skills under `.agents/skills`. For use across repositories on the same machine, register the desired skill folders under `~/.agents/skills` using symlinks to this clone. Set up the links once per machine.

For example, from the repository root, when the destination does not already exist:

```sh
mkdir -p "$HOME/.agents/skills"
ln -s "$(pwd)/.agents/skills/linux-process-control" \
    "$HOME/.agents/skills/linux-process-control"
```

Inspect existing entries before linking; preserve real directories and links owned by another installation. Repeat for the skills you want available. Keep the clone at a stable location or update links after moving it.

Check `/skills` in Codex to confirm discovery. Explicit invocation is available through names such as `$linux-process-control`; automatic selection depends on the task matching the skill description. If a newly installed skill does not appear, start a new session.

## Linux curriculum

The curriculum is organized into three groups:

- [Foundations](linux_system_engineering/01_foundation/): Linux basics, C and libraries, files, processes, and threads.
- [Advanced IPC](linux_system_engineering/02_advanced_ipc/): daemons/systemd, signals, sockets, IPC mechanisms, and memory management.
- [System and I/O](linux_system_engineering/03_system_and_io/): clocks/timers, I/O models, and debugging tools.

Each module documents its own examples and build procedure. Use its local Makefile rather than assuming there is a repository-wide build. For example:

```sh
make -C linux_system_engineering/01_foundation/04_process
```

Read a module's README before running its programs. Some material includes intentional faults or opt-in diagnostic modes. [Review history and limitations](linux_system_engineering/review-status.md) record the scope of earlier checks; they are not blanket verification of the curriculum or future changes.

## Modern C++ experiments

`modern_cpp_core` uses CMake 3.16 or newer and a toolchain with the C++23 features used by the source. Module targets cover concurrency, coroutines, data structures, memory, patterns, and utilities. Its build is independent of the Linux curriculum.

From the repository root:

```sh
cmake -S modern_cpp_core -B modern_cpp_core/build/default
cmake --build modern_cpp_core/build/default --parallel
(cd modern_cpp_core/build/default && ctest --output-on-failure)
```

Optional sanitizer configurations are provided by the existing CMake project:

| CMake option | Purpose |
| --- | --- |
| `ENABLE_TSAN=ON` | ThreadSanitizer instrumentation |
| `ENABLE_ASAN=ON` | AddressSanitizer instrumentation |

Use separate build directories, such as `modern_cpp_core/build/tsan` and `modern_cpp_core/build/asan`, and enable one sanitizer at a time. Sanitizer availability depends on the compiler, runtime, and execution environment. An instrumentation startup failure is an untested configuration, not a passing test or a source-level diagnosis.
