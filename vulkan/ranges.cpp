// Interval validation and normalization from Vulformer PR #512 (BSL-1.0).
#include "ranges.hpp"
#include "checked.hpp"

#include <algorithm>
#include <numeric>
#include <stdexcept>
#include <utility>

namespace relocation_vk {
namespace {
using Address = std::pair<std::uint32_t, std::uint64_t>;
Address address(Location location) {
  return {location.buffer_id, location.byte_offset};
}
std::uint64_t range_end(Location first, std::size_t bytes) {
  return checked::add(first.byte_offset, static_cast<std::uint64_t>(bytes));
}
bool overlap(Location a, std::size_t a_bytes,
             Location b, std::size_t b_bytes) {
  return a.buffer_id == b.buffer_id &&
         a.byte_offset < range_end(b, b_bytes) &&
         b.byte_offset < range_end(a, a_bytes);
}
std::vector<std::size_t> sorted_indices(
    std::span<const Move> moves, bool destination) {
  std::vector<std::size_t> order(moves.size());
  std::iota(order.begin(), order.end(), 0);
  const auto first = [&](std::size_t i) {
    return destination ? moves[i].destination : moves[i].source;
  };
  std::sort(order.begin(), order.end(), [&](auto a, auto b) {
    return address(first(a)) < address(first(b));
  });
  for (std::size_t i = 1; i < order.size(); ++i)
    if (overlap(first(order[i - 1]), moves[order[i - 1]].bytes,
                first(order[i]), moves[order[i]].bytes))
      throw std::invalid_argument(destination
          ? "VRAM relocation destinations overlap"
          : "VRAM relocation sources overlap");
  return order;
}

} // namespace

void append_move(std::vector<Move>& ranges,
                            Move next) {
  if (!ranges.empty()) {
    auto& last = ranges.back();
    if (last.source.buffer_id == next.source.buffer_id &&
        last.destination.buffer_id == next.destination.buffer_id &&
        range_end(last.source, last.bytes) == next.source.byte_offset &&
        range_end(last.destination, last.bytes) == next.destination.byte_offset) {
      const auto combined = checked::try_add(last.bytes, next.bytes);
      if (!combined)
        throw std::overflow_error("VRAM relocation run size overflows");
      last.bytes = combined.value();
      return;
    }
  }
  ranges.push_back(next);
}

std::vector<Move> normalize_moves(
    std::span<const Move> requested, std::size_t unit) {
  if (!unit)
    throw std::invalid_argument("VRAM relocation requires a positive transfer unit");
  for (const auto &move : requested) {
    if (!move.bytes || move.bytes % unit ||
        move.source.byte_offset % unit ||
        move.destination.byte_offset % unit)
      throw std::invalid_argument("VRAM relocation has invalid copy alignment");
    range_end(move.source, move.bytes);
    range_end(move.destination, move.bytes);
  }
  // Validate identity moves too: their live contents remain obstacles.
  const auto source_order = sorted_indices(requested, false);
  sorted_indices(requested, true);
  std::vector<Move> moves;
  for (const auto index : source_order) {
    const auto &move = requested[index];
    if (move.source == move.destination)
      continue;
    append_move(moves, move);
  }
  return moves;
}

} // namespace relocation_vk
