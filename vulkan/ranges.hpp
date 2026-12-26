#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace relocation_vk {

struct Location {
  std::uint32_t buffer_id = 0;
  std::uint64_t byte_offset = 0;
  bool operator==(const Location &) const = default;
};

struct Move {
  Location source, destination;
  std::size_t bytes = 0;
};

void append_move(std::vector<Move> &moves, Move next);
std::vector<Move> normalize_moves(std::span<const Move> moves, std::size_t unit);

} // namespace relocation_vk
