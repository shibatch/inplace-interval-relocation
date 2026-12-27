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

Include [device.hpp](device.hpp) and link the CMake target `relocation_vulkan`. All public names below are in `relocation_vk`. The sample owns its Vulkan instance, logical device, queue and allocations.

### Buffers and move coordinates

| Call or type | Meaning |
| --- | --- |
| `Device::devices()` | Returns device names in index order. Construct `Device gpu(index)` with that zero-based index. The default is 0. |
| `gpu.info()` | Returns a reference to device and driver information, including `shared_bytes` per workgroup and `timestamp_bits`. |
| `gpu.buffer(bytes)` | Returns a move-only, device-local `Buffer`. Use `size()`, `handle()` and `address()` to inspect the allocation. |
| `Slice(buffer)`, `Slice(buffer, offset, bytes)` | A non-owning view of the entire buffer or a byte range. Keep the referenced buffer at a stable address while using the slice. |
| `gpu.upload(slice, src)`, `gpu.download(slice, dst)` | Synchronously transfer the entire slice. The host pointer must cover at least `slice.size` bytes. |
| `Move{source, destination, bytes}` | Each endpoint is a `Location{buffer_id, byte_offset}`. The ID indexes the backing slice array. The offset is relative to that slice. |

For example, `Move{{0, 8}, {1, 0}, 12}` copies three words from byte range [8, 20) of the first slice to [0, 12) of the second. All destinations receive the original source values, even if the moves form a cycle. Bytes outside the destination ranges remain unchanged.

Offsets and lengths must be multiples of four. Source ranges must be pairwise disjoint, as must destination ranges. A source may overlap a destination, including its own. All slices must belong to the same device. Backing slices and external scratch must be physically disjoint, even when they share a buffer.

### Planning, recording and execution

| Call | Return value and reuse |
| --- | --- |
| `gpu.plan(moves, backings)` | A `CompressedRelocation` built from spans of moves and slices. Validates extents and builds the DAG without reading or changing payload data. Reuse it for new contents with the same layout. |
| `plan.choose_execution(options)` | A `CompressedRelocationPartition` describing the execution schedule. Repeat this step when the scratch grant or WA limit changes. No scratch allocation is made here. |
| `gpu.record(plan, schedule, backings, scratch)` | A move-only `Batch` with commands and metadata bound to the supplied buffers. Omit the final argument when the required peak is zero. Use the schedule with the plan that produced it. |
| `gpu.execute(batch)` | Submits each command buffer in order and waits for its fence before submitting the next. Returns the sum of GPU timestamp intervals in milliseconds, or an empty `std::optional<double>` when timestamps are unsupported. Record a fresh batch for each execution. |

Keep the device alive longer than its buffers and batches. Retain backing and scratch buffers until the batch has finished and been destroyed. Serialize host calls on each device. If the layout changes, rebuild the plan. If only the data changes, reuse both the plan and schedule. Executing twice applies the relocation twice unless you restore the input.

A batch contains at most **1,024 movement commands per submission**. Each copy call counts once regardless of its region count, and each compute dispatch counts once. Barriers, pipeline bindings and timestamps are outside this count. `batch.counts().submissions` reports the number of submissions. Wall time includes the waits between submissions. Splitting preserves command order and scratch lifetimes. A single long dispatch can still exceed a device watchdog timeout.

### Options and scratch allocation

[Options](compressed_relocation.hpp) controls schedule selection. The defaults permit execution without external scratch.

| Field | Default | Effect |
| --- | --- | --- |
| `mode` | `Mode::automatic` | Try eligible routes. `dag`, `waves`, `snapshot` and `reuse` request individual methods for comparison. |
| `automatic_bands` | true | Allow Auto to record with Bands. Set to false to keep the standard recorder. Forced modes keep their requested path. |
| `scratch_bytes` | 0 | Upper bound on external temporary storage for the whole operation. |
| `write_numerator`, `write_denominator` | 2, 1 | Rational ceiling on total WA. The denominator must be positive and the numerator at least as large. Use 1 and 1 for unit WA. |
| `chain_dispatch`, `repeat_blocking`, `boundary_staging` | true | Enable chain dispatches, repeat blocking and tiled boundary staging respectively. |
| `fixed_checkpoints`, `logical_command_limit` | false | Comparison switches for fixed checkpoints and a command limit applied before grouping. |

