---
name: personal-c-conventions
description: Apply personal C coding conventions for snake_case naming, file headers, Doxygen API contracts, warning-clean builds and a brief risk review when the user requests this personal style or a personal project explicitly adopts it. Do not impose these preferences on company/team code or override established project conventions.
---

# Personal C conventions

## Establish applicability

Inspect the user's request, project instructions, formatter configuration and nearby code. Apply this profile when the user explicitly requests it or the project has explicitly adopted it as a personal C convention. A private repository, a home-directory path or the fact that code is written in C does not establish adoption.

For company/team projects, follow their conventions. An explicit request to use this profile there still requires reconciling conflicts with the project's requirements. If adoption is unclear, follow existing conventions and ask only when the choice materially affects the requested work; do not silently impose this profile.

Keep changes within the task. A request to review authorizes findings, not source edits. A small implementation change does not authorize renaming public APIs, rewriting existing comments or reformatting the repository. Preserve ABI/API compatibility unless the user authorizes changing it.

## Personal defaults

- Use meaningful snake_case names for functions and variables; use UPPER_SNAKE_CASE for macros. Prefer names that describe intent and ownership over obscure abbreviations. Conventional short names such as a local loop index are acceptable when clear.
- Preserve established external names and required interface names. Do not rename an exported function merely to satisfy naming preferences.
- Follow the project's formatter and surrounding indentation/brace style. This profile does not prescribe Linux kernel style, eight-column tabs, a C version or a compiler for every project. Use the project's supported language standard and build system.
- Add a short file introduction to new C source/header files. For existing files, add or update it when the requested change materially affects the file's responsibility, or when documentation work is requested; avoid unrelated comment churn.
- Document public API contracts with Doxygen. For internal functions, use a brief comment when assumptions, ownership or behavior are not clear from the name and code. Do not generate repetitive documentation for every trivial helper.
- Keep comments factual and consistent with behavior. Explain intent, invariants or non-obvious decisions; do not narrate each statement. Follow the project's documentation language, without introducing arbitrary one-line limits.

## File introduction and API documentation

A file introduction states what the file does and, when useful, its responsibility or limits. Use stable information instead of conversation history or a task transcript. For example:

```c
/**
 * @file order_manager.c
 * @brief Create and track child processes for order processing.
 *
 * The parent owns the PID list and aggregates child results.
 */
```

Use that layout as an example, not a requirement to make every header equally long. Retain required license notices and do not invent author or copyright metadata.

For a public function, document the relevant parts of its contract:

- Purpose and required input validity, including whether NULL or empty input is accepted.
- Parameter direction/mutation and any buffer-length relationship.
- Ownership and lifetime of borrowed inputs and returned resources, including who releases them.
- Return values and the actual error-reporting mechanism; distinguish library return policy from application termination.
- Relevant side effects, thread-safety assumptions, encoding/locale behavior or bounds when they affect callers.

Use @brief, @param, @return, @pre or @note as needed; do not fill every tag with boilerplate. Keep the public declaration as the primary location when headers expose the API. Implementation comments explain internal reasoning rather than duplicating the entire contract. Update documentation when behavior changes.

## Risk review before handoff

Review the actual change proportionally to its scope. Select applicable questions: Does implementation match the agreed contract? Are ownership/lifetimes and failure cleanup sound? Are relevant boundaries and assumptions addressed? What has actually been checked?

For input conversion or library utilities, consider encoding/locale, input validity and allocation/error behavior when relevant. For process, concurrency, I/O or IPC changes, use applicable technical guidance if available; this style profile does not replace domain reasoning or require every technical skill for a small task.

Fix concrete in-scope defects when implementation is authorized. Report unresolved contract questions or material risks instead of disguising them as comments. Do not leave a known fixable defect merely because it is listed in a risk review, and do not expand into a speculative audit or unrelated hardening.

Place information where it belongs:

- Durable caller responsibilities and supported limits belong in API documentation.
- Non-obvious implementation invariants belong near the relevant code.
- Remaining risks, assumptions and verification gaps belong in the handoff response or an existing requested review artifact.

Do not append a permanent RISK REVIEW block to every source file. Keep handoff notes brief and specific; do not invent risks to fill a section or claim that no risks exist. Respect the user's requested output format, including code-only requests; do not hardcode a competing report template.

## Build conventions

- Reuse the existing build system. Add a Makefile or CMake configuration only when the task needs one; do not introduce both or switch systems merely to apply this profile.
- Require successful compilation/linking with zero warnings in the project's own code under its supported toolchain. For GCC/Clang C targets, use `-Wall -Wextra -Werror` as the baseline. Add `-Wpedantic` when compatible with the selected dialect and required extensions; use equivalent supported options for other compilers. Follow the project's C standard rather than hardcoding C99/C11.
- Fix relevant diagnostics instead of hiding them with `-w`, blanket suppression or disabling warnings-as-errors. Any necessary narrow exception must have a concrete reason and scope; keep project warning policy separate from third-party/generated code and library consumers.
- For a new Makefile, provide `all` and `clean`, mark non-file targets `.PHONY`, track header dependencies and keep cleanup limited to owned build output. Use `CPPFLAGS`, `CFLAGS`, `LDFLAGS` and `LDLIBS` for their intended roles, and allow toolchain selection through `CC`.
- For CMake, apply warning options to owned targets with `target_compile_options(... PRIVATE ...)`, guarded for the compiler/language as needed. Keep includes, definitions, language requirements and link dependencies in their appropriate target commands. Avoid global warning flags that leak into unrelated targets.
- Inspect actual compiler commands when needed to confirm flags take effect, then run the relevant build targets. A successful configure step or an unchanged no-op build is not evidence that changed code compiled without diagnostics. Report the configuration and actual outcome; warning-clean compilation does not establish runtime correctness.

## Validation

Use existing build, formatting and documentation checks appropriate to the actual change. For behavior changes, select meaningful boundary/failure checks from the contract; do not mandate a fixed file count, test count or exhaustive fault matrix for every task. Pure documentation/style changes do not need new runtime tests solely to satisfy this profile.

Report checks actually run and material checks not performed. Separate static review, compilation, executed tests and unverified assumptions. Clean warnings or a successful test set do not establish universal correctness or thread safety.
