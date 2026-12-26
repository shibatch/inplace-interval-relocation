# In-place interval relocation in C

This C11 sample builds compressed first-return plans for overlapping byte ranges and executes them on one thread. It follows the single-snapshot and sequential-reuse policies in Section 6 of Naoki Shibata’s December 26, 2026 working draft of *Compressed Planning for In-Place Interval Relocation: Unit Write Amplification and Bounded-Scratch Parallelism*. The input lists are distributed with the first arXiv version. [arXiv:2612.41375](https://arxiv.org/abs/2612.41375)

## Quick start

Run the tests with a C11 compiler and GNU Make. The command below builds the library and benchmark without thread support.

```sh
make -B CPPFLAGS=-DIR_NO_THREADS THREAD_FLAGS= test bench_relocate
```

Save this example as `example.c` in the repository root.

```c
#include <stdio.h>
#include "relocate.h"

int main(void)
{
    char buffer[] = "ABCDEFG";
    unsigned char scratch[4];
    const ir_move moves[] = {
        { 0, 2, 2 },
        { 2, 0, 2 },
        { 4, 5, 2 }
    };
    const ir_stage_options options = { .unit_bytes = 1, .scratch_bytes = sizeof(scratch) };
    ir_staged_plan *plan = NULL;
    ir_status status = ir_staged_plan_build(&plan, sizeof(buffer), moves,
                                           sizeof(moves) / sizeof(moves[0]), &options);
    if (status == IR_OK)
        status = ir_staged_plan_execute(plan, buffer, sizeof(buffer), scratch, sizeof(scratch));
    ir_staged_plan_destroy(plan);
    if (status != IR_OK)
        return 1;

    puts(buffer);
    return 0;
}
```

```sh
cc -std=c11 -O2 -DIR_NO_THREADS example.c relocate.c -o example
./example
```

The example prints `CDABEEF`.

## API

Each `ir_move` is `{src, dst, length}` in bytes. Source ranges must be pairwise disjoint, as must destination ranges. Source and destination ranges may overlap each other. Every range must fit the declared buffer size, with positive length. Gaps, identity moves, and empty move lists are valid. Source offsets, destination offsets, lengths, and intermediate thresholds must align to `unit_bytes`.

- `ir_staged_plan_build(&plan, buffer_size, moves, count, &options)` builds the reusable plan without accessing payload. `scratch_bytes` is the available capacity, rounded down to a whole transfer unit. `thresholds` is an optional strictly decreasing list of byte thresholds above that capacity. With zero capacity, the planner performs complete reduction. A partial layout uses reverse waves when they cover every move within the planning budget, with the terminal policy as the fallback. The plan owns its metadata and can outlive the move and threshold arrays.
- `ir_staged_plan_build_paper(&plan, buffer_size, moves, count, &options)` uses the exact Section 6 policy, including a single terminal stage for partial layouts.
- `ir_staged_plan_get_stats(plan)` reports peak scratch, cumulative scratch saves and bytes, final snapshot size, managed writes and ranges, plan records, and the number of reverse waves. `counts_saturated` indicates a cumulative integer counter exceeded `UINTMAX_MAX`.
- `ir_staged_plan_execute(plan, buffer, buffer_size, scratch, scratch_size)` applies the plan on the caller’s thread. Supply at least `peak_scratch_bytes` of caller-owned storage disjoint from the payload. Pass `NULL, 0` when peak scratch is zero. The same plan can execute on multiple buffers with the same initial layout. An error leaves the payload unchanged.
- `ir_staged_plan_destroy(plan)` frees the plan. Passing `NULL` is safe.

The status codes are `IR_OK`, `IR_INVALID` for invalid arguments or ranges, and `IR_NOMEM` for allocation failures. The declarations are in [`relocate.h`](relocate.h). The original complete-plan entry points and full-snapshot reference are also available there.

## Execution and planning costs

Reduction stops as soon as the active domain falls within the current threshold. The planner checks after emissions, merges and individual contractions, and shortens a batch of repeated contractions at the threshold. Each surviving label keeps its width and first-return path. Node endpoint annotations give the original addresses for residual translations.

- **Reverse waves.** For partial layouts, begin at the destination-only ranges and work backward toward the sources. Each wave copies into ranges whose values are no longer needed. If the waves cover the entire moved volume within the planning budget, the executor uses the resulting `memmove` records. It writes each moved byte once and needs zero caller-provided scratch.
- **Single snapshot.** At the final threshold, the surviving domain fits in scratch. Save all active starting intervals first. Then walk each path backward, sourcing the first edge from scratch and skipping virtual stores. Cycle groups emitted by reduction are handled separately. Total logical writes are `V + Q`, where `V` is the moved volume and `Q` is the final snapshot size.
- **Sequential reuse.** At each intermediate threshold in a closed layout, split wide paths into slices that fit the same scratch buffer. Save the last source in a slice, copy backward through the interior, then put the saved value back at the slice’s start. The start-to-end translation becomes a residual move for the next stage. A one-edge path is deferred directly. The endpoint continues to hold its old value until the next stage.

Let `T` be the cumulative width of intermediate paths with at least two edges, counted once per stage. The total logical write bound is `V + 2T + Q`. Peak scratch stays within the selected capacity even when a threshold is much larger. The benchmark reports logical write counts and amplification. Range counts follow the paper’s model for first-return execution and count coalesced `memmove` calls for reverse waves.

With `R` intervals of maximum length `L`, a reduction to a checkpoint uses `P = O(R² log(1 + L))` records, `O(R log(1 + R) + P)` planning time and `O(R + P)` metadata. Reverse-wave planning stays within the same bounds by limiting the number of frontiers according to `R` and the compressed plan size. A multistage plan retains the per-stage DAGs and descriptors, so construction and storage sum over those stages. The executor uses caller-owned payload scratch and a traversal stack bounded by the largest stage DAG depth.

## Reproduce the paper counts

`make bench-paper` builds the single-snapshot plans without allocating payloads. It reads the exact interval lists from the [arXiv reproduction ZIP](https://arxiv.org/src/2612.41375v1/anc/interval_relocation_reproduction.zip). Capture layouts use the reported transfer unit and map each original pool into a distinct range of the buffer.

```sh
make bench-paper
python3 bench_paper.py --first-return --paper-policy --scratch-bytes 4096 \
    --threshold-kib 4096 --threshold-kib 256 --threshold-kib 32
```

<details>
<summary>Paper Table 1 · Single snapshot with 4 KiB capacity</summary>

| Layout | Unit (B) | Scratch used (B) | Active paths | Cycle groups | Plan records | Managed ranges | Mean width (B) | Amplification |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Equal swap | 1 | 0 | 0 | 1 | 4 | 33,554,432 | 1.00 | 1.0000000 |
| Skew swap | 1 | 4,096 | 2 | 0 | 6 | 16,773,123 | 1.00 | 1.0002441 |
| Near-equal swap | 1 | 4,096 | 2 | 0 | 8 | 33,546,245 | 1.00 | 1.0001221 |
| Fibonacci swap | 1 | 2,584 | 2 | 0 | 42 | 17,711 | 1,364.00 | 1.0001070 |
| Three blocks | 1 | 4,095 | 3 | 0 | 30 | 30,713,242 | 1.00 | 1.0001331 |
| Random 16 | 1 | 3,875 | 16 | 0 | 526 | 1,154,238 | 7.98 | 1.0004208 |
| Random 64 | 1 | 4,091 | 64 | 0 | 2,328 | 1,238,239 | 25.63 | 1.0001289 |
| Random 256 | 1 | 4,026 | 241 | 0 | 11,178 | 15,086,229 | 9.04 | 1.0000295 |
| Random 1024 | 1 | 4,090 | 833 | 0 | 48,854 | 202,276,698 | 2.74 | 1.0000074 |
| Gaps 64 | 1 | 4,095 | 177 | 0 | 6,916 | 4,184,479 | 8.75 | 1.0001119 |
| Capture-254 | 4 | 4,096 | 230 | 0 | 16,800 | 406,990,027 | 9.89 | 1.0000010 |
| Capture-261 | 8 | 4,088 | 187 | 2 | 18,038 | 274,392,334 | 14.68 | 1.0000010 |
| Capture-109 | 16 | 4,096 | 107 | 0 | 10,462 | 162,824,535 | 25.01 | 1.0000010 |

</details>

<details>
<summary>Paper Table 2 · Random 1024 with 4 KiB capacity and sequential reuse</summary>

The thresholds below precede the final 4 KiB step. Scratch writes and managed writes are cumulative byte counts.

| Intermediate thresholds (KiB) | Peak scratch (B) | Scratch writes (B) | Managed writes (B) | Managed ranges | Amplification |
| --- | ---: | ---: | ---: | ---: | ---: |
| None | 4,090 | 4,090 | 555,226,614 | 202,276,698 | 1.000007 |
| 64 | 4,090 | 69,594 | 555,292,118 | 16,869,795 | 1.000243 |
| 256 | 4,096 | 266,213 | 555,488,737 | 4,455,435 | 1.000952 |
| 1,024 | 4,096 | 1,052,276 | 556,274,800 | 1,512,642 | 1.003783 |
| 4,096 | 4,096 | 4,196,690 | 559,419,214 | 1,849,994 | 1.015110 |
| 1,024 / 64 | 4,096 | 1,116,410 | 556,338,934 | 1,185,452 | 1.004014 |
| 4,096 / 256 / 32 | 4,096 | 4,478,652 | 559,701,176 | 388,072 | 1.016125 |
| 16,384 / 1,024 / 64 | 4,096 | 17,790,357 | 573,012,881 | 256,150 | 1.064076 |

</details>

## Single-thread benchmarks

The built-in suite and all 20 archive-backed or generated paper-driver layouts were measured with capacities of **0 B** and **4 KiB (4,096 B)**. After enabling reverse waves in the staged planner, we repeated the built-in suite and the five partial layouts in the paper driver. The planner can choose reverse waves at either capacity. **WA** is logical write amplification, `(managed writes + scratch writes) / moved bytes`.

Execution values are means of three wall-clock calls on Linux with an AMD Ryzen 9 7950X and GCC 15.2 at `-O2`, built with `IR_NO_THREADS`. Plan construction is timed separately and the execution calls reuse the plan. For **Full snapshot**, the benchmark allocates and initializes a full-size temporary buffer before timing and frees it afterward. Its time includes range validation, copying the entire input into that buffer, and copying the required ranges out. Its WA is `(buffer size + moved bytes) / moved bytes`. The detailed tables give the copy volume per call and the reference timing from each benchmark pass.

```sh
make -B CPPFLAGS=-DIR_NO_THREADS THREAD_FLAGS= bench
python3 bench_paper.py --first-return --scratch-bytes 0 --execute-all
python3 bench_paper.py --first-return --scratch-bytes 4096 --execute-all
```

The capture layouts can require about 31 GiB of memory during the full-snapshot comparison. The paper driver runs one layout at a time and accepts `--execute 'LAYOUT'` to select individual layouts.

### Execution time and write amplification

Each cell shows elapsed milliseconds / WA. For Full snapshot, the table averages the reference timings from the two capacity trials. The reference uses its own full-size buffer in both trials.

The sequential-reuse column reports a separate 4 KiB run for every layout, using intermediate thresholds of 4,096, 256, and 32 KiB. Partial layouts use the same reverse-wave or terminal policy when these thresholds are supplied.

#### Built-in layouts

| Layout | Staged 0 B | Staged 4 KiB | Sequential reuse 4 KiB | Full snapshot |
| --- | ---: | ---: | ---: | ---: |
| Four-byte cycle (§2.1) | <0.001 / 1 | <0.001 / 2 | <0.001 / 2 | <0.001 / 2 |
| Five/two exchange (§4.4) | <0.001 / 1 | <0.001 / 2 | <0.001 / 2 | <0.001 / 2 |
| Two open paths | <0.001 / 1 | <0.001 / 2.4 | <0.001 / 2.4 | <0.001 / 3.2 |
| Mixed open/closed | <0.001 / 1 | <0.001 / 2.25 | <0.001 / 2.25 | <0.001 / 2.75 |
| Single shift | 2.28 / 1 | 2.47 / 1.000061035 | 2.24 / 1.000061035 | 18.64 / 2.000000015 |
| Two shifts | 2.80 / 1 | 2.55 / 1.000061035 | 2.82 / 1.000061035 | 13.70 / 2.00000003 |
| Reverse waves | 2.71 / 1 | 2.71 / 1 | 2.81 / 1 | 7.35 / 2.333333333 |
| Long open path | 0.866 / 1 | 0.713 / 1 | 0.702 / 1 | 4.07 / 2.002604167 |
| Equal swap | 1.19 / 1 | 1.08 / 1 | 1.07 / 1 | 3.08 / 2 |
| Skew swap | 0.281 / 1 | 0.235 / 1.000244141 | 0.310 / 1.000244498 | 0.987 / 2 |
| Coprime rotation | 25.64 / 1 | 25.56 / 1.000976563 | 22.39 / 1.125977069 | 0.159 / 2 |

#### Paper-driver layouts

| Layout | Staged 0 B | Staged 4 KiB | Sequential reuse 4 KiB | Full snapshot |
| --- | ---: | ---: | ---: | ---: |
| Equal swap | 1.12 / 1 | 1.10 / 1 | 2.36 / 1 | 3.45 / 2 |
| Skew swap | 0.328 / 1 | 0.327 / 1.000244141 | 0.280 / 1.000244498 | 1.09 / 2 |
| Near-equal swap | 203.47 / 1 | 203.65 / 1.00012207 | 154.57 / 1.250122182 | 3.18 / 2 |
| Fibonacci swap | 360.34 / 1 | 1.86 / 1.000106963 | 1.24 / 1.310536751 | 2.28 / 2 |
| Three blocks | 249.24 / 1 | 251.52 / 1.000133135 | 16.04 / 1.181951648 | 2.96 / 2 |
| Random 16 | 89.00 / 1 | 12.01 / 1.000420808 | 0.463 / 1.705219709 | 0.421 / 2 |
| Random 64 | 498.83 / 1 | 23.49 / 1.000128883 | 1.74 / 1.236691715 | 2.96 / 2 |
| Random 256 | 5,600.89 / 1 | 483.16 / 1.000029524 | 14.34 / 1.0571977 | 18.91 / 2 |
| Random 1024 | 26,779.13 / 1 | 8,770.70 / 1.000007366 | 75.87 / 1.016125333 | 77.15 / 2 |
| Gaps 64 | 2.26 / 1 | 2.19 / 1 | 2.53 / 1 | 4.22 / 2.013906529 |
| Capture-254 | 323.50 / 1 | 312.39 / 1 | 317.75 / 1 | 1,286.99 / 5.037678856 |
| Capture-261 | 313.04 / 1 | 319.64 / 1 | 318.72 / 1 | 1,273.39 / 5.033572814 |
| Capture-109 | 317.74 / 1 | 318.83 / 1 | 317.74 / 1 | 1,239.68 / 4.988567273 |
| Locality equal swap | 0.002 / 1 | 0.002 / 1 | 0.001 / 1.5 | 0.002 / 2 |
| Locality coprime swap | 0.404 / 1 | 0.182 / 1.062484741 | 0.002 / 2.062454224 | 0.002 / 2 |
| Locality random 16 | 0.422 / 1 | 0.011 / 1.040054321 | 0.007 / 1.448165894 | 0.002 / 2 |
| Locality random 256 | 1.44 / 1 | 0.102 / 1.062225342 | 0.063 / 1.601837158 | 0.039 / 2 |
| Locality random 1024 | 1.19 / 1 | 0.450 / 1.062454224 | 0.273 / 1.573959351 | 0.997 / 2 |
| Locality random units | 2.00 / 1 | 1.90 / 1.0625 | 3.65 / 1.561676025 | 4,717.26 / 2 |
| Appendix A long shift | 188.36 / 1 | 188.66 / 1.000000954 | 188.96 / 1.000000954 | 934.87 / 2.00000006 |

Reverse waves cover the built-in Reverse waves layout, Gaps 64, and the three capture layouts at both capacities. Capture-254 uses 74 waves and 3,132 `memmove` calls. These plans use zero bytes of caller-provided scratch.

<details>
<summary>Exact Section 6 timings for the capture and Gaps 64 layouts</summary>

These measurements use complete reduction at 0 B and a single terminal snapshot at 4 KiB. To reproduce them, add `--paper-policy` to the paper-driver commands above.

| Layout | Staged 0 B | Staged 4 KiB | Full snapshot |
| --- | ---: | ---: | ---: |
| Gaps 64 | 914.63 / 1 | 82.37 / 1.000111879 | 3.78 / 2.013906529 |
| Capture-254 | 49,755.30 / 1 | 20,328.18 / 1.000001018 | 1,282.40 / 5.037678856 |
| Capture-261 | 24,466.90 / 1 | 13,590.99 / 1.000001015 | 1,270.87 / 5.033572814 |
| Capture-109 | 11,266.21 / 1 | 7,335.06 / 1.000001006 | 1,218.81 / 4.988567273 |

</details>

### Detailed benchmark data

Peak scratch is the largest simultaneously used scratch region. Scratch and managed writes are cumulative per execution. Managed ranges count coalesced calls for reverse waves and logical ranges before coalescing for first-return plans. The full-snapshot reference uses a full-size temporary buffer in both trials.

<details>
<summary>Built-in layouts</summary>

| Layout | Cap (B) | Plan (µs) | Records | Peak (B) | Scratch writes (B) | Managed writes (B) | Managed ranges |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Four-byte cycle (§2.1) | 0 | 4.99 | 6 | 0 | 0 | 4 | 4 |
| Four-byte cycle (§2.1) | 4,096 | 0.60 | 4 | 4 | 4 | 4 | 2 |
| Five/two exchange (§4.4) | 0 | 0.62 | 8 | 0 | 0 | 7 | 7 |
| Five/two exchange (§4.4) | 4,096 | 0.29 | 4 | 7 | 7 | 7 | 2 |
| Two open paths | 0 | 7.01 | 12 | 0 | 0 | 5 | 5 |
| Two open paths | 4,096 | 0.63 | 8 | 7 | 7 | 5 | 2 |
| Mixed open/closed | 0 | 1.14 | 10 | 0 | 0 | 16 | 16 |
| Mixed open/closed | 4,096 | 0.71 | 10 | 20 | 20 | 16 | 4 |
| Single shift | 0 | 0.61 | 6 | 0 | 0 | 67,108,864 | 67,108,864 |
| Single shift | 4,096 | 2.74 | 6 | 4,096 | 4,096 | 67,108,864 | 67,104,770 |
| Two shifts | 0 | 3.46 | 12 | 0 | 0 | 67,108,864 | 67,108,864 |
| Two shifts | 4,096 | 3.00 | 12 | 4,096 | 4,096 | 67,108,864 | 67,104,770 |
| Reverse waves | 0 | 24.30 | 14 | 0 | 0 | 50,331,648 | 14 |
| Reverse waves | 4,096 | 18.55 | 14 | 0 | 0 | 50,331,648 | 14 |
| Long open path | 0 | 3.84 | 10 | 0 | 0 | 25,165,824 | 25,165,824 |
| Long open path | 4,096 | 3.04 | 10 | 0 | 0 | 25,165,824 | 25,165,824 |
| Equal swap | 0 | 2.74 | 4 | 0 | 0 | 33,554,432 | 33,554,432 |
| Equal swap | 4,096 | 3.02 | 4 | 0 | 0 | 33,554,432 | 33,554,432 |
| Skew swap | 0 | 2.96 | 6 | 0 | 0 | 16,777,217 | 16,777,217 |
| Skew swap | 4,096 | 2.74 | 6 | 4,096 | 4,096 | 16,777,217 | 16,773,123 |
| Coprime rotation | 0 | 3.34 | 8 | 0 | 0 | 4,194,303 | 4,194,303 |
| Coprime rotation | 4,096 | 1.50 | 8 | 4,096 | 4,096 | 4,194,303 | 4,186,115 |

**Payload and full-snapshot reference**

| Layout | Unit (B) | Moves | Moved (B) | Full snapshot copy (B) | Full snapshot (0 B trial, ms) | Full snapshot (4 KiB trial, ms) |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Four-byte cycle (§2.1) | 1 | 2 | 4 | 8 | <0.001 | <0.001 |
| Five/two exchange (§4.4) | 1 | 2 | 7 | 14 | <0.001 | <0.001 |
| Two open paths | 1 | 2 | 5 | 16 | <0.001 | <0.001 |
| Mixed open/closed | 1 | 4 | 16 | 44 | <0.001 | <0.001 |
| Single shift | 1 | 1 | 67,108,864 | 134,217,729 | 18.55 | 18.72 |
| Two shifts | 1 | 2 | 67,108,864 | 134,217,730 | 13.64 | 13.77 |
| Reverse waves | 1 | 6 | 50,331,648 | 117,440,512 | 7.33 | 7.36 |
| Long open path | 1 | 2 | 25,165,824 | 50,397,184 | 2.02 | 6.12 |
| Equal swap | 1 | 2 | 33,554,432 | 67,108,864 | 3.08 | 3.07 |
| Skew swap | 1 | 2 | 16,777,217 | 33,554,434 | 1.01 | 0.967 |
| Coprime rotation | 1 | 2 | 4,194,303 | 8,388,606 | 0.168 | 0.149 |

</details>

<details>
<summary>Paper-driver layouts</summary>

| Layout | Cap (B) | Plan (µs) | Records | Peak (B) | Scratch writes (B) | Managed writes (B) | Managed ranges |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Equal swap | 0 | 6.38 | 4 | 0 | 0 | 33,554,432 | 33,554,432 |
| Equal swap | 4,096 | 6.97 | 4 | 0 | 0 | 33,554,432 | 33,554,432 |
| Skew swap | 0 | 3.31 | 6 | 0 | 0 | 16,777,217 | 16,777,217 |
| Skew swap | 4,096 | 3.08 | 6 | 4,096 | 4,096 | 16,777,217 | 16,773,123 |
| Near-equal swap | 0 | 2.38 | 8 | 0 | 0 | 33,554,433 | 33,554,433 |
| Near-equal swap | 4,096 | 2.46 | 8 | 4,096 | 4,096 | 33,554,433 | 33,546,245 |
| Fibonacci swap | 0 | 24.00 | 72 | 0 | 0 | 24,157,817 | 24,157,817 |
| Fibonacci swap | 4,096 | 13.42 | 42 | 2,584 | 2,584 | 24,157,817 | 17,711 |
| Three blocks | 0 | 5.24 | 30 | 0 | 0 | 30,758,254 | 30,758,254 |
| Three blocks | 4,096 | 5.23 | 30 | 4,095 | 4,095 | 30,758,254 | 30,713,242 |
| Random 16 | 0 | 89.64 | 714 | 0 | 0 | 9,208,482 | 9,208,482 |
| Random 16 | 4,096 | 57.92 | 526 | 3,875 | 3,875 | 9,208,482 | 1,154,238 |
| Random 64 | 0 | 165.14 | 3,160 | 0 | 0 | 31,741,994 | 31,741,994 |
| Random 64 | 4,096 | 106.20 | 2,328 | 4,091 | 4,091 | 31,741,994 | 1,238,239 |
| Random 256 | 0 | 630.57 | 13,074 | 0 | 0 | 136,365,657 | 136,365,657 |
| Random 256 | 4,096 | 525.12 | 11,178 | 4,026 | 4,026 | 136,365,657 | 15,086,229 |
| Random 1024 | 0 | 2,654.35 | 52,000 | 0 | 0 | 555,226,614 | 555,226,614 |
| Random 1024 | 4,096 | 2,484.61 | 48,854 | 4,090 | 4,090 | 555,226,614 | 202,276,698 |
| Gaps 64 | 0 | 1,487.33 | 9,033 | 0 | 0 | 36,601,945 | 9,033 |
| Gaps 64 | 4,096 | 1,499.88 | 9,033 | 0 | 0 | 36,601,945 | 9,033 |
| Capture-254 | 0 | 3,310.38 | 3,132 | 0 | 0 | 4,023,140,352 | 3,132 |
| Capture-254 | 4,096 | 2,666.34 | 3,132 | 0 | 0 | 4,023,140,352 | 3,132 |
| Capture-261 | 0 | 1,126.51 | 2,326 | 0 | 0 | 4,027,624,448 | 2,326 |
| Capture-261 | 4,096 | 1,582.75 | 2,326 | 0 | 0 | 4,027,624,448 | 2,326 |
| Capture-109 | 0 | 543.45 | 1,823 | 0 | 0 | 4,072,341,504 | 1,823 |
| Capture-109 | 4,096 | 526.46 | 1,823 | 0 | 0 | 4,072,341,504 | 1,823 |
| Locality equal swap | 0 | 3.43 | 4 | 0 | 0 | 65,536 | 65,536 |
| Locality equal swap | 4,096 | 3.37 | 4 | 0 | 0 | 65,536 | 65,536 |
| Locality coprime swap | 0 | 1.02 | 10 | 0 | 0 | 65,536 | 65,536 |
| Locality coprime swap | 4,096 | 0.89 | 8 | 4,095 | 4,095 | 65,536 | 28,677 |
| Locality random 16 | 0 | 23.36 | 442 | 0 | 0 | 65,536 | 65,536 |
| Locality random 16 | 4,096 | 13.38 | 232 | 2,625 | 2,625 | 65,536 | 890 |
| Locality random 256 | 0 | 253.10 | 4,924 | 0 | 0 | 65,536 | 65,536 |
| Locality random 256 | 4,096 | 169.66 | 3,110 | 4,078 | 4,078 | 65,536 | 6,981 |
| Locality random 1024 | 0 | 1,216.89 | 15,168 | 0 | 0 | 65,536 | 65,536 |
| Locality random 1024 | 4,096 | 651.60 | 12,014 | 4,093 | 4,093 | 65,536 | 23,295 |
| Locality random units | 0 | 30,933.23 | 131,072 | 0 | 0 | 65,536 | 65,536 |
| Locality random units | 4,096 | 31,731.69 | 131,072 | 4,096 | 4,096 | 65,536 | 65,536 |
| Appendix A long shift | 0 | 3.65 | 6 | 0 | 0 | 4,294,967,296 | 4,294,967,296 |
| Appendix A long shift | 4,096 | 6.29 | 6 | 4,096 | 4,096 | 4,294,967,296 | 16,777,202 |

**Payload and full-snapshot reference**

| Layout | Unit (B) | Moves | Moved (B) | Full snapshot copy (B) | Full snapshot (0 B trial, ms) | Full snapshot (4 KiB trial, ms) |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Equal swap | 1 | 2 | 33,554,432 | 67,108,864 | 3.51 | 3.38 |
| Skew swap | 1 | 2 | 16,777,217 | 33,554,434 | 1.12 | 1.05 |
| Near-equal swap | 1 | 2 | 33,554,433 | 67,108,866 | 3.19 | 3.16 |
| Fibonacci swap | 1 | 2 | 24,157,817 | 48,315,634 | 2.29 | 2.28 |
| Three blocks | 1 | 3 | 30,758,254 | 61,516,508 | 2.94 | 2.97 |
| Random 16 | 1 | 16 | 9,208,482 | 18,416,964 | 0.377 | 0.466 |
| Random 64 | 1 | 64 | 31,741,994 | 63,483,988 | 2.97 | 2.94 |
| Random 256 | 1 | 256 | 136,365,657 | 272,731,314 | 18.81 | 19.02 |
| Random 1024 | 1 | 1,024 | 555,226,614 | 1,110,453,228 | 77.15 | 77.16 |
| Gaps 64 | 1 | 64 | 36,601,945 | 73,712,896 | 3.88 | 4.56 |
| Capture-254 | 4 | 254 | 4,023,140,352 | 20,267,289,088 | 1,299.41 | 1,274.57 |
| Capture-261 | 8 | 261 | 4,027,624,448 | 20,273,340,928 | 1,266.57 | 1,280.21 |
| Capture-109 | 16 | 109 | 4,072,341,504 | 20,315,149,552 | 1,235.56 | 1,243.79 |
| Locality equal swap | 1 | 2 | 65,536 | 131,072 | 0.002 | 0.002 |
| Locality coprime swap | 1 | 2 | 65,536 | 131,072 | 0.002 | 0.002 |
| Locality random 16 | 1 | 16 | 65,536 | 131,072 | 0.002 | 0.002 |
| Locality random 256 | 1 | 256 | 65,536 | 131,072 | 0.041 | 0.038 |
| Locality random 1024 | 1 | 1,024 | 65,536 | 131,072 | 0.637 | 1.36 |
| Locality random units | 1 | 65,536 | 65,536 | 131,072 | 4,713.82 | 4,720.70 |
| Appendix A long shift | 1 | 1 | 4,294,967,296 | 8,589,934,848 | 936.27 | 933.47 |

</details>

### Sequential reuse details

The table reports the actual number of stages and peak scratch for the runs in the sequential-reuse column.

```sh
./bench_relocate --first-return-builtin 4194304 262144 32768
python3 bench_paper.py --first-return --scratch-bytes 4096 \
    --threshold-kib 4096 --threshold-kib 256 --threshold-kib 32 --execute-all
```

<details>
<summary>Built-in layouts with sequential-reuse thresholds</summary>

| Layout | Stages | Plan (µs) | Records | Peak (B) | Scratch writes (B) | Managed writes (B) | Managed ranges | Full snapshot (ms) |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Four-byte cycle (§2.1) | 4 | 8.68 | 16 | 4 | 4 | 4 | 2 | <0.001 |
| Five/two exchange (§4.4) | 4 | 1.20 | 16 | 7 | 7 | 7 | 2 | <0.001 |
| Two open paths | 1 | 1.34 | 8 | 7 | 7 | 5 | 2 | <0.001 |
| Mixed open/closed | 1 | 1.33 | 10 | 20 | 20 | 16 | 4 | <0.001 |
| Single shift | 1 | 0.85 | 6 | 4,096 | 4,096 | 67,108,864 | 67,104,770 | 18.61 |
| Two shifts | 1 | 3.45 | 12 | 4,096 | 4,096 | 67,108,864 | 67,104,770 | 13.75 |
| Reverse waves | 1 | 23.34 | 14 | 0 | 0 | 50,331,648 | 14 | 7.52 |
| Long open path | 1 | 5.20 | 10 | 0 | 0 | 25,165,824 | 25,165,824 | 2.05 |
| Equal swap | 1 | 3.22 | 4 | 0 | 0 | 33,554,432 | 33,554,432 | 2.97 |
| Skew swap | 4 | 5.13 | 24 | 4,096 | 4,099 | 16,777,220 | 16,773,126 | 1.06 |
| Coprime rotation | 4 | 4.22 | 24 | 4,096 | 266,241 | 4,456,448 | 3,928,196 | 0.167 |

</details>

<details>
<summary>Paper-driver layouts with sequential-reuse thresholds</summary>

| Layout | Stages | Plan (µs) | Records | Peak (B) | Scratch writes (B) | Managed writes (B) | Managed ranges | Full snapshot (ms) |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Equal swap | 1 | 4.50 | 4 | 0 | 0 | 33,554,432 | 33,554,432 | 3.72 |
| Skew swap | 4 | 17.94 | 24 | 4,096 | 4,099 | 16,777,220 | 16,773,126 | 1.09 |
| Near-equal swap | 4 | 2.97 | 26 | 4,096 | 4,198,402 | 37,748,739 | 29,358,087 | 3.14 |
| Fibonacci swap | 4 | 6.44 | 54 | 4,096 | 3,752,237 | 27,907,470 | 6,854 | 2.26 |
| Three blocks | 4 | 14.57 | 56 | 4,096 | 2,800,305 | 33,554,464 | 2,799,647 | 2.69 |
| Random 16 | 4 | 82.86 | 622 | 4,096 | 3,248,939 | 12,453,546 | 7,544 | 0.432 |
| Random 64 | 4 | 155.90 | 2,712 | 4,096 | 3,758,579 | 35,496,482 | 12,165 | 3.13 |
| Random 256 | 4 | 740.78 | 12,708 | 4,096 | 3,901,914 | 140,263,545 | 64,149 | 19.00 |
| Random 1024 | 4 | 3,046.94 | 54,936 | 4,096 | 4,478,652 | 559,701,176 | 388,072 | 77.16 |
| Gaps 64 | 1 | 621.78 | 9,033 | 0 | 0 | 36,601,945 | 9,033 | 3.75 |
| Capture-254 | 1 | 921.06 | 3,132 | 0 | 0 | 4,023,140,352 | 3,132 | 1,281.45 |
| Capture-261 | 1 | 941.26 | 2,326 | 0 | 0 | 4,027,624,448 | 2,326 | 1,267.22 |
| Capture-109 | 1 | 555.15 | 1,823 | 0 | 0 | 4,072,341,504 | 1,823 | 1,233.69 |
| Locality equal swap | 3 | 4.91 | 12 | 4,096 | 32,768 | 65,536 | 16 | 0.002 |
| Locality coprime swap | 4 | 1.73 | 22 | 4,096 | 36,862 | 98,303 | 14,357 | 0.002 |
| Locality random 16 | 4 | 25.97 | 328 | 2,773 | 15,998 | 78,909 | 517 | 0.002 |
| Locality random 256 | 4 | 283.31 | 4,634 | 4,078 | 21,760 | 83,218 | 4,132 | 0.040 |
| Locality random 1024 | 4 | 1,154.62 | 18,124 | 4,093 | 20,854 | 82,297 | 14,044 | 1.43 |
| Locality random units | 4 | 85,746.34 | 458,748 | 4,096 | 20,454 | 81,892 | 81,892 | 4,736.53 |
| Appendix A long shift | 1 | 5.74 | 6 | 4,096 | 4,096 | 4,294,967,296 | 16,777,202 | 928.43 |

</details>
