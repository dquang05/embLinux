# Handwritten GNU Make builds

## Model the graph

Confirm this is authored GNU Make, not CMake output or Kbuild. Keep the current layout and public targets. For a new small Makefile, normally expose all and clean and mark non-file goals .PHONY. Give each requested output its own prerequisites; direct targets and make -j must not depend on all having run first. Use order-only prerequisites for directories whose existence, not timestamp, matters. Generated headers need an explicit generation edge before their first compilation. See [GNU Make rules](https://www.gnu.org/software/make/manual/make.html#Rules).

Track included headers, preferably through compiler-generated dependency files when supported. With GCC/Clang-style -MMD -MP, ensure the .d file names the actual object target, include dependencies without accidentally changing the default goal, and preserve any first-build generator dependency. Do not equate dependency files with tracking changes to command-line flags; variants need separate outputs or deliberate configuration invalidation. See [automatic prerequisites](https://www.gnu.org/software/make/manual/html_node/Automatic-Prerequisites.html) and [GCC dependency options](https://gcc.gnu.org/onlinedocs/gcc/Preprocessor-Options.html).

## Keep tools, flags and inputs distinct

Use CC/CXX for C/C++ compilation and the appropriate language driver for the final link, particularly when C++ runtime support is required. Use AR for archives, not the executable link recipe. Respect supported toolchain overrides. CPPFLAGS supplies preprocessing options, CFLAGS/CXXFLAGS compilation options, LDFLAGS linker options and LDLIBS library operands. Preserve their argument ordering and avoid replacing caller flags with an unrelated fixed profile. See [Make implicit variables](https://www.gnu.org/software/make/manual/html_node/Implicit-Variables.html) and [GCC link options](https://gcc.gnu.org/onlinedocs/gcc/Link-Options.html).

Object paths must distinguish same-basename sources and incompatible compile configurations. Separate compilation from linking when incremental behavior matters. Flags needed at both stages, such as a selected threading or sanitizer configuration, must reach both where the toolchain requires them; adding only a final-link option cannot instrument previously built objects. Keep third-party warning policy separate from owned code.

When a sub-build is needed, use the recursive make mechanism ($(MAKE)) so jobserver/options propagate rather than hardcoding another make process. Check quoting at both Make expansion and shell execution layers; shell quotes alone do not prevent Make from consuming dollar signs. Do not hide recipe failures or make parallel builds pass by suppressing needed dependencies. See [recursive Make](https://www.gnu.org/software/make/manual/html_node/Recursion.html).

## Validate the change

For graph changes, inspect a real build, then change a relevant header/generated input and confirm the affected outputs rebuild. Check a direct target from an empty owned build directory or parallel build when ordering changed. Inspect actual compile/link arguments; make -n describes a plan without proving successful execution. A later no-op is useful incremental evidence, not proof that the initial compilation happened.

Keep clean limited to known owned outputs, guarding empty/root/source paths if cleanup is configurable. Do not invoke clean concurrently with build goals. For library artifact policy, PIC, archive extraction order or loader behavior, consult linux-shared-libraries only when those concerns are part of the task; do not paste generic library recipes into every Makefile.
