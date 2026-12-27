#pragma once

#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <numeric>
#include <stdexcept>

namespace relocation_vk {

// The direct BDA rotation ABI. Index width selects an encoding, never an
// allocation/admission limit: larger physical rotations keep windowed swaps.
struct VulkanRotationArguments {
  std::uint64_t values = 0, heads = 0;
  std::uint32_t words, shift, cycles, cycle_length, lanes, positions;
  std::uint32_t chunks, lane_tiles, jump, phase = 0;
  std::uint32_t chunk_length, tile_jump;
};
static_assert(sizeof(VulkanRotationArguments) == 64);

inline constexpr std::uint32_t vulkan_rotation_local_size = 128;
inline constexpr std::uint32_t vulkan_rotation_shared_bytes = 8 * 1024;
inline constexpr std::uint32_t vulkan_rotation_tile_words =
    vulkan_rotation_shared_bytes / sizeof(std::uint32_t);
inline constexpr std::uint32_t vulkan_rotation_group_limit = 65535;
inline constexpr std::uint64_t vulkan_rotation_max_payload_bytes =
    std::uint64_t(std::numeric_limits<std::uint32_t>::max()) * sizeof(std::uint32_t);

template <class Visit>
void for_each_vulkan_rotation_reversal(std::size_t bytes, std::size_t left, Visit &&visit) {
  constexpr auto word_bytes = sizeof(std::uint32_t);
  const auto reverse = [&](std::size_t first, std::size_t length) {
    const auto half = length / (2 * word_bytes) * word_bytes;
    if (half)
      visit(first, first + length - half, half);
  };
  reverse(0, left);
  reverse(left, bytes - left);
  reverse(0, bytes);
}

// No allocation or device query. Chunk count is bounded by the caller's
// existing scratch; workgroups stream any remaining payload through tiles.
inline VulkanRotationArguments vulkan_rotation_geometry(
    std::uint64_t bytes, std::uint64_t left, std::uint64_t scratch_bytes) {
  constexpr auto word_bytes = sizeof(std::uint32_t);
  if (!bytes || bytes > vulkan_rotation_max_payload_bytes || !left || left >= bytes ||
      (bytes | left | scratch_bytes) % word_bytes || scratch_bytes < word_bytes)
    throw std::invalid_argument("invalid direct rotation geometry or scratch");
  VulkanRotationArguments args{};
  args.words = bytes / word_bytes;
  args.shift = left / word_bytes;
  args.cycles = std::gcd(args.words, args.shift);
  args.cycle_length = args.words / args.cycles;
  args.lanes = std::bit_floor(std::min(vulkan_rotation_local_size, args.cycles));
  // The final shared word carries the origin and never overlaps payload.
  args.positions = (vulkan_rotation_tile_words - 1) / args.lanes;
  const auto desired = (std::uint64_t(args.cycle_length) + args.positions - 1) / args.positions;
  const auto available = scratch_bytes / word_bytes / args.cycles;
  args.chunks = std::max<std::uint64_t>(1, std::min(desired, available));
  args.chunk_length = (std::uint64_t(args.cycle_length) + args.chunks - 1) / args.chunks;
  args.chunks = (std::uint64_t(args.cycle_length) + args.chunk_length - 1) / args.chunk_length;
  args.lane_tiles = (std::uint64_t(args.cycles) + args.lanes - 1) / args.lanes;
  args.jump = (std::uint64_t(vulkan_rotation_local_size / args.lanes) * args.shift) % args.words;
  args.tile_jump = (std::uint64_t(args.positions) * args.shift) % args.words;
  return args;
}
inline std::uint64_t vulkan_rotation_head_bytes(const VulkanRotationArguments &args) {
  return args.chunks > 1 ? std::uint64_t(args.chunks) * args.cycles * sizeof(std::uint32_t) : 0;
}
inline std::uint64_t vulkan_rotation_groups(const VulkanRotationArguments &args) {
  return args.chunks == 1
      ? (std::uint64_t(args.cycles) + vulkan_rotation_local_size - 1) / vulkan_rotation_local_size
      : std::uint64_t(args.chunks) * args.lane_tiles;
}

} // namespace relocation_vk
