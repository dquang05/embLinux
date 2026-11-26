---
name: c-cpp-code-navigation
description: Navigate C/C++ definitions and references with compilation-aware clangd/LSP, or prepare and diagnose compile_commands.json using native build exports or Bear. Use for semantic source exploration and wrong/missing navigation results; not generic build repair, runtime tracing, or a mandatory step for small text searches.
---

# C/C++ code navigation

Bear captures compilation commands; clangd interprets them and answers language-server queries. Installing either tool or reading this skill does not grant execution permissions or expose editor/LSP tools to an agent.

## Workflow

1. Identify the symbol/question, source revision, project instructions and active build configuration. Start with `rg` for filenames/text; use semantic navigation when macros, overloads, scopes or multiple candidates make text search insufficient. Preserve user edits and existing tooling.
2. Inspect available tools. Use an existing agent LSP integration if provided; an editor extension alone does not establish agent access. For a bounded definition query without an integration, use the optional local helper below if installed. Do not claim semantic navigation from `rg` or `clangd --check` alone.
3. Reuse a current compilation database for the intended configuration. When missing, stale or unsuitable, read [compilation database preparation](references/compilation-database.md). Prefer native exports; use Bear for builds that do not export one. Capture commands only within authorized build work.
4. Check the selected source's include paths, defines, language, compiler/target and generated headers. Point clangd at the actual database directory. A file merely existing, a successful capture or a clean clangd check does not prove database coverage or native build success.
5. Query definition/references using the available semantic tool, inspect returned source and report file/line plus configuration. Distinguish declaration from definition and textual matches from semantic references. Index results cover indexed sources/configurations, not every build variant or runtime call target; function pointers, dynamic loading and generated code may need additional reasoning.
6. If access or tooling fails, preserve the exact error, use a clearly labeled text-search fallback and report the limitation. Request narrow execution approval when available; do not change global kernel policy, install integrations or grant blanket outside-sandbox access as an implicit navigation step.

## Optional local definition helper

The helper script is local and excluded from this repository’s Git history. Check that it exists before use; otherwise use an available LSP integration or the labeled fallback above.

Run `python3 <skill-dir>/scripts/clangd_definition.py --file /absolute/source.c --line 12 --character 8 --compile-commands-dir /absolute/build` with the relevant installed skill path. Line and character are one-based; character counts UTF-16 code units, as LSP does. Use `--timeout` to change the default 20-second bound.

The helper opens one source in a fresh clangd process with background indexing disabled. It is useful for definitions visible from that translation unit; it does not provide a persistent project index or project-wide reference search. Inspect the result: an external function may resolve only to a header declaration. Use a persistent LSP integration with an appropriate index when broader coverage is required. No result does not prove a symbol is absent.

Report the source/configuration, database origin, semantic tool or fallback actually used, resolved locations and remaining uncertainty. Substantive Make/CMake repairs belong to c-cpp-build when available; runtime/syscall evidence belongs to the relevant diagnostic workflow.
