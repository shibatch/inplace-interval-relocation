#pragma once

#include "compressed_relocation.hpp"

#include <vulkan/vulkan.hpp>

#include <array>
#include <chrono>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace relocation_vk {

class Device;

enum class CopyTail { keep, regions, commands };

class Buffer {
  friend class Device;
  friend class Encoder;
  vk::UniqueDeviceMemory memory_;
  vk::UniqueBuffer buffer_;
  const Device *owner_ = nullptr;
  vk::DeviceAddress address_ = 0;
  vk::DeviceSize size_ = 0;

public:
  Buffer() = default;
  Buffer(Buffer &&) noexcept = default;
  Buffer &operator=(Buffer &&other) noexcept;
  Buffer(const Buffer &) = delete;
  Buffer &operator=(const Buffer &) = delete;
  vk::Buffer handle() const { return *buffer_; }
  vk::DeviceAddress address() const { return address_; }
  vk::DeviceSize size() const { return size_; }
};

struct Slice {
  const Buffer *buffer = nullptr;
  vk::DeviceSize offset = 0, size = 0;
  Slice() = default;
  explicit Slice(const Buffer &value) : buffer(&value), size(value.size()) {}
  Slice(const Buffer &value, vk::DeviceSize first, vk::DeviceSize bytes)
      : buffer(&value), offset(first), size(bytes) {}
};

struct CooperativeOptions {
  std::uint32_t lanes = 128;
  // Zero retains interval descriptors for the final program.
  std::uint32_t words_per_lane = 4;
};

inline constexpr std::size_t max_movements_per_submit = 1024;

struct Counts {
  std::uint64_t rotations = 0, rotation_batches = 0, cycle_groups = 0;
  std::uint64_t cooperative_groups = 0, active_lanes = 0, lane_slots = 0;
  std::uint64_t managed_bytes = 0, scratch_writes = 0, peak_scratch = 0;
  std::uint64_t logical_transfers = 0, dag_workers = 0, metadata_bytes = 0;
  std::size_t copy_commands = 0, copy_regions = 0, dispatches = 0, barriers = 0;
  std::size_t chain_dispatches = 0, submissions = 0;
  bool cooperative = false;
  std::size_t movement_commands() const { return copy_commands + dispatches; }
};

class Batch {
  friend class Device;
  friend class Encoder;
  const Device *owner_ = nullptr;
  Buffer metadata_, cooperative_;
  struct Submission {
    vk::UniqueQueryPool timestamps;
    vk::UniqueCommandBuffer command;
  };
  vk::UniqueFence fence_;
  std::vector<Submission> submissions_;
  Counts counts_;
  std::chrono::steady_clock::time_point completed_at_{};

public:
  Batch() = default;
  Batch(Batch &&) noexcept = default;
  Batch &operator=(Batch &&) = delete;
  Batch(const Batch &) = delete;
  Batch &operator=(const Batch &) = delete;
  const Counts &counts() const { return counts_; }
  auto completed_at() const { return completed_at_; }
};

struct DeviceInfo {
  std::string name, driver, driver_info;
  std::uint32_t vendor = 0, api_version = 0, timestamp_bits = 0;
  std::uint64_t device_heap_bytes = 0;
  double timestamp_period = 0;
  std::uint32_t shared_bytes = 0;
};

class Device {
public:
  // A device and each of its buffers must outlive any recorded batch using
  // them. The device object, queue and its helpers require external host
  // synchronization. Distinct logical backings must be physically disjoint.
  explicit Device(std::uint32_t index = 0);
  static std::vector<std::string> devices();
  const DeviceInfo &info() const { return info_; }
  Buffer buffer(vk::DeviceSize bytes);
  void upload(Slice, const void *data);
  void download(Slice, void *data);
  CompressedRelocation plan(std::span<const Move>, std::span<const Slice>) const;

  CompressedRelocationPartition shared_schedule(const CompressedRelocation &,
                                                 std::uint64_t cap_bytes = 0) const;
  CompressedRelocationPartition hybrid_schedule(const CompressedRelocation &, const Options &,
                                                 std::uint64_t shared_cap_bytes = 512) const;
  Batch record(const CompressedRelocation &, const CompressedRelocationPartition &,
               std::span<const Slice> backings, Slice scratch = {});
  Batch record_cooperative(const CompressedRelocation &, const CompressedRelocationPartition &,
                           std::span<const Slice> backings, Slice scratch = {},
                           CooperativeOptions options = {});
  Batch record_copy(std::span<const Slice>, Slice destination, CopyTail tail = CopyTail::regions);
  Batch record_full(std::span<const Move>, std::span<const Slice>, Slice scratch);
  Batch record_rotation(std::span<const Move>, std::span<const Slice>, Slice scratch);
  // Submits and waits for completion. If supported, returns GPU milliseconds.
  std::optional<double> execute(Batch &);

private:
  Batch record_snapshot(std::span<const Move>, std::span<const Slice>, Slice, bool copy_only, CopyTail);
  friend class Encoder;
  struct Pipeline {
    vk::UniquePipelineLayout layout;
    vk::UniquePipeline program;
  };
  enum class Shader { dag, direct, move, chain, rotate, move4, chain4, shared, cooperative, wave };
  Buffer allocate(vk::DeviceSize, bool host);
  void validate(Slice slice) const;
  void validate_backings(std::span<const Slice>, Slice scratch = {}) const;
  void transfer(Slice, void *host, bool upload);
  vk::UniqueCommandBuffer command();
  void submit(vk::CommandBuffer command, vk::Fence fence);
  Batch record_standard(const CompressedRelocation &, const CompressedRelocationPartition &,
                        std::span<const Slice>, Slice);
  Batch begin_batch();
  vk::CommandBuffer begin_submission(Batch &);
  void end_submission(Batch &);
  const Pipeline &pipeline(Shader, std::uint32_t specialization_value, std::uint64_t groups);

  vk::UniqueInstance instance_;
  vk::PhysicalDevice physical_;
  vk::UniqueDevice device_;
  vk::Queue queue_;
  vk::UniqueCommandPool commands_;
  std::map<std::uint32_t, Pipeline> cooperative_pipelines_, wave_pipelines_;
  std::array<Pipeline, 7> pipelines_;
  enum class SharedVariant { wide, small, compact };
  std::map<std::pair<std::uint32_t, SharedVariant>, Pipeline> shared_pipelines_;
  Buffer staging_;
  std::uint32_t queue_family_ = 0, dispatch_limit_ = 0, dispatch_y_ = 0;
  std::uint64_t allocation_limit_ = 0;
  bool split_driver_ = false;
  DeviceInfo info_;
};

} // namespace relocation_vk
