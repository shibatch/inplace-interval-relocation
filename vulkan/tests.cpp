// Directed and seeded byte-oracle tests based on the relocation cases of PR #512.
#include "fixture.hpp"
#include "copy_regions.hpp"
#include "compressed_relocation_program.hpp"

#include <array>
#include <iostream>
#include <numeric>
#include <random>

using namespace relocation_vk;
using namespace relocation_vk::testing;

namespace {

struct Coverage {
  bool wave = false, cursor = false, snapshot = false, reuse = false;
  bool tile = false, chain = false, blocking = false, rejected = false, grouped_limit = false;
  bool wave_fallback = false, logical_fallback = false, mixed_paths = false;
};

void trial(Device &gpu, std::span<const Move> moves, std::span<const std::uint64_t> sizes,
           Options options, Coverage &seen) {
  Fixture fixture(gpu, moves, sizes);
  Scratch scratch(gpu, options.scratch_bytes);
  fixture.restore();
  const auto plan = gpu.plan(moves, fixture.backings());
  const auto shape = plan.shape();
  seen.mixed_paths |= shape.open_paths && shape.max_closed &&
      std::ranges::any_of(plan.moves, [](const auto &move) { return move.virtual_edge; });
  const auto selected = plan.choose_execution(options);
  if (selected.peak_scratch_units()) {
    auto short_slice = scratch.lease();
    short_slice.size = selected.peak_scratch_units() * 4 - 4;
    try {
      gpu.record(plan, selected, fixture.backings(), short_slice);
      throw std::logic_error("accepted short scratch");
    } catch (const std::invalid_argument &) {
    }
  }
  auto batch = gpu.record(plan, selected, fixture.backings(), scratch.lease());
  auto counts = batch.counts();
  check_budget(counts, plan.writes * 4, options);
  require(counts.managed_bytes == (plan.writes + selected.provisional) * 4 &&
              counts.scratch_writes <= selected.staged_units() * 4 &&
              counts.peak_scratch <= selected.peak_scratch_units() * 4 &&
              counts.movement_commands() <= selected.command_bound(),
          "recorded movements exceed the selected schedule");
  if (counts.cooperative)
    require(selected.prefer_bands && !counts.cycle_groups, "unexpected automatic recorder");
  else
    require(counts.scratch_writes == selected.staged_units() * 4 &&
                counts.peak_scratch == selected.peak_scratch_units() * 4 &&
                counts.chain_dispatches == selected.program.chain_dispatches &&
                counts.dag_workers == selected.segments,
            "standard recorder differs from schedule");
  require((counts.movement_commands() != 0) == (plan.writes != 0), "identity submitted movement");
  seen.wave |= !selected.waves.empty();
  seen.cursor |= selected.segments != 0 && selected.waves.empty();
  seen.snapshot |= selected.ordered() && selected.program.stages == 1;
  seen.reuse |= selected.ordered() && selected.program.stages > 1;
  seen.tile |= selected.tile_saves != 0;
  seen.chain |= counts.chain_dispatches != 0;
  seen.blocking |= selected.program.blocks != 0;
  seen.rejected |= !selected.program.rejection.empty();
  seen.grouped_limit |= selected.ordered() && selected.program.calls > schedule::max_commands;
  seen.wave_fallback |= selected.waves.empty() && selected.segments &&
                        selected.lowering_reason == "open_paths_exceed_region_limit";
  seen.logical_fallback |= selected.segments &&
                           selected.program.rejection == "program_logical_command_limit";
  scratch.mark_unused(counts.peak_scratch);
  gpu.execute(batch);
  fixture.verify();
  scratch.verify(counts.peak_scratch);

  for (CooperativeOptions config : {CooperativeOptions{32, 0}, CooperativeOptions{128, 4}}) {
    fixture.restore();
    auto grouped = gpu.record_cooperative(plan, selected, fixture.backings(), scratch.lease(), config);
    const auto stats = grouped.counts();
    check_budget(stats, plan.writes*4, options);
    require(stats.active_lanes <= stats.lane_slots && stats.scratch_writes <= selected.staged_units() * 4,
            "invalid cooperative counters");
    scratch.mark_unused(stats.peak_scratch);
    gpu.execute(grouped);
    fixture.verify();
    scratch.verify(stats.peak_scratch);
  }

  // Exercise multiple segments per lane as well as partially filled groups.
  const auto cap = plan.writes > 4096 ? 0u : 32u;
  const auto shared = gpu.shared_schedule(plan, cap);
  const auto maximum = cap ? cap : gpu.info().shared_bytes;
  require(shared.shared_words == std::min<std::uint64_t>(shared.longest, maximum / 4),
          "shared DAG capacity mismatch");
  fixture.restore();
  auto work = gpu.record(plan, shared, fixture.backings());
  const auto &traffic = work.counts();
  require(traffic.managed_bytes == plan.writes * 4 && !traffic.scratch_writes &&
              !traffic.peak_scratch && traffic.dispatches == (plan.writes != 0),
          "shared DAG must use unit WA with zero external scratch");
  gpu.execute(work);
  fixture.verify();

  const auto hybrid = gpu.hybrid_schedule(plan, options);
  fixture.restore();
  auto combined = gpu.record(plan, hybrid, fixture.backings(), scratch.lease());
  const auto &counts_hybrid = combined.counts();
  check_budget(counts_hybrid, plan.writes * 4, options);
  require(counts_hybrid.managed_bytes == plan.writes * 4 &&
              counts_hybrid.scratch_writes == hybrid.scratch * 4 &&
              counts_hybrid.peak_scratch == hybrid.scratch * 4 &&
              counts_hybrid.dispatches == hybrid.dag_dispatches(),
          "hybrid DAG boundary traffic mismatch");
  scratch.mark_unused(counts_hybrid.peak_scratch);
  gpu.execute(combined);
  fixture.verify();
  scratch.verify(counts_hybrid.peak_scratch);
}

std::vector<Move> swap(std::uint64_t left, std::uint64_t right) {
  return {{{0, 0}, {0, right}, left}, {{0, left}, {0, 0}, right}};
}

// Exercise both meanings of a chain returning to its first address.
// A sequential scratch write must feed the restore, whereas a rotation
// needs the original first word. Neither may read uninitialized scratch.
void cooperative_cases(Device &gpu) {
  // One vector tile plus a short tail, with either endpoint displaced.
  const std::array<std::uint64_t, 2> extents{4096, 4096};
  for (unsigned src : {0, 4})
    for (unsigned dst : {0, 8})
      for (unsigned tail : {0, 1, 2, 3}) {
        const unsigned words = 512 + tail;
        const std::array moves{Move{{0, src}, {1, dst}, 4 * words}};
        Fixture copy(gpu, moves, extents);
        copy.restore();
        const auto plan = gpu.plan(moves, copy.backings());
        const auto schedule = plan.choose_execution({});
        require(schedule.waves.size() == 1, "expected one reverse wave");
        auto work = gpu.record_cooperative(plan, schedule, copy.backings(), {}, {128, 0});
        const auto active = src || dst ? words : (words + 3) / 4;
        require(work.counts().active_lanes == active &&
                    work.counts().cooperative_groups == (active + 127) / 128,
                "incorrect reverse wave tile width");
        gpu.execute(work);
        copy.verify();
      }

  using Partition = CompressedRelocationPartition;
  const std::array<std::uint64_t, 1> sizes{2048};
  const auto transfer = [](std::size_t src, std::size_t dst, std::size_t bytes,
                           bool read, bool write) {
    return Partition::Transfer{Move{{0, src}, {0, dst}, bytes}, read, write};
  };
  const auto exchange = swap(256, 256);
  Fixture f(gpu, exchange, sizes);
  auto plan = gpu.plan(exchange, f.backings());
  Partition p;
  p.program.managed = plan.writes;
  p.program.saved = p.program.peak = 64;
  p.program.calls = 3;
  p.program.transfers = {transfer(0, 0, 256, false, true),
                         transfer(256, 0, 256, false, false),
                         transfer(0, 256, 256, true, false)};
  Scratch scratch(gpu, 256);
  for (unsigned stages : {1, 2}) {
    p.program.stages = stages;
    f.restore();
    auto work = gpu.record_cooperative(plan, p, f.backings(), scratch.lease(), {64, 0});
    require(work.counts().scratch_writes == (stages == 1 ? 256 : 0),
            "unexpected copy-chain scratch traffic");
    scratch.mark_unused(work.counts().peak_scratch);
    gpu.execute(work);
    f.verify();
    scratch.verify(work.counts().peak_scratch);
  }

  // A 257-word cycle with a partial last WG. Use only the resulting peak.
  const auto rotation = swap(1024, 4);
  Fixture ring(gpu, rotation, sizes);
  plan = gpu.plan(rotation, ring.backings());
  p.program.stages = 1;
  p.program.managed = p.program.saved = p.program.peak = 257;
  p.program.transfers = {transfer(0, 0, 1028, false, true),
                         transfer(0, 4, 1024, true, false),
                         transfer(1024, 0, 4, true, false)};
  for (unsigned lanes : {16, 32, 64, 128}) {
    const auto groups = 256 / (lanes*2) + 1;
    Scratch heads(gpu, groups*4);
    ring.restore();
    auto work = gpu.record_cooperative(plan, p, ring.backings(), heads.lease(), {lanes, 2});
    require(work.counts().cycle_groups == groups && work.counts().active_lanes == 129 &&
            work.counts().peak_scratch == groups*4 && work.counts().dispatches == 2,
            "incorrect cooperative cycle geometry");
    gpu.execute(work);
    ring.verify();
    heads.verify(groups*4);
  }
  try {
    gpu.record_cooperative(plan, p, ring.backings(), {}, {128, 2});
    throw std::logic_error("accepted missing external boundary words");
  } catch (const std::invalid_argument &) {
  }
}

void automatic_cases(Device &gpu) {
  const auto compare = [&](const std::vector<Move> &moves, std::uint64_t size,
                           std::uint64_t grant, bool expect_bands) {
    const std::array extents{size};
    Fixture fixture(gpu, moves, extents);
    Scratch scratch(gpu, grant);
    const auto plan = gpu.plan(moves, fixture.backings());
    for (bool enabled : {true, false}) {
      const auto schedule = plan.choose_execution({.scratch_bytes = grant, .automatic_bands = enabled});
      fixture.restore();
      auto work = gpu.record(plan, schedule, fixture.backings(), scratch.lease());
      const auto &counts = work.counts();
      require(schedule.prefer_bands == (enabled && expect_bands) &&
                  counts.cooperative == schedule.prefer_bands && !counts.cycle_groups,
              "incorrect automatic Bands selection");
      require(counts.peak_scratch <= schedule.peak_scratch_units() * 4 &&
                  counts.scratch_writes <= schedule.staged_units() * 4 &&
                  counts.movement_commands() <= schedule.command_bound(),
              "automatic recorder exceeded the schedule");
      scratch.mark_unused(counts.peak_scratch);
      gpu.execute(work);
      fixture.verify();
      scratch.verify(counts.peak_scratch);
    }
  };

  // The first wave splits the wide source into many surviving pieces.
  // Their neighbors retire in reverse order. Each group adds three copies.
  for (unsigned n : {21u, 22u}) {
    std::vector<Move> moves{{{0, 0}, {0, 256}, n * 8}};
    for (unsigned i = 0; i < n; ++i)
      moves.push_back({{0, 256 + 8 * i}, {0, 512 + 8 * (n - i - 1)}, 4});
    compare(moves, 1024, 0, n == 22);
  }
  compare({{{0, 0}, {0, 256}, 65536}}, 65536 + 256, 0, true);
  compare({{{0, 0}, {0, 256}, 65536}}, 65536 + 256, 4096, false);

  // A many-chain Reuse program and the same permutation with enough
  // scratch to use a one-stage snapshot.
  std::mt19937 rng(42);
  std::vector<Move> moves;
  unsigned at = 0;
  for (unsigned i = 0; i < 128; ++i) {
    const unsigned bytes = 4 * (1 + rng() % 512);
    moves.push_back({{0, at}, {}, bytes});
    at += bytes;
  }
  unsigned dst = 0;
  for (unsigned i = 0; i < 128; ++i) {
    auto &move = moves[(37 * i + 3) % 128];
    move.destination = {0, dst};
    dst += move.bytes;
  }
  compare(moves, at, 4096, true);
  compare(moves, at, 65536, false);
}

// Check the same region builder used by the recorder without allocating
// multi-GiB buffers on small devices or software Vulkan implementations.
void large_copy_regions() {
  constexpr vk::DeviceSize limit = 2ull << 30;
  for (bool anv : {false, true}) {
    for (auto bytes : {limit - 4, limit, limit + 4, limit + 16, 2 * limit - 16,
                       2 * limit, 2 * limit + 12, 3 * limit + 20}) {
      const vk::BufferCopy copy(132, 2 * limit + 256, bytes);
      std::vector<vk::BufferCopy> regions;
      const bool tail = detail::copy_regions(copy, anv, CopyTail::regions, regions);
      require(tail == (bytes % 16 != 0), "incorrect large copy tail");
      const auto bulk = bytes - bytes % 16;
      if (!anv)
        require(regions.size() == (bulk + limit - 1) / limit + tail,
                "unexpected number of large copy regions");
      vk::DeviceSize offset = 0;
      for (const auto &region : regions) {
        require(region.srcOffset == copy.srcOffset + offset &&
                    region.dstOffset == copy.dstOffset + offset &&
                    region.size && region.size <= limit &&
                    (offset == bulk ? region.size == bytes % 16 : region.size % 16 == 0),
                "invalid large copy region");
        offset += region.size;
      }
      require(offset == bytes, "large copy changed the transfer size");
    }
  }
}

void directed(Device &gpu, Coverage &seen) {
  cooperative_cases(gpu);
  automatic_cases(gpu);
  // Mix wide direct cycles with scalar cycles in the same dispatch. Check
  // the exact vector threshold, a partial last WG and an unaligned width.
  constexpr std::uint64_t width = 256 * 1024;
  const std::array<std::uint64_t, 1> wide{4 * width};
  for (auto bytes : {width, width + 16, width + 4}) {
    auto cycles = swap(bytes, bytes);
    const auto start = 3 * width + 4;
    cycles.push_back({{0, start}, {0, start + 20}, 20});
    cycles.push_back({{0, start + 20}, {0, start}, 20});
    Fixture fixture(gpu, cycles, wide);
    const auto plan = gpu.plan(cycles, fixture.backings());
    const auto schedule = plan.choose_execution({.mode = Mode::dag});
    fixture.restore();
    auto direct = gpu.record(plan, schedule, fixture.backings());
    gpu.execute(direct);
    fixture.verify();
    fixture.restore();
    auto bands = gpu.record_cooperative(plan, schedule, fixture.backings(), {}, {128, 0});
    const auto active = bytes / (bytes % 16 ? 4 : 16) + 5;
    require(bands.counts().active_lanes == active, "incorrect cycle vector width");
    gpu.execute(bands);
    fixture.verify();
  }
  const auto equal = swap(width, width);
  Fixture aligned(gpu, equal, wide);
  Scratch temp(gpu, width);
  aligned.restore();
  auto rotate_wide = gpu.record_rotation(equal, aligned.backings(), temp.lease());
  gpu.execute(rotate_wide);
  aligned.verify();
  const std::array triple{Move{{0, 0}, {0, width}, width}, Move{{0, width}, {0, 2 * width}, width},
                          Move{{0, 2 * width}, {0, 0}, width}};
  Fixture chain(gpu, triple, wide);
  const auto chain_plan = gpu.plan(triple, chain.backings());
  const auto snapshot = chain_plan.choose_execution({.mode = Mode::snapshot, .scratch_bytes = width});
  chain.restore();
  auto ordered = gpu.record(chain_plan, snapshot, chain.backings(), temp.lease());
  require(ordered.counts().chain_dispatches != 0, "expected a wide ordered chain");
  gpu.execute(ordered);
  chain.verify();
  temp.verify(ordered.counts().peak_scratch);

  for (auto delta : {256u, 260u, 256u * 1024}) {
    for (auto move : {Move{{0, 0}, {0, delta}, 2 * width}, Move{{0, delta}, {0, 0}, 2 * width}}) {
      const std::array shifts{move};
      Fixture shifted(gpu, shifts, wide);
      const auto shift = gpu.plan(shifts, shifted.backings());
      const auto schedule = shift.choose_execution({.scratch_bytes = width});
      shifted.restore();
      auto work = gpu.record(shift, schedule, shifted.backings(), temp.lease());
      temp.mark_unused(work.counts().peak_scratch);
      gpu.execute(work);
      shifted.verify();
      temp.verify(work.counts().peak_scratch);
      shifted.restore();
      const auto no_scratch = shift.choose_execution({});
      auto streaming = gpu.record_cooperative(shift, no_scratch, shifted.backings(), {}, {128, 0});
      gpu.execute(streaming);
      shifted.verify();
    }
  }
  const std::array<std::uint64_t, 2> small{4096, 4096};
  const std::array mixed{Move{{0, 0}, {1, 0}, 16}, Move{{1, 0}, {0, 4}, 16},
                         Move{{0, 24}, {1, 64}, 40}, Move{{1, 64}, {0, 24}, 40},
                         Move{{0, 80}, {0, 80}, 4}};
  Fixture mixed_fixture(gpu, mixed, small);
  const auto mixed_plan = gpu.plan(mixed, mixed_fixture.backings());
  const auto automatic = mixed_plan.choose_execution({});
  require(!automatic.waves.empty() && automatic.wave_units == 8 && automatic.segments,
          "automatic execution should combine open-path waves with closed-cycle traversal");
  const std::array identity{Move{{0, 32}, {0, 32}, 12}};
  const std::array touching{Move{{0, 0}, {0, 4}, 4}};
  const std::array out_of_bounds{Move{{0, 4092}, {0, 0}, 8}};
  const std::array misaligned{Move{{0, 1}, {0, 4}, 4}};
  const std::array overlap{Move{{0, 0}, {0, 0}, 16}, Move{{0, 8}, {0, 24}, 16}};
  Fixture check(gpu, identity, small);
  for (auto invalid : {std::span<const Move>(out_of_bounds), std::span<const Move>(misaligned),
                       std::span<const Move>(overlap)}) {
    try {
      gpu.plan(invalid, check.backings());
      throw std::logic_error("accepted invalid Vulkan relocation input");
    } catch (const std::invalid_argument &) {
    }
  }
  for (std::uint64_t cap : {1000u, 1250u, 2000u}) {
    Options options{.scratch_bytes = 256, .write_numerator = cap, .write_denominator = 1000};
    trial(gpu, mixed, small, options, seen);
    options.scratch_bytes = 0;
    trial(gpu, mixed, small, options, seen);
  }
  trial(gpu, {}, small, {}, seen);
  trial(gpu, identity, small, {}, seen);
  trial(gpu, touching, small, {}, seen);
  const std::array<std::uint64_t, 1> large{48 * 1024 * 4};
  for (const auto shift : {Move{{0, 16}, {0, 20}, 65536},
                           Move{{0, 20}, {0, 16}, 65536}}) {
    const std::array moves{shift};
    trial(gpu, moves, large, {.scratch_bytes = 4096}, seen);
    trial(gpu, moves, large, {.scratch_bytes = 4096, .write_numerator = 1}, seen);
  }
  for (const auto &moves : {swap(356, 576), swap(16384, 16380), swap(65536, 65532)}) {
    trial(gpu, moves, large, {.mode = Mode::dag, .scratch_bytes = 0}, seen);
    trial(gpu, moves, large, {.mode = Mode::snapshot, .scratch_bytes = 4096}, seen);
    trial(gpu, moves, large, {.mode = Mode::reuse, .scratch_bytes = 4096}, seen);
  }
  // The same two-word shared array can require different pipelines. The
  // last dispatch has more paths than the recorder's 65,535-group limit.
  for (auto groups : {1u, 128u, 65536u}) {
    const std::array<std::uint64_t, 1> bytes{8ull * groups};
    trial(gpu, swap(4 * groups, 4 * groups), bytes, {}, seen);
  }
  // One long closed cycle. Each workgroup needs exactly one external word.
  const auto single = swap(65536, 65532);
  Fixture cycle(gpu, single, large);
  const auto cycle_plan = gpu.plan(single, cycle.backings());
  for (auto grant : {32u, 512u, 4096u}) {
    const Options options{.scratch_bytes = grant};
    const auto partition = gpu.hybrid_schedule(cycle_plan, options);
    require(partition.segments == grant / 4 && partition.scratch == grant / 4 &&
                partition.shared_words == std::min<std::uint64_t>(128, partition.span),
            "wrong hybrid cycle partition");
    trial(gpu, single, large, options, seen);
  }
  const auto unit_wa = gpu.hybrid_schedule(cycle_plan, {.scratch_bytes = 512, .write_numerator = 1});
  require(unit_wa.segments == 1 && !unit_wa.scratch && unit_wa.shared_words == 128,
          "unit WA should keep one workgroup for a cycle");
  const auto command_limit = swap(8193 * 4, 8194 * 4);
  trial(gpu, command_limit, large, {.scratch_bytes = 4}, seen);
  trial(gpu, command_limit, large, {.scratch_bytes = 4, .logical_command_limit = true}, seen);
  const std::array<std::uint64_t, 2> two_backings{65792, 65792};
  // A single open path alternates between backings. Each wave can peel
  // exactly one word. Exercise copy and dispatch splits with live dependencies.
  for (unsigned n : {1023u, 1024u, 1025u, 2049u}) {
    const std::array alternating{Move{{0, 0}, {1, 0}, 4 * ((n + 1) / 2)},
                                 Move{{1, 0}, {0, 4}, 4 * (n / 2)}};
    Fixture path(gpu, alternating, two_backings);
    const auto plan = gpu.plan(alternating, path.backings());
    const auto waves = plan.choose_execution({});
    require(waves.waves.size() == n, "unexpected wave truncation");
    for (bool cooperative : {false, true}) {
      path.restore();
      auto batch = cooperative ? gpu.record_cooperative(plan, waves, path.backings())
                               : gpu.record(plan, waves, path.backings());
      const auto &counts = batch.counts();
      require((cooperative ? counts.dispatches : counts.copy_commands) == n &&
                  counts.submissions == (n + 1023) / 1024, "incorrect submission split");
      const auto elapsed = gpu.execute(batch);
      require(elapsed.has_value() == (gpu.info().timestamp_bits != 0), "missing batch timestamp");
      path.verify();
      try {
        gpu.execute(batch);
        throw std::logic_error("resubmitted a one-time batch");
      } catch (const std::invalid_argument &) {
      }
    }
  }
  const std::array alternating{Move{{0, 0}, {1, 0}, 32772}, Move{{1, 0}, {0, 4}, 32772}};
  trial(gpu, alternating, two_backings, {.mode = Mode::waves, .scratch_bytes = 4096}, seen);
  const std::array independent{Move{{0, 0}, {0, 4}, 65536}, Move{{1, 256}, {1, 0}, 65536}};
  trial(gpu, independent, two_backings, {.scratch_bytes = 4096}, seen);
  {
    Fixture source(gpu, independent, two_backings);
    const auto bytes = two_backings[0] + two_backings[1];
    Scratch destination(gpu, bytes);
    source.restore();
    auto short_slice = destination.lease();
    short_slice.size -= 4;
    try {
      gpu.record_copy(source.backings(), short_slice);
      throw std::logic_error("accepted an undersized copy destination");
    } catch (const std::invalid_argument &) {
    }
    auto raw = gpu.record_copy(source.backings(), destination.lease());
    require(raw.counts().scratch_writes == bytes && !raw.counts().managed_bytes &&
                raw.counts().logical_transfers == 2, "raw copy traffic mismatch");
    gpu.execute(raw);
    source.verify(destination.lease());
    destination.verify(bytes);
  }
  // Two independent copies can share one command. Both need tails,
  // as does the first pass of Full. Exercise nonzero slice and move offsets.
  {
    const std::array moves{Move{{0, 0}, {0, 96}, 20}, Move{{0, 32}, {0, 128}, 28}};
    const std::array<std::uint64_t, 1> extents{156};
    Fixture source(gpu, moves, extents);
    Scratch scratch(gpu, extents.front());
    const auto plan = gpu.plan(moves, source.backings());
    const auto waves = plan.choose_execution({.mode = Mode::waves});
    for (int method = 0; method < 3; ++method) {
      source.restore();
      scratch.mark_unused(0);
      auto batch = method == 0 ? gpu.record(plan, waves, source.backings()) :
                   method == 1 ? gpu.record_full(moves, source.backings(), scratch.lease()) :
                                 gpu.record_copy(source.backings(), scratch.lease());
      const auto &counts = batch.counts();
      const auto transfers = method == 0 ? 2u : method == 1 ? 3u : 1u;
      require(counts.logical_transfers == transfers && counts.copy_regions == 2 * transfers &&
                  counts.copy_commands <= transfers && counts.submissions == 1 &&
                  counts.managed_bytes == (method == 2 ? 0u : 48u) &&
                  counts.scratch_writes == (method == 0 ? 0u : extents.front()),
              "unexpected default copy-tail accounting");
      gpu.execute(batch);
      source.verify(method == 2 ? scratch.lease() : Slice{});
      scratch.verify(counts.peak_scratch);
    }
  }
  for (std::uint64_t bytes : {4, 16, 20, 24, 28, 32}) {
    Fixture source(gpu, {}, std::array{bytes});
    source.restore();
    for (auto mode : {CopyTail::keep, CopyTail::regions, CopyTail::commands}) {
      Scratch destination(gpu, bytes);
      destination.mark_unused(0);
      auto raw = gpu.record_copy(source.backings(), destination.lease(), mode);
      const bool split = mode != CopyTail::keep && bytes > 16 && bytes % 16;
      require(raw.counts().copy_regions == (split ? 2u : 1u) &&
                  raw.counts().copy_commands == (split && mode == CopyTail::commands ? 2u : 1u) &&
                  raw.counts().scratch_writes == bytes && raw.counts().logical_transfers == 1,
              "copy tail encoding mismatch");
      gpu.execute(raw);
      source.verify(destination.lease());
      destination.verify(bytes);
    }
  }
  const auto rotation = swap(3072, 3080);
  Fixture fixture(gpu, rotation, large);
  Scratch full(gpu, large.front());
  Scratch tiled(gpu, 4096);
  fixture.restore();
  auto copy = gpu.record_full(rotation, fixture.backings(), full.lease());
  require(copy.counts().scratch_writes == large.front() && copy.counts().managed_bytes == 6152,
          "full snapshot traffic mismatch");
  gpu.execute(copy);
  fixture.verify();
  full.verify(copy.counts().peak_scratch);
  fixture.restore();
  auto rotate = gpu.record_rotation(rotation, fixture.backings(), tiled.lease());
  tiled.mark_unused(rotate.counts().peak_scratch);
  gpu.execute(rotate);
  fixture.verify();
  tiled.verify(rotate.counts().peak_scratch);
}

void random_cases(Device &gpu, Coverage &seen) {
  constexpr std::array<std::uint64_t, 2> sizes{32768, 32768};
  for (auto seed : {20261226u, 20261227u, 512u}) {
    std::mt19937_64 rng(seed);
    const auto pick = [&](auto a, auto b) {
      return std::uniform_int_distribution<std::uint32_t>(a, b)(rng);
    };
    for (int round = 0; round < 32; ++round) {
      const auto count = pick(2, 16), unit = 4u << pick(0, 4);
      std::vector<Move> moves;
      std::array<std::uint64_t, 2> at{4 * pick(0, 32), 4 * pick(0, 32)};
      for (std::uint32_t i = 0; i < count; ++i) {
        const auto backing = pick(0, 1), bytes = pick(1, 24) * unit;
        moves.push_back({{backing, at[backing]}, {}, bytes});
        at[backing] += bytes;
      }
      std::ranges::shuffle(moves, rng);
      at = {0, 0};
      for (auto &m : moves) {
        const auto backing = pick(0, 1);
        m.destination = {backing, at[backing]};
        at[backing] += m.bytes;
      }
      if (round & 1)
        moves.resize(pick(1, count - 1));
      const auto cap = pick(1000, 2000);
      try {
        trial(gpu, moves, sizes, {.scratch_bytes = 4 * pick(0, 1024),
                                 .write_numerator = cap, .write_denominator = 1000}, seen);
      } catch (const std::exception &err) {
        throw std::runtime_error("seed " + std::to_string(seed) + ", round " +
                                 std::to_string(round) + ": " + err.what());
      }
    }
  }
}

} // namespace

int main(int argc, char **argv) {
  try {
    Device gpu(argc > 1 ? static_cast<std::uint32_t>(std::stoul(argv[1])) : 0);
    large_copy_regions();
    Coverage seen;
    directed(gpu, seen);
    random_cases(gpu, seen);
    require(seen.wave && seen.cursor && seen.tile && seen.snapshot && seen.reuse &&
            seen.chain && seen.blocking && seen.rejected && seen.grouped_limit &&
            seen.wave_fallback && seen.logical_fallback && seen.mixed_paths,
            "missing Vulkan schedule coverage");
    std::cout << gpu.info().name << " passed directed cases and 96 seeded layouts\n";
  } catch (const std::exception &err) {
    std::cerr << err.what() << '\n';
    return 1;
  }
}
