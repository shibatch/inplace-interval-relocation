# In-place interval relocation in C++17

Relocate overlapping byte ranges within a single buffer using a reusable plan. This C++17 sample implements the methods from Naoki Shibata’s [*Compressed Planning for In-Place Interval Relocation: Unit Write Amplification and Bounded-Scratch Parallelism* (arXiv:2612.41375)](https://arxiv.org/abs/2612.41375).

[Quick start](#quick-start) · [Integration](#use-in-your-project) · [API](#api) · [Benchmarks](#benchmarks) · [Vulkan](#vulkan)

## Quick start

Each move is `{source, destination, length}` in bytes, with offsets starting at zero. Here we move the original `AB` to positions 3–4 and `CD` to 0–1. Position 2 keeps its original `C`. Calling `memmove` in the order given would destroy the original `D` before the second move reads it.

```cpp
#include "relocation.hpp"
#include <iostream>
#include <string>
#include <vector>

int main() {
    std::string data = "ABCDE";
    const relocation::Plan plan = relocation::Plan::fast(data.size(), {{0, 3, 2}, {2, 0, 2}});
    std::vector<unsigned char> scratch(plan.peakScratch());
    plan.execute(data.data(), data.size(), scratch.data(), scratch.size());
    std::cout << data << '\n';  // CDCAB
}
```

Run `make && ./example` to try this example and a larger swap. Run `make test` to check the implementation.

## Use in your project

Copy the four headers and six source files listed below next to your `main.cpp`. Include only [relocation.hpp](relocation.hpp). The implementation uses the C++17 standard library.

- Headers — `relocation.hpp`, `planner.hpp`, `path.hpp`, `compiler.hpp`
- Sources — `planner.cpp`, `mapping.cpp`, `plan.cpp`, `compiler.cpp`, `blocking.cpp`, `execute.cpp`

```sh
c++ -std=c++17 -O2 main.cpp planner.cpp mapping.cpp plan.cpp compiler.cpp blocking.cpp execute.cpp -o myapp
./myapp
```

**Reusing a layout.** If only the data changes, keep the plan and scratch buffer and call `execute` again. Each call reads the data present at the start of that call. Build a new plan when the buffer size or move list changes.

## API

Include [relocation.hpp](relocation.hpp). The declarations below are members of the indicated classes in namespace `relocation`. All offsets and sizes are in bytes. Offsets start at zero.

### relocation::Move

```cpp
Move(std::size_t from, std::size_t to, std::size_t length);
std::size_t source() const;
std::size_t destination() const;
std::size_t length() const;
bool identity() const;
```

A move describes a copy from `[from, from + length)` to `[to, to + length)`. The first three queries return the corresponding constructor arguments. `identity()` returns true if `from == to`. Building the plan validates all moves before dropping identities.

**Valid moves.** Lengths must be positive and ranges must fit. Sources must be disjoint from each other. Destinations must also be disjoint from each other. A source may overlap any destination, including its own. Empty lists, adjacent ranges and gaps are valid.

### relocation::Plan

```cpp
static Plan fast(std::size_t bytes, const std::vector<Move>& moves,
                 std::size_t scratchBytes = 4096);
std::size_t peakScratch() const;
void execute(void* data, std::size_t bytes,
             void* scratch = nullptr, std::size_t available = 0) const;
```

1. **Build.** `fast` returns a reusable plan by value. Pass the size of the entire data buffer, including gaps, and the list of moves. The plan reads no payload data and keeps no reference to the list. `scratchBytes` sets the maximum space for temporary copies. It defaults to 4 KiB (4,096 bytes). Pass zero to use no external scratch. Plan metadata and the execution stack use separate memory.
2. **Allocate.** `peakScratch()` returns the minimum scratch capacity needed to run this plan. It can be smaller than `scratchBytes`. If it is zero, you may omit both scratch arguments to `execute`.
3. **Run.** `execute` writes the result into `data`. Pass its actual size in `bytes`, at least the size used for planning. Pass a separate writable buffer in `scratch` and its actual capacity in `available`. The call returns after all moves finish and retains neither pointer.

If you already have a scratch buffer, pass its capacity when planning and the buffer itself when executing.

```cpp
void relocate(std::vector<unsigned char>& data,
              const std::vector<relocation::Move>& moves,
              std::vector<unsigned char>& scratch) {
    const relocation::Plan plan =
        relocation::Plan::fast(data.size(), moves, scratch.size());
    plan.execute(data.data(), data.size(), scratch.data(), scratch.size());
}
```

**Buffer requirements.** Keep scratch separate from the data. The library cannot check actual allocation sizes or detect overlap between these buffers. Use data that is safe to copy as bytes. The executor does not call C++ move constructors or adjust pointers.

**Errors.** Invalid moves, short buffers and missing required pointers raise `std::invalid_argument` before any data is moved. Counter overflow raises `std::overflow_error`. Allocation failure raises `std::bad_alloc`.

<details>
<summary>Optional plan statistics</summary>

A path follows the moves from one position to the next. A cycle is a path that returns to its starting position. A stage processes part of the relocation and passes the remaining moves to the next stage. A wave is a round of copies whose destinations can safely be overwritten.

All queries below are available immediately after construction. They describe one execution without reading or modifying any payload. Counts and byte sizes return `size_t`. Write amplification (WA) measures bytes written per byte moved. Both ratios return `double` and yield NaN when `movedBytes() == 0`.

| Method | Result |
| --- | --- |
| `std::size_t movedBytes() const` | Total length of moves that change position. This is the denominator for both WA ratios. |
| `std::size_t peakScratch() const` | Required external bytes, excluding metadata, interpreter stack and private word. |
| `std::size_t finalSnapshot() const` | Bytes saved together at the start of the final stage after its reduction. |
| `std::size_t managedWrites() const`, `std::size_t scratchWrites() const` | Cumulative bytes written to the data buffer and to external scratch, respectively. Reusing scratch can make scratch writes much larger than peak storage. |
| `double managedWA() const`, `double inclusiveWA() const` | Managed writes alone, or managed plus external scratch writes, divided by moved bytes. Both exclude private-word saves. |
| `std::size_t transfers() const`, `std::size_t copyBytes() const` | Number of dynamic copies and sum of their widths, including saves to private temporaries. |
| `std::size_t managedCalls() const`, `std::size_t scratchSaves() const`, `std::size_t privateSaves() const` | Dynamic copies by destination. Their sum equals `std::size_t transfers() const`. |
| `std::size_t records() const`, `std::size_t stages() const`, `std::size_t waves() const` | Planning records across stages, reductions performed and rounds of reverse copying used. |
| `std::size_t cycleGroups() const`, `std::size_t activePaths() const`, `std::size_t managedRanges() const` | Groups of cycles with the same sequence of moves, paths left open at the final stopping threshold and managed ranges before adjacent copies are combined. |

</details>

<details>
<summary>Low-level constructor and program inspection</summary>

These declarations expose the controls used in the paper experiments. The quick start sets them internally.

A compiled plan uses three instructions. `Copy` moves one range, `Sequence` runs two instructions in order, and `Repeat` runs a child instruction in a loop. For example, `Instruction::repeat(child, 0, 4096, false, 3)` runs the child at offsets of 0, 4,096 and 8,192 bytes from the current data pointer. The scratch pointer stays fixed.

```cpp
enum class Policy { FirstReturn, PreferWaves };
enum class Space { Data, Scratch, Word };
enum class Op { Copy, Sequence, Repeat };

// relocation::Plan
Plan(std::size_t bytes, const std::vector<Move>& moves,
     std::size_t scratch = 0, std::vector<std::size_t> thresholds = {},
     std::size_t unit = 1, Policy policy = Policy::FirstReturn,
     bool blocking = true);
const std::vector<Instruction>& instructions() const;
const std::vector<std::size_t>& entries() const;
```

The constructor rounds `scratch` down to a multiple of `unit`. This positive alignment must divide every move offset and length. The intermediate stopping sizes in `thresholds` must be aligned, strictly decreasing and larger than the effective scratch limit. A zero limit disables intermediate stages. Invalid settings throw `std::invalid_argument`.

`FirstReturn` traces each move to the next position still being planned. When source and destination sets differ, `PreferWaves` also tries rounds of safe copies. It keeps the original schedule if the rounds cannot cover all moves. `blocking` allows repeated narrow moves to use available scratch for wider transfers.

`instructions()` returns the compiled program. `entries()` lists the instruction indices to run in order. Both references borrow storage from the plan. Keep the plan alive and unchanged while using them.

```cpp
// relocation::Instruction
Op op() const;
Space from() const;
Space to() const;
std::size_t source() const;
std::size_t destination() const;
std::size_t first() const;
std::size_t second() const;
std::size_t width() const;
std::size_t count() const;
std::size_t offset(std::size_t i) const;

static Instruction copy(Space to, std::size_t dst, Space from,
                        std::size_t src, std::size_t w);
static Instruction sequence(std::size_t first, std::size_t second);
static Instruction repeat(std::size_t child, std::size_t base, std::size_t step,
                          bool down, std::size_t count, std::size_t width = 0);
```

Read `op()` before interpreting the operands. The three factories return individual instructions by value.

- `Copy` reads from `from()` at `source()` and writes to `to()` at `destination()`. The address spaces are the data buffer, scratch and a private word.
- `Sequence` runs the children at indices `first()` and `second()` in order.
- `Repeat` runs child `first()` for `count()` iterations. For `i < count()`, `offset(i)` shifts the data base by `base - i * step` if `down` is true, otherwise by `base + i * step`. The scratch and private bases stay fixed. A zero `width()` on a copy or repeat inherits the enclosing width.

</details>

This sample accompanies Naoki Shibata’s [Compressed Planning for In-Place Interval Relocation](https://arxiv.org/abs/2612.41375). The original preprint predates this C++17 version.

## Benchmarks

**Direct** is our interval implementation of a standard way to permute data in place. It [follows cycles and marks completed positions](https://arxiv.org/pdf/2101.03978#page=1) so it can move each byte to its final destination once. It also handles open paths. For A → B → C, Direct copies B to C before A to B. If C also goes to A, the moves form a cycle, so Direct saves C first and restores it at A.

[Our Direct implementation](bench/direct.cpp) indexes the source ranges by destination and batches neighboring bytes that follow the same route. **Direct uses scratch for bulk cycle copies.** For example, when exchanging two equal blocks, it handles up to 4,096 bytes at a time, saving the first byte in a local variable and the remaining 4,095 bytes in scratch. Open paths need no temporary buffer.

**Fast** is the `Plan::fast()` call from the quick start. It plans the copy order before moving data. It can split a long route into stages and reuse scratch for wider transfers, sometimes writing a position more than once.

**Comparison conditions.** Both methods receive the same original bytes, the same list of moves and the same **4 KiB scratch buffer**. Both validate and merge adjacent moves using the same rules. We time preparation and execution together for a single relocation, including building Direct’s index and Fast’s plan. We check every output byte. The scratch limit applies to temporary copies of the data. Bookkeeping memory, including Direct’s visited bitmap and Fast’s instructions, is measured separately.

The Random layouts shuffle the stated number of consecutive blocks, each 32 KiB to 1 MiB (1,048,576 bytes). Gaps 64 adds gaps between the blocks. Three blocks moves ABC to CAB. For two adjacent blocks, Equal uses matching sizes, Skew moves one byte to the front, Near-equal uses lengths one byte apart and Fibonacci uses consecutive Fibonacci numbers. [Exact inputs and measurement procedure](bench/README.md#general-interval-comparison)

For each layout we discard one warm-up per method and measure ten rounds on the same input. Each method goes first five times. **Speedup** is Direct time divided by Fast time in the same round. Values above 1× favor Fast. **Fast wins** counts rounds in which Fast took less time. Times and speedups are reported as **median (minimum–maximum)**.

<!-- direct:start -->
2026-12-26 · AMD Ryzen 9 7950X 16-Core Processor · Linux 7.0.0-56-generic · g++ (Ubuntu 15.2.0-16ubuntu1) 15.2.0 · glibc 2.43 · C++17 `-O3`

| Layout | Direct (ms) | Fast (ms) | Speedup | Fast wins |
|---|---:|---:|---:|---:|
| Equal swap | 2.456 (2.437–3.804) | 1.529 (1.504–1.564) | 1.61× (1.56×–2.50×) | 10/10 |
| Skew swap | 55.320 (55.294–55.502) | 0.235 (0.224–0.251) | 235.88× (220.80×–247.24×) | 10/10 |
| Near-equal swap | 107.182 (107.146–107.597) | 1.740 (1.642–2.643) | 61.60× (40.57×–65.27×) | 10/10 |
| Fibonacci swap | 195.538 (194.736–198.017) | 1.340 (1.211–1.409) | 146.50× (138.42×–160.94×) | 10/10 |
| Three blocks | 100.716 (100.341–100.946) | 1.959 (1.865–2.018) | 51.35× (49.87×–54.10×) | 10/10 |
| Random 16 | 43.623 (43.493–43.828) | 0.438 (0.429–0.452) | 99.66× (96.13×–101.81×) | 10/10 |
| Random 64 | 262.707 (260.415–264.509) | 2.619 (2.498–3.231) | 100.29× (81.71×–105.44×) | 10/10 |
| Gaps 64 | 4.685 (4.562–4.850) | 3.102 (3.027–3.184) | 1.51× (1.43×–1.58×) | 10/10 |
| Random 256 | 2,057.935 (2,056.970–2,058.890) | 17.555 (17.307–17.781) | 117.24× (115.75×–118.85×) | 10/10 |
| Random 1024 | 11,225.050 (11,208.700–11,239.800) | 90.426 (90.199–91.124) | 124.16× (123.17×–124.42×) | 10/10 |
<!-- direct:end -->

<details>
<summary>Peak and retained metadata for all ten layouts</summary>

Peak is the largest amount of live heap storage requested during construction. Retained is the amount still live when the plan is ready. The figures are in bytes (B) and exclude the input, payload, scratch, allocator overhead, stack and execution workspace.

| Layout | Direct peak B | Direct retained B | Fast peak B | Fast retained B |
|---|---:|---:|---:|---:|
| Equal swap | 4,292,736 | 4,259,872 | 1,384 | 456 |
| Skew swap | 2,195,592 | 2,162,728 | 3,600 | 1,856 |
| Near-equal swap | 4,391,048 | 4,325,416 | 6,784 | 3,712 |
| Fibonacci swap | 3,118,160 | 3,085,296 | 24,096 | 14,592 |
| Three blocks | 3,943,264 | 3,910,352 | 6,304 | 3,712 |
| Random 16 | 1,201,216 | 1,184,088 | 208,360 | 115,712 |
| Random 64 | 4,070,104 | 4,034,312 | 831,184 | 462,848 |
| Gaps 64 | 4,848,256 | 4,775,040 | 2,708,304 | 1,048,576 |
| Random 256 | 17,848,480 | 17,574,096 | 3,308,208 | 1,851,392 |
| Random 1024 | 72,614,592 | 71,516,864 | 13,255,064 | 7,405,568 |

</details>

[Detailed results](BENCHMARKS.md) cover the paper’s schedules, write counts and scratch requirements. The [benchmark guide](bench/README.md) explains how to reproduce the measurements.

## Vulkan

The [C++20 Vulkan sample](vulkan/README.md) builds a reusable relocation plan on the CPU and executes it on GPU buffers. The automatic scheduler selects an execution method for the layout and scratch budget.

### Auto vs. Full on the RTX 5060 Ti

**Auto** has a 1 MiB external scratch budget and a write amplification limit of 2. **Full** copies every backing buffer into scratch, then reads the requested intervals from that snapshot. Both methods preallocate scratch before timing.

The table shows median total time over three repeats and peak external scratch in bytes. Timing includes planning for Auto, both copy phases for Full, and command recording through fence completion for both. **Bold** marks the faster time. See [Vulkan benchmarks](VULKAN_BENCHMARKS.md) for write amplification, GPU timings and both devices.

<!-- vulkan:start -->

| Layout | Auto route | Auto (ms) | Full (ms) | Auto scratch (B) | Full scratch (B) |
| --- | --- | --- | --- | --- | --- |
| Aligned 1024 | Reuse | 12.747 | **2.798** | 1,028,096 | 96,165,888 |
| Aligned 256 seed 20261226 | Reuse | 2.655 | **0.823** | 1,048,576 | 22,925,312 |
| Aligned 256 seed 20261227 | Reuse | 2.560 | **0.816** | 1,040,384 | 22,282,240 |
| Aligned 256 seed 512 | Reuse | 2.608 | **0.817** | 1,040,384 | 22,892,544 |
| Capture-109 | Reverse waves | **22.291** | 45.081 | 0 | 4,684,786,160 |
| Capture-254 | Reverse waves | **33.396** | 46.014 | 0 | 4,700,110,720 |
| Capture-261 | Reverse waves | **24.122** | 45.197 | 0 | 4,710,796,288 |
| Coprime rotation | Snapshot | **0.376** | 0.744 | 1,048,576 | 16,777,212 |
| Disjoint copy | Reverse waves | **0.330** | 0.512 | 0 | 33,554,432 |
| Equal swap | DAG | **1.152** | 1.641 | 0 | 134,217,728 |
| Fibonacci swap | Reuse | **1.111** | 3.355 | 1,024,988 | 96,631,268 |
| Gaps 64 | Snapshot | 32.849 | **4.800** | 1,045,544 | 148,443,804 |
| Left shift 1048576 B | Reverse waves | **0.631** | 1.005 | 0 | 68,157,440 |
| Left shift 256 B | Reverse waves | **0.624** | 0.941 | 1,048,320 | 67,109,120 |
| Left shift 4096 B | Reverse waves | **0.608** | 0.926 | 1,048,576 | 67,112,960 |
| Near-equal swap | Snapshot | **1.120** | 4.470 | 1,048,576 | 134,217,732 |
| Random 1024 | Reuse | 53.879 | **50.612** | 917,504 | 2,220,906,456 |
| Random 16 | Reuse | **0.718** | 1.186 | 1,039,584 | 36,833,928 |
| Random 256 | Reuse | **11.570** | 16.935 | 917,504 | 545,462,628 |
| Random 64 | Reuse | **2.435** | 3.188 | 1,017,580 | 126,967,976 |
| Random 64 seed 20261226 | Reuse | 0.828 | **0.483** | 1,043,916 | 5,814,388 |
| Random 64 seed 20261227 | Snapshot | 0.669 | **0.400** | 1,041,632 | 5,650,576 |
| Random 64 seed 512 | Reuse | 0.821 | **0.474** | 1,046,228 | 5,617,308 |
| Right shift 1048576 B | Reverse waves | **0.627** | 0.983 | 0 | 68,157,440 |
| Right shift 256 B | Reverse waves | **0.524** | 0.935 | 1,048,320 | 67,109,120 |
| Right shift 4096 B | Reverse waves | **0.599** | 0.940 | 1,048,576 | 67,112,960 |
| Single cycle | Snapshot | **0.331** | 0.562 | 1,048,324 | 16,777,216 |
| Skew swap | Snapshot | **0.558** | 2.423 | 1,048,324 | 67,108,868 |
| Three blocks | Snapshot | **1.127** | 2.365 | 1,048,576 | 123,033,016 |

<!-- vulkan:end -->
