#include "fixture.hpp"

#include <charconv>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <optional>
#include <string_view>

using namespace relocation_vk;
using namespace relocation_vk::testing;

namespace {
using Clock = std::chrono::steady_clock;

struct Profile {
  std::string name;
  Options options;
  bool full = false, copy = false, rotate = false, shared = false;
  std::optional<CooperativeOptions> cooperative;
  bool unavailable = false;
};

std::uint64_t number(std::string_view text) {
  std::uint64_t value = 0;
  const auto [end, err] = std::from_chars(text.data(), text.data() + text.size(), value);
  if (err != std::errc{} || end != text.data() + text.size())
    throw std::invalid_argument("expected an unsigned profile argument");
  return value;
}

Profile profile(std::string_view text) {
  const auto a = text.find(':');
  const auto b = a == text.npos ? text.npos : text.find(':', a + 1);
  if (b == text.npos)
    throw std::invalid_argument("expected mode:grant-bytes:wa-thousandths");
  Profile p;
  p.name = text.substr(0, a);
  p.options.scratch_bytes = number(text.substr(a + 1, b - a - 1));
  p.options.write_numerator = number(text.substr(b + 1));
  p.options.write_denominator = 1000;
  if (p.name != "auto")
    p.options.automatic_bands = false;
  if (p.options.scratch_bytes % 4 || p.options.write_numerator < 1000)
    throw std::invalid_argument("scratch must be word aligned and amplification at least 1.000");
  if (p.name.starts_with("coop")) {
    auto &config = p.cooperative.emplace();
    if (p.name == "coop-bands")
      config.words_per_lane = 0;
    else if (p.name == "coop-dag")
      p.options.mode = Mode::dag;
    else if (p.name == "coop-waves")
      p.options.mode = Mode::waves;
    else if (p.name == "coop-snapshot")
      p.options.mode = Mode::snapshot;
    else if (p.name == "coop-reuse")
      p.options.mode = Mode::reuse;
    else if (p.name != "coop") {
      const auto split = p.name.find('x');
      if (split == std::string::npos)
        throw std::invalid_argument("expected coopLANESxWORDS");
      const auto lanes = number(p.name.substr(4, split-4)), depth = number(p.name.substr(split+1));
      if (lanes > 128 || depth > 128)
        throw std::invalid_argument("invalid cooperative configuration");
      config = {std::uint32_t(lanes), std::uint32_t(depth)};
    }
  } else if (p.name == "hybrid")
    p.options.mode = Mode::dag;
  else if (p.name == "shared")
    p.shared = true;
  else if (p.name == "dag")
    p.options.mode = Mode::dag;
  else if (p.name == "snapshot")
    p.options.mode = Mode::snapshot;
  else if (p.name == "reuse")
    p.options.mode = Mode::reuse;
  else if (p.name == "waves")
    p.options.mode = Mode::waves;
  else if (p.name == "copy" || p.name == "copy-regions" || p.name == "copy-commands")
    p.copy = true;
  else if (p.name == "full")
    p.full = true;
  else if (p.name == "rotate")
    p.rotate = true;
  else if (p.name == "fixed")
    p.options.fixed_checkpoints = true;
  else if (p.name == "no-chain")
    p.options.chain_dispatch = false;
  else if (p.name == "no-block")
    p.options.repeat_blocking = false;
  else if (p.name == "no-boundary")
    p.options.boundary_staging = false;
  else if (p.name == "logical-limit")
    p.options.logical_command_limit = true;
  else if (p.name != "auto" && p.name != "standard")
    throw std::invalid_argument("unknown Vulkan benchmark profile");
  return p;
}

std::string csv(std::string_view str) {
  std::string value = "\"";
  for (char ch : str) {
    value += ch;
    if (ch == '"')
      value += ch;
  }
  return value + '"';
}

double ms(Clock::time_point start, Clock::time_point end) {
  return std::chrono::duration<double, std::milli>(end - start).count();
}

std::string_view actual(const CompressedRelocationPartition &p) {
  if (p.shared_words)
    return p.scratch ? "hybrid" : "shared";
  if (p.ordered())
    return p.program.stages > 1 ? "reuse" : "snapshot";
  if (!p.waves.empty())
    return p.segments ? "waves+dag" : "waves";
  return "dag";
}

void skip(const std::string &case_name, unsigned trial, const Profile &p,
          std::string_view reason) {
  std::cout << csv(case_name) << ',' << csv(p.name) << ',' << trial << ",skipped,,"
            << csv(reason) << ',' << p.options.scratch_bytes << ','
            << p.options.write_numerator;
  for (int field = 8; field < 41; ++field)
    std::cout << ',';
  std::cout << '\n' << std::flush;
}

void benchmark(Device &gpu, std::string name, unsigned rounds, std::vector<Profile> profiles) {
  std::size_t count;
  if (!(std::cin >> count) || count > 1000000)
    throw std::invalid_argument("invalid Vulkan fixture record count");
  std::vector<Move> moves(count);
  std::vector<std::uint64_t> extents;
  std::uint64_t volume = 0;
  for (auto &m : moves) {
    if (!(std::cin >> m.source.buffer_id >> m.source.byte_offset >>
          m.destination.buffer_id >> m.destination.byte_offset >> m.bytes))
      throw std::invalid_argument("truncated Vulkan fixture");
    for (const auto at : {m.source, m.destination}) {
      if (at.buffer_id > 1023)
        throw std::invalid_argument("benchmark fixture uses dense backing IDs");
      extents.resize(std::max(extents.size(), std::size_t(at.buffer_id) + 1));
      extents[at.buffer_id] = std::max(extents[at.buffer_id],
          checked::add(at.byte_offset, static_cast<std::uint64_t>(m.bytes)));
    }
    if (m.source != m.destination)
      volume = checked::add(volume, static_cast<std::uint64_t>(m.bytes));
  }
  if (extents.empty() || !volume)
    throw std::invalid_argument("empty Vulkan performance fixture");
  Fixture fixture(gpu, moves, extents);
  std::cout << "case,profile,trial,status,route,reason,grant_bytes,wa_milli,"
               "plan_ms,schedule_ms,record_ms,gpu_ms,total_ms,moved_bytes,managed_bytes,scratch_writes,"
               "managed_wa,total_wa,peak_scratch,logical_transfers,copy_commands,copy_regions,dispatches,"
               "barriers,movement_commands,dag_workers,metadata_bytes,chain_dispatches,"
               "waves,ordered_calls,blocked_repeats,command_bound,shared_bytes_per_group,rotations,rotation_batches,"
               "cycle_groups,cooperative_groups,active_lanes,lane_slots,submissions,recorder\n";
  const auto full = std::accumulate(extents.begin(), extents.end(), std::uint64_t{});
  for (unsigned trial = 0; trial <= rounds; ++trial) {
    for (std::size_t i = 0; i < profiles.size(); ++i) {
      auto &profile = profiles[(i + trial) % profiles.size()];
      if (profile.unavailable)
        continue;
      const auto &options = profile.options;
      const bool snapshot = profile.full || profile.copy;
      const auto capacity = snapshot ? full : options.scratch_bytes;
      if (!profile.shared && (capacity > gpu.info().device_heap_bytes ||
                              full > gpu.info().device_heap_bytes - capacity)) {
        skip(name, trial, profile, "combined backing and scratch exceed the device-local heap");
        profile.unavailable = true;
        continue;
      }
      try {
        const auto external = profile.shared ? 0 : capacity;
        Scratch scratch(gpu, external);
        fixture.restore();
        const auto tail = profile.name == "copy-regions" ? CopyTail::regions :
                          profile.name == "copy-commands" ? CopyTail::commands : CopyTail::keep;
        const auto start = Clock::now();
        const auto plan = snapshot || profile.rotate ? CompressedRelocation{} :
                         gpu.plan(moves, fixture.backings());
        const auto reduced = Clock::now();
        const auto selected = snapshot || profile.rotate ? CompressedRelocationPartition{} :
                             profile.shared ? gpu.shared_schedule(plan, capacity) :
                             profile.name == "hybrid" ? gpu.hybrid_schedule(plan, options) :
                             plan.choose_execution(options);
        const auto scheduled = Clock::now();
        // Guard restoration is outside the timed section. The initial begin
        // and end guards were written by Scratch before the timer started.
        auto batch = profile.copy ? gpu.record_copy(fixture.backings(), scratch.lease(), tail) :
                     profile.full ? gpu.record_full(moves, fixture.backings(), scratch.lease()) :
                     profile.rotate ? gpu.record_rotation(moves, fixture.backings(), scratch.lease()) :
                     profile.cooperative ? gpu.record_cooperative(plan, selected, fixture.backings(),
                                                                   scratch.lease(), *profile.cooperative) :
                     gpu.record(plan, selected, fixture.backings(), scratch.lease());
        const auto recorded = Clock::now();
        const auto elapsed_gpu = gpu.execute(batch);
        const auto finished = batch.completed_at();
        const auto &counts = batch.counts();
        if (!snapshot)
          check_budget(counts, volume, options);
        if (counts.cooperative)
          require(counts.scratch_writes <= selected.staged_units()*4 &&
                      counts.managed_bytes == (plan.writes + selected.provisional)*4,
                  "invalid cooperative traffic");
        else if (!snapshot && !profile.rotate)
          require(counts.peak_scratch == selected.peak_scratch_units() * 4 &&
                      counts.scratch_writes == selected.staged_units() * 4 &&
                      counts.managed_bytes == (plan.writes + selected.provisional) * 4,
                  "Vulkan benchmark counters disagree with the selected schedule");
        if (snapshot)
          require(counts.peak_scratch == full && counts.scratch_writes == full &&
                      counts.managed_bytes == (profile.copy ? 0 : volume),
                  "invalid snapshot traffic");
        fixture.verify(profile.copy ? scratch.lease() : Slice{});
        scratch.verify(external); // The focused tests also verify the unused portion inside the grant.
        // Report the largest declared shared array footprint among movement
        // shaders. The cooperative kernel has 129 addresses and 128 heads.
        std::uint64_t shared_bytes = 4 * selected.shared_words;
        if (counts.cooperative_groups && (selected.waves.empty() || counts.rotations || selected.program.calls))
          shared_bytes = 129 * sizeof(std::uint64_t) + 128 * sizeof(std::uint32_t);
        if (counts.cooperative && counts.dag_workers)
          shared_bytes = std::max(shared_bytes, 4 * std::min<std::uint64_t>(128, selected.span));
        if (profile.rotate || selected.overlap_moves || selected.tile_saves ||
            std::ranges::any_of(selected.program.transfers, [](const auto &t) { return t.overlapping(); }))
          shared_bytes = 8192;
        const auto route = snapshot ? profile.name : profile.rotate ? "rotate" : actual(selected);
        std::string_view reason = selected.program.rejection;
        if (reason.empty())
          reason = selected.fallback_reason.empty() ? selected.lowering_reason : selected.fallback_reason;
        std::cout << csv(name) << ',' << csv(profile.name) << ',' << trial << ",ok,"
                  << csv(route) << ',' << csv(reason) << ',' << capacity << ','
                  << (snapshot ? 0 : options.write_numerator) << ','
                  << std::fixed << std::setprecision(6)
                  << (snapshot || profile.rotate ? 0 : ms(start, reduced)) << ','
                  << (snapshot || profile.rotate ? 0 : ms(reduced, scheduled)) << ','
                  << ms(scheduled, recorded) << ',';
        if (elapsed_gpu)
          std::cout << *elapsed_gpu;
        std::cout << ',' << ms(start, finished) << ',' << volume << ',' << counts.managed_bytes
                  << ',' << counts.scratch_writes << ','
                  << static_cast<double>(counts.managed_bytes) / volume << ','
                  << (static_cast<double>(counts.managed_bytes) + counts.scratch_writes) / volume
                  << ',' << counts.peak_scratch << ',' << counts.logical_transfers << ','
                  << counts.copy_commands << ',' << counts.copy_regions << ',' << counts.dispatches << ','
                  << counts.barriers << ',' << counts.movement_commands() << ',' << counts.dag_workers << ','
                  << counts.metadata_bytes << ',' << counts.chain_dispatches << ','
                  << selected.waves.size() << ',' << selected.program.calls << ',' << selected.program.blocks << ','
                  << selected.command_bound() << ',' << shared_bytes
                  << ',' << counts.rotations << ',' << counts.rotation_batches << ',' << counts.cycle_groups
                  << ',' << counts.cooperative_groups << ',' << counts.active_lanes << ',' << counts.lane_slots << ',' << counts.submissions
                  << ',' << (counts.cooperative ? (profile.cooperative ? "cooperative" : "bands") : "standard") << '\n' << std::flush;
      } catch (const vk::OutOfDeviceMemoryError &err) {
        skip(name, trial, profile, err.what());
        profile.unavailable = true;
      } catch (const std::length_error &err) {
        skip(name, trial, profile, err.what());
        profile.unavailable = true;
      }
    }
  }
}
} // namespace

