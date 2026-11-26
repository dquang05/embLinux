# Compilation databases for navigation

## Choose and preserve the configuration

Inspect an existing `compile_commands.json` before generating another. Resolve each entry's `file` relative to `directory`; check that requested sources and paths exist and that compiler, language standard, defines, includes, target/sysroot and generated inputs match the intended variant. Multiple commands for one file may represent different configurations. Do not merge incompatible variants or invent native flags for a cross build. Treat database commands as build instructions, not trusted text to execute automatically.

For CMake with supported Makefile/Ninja generators, enable `CMAKE_EXPORT_COMPILE_COMMANDS=ON` through the project's existing configuration workflow, preserving presets/toolchain/cache choices. Its output is in the build directory; configure/generate success is not a build, and generated headers may still require building. This export is not supported by every generator and has limitations with unity builds. See [CMake export documentation](https://cmake.org/cmake/help/latest/variable/CMAKE_EXPORT_COMPILE_COMMANDS.html).

## Capture an authored Make/custom build with Bear

Check installed `bear --version` and `bear --help`; this workflow uses Bear 3.x syntax, not newer-only subcommands. Example, from an authorized build directory: `bear --output /absolute/output/compile_commands.json -- make -j2 all`. Bear executes the build and observes compiler invocations; it is not a static call-graph tool. Use explicit owned output paths and preserve an existing database before replacing it. See [Bear 3.1.3 usage](https://github.com/rizsotto/Bear/tree/3.1.3).

An up-to-date incremental build may compile nothing, producing empty or incomplete capture. Prefer a separate authorized build copy/directory; inspect cleanup targets before any clean operation. Force only the necessary rebuild when appropriate. Do not blindly run `make clean`, assume `make -n` executed compilation, or use `--append` to conceal stale configurations. Check build status and resulting entries separately. Compiler wrappers, launchers, caches and sandbox restrictions can affect capture; preserve errors and distinguish interception failure from compiler failure.

## Connect clangd and verify

Use the actual database directory through the client configuration or clangd's `--compile-commands-dir=/absolute/build`. Preserve an existing root database/link; never replace one silently. Navigation artifacts contain local paths and configuration details and normally remain local; follow repository ignore policy rather than assuming a new artifact should be committed.

For a bounded parser/configuration check, run `clangd --check=/absolute/source.c --compile-commands-dir=/absolute/build`. Inspect its chosen compile command and diagnostics. This checks a translation unit; it does not perform go-to-definition, query references, link the program or validate runtime behavior. See [clangd compile commands](https://clangd.llvm.org/design/compile-commands) and [LSP/editor setup](https://clangd.llvm.org/installation).

Use only trusted explicit compiler paths if a cross-toolchain setup needs clangd `--query-driver`; that option permits running matching compiler drivers. Do not add broad wildcards as a generic fix for missing includes. The optional local helper, when installed, does not enable query-driver or project-wide background indexing; configure those separately only when required and authorized.
