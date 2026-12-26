# In-place interval relocation in C++17

Move several byte ranges within one buffer. Each move reads the original contents, even when another move overwrites its source. Bytes outside the destinations keep their values.

[Quick start](#quick-start) · [Integration](#use-in-your-project) · [API](#api) · [Benchmarks](#benchmarks)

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

Times are in milliseconds. Each run reports the median of three trials after warm-up on a virtualized AMD EPYC 9V74 host. Speedup is Direct time divided by Fast time. Values above one favor Fast.

| Layout | Direct ms | Fast ms | Speedup | Repeat Direct ms | Repeat Fast ms | Repeat speedup |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Random 16 | 187.942 | 1.329 | 141.44× | 157.091 | 1.746 | 89.99× |
| Random 64 | 1,190.140 | 5.905 | 201.55× | 1,005.990 | 8.564 | 117.47× |
| Random 256 | 5,557.160 | 44.623 | 124.54× | 5,581.980 | 34.043 | 163.97× |
| Random 1024 | 48,143.100 | 219.697 | 219.13× | 54,962.700 | 282.055 | 194.87× |
| Gaps 64 | 13.578 | 17.824 | 0.76× | 12.100 | 10.511 | 1.15× |
| Three blocks | 207.323 | 5.147 | 40.28× | 159.376 | 6.521 | 24.44× |
| Equal swap | 4.529 | 3.591 | 1.26× | 6.278 | 3.470 | 1.81× |
| Skew swap | 84.314 | 0.760 | 111.01× | 94.486 | 1.241 | 76.12× |
| Near-equal swap | 168.675 | 5.958 | 28.31× | 166.862 | 4.997 | 33.39× |
| Fibonacci swap | 912.024 | 5.513 | 165.44× | 894.871 | 8.470 | 105.66× |

The largest shuffle, Random 1024, moves 555 million bytes. Its long cycles make Direct follow many individual positions. Equal swap has short cycles that Direct can batch efficiently. On Gaps 64 the faster method changed between runs.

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

Run `python3 bench/run.py direct` to measure times and `python3 bench/run.py metadata` to measure storage. The [benchmark guide](bench/README.md) covers reproduction and the separate research experiments.
