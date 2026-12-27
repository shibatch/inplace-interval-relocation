# In-place interval relocation on Vulkan

The Vulkan sample is a standalone port of the relocation planner, schedule compiler, command lowering, and compute shaders from Vulformer. The port uses its own Vulkan device, memory, queue, and fence owners. There is no KV allocator or inference runtime in the sample.

## Build and run

Use a 64-bit C++20 compiler (GCC or Clang), CMake, Vulkan headers and loader, and `glslc`. The port retains the source planner’s `std::span` and ranges code. The build embeds the shaders, so the executable only needs a Vulkan loader and a suitable driver at runtime. The CPU sample at the repository root continues to use its C++17 Makefile.

```sh
cmake -S vulkan -B build-vulkan -DCMAKE_BUILD_TYPE=Release
cmake --build build-vulkan --parallel
./build-vulkan/relocation_vk_example
./build-vulkan/relocation_vk_bench --list
./build-vulkan/relocation_vk_tests 1
```

The test argument is the device index listed by the benchmark. On Linux, use the lavapipe ICD path for a software run:

```sh
VK_DRIVER_FILES="$(find /usr/share/vulkan/icd.d -name 'lvp_icd*.json' -print -quit)" \
  ctest --test-dir build-vulkan --output-on-failure
```

## Minimal use

```cpp
#include "device.hpp"

#include <array>
#include <cstdint>

int main() {
  using namespace relocation_vk;
  Device gpu(0);
  auto values = gpu.buffer(20);
  const std::array backings{Slice(values)};
  const std::array<std::uint32_t, 5> input{1, 2, 3, 4, 5};
  const std::array moves{Move{{0, 0}, {0, 12}, 8},
                         Move{{0, 8}, {0, 0}, 8}};
  gpu.upload(backings.front(), input.data());
  const auto plan = gpu.plan(moves, backings);
  const auto schedule = plan.choose_execution({}); // Zero external scratch.
  auto work = gpu.record(plan, schedule, backings);
  gpu.execute(work);
  std::array<std::uint32_t, 5> output{};
  gpu.download(backings.front(), output.data()); // 3, 4, 3, 1, 2
}
```

## API and limits

`Location` identifies a backing and byte offset. `Move` includes its byte length. Source ranges are pairwise disjoint, and destination ranges are pairwise disjoint. Sources can overlap destinations, including within one move. An identity stays unchanged. Gaps and guards keep their original contents. Inputs, backing slices and external scratch offsets and lengths are aligned to four bytes. Keep the same slice sizes and layout when reusing a plan. The GPU port accepts sparse logical indices in the planner and validates backing indices before use.

`Device::plan` validates input extents and performs complete reduction. `choose_execution` selects a schedule for an external scratch grant and a rational total write-amplification limit. `Device::record` binds the schedule to the actual device slices, with the selected peak scratch as a minimum. Treat the planner and schedule records as immutable between selection and recording. `Device::execute` consumes the recorded command buffer and waits on its fence. The plan and schedule can be reused to record another batch. A `Buffer`, its `Device`, and each backing and scratch slice must outlive the recorded work. Calls sharing a device object require external host synchronization. Scratch and backing slices occupy disjoint address ranges. To use scratch, set `Options::scratch_bytes` to the available capacity, allocate or reuse that slice, and pass it as the fourth argument to `record`. `schedule.peak_scratch_units() * 4` gives the minimum required capacity in bytes.

The device must support Vulkan 1.2, buffer device address, `shaderInt64`, a compute queue, 128 lanes per workgroup, 128 bytes of push constants, and 8 KiB of shared memory. Device-local allocations hold the backing data, and host-visible coherent allocations hold upload windows and DAG metadata. Timestamp queries are optional. Shader addresses and byte counters use 64 bits. Compressed cursor node indices and chain ranks are bounded by 32-bit values. An allocation must fit the device's memory limits. The rotation comparison has a 32-bit word count and accepts a single adjacent two-block exchange. The default device requirements follow the Vulformer implementation.

## Scheduling and recording

- A compact DAG cursor executes real paths, skips virtual edges, and can stage split-path boundaries subject to the grant. Short closed cycles use private words. Two dispatches are used when a boundary stage is required.
- Reverse waves fill currently safe destinations. The planner sets a 128–256 wave limit from the open volume. A wave can also issue a single overlapping Move where it can consume all old values in the overlap. Remaining closed cycles execute through the cursor.
- Snapshot freezes starts in the low part of scratch. Reuse introduces grant-relative checkpoints for closed layouts and can write provisional values to the backing. Repeat blocking widens a proved contiguous dependency chain, using scratch that is free at all sites of the shared code. Scratch lifetimes end after the last read.
- An overlapping Move uses residue chains in the direction that preserves unread data. With enough scratch and write credit, a separate first dispatch saves tile boundaries and the next dispatch processes the tiles in parallel.
- The compiler bounds speculative records, program visits and logical transfers. Its separate 16,384-command limit accounts for ordered chain dispatches and the two phases of a staged Move. The driver-specific grouping of independent copy regions can further reduce the recorded count. A rejected ordered program falls back to the complete cursor. The recorder verifies the chosen traffic and command bound.
- The recorder includes the PR's Intel Mesa copy-region split. Other drivers can group independent same-buffer-pair copies. Chain dispatches keep a bounded list of addresses in push constants and preserve dependencies at both ends.

