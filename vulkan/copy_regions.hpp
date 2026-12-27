#pragma once

#include "device.hpp"

#include <algorithm>
#include <bit>

namespace relocation_vk::detail {

// Preserve the Mesa ANV linear-surface workaround from PR #512. Only
// device-driver detection selects this alternative region encoding.
inline void driver_regions(vk::BufferCopy copy, bool split, std::vector<vk::BufferCopy> &regions) {
  constexpr vk::DeviceSize dimension = 16384, alignment = 64 * 1024, max_element = 16;
  const auto element = vk::DeviceSize{1} << std::countr_zero(copy.srcOffset | copy.dstOffset | max_element);
  const auto maximum = dimension * std::min(alignment, dimension * element);
  const auto bulk = copy.size - copy.size % alignment;
  if (!split || !bulk || (bulk == copy.size && copy.size <= maximum)) {
    regions.push_back(copy);
    return;
  }
  for (vk::DeviceSize pos = 0; pos < copy.size;) {
    const auto bytes = pos < bulk ? std::min(maximum, bulk - pos) : copy.size - pos;
    regions.emplace_back(copy.srcOffset + pos, copy.dstOffset + pos, bytes);
    pos += bytes;
  }
}

// Preserve a multiple-of-16 length for the bulk of each logical transfer,
// including transfers batched into one command. ANV may subdivide the bulk.
inline bool copy_regions(vk::BufferCopy copy, bool anv, CopyTail tail, std::vector<vk::BufferCopy> &regions) {
  const auto remainder = copy.size % 16;
  const bool split = tail != CopyTail::keep && remainder && copy.size > remainder;
  if (split)
    copy.size -= remainder;
  // A single 4 GiB region loses throughput on RTX. Keep the pieces in
  // the same command and preserve the alignment of both offsets.
  constexpr vk::DeviceSize limit = 2ull << 30;
  while (copy.size > limit) {
    driver_regions({copy.srcOffset, copy.dstOffset, limit}, anv, regions);
    copy.srcOffset += limit;
    copy.dstOffset += limit;
    copy.size -= limit;
  }
  driver_regions(copy, anv, regions);
  if (split)
    regions.emplace_back(copy.srcOffset + copy.size, copy.dstOffset + copy.size, remainder);
  return split;
}

} // namespace relocation_vk::detail
