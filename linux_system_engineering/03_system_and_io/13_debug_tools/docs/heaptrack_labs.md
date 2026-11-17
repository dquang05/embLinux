# Heaptrack Labs — Heap Memory Profiling & Analysis


> **Execution and evidence scope:** Use the fresh disposable workspace and
> `lab_run` supervisor in [the README](../README.md#disposable-workspace-and-bounds).
> Compile-only blocks do not authorize executing their deliberate bugs. All old
> addresses, line numbers, frame numbers, timings and reports below are
> **illustrative**, not portable predictions or newly captured tool output.
> Undefined behavior need not crash or emit a particular signal/diagnostic.
> Instrumentation changes timing. Prefer the four finite sources for practice;
> historical corruption/recursion/deadlock snippets are opt-in source studies,
> outside the default build/run sequence. See the [review history and limitations](../../../review-status.md); review is not exhaustive verification.


> **Target Audience:** Developers familiar with basic `malloc`/`free` dynamic memory allocation who are new to Heaptrack.  
> **Objective:** Through 2 hands-on labs, master using Heaptrack (both CLI and GUI) to diagnose memory leaks and eliminate dangerous peak memory consumption spikes.

---

## What is Heaptrack?

**Heaptrack** is a fast heap memory profiler for Linux applications. It records intercepted allocation/free events and available stacks (custom/static allocators may need additional support), producing detailed reports that pinpoint:

| Problem Domain | How Heaptrack Detects It |
| :--- | :--- |
| **Memory Leaks** | Tracks allocations that are never reclaimed by a matching `free()`. |
| **Peak Memory Consumption** | Identifies the exact instant and call stack responsible for the highest tracked live allocation peak (not total resident RAM). |
| **Allocation Churn / Hotspots** | Uncovers functions that excessively allocate and deallocate temporary buffers, wasting CPU cycles. |

### Quick Comparison: Valgrind Memcheck vs. Heaptrack

| Metric / Capability | Valgrind Memcheck | Heaptrack |
| :--- | :--- | :--- |
| **Purpose** | Invalid access/initialization/free and leak diagnostics | Allocation/free histories, live peaks and churn |
| **Runtime / memory overhead** | Workload, tool and platform dependent | Workload, stack unwinding, recording and platform dependent |
| **Memory timeline** | Memcheck has other goals; Valgrind Massif measures heap histories | Allocation histories and timelines |
| **Interfaces** | CLI and integrations; Massif has separate visualization tools | CLI and GUI, depending on installation |

Neither tool is comprehensive proof of leak freedom or production suitability.
Recording/analysis can consume significant CPU, memory and disk. Measure costs
for your environment; no universal slowdown multiplier or negligible RAM claim.

---

Before any analysis command below, use the exact filename printed by the preceding recording and assign it to `profile`; repeat that assignment after each recording. The extension and output format are version-dependent.

## Environment Setup

### Installation

The following package command is a proposal requiring separate user approval and credentials; it is not an automatic lab execution step.

```bash
# Ubuntu / Debian
sudo apt-get install heaptrack heaptrack-gui

# Verify installation
lab_run heaptrack --version
```

### Compilation — Recommended Lab Debug Settings

```bash
gcc -g -O0 -o my_program my_program.c
#    │   │
#    │   └── Disables compiler optimizations — simplifies interpretation, without an exact source-mapping guarantee
#    └────── Preserves DWARF debug symbols — allows Heaptrack to resolve function names and line numbers
```

> [!TIP]
> **Use Absolute Paths:** An absolute executable path can aid binary discovery, but source lookup still needs matching debug information and valid source paths:
> ```bash
> lab_run heaptrack "$PWD/my_program"
> ```

---

## Lab 1 — Memory Leak (Cumulative Leak in Error Paths)

### Learning Objectives
- Interpret the `leaked` metric and call tree in `heaptrack_print`.
- Read call stacks to pinpoint the exact line calling `malloc()` without a matching `free()`.
- Identify a classic real-world bug: **failing to free buffers before returning early from error-handling branches**.

### Problem Scenario
Function `process()` executes 20 rounds of data processing. Each round allocates a 256-byte scratch buffer. When an simulated error occurs (`round % 5 == 0`), the function returns early and **forgets to call `free(buf)`**, leaking 256 bytes per error event.

### Buggy Code — `bai1_memleak.c`
```c
#include <stdio.h>
#include <stdlib.h>

#define NUM_ROUNDS 20

int process(int round) {
    char *buf = malloc(256);  // Allocate scratch buffer
    if (!buf) return 1;

    if (round % 5 == 0) {
        printf("  round %2d: error -> skipping\n", round);
        // BUG: Early return without calling free(buf)!
        return 0;
    }

    printf("  round %2d: completed successfully\n", round);
    free(buf);
    return 0;
}

int main(void) {
    printf("=== Start ===\n");
    for (int r = 1; r <= NUM_ROUNDS; r++) {
        if (process(r) != 0) return 1;
    }
    printf("=== Completed ===\n");
    return 0;
}
```

### Debugging Strategy
1. **Detect the Leak**: Inspect the actual leaked/live-at-end metrics and allocation call stacks. A peak alone does not establish a leak.
2. **Distinguish Temporary Allocations**: Heaptrack counts allocations immediately followed by their deallocation. This is a churn/lifetime metric, not a count of every eventual free. Never subtract it from total allocations to calculate leaks.
3. **Trace the Bug in Code**: Inspect the early `return` condition preceding `free()`.

### Compilation and Execution

```bash
gcc -g -O0 -o bai1_memleak bai1_memleak.c
lab_run ./bai1_memleak
```

**Terminal Output:**
```text
=== Start ===
  round  1: completed successfully
  round  2: completed successfully
  round  3: completed successfully
  round  4: completed successfully
  round  5: error -> skipping        <- Leaked!
  round  6: completed successfully
  ...
  round 20: error -> skipping        <- Leaked!
=== Completed ===
```

### Analyzing with Heaptrack CLI (`heaptrack_print`)

```bash
lab_run heaptrack $(pwd)/bai1_memleak
lab_run heaptrack_print "$profile"
```

**Heaptrack CLI Report (Excerpts):**
```text
MOST CALLS TO ALLOCATION FUNCTIONS
20 calls to allocation functions with 1.02K peak consumption from
process
  at /path/to/bai1_memleak.c:7
  in /path/to/bai1_memleak
20 calls with 1.02K peak consumption from:
    main
      at /path/to/bai1_memleak.c:21

PEAK MEMORY CONSUMERS
1.02K peak memory consumed over 4 calls from    <- 4 allocations remained live!
process
  at /path/to/bai1_memleak.c:7

MOST TEMPORARY ALLOCATIONS
<observed temporary count> of 20 allocations from this call site
# Temporary is not eventual-free count. The source intentionally loses 4 blocks.
process
  at /path/to/bai1_memleak.c:7
```

### Decoding the Report

| Section | Output Value | Interpretation |
| :--- | :--- | :--- |
| `MOST CALLS` | `20 calls at bai1_memleak.c:7` | Line 7 (`malloc(256)`) was called 20 times. |
| `MOST TEMPORARY` | Observed immediate-allocation/free count | Churn metric; not eventual frees or a leak formula. |
| `PEAK CONSUMERS` | Observed peak live allocation bytes | Peak and exit are different times; use leaked metrics to diagnose end-of-run ownership. |

### Analyzing with Heaptrack GUI

```bash
lab_run heaptrack_gui "$profile"
```
- **"Summary" Tab**: Total leaked: 1.00 KB across 4 leaked allocations.
- **"Memory Usage over Time" Tab**: Healthy rounds rise and fall back to the current live-allocation baseline; earlier leaks can keep that baseline nonzero. Error rounds (5, 10, 15, 20) produce non-receding stair steps on the graph.
- **"Allocations" Tab $\rightarrow$ "Leaked"**: Points directly to `process` with 1.00 KB un-freed.

### The Fix — `bai1_memleak_fixed.c`

**Replacement fragment (not standalone):** Copy complete `bai1_memleak.c` to `bai1_memleak_fixed.c`; replace only the round%5 error branch with this block. Keep the checked int-returning process and main.

```c
if (round % 5 == 0) {
    printf("  round %2d: error -> skipping\n", round);
    free(buf);  // FIX: Free buffer before returning
    return 0;
}
```

**Verification:**
```bash
gcc -g -O0 -o bai1_memleak_fixed bai1_memleak_fixed.c
lab_run heaptrack $(pwd)/bai1_memleak_fixed
lab_run heaptrack_print "$profile"
```
```text
MOST TEMPORARY ALLOCATIONS
<observed temporary allocation count> from
process
  at /path/to/bai1_memleak_fixed.c:7
# Check actual leaked bytes/allocations at exit, not a temporary percentage.
```

---

## Lab 2 — Peak Memory Spikes (Zero-Leak OOM Hazards)

### Learning Objectives
- Understand why **zero memory leaks does not mean your application is safe from OOM crashes**.
- Inspect the `PEAK MEMORY CONSUMERS` section to discover temporary allocation spikes.
- Use the "Memory Usage over Time" timeline to visualize batch vs. stream processing.
- Refactor batch processing into streaming pipelines to drastically reduce RAM requirements.

### Problem Scenario: The Out-Of-Memory (OOM) Killer Threat
On memory-constrained Embedded Linux devices (e.g., 64MB–256MB RAM) or Docker containers with strict memory limits, pressure can cause reclaim, allocation failure or OOM handling in the relevant memory domain; it does not universally select a particular victim.

```text
Allocation pressure -> reclaim, allocation failure and/or OOM handling may occur
Victim selection depends on allowed memory domain and badness adjustments
An OOM victim may receive SIGKILL; highest RSS alone does not select it
waitpid: WIFSIGNALED(status), WTERMSIG(status) == SIGKILL
Shells often encode this as 128+9 = 137; 137 alone does not prove OOM
```

### Buggy Code — Batch Allocation — `bai2_peakmem.c`
This application processes 10 data chunks of 1 MB each. It keeps ten1MiB requests live simultaneously, touches just one byte per chunk, processes them, then frees them. Requested bytes are not measured physical RAM.

```c
#include <stdio.h>
#include <stdlib.h>

#define CHUNK_SIZE  (1024 * 1024)   // 1 MB per chunk
#define NUM_CHUNKS  10

void process_chunk(char *data, int idx) {
    printf("  processing chunk %d: byte[0] = %d\n", idx, (int)data[0]);
}

// BUG: Allocates all chunks concurrently -> peak live requested allocation = 10 MiB, not necessarily RSS!
int load_all_then_process(void) {
    char *chunks[NUM_CHUNKS] = {NULL};

    // Allocate all buffers up front
    for (int i = 0; i < NUM_CHUNKS; i++) {
        chunks[i] = malloc(CHUNK_SIZE);
        if (chunks[i] == NULL) {
            for (int j = 0; j < i; ++j) free(chunks[j]);
            return 1;
        }
        chunks[i][0] = (char)(i + 1);
    }

    // Process all chunks
    for (int i = 0; i < NUM_CHUNKS; i++) {
        process_chunk(chunks[i], i);
    }

    // Free all buffers at the very end — ZERO leaks, but requested live heap peak reached 10 MiB, not measured resident memory!
    for (int i = 0; i < NUM_CHUNKS; i++) {
        free(chunks[i]);
    }
    return 0;
}

int main(void) {
    printf("=== Start ===\n");
    if (load_all_then_process() != 0) { fputs("Allocation failed\n", stderr); return 1; }
    printf("=== Completed ===\n");
    return 0;
}
```

### Debugging with Heaptrack
Valgrind reports 0 leaks because all memory is eventually freed. However, Heaptrack reveals the dangerous peak memory spike:

```bash
gcc -g -O0 -o bai2_peakmem bai2_peakmem.c
lab_run heaptrack $(pwd)/bai2_peakmem
lab_run heaptrack_print "$profile"
```

**Heaptrack Report:**
```text
PEAK MEMORY CONSUMERS
10.00M peak memory consumed over 10 calls from   <- 10 MB live simultaneously!
load_all_then_process
  at /path/to/bai2_peakmem.c:16

MOST TEMPORARY ALLOCATIONS
<observed temporary count, not the number of eventual frees> from
load_all_then_process
  at /path/to/bai2_peakmem.c:16
```

### The Fix — Streaming / Chunk-by-Chunk Processing

**Replacement fragment (not standalone):** Copy complete `bai2_peakmem.c` to `bai2_peakmem_fixed.c`; replace load_all_then_process with process_one_by_one below, and replace the main call with if (process_one_by_one() != 0) { fputs("Allocation failed\n", stderr); return 1; }. Keep includes, constants and process_chunk.

```c
// FIX: Allocate -> Process -> Free each chunk sequentially
int process_one_by_one(void) {
    for (int i = 0; i < NUM_CHUNKS; i++) {
        char *chunk = malloc(CHUNK_SIZE);
        if (!chunk) return 1;
        chunk[0] = (char)(i + 1);

        process_chunk(chunk, i);

        free(chunk);  // FIX: Free immediately after processing!
    }
    return 0;
}
```

### Comparing Peak Memory Results

```bash
gcc -g -O0 -o bai2_peakmem_fixed bai2_peakmem_fixed.c
lab_run heaptrack $(pwd)/bai2_peakmem_fixed
lab_run heaptrack_print "$profile"
```

```text
PEAK MEMORY CONSUMERS
1.00M peak memory consumed over 1 calls from    <- Peak reduced from 10 MB to 1 MB!
process_one_by_one
  at /path/to/bai2_peakmem_fixed.c:16
```

| Metric | Buggy Batch Version | Fixed Streaming Version | Impact |
| :--- | :--- | :--- | :--- |
| **Total Allocations** | 10 | 10 | Unchanged |
| **Leaked Bytes** | 0 B | 0 B | Clean in both |
| **Peak requested live chunk bytes** | 10 MiB | 1 MiB | 10x reduction for these owned chunk requests, not necessarily process RSS |

---

## In-Depth Guide: Reading `heaptrack_print` Reports

When debugging headless embedded devices or SSH remote sessions where X11/GUI is unavailable, `heaptrack_print` provides complete textual diagnostics:

### 1. `MOST CALLS TO ALLOCATION FUNCTIONS`
Shows which code paths trigger `malloc()` most frequently:
```text
MOST CALLS TO ALLOCATION FUNCTIONS
1000 calls to allocation functions with 40.00K peak consumption from
record_telemetry_event
  at /src/telemetry.c:45
```
*Use this section to detect allocation churn and excessive temporary allocations.*

### 2. `PEAK MEMORY CONSUMERS`
In the observed Heaptrack1.5.0 analyzer, these costs are call-site contributions at the **whole-record/global heap maximum**, not necessarily each site's independent high-water mark. A site may have allocated/freed earlier and show zero here; inspect the allocation timeline/event history for its own peak:
```text
PEAK MEMORY CONSUMERS
10.49M peak memory consumed over 10 calls from
load_all_then_process
  at /src/image_pipeline.c:27
```
*Use this section to locate OOM Killer risks.*

### 3. `MOST TEMPORARY ALLOCATIONS`
Reports allocations immediately followed by their deallocation; delayed frees are not all temporary:
```text
MOST TEMPORARY ALLOCATIONS
16 temporary allocations of 20 allocations in total (80.00%) from
process_sensor_data
  at /src/sensor.c:12
```
*No leak formula follows from this count. Use actual leaked/live-at-end bytes and allocation records; a deferred-free batch can be leak-free without 100% temporary allocations.*

---

## Summary & Embedded Engineering Best Practices

| Diagnostic Metric in Heaptrack | Root Cause | Engineering Solution |
| :--- | :--- | :--- |
| Nonzero leaked/live-at-end allocations | May be lost ownership or deliberately retained data; inspect lifetime | Release owned allocations on all required paths. Temporary <100% alone is not evidence of a leak. |
| High observed live allocation peak | Deferred freeing/batching or retained state | Consider bounded streaming; compare allocation bytes and RSS separately. |
| High allocation count, small sizes | Excessive allocation churn | Use memory pools, object caches, or stack buffers. |

### Standard Profiling Workflow
```bash
# 1. Compile with debug symbols and no optimization
gcc -g -O0 -o my_app my_app.c

# 2. Record allocation profile with Heaptrack
lab_run heaptrack $(pwd)/my_app

# 3. Analyze textual report via CLI
lab_run heaptrack_print "$profile"

# 4. Optional: Inspect interactive visual timeline via GUI
lab_run heaptrack_gui "$profile"
```

## Reproducible finite source and metric boundaries

[03_memory_lab.c](../src/03_memory_lab.c) provides clean (four 256-byte blocks,
all freed), leak (1024 owned bytes intentionally lost), churn (16 immediate
256-byte allocate/free pairs), and peak (eight live 4096-byte blocks, then free).
All allocations are checked; partial setup unwinds. Default execution is clean.
These owned-request figures exclude libc/tool allocations and allocator overhead.
Live allocated bytes, maximum live bytes, virtual address space, RSS and
process/cgroup accounting are different. Page touching and allocator policy
matter; the old batch snippet touches just one byte per chunk, so its ten MiB
requests do not establish ten MiB of resident memory. No OOM experiment is needed.

Run `lab_run heaptrack ./build/03_memory_lab clean`, then leak/churn/peak as
separate recordings. After **each** run, read the exact filename printed by that
installed version and set `profile` to that owned path before analysis:

```bash
# Set profile to the actual path printed by the preceding recording (not a glob).
lab_run heaptrack_print "$profile"
```

Do not infer a compressed extension or merge multiple matching runs; .gz/.zst,
options and report layout vary by build/version. `head` can hide the leaked
summary. Check full bounded analysis output, actual leaked allocations/bytes,
temporary count and peak, and attribute libc allocations separately. Profiles
are allocation evidence, not invalid-access checking or an OOM/durability proof.
If Heaptrack is absent, request package approval; Memcheck/Massif provide useful
independent evidence but do not dynamically verify Heaptrack-specific metrics.

[Heaptrack metric definitions](https://github.com/KDE/heaptrack),
[Massif](https://valgrind.org/docs/manual/ms-manual.html),
[OOM selection](https://man7.org/linux/man-pages/man5/proc_pid_oom_score_adj.5.html),
[wait status](https://man7.org/linux/man-pages/man2/waitpid.2.html).

### Observed Heaptrack 1.5.0 evidence boundary

[Prompt25 evidence](../../../../.agents/reports/prompt25-final-handoff.md) distinguishes recorder temporary counts0/0/16/0 from analyzer1/0/16/1 for clean/leak/churn/peak. These observed version-specific counts are not all-eventual-frees. Application-owned outcomes remain: clean frees four256-byte blocks; leak loses exactly1024 bytes; churn performs16 immediate allocate/free pairs; peak holds32768 owned bytes then frees them. Whole-record totals include runtime/library allocations. Requested live heap, per-site contribution at global peak, independent site peak and RSS are different metrics. Profiling does not prove physical residency, OOM behavior or uninstrumented production performance.