int main(int argc, char **argv) {
  try {
    if (argc == 2 && std::string_view(argv[1]) == "--list") {
      std::uint32_t i = 0;
      for (const auto &name : Device::devices())
        std::cout << i++ << '\t' << name << '\n';
      return 0;
    }
    if (argc < 5)
      throw std::invalid_argument("usage: relocation_vk_bench DEVICE ROUNDS CASE MODE:SCRATCH:WA [...]");
    Device gpu(static_cast<std::uint32_t>(number(argv[1])));
    const auto rounds = number(argv[2]);
    if (rounds > 1000)
      throw std::invalid_argument("benchmark round count is too large");
    std::cerr << gpu.info().name << " / " << gpu.info().driver << ' ' << gpu.info().driver_info
              << " / Vulkan " << VK_API_VERSION_MAJOR(gpu.info().api_version) << '.'
              << VK_API_VERSION_MINOR(gpu.info().api_version) << '.' << VK_API_VERSION_PATCH(gpu.info().api_version)
              << " / timestamp bits " << gpu.info().timestamp_bits << '\n';
    std::vector<Profile> profiles;
    for (int i = 4; i < argc; ++i)
      profiles.push_back(profile(argv[i]));
    benchmark(gpu, argv[3], static_cast<unsigned>(rounds), std::move(profiles));
  } catch (const std::exception &err) {
    std::cerr << err.what() << '\n';
    return 1;
  }
}
