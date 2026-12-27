// Derived from Vulformer PR #512 (Boost Software License 1.0).
#pragma once

#include "ranges.hpp"

#include <algorithm>
#include <optional>
#include <string_view>

namespace relocation_vk {

enum class Mode { automatic, dag, snapshot, reuse, waves };

struct Options {
  Mode mode = Mode::automatic;
  std::uint64_t scratch_bytes = 0, write_numerator = 2, write_denominator = 1;
  // Zero uses the open-volume-dependent bound from PR #512.
  std::uint32_t wave_limit = 0;
  bool fixed_checkpoints = false, chain_dispatch = true, repeat_blocking = true;
  bool boundary_staging = true, logical_command_limit = false;
};

struct CompressedRelocationPartition {
  struct RunSummary {
    std::uint64_t prefix = 0, suffix = 0, cuts = 0, longest = 0, span = 0;
  };
  std::vector<RunSummary> runs;
  struct Transfer : Move {
    bool source_is_scratch = false, destination_is_scratch = false;
    // Length of the proved chain at its first transfer. No new chain
    // decision is made during argument recording.
    std::uint8_t chain_length = 1;
    std::uint64_t tile_words = 0;
    bool overlapping() const noexcept {
      const auto low = std::min(source.byte_offset, destination.byte_offset);
      const auto high = std::max(source.byte_offset, destination.byte_offset);
      return !source_is_scratch && !destination_is_scratch &&
             source.buffer_id == destination.buffer_id && high - low < bytes;
    }
  };
  // An ordered schedule has no DAG workers. Its counts describe the whole
  // program before expansion. Rejected candidates never retain transfers.
  struct Program {
    std::vector<Transfer> transfers;
    std::string_view rejection;
    std::uint64_t calls = 0, managed = 0, saved = 0, peak = 0;
    std::size_t stages = 0, instructions = 0, blocks = 0;
    std::size_t chained_regions = 0, chain_dispatches = 0;
  };
  Program program;
  // Moves in a wave are independent except for a move's own source and
  // destination. The waves run from the terminal destinations backwards.
  std::vector<std::vector<Transfer>> waves;
  std::string_view lowering_reason, fallback_reason;
  std::uint64_t wave_units = 0, overlap_units = 0;
  std::uint64_t tile_saves = 0, tile_peak = 0;
  std::size_t wave_intersections = 0, copy_regions = 0, wave_pairs = 0, overlap_moves = 0;
  std::size_t move_dispatches = 0;
  std::uint64_t provisional = 0;
  // Charge the frozen chains, both phases of tiled Moves and any DAG.
  // Driver-specific grouping of independent copies can only lower this.
  std::size_t dag_dispatches() const noexcept {
    return segments ? (scratch ? 2 : 1) : 0;
  }
  std::size_t command_bound() const noexcept {
    return copy_regions - program.chained_regions + program.chain_dispatches +
           move_dispatches + dag_dispatches();
  }
  bool ordered() const noexcept { return !program.transfers.empty(); }
  std::uint64_t staged_units() const noexcept { return scratch + program.saved + tile_saves; }
  std::uint64_t extra_write_units() const noexcept { return staged_units() + provisional; }
  std::uint64_t peak_scratch_units() const noexcept {
    return std::max(scratch, program.peak + tile_peak);
  }
  std::uint32_t shared_words = 0;
  bool closed_only = false;
  std::uint64_t limit = 1, scratch = 0, segments = 0, longest = 0, span = 0;
};

// Values in the DAG are transfer units. The buffer map converts logical
// addresses to the original byte coordinates without moving any payload.
struct CompressedRelocation {
  using Index = std::uint64_t;
  enum class Kind : Index { Leaf, Concat, Repeat };
  struct Move {
    Index source, destination, length;
    bool virtual_edge;
  };
  struct Node {
    Kind kind;
    Index left, right, offset;
    std::int64_t stride;
    Index count, edges, writes, virtuals;
  };
  struct Group {
    Index width, root;
  };
  struct Backing {
    Index origin;
    std::uint32_t buffer_id;
  };
  using Partition = CompressedRelocationPartition;
  using RunSummary = CompressedRelocationPartition::RunSummary;
  struct Segment {
    Index root, offset, rank, length;
    std::optional<Index> scratch;
  };

  std::vector<Move> moves;
  std::vector<Node> nodes;
  std::vector<Group> groups;
  std::vector<Backing> backings;
  Index unit = 0, writes = 0;

  Location location(Index address) const;
  Move edge_at(Index root, Index offset, Index rank) const;
  Index virtual_rank(Index root, Index ordinal) const;
  struct Shape {
    Index open_units = 0, open_paths = 0, max_open = 0, max_closed = 0, max_width = 0;
  };
  Shape shape() const;
  Partition partition(Index limit, bool closed_only = false) const;
  Partition choose_partition(Index scratch_bytes, Index numerator, Index denominator,
                             bool closed_only = false) const;
  Partition choose_execution(const Options &options) const;
  // Inspect a worker in one group without enumerating the other workers.
  Segment segment(const Group &, const Partition &, Index worker) const;
  Index group_segments(const Group &, const Partition &) const;
  Index group_scratch(const Group &, const Partition &) const;
  bool uses_direct_cycle(const Group &, const Partition &) const;
};

CompressedRelocation plan_compressed_relocation(
    std::span<const Move> moves, std::uint64_t unit);

} // namespace relocation_vk
