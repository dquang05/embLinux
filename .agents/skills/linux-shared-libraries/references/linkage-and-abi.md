# Library choice, linking and ABI

## Choose the artifact for the requirement

Keep sources in the executable when no separate reuse/distribution boundary is needed. A static archive is useful for link-time reuse without deploying that archive at runtime, but changes normally require relinking consumers. A shared library adds a runtime dependency and compatibility/deployment obligations in exchange for a separately distributable component. Prefer a runtime plugin only when selection or extensibility actually needs dynamic loading. These are design criteria, not a size/file-count threshold or a claim that shared is always smaller/faster. See [CMake library models](https://cmake.org/cmake/help/latest/command/add_library.html).

Do not confuse a static-library dependency with a fully static executable, or a shared library linked at program build time with an optional dlopen plugin. CMake STATIC/SHARED/MODULE represent distinct intentions; choose explicitly when required rather than accidentally depending on BUILD_SHARED_LIBS.

## Resolve the actual dependency closure

Link through the appropriate compiler driver, including C++ runtime support when required. Archives contribute selected object members; an archive does not normally absorb other libraries just because it depends on them. With GNU-style linking, object/archive order can affect resolution; inspect undefined symbols and the final command before adding broad whole-archive/groups or suppressing diagnostics. Treat duplicate definitions and unresolved references as contract evidence, not a reason to append random -l options. See [GCC link options](https://gcc.gnu.org/onlinedocs/gcc/Link-Options.html) and [CMake static dependencies](https://cmake.org/cmake/help/latest/manual/cmake-buildsystem.7.html#static-libraries).

Select PIC when the target requires relocatable code for a shared object, including archive objects incorporated into it. A later -shared link cannot retroactively compile those objects as PIC. CMake enables POSITION_INDEPENDENT_CODE by default for SHARED/MODULE, not ordinary STATIC targets; set the relevant target property for a static dependency when needed. Distinguish PIC libraries from PIE executables. See [PIC property](https://cmake.org/cmake/help/latest/prop_tgt/POSITION_INDEPENDENT_CODE.html) and [GCC code generation](https://gcc.gnu.org/onlinedocs/gcc/Code-Gen-Options.html).

## Define the public contract

Identify the public headers, exported symbols, supported architecture/calling conventions, type layouts and ownership rules. Keep internal headers/symbols private where appropriate without imposing a fixed folder tree. Use visibility/export controls deliberately; do not hide symbols on an existing public library without considering consumers. See [GCC visibility](https://gcc.gnu.org/onlinedocs/gcc/Code-Gen-Options.html).

Source compatibility and binary compatibility are different. extern "C" addresses language linkage, not every layout, runtime or ownership incompatibility. When defining a C/C++ plugin boundary, make version negotiation, sizes, error handling, allocation/release ownership and exception policy explicit as relevant. Do not expose compiler-specific C++ internals as a supposedly portable ABI by accident.

Set SONAME and release/version policy from supported compatibility. An unchanged SONAME is a loader name, not an ABI proof; replacing a .so with incompatible layouts or signatures can break existing consumers without a link error. Where conventional versioned filenames/symlinks are required, verify the produced artifact and install layout instead of inferring them from the output filename. See [GNU linker SONAME](https://sourceware.org/binutils/docs/ld/Options.html#Options).

## Inspect before claiming success

Use ar/nm for owned archive contents and symbols; readelf/objdump for ELF class/machine, dynamic dependencies, SONAME and exports as relevant. Inspect dynamic exports rather than assuming every source-level function is public. These observations do not prove behavioral ABI compatibility. Link a representative consumer and check supported usage; for deployment discovery or plugins, read the loader reference. See [nm](https://sourceware.org/binutils/docs/binutils/nm.html) and [readelf](https://sourceware.org/binutils/docs/binutils/readelf.html).
