---
name: linux-shared-libraries
description: Select, integrate, review, or repair Linux user-space static/shared ELF libraries and dlopen plugins involving PIC, symbol resolution, API/ABI, SONAME, runtime search paths or loader lifetime. Use for library/linker/loader contracts; not generic Make/CMake maintenance, kernel modules, or personal coding style.
---

# Linux shared libraries and linking

Choose the required library and deployment contract before selecting flags. Static-library comparison and integration belong here too; an archive dependency does not imply a fully static executable. Keep compiler, linker, libc/loader and target-ABI assumptions explicit.

## Workflow

1. Identify the producer, consumers, target architecture/toolchain/libc, build system and deployment environment. Distinguish source reuse, link-time dependency, runtime shared dependency and optional plugin. Preserve an existing public ABI unless a change is authorized.
2. For library choice, archive/shared linking, PIC, exports or ABI/versioning, read [linkage and ABI](references/linkage-and-abi.md). Define the public interface, dependency closure and supported compatibility; do not extract a library without a concrete reuse/distribution need.
3. For missing runtime dependencies, search paths or dlopen plugins, read [loader and plugin lifetime](references/loader-and-plugins.md). Separate link success from runtime discovery and symbol availability; map handle, function-pointer, object and callback lifetimes.
4. Make the smallest authorized change using the target project's build system. Verify consequential or uncertain behavior against primary documentation for the actual compiler/linker/loader. Do not prescribe one library type, global loader setting or source layout for every project.
5. Validate the relevant artifact and consumer: archive members or dynamic dependencies/exports, an actual final link, and bounded runs of owned native binaries from the intended deployment location. Select missing-library/symbol, dependency or teardown checks only when material; report cross-build-only evidence separately.

Report selected linkage/deployment behavior, compatibility and ownership assumptions, actual evidence and remaining gaps. A matching SONAME, successful link or sample run does not establish ABI compatibility for all consumers or safe concurrent unloading.

## Boundaries and resources

Read bundled references only as needed, resolving them from this directory including through symlinks. No learning-repository layout or index is required.

c-cpp-build, when available, handles Make/CMake dependency graphs, configuration, flag application, incremental/parallel builds and install/export mechanics. Use it only for substantial build-system work; inspecting or correcting one link option does not require both skills. This skill owns why a library needs PIC, exports or a loader policy; the build skill expresses that contract in targets/rules.

personal-c-conventions is optional and applies only when requested/adopted. Do not rename exported symbols to enforce a personal naming style. Use linux-concurrency for actual thread/callback quiescence design or linux-debugging for broader crash/tracing evidence when needed; no companion skill is mandatory for a simple library task.

Kernel modules/Kbuild, bare-metal linking, custom linker-script architecture, general package-manager/CI design, sandboxing untrusted plugins and complete C++ ABI/security audits are outside current coverage. A .ko is not an ordinary user-space .so, and in-process loading is not an isolation boundary.
