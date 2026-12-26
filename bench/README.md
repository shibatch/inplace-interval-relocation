# Optional measurements

Run these commands at the repository root with Python 3 and GCC. Each builds a temporary executable, generates its inputs and checks the output. The library itself needs neither Python nor these benchmark files.

## Update both reports on Linux

From the repository root, run the following commands. Replace 2 with an available logical CPU. Keep the system idle and use the same power settings throughout.

```sh
make test
taskset -c 2 python3 bench/report.py
```

The script runs all checks and measurements in sequence. It updates the marked sections of [README.md](../README.md) and [BENCHMARKS.md](../BENCHMARKS.md) only after validating all rounds. It prints the directory containing the raw logs under the system temporary directory. Keep these logs outside the repository. Inspect the diff before publishing. Use `python3 bench/report.py --from-dir PATH` to regenerate tables from a completed run.

## General interval comparison

```sh
python3 bench/run.py direct
python3 bench/run.py metadata
```

The first command compares two ways to apply **the same interval list**. Each method receives the original bytes, all requested moves and a 4 KiB payload scratch limit. Every destination must contain the original source bytes and every other byte must keep its initial value. Both validate the list, omit identities and combine adjacent translations. Neither receives a rotation length or a hint about the layout. The [input generator](synthetic_generator.py) produces the ten [layouts](#layouts) in the main comparison.

### Direct

[Direct](direct.cpp) implements backward path traversal and the classical cycle method with a visited bitmap. The [introduction of Dudek, Gawrychowski and Pokorski](https://arxiv.org/pdf/2101.03978#page=1) describes the standard technique of following cycles and marking processed elements. We use one visited bit per buffer byte. The interval index, open-path handling and batching below are part of our implementation.

1. Sort the intervals by destination. Index every 4 KiB page so a destination can be traced back to its source without building a per-byte address table.
2. Start with destinations whose old bytes are never read. Copy backward until reaching a source outside the destination set. Mark each written position in the bitmap.
3. Each remaining unvisited destination is on a cycle. Save its byte, move the predecessors into place and restore the saved byte at the end.
4. During either traversal, track the shortest distance to the end of any range along that route. Adjacent bytes within that distance follow the same route. Process the rest of the batch with bulk copies, up to 4,096 bytes including the first byte.

For a cycle batch of width `w`, `Direct::walk` saves the first byte in a local variable while it determines the batch width. If `w > 1`, it saves the other `w - 1` bytes in the supplied scratch buffer, moves the intervening ranges with `memmove` and restores the saved range. An open path can be copied backward without a save. Finding the next address, marking visits and moving data are interleaved. The Direct object is consumed by one execution.

### Fast

[Plan::fast()](../relocation.hpp) is the same call used in the [quick start](../README.md#quick-start). The planner groups neighboring copies and reuses a 4 KiB buffer. For layouts where source and destination sets differ, it tries to fill safe destinations in successive rounds. The benchmark uses the same settings for every layout.

### How the two methods use scratch

The timing harness passes the same 4,096-byte allocation to both methods. Equal swap exchanges two 16 MiB ranges in 4,096 pairs of 4 KiB tiles. In each pair Direct saves one byte locally and 4,095 bytes in scratch. Fast saves all 4,096 bytes in scratch. Both can move the tiles in bulk.

On other layouts, Direct can extend a batch only while the adjacent bytes follow the same route at every step. A single narrow range can limit the whole batch. Fast can end a stage early, store pending values in the data buffer and finish the relocation in later stages. The same scratch limit therefore allows different transfer widths and different amounts of data written.

### Layouts

B means bytes. One KiB is 1,024 bytes, one MiB is 1,024 KiB and one GiB is 1,024 MiB. In an adjacent exchange, the original blocks A and B trade places without changing the byte order inside either block. Set `m = 16,777,216` bytes.

| Name | Input |
| --- | --- |
| Equal swap, Skew swap, Near-equal swap | Adjacent exchanges with lengths `(m, m)`, `(m, 1)` and `(m + 1, m)`, respectively. |
| Fibonacci swap | Exchange 9,227,465 and 14,930,352 bytes, two consecutive Fibonacci numbers. |
| Coprime rotation | Exchange 2,097,152 and 2,097,151 bytes. Their greatest common divisor is one, so the permutation has a single cycle. |
| Three blocks | Rearrange ABC into CAB using three input records. The first two become one translation. |
| Random 16, 64, 256 or 1024 | Shuffle that many adjacent blocks, each between 32 KiB and 1 MiB. The number counts blocks. |
| Gaps 64 | Shuffle 64 blocks with independently chosen gaps before the source and destination blocks. |

The direct comparison uses all the layouts above except Coprime rotation, which appears in the separate research experiments.

### Timing and validation

Allow at least 2 GiB of free memory. The largest case can take several minutes. The commands print a Markdown table to standard output when the run finishes. To capture raw results separately and pin execution to an available logical CPU on Linux, use for example

```sh
taskset -c 2 python3 bench/run.py direct > timings.md 2> trials.txt
taskset -c 2 python3 bench/run.py metadata > memory.md 2> allocations.txt
```

Each direct run uses C++17 at `-O3`, the standard library for bulk transfers and inline assignments for the first byte of a Direct traversal. The clock includes construction and execution for both methods. Preparing the original bytes, allocating the common buffers, checking results and destroying objects are outside the timed region. Each round restores the same input, alternates which method goes first and checks the entire array against an independent result built from the original bytes. The reference array is inaccessible to both methods.

Each raw timing row gives the layout, round number, method, construction time, execution time and total elapsed time in milliseconds. For each layout, both methods run once to warm up (round 0). In rounds 1 through 10, Fast goes first in odd rounds and Direct goes first in even rounds. Each method starts with the original data and builds its own index or plan from scratch on every trial.

For each round, divide the Direct total by the Fast total to obtain the speedup. The table summarizes the ten Direct times, ten Fast times and ten paired speedups separately. Each cell shows the median (the mean of the fifth and sixth sorted values) followed by the minimum and maximum. The median speedup can therefore differ from the ratio of the two median times. **Fast wins** counts rounds in which Fast took less time. All ten measurements per method are included. The ranges describe variation on one fixed input per layout, with no change of random seed.

### Metadata

The metadata command uses a [separate allocation counter](allocation.hpp) so instrumentation stays outside timing runs. It reports live heap bytes requested via scalar C++ `operator new` during construction. Peak is the maximum above the initial baseline. Retained is the amount still live when construction returns. Raw rows contain layout, Direct peak, Direct retained, Fast peak and Fast retained in bytes. These counts exclude the shared input list, payload, external scratch, stack, allocator overhead and execution-time workspace. No metadata limit is imposed.

## Other suites

These experiments reproduce individual steps of the paper. Cycle resolves all dependencies before execution. Snapshot stops when the remaining path starts fit in scratch. Reuse processes successive slices in the same scratch buffer. The rotation reference exchanges two adjacent blocks. The full-buffer reference saves a copy of the entire input. The Equal trace records each source, destination and length on Equal swap.

| Command after `python3 bench/run.py` | Purpose |
| --- | --- |
| `audit` | Count writes and transfers and compare the three ordered Equal swap traces |
| `pairs` | Equal and Fibonacci swaps over 42 rounds with rotated order |
| `policies` | Cycle, Snapshot and Reuse on five layouts |
| `comparison` | Compare with the specialized rotation and full-buffer references |
| `extended` | Near-equal swap, Three blocks, Random 64 and Random 256 |

Use `--shared` with pairs, policies, comparison or extended to route transfers through the same overlap-safe byte loop. The default uses standard library copies. The comparison suite includes Random 1024. The policies, comparison and extended suites each use 12 measured rounds after one warm-up. This balances execution positions for groups of two, three and four methods. The structural tables in BENCHMARKS.md come from the paper evaluation kit.
