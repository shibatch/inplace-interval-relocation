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

The [public API](relocate.h) separates planning from execution.

- `ir_plan_build` validates the move list and builds a plan from the buffer size and layout. The plan owns its metadata and can outlive the move array.
- `ir_plan_execute` applies the plan in place. You can reuse the plan on any buffer with the same input layout and at least the size declared during planning.
- `ir_plan_destroy` releases the plan.

Each move is `{src, dst, length}` in bytes, with a positive length. Source ranges must be pairwise disjoint, as must destination ranges. A source can overlap a destination. Gaps, identity moves, and empty move lists are supported.

## Copy strategy

A single nonidentity move uses one `memmove`. For multiple moves, the reverse-wave planner from Appendix A starts with destination ranges outside the source ranges and traces each wave back through the original moves. It merges adjacent copies within a wave and executes the waves in order with `memmove`.

The planner accepts up to 256 waves. If open paths exceed that limit, it uses the compressed DAG from Section 4 for the open paths. Closed cycles also use the DAG. The executor walks dependencies in reverse order, skips virtual edges, and holds one word in a local scalar to close a cycle. Each nonidentity destination receives one logical write, and the executor needs no payload staging buffer.

This sample provides a serial CPU executor. The paper’s scratch-budget selection and parallel scheduling are described in Section 6.

## Reference implementation and benchmarks

[`ir_reference_execute`](relocate_reference.c) takes the move list and buffer directly. It validates the ranges, snapshots the whole buffer, and copies each source from the snapshot to its destination.

```sh
make bench
make bench-dag
```

`make bench` runs the main implementation and the reference on the same layouts. `make bench-dag` repeats the comparison with reverse-wave planning disabled. The programs report plan construction time separately from execution time. The reference time includes validation and snapshot allocation.

Example results from one local Linux run with GCC 15.2 at `-O2`, averaged over eight executions per layout.

| Layout | Main implementation | DAG only | Full snapshot |
| --- | ---: | ---: | ---: |
| Short open paths, 48 MiB moved | 2.6 ms | 414 ms | 36.2 ms |
| Coprime block rotation, about 4 MiB moved | 23.4 ms | 23.5 ms | 0.53 ms |

Contiguous copies can make open paths fast. A narrow closed cycle can require many small copies.
