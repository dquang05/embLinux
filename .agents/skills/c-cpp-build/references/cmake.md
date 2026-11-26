# Target-based CMake builds

## Establish configuration and ownership

Read the declared minimum version, presets/toolchain and existing targets. Use a separate build tree, preserving the selected generator, compiler, ABI and configuration. CMake generates the native build files; repair CMakeLists.txt or relevant .cmake inputs, not generated Makefiles. Separate single-config CMAKE_BUILD_TYPE from a multi-config generator's build --config selection. Do not reuse a cache from an incompatible compiler/toolchain. See [CMake generators](https://cmake.org/cmake/help/latest/manual/cmake-generators.7.html) and [build configurations](https://cmake.org/cmake/help/latest/manual/cmake-buildsystem.7.html#build-configurations).

For an existing cross build, respect CMAKE_TOOLCHAIN_FILE, sysroot and host-versus-target discovery rules. A target binary generally cannot be run directly on the host; report compilation separately from execution. This reference does not configure a complete SDK. See [CMake toolchains](https://cmake.org/cmake/help/latest/manual/cmake-toolchains.7.html).

## Describe requirements as targets

Use add_executable/add_library and target commands for includes, definitions, language features, compile options and link options. Prefer available imported dependency targets to raw development-machine paths or global link directories. Express PUBLIC requirements needed by the target and its consumers, PRIVATE implementation requirements and INTERFACE consumer-only requirements. Warning preferences are usually private; necessary public-header requirements are not. See [target usage requirements](https://cmake.org/cmake/help/latest/manual/cmake-buildsystem.7.html#target-usage-requirements).

Represent library dependencies through target_link_libraries, not manually ordered archive paths when a proper target exists. A static archive has no normal link step: its private implementation dependencies can still be needed at a consumer's final link. PRIVATE must not be interpreted as making that dependency disappear. Check actual link commands when resolving a transitive or cyclic dependency issue. See [target_link_libraries](https://cmake.org/cmake/help/latest/command/target_link_libraries.html).

Apply compiler/language-specific options only where supported, and keep compile versus link instrumentation consistent. COMPILE_WARNING_AS_ERROR needs CMake 3.24+ and compiler support; retain the project's supported approach instead of silently raising its minimum version. Required flags must actually reach owned targets without leaking personal warnings to dependencies or exported consumers. See [warning-as-error support](https://cmake.org/cmake/help/latest/prop_tgt/COMPILE_WARNING_AS_ERROR.html).

For generated sources/headers, declare producer outputs, dependencies and byproducts as appropriate for the supported generator/version; do not rely on configure-time file existence or target listing order. See [add_custom_command](https://cmake.org/cmake/help/latest/command/add_custom_command.html).

## Consumers and validation

When installation/export is requested, distinguish build-tree and install-tree include/dependency requirements. Export targets with relocatable paths and discoverable dependencies; verify with a separate minimal consumer against an owned staging prefix. A successful in-tree link is not install-tree validation. Do not add packaging to a simple executable task. See [importing/exporting guide](https://cmake.org/cmake/help/latest/guide/importing-exporting/index.html).

Use the relevant configuration with cmake --build, inspect verbose compiler/link commands as needed, and run selected tests with that configuration. Check a representative rebuild after changing an input when dependencies changed. For library-type choice, PIC, SONAME or runtime search policy, use linux-shared-libraries when needed; implement that policy with supported target properties here rather than global flags.
