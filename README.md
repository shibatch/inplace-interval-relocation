# In-place interval relocation in C

Relocate overlapping byte ranges within a single buffer using a reusable plan. This C11 sample implements the compressed interval-exchange planner and reverse-wave bulk copying from Naoki Shibata’s [*Compressed Planning for In-Place Interval Relocation: Unit Write Amplification and Bounded-Scratch Parallelism* (arXiv:2612.41375)](https://arxiv.org/abs/2612.41375).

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
cc -std=c11 -O2 example.c relocate.c -o example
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

Applies the same move records in place using a full-buffer snapshot. Keep the move array outside the payload buffer. An error leaves the buffer unchanged.

The functions that return `ir_status` report `IR_OK` on success, `IR_INVALID` for invalid arguments or ranges, and `IR_NOMEM` when an allocation fails.

## Copy strategy

A single nonidentity move uses one `memmove`. An adjacent block rotation has a fast path when the smaller block or the difference in block lengths fits in a machine word. The executor combines overlap-safe moves with up to two local scalar values.

The reverse-wave planner from Appendix A starts with destination ranges outside the source ranges and traces each wave back through the original moves. It merges adjacent copies within a wave and executes the waves in order with `memmove`. The wave count follows the length of the open paths. When the terminal ranges total at most one word, the compressed DAG from Section 4 handles the open paths because each wave could copy at most that many bytes.

The DAG executor walks dependencies in reverse order, skips virtual edges, and holds one word in a local scalar to close a cycle. Each nonidentity destination receives one logical write, and the executor needs no payload staging buffer.

This sample provides a serial CPU executor. The paper’s scratch-budget selection and parallel scheduling are described in Section 6.

## Benchmarks

**Full snapshot** is the [reference implementation](relocate_reference.c). It allocates a temporary buffer the size of the entire input buffer, including gaps and untouched bytes, and copies the input into it. It then reads each source range from the snapshot and copies it to its destination in the original buffer. The reported time includes range validation, allocation, copying into and out of the snapshot, and freeing the temporary buffer.

```sh
make bench
```

The output reports buffer size, moved bytes, input move count, plan length in records, reverse-wave count, and timings. It reports plan construction separately from execution. Execution reuses the same plan across eight runs. A rotation can occupy one plan record and still perform many copies when executed.

Example results on Linux with GCC 15.2 at `-O2`.

| Layout | Bytes moved | Plan records | Waves | Execute (ms) | Full snapshot (ms) |
| --- | ---: | ---: | ---: | ---: | ---: |
| Four-byte cycle (Section 2.1) | 4 | 1 | 0 | <0.001 | <0.001 |
| Five/two exchange (Section 4.4) | 7 | 1 | 0 | <0.001 | <0.001 |
| Two open paths (Figure 7) | 5 | 12 | 0 | <0.001 | <0.001 |
| Mixed open/closed (Appendix A) | 16 | 10 | 0 | <0.001 | <0.001 |
| Single shift | 67,108,864 | 1 | 0 | 2.33 | 45.52 |
| Two shifts | 67,108,864 | 12 | 0 | 2.39 | 40.88 |
| Reverse waves | 50,331,648 | 14 | 7 | 2.60 | 36.06 |
| Long reverse waves | 25,165,824 | 384 | 384 | 0.63 | 4.53 |
| Equal swap | 33,554,432 | 4 | 0 | 1.06 | 17.46 |
| Skew swap | 16,777,217 | 1 | 0 | 0.28 | 1.39 |
| Coprime rotation | 4,194,303 | 1 | 0 | 0.14 | 0.16 |
| Gaps 64 | 36,601,945 | 9,033 | 496 | 2.20 | 19.87 |
| Near-equal swap | 33,554,433 | 1 | 0 | 1.09 | 17.54 |

### Paper layouts

`make bench-paper` uses Python 3 and downloads the [arXiv reproduction ZIP](https://arxiv.org/src/2612.41375v1/anc/interval_relocation_reproduction.zip). It loads the exact synthetic and captured interval lists and regenerates the Appendix B locality inputs from the published seeds. Captured inputs use separate address ranges for each pool as described in Section 7.6. Synthetic and locality units are interpreted as bytes.

```sh
make bench-paper
python3 bench_paper.py --execute 'Gaps 64' --execute 'Near-equal swap'
python3 bench_paper.py --archive /path/to/interval_relocation_reproduction.zip
```

The default paper run builds plans without allocating a payload buffer. Use `--execute` to time a named layout with both implementations. A captured layout uses a buffer large enough to span its mapped pools, and the snapshot needs another buffer of the same size.

These counts describe the C executor’s stored plan. Direct operations and reverse-wave schedules account for differences from the compressed DAG counts in the paper.

| Paper layout | Input moves | Bytes moved | Plan records | Waves |
| --- | ---: | ---: | ---: | ---: |
| Equal swap | 2 | 33,554,432 | 4 | 0 |
| Skew swap | 2 | 16,777,217 | 1 | 0 |
| Near-equal swap | 2 | 33,554,433 | 1 | 0 |
| Fibonacci swap | 2 | 24,157,817 | 72 | 0 |
| Three blocks | 3 | 30,758,254 | 30 | 0 |
| Random 16 | 16 | 9,208,482 | 714 | 0 |
| Random 64 | 64 | 31,741,994 | 3,160 | 0 |
| Random 256 | 256 | 136,365,657 | 13,074 | 0 |
| Random 1024 | 1,024 | 555,226,614 | 52,000 | 0 |
| Gaps 64 | 64 | 36,601,945 | 9,033 | 496 |
| Capture-254 | 254 | 4,023,140,352 | 3,132 | 74 |
| Capture-261 | 261 | 4,027,624,448 | 2,326 | 59 |
| Capture-109 | 109 | 4,072,341,504 | 1,823 | 142 |
| Locality equal swap | 2 | 65,536 | 4 | 0 |
| Locality coprime swap | 2 | 65,536 | 1 | 0 |
| Locality random 16 | 16 | 65,536 | 442 | 0 |
| Locality random 256 | 256 | 65,536 | 4,924 | 0 |
| Locality random 1024 | 1,024 | 65,536 | 15,168 | 0 |
| Locality random units | 65,536 | 65,536 | 131,072 | 0 |
| Appendix A long shift | 1 | 4,294,967,296 | 1 | 0 |
