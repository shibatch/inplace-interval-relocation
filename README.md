# In-place interval relocation in C++17

Move several byte ranges in one buffer, even when a destination overlaps another source. Each move reads the original bytes. Positions outside the destinations keep their values. Build the plan once and reuse it on buffers with the same layout.

[Quick start](#quick-start) · [Integration](#use-in-your-project) · [API](#api) · [Errors](#errors) · [Plan statistics](#plan-statistics) · [Methods](#what-the-methods-do) · [Benchmarks](#single-thread-benchmarks)

## Quick start

```sh
make
./example
```

The default build needs a C++17 compiler and GNU Make. The [example](example.cpp) first prints `CDCAB`, then checks a larger swap. Here is the first operation on its own.

```cpp
#include "relocation.hpp"
#include <iostream>
#include <string>

int main() {
    std::string data = "ABCDE";
    const relocation::Plan plan(data.size(), {{0, 3, 2}, {2, 0, 2}});
    plan.execute(data.data(), data.size());
    std::cout << data << '\n';
}
```

Each move is `{source, destination, length}` in bytes. The original `AB` goes to offsets 3–4 and the original `CD` goes to 0–1. Offset 2 keeps its original `C`. Calling `memmove` in the order given would overwrite the original `D` before the second move reads it.

## Use in your project

Copy the four `.hpp` files and the six implementation files listed below. Include [relocation.hpp](relocation.hpp) in your code. The other headers are internal. For example, save the snippet above as `main.cpp` and compile it alongside the implementation.

```sh
c++ -std=c++17 -O2 main.cpp planner.cpp mapping.cpp plan.cpp compiler.cpp blocking.cpp execute.cpp -o myapp
./myapp
```

The serial implementation uses only the C++ standard library. You can omit the example, tests, benchmarks, scripts and Makefile. To use OpenMP with GCC, add `-fopenmp` when compiling **all** translation units and linking.

Use byte buffers or data safe to copy as bytes. The executor does not invoke C++ move constructors, adjust pointers or manage object lifetimes.

## API

Include [relocation.hpp](relocation.hpp). All public types are in `namespace relocation`. All offsets, lengths and capacities are in **bytes**. To use the API, describe the moves, build one plan, then call `execute` on each buffer with that layout.

### Move

```cpp
Move(size_t from, size_t to, size_t length);
```

`Move{from, to, length}` copies the original bytes in `[from, from + length)` to `[to, to + length)`. The order of requests does not affect the required result. Every byte outside the destination ranges keeps its value.

- Length must be positive and both ranges must fit the declared buffer. Adjacent ranges, gaps and an empty list are valid.
- Sources must be pairwise disjoint. Destinations must also be pairwise disjoint. A source may overlap any destination, including its own. For example, `{{0, 1, 3}}` shifts three bytes right. `{{0, 2, 1}, {0, 3, 1}}` is invalid because it reads the same source twice.
- `source()`, `destination()` and `length()` return the constructor arguments. `identity()` is true when `from == to`. The plan validates identity moves along with all others before omitting them.

### Plan

```cpp
Plan(size_t bytes, const std::vector<Move>& moves,
     size_t scratch = 0, std::vector<size_t> thresholds = {},
     size_t unit = 1, Policy policy = Policy::FirstReturn,
     bool blocking = true);
```

The managed buffer holds the data to rearrange (the payload). Scratch is a separate writable buffer for temporary copies. A worker is one thread executing the plan. Its private temporary is a machine word used to hold a value. Its slot is the part of external scratch assigned to it. Construction validates the layout and compiles the copy order without accessing the data. The plan owns the compiled program. The move and threshold lists can go out of scope immediately. The plan releases its storage automatically on destruction.

| Argument | Meaning |
| --- | --- |
| `bytes` | Size of the managed buffer, including gaps. Execution requires at least this many bytes. |
| `moves` | Simultaneous copies as defined above. A changed layout requires a new plan. |
| `scratch` | Maximum external scratch **per worker**. The planner rounds it down to a multiple of `unit`. No scratch pointer is needed during planning. |
| `thresholds` | A stage plans part of the relocation and passes unfinished moves to the next stage. Each threshold tells the planner when to stop simplifying the current stage, measured in bytes still active. Values must be aligned to `unit`, strictly decreasing and greater than the rounded budget. A zero effective budget ignores the list. |
| `unit` | Positive granularity. Every offset and length must be a multiple of it. For example, with `unit = 4`, an offset of 12 still means byte 12. |
| `policy` | `Policy::FirstReturn` shortens intervals and records how data travels through removed positions. When the sets of source and destination positions differ (a partial layout), `Policy::PreferWaves` also tries reverse waves. Each wave copies into destinations whose old values are no longer needed, making more destinations safe for the next round. It keeps the original plan unless the bounded search covers every move. |
| `blocking` | Allow the compiler to combine compatible narrow copies in a repeated body using the scratch budget. Set to `false` to disable this optimization. |

The following names describe argument choices for the same constructor. A path follows successive moves from source to destination. Its start is the first source on the path. A cycle is a path that comes back to its starting point. Choose one of these configurations for a buffer of `n` bytes and a move list named `moves`.

| Goal | Constructor | Behavior |
| --- | --- | --- |
| No external scratch | `Plan(n, moves)` | **Cycle** uses a private temporary to follow each cycle backward. An open path can simply be copied backward. |
| Write each moved destination once | `Plan(n, moves, 4096)` | **Snapshot** saves the starts of the remaining paths together in up to 4 KiB. |
| Reduce small transfers when extra writes are acceptable | `Plan(n, moves, 4096, {4194304, 262144, 32768})` | **Reuse** processes a piece of a path in a 4 KiB slot, then frees that slot for the next piece. Later stages finish pending moves. |

Reuse applies when sources and destinations cover the same set of bytes. Otherwise the layout is partial and the planner skips the intermediate stages. The default constructor arguments are enough for the partial layout in the quick start.

### Plan::execute

```cpp
void execute(void* data, size_t bytes,
             void* scratch = nullptr, size_t available = 0) const;
```

Runs on the calling thread. Pass a writable buffer and its actual size. The result uses the contents at the start of **this call**. Replaying a plan on the same buffer applies the moves again. The plan retains neither pointer.

`peakScratch()` returns the required slot size after compilation. Pass a separate writable region of at least that size and its capacity in `available`. Its initial contents do not matter. When the peak is zero, omit both scratch arguments. The caller must ensure that the buffers are valid and disjoint.

### Plan::executeParallel

```cpp
void executeParallel(void* data, size_t bytes, void* scratch,
                     size_t available, size_t slotBytes, int workers) const;
```

Available when compiled with OpenMP. The result is the same as for `execute`. Set `workers >= 1`, `slotBytes >= peakScratch()` and `available >= workers * slotBytes`. The executor divides one contiguous scratch buffer into private slots. With zero-sized slots, pass `nullptr, 0, 0` for the three scratch arguments. Only independent work runs concurrently. A single worker or a plan without independent groups uses serial execution.

### Example with caller-owned scratch

This complete example exchanges two adjacent 16 KiB ranges. The planner may use up to 4 KiB per worker. The caller allocates exactly the amount reported by the plan. Compile with the command in [Use in your project](#use-in-your-project), adding `-fopenmp` for the parallel version.

```cpp
#include "relocation.hpp"
#include <cstddef>
#include <string>
#include <vector>

int main() {
    constexpr std::size_t half = 16 * 1024;
    const std::string a(half, 'A'), b(half, 'B');
    std::string data = a + b;
    const relocation::Plan plan(data.size(), {{0, half, half}, {half, 0, half}}, 4096);
    const auto slot = plan.peakScratch();
#ifdef _OPENMP
    constexpr int workers = 4;
    std::vector<unsigned char> scratch(workers * slot);
    plan.executeParallel(data.data(), data.size(), scratch.data(),
                         scratch.size(), slot, workers);
#else
    std::vector<unsigned char> scratch(slot);
    plan.execute(data.data(), data.size(), scratch.data(), scratch.size());
#endif
    return data == b + a ? 0 : 1;
}
```

### Errors

Both execution methods return `void`. A successful call has completed all moves. Argument checks below run before the first write. The API cannot verify actual allocation sizes or detect overlapping scratch and data buffers.

| Exception | Cause |
| --- | --- |
| `std::invalid_argument` during construction | Invalid bounds, overlapping ranges within either family, invalid unit, misalignment or invalid thresholds. |
| `std::invalid_argument` during execution | Missing required pointer, short data buffer, insufficient scratch, invalid slot size or nonpositive worker count. The payload is unchanged. |
| `std::overflow_error` | A checked schedule counter exceeds the range of `size_t` during planning. |
| `std::bad_alloc` | Allocation of plan metadata or execution workspace failed. A zero scratch budget still allows internal allocations. |

### Plan statistics

All queries below are available immediately after construction. They describe one execution without reading or modifying any payload. Counts and byte sizes return `size_t`. Write amplification (WA) measures bytes written per byte moved. Both ratios return `double` and yield NaN when `movedBytes() == 0`.

| Method | Result |
| --- | --- |
| `movedBytes()` | Sum of nonidentity lengths. This is the denominator for both WA ratios. |
| `peakScratch()` | Required external bytes per worker, excluding metadata, interpreter stack and private word. |
| `finalSnapshot()` | Bytes saved together at the start of the final stage after its reduction. |
| `managedWrites()`, `scratchWrites()` | Cumulative bytes written to the payload and to external scratch, respectively. Slot reuse can make scratch writes much larger than peak storage. |
| `managedWA()`, `inclusiveWA()` | Managed writes alone, or managed plus external scratch writes, divided by moved bytes. Both exclude private-word saves. |
| `transfers()`, `copyBytes()` | Number of dynamic copies and sum of their widths, including saves to private temporaries. |
| `managedCalls()`, `scratchSaves()`, `privateSaves()` | Dynamic copies by destination. Their sum equals `transfers()`. |
| `records()`, `stages()`, `waves()` | Planning records across stages, reductions performed and rounds of reverse copying used. |
| `cycleGroups()`, `activePaths()`, `managedRanges()` | Groups of cycles with the same sequence of moves, paths left open at the final stopping threshold and managed ranges before adjacent copies are combined. |

<details>
<summary>Inspecting the compiled program</summary>

`instructions()` and `entries()` return const references to the plan's vectors of `Instruction` and `size_t`. Keep the plan alive while using them. Each entry is a root index into the instruction vector. Children precede parents. A shared child may execute many times, so `instructions().size()` measures storage and `transfers()` measures dynamic calls.

| `op()` | Operands |
| --- | --- |
| `Op::Copy` | Read from `from()` at `source()` and write to `to()` at `destination()`. Spaces are `Space::Data`, `Space::Scratch` and `Space::Word`. A zero `width()` inherits the enclosing width. |
| `Op::Sequence` | Execute child `first()` followed by `second()`. |
| `Op::Repeat` | Invoke `first()` for each index from zero through `count() - 1`. Add `offset(i)` to the current data base only. A nonzero `width()` binds the child width. |

</details>

## Execution and planning costs

The planner joins shorter paths (concatenation) or repeats a path at successive offsets (repetition). Each planning record stores one such description or identifies a group of cycles. A loop calls its body with a shifted data pointer and the same scratch pointer. An instruction stored once may execute millions of times. For R intervals of maximum length L in units, the basic plan has P = O(R² log(1 + L)) records and takes O(R log(1 + R) + P) time to construct. Reuse can invoke the planner at several stages.

Logical bytes written do not measure cache misses or DRAM traffic.

## Source guide and tests

| File | Purpose |
| --- | --- |
| [example.cpp](example.cpp) | Partial relocation and a swap with a short final slice |
| [mapping.cpp](mapping.cpp) | Validate ranges and complete partial mappings |
| [planner.cpp](planner.cpp) | PlanRelocation, including merging and accelerated contraction |
| [plan.cpp](plan.cpp) | Select stages, carry residual moves and compute counters |
| [compiler.cpp](compiler.cpp) and [blocking.cpp](blocking.cpp) | Compile paths into copies and loops and widen eligible transfers |
| [execute.cpp](execute.cpp) | Serial replay and optional parallel replay |

```sh
make test
make example_omp && ./example_omp
make test-omp
```

Only the last two commands require OpenMP. The tests compare the result with simultaneous copies from the original input on 20,000 randomized layouts and targeted cases.

This research sample accompanies Naoki Shibata’s *Compressed Planning for In-Place Interval Relocation: Unit Write Amplification and Bounded-Scratch Parallelism*. The [original preprint](https://arxiv.org/abs/2612.41375) predates this C++17 version.

[Single-thread benchmarks](#single-thread-benchmarks) · [OpenMP benchmarks](#openmp-benchmarks) · [Detailed benchmark data](#detailed-benchmark-data) · [Optional measurement scripts](bench/README.md)

## Single-thread benchmarks

### What the methods do

The **managed buffer** is the array being rearranged. **Scratch** is separate temporary storage supplied by the caller. A **path** follows data from one position to the next. For example, if A must go to B and B to C, copying B to C first protects the original B. The start is the first source on a path. A path that returns to its start is a **cycle**. A slice groups adjacent bytes that follow the same sequence of moves. The pending value is the original content of the last source on that path, still owed to its final destination. A slot is one worker’s portion of scratch.

Cycle, Snapshot and Reuse are three ways to construct a `Plan`. Full, Rotate and Wave are reference routines in [benchmark.cpp](benchmark.cpp). Only the first three are available through the public API.

| Method | How it moves data | External scratch |
| --- | --- | --- |
| **Cycle** | Continue planning until every path closes. Save one value in a private temporary and copy backward around each cycle. An artificial edge used to close an open path is skipped, so that path needs no save. | None |
| **Snapshot** | Stop once the starts of all remaining paths fit together. Save those starts, then work backward along each path. Each moved destination is written once. | One bounded buffer |
| **Reuse** | On a layout that rearranges the same set of positions, stop earlier. Process a slice of one path, put its pending value back at the start and reuse the slot for the next slice. Later stages finish the pending moves. Some positions are written more than once. | Same per-worker limit as Snapshot |
| **Full** | Copy the entire original buffer to scratch. For each request, copy its source from that saved image to the requested destination. | As large as the original buffer |
| **Rotate** | Exchange two adjacent blocks by swapping equally sized portions in chunks. When the shorter side fits, save it, shift the other side and restore the saved bytes. | One bounded buffer |
| **Wave** | For a one-byte left rotation (Left), save the first byte, shift each following byte one position left in a separate call and restore the first byte at the end. | One byte |

**Snapshot and Full save different data.** On Random 1024, a shuffle of 1,024 blocks, Snapshot saves 4,090 bytes covering the starts of 833 remaining paths. Full saves 555,226,614 bytes. Both write each destination once. Reuse uses a 4,096-byte slot repeatedly and writes 4,474,562 extra bytes to the managed buffer. Snapshot and Reuse may also use free scratch for wider copies, even if no path starts remain to be saved.

### What the layouts mean

B means bytes. One KiB is 1,024 bytes, one MiB is 1,024 KiB and one GiB is 1,024 MiB. In an adjacent exchange, the original blocks A and B trade places without changing the byte order inside either block. Set `m = 16,777,216` bytes.

| Name | Input |
| --- | --- |
| Equal swap, Skew swap, Near-equal swap | Adjacent exchanges with lengths `(m, m)`, `(m, 1)` and `(m + 1, m)`, respectively. |
| Fibonacci swap | Exchange 9,227,465 and 14,930,352 bytes, two consecutive Fibonacci numbers. |
| Coprime rotation | Exchange 2,097,152 and 2,097,151 bytes. Their greatest common divisor is one, so the permutation has a single cycle. |
| Left | Move the first byte of a 4 MiB buffer to the end and shift the rest left by one byte. |
| Three blocks | Rearrange ABC into CAB using three move records. |
| Random 16, 64, 256 or 1024 | Shuffle that many adjacent blocks, each between 32 KiB and 1 MiB. The number counts blocks. |
| Gaps 64 | Shuffle 64 blocks with independently chosen gaps before the source and destination blocks. |
| Capture-254, Capture-261, Capture-109 | Recorded moves between memory pools in the Vulformer inference engine. The suffix counts input moves. Only planning statistics are reported for these captures. |

### Reading the results

A **transfer** is one contiguous copy, including a save or restore. Write amplification (WA) measures logical bytes written per byte moved. **Managed WA** divides bytes written to the managed buffer by bytes requested to move, excluding identity requests. **Inclusive WA** adds scratch writes to the numerator. Private temporary saves count as transfers and are excluded from both write ratios. Plain **WA** in the tables means inclusive WA. A value of 1 means one logical byte written per byte moved.

The **Suite** column identifies separate measurement runs. **Policy** compares the three plan settings. **Comparison** runs a separate set of trials including specialized routines and Full. **Extra** extends the comparison to four more layouts. Repeated rows belong to independent runs. Snapshot, Reuse and Rotate have a 4 KiB limit per worker except on Left, where it is one byte. Reuse uses intermediate stopping thresholds of 4 MiB, 256 KiB and 32 KiB unless a table varies them.

**Standard** uses system copy routines. **Shared** uses the same overlap-safe byte loop for every method. **Build** measures plan construction. **Execute** measures applying a plan or running a reference routine. **Total** includes both phases. A dash in Build means the method has no planning step. Times are medians in milliseconds (ms), calculated separately for each column. **Q1–Q3** spans the 25th to 75th percentiles, the middle half of the measured times.


The test environment was a virtualized x86-64 Linux host reporting AMD EPYC 9V74, GCC 14.2 and glibc 2.41. Serial runs used logical CPU 2, `-O3 -fno-builtin-memmove`, 64-byte aligned buffers and a monotonic clock. Every trial starts from deterministic data. We checked all bytes after each call. Initialization, checking and destruction are outside timing. Fresh plans are built before execution. Build, execution and total times are summarized independently.

Quartiles use linear interpolation with the minimum and maximum at the endpoints. One warm-up per method precedes five trials unless otherwise indicated. The order rotates each round.

### Execution time and write amplification

Each cell gives **execution ms / inclusive WA**. These trials use Standard copies. A dash marks an unmeasured combination. On Random 1024, Reuse reduces the number of transfers from 202,277,531 for Snapshot to 392,537.

| Suite | Layout | Cycle | Snapshot | Reuse | Full |
| --- | ---: | ---: | ---: | ---: | ---: |
| Policy | Coprime rotation | 69.028 / 1.000000 | 0.229 / 1.500000 | 0.232 / 1.563477 | — |
| Policy | Skew swap | 0.942 / 1.000000 | 1.012 / 1.000244 | 0.952 / 1.000244 | — |
| Policy | Equal swap | 110.205 / 1.000000 | 6.820 / 1.500000 | 7.755 / 1.500000 | — |
| Policy | Fibonacci swap | 2,400.725 / 1.000000 | 9.082 / 1.000107 | 4.188 / 1.310537 | — |
| Policy | Random 16 | 613.252 / 1.000000 | 50.841 / 1.000421 | 1.866 / 1.705220 | — |
| Comparison | Coprime rotation | — | 0.220 / 1.500000 | 0.284 / 1.563477 | 0.638 / 2.000000 |
| Comparison | Equal swap | — | 6.399 / 1.500000 | 7.652 / 1.500000 | 9.143 / 2.000000 |
| Comparison | Fibonacci swap | — | 7.738 / 1.000107 | 5.939 / 1.310537 | 6.948 / 2.000000 |
| Comparison | Random 1024 | — | 34,426.925 / 1.000007 | 183.133 / 1.016125 | 131.975 / 2.000000 |
| Extra | Near-equal swap | — | 5.401 / 1.500000 | 5.395 / 1.625122 | 9.598 / 2.000000 |
| Extra | Three blocks | — | 738.502 / 1.000133 | 38.080 / 1.181952 | 7.843 / 2.000000 |
| Extra | Random 64 | — | 110.093 / 1.000129 | 7.605 / 1.236692 | 9.641 / 2.000000 |
| Extra | Random 256 | — | 1,797.511 / 1.000030 | 37.410 / 1.057198 | 48.990 / 2.000000 |

### Specialized rotation and logical writes

Managed B and Scratch B count cumulative bytes written to each region. On Fibonacci swap, Snapshot and Rotate issue nearly the same number of transfers. Snapshot writes about one third as much logical data in total. Rotate still ran faster on this CPU. In a separate untimed run we recorded each source, destination and length in execution order. The three Equal swap sequences (traces) were identical.

| Layout | Method | Transfers | Managed B | Scratch B | Managed WA | Inclusive WA |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Equal swap | Rotate | 12,288 | 33,554,432 | 16,777,216 | 1.0000000 | 1.5000000 |
| Equal swap | Snapshot | 12,288 | 33,554,432 | 16,777,216 | 1.0000000 | 1.5000000 |
| Equal swap | Reuse | 12,288 | 33,554,432 | 16,777,216 | 1.0000000 | 1.5000000 |
| Fibonacci swap | Rotate | 17,715 | 48,308,869 | 24,153,636 | 1.9997200 | 2.9995469 |
| Fibonacci swap | Snapshot | 17,713 | 24,157,817 | 2,584 | 1.0000000 | 1.0001070 |
| Fibonacci swap | Reuse | 7,774 | 27,907,470 | 3,752,237 | 1.1552149 | 1.3105368 |
| Coprime rotation | Rotate | 1,539 | 6,291,454 | 2,097,152 | 1.4999999 | 2.0000000 |
| Coprime rotation | Snapshot | 1,541 | 4,194,303 | 2,097,152 | 1.0000000 | 1.5000001 |
| Coprime rotation | Reuse | 1,552 | 4,456,448 | 2,101,248 | 1.0625003 | 1.5634769 |

### Same copy routine on both sides

Standard permits memcpy for disjoint baseline copies and uses memmove for planned copies. Shared routes every method through the same [overlap-safe byte loop](shared_copy.cpp). The compiler may vectorize it. Each group below uses 42 measured rounds with balanced positions. The three Equal traces match exactly. Their quartile ranges overlap, so the ordering in a short run is unreliable.

| Layout | Method | Standard | Q1–Q3 | Shared | Q1–Q3 |
| --- | ---: | ---: | ---: | ---: | ---: |
| Equal swap | Snapshot | 6.775 | 6.323–7.132 | 2.639 | 2.385–3.317 |
| Equal swap | Reuse | 7.014 | 6.300–8.386 | 2.446 | 2.205–2.914 |
| Equal swap | Rotate | 5.977 | 5.576–7.310 | 2.381 | 2.085–3.338 |
| Fibonacci swap | Snapshot | 6.872 | 5.821–7.746 | 9.170 | 7.481–10.619 |
| Fibonacci swap | Reuse | 4.322 | 3.974–5.035 | 3.453 | 2.853–4.288 |
| Fibonacci swap | Rotate | 3.406 | 3.073–4.012 | 3.111 | 2.737–3.557 |

## OpenMP benchmarks

One immutable Reuse plan per layout, standard copies and 4 KiB of separate scratch per worker. Workers execute independent top-level instruction blocks and outer loop iterations concurrently. Total KiB reports combined scratch reserved for all workers. Each team size occupied each position three times over 12 measured rounds after warm-up. The clock covers replay, including interpreter setup and synchronization. The baseline is the serial path of this OpenMP build. Speedup divides the one-worker median by the indicated team’s median.

| Layout | Workers | Total KiB | Execute | Q1–Q3 | Speedup |
| --- | ---: | ---: | ---: | ---: | ---: |
| Equal swap | 1 | 4 | 4.912 | 3.282–7.344 | 1.00× |
| Equal swap | 2 | 8 | 3.608 | 2.996–4.053 | 1.36× |
| Equal swap | 4 | 16 | 3.007 | 2.608–4.611 | 1.63× |
| Equal swap | 8 | 32 | 5.076 | 3.520–11.971 | 0.97× |
| Fibonacci swap | 1 | 4 | 6.752 | 5.339–9.924 | 1.00× |
| Fibonacci swap | 2 | 8 | 3.307 | 2.726–4.420 | 2.04× |
| Fibonacci swap | 4 | 16 | 5.411 | 3.995–6.004 | 1.25× |
| Fibonacci swap | 8 | 32 | 12.641 | 6.271–40.917 | 0.53× |
| Random 1024 | 1 | 4 | 205.010 | 177.336–235.685 | 1.00× |
| Random 1024 | 2 | 8 | 146.220 | 113.689–156.642 | 1.40× |
| Random 1024 | 4 | 16 | 116.936 | 99.846–152.432 | 1.75× |
| Random 1024 | 8 | 32 | 129.660 | 113.633–182.785 | 1.58× |

The lowest median occurred at four workers on Equal and Random 1024 and two on Fibonacci. Eight workers gave no further improvement. This virtual host exposed nine logical CPUs. The timing data alone cannot distinguish memory contention from scheduling or synchronization costs.

## Detailed benchmark data


<details>
<summary>Cycle, Snapshot and Reuse · five measured trials</summary>

| Layout | Method | Build | Execute | Q1–Q3 | Total |
| --- | ---: | ---: | ---: | ---: | ---: |
| Coprime rotation | Snapshot | 0.0166 | 0.229 | 0.193–0.256 | 0.246 |
| Coprime rotation | Reuse | 0.0215 | 0.232 | 0.217–0.232 | 0.253 |
| Coprime rotation | Cycle | 0.0133 | 69.028 | 68.911–69.119 | 69.041 |
| Skew swap | Snapshot | 0.0152 | 1.012 | 0.975–1.079 | 1.025 |
| Skew swap | Reuse | 0.0200 | 0.952 | 0.929–0.969 | 0.973 |
| Skew swap | Cycle | 0.0143 | 0.942 | 0.926–3.890 | 0.956 |
| Equal swap | Snapshot | 0.0143 | 6.820 | 6.396–7.825 | 6.834 |
| Equal swap | Reuse | 0.0134 | 7.755 | 5.815–7.807 | 7.768 |
| Equal swap | Cycle | 0.0128 | 110.205 | 101.844–119.005 | 110.218 |
| Fibonacci swap | Snapshot | 0.0238 | 9.082 | 8.214–10.426 | 9.111 |
| Fibonacci swap | Reuse | 0.0420 | 4.188 | 3.667–4.986 | 4.514 |
| Fibonacci swap | Cycle | 0.0708 | 2,400.725 | 2,341.319–2,472.898 | 2,400.796 |
| Random 16 | Snapshot | 0.0723 | 50.841 | 46.165–51.377 | 50.912 |
| Random 16 | Reuse | 0.1000 | 1.866 | 1.641–2.607 | 1.966 |
| Random 16 | Cycle | 0.0819 | 613.252 | 532.758–677.499 | 613.371 |

</details>


<details>
<summary>Standard copies and specialized baselines · five measured trials</summary>

| Layout | Method | Build | Execute | Q1–Q3 | Total |
| --- | ---: | ---: | ---: | ---: | ---: |
| Left | Rotate | — | 0.160 | 0.118–0.253 | 0.160 |
| Left | Snapshot | 0.0140 | 0.145 | 0.139–0.238 | 0.159 |
| Left | Wave | — | 14.342 | 14.309–16.564 | 14.342 |
| Coprime rotation | Snapshot | 0.0190 | 0.220 | 0.206–0.249 | 0.238 |
| Coprime rotation | Reuse | 0.0237 | 0.284 | 0.281–0.338 | 0.361 |
| Coprime rotation | Full | — | 0.638 | 0.610–1.429 | 0.638 |
| Coprime rotation | Rotate | — | 0.405 | 0.336–1.228 | 0.405 |
| Equal swap | Snapshot | 0.0142 | 6.399 | 5.893–6.420 | 6.412 |
| Equal swap | Reuse | 0.0159 | 7.652 | 7.645–7.731 | 7.744 |
| Equal swap | Full | — | 9.143 | 7.913–10.210 | 9.143 |
| Equal swap | Rotate | — | 5.331 | 5.134–6.417 | 5.331 |
| Fibonacci swap | Snapshot | 0.0246 | 7.738 | 7.485–8.592 | 7.761 |
| Fibonacci swap | Reuse | 0.0299 | 5.939 | 5.272–6.026 | 5.970 |
| Fibonacci swap | Full | — | 6.948 | 6.740–7.509 | 6.948 |
| Fibonacci swap | Rotate | — | 4.358 | 3.873–4.598 | 4.358 |
| Random 1024 | Reuse | 12.8382 | 183.133 | 161.908–184.827 | 190.714 |
| Random 1024 | Full | — | 131.975 | 123.382–138.953 | 131.975 |
| Random 1024 | Snapshot | 14.4772 | 34,426.925 | 34,294.076–35,257.392 | 34,443.484 |

</details>


<details>
<summary>Shared byte loop and specialized baselines · five measured trials</summary>

| Layout | Method | Build | Execute | Q1–Q3 | Total |
| --- | ---: | ---: | ---: | ---: | ---: |
| Left | Rotate | — | 0.126 | 0.118–0.140 | 0.126 |
| Left | Snapshot | 0.0150 | 0.223 | 0.136–0.234 | 0.237 |
| Left | Wave | — | 10.520 | 9.826–10.683 | 10.520 |
| Coprime rotation | Snapshot | 0.0196 | 0.146 | 0.143–0.172 | 0.191 |
| Coprime rotation | Reuse | 0.0209 | 0.156 | 0.155–0.157 | 0.178 |
| Coprime rotation | Full | — | 0.549 | 0.535–0.659 | 0.549 |
| Coprime rotation | Rotate | — | 0.187 | 0.184–0.216 | 0.187 |
| Equal swap | Snapshot | 0.0136 | 3.111 | 2.221–3.719 | 3.124 |
| Equal swap | Reuse | 0.0129 | 2.015 | 1.909–2.864 | 2.027 |
| Equal swap | Full | — | 8.318 | 7.798–9.791 | 8.318 |
| Equal swap | Rotate | — | 3.202 | 2.139–4.034 | 3.202 |
| Fibonacci swap | Snapshot | 0.0294 | 7.559 | 6.715–7.661 | 7.590 |
| Fibonacci swap | Reuse | 0.0318 | 2.971 | 2.684–4.378 | 3.002 |
| Fibonacci swap | Full | — | 5.559 | 4.378–5.791 | 5.559 |
| Fibonacci swap | Rotate | — | 2.869 | 2.513–3.444 | 2.869 |
| Random 1024 | Reuse | 10.6097 | 221.967 | 212.156–282.900 | 232.577 |
| Random 1024 | Full | — | 146.639 | 129.777–171.126 | 146.639 |
| Random 1024 | Snapshot | 14.7455 | 37,497.683 | 37,164.722–40,846.021 | 37,506.131 |

</details>


<details>
<summary>Additional paper layouts with standard copies · five measured trials</summary>

| Layout | Method | Build | Execute | Q1–Q3 | Total |
| --- | ---: | ---: | ---: | ---: | ---: |
| Near-equal swap | Reuse | 0.0232 | 5.395 | 4.614–5.637 | 5.418 |
| Near-equal swap | Full | — | 9.598 | 9.157–11.215 | 9.598 |
| Near-equal swap | Snapshot | 0.0193 | 5.401 | 4.611–6.220 | 5.661 |
| Three blocks | Reuse | 0.0323 | 38.080 | 37.903–41.185 | 38.109 |
| Three blocks | Full | — | 7.843 | 7.356–9.446 | 7.843 |
| Three blocks | Snapshot | 0.0230 | 738.502 | 737.871–793.533 | 738.526 |
| Random 64 | Reuse | 0.4438 | 7.605 | 6.512–9.597 | 8.157 |
| Random 64 | Full | — | 9.641 | 9.328–10.308 | 9.641 |
| Random 64 | Snapshot | 0.2594 | 110.093 | 103.444–116.116 | 110.332 |
| Random 256 | Reuse | 1.8508 | 37.410 | 33.619–43.294 | 39.260 |
| Random 256 | Full | — | 48.990 | 44.009–51.479 | 48.990 |
| Random 256 | Snapshot | 1.4480 | 1,797.511 | 1,729.827–1,874.912 | 1,799.128 |

</details>


<details>
<summary>Plan size and transfer counts for all 14 layouts</summary>

These precomputed counts from the paper evaluation kit use first-return planning. Gaps and the three captures are partial inputs. Their counts require no payload replay and have no corresponding timings here. The optional reverse-wave policy is disabled. Unit B is the number of bytes per transfer unit. Moved B excludes identity moves. Records, Instructions and Entries count planning records across stages, stored operations and references to top-level operations, respectively. The Transfers column counts the copies when all loops execute.

| Input | Policy | Unit B | Moved B | Records | Instructions | Entries | Transfers | WA |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Equal swap | Cycle | 1 | 33,554,432 | 4 | 7 | 1 | 6,291,456 | 1.0000000 |
| Equal swap | Snapshot | 1 | 33,554,432 | 4 | 7 | 1 | 12,288 | 1.5000000 |
| Equal swap | Reuse | 1 | 33,554,432 | 4 | 7 | 1 | 12,288 | 1.5000000 |
| Skew swap | Cycle | 1 | 16,777,217 | 6 | 8 | 1 | 4 | 1.0000000 |
| Skew swap | Snapshot | 1 | 16,777,217 | 6 | 8 | 5 | 6 | 1.0002441 |
| Skew swap | Reuse | 1 | 16,777,217 | 24 | 26 | 8 | 15 | 1.0002445 |
| Near-equal swap | Cycle | 1 | 33,554,433 | 8 | 11 | 1 | 33,554,434 | 1.0000000 |
| Near-equal swap | Snapshot | 1 | 33,554,433 | 8 | 18 | 6 | 12,295 | 1.5000000 |
| Near-equal swap | Reuse | 1 | 33,554,433 | 26 | 59 | 10 | 12,308 | 1.6251222 |
| Fibonacci swap | Cycle | 1 | 24,157,817 | 72 | 92 | 1 | 24,157,818 | 1.0000000 |
| Fibonacci swap | Snapshot | 1 | 24,157,817 | 42 | 72 | 6 | 17,713 | 1.0001070 |
| Fibonacci swap | Reuse | 1 | 24,157,817 | 54 | 150 | 18 | 7,774 | 1.3105368 |
| Three blocks | Cycle | 1 | 30,758,254 | 30 | 43 | 2 | 30,758,256 | 1.0000000 |
| Three blocks | Snapshot | 1 | 30,758,254 | 30 | 45 | 9 | 30,713,245 | 1.0001331 |
| Three blocks | Reuse | 1 | 30,758,254 | 56 | 101 | 16 | 2,800,339 | 1.1819516 |
| Random 16 | Cycle | 1 | 9,208,482 | 714 | 773 | 3 | 8,947,245 | 1.0000000 |
| Random 16 | Snapshot | 1 | 9,208,482 | 526 | 788 | 48 | 1,154,254 | 1.0004208 |
| Random 16 | Reuse | 1 | 9,208,482 | 622 | 1,092 | 121 | 8,381 | 1.7052197 |
| Random 64 | Cycle | 1 | 31,741,994 | 3,160 | 3,234 | 5 | 30,504,056 | 1.0000000 |
| Random 64 | Snapshot | 1 | 31,741,994 | 2,328 | 2,959 | 192 | 1,238,303 | 1.0001289 |
| Random 64 | Reuse | 1 | 31,741,994 | 2,712 | 4,301 | 457 | 13,275 | 1.2366917 |
| Random 256 | Cycle | 1 | 136,365,657 | 13,074 | 13,325 | 9 | 136,365,666 | 1.0000000 |
| Random 256 | Snapshot | 1 | 136,365,657 | 11,178 | 16,300 | 723 | 15,086,470 | 1.0000295 |
| Random 256 | Reuse | 1 | 136,365,657 | 12,708 | 19,568 | 1,644 | 65,939 | 1.0571977 |
| Random 1024 | Cycle | 1 | 555,226,614 | 52,000 | 52,242 | 7 | 554,869,536 | 1.0000000 |
| Random 1024 | Snapshot | 1 | 555,226,614 | 48,854 | 74,337 | 2,499 | 202,277,531 | 1.0000074 |
| Random 1024 | Reuse | 1 | 555,226,614 | 54,936 | 80,351 | 5,768 | 392,537 | 1.0161253 |
| Gaps 64 | Cycle | 1 | 36,601,945 | 8,414 | 8,298 | 10 | 36,601,945 | 1.0000000 |
| Gaps 64 | Snapshot | 1 | 36,601,945 | 6,916 | 10,058 | 531 | 4,184,656 | 1.0001119 |
| Capture-254 | Cycle | 4 | 4,023,140,352 | 17,636 | 17,493 | 12 | 1,005,785,088 | 1.0000000 |
| Capture-254 | Snapshot | 4 | 4,023,140,352 | 16,800 | 23,096 | 690 | 406,990,257 | 1.0000010 |
| Capture-261 | Cycle | 8 | 4,027,624,448 | 18,474 | 18,274 | 12 | 502,369,963 | 1.0000000 |
| Capture-261 | Snapshot | 8 | 4,027,624,448 | 18,038 | 20,415 | 565 | 273,309,428 | 1.0000010 |
| Capture-109 | Cycle | 16 | 4,072,341,504 | 10,704 | 10,388 | 8 | 254,521,344 | 1.0000000 |
| Capture-109 | Snapshot | 16 | 4,072,341,504 | 10,462 | 12,488 | 321 | 162,824,642 | 1.0000010 |
| Coprime rotation | Cycle | 1 | 4,194,303 | 8 | 11 | 1 | 4,194,304 | 1.0000000 |
| Coprime rotation | Snapshot | 1 | 4,194,303 | 8 | 23 | 6 | 1,541 | 1.5000001 |
| Coprime rotation | Reuse | 1 | 4,194,303 | 24 | 51 | 9 | 1,552 | 1.5634769 |

</details>

### Sequential reuse details

The Stages column counts planning passes including the final pass. Intermediate thresholds are 4 MiB, 256 KiB and 32 KiB. Peak is the largest live external slot. Cumulative scratch writes can exceed it many times. Extra managed bytes are writes above the initial moved volume.

| Layout | Stages | Peak B | Scratch writes B | Extra managed B | Transfers | WA |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Equal swap | 1 | 4,096 | 16,777,216 | 0 | 12,288 | 1.5000000 |
| Skew swap | 4 | 4,096 | 4,099 | 3 | 15 | 1.0002445 |
| Near-equal swap | 4 | 4,096 | 16,781,314 | 4,194,306 | 12,308 | 1.6251222 |
| Fibonacci swap | 4 | 4,096 | 3,752,237 | 3,749,653 | 7,774 | 1.3105368 |
| Three blocks | 4 | 4,096 | 2,800,305 | 2,796,210 | 2,800,339 | 1.1819516 |
| Random 16 | 4 | 4,096 | 3,248,939 | 3,245,064 | 8,381 | 1.7052197 |
| Random 64 | 4 | 4,096 | 3,758,579 | 3,754,488 | 13,275 | 1.2366917 |
| Random 256 | 4 | 4,096 | 3,901,914 | 3,897,888 | 65,939 | 1.0571977 |
| Random 1024 | 4 | 4,096 | 4,478,661 | 4,474,562 | 392,537 | 1.0161253 |
| Coprime rotation | 4 | 4,096 | 2,101,248 | 262,145 | 1,552 | 1.5634769 |

<details>
<summary>Random 1024 threshold sweep with one 4 KiB slot</summary>

A slash separates successive stopping thresholds. For example, 4096/256/32 means three intermediate stages, followed by the final 4 KiB stage. Snapshot skips the intermediate stages. Each threshold measures the remaining active volume. The slot stays at 4 KiB.

| Thresholds (KiB) | Stages | Records | Peak B | Transfers | Managed WA | WA |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Snapshot | 1 | 48,854 | 4,090 | 202,277,531 | 1.0000000 | 1.0000074 |
| 64 | 2 | 50,876 | 4,090 | 16,871,568 | 1.0001180 | 1.0002433 |
| 256 | 2 | 50,898 | 4,096 | 4,457,293 | 1.0004721 | 1.0009516 |
| 1024 | 2 | 50,900 | 4,096 | 1,514,574 | 1.0018879 | 1.0037831 |
| 4096 | 2 | 50,902 | 4,096 | 1,852,507 | 1.0075512 | 1.0151097 |
| 1024/64 | 3 | 52,922 | 4,096 | 1,188,321 | 1.0020034 | 1.0040141 |
| 4096/256/32 | 4 | 54,936 | 4,096 | 392,537 | 1.0080590 | 1.0161253 |
| 16384/1024/64 | 4 | 54,970 | 4,096 | 263,639 | 1.0320342 | 1.0640759 |

</details>

