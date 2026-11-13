# Core Concepts: C Programming and Libraries

This document covers essential system programming concepts and the management of libraries in Linux, based on *The Linux Programming Interface (TLPI)*. All examples and concepts here assume the usage of the GNU C Library (`glibc`) in a POSIX-compliant environment.

---

## 1. System Programming Concepts

### System Calls vs. Library Functions
- **System Call:** A controlled entry point into the kernel, allowing a process to request the kernel to perform a privileged action on its behalf. System calls change the processor state from User Mode to Kernel Mode.
- **Library Function:** A standard function provided by a library (like `glibc`). While some library functions (e.g., `strlen()`, `strcpy()`) do their work entirely in User Mode, others (e.g., `printf()`, `malloc()`) act as wrappers that eventually invoke one or more system calls.

### The Standard C Library (glibc)
The GNU C Library (`glibc`) is the core library for Linux system programming. It provides the system call wrappers, standard C functions, and POSIX thread (`pthread`) implementations.

### Error Handling in Linux
Failure detection follows each API's documented return contract. Many system calls return `-1` and set `errno`; some library calls use `NULL`. `errno` is a thread-local modifiable integer lvalue provided by `<errno.h>`, not shared error state between threads.
- Check the return contract first; a successful call may leave an old `errno` or change it. A nonzero `errno` alone does not prove failure.
- Save `errno` immediately after detecting failure, before cleanup or other diagnostics can change it.
- For ambiguous results, follow the API-specific protocol: clear `errno` before `strtol()` and check range, end pointer and the error result; clear it before `readdir()` to distinguish end-of-directory from error; `getpriority()` may validly return `-1`, so clear/check `errno` around that call.
- Many pthread functions return an error number directly; use that value rather than `errno`. See [Module 05 pthread errors](../../05_thread/docs/04_pthreads_api.md).
- `perror(msg)` prints the description of the current `errno`; `strerror(saved_error)` describes a saved error number. The [error example](../src/error_handling_demo.c) preserves both diagnostics' original cause.

[errno contract](https://man7.org/linux/man-pages/man3/errno.3.html). Do not assume all library APIs use the same error convention.

---

## 2. Fundamentals of Shared Libraries

### Static vs. Shared Libraries
- **Static Libraries (`.a`):** An archive of object files. When a program is linked against a static library, the linker copies the required object code directly into the final executable.
  - *Pros:* No runtime dependency on that archive; other shared-library dependencies may remain. The Makefile links `app_static` with `libmath.a` without `-static`, so its name does not mean fully static.
  - *Cons:* Large executable size, requires relinking to incorporate updated archive code (source recompilation is not always needed).
- **Shared Libraries (`.so`):** Eligible library code pages can be shared by processes; each process still has its own mapping and private writable state. Dynamic dependencies and ABI compatibility must be available at runtime.
  - *Pros:* Saves disk space and RAM, easy to upgrade without recompiling dependent applications.
  - *Cons:* Slightly slower execution due to dynamic symbol resolution, potential "dependency hell" if versions mismatch.

### Position-Independent Code (PIC)
To create a shared library, the object files must be compiled with the `-fPIC` flag. This generates code that can execute correctly regardless of where it is loaded in the process's virtual memory space.

### Library Naming Conventions (Soname)
Shared libraries typically have a *soname* (Shared Object Name), which is used to manage versioning. The format is usually `lib<name>.so.<major_version>`. The linker embeds the *soname* inside the executable, selecting the intended major-version dependency at run-time; the name alone does not prove ABI compatibility.

### Dynamic Linker and Search Path
At run-time, the dynamic linker (`ld.so`) searches for shared libraries in standard directories (e.g., `/lib`, `/usr/lib`). If your library is in a custom directory, you must inform the dynamic linker by:
- Setting the `LD_LIBRARY_PATH` environment variable.
- Or using the linker's `-rpath` flag during compilation.

---

## 3. Advanced Features of Shared Libraries

### Dynamically Loaded Libraries (dlopen API)
Instead of linking a library at compile-time, a program can load a shared library explicitly at run-time using the `dlopen` API. This is the standard mechanism for implementing **Plugins**.
- `dlopen()`: Loads a shared library into the process's memory.
- `dlsym()`: Looks up the memory address of a specific function (symbol) within the loaded library.
- `dlerror()`: Returns a string describing the last error that occurred in the `dl` API.
- `dlclose()`: Unloads the shared library.

### Controlling Symbol Visibility
By default, all functions in a shared library are visible (exported). To prevent name collisions and improve linking speed, you should hide internal functions:
- Use the compiler flag `-fvisibility=hidden`.
- Explicitly mark public functions with `__attribute__((visibility("default")))`.

> **Tip - Preloading Shared Libraries:** By setting the `LD_PRELOAD` environment variable, you can force the dynamic linker to load a specific shared library *before* any others. This powerful technique allows you to intercept and override standard functions (like `malloc` or `open`) without recompiling the original program!