To allow 4 KiB of scratch and at most 1.25 WA, replace the schedule, record and execute lines in the minimal example with the following code. This also handles a schedule that needs no external allocation.

```cpp
  Options options{.scratch_bytes = 4096, .write_numerator = 5, .write_denominator = 4};
  const auto schedule = plan.choose_execution(options);
  const auto required = schedule.peak_scratch_units() * plan.unit;
  Buffer storage;
  Slice scratch;
  if (required) {
    storage = gpu.buffer(required);
    scratch = Slice(storage);
  }
  auto work = gpu.record(plan, schedule, backings, scratch);
  const auto counts = work.counts();
  const auto gpu_ms = gpu.execute(work);
```

A larger preallocated scratch slice is also valid. If the available slice is too small, select a new schedule with a smaller grant before recording. The recorder rejects insufficient scratch. The Vulkan plan uses four-byte units internally, while slice sizes, grants and `Counts` traffic fields are bytes.

### Inspecting a run

- `schedule.waves.size()` counts reverse waves. `schedule.segments` counts remaining DAG workers. Both may be nonzero. For ordered programs, `schedule.ordered()` is true and `schedule.program.stages` counts stages.
- `schedule.prefer_bands` reports the scheduler’s recommendation. After `gpu.record`, `work.counts().cooperative` tells you whether it actually used Bands.
- `schedule.lowering_reason`, `schedule.fallback_reason` and `schedule.program.rejection` describe the selection and any rejected candidates. Inspect these fields when a requested method falls back.
- `work.counts()` gives the recorded copy commands, dispatches, barriers, metadata bytes and traffic. `movement_commands()` adds copies and dispatches. `peak_scratch` measures live external capacity and `scratch_writes` counts all writes to it, including reuse.
- For nonzero `plan.writes`, total WA is `double(counts.managed_bytes + counts.scratch_writes) / (plan.writes * plan.unit)`. It excludes workgroup-local accesses. `work.completed_at()` gives the host steady-clock time immediately after the fence wait.

The comparison helpers `gpu.record_full(moves, backings, scratch)` and `gpu.record_rotation(moves, backings, scratch)` return batches for the same `execute` call. Full needs the sum of backing slice sizes for a nonempty relocation, including gaps. Rotation needs positive scratch and a single adjacent two-block exchange in one backing.

Invalid layouts, aliasing, insufficient scratch and repeated submission raise exceptions. Vulkan failures can also propagate as Vulkan-Hpp exceptions. Check the exception before interpreting timing or output data.

### Device requirements

The device must support Vulkan 1.2, buffer device address, `shaderInt64`, a compute queue, 128 lanes per workgroup, 128 bytes of push constants, and 8 KiB of shared memory. Device-local allocations hold the backing data, and host-visible coherent allocations hold upload windows and DAG metadata. Timestamp queries are optional. Shader addresses and byte counters use 64 bits. Compressed cursor node indices and chain ranks are bounded by 32-bit values. An allocation must fit the device's memory limits. The rotation comparison has a 32-bit word count and accepts a single adjacent two-block exchange. The default device requirements follow the Vulformer implementation.

## Scheduling and recording

`Device::plan` builds one compressed DAG. After planning, `choose_execution` decides how to execute it. With `auto`, the scheduler tries reverse waves for the open paths. Each wave starts with destinations that are safe to overwrite and can include an overlapping Move that preserves unread data. Closed cycles run through the DAG cursor in the same batch. The benchmark labels these combinations `waves+dag`. A plain `waves` row means the waves covered all real moves, as they did on all three captures.

