# In-place interval relocation in C

Relocate overlapping byte ranges within a single buffer using a reusable plan. This C11 sample implements compressed interval-exchange planning, reverse-wave bulk copying, and scratch-budgeted parallel execution from Naoki Shibata’s [*Compressed Planning for In-Place Interval Relocation: Unit Write Amplification and Bounded-Scratch Parallelism* (arXiv:2612.41375)](https://arxiv.org/abs/2612.41375).

## Quick start

Run the tests from the repository root with a C11 compiler and GNU Make.

```sh
make test
```

The tests compare 20,000 seeded layouts and targeted cases with a snapshot-based reference. They also build a plan for large intervals without allocating a payload buffer. [GitHub Actions](.github/workflows/ci.yml) runs the tests with GCC and Clang and runs AddressSanitizer and UndefinedBehaviorSanitizer with Clang.

## Usage

Save this example as `example.c` in the repository root.

```c
#include <stdio.h>
#include "relocate.h"

int main(void)
{
    char buffer[] = "ABCDEFG";
    const ir_move moves[] = {
        { 0, 2, 2 },
        { 2, 0, 2 },
        { 4, 5, 2 }
    };
    ir_plan *plan = NULL;
    ir_status status = ir_plan_build(&plan, sizeof(buffer), moves,
                                     sizeof(moves) / sizeof(moves[0]));
    if (status == IR_OK)
        status = ir_plan_execute(plan, buffer, sizeof(buffer));
    ir_plan_destroy(plan);
    if (status != IR_OK)
        return 1;

    puts(buffer);
    return 0;
}
```

```sh
cc -std=c11 -O2 -pthread example.c relocate.c -o example
./example
```

The example prints `CDABEEF`. Each destination receives the original bytes from its source, and bytes outside the destinations stay intact.

## API reference

The declarations are in [`relocate.h`](relocate.h). Link `relocate.c` for the planner and executor. Link `relocate_reference.c` to use the snapshot comparison.

### Move records

An `ir_move` contains `{src, dst, length}`. `src` and `dst` are byte offsets from the start of the buffer. `length` is a positive byte count. Every range must fit within the declared buffer size. Source ranges must be pairwise disjoint, as must destination ranges. A source can overlap a destination. Gaps and identity moves are valid. Pass `moves = NULL` with `count = 0` for an empty move list.

### `ir_plan_build(&plan, buffer_size, moves, count)`

Validates `count` move records and writes the plan to `plan`. The buffer size describes the layout, so this call needs only the move list and size. The plan can outlive the move array. If the call fails, `plan` is set to `NULL`.

### `ir_plan_execute(plan, buffer, buffer_size)`

Applies the plan to `buffer` in place. `buffer_size` must be at least the size passed to `ir_plan_build`. You can reuse the plan on other buffers with the same input layout. An error leaves the buffer unchanged.

### `ir_plan_get_stats(plan)`

Returns the number of stored plan records and the number of nonempty reverse waves. Plan records count copy descriptors, DAG nodes, cycle groups, and direct operations. Passing `NULL` returns zero for both counts.

### `ir_plan_destroy(plan)`

Frees a plan returned by `ir_plan_build`. Passing `NULL` is safe.

### `ir_reference_execute(buffer, buffer_size, moves, count)`

Applies the same move records in place using a full-buffer snapshot allocated for the call. Keep the move array outside the payload buffer. An error leaves the buffer unchanged.

### `ir_reference_execute_with_scratch(buffer, buffer_size, moves, count, scratch, scratch_size)`

Uses caller-owned storage for the same snapshot operation. When there are nonidentity moves, pass at least `buffer_size` bytes of scratch. Keep the scratch, payload buffer, and move array in disjoint storage. The scratch can be reused across calls.

The functions that return `ir_status` report `IR_OK` on success, `IR_INVALID` for invalid arguments or ranges, and `IR_NOMEM` when an allocation fails.

## Copy strategy

A single nonidentity move uses one `memmove`. An adjacent block rotation has a fast path when the smaller block or the difference in block lengths fits in a machine word. The executor combines overlap-safe moves with up to two local scalar values.

For other layouts, planning starts with the compressed DAG from Section 4. The planner computes the longest open path from real-edge runs in the DAG as described in Appendix A.2. It expands reverse waves only when the predicted planning cost fits the budget below and a wave can move more than a machine word. Within each wave, adjacent copies with contiguous sources and destinations are merged. The executor runs the resulting copies in wave order with `memmove`.

The DAG executor walks dependencies in reverse order, skips virtual edges, and holds one word in a local scalar to close a cycle. Each nonidentity destination receives one logical write, and the executor needs no payload staging buffer.

## Parallel execution

- `ir_plan_build_parallel` builds a reusable compressed layout. Its initial scratch budget is zero.
- `ir_plan_configure_parallel(plan, scratch_budget, extra_write_budget)` selects the shortest feasible maximum segment length from Section 6. Both limits are in bytes and can be changed at runtime while the plan is idle. Use `SIZE_MAX` for an unrestricted extra-write budget. For an amplification cap `A`, use `floor((A − 1) × moved_bytes)` as the extra-write budget.
- `ir_plan_get_parallel_stats(plan)` reports the moved bytes, longest real component, selected maximum segment length, and exact number of scratch bytes required. With `Q` scratch bytes and `V` moved bytes, logical write amplification is `1 + Q/V` for `V > 0`.
- `ir_plan_execute_parallel(plan, buffer, buffer_size, scratch, scratch_size, workers)` applies the selected plan using up to `workers` CPU threads, including the caller. Pass `NULL, 0` when the plan requires zero scratch. The scratch storage is owned by the caller and occupies a separate region from the payload. Release the plan with `ir_plan_destroy`.

At zero budget, open paths, closed cycles, and lanes in a cycle group can execute independently. With a positive budget, the executor saves all paid boundaries before starting any worker that writes payload. Each worker visits only its own segment and writes each of its destination bytes once. The input layout and selected configuration can be reused on other buffers.

For a plan built with `ir_plan_build_parallel`, choose zero staging and request four workers as follows.

```c
ir_status status = ir_plan_configure_parallel(plan, 0, 0);
if (status == IR_OK)
    status = ir_plan_execute_parallel(plan, buffer, buffer_size, NULL, 0, 4);
```

The planner chooses the segment length on the compressed DAG in `O(P log(1 + C))` time and `O(P)` temporary words, where `C` is the longest real component. For closed layouts the search uses the cycle groups directly. The executor generates work on demand from edge ranks and uses one traversal stack per worker. Builds with C11 threads use the toolchain’s thread-linking flags. For a C11 implementation without threads, the caller executes the same staged plan serially.

## Planning complexity

The default planner matches the word-RAM bounds in Sections 5.3 and 5.4 of the paper. For `R` input moves of maximum length `L`, the compression step creates `P = O(R² log(1 + L))` DAG nodes and cycle-group descriptors. Sorting the ranges with heapsort and completing the interval mapping take `O(R log(1 + R))` time. Batched contractions and the summaries used to find the longest open path take `O(P)` time and space.

The same bounds hold when the planner expands reverse waves. With `r` nonidentity moves, let `B = r × ceil(log₂(1 + r))` and let `Cₒ` be the longest open path reported by the compressed plan. The planner expands waves only if `Cₒ × B ≤ 32 × (B + P)`. Appendix A bounds each wave by `O(B)` time and `O(r)` copy descriptors. The budget therefore bounds total expansion time by `O(B + P)` and total descriptors by `O(r + P)`. Including both construction and optional expansion, planning takes `O(R log(1 + R) + P)` time and `O(R + P)` space. Set `CPPFLAGS=-DIR_REVERSE_WAVES=0` for a build with wave expansion disabled.

These bounds apply to `ir_plan_build`. The regression tests exercise it on two disjoint 9-byte shifts at increasing lengths without allocating payloads. The cases moving 18 KiB, 1.125 MiB, and 18 MiB each use 12 records.

## Benchmarks

**Full snapshot** is the [reference implementation](relocate_reference.c). It copies the entire input buffer, including gaps and untouched bytes, into a temporary snapshot. It then copies each required source range from the snapshot to its destination in the original buffer.

The benchmark allocates and initializes the temporary buffer **before timing**, reuses it for all eight runs, and frees it **after timing**. **Full snapshot (ms)** covers range validation and both sets of copies.

```sh
make bench
```

**Snapshot copy bytes** counts the logical bytes copied in one reference call. When work is required, it is the full buffer size for the snapshot plus the sum of the nonidentity move lengths for the destination copies. For example, `Capture-254` copies 16,244,148,736 bytes into the snapshot and 4,023,140,352 bytes to the destinations, for 20,267,289,088 bytes in total. An empty or identity-only relocation copies zero bytes.

The output reports buffer size, moved bytes, input move count, plan length in records, reverse-wave count, and timings. **Plan (µs)** times one call to `ir_plan_build`. **Execute (ms)** times `ir_plan_execute` using the resulting plan. Execute and Full snapshot are mean process CPU times over eight calls per implementation, with payload initialization outside the timed region. A rotation can occupy one plan record and still perform many copies when executed.

Measured on December 26, 2026, on Linux with an AMD Ryzen 9 7950X and GCC 15.2 at `-O2`.

| Layout | Bytes moved | Plan records | Waves | Plan (µs) | Execute (ms) | Full snapshot (ms) | Snapshot copy bytes |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Four-byte cycle (Section 2.1) | 4 | 1 | 0 | 2 | <0.001 | <0.001 | 8 |
| Five/two exchange (Section 4.4) | 7 | 1 | 0 | 1 | <0.001 | <0.001 | 14 |
| Two open paths (Figure 7) | 5 | 12 | 0 | 2 | <0.001 | <0.001 | 16 |
| Mixed open/closed (Appendix A) | 16 | 10 | 0 | 4 | <0.001 | <0.001 | 44 |
| Single shift | 67,108,864 | 1 | 0 | 1 | 2.20 | 18.48 | 134,217,729 |
| Two shifts | 67,108,864 | 12 | 0 | 4 | 2.31 | 13.63 | 134,217,730 |
| Reverse waves | 50,331,648 | 14 | 7 | 18 | 3.30 | 7.65 | 117,440,512 |
| Long open path | 25,165,824 | 10 | 0 | 5 | 0.763 | 2.26 | 50,397,184 |
| Equal swap | 33,554,432 | 4 | 0 | 3 | 1.12 | 3.37 | 67,108,864 |
| Skew swap | 16,777,217 | 1 | 0 | 2 | 0.262 | 1.02 | 33,554,434 |
| Coprime rotation | 4,194,303 | 1 | 0 | 1 | 0.140 | 0.152 | 8,388,606 |

### Paper layouts

`make bench-paper` uses Python 3 and downloads the [arXiv reproduction ZIP](https://arxiv.org/src/2612.41375v1/anc/interval_relocation_reproduction.zip). It loads the exact synthetic and captured interval lists and regenerates the Appendix B locality inputs from the published seeds. Captured inputs use separate address ranges for each pool as described in Section 7.6. Synthetic and locality units are interpreted as bytes.

```sh
make bench-paper
python3 bench_paper.py --execute-all
python3 bench_paper.py --execute 'Gaps 64' --execute 'Near-equal swap'
python3 bench_paper.py --archive /path/to/interval_relocation_reproduction.zip --execute-all
```

The default paper run builds plans without allocating a payload buffer. `--execute-all` times both implementations for every layout, and `--execute` times the named layouts. The captured layouts each use about 15.1 GiB for the mapped input buffer, plus another 15.1 GiB during full-snapshot execution. The benchmark processes one layout at a time.

The timings below come from a separate run on the same system. The record counts describe the plans stored by the C executor. Direct operations and reverse-wave schedules account for differences from the compressed DAG counts in the paper.

| Paper layout | Input moves | Bytes moved | Plan records | Waves | Plan (µs) | Execute (ms) | Full snapshot (ms) | Snapshot copy bytes |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Equal swap | 2 | 33,554,432 | 4 | 0 | 2 | 1.10 | 3.65 | 67,108,864 |
| Skew swap | 2 | 16,777,217 | 1 | 0 | 1 | 0.264 | 1.05 | 33,554,434 |
| Near-equal swap | 2 | 33,554,433 | 1 | 0 | 2 | 1.06 | 2.97 | 67,108,866 |
| Fibonacci swap | 2 | 24,157,817 | 72 | 0 | 14 | 326.61 | 2.17 | 48,315,634 |
| Three blocks | 3 | 30,758,254 | 30 | 0 | 5 | 240.98 | 2.68 | 61,516,508 |
| Random 16 | 16 | 9,208,482 | 714 | 0 | 43 | 88.49 | 0.367 | 18,416,964 |
| Random 64 | 64 | 31,741,994 | 3,160 | 0 | 88 | 490.03 | 2.91 | 63,483,988 |
| Random 256 | 256 | 136,365,657 | 13,074 | 0 | 298 | 5,174.35 | 18.57 | 272,731,314 |
| Random 1024 | 1,024 | 555,226,614 | 52,000 | 0 | 1,252 | 25,030.20 | 76.78 | 1,110,453,228 |
| Gaps 64 | 64 | 36,601,945 | 9,033 | 496 | 491 | 2.01 | 3.62 | 73,712,896 |
| Capture-254 | 254 | 4,023,140,352 | 3,132 | 74 | 567 | 312.71 | 1,275.73 | 20,267,289,088 |
| Capture-261 | 261 | 4,027,624,448 | 2,326 | 59 | 562 | 319.14 | 1,276.54 | 20,273,340,928 |
| Capture-109 | 109 | 4,072,341,504 | 1,823 | 142 | 323 | 317.88 | 1,228.05 | 20,315,149,552 |
| Locality equal swap | 2 | 65,536 | 4 | 0 | 4 | 0.002 | 0.002 | 131,072 |
| Locality coprime swap | 2 | 65,536 | 1 | 0 | 1 | 0.002 | 0.002 | 131,072 |
| Locality random 16 | 16 | 65,536 | 442 | 0 | 13 | 0.412 | 0.002 | 131,072 |
| Locality random 256 | 256 | 65,536 | 4,924 | 0 | 138 | 1.02 | 0.029 | 131,072 |
| Locality random 1024 | 1,024 | 65,536 | 15,168 | 0 | 447 | 1.02 | 0.464 | 131,072 |
| Locality random units | 65,536 | 65,536 | 131,072 | 0 | 21,816 | 1.29 | 4,343.98 | 131,072 |
| Appendix A long shift | 1 | 4,294,967,296 | 1 | 0 | 1 | 188.47 | 931.61 | 8,589,934,848 |

The serial in-place executor takes longer on layouts like Fibonacci swap and Random 1024, where narrow closed cycles lead to fine-grained copies. For Locality random units, pairwise validation of the 65,536 input moves dominates the full-snapshot time.

### Parallel execution with and without scratch

Both columns use the parallel executor with 16 requested workers on the same paper layouts. The zero-budget run passes `NULL, 0`. The second run has a 4,096-byte capacity and uses the staging amount selected by the planner. Execution times are means of three wall-clock measurements and include boundary staging, starting workers, and moving payload. The command reports budget selection time separately. The caller allocates the staging storage before execution is timed.

```sh
make bench_relocate
python3 bench_paper.py --workers 16 --scratch-bytes 4096 \
    --execute 'Fibonacci swap' --execute 'Gaps 64' --execute 'Random 16' \
    --execute 'Random 256' --execute 'Random 1024'
```

| Layout | Max. steps with 0 B | Execute with 0 B (ms) | Scratch used (B) | Max. steps with scratch | Execute with scratch (ms) |
| --- | ---: | ---: | ---: | ---: | ---: |
| Fibonacci swap | 24,157,817 | 379.23 | 4,096 | 5,898 | 47.66 |
| Gaps 64 | 496 | 389.11 | 3,105 | 371 | 447.52 |
| Random 16 | 5,631,865 | 81.17 | 4,096 | 2,250 | 18.19 |
| Random 256 | 65,985,113 | 2,588.86 | 4,096 | 33,326 | 433.51 |
| Random 1024 | 308,962,170 | 14,240.92 | 4,096 | 135,629 | 2,200.58 |

For Fibonacci swap, the selected plan has 4,096 independent segments and logical write amplification of `1.000170`. The serial reverse-wave schedule groups the open paths in Gaps 64 into bulk copies. The parallel component executor issues finer-grained copies on that layout, and staging makes it slower on this machine.
