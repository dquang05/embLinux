# Chapter 02: C Programming and Libraries

## Objectives
- Understand System Programming Concepts and how they differ from standard Application Programming.
- Master Linux Error Handling mechanisms (`errno`, `perror()`, `strerror()`).
- Differentiate between Static (`.a`) and Shared (`.so`) Libraries.
- Learn how to create, link, and dynamically load libraries at run-time.

## References
- **TLPI**: Chapter 3 (System Programming Concepts).
- **TLPI**: Chapter 41 (Fundamentals of Shared Libraries).
- **TLPI**: Chapter 42 (Advanced Features of Shared Libraries).

## Usage Instructions
- Read the detailed theoretical concepts in the `docs/concepts.md` document.
- Build using the local [Makefile](Makefile): `make`. Inspect [library linking](src/library_demo.c), [dynamic loading](src/dlopen_demo.c), [math implementation](src/math_lib.c) and [error handling](src/error_handling_demo.c).
- `./build/error_handling_demo` returns0 only after the expected private-path ENOENT demonstration; `./build/error_handling_demo existing` exercises successful open/close. Unexpected operation failures return1 and invalid arguments2. Each run removes its owned fixture; neither outcome assumes a global `/tmp` name is absent.
- `app_static` incorporates `libmath.a` but may still depend on shared libc. See [concepts](docs/concepts.md); these are educational examples, not deployment guarantees.
