---
name: c-cpp-build
description: Create, review, or repair user-space C/C++ builds with handwritten GNU Make or CMake, including target dependencies, compiler/link configuration, incremental/parallel builds and consumer integration. Use for build mechanics; not ELF ABI/loader design, Linux Kbuild, or personal coding style.
---

# C/C++ build

Choose by the build contract and existing toolchain, not by C versus C++. CMake can generate Makefiles; determine which files are authored before editing. Keep the existing system unless the requested change requires another.

## Workflow

1. Identify the requested artifact, source/build directories, language standards, compiler/linker, tool versions, configuration and supported host/target. Inspect project instructions, current build entry points and dependency discovery. Separate configure, compile, archive/link, install and execution failures.
2. For handwritten GNU Make rules, read [Make builds](references/make.md). Track real source/header/generated-file dependencies, output ownership and correct ordering instead of relying on incidental recipe order.
3. For CMake targets, configuration or consumer integration, read [CMake builds](references/cmake.md). Express target requirements with the right scope and respect the project's minimum CMake version; do not edit generated backend files.
4. Apply the project's warning and language policy to owned code using supported toolchain options. Do not impose personal -Werror, a language standard, global flags or a directory layout on an unrelated project. Do not add both Make and CMake or extract a library merely to satisfy this skill.
5. Implement the smallest authorized change. Keep variants/toolchains in separate build outputs when their artifacts are incompatible. Check dependency/library discovery rather than hardcoding paths from the development machine; do not fetch/install dependencies or run install steps outside the task's authorization.
6. Validate the changed build contract: actual compile/link commands and artifact, relevant clean/direct-target or parallel builds, header/generated-input rebuilds and expected no-op behavior. Select checks proportional to the change; configuration success alone is not compilation. Use existing tests or a small consumer when relevant, and distinguish native execution from cross-build-only evidence.

Report the toolchain/configuration, actual commands or checks, resulting behavior and material untested paths. A clean build does not prove runtime correctness, ABI compatibility or reproducibility across environments.

## Boundaries and resources

Read only the relevant bundled reference, resolved relative to this directory including through symlinks. No curriculum layout or external knowledge index is required.

Use linux-shared-libraries, when available, for static/shared/plugin selection, ELF symbols/ABI, runtime search paths and loader lifetimes. This skill implements the resulting target/dependency graph; ordinary executable build work needs no library skill. Do not duplicate loader policy in a build recipe reference.

personal-c-conventions applies only when requested or adopted; its warning policy is a preference supplied to this workflow, not a prerequisite. Follow the target project's conventions otherwise.

Linux kernel modules must use Kbuild-specific guidance, not ordinary executable/shared-library recipes. Kernel/driver development, full cross-compilation SDK setup, package-manager/CI design, other build systems and build-system migration are outside current coverage unless separately scoped; preserve existing cross-toolchain settings instead of replacing them with native defaults.