The measurements compare the sample's cursor, automatic route and full-buffer snapshot. Full uses separate scratch large enough to copy all backings within the declared slice extents. The specialized Rotate route is limited to adjacent two-block exchanges. Forced Snapshot, Reuse and Wave profiles can select the cursor when their eligibility conditions fail. Read the recorded route and reason to distinguish those runs.

## Shared memory comparison

Use the same compressed plan with an optional per-workgroup byte cap.

```cpp
const auto shared = gpu.shared_schedule(plan);  // Or gpu.shared_schedule(plan, 4096)
auto work = gpu.record(plan, shared, backings);
gpu.execute(work);
```

A zero or omitted cap uses the device limit. A positive cap must be word aligned. The shader specializes its boundary array to the smallest of the requested capacity, `maxComputeSharedMemorySize`, and four bytes per word of the longest real path or cycle. Read `shared.shared_words * 4` for the resulting allocation per workgroup. The device caches one pipeline per distinct array length.

Each 128-lane workgroup takes a complete path or cycle, selects evenly spaced cuts by rank and saves the source at every cut before any stores. A workgroup barrier protects the saved values. Each lane then walks its assigned segments, using the saved first word and writing the final destination without reading it. A second barrier permits reuse of the shared array. A cycle spanning millions of words still occupies just one workgroup. Independent cycles and open paths can run on separate workgroups.

The benchmark profile `shared:4096:1000` requests up to 4 KiB per workgroup at unit WA. For this profile the CSV field `grant_bytes` holds the requested shared cap, `shared_bytes_per_group` gives the specialized array size, and `peak_scratch` counts external bytes only. Shared accesses are excluded from WA. The automatic capacity setting uses available space up to the longest path and does not tune for speed.

```sh
python3 vulkan/bench.py --binary build-vulkan/relocation_vk_bench \
  --device 0 --device 1 --suite shared --isolate-profiles --rounds 3 --output results/shared
python3 vulkan/report.py results
```

The [shared memory results](../VULKAN_BENCHMARKS.md#shared-memory-dag) can be regenerated independently of the other suites.

## Hybrid DAG comparison

The hybrid schedule uses the existing bounded DAG partition to split long paths across workgroups. An initial dispatch saves one external word per segment of a split cycle, or per additional segment of an open path. A compute barrier makes these words available to the movement dispatch. Each workgroup divides its segment again, staging its internal boundaries in shared memory. The first subsegment takes its saved head from external scratch where required. Other heads are read from the backing before the workgroup starts writing.

```cpp
Options options{.scratch_bytes = 512};
const auto hybrid = gpu.hybrid_schedule(plan, options);
auto external = gpu.buffer(options.scratch_bytes);
auto batch = gpu.record(plan, hybrid, backings, Slice(external));
gpu.execute(batch);
```

The external grant and rational WA limit in `Options` govern the first partition. The optional third argument caps shared bytes per workgroup. It defaults to 512 B for one word per lane. Zero selects the device limit. The specialized array is also bounded by the longest outer segment. A zero external grant or a unit WA cap leaves each path intact and uses only shared memory. The schedule reports actual external storage through `peak_scratch_units() * 4`. Only external boundary saves add to the managed writes when computing total WA.

```sh
python3 vulkan/bench.py --binary build-vulkan/relocation_vk_bench \
  --device 0 --device 1 --suite hybrid --isolate-profiles --rounds 5 --output results/hybrid
python3 vulkan/report.py results
```

In `hybrid:512:2000`, 512 is the external byte grant and 2000 allows up to 2.000 total WA. See [hybrid results](../VULKAN_BENCHMARKS.md#hybrid-dag) for actual workgroup counts and payload rates.

## Reproduce the performance results

The benchmark driver uses the CPU sample's deterministic fixture generator, multiplies every byte coordinate and length of its paper-scale synthetic cases by four, and adds aligned permutations, shifts, a single cycle, and a disjoint copy. Independent aligned/random cases use the listed fixed seeds. The captures read exact four-byte-aligned coordinates from the public reproduction archive, with sparse backing IDs compacted in ascending order. The harness allocates distinct backings per pool and adds untouched guards outside the slices. Allow about 9 GiB of host memory for the largest capture’s original and expected snapshots. Full on these captures also needs about 9 GiB of device memory for backings and scratch together.

Download the [arXiv reproduction ZIP](https://arxiv.org/src/2612.41375v1/anc/interval_relocation_reproduction.zip) for Capture-254, Capture-261 and Capture-109. Omit `--archive` to run the generated cases without downloading data. The binary can also read an independently generated fixture on standard input. Start with the number of records, then one line per record with source backing, source byte offset, destination backing, destination byte offset and byte length.

```sh
for suite in main ablation; do
  python3 vulkan/bench.py --binary build-vulkan/relocation_vk_bench \
    --device 0 --device 1 --archive interval_relocation_reproduction.zip \
    --suite "$suite" --rounds 3 --output "results/$suite"
done
python3 vulkan/bench.py --binary build-vulkan/relocation_vk_bench \
  --device 0 --device 1 --archive interval_relocation_reproduction.zip \
  --suite controls --isolate-profiles --timeout 120 --rounds 3 --output results/controls
python3 vulkan/report.py results
```

The driver writes per-trial CSV, independent medians and ranges, exact input lists, environment information, and skipped or failed conditions. Device numbering depends on the installed ICDs. On Linux, prefix the benchmark commands with `taskset -c <cpu>` to match the single-host-CPU timing setup. Use `--layout` to select individual inputs. See [VULKAN_BENCHMARKS.md](../VULKAN_BENCHMARKS.md) for the timings and measurement boundaries.
