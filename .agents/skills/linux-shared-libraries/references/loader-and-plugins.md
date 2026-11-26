# Runtime discovery and plugin lifetime

## Separate link search from runtime search

The linker's -L search does not establish the deployed loader search path. Inspect actual DT_NEEDED, DT_RPATH/DT_RUNPATH and the target loader's rules. In glibc ELF loading, RUNPATH applies to direct dependencies, unlike RPATH's broader descendant search. Do not assume the executable's RUNPATH resolves every grandchild dependency. See [ld.so search rules](https://man7.org/linux/man-pages/man8/ld.so.8.html).

Choose system-managed installation, an application-relative layout or a controlled environment from deployment requirements. $ORIGIN is loader expansion relative to the containing executable/shared object; preserve it through the build language and shell, including Make's dollar escaping. A literal ./build path depends on cwd. Treat LD_LIBRARY_PATH as scoped configuration/diagnostic input, not a universal permanent fix; secure-execution rules may ignore it. See [loader tokens and environment](https://man7.org/linux/man-pages/man8/ld.so.8.html).

Check owned installed/staged artifacts from a different cwd and without accidental development environment assistance when relocation is promised. Prefer static ELF inspection for unknown binaries; do not execute an untrusted program or plugin merely to discover its dependencies. See [ldd caveats](https://man7.org/linux/man-pages/man1/ldd.1.html).

## Load and resolve under an explicit policy

A dlopen path containing a slash is interpreted as a path; otherwise loader search rules apply. Choose RTLD_NOW/LAZY and symbol scope from the contract, not copied sample flags. Loading can run constructors before returning; it is not an inert file check or sandbox. Check the returned handle and use dlerror for loader diagnostics. See [dlopen](https://man7.org/linux/man-pages/man3/dlopen.3.html).

For dlsym, clear the old dlerror state, resolve the symbol, then save/check dlerror's result. NULL alone does not distinguish every lookup failure. Use the exact agreed function signature and a conversion supported by the target POSIX/language implementation; do not present a void** aliasing workaround as portable ISO C/C++. For an entry point that must be callable, reject an unusable null address even if lookup reported no error. See [dlsym](https://man7.org/linux/man-pages/man3/dlsym.3.html) and [POSIX manual](https://man7.org/linux/man-pages/man3/dlsym.3p.html).

## Close only after users are quiescent

Track each successful handle acquisition and release it once. Before allowing unload, stop new plugin calls, finish existing calls/threads, unregister callbacks and destroy plugin-owned objects through their agreed release API. Retire all borrowed function/data pointers; do not infer their safety from a successful earlier lookup or dlopen's MT-Safe label. If safe unload cannot be established, choose an explicit keep-loaded policy or report the unresolved lifetime contract.

dlclose decrements loader references; success does not guarantee immediate unmapping. Check its return convention and loader error state, but never use observed residency as permission to call a retired pointer. Handle shutdown/reentrancy through the owning application's lifecycle. See [dlclose semantics](https://man7.org/linux/man-pages/man3/dlopen.3.html).

Validate only relevant contracts with owned bounded fixtures: relocated dependency discovery, missing library/symbol, interface-version rejection, initialization failure or teardown while work is pending. Keep native observations separate from simulated failures and source reasoning; a successful sample load does not validate every consumer or concurrent unload.
