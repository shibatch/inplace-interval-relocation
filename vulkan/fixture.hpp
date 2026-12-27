#pragma once

#include "device.hpp"
#include "checked.hpp"

#include <algorithm>
#include <cstring>
#include <stdexcept>
#include <string>

namespace relocation_vk::testing {

constexpr std::size_t guard = 128;

inline void require(bool result, const char *message) {
  if (!result)
    throw std::runtime_error(message);
}

inline std::uint32_t word(std::size_t i, std::size_t buffer) {
  auto value = static_cast<std::uint32_t>(i) * 2654435761u + 13u;
  return value ^ (static_cast<std::uint32_t>(buffer) * 2246822519u);
}

// The oracle takes both source and unchanged words from a separately
// retained initial snapshot. Each backing has an additional guard on both ends.
class Fixture {
  Device &gpu_;
  std::vector<Buffer> buffers_;
  std::vector<Slice> views_;
  std::vector<std::vector<std::uint32_t>> original_, expected_;
  std::vector<std::uint32_t> readback_;

public:
  Fixture(Device &gpu, std::span<const Move> moves, std::span<const std::uint64_t> extents)
      : gpu_(gpu), original_(extents.size()) {
    for (const auto size : extents) {
      if ((size % 4) || size > SIZE_MAX - 2 * guard)
        throw std::invalid_argument("fixture extent must be word aligned");
      buffers_.push_back(gpu_.buffer(size + 2 * guard));
    }
    views_.reserve(buffers_.size());
    for (std::size_t id = 0; id < buffers_.size(); ++id) {
      views_.emplace_back(buffers_[id], guard, extents[id]);
      original_[id].resize(buffers_[id].size() / 4);
      for (std::size_t i = 0; i < original_[id].size(); ++i)
        original_[id][i] = word(i, id);
    }
    // Validate original records including identities before constructing an oracle.
    normalize_moves(moves, 4);
    expected_ = original_;
    for (const auto &move : moves) {
      for (const auto at : {move.source, move.destination})
        if (at.buffer_id >= extents.size() || at.byte_offset > extents[at.buffer_id] ||
            move.bytes > extents[at.buffer_id] - at.byte_offset)
          throw std::invalid_argument("fixture move exceeds its active backing");
      const auto &src = original_[move.source.buffer_id];
      auto &dst = expected_[move.destination.buffer_id];
      std::memcpy(dst.data() + (guard + move.destination.byte_offset) / 4,
                  src.data() + (guard + move.source.byte_offset) / 4, move.bytes);
    }
  }

  std::span<const Slice> backings() const { return views_; }

  void restore() {
    for (std::size_t id = 0; id < buffers_.size(); ++id)
      gpu_.upload(Slice(buffers_[id]), original_[id].data());
  }

  void verify(Slice copy = {}) {
    auto offset = copy.offset;
    constexpr std::size_t window = 16 * 1024 * 1024 / sizeof(std::uint32_t);
    for (std::size_t id = 0; id < buffers_.size(); ++id) {
      const auto &expected = copy.buffer ? original_[id] : expected_[id];
      for (std::size_t i = 0; i < expected.size();) {
        const auto words = std::min(window, expected.size() - i);
        readback_.resize(words);
        gpu_.download({buffers_[id], i * 4, words * 4}, readback_.data());
        auto mismatch = std::mismatch(readback_.begin(), readback_.end(), expected.begin() + i);
        if (mismatch.first != readback_.end())
          throw std::runtime_error("Vulkan byte oracle mismatch in backing " + std::to_string(id) +
                                   " at word " + std::to_string(mismatch.second - expected.begin()));
        i += words;
      }
      if (copy.buffer) {
        for (std::size_t i = 0; i < views_[id].size / 4;) {
          const auto words = std::min<std::size_t>(window, views_[id].size / 4 - i);
          readback_.resize(words);
          gpu_.download({*copy.buffer, offset, words * 4}, readback_.data());
          require(std::equal(readback_.begin(), readback_.end(), expected.begin() + guard / 4 + i),
                  "snapshot copy mismatch");
          offset += words * 4;
          i += words;
        }
      }
    }
  }
};

class Scratch {
  Device &gpu_;
  Buffer buffer_;
  Slice lease_;
  static constexpr std::uint32_t sentinel = 0xbad42d29u;

  void fill(std::size_t offset, std::size_t bytes) {
    std::vector<std::uint32_t> guard_words(bytes / 4, sentinel);
    gpu_.upload({buffer_, offset, bytes}, guard_words.data());
  }

  void check(std::size_t offset, std::size_t bytes) {
    std::vector<std::uint32_t> guard_words(bytes / 4);
    gpu_.download({buffer_, offset, bytes}, guard_words.data());
    require(std::ranges::all_of(guard_words, [](auto v) { return v == sentinel; }),
            "relocation wrote outside its scratch extent");
  }

public:
  Scratch(Device &gpu, std::size_t bytes) : gpu_(gpu) {
    if (bytes % 4 || bytes > SIZE_MAX - 2 * guard)
      throw std::invalid_argument("scratch grant must be word aligned");
    if (bytes) {
      buffer_ = gpu_.buffer(bytes + 2 * guard);
      lease_ = {buffer_, guard, bytes};
      fill(0, guard);
      fill(guard + bytes, guard);
    }
  }
  Slice lease() const { return lease_; }
  void mark_unused(std::size_t peak) {
    require(peak <= lease_.size && peak % 4 == 0, "invalid scratch peak");
    if (peak < lease_.size)
      fill(guard + peak, lease_.size - peak);
  }
  void verify(std::size_t peak) {
    require(peak <= lease_.size, "relocation exceeded the scratch limit");
    if (!lease_.size)
      return;
    check(0, guard);
    check(guard + lease_.size, guard);
    if (peak < lease_.size)
      check(guard + peak, lease_.size - peak);
  }
};

inline void check_budget(const Counts &counts, std::uint64_t moved, const Options &options) {
  using Wide = __uint128_t;
  require(counts.peak_scratch <= options.scratch_bytes, "peak scratch exceeds grant");
  require(counts.managed_bytes >= moved, "missing managed writes");
  require((Wide(counts.managed_bytes) + counts.scratch_writes) * options.write_denominator <=
              Wide(moved) * options.write_numerator,
          "relocation exceeded its write cap");
}

} // namespace relocation_vk::testing
