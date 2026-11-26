# Target and Kbuild

## Establish the target

- Record whether the deliverable is a source review, built-in driver or external module. Identify the kernel release and vendor/BSP revision, architecture, relevant configuration, configured build output and SDK/compiler. The host's running kernel is the target only when that is actually the intended environment.
- Check declarations and nearby users in the target tree for version-sensitive APIs, including class creation and bus probe/remove callbacks. Vendor backports can invalidate assumptions based only on `LINUX_VERSION_CODE`; avoid speculative compatibility branches for unrequested kernels.
- Follow the target tree's coding style, Kconfig/Kbuild integration and warning policy. Do not apply user-space `CFLAGS`, `-std=`, `-Werror`, libc headers, `-shared` or `-fPIC` as a substitute for kernel build rules. Preserve existing project choices where appropriate.

## External modules

An external module needs a configured/prepared kernel build tree with the required generated headers. Module versioning can also require the matching `Module.symvers`; `modules_prepare` alone does not generate it when `CONFIG_MODVERSIONS` is enabled. Use BSP/SDK-provided build artifacts when that is the project's supported route.

A basic Kbuild declaration for a single source named `example.c` is:

```make
obj-m += example.o
```

With `KDIR` set to the target kernel build directory and `MODULE_DIR` to the absolute module source directory, the established external-module interface is:

```sh
make -C "$KDIR" M="$MODULE_DIR" modules
```

Pass `ARCH`, `CROSS_COMPILE` or the SDK's LLVM/compiler settings as required by that target. Do not silently mix host headers, target objects and a different compiler environment. Use Kbuild's composite-object rules for multi-source modules rather than linking a user-space shared library. A wrapper Makefile may provide the project's `all` and `clean` targets without replacing Kbuild.

## Proportionate validation

- For review-only work, inspect API declarations and lifecycle paths where available; report an unspecified target or unavailable tree. Do not label hypothetical compiler output as a build result.
- When building, record the actual kernel tree/configuration and compiler, inspect warnings and modpost errors, and verify the resulting module's architecture/dependencies as relevant. Do not bypass unresolved symbols or force version mismatches to turn a failed build into a load test.
- For changed build rules, check relevant direct/parallel/incremental behavior and restrict cleanup to owned outputs. Run target-supported static analysis or style checks when useful; neither is a substitute for compilation or lifetime reasoning.
- Keep compilation, installation, loading, successful probe and hardware operation as separate results. Build success against one tree does not prove compatibility with a vendor tree or another running kernel. Install/load only when those steps are within the authorized target workflow.

## Authoritative sources

- [Building external modules](https://docs.kernel.org/kbuild/modules.html): Kbuild entry points, prerequisites and module versioning. Use documentation matching the target before adopting newer options.
- [Linux kernel coding style](https://docs.kernel.org/process/coding-style.html): kernel conventions; target subsystem conventions may refine them.
