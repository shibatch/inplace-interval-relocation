// Directed and seeded byte-oracle tests based on the relocation cases of PR #512.
#include "fixture.hpp"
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
              counts.scratch_writes == selected.staged_units() * 4 &&
              counts.peak_scratch == selected.peak_scratch_units() * 4 &&
              counts.movement_commands() <= selected.command_bound() &&
              counts.chain_dispatches == selected.program.chain_dispatches &&
              counts.dag_workers == selected.segments,
          "recorded movement counts disagree with schedule");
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
                        selected.lowering_reason == "open_paths_exceed_wave_limit";
  seen.logical_fallback |= selected.segments &&
                           selected.program.rejection == "program_logical_command_limit";
  scratch.mark_unused(counts.peak_scratch);
  gpu.execute(batch);
  fixture.verify();
  scratch.verify(counts.peak_scratch);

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

void directed(Device &gpu, Coverage &seen) {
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
  const std::array alternating{Move{{0, 0}, {1, 0}, 32768}, Move{{1, 0}, {0, 4}, 32768}};
  trial(gpu, alternating, two_backings,
        {.mode = Mode::waves, .scratch_bytes = 4096, .wave_limit = 1}, seen);
  const std::array independent{Move{{0, 0}, {0, 4}, 65536}, Move{{1, 256}, {1, 0}, 65536}};
  trial(gpu, independent, two_backings, {.scratch_bytes = 4096}, seen);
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
