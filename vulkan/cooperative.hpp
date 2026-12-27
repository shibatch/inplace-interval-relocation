#pragma once

#include "device.hpp"

namespace relocation_vk::cooperative {

using Index = std::uint64_t;
struct Arguments {
  Index table = 0, scratch = 0;
  std::uint32_t base = 0, records = 0, groups = 0, mode = 0, depth = 0;
};
struct Step {
  Arguments args;
  bool wave = false;
  // An overlapping Move retains the existing residue/tiled shader.
  Index src = 0, dst = 0, words = 0, tile = 0;
};

struct Program {
  std::vector<Index> data;
  std::vector<Step> steps;
  Counts counts;
};

Program compile(const CompressedRelocation &, const CompressedRelocationPartition &,
                std::span<const Slice>, Slice, CooperativeOptions);

} // namespace relocation_vk::cooperative
