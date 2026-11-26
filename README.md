# embLinux

Reusable Codex skills for Linux systems engineering and C/C++ projects, supported by archived studies and experiments.

Active development focuses on reusable agent skills. Real projects provide evidence for improving those skills; application code, hardware configuration and deployment details belong in their own project workspaces. Archived examples and experiments have different assumptions and validation histories; assess those before adapting them.

## Repository layout

| Directory | Purpose |
| --- | --- |
| [.agents/skills/](.agents/skills/) | Reusable C/C++ build and Linux workflows, plus personal C conventions |
| [linux_system_engineering/](linux_system_engineering/) | Archived Linux curriculum: concepts, C examples, and module-local Makefiles |
| [modern_cpp_core/](modern_cpp_core/) | C++23 experiments in concurrency, coroutines, data structures, memory, and parallel patterns |
| [C++_ConcurrencyInAction/](C++_ConcurrencyInAction/) | Notes and implementations developed while studying C++ concurrency |

The Linux curriculum is maintained as a read-only reference. Ongoing reusable guidance is developed in the skills. The C++ components remain experimental; build success and selected tests do not establish production readiness, hard realtime behavior, or correctness under every thread schedule.

## Reusable skills

Each skill contains a `SKILL.md` entry point. Focused references are bundled where needed, so the skill can be copied or installed independently of the curriculum.

| Skill | Scope |
| --- | --- |
| [c-cpp-code-navigation](.agents/skills/c-cpp-code-navigation/SKILL.md) | Compilation-aware definitions/references and Bear/native compilation databases, with an optional local clangd helper |
| [c-cpp-build](.agents/skills/c-cpp-build/SKILL.md) | GNU Make/CMake target graphs, toolchain configuration, incremental/parallel builds, and consumer integration |
| [linux-shared-libraries](.agents/skills/linux-shared-libraries/SKILL.md) | Static/shared/plugin selection, PIC, ELF symbols/API/ABI, runtime discovery, and loader lifetime |
| [linux-process-control](.agents/skills/linux-process-control/SKILL.md) | Process creation, exec, reaping, daemon/service lifecycle, and shutdown |
| [linux-concurrency](.agents/skills/linux-concurrency/SKILL.md) | Thread lifetime, shared-state ownership, synchronization, and cancellation |
| [linux-ipc-networking](.agents/skills/linux-ipc-networking/SKILL.md) | Peer protocols, framing, IPC selection, publication, backpressure, and cleanup |
| [linux-system-io](.agents/skills/linux-system-io/SKILL.md) | Descriptor/stdio I/O, readiness loops, deadlines/timerfd, and storage synchronization |
| [linux-filesystem](.agents/skills/linux-filesystem/SKILL.md) | Path/object selection, namespace operations, links, permissions/ACLs/xattrs, and inotify state tracking |
| [linux-memory-management](.agents/skills/linux-memory-management/SKILL.md) | Allocation ownership, mapping/COW, page protections, memory locking, residency, and advice |
| [linux-debugging](.agents/skills/linux-debugging/SKILL.md) | Bounded diagnostic investigations and interpretation of tool evidence |
| [linux-kernel-drivers](.agents/skills/linux-kernel-drivers/SKILL.md) | Kernel target/Kbuild, character-device/ioctl I/O, platform/DT/GPIO and I2C integration, execution context, synchronization, and device lifetime |
| [personal-c-conventions](.agents/skills/personal-c-conventions/SKILL.md) | Naming, file introductions, Doxygen contracts, personal warning policy, and a brief risk review |

The personal C profile applies when requested or explicitly adopted by a project. Existing project conventions remain authoritative for that project.

User-space build mechanics live in `c-cpp-build`, with separate Make and CMake references; library/linker/loader contracts live in `linux-shared-libraries`. Both build tools can serve C or C++ projects. Kernel modules use `linux-kernel-drivers` for Kbuild and kernel-side contracts; a separate user-space client can still use the existing user-space skills.

`c-cpp-code-navigation` uses native compilation database exports or Bear to supply clangd with the actual build configuration. An optional local Python helper can query definitions visible from one translation unit; that script is excluded from Git and is not included in a fresh clone. Project-wide reference searches require an appropriate LSP integration and index. Skills do not grant execution permissions. On some sandbox configurations, Bear's local socket or diagnostic tracing needs separately approved execution.

### Scope and validation status

The current collection provides a foundation for Linux user-space C/C++ work and basic kernel-driver contracts. The kernel skill covers target/Kbuild, character devices/ioctls, execution context, resource lifetime, platform/Device Tree/GPIO integration and I2C client transactions. Device protocols and board-specific behavior still require the target's documentation. Topics such as file locking, scheduling/resource limits and standalone timers are not covered comprehensively.

Reusable API contracts and engineering workflows belong in the skills. Application architecture, hardware constraints, business protocols and deployment requirements belong in the target project. Further depth can be added when it is reusable and supported by evidence.

Skill validation is uneven. Structural/reference checks and selected native build/runtime exercises have passed, but these do not establish reliable automatic selection, comprehensive technical correctness or consistent performance across projects. Curriculum review history and skill validation are separate evidence.

The kernel skill has passed structural and local-reference checks. Assignment evaluations include static driver review, host fixtures, overlay compilation/resolution and an x86-64 module build against prepared Linux 6.1 headers. Raspberry Pi/BSP cross builds and kernel/hardware runtime checks remain pending; evaluations of older skill revisions do not establish behavior of later reference additions.

### Independent evaluation with assignments

Use real assignments in their own workspace to evaluate both skill selection and the resulting work:

1. Start a fresh session with the assignment and that project's instructions. For an automatic-selection trial, let the agent select skills without supplying expected names, prior solutions or development-session conclusions. Evaluate explicit invocation separately if needed.
2. State the permitted work: analysis only, implementation, or review. Keep instructor requirements and submission constraints as the acceptance criteria. Record ambiguities or apparent errors in the assignment rather than silently changing them.
3. Ask the agent to report the skills/references actually read, assumptions and checks actually run. Where tool traces are available, use them to corroborate the report; a claimed skill name alone is insufficient evidence.
4. Review the result independently against the assignment, API contracts and observed behavior. Check relevant build, failure and cleanup paths; distinguish compilation, runtime results, environment limitations and untested cases.
5. Feed concrete findings back into the smallest relevant skill change. An assignment outside the catalog may correctly use no skill. Preserve useful project-specific requirements without turning every exercise detail into a universal rule.

For an independent trial, avoid consulting this repository's curriculum or earlier solutions unless access to them is part of the evaluation. Apply the personal C profile only when the test project explicitly adopts it or the user requests it. Evaluate the current collection before expanding it merely to increase the skill count.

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