The scheduler sorts pending moves by destination and builds a source index once. Each wave removes completed intervals. Surviving pieces of a move remain in both source and destination order because they share one translation. Replacing each source index by the indices of its surviving pieces takes linear time in the old and new interval counts. Each wave still scans the pending intervals.

Reverse waves have no separate wave-count limit. Exploration allows up to 1,048,576 interval visits and 16,384 candidate regions. If the visit, region or movement command limit is exceeded, the scheduler drops the entire wave candidate before recording. It then considers an ordered program or direct DAG execution for the original layout. The `dag`, `shared` and `hybrid` profiles explicitly bypass this automatic selection to compare DAG execution methods on the same plan.

- A compact DAG cursor executes real paths, skips virtual edges, and can stage split-path boundaries subject to the grant. Short closed cycles use private words. Two dispatches are used when a boundary stage is required.
- Snapshot freezes starts in the low part of scratch. Reuse introduces grant-relative checkpoints for closed layouts and can write provisional values to the backing. Repeat blocking widens a proved contiguous dependency chain, using scratch that is free at all sites of the shared code. Scratch lifetimes end after the last read.
- An overlapping Move uses residue chains in the direction that preserves unread data. With enough scratch and write credit, a separate first dispatch saves tile boundaries and the next dispatch processes the tiles in parallel.
- The compiler bounds speculative records, program visits and logical transfers. Its separate 16,384-command limit accounts for ordered chain dispatches and the two phases of a staged Move. The driver-specific grouping of independent copy regions can further reduce the recorded count. The scheduler checks a conservative upper bound for each candidate. It does not compare actual command counts between routes. A rejected ordered program falls back to the complete cursor. The recorder verifies the chosen traffic and command bound.
- Every native buffer transfer in Auto, Full and Copy uses the same region builder. The recorder separates any 4, 8 or 12 B tail after a nonempty multiple-of-16 prefix and splits the prefix into regions of at most **2 GiB**. For example, 4 GiB + 4 B becomes two 2 GiB regions and one 4 B region in a single `vkCmdCopyBuffer`. The cap is a [performance choice](../VULKAN_BENCHMARKS.md#a-single-copy-region-at-the-4-gib-boundary) based on RTX measurements. It does not limit the size of a logical transfer. It applies the rule independently to every transfer in a group, including Full's write-back. The Intel Mesa workaround may subdivide the prefix further. The split changes `copy_regions` while preserving command counts, barriers, logical transfers and WA. Compute dispatches use their own vectorization rules. Chain dispatches keep a bounded list of addresses in push constants and preserve dependencies at both ends.

The measurements compare the sample's cursor, automatic route and full-buffer snapshot. Full uses separate scratch large enough to copy all backings within the declared slice extents. The specialized Rotate route is limited to adjacent two-block exchanges. Forced Snapshot, Reuse and Wave profiles can select the cursor when their eligibility conditions fail. Read the recorded route and reason to distinguish those runs.

### Vector transfers

The recorder can group four independent 32-bit offsets into one `uvec4`. It checks the actual device addresses, including slice offsets and any scratch slots. All participating addresses must be 16-byte aligned. Except for independent wave copies, the entire width must be a multiple of 16 bytes.

- Direct DAG cycles, ordered copy chains and the single-chunk Rotate comparison require at least 65,536 independent word offsets (256 KiB). This empirical threshold preserves parallelism. `counts.dag_workers` still counts logical word segments. One vector invocation handles four adjacent direct segments.
- Bands and Uniform can batch many narrow chains together. Each descriptor selects scalar or vector access independently. One active lane counts once even when it handles four words.
- Tiled Moves require an aligned displacement and tile size. Each group still stages 8 KiB, now in 512 vectors. This also covers a single streaming group without scratch. Untiled residue chains use vectors only on Intel Mesa with a displacement of at least 256 KiB.
- General cursor walks, the Uniform cycle tail and multi-chunk Rotate keep word accesses. Consecutive steps can visit unrelated addresses or depend on earlier writes.

The schedule, scratch budget and logical write counts are unchanged. See the [measurements](../VULKAN_BENCHMARKS.md#vector-transfers) for the trade-offs.

## Cooperative execution

`Device::record_cooperative` records an alternative implementation of the schedule returned by `choose_execution`. It accepts the same backing slices and external scratch. In automatic mode, `gpu.record` selects 128-lane Bands for the following schedules.

- Reuse with at least 64 chain dispatches.
- Waves with at least 64 nonoverlapping copy regions and an average of at least two regions per contiguous run of the same source and destination buffer pair.
- A single untiled overlapping move of at least 4,096 words with a displacement below 128 words. One group streams the data through shared memory.

These thresholds are empirical. Mixed waves and DAG execution stay on the standard path. Auto retains the original schedule and scratch requirement. If cooperative compilation fails its checks, it uses the standard recorder. Explicit `record_cooperative` calls still take the caller’s configuration. To compare them, restore the input before each run. Replace the schedule, recording and execution lines of the minimal example with:

```cpp
  Options options{.scratch_bytes = 1u << 20};
  const auto schedule = plan.choose_execution(options);
  auto temporary = gpu.buffer(options.scratch_bytes);
  CooperativeOptions config{.lanes = 128, .words_per_lane = 0};
  auto work = gpu.record_cooperative(plan, schedule, backings, Slice(temporary), config);
  const auto counts = work.counts();
  const auto gpu_ms = gpu.execute(work);
```

| Setting | Effect |
| --- | --- |
| `lanes` | 16, 32, 64 or 128 invocations per cooperative workgroup, default 128. The existing Move and compressed DAG shaders keep their own workgroup sizes. |
| `words_per_lane = 0` | **Bands** keeps interval descriptors throughout execution. This avoids expanding the final permutation on the CPU. |
| `words_per_lane = 1…128` | **Uniform** tries to divide the final permutation into equal-length pieces, default four words per lane. Ineligible programs keep their interval descriptors. |

The recorder takes the following steps.

1. **Reuse and short cycles.** Recognize runs of equal-width, disjoint bands that rotate through a temporary slot. Each lane keeps the first word or vector in registers. The workgroup loads one shared address list for all its lanes. A dispatch combines independent rotations until another operation touches an occupied band. Removing a slot requires that later scratch reads have a fresh writer. The recorder retains provisional backing writes and stage dependencies.
2. **Snapshot and general chains.** Group independent transfer chains into a dispatch. Ordinary ordered chains that return to the first destination read the value just stored there. This differs from a rotation, which needs its old value. Uniform can additionally transform a final snapshot into cycles if its sources and destinations form the same permutation and the new boundary saves fit the original budget. Host reconstruction is limited to 1,048,576 managed words and 1,048,576 saved words. The compiler checks each source before using it, rejects conflicting destinations and leaves other layouts in Bands form.
3. **Uniform boundaries.** Each workgroup takes up to `lanes * words_per_lane` consecutive edges of a cycle. If a cycle spans groups, a first dispatch saves one word for each cut in external scratch. After a device dependency each group saves its internal heads in shared memory. All lanes finish reading heads before any lane writes. The last store of a piece never reads the next piece's source.
4. **Reverse waves.** Bands and Uniform batch independent, nonoverlapping copies in a dedicated shader with no shared storage or workgroup barrier. When both device addresses are 16-byte aligned, each lane copies one `uvec4` (16 bytes). A final lane copies any remaining one to three words individually. If either address is unaligned, each lane copies one 32-bit word throughout that interval. The recorder sizes each tile accordingly, so a 128-lane group covers 2 KiB or 512 bytes. Separate waves retain their barriers. Overlapping Moves use the existing two-pass shared tile implementation when external cuts are available. With no cuts and fewer than 128 independent residues, a single group streams 8 KiB shared stripes in dependency order. Larger untiled shifts keep the residue shader. When cycles remain, the DAG runs after the waves.
5. **DAG.** A partition consisting entirely of short direct cycles uses the batched rotation kernel. Other partitions keep the compressed traversal with shared boundary words within groups and external saves at inter-group cuts. Passing an explicit shared or hybrid schedule preserves that schedule. Full and Rotate remain separate comparison methods.

The original schedule peak is a sufficient scratch allocation. `counts.peak_scratch` and `counts.scratch_writes` describe the recorded commands, which can require less storage and fewer external writes. `counts.metadata_bytes` includes the device address lists. Descriptor generation, metadata allocation and recording are timed together in **Record**. If the recorder cannot establish scratch initialization or would exceed the command ceiling, it uses the original recorder before submission.

`counts.cooperative_groups` counts logical movement tiles, including `cycle_groups` for the uniform tail. Above the device dispatch cap, a physical group processes multiple tiles in strides. `active_lanes / lane_slots` measures the fraction of assigned lanes with a nonempty piece, summed across these logical tiles. It excludes save dispatches, the existing Move and DAG shaders and hardware scheduling effects. `rotations` and `rotation_batches` count complete rotations and the dispatches carrying them.

### Measure automatic selection

The `selection` suite compares Auto with `standard` using the same wave generator. The `auto-full` suite measures Auto, Full and a single device-to-device copy (Copy) at the original sizes. The `large` suite uses the same methods for the [4 GB comparison](../VULKAN_BENCHMARKS.md#single-copy-baseline-on-the-rtx-5060-ti). `Device::record_copy(backings, destination)` packs the complete backing slices in order into a disjoint destination, using the same transfer commands as the first phase of `record_full`. The recorder can use multiple regions per transfer. The benchmark verifies both the packed destination and the unchanged source buffers. For Copy, CSV `scratch_writes` gives the copy size. The CSV WA denominator remains the layout’s nonidentity byte count, even though Copy alone does not relocate data. All three accept `--archive` for the capture inputs. The CSV `recorder` field identifies the selected implementation separately from the schedule in `route`.

```sh
python3 vulkan/bench.py --binary build-vulkan/relocation_vk_bench --device 0 --device 1 \
  --archive interval_relocation_reproduction.zip --suite selection --rounds 3 --output results/selection
python3 vulkan/bench.py --binary build-vulkan/relocation_vk_bench --device 0 \
  --archive interval_relocation_reproduction.zip --suite large --rounds 3 --output results/large
python3 vulkan/report.py results
```

Use the capture archive and three timed rounds for the full README report. The 4 GB Disjoint copy layout needs two 4 GB backing buffers plus an 8 GB snapshot for Full and Copy, in addition to guards and driver allocations. The benchmark checks the complete output on the host after each trial. Use `--layout` to measure individual layouts in a separate output directory.

To time one contiguous 4 GB device-to-device copy independently, run the following command. The input sets the backing size to 4,000,000,000 bytes. The `copy` profile ignores the shift itself. Discard trial zero and take the median of `total_ms - record_ms` across the six remaining trials.

```sh
printf '1\n0 0 0 4 3999999996\n' |
  build-vulkan/relocation_vk_bench 0 6 '4 GB reference' copy:1048576:2000
```

The [copy-tail experiment](../VULKAN_BENCHMARKS.md#splitting-the-copy-tail) compares the default `copy` profile (`CopyTail::regions`) with `copy-keep` (`CopyTail::keep`) and `copy-commands` (`CopyTail::commands`). The latter two are experimental controls for `record_copy` only.

### Measure cooperative execution

```sh
python3 vulkan/bench.py --binary build-vulkan/relocation_vk_bench \
  --device 0 --device 1 --archive interval_relocation_reproduction.zip \
  --suite cooperative --rounds 3 --output results/cooperative
python3 vulkan/bench.py --binary build-vulkan/relocation_vk_bench \
  --device 0 --device 1 --suite cooperative-shifts --rounds 3 --output results/cooperative-shifts
python3 vulkan/report.py results
```

The CLI names are `coop-bands` (128 lanes, interval form), `coop` (128 lanes, four words per lane), and `coop64x1` for example (64 lanes, one word per lane). `coop-dag`, `coop-waves`, `coop-snapshot` and `coop-reuse` request the corresponding scheduler mode. Pass the same grant and WA limit as for the ordinary recorder. See the [cooperative results](../VULKAN_BENCHMARKS.md#cooperative-execution) for timings and coverage.

## Shared memory comparison

Use the same compressed plan with an optional per-workgroup byte cap.

```cpp
const auto shared = gpu.shared_schedule(plan);  // Or gpu.shared_schedule(plan, 4096)
auto work = gpu.record(plan, shared, backings);
gpu.execute(work);
```

A zero or omitted cap uses the device limit. A positive cap must be word aligned. The shader specializes its boundary array to the smallest of the requested capacity, `maxComputeSharedMemorySize`, and four bytes per word of the longest real path or cycle. Read `shared.shared_words * 4` for the resulting allocation per workgroup. The device caches one pipeline per array length and shader variant.

Each workgroup takes a complete path or cycle, selects evenly spaced cuts by rank and saves the source at every cut before any stores. A workgroup barrier protects the saved values. Each lane then walks its assigned segments, using the saved first word and writing the final destination without reading it. A second barrier permits reuse of the shared array. A cycle spanning millions of words still occupies just one workgroup. Independent cycles and open paths can run on separate workgroups.

The shared movement shader uses 128 lanes by default. On the Intel open-source Mesa driver it uses 16 lanes for dispatches of at least 128 groups because the 128-lane version intermittently left words unchanged on the Arc A770 with Mesa 26.2.4 (Random 16, 4 KiB external). The threshold is empirical. With few groups, 16 lanes caused device loss on long paths. Above 2,048 groups the Intel Mesa shader uses one private cursor frame and seeks by rank when needed. This avoids intermittent incorrect results observed with eight frames on Gaps 64 and Aligned 256. Lanes iterate over the same shared slots in strides of the workgroup size. This keeps the number of groups, boundary cuts and external writes unchanged.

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

The external grant and rational WA limit in `Options` govern the first partition. The optional third argument caps shared bytes per workgroup. It defaults to 512 B for up to 128 boundary words. Zero selects the device limit. The specialized array is also bounded by the longest outer segment. A zero external grant or a unit WA cap leaves each path intact and uses only shared memory. The schedule reports actual external storage through `peak_scratch_units() * 4`. Only external boundary saves add to the managed writes when computing total WA.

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
python3 vulkan/bench.py --binary build-vulkan/relocation_vk_bench \
  --device 0 --device 1 --archive interval_relocation_reproduction.zip \
  --suite extended --isolate-profiles --rounds 3 --output results/extended
python3 vulkan/report.py results
```

Run the shared and hybrid commands above in the same results directory for the complete comparison. The extended suite covers all main layouts outside the hybrid sweep. For the three captures the 512 B hybrid grant produces the same partition as the other two settings, so the driver times this setting alone. The root README reports Auto, Full and Copy timings on RTX 5060 Ti from the `large` suite. The shared and hybrid profiles explicitly request DAG traversal and bypass automatic route selection.

The driver writes per-trial CSV, independent medians and ranges, exact input lists, environment information, and skipped or failed conditions. Device numbering depends on the installed ICDs. On Linux, prefix the benchmark commands with `taskset -c <cpu>` to match the single-host-CPU timing setup. Use `--layout` to select individual inputs. See [VULKAN_BENCHMARKS.md](../VULKAN_BENCHMARKS.md) for the timings and measurement boundaries.
