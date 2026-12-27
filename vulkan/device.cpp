#include "device.hpp"
#include "checked.hpp"

#include <algorithm>
#include <cstring>
#include <stdexcept>
#include <utility>

namespace relocation_vk {
namespace {

vk::UniqueInstance instance() {
  const vk::ApplicationInfo app("interval relocation", 1, nullptr, 0, VK_API_VERSION_1_2);
  return vk::createInstanceUnique(vk::InstanceCreateInfo({}, &app));
}

inline constexpr vk::PipelineStageFlags transfer_stage = vk::PipelineStageFlagBits::eTransfer;
inline constexpr auto producer_stages =
    vk::PipelineStageFlagBits::eAllCommands | vk::PipelineStageFlagBits::eHost;

constexpr std::uint32_t move4_spv[] =
#include "move4.inc"
;
constexpr std::uint32_t chain4_spv[] =
#include "chain4.inc"
;
constexpr std::uint32_t wave_spv[] =
#include "relocation_wave.inc"
;
constexpr std::uint32_t cooperative_spv[] =
#include "cooperative.inc"
;
constexpr std::uint32_t dag_spv[] =
#include "relocation_compressed.inc"
;
constexpr std::uint32_t shared_spv[] =
#include "relocation_shared.inc"
;
constexpr std::uint32_t small_shared_spv[] =
#include "relocation_shared_small.inc"
;
constexpr std::uint32_t compact_shared_spv[] =
#include "relocation_shared_compact.inc"
;
constexpr std::uint32_t move_spv[] =
#include "relocation_memmove.inc"
;
constexpr std::uint32_t chain_spv[] =
#include "relocation_chain.inc"
;
constexpr std::uint32_t rotate_spv[] =
#include "rotation_tiled.inc"
;

} // namespace

Buffer &Buffer::operator=(Buffer &&other) noexcept {
  if (this != &other) {
    buffer_.reset();
    memory_ = std::move(other.memory_);
    buffer_ = std::move(other.buffer_);
    owner_ = std::exchange(other.owner_, nullptr);
    address_ = std::exchange(other.address_, 0);
    size_ = std::exchange(other.size_, 0);
  }
  return *this;
}

std::vector<std::string> Device::devices() {
  auto owner = instance();
  std::vector<std::string> names;
  for (auto physical : owner->enumeratePhysicalDevices())
    names.emplace_back(physical.getProperties().deviceName.data());
  return names;
}

Device::Device(std::uint32_t index) : instance_(instance()) {
  const auto devices = instance_->enumeratePhysicalDevices();
  if (index >= devices.size())
    throw std::invalid_argument("Vulkan device index is out of range");
  physical_ = devices[index];
  const auto props = physical_.getProperties2<vk::PhysicalDeviceProperties2,
       vk::PhysicalDeviceDriverProperties, vk::PhysicalDeviceMaintenance3Properties>();
  const auto &base = props.get<vk::PhysicalDeviceProperties2>().properties;
  const auto &driver = props.get<vk::PhysicalDeviceDriverProperties>();
  const auto &limits = base.limits;
  if (base.apiVersion < VK_API_VERSION_1_2 || limits.maxPushConstantsSize < 128 ||
      limits.maxComputeWorkGroupInvocations < 128 || limits.maxComputeWorkGroupSize[0] < 128 ||
      limits.maxComputeSharedMemorySize < 8192)
    throw std::runtime_error("Vulkan 1.2, 128-byte push constants, 128 lanes and 8 KiB shared memory required");
  const auto features = physical_.getFeatures2<vk::PhysicalDeviceFeatures2,
                                              vk::PhysicalDeviceVulkan12Features>();
  if (!features.get<vk::PhysicalDeviceFeatures2>().features.shaderInt64 ||
      !features.get<vk::PhysicalDeviceVulkan12Features>().bufferDeviceAddress)
    throw std::runtime_error("Vulkan shaderInt64 and bufferDeviceAddress required");
  const auto queues = physical_.getQueueFamilyProperties();
  const auto q = std::ranges::find_if(queues, [](const auto &p) {
    return p.queueCount && (p.queueFlags & vk::QueueFlagBits::eCompute);
  });
  if (q == queues.end())
    throw std::runtime_error("Vulkan compute queue unavailable");
  queue_family_ = static_cast<std::uint32_t>(q - queues.begin());
  vk::PhysicalDeviceVulkan12Features requested;
  requested.bufferDeviceAddress = true;
  vk::PhysicalDeviceFeatures basic;
  basic.shaderInt64 = true;
  const float priority = 1;
  const vk::DeviceQueueCreateInfo queue_info({}, queue_family_, 1, &priority);
  vk::DeviceCreateInfo request({}, queue_info, {}, {}, &basic);
  request.pNext = &requested;
  device_ = physical_.createDeviceUnique(request);
  queue_ = device_->getQueue(queue_family_, 0);
  commands_ = device_->createCommandPoolUnique(
      {vk::CommandPoolCreateFlagBits::eTransient, queue_family_});
  dispatch_limit_ = std::min(65535u, limits.maxComputeWorkGroupCount[0]);
  dispatch_y_ = limits.maxComputeWorkGroupCount[1];
  allocation_limit_ = props.get<vk::PhysicalDeviceMaintenance3Properties>().maxMemoryAllocationSize;
  split_driver_ = driver.driverID == vk::DriverId::eIntelOpenSourceMESA;
  const auto memory = physical_.getMemoryProperties();
  std::uint64_t heap = 0;
  for (std::uint32_t i = 0; i < memory.memoryHeapCount; ++i)
    if (memory.memoryHeaps[i].flags & vk::MemoryHeapFlagBits::eDeviceLocal)
      heap = std::max(heap, memory.memoryHeaps[i].size);
  info_ = {base.deviceName.data(), driver.driverName.data(), driver.driverInfo.data(),
           base.vendorID, base.apiVersion, q->timestampValidBits, heap, limits.timestampPeriod, limits.maxComputeSharedMemorySize};
}

Buffer Device::allocate(vk::DeviceSize bytes, bool host) {
  if (!bytes || (allocation_limit_ && bytes > allocation_limit_))
    throw std::length_error("Vulkan buffer size exceeds the allocation limit");
  constexpr auto usage = vk::BufferUsageFlagBits::eStorageBuffer |
                         vk::BufferUsageFlagBits::eTransferSrc |
                         vk::BufferUsageFlagBits::eTransferDst |
                         vk::BufferUsageFlagBits::eShaderDeviceAddress;
  Buffer out;
  out.owner_ = this;
  out.size_ = bytes;
  out.buffer_ = device_->createBufferUnique({{}, bytes, usage, vk::SharingMode::eExclusive});
  const auto needs = device_->getBufferMemoryRequirements(out.handle());
  if (allocation_limit_ && needs.size > allocation_limit_)
    throw std::length_error("Vulkan memory requirements exceed the allocation limit");
  const auto props = physical_.getMemoryProperties();
  const auto required = host ? vk::MemoryPropertyFlagBits::eHostVisible |
                               vk::MemoryPropertyFlagBits::eHostCoherent
                             : vk::MemoryPropertyFlags(vk::MemoryPropertyFlagBits::eDeviceLocal);
  std::uint32_t type = UINT32_MAX;
  for (std::uint32_t i = 0; i < props.memoryTypeCount; ++i) {
    const auto flags = props.memoryTypes[i].propertyFlags;
    if ((needs.memoryTypeBits & (1u << i)) && (flags & required) == required) {
      if (type == UINT32_MAX)
        type = i;
      if (!host || (flags & vk::MemoryPropertyFlagBits::eHostCached)) {
        type = i;
        break;
      }
    }
  }
  if (type == UINT32_MAX)
    throw std::runtime_error("Vulkan buffer has no compatible memory type");
  const vk::MemoryAllocateFlagsInfo flags(vk::MemoryAllocateFlagBits::eDeviceAddress);
  const vk::MemoryAllocateInfo info(needs.size, type, &flags);
  out.memory_ = device_->allocateMemoryUnique(info);
  device_->bindBufferMemory(out.handle(), *out.memory_, 0);
  out.address_ = device_->getBufferAddress(vk::BufferDeviceAddressInfo(out.handle()));
  if (!out.address_ || (out.address_ & 7))
    throw std::runtime_error("Vulkan buffer lacks an aligned device address");
  return out;
}

Buffer Device::buffer(vk::DeviceSize bytes) { return allocate(bytes, false); }

void Device::validate(Slice s) const {
  if (!s.buffer || s.buffer->owner_ != this || !s.buffer->buffer_ ||
      (s.offset | s.size) % 4 || s.offset > s.buffer->size() ||
      s.size > s.buffer->size() - s.offset)
    throw std::invalid_argument("invalid Vulkan buffer slice");
}

void Device::validate_backings(std::span<const Slice> backings, Slice scratch) const {
  std::vector<std::pair<std::uint64_t, std::uint64_t>> bounds;
  const auto append = [&](Slice s) {
    validate(s);
    if (s.size) {
      auto begin = checked::add(s.buffer->address(), s.offset);
      bounds.emplace_back(begin, checked::add(begin, s.size));
    }
  };
  for (auto s : backings)
    append(s);
  if (scratch.buffer || scratch.size || scratch.offset)
    append(scratch);
  std::ranges::sort(bounds);
  for (std::size_t i = 1; i < bounds.size(); ++i)
    if (bounds[i - 1].second > bounds[i].first)
      throw std::invalid_argument("Vulkan backings or scratch alias");
}

CompressedRelocation Device::plan(std::span<const Move> moves, std::span<const Slice> backings) const {
  validate_backings(backings);
  for (const auto &move : moves)
    for (const auto at : {move.source, move.destination}) {
      if (at.buffer_id >= backings.size() || at.byte_offset > backings[at.buffer_id].size ||
          move.bytes > backings[at.buffer_id].size - at.byte_offset)
        throw std::invalid_argument("move exceeds its Vulkan backing");
    }
  return plan_compressed_relocation(moves, 4);
}

vk::UniqueCommandBuffer Device::command() {
  auto result = device_->allocateCommandBuffersUnique(
      {*commands_, vk::CommandBufferLevel::ePrimary, 1});
  return std::move(result.front());
}

void Device::submit(vk::CommandBuffer cmd, vk::Fence fence) {
  queue_.submit(vk::SubmitInfo({}, {}, cmd), fence);
  const auto result = device_->waitForFences(fence, true, UINT64_MAX);
  if (result != vk::Result::eSuccess)
    throw std::runtime_error("Vulkan fence did not complete");
}

void Device::transfer(Slice slice, void *host, bool write) {
  validate(slice);
  if (!slice.size)
    return;
  if (!host)
    throw std::invalid_argument("missing host buffer for upload or download");
  constexpr vk::DeviceSize window = 16 * 1024 * 1024;
  if (staging_.size() < std::min(slice.size, window))
    staging_ = allocate(std::min(slice.size, window), true);
  auto *mapped = static_cast<std::byte *>(device_->mapMemory(*staging_.memory_, 0, staging_.size()));
  try {
    for (vk::DeviceSize at = 0; at < slice.size;) {
      const auto size = std::min(staging_.size(), slice.size - at);
      auto *ptr = static_cast<std::byte *>(host) + at;
      if (write)
        std::memcpy(mapped, ptr, size);
      auto cmd = command();
      auto fence = device_->createFenceUnique({});
      cmd->begin({vk::CommandBufferUsageFlagBits::eOneTimeSubmit});
      cmd->pipelineBarrier(producer_stages, transfer_stage, {},
          vk::MemoryBarrier(vk::AccessFlagBits::eMemoryWrite | vk::AccessFlagBits::eHostWrite,
                            vk::AccessFlagBits::eTransferRead | vk::AccessFlagBits::eTransferWrite), {}, {});
      const auto offset = slice.offset + at;
      if (write)
        cmd->copyBuffer(staging_.handle(), slice.buffer->handle(), vk::BufferCopy(0, offset, size));
      else
        cmd->copyBuffer(slice.buffer->handle(), staging_.handle(), vk::BufferCopy(offset, 0, size));
      if (!write)
        cmd->pipelineBarrier(transfer_stage, vk::PipelineStageFlagBits::eHost, {},
            vk::MemoryBarrier(vk::AccessFlagBits::eTransferWrite, vk::AccessFlagBits::eHostRead), {}, {});
      cmd->end();
      submit(*cmd, *fence);
      if (!write)
        std::memcpy(ptr, mapped, size);
      at += size;
    }
  } catch (...) {
    device_->unmapMemory(*staging_.memory_);
    throw;
  }
  device_->unmapMemory(*staging_.memory_);
}

void Device::upload(Slice slice, const void *data) { transfer(slice, const_cast<void *>(data), true); }
void Device::download(Slice slice, void *data) { transfer(slice, data, false); }

Batch Device::begin_batch() {
  Batch result;
  result.owner_ = this;
  result.fence_ = device_->createFenceUnique({});
  begin_submission(result);
  return result;
}

vk::CommandBuffer Device::begin_submission(Batch &batch) {
  auto &part = batch.submissions_.emplace_back();
  part.command = command();
  part.command->begin({vk::CommandBufferUsageFlagBits::eOneTimeSubmit});
  if (info_.timestamp_bits) {
    part.timestamps = device_->createQueryPoolUnique({{}, vk::QueryType::eTimestamp, 2});
    part.command->resetQueryPool(*part.timestamps, 0, 2);
    part.command->writeTimestamp(vk::PipelineStageFlagBits::eTopOfPipe, *part.timestamps, 0);
  }
  return *part.command;
}

void Device::end_submission(Batch &batch) {
  auto &part = batch.submissions_.back();
  if (part.timestamps)
    part.command->writeTimestamp(vk::PipelineStageFlagBits::eBottomOfPipe, *part.timestamps, 1);
  part.command->end();
  batch.counts_.submissions = batch.submissions_.size();
}

std::optional<double> Device::execute(Batch &batch) {
  if (batch.owner_ != this || batch.submissions_.empty())
    throw std::invalid_argument("Vulkan batch is absent or already submitted");
  // A partial execution cannot be replayed, even if a later submit fails.
  batch.owner_ = nullptr;
  for (std::size_t i = 0; i < batch.submissions_.size(); ++i) {
    if (i)
      device_->resetFences(*batch.fence_);
    submit(*batch.submissions_[i].command, *batch.fence_);
  }
  batch.completed_at_ = std::chrono::steady_clock::now();
  auto parts = std::move(batch.submissions_);
  if (!info_.timestamp_bits)
    return {};
  const auto mask = info_.timestamp_bits == 64 ? UINT64_MAX :
                    (std::uint64_t{1} << info_.timestamp_bits) - 1;
  double ticks = 0;
  for (const auto &part : parts) {
    std::array<std::uint64_t, 2> values{};
    const auto result = device_->getQueryPoolResults(*part.timestamps, 0, 2, sizeof(values),
        values.data(), sizeof(values[0]), vk::QueryResultFlagBits::e64 | vk::QueryResultFlagBits::eWait);
    if (result != vk::Result::eSuccess)
      throw std::runtime_error("Vulkan timestamp query failed");
    ticks += (values[1] - values[0]) & mask;
  }
  return ticks * info_.timestamp_period / 1e6;
}

CompressedRelocationPartition Device::shared_schedule(const CompressedRelocation &plan,
                                                       std::uint64_t cap_bytes) const {
  return hybrid_schedule(plan, {}, cap_bytes);
}

CompressedRelocationPartition Device::hybrid_schedule(const CompressedRelocation &plan,
                                                       const Options &options,
                                                       std::uint64_t cap_bytes) const {
  if (plan.unit != 4 || cap_bytes % 4)
    throw std::invalid_argument("shared DAG requires four-byte units and an aligned cap");
  // One outer segment per workgroup. Only cuts between these segments cost WA.
  auto result = plan.choose_partition(options.scratch_bytes, options.write_numerator,
                                      options.write_denominator);
  const auto available = cap_bytes ? std::min<std::uint64_t>(cap_bytes, info_.shared_bytes)
                                   : info_.shared_bytes;
  result.shared_words = std::min<std::uint64_t>(available / 4, result.span);
  result.lowering_reason = result.scratch ? "hybrid_boundaries" : "shared_boundaries";
  return result;
}

const Device::Pipeline &Device::pipeline(Shader shader, std::uint32_t specialization_value,
                                         std::uint64_t groups) {
  const bool shared = shader == Shader::shared;
  // On Arc A770 (Mesa 26.2.4), 128 lanes intermittently missed writes at high
  // group counts. Keep wide groups for sparse dispatches where 16 lanes can
  // run into the watchdog on long paths. The threshold is empirical.
  // For large dispatches, also reduce private cursor
  // storage to avoid intermittent verification failures on Gaps 64 and Aligned 256.
  auto variant = SharedVariant::wide;
  if (shared && split_driver_ && groups >= 128)
    variant = groups > 2048 ? SharedVariant::compact : SharedVariant::small;
  const bool wave = shader == Shader::wave;
  const bool cooperative = wave || shader == Shader::cooperative;
  auto &cached = wave ? wave_pipelines_[specialization_value]
      : cooperative ? cooperative_pipelines_[specialization_value]
      : shared ? shared_pipelines_[{specialization_value, variant}]
      : pipelines_[static_cast<std::size_t>(shader)];
  if (cached.program)
    return cached;
  const bool dag = shader == Shader::dag || shader == Shader::direct;
  std::span<const std::uint32_t> code = dag ? std::span<const std::uint32_t>(dag_spv)
      : shader == Shader::move4 ? std::span<const std::uint32_t>(move4_spv)
      : shader == Shader::chain4 ? std::span<const std::uint32_t>(chain4_spv)
      : wave ? std::span<const std::uint32_t>(wave_spv)
      : cooperative ? std::span<const std::uint32_t>(cooperative_spv)
      : variant == SharedVariant::compact ? std::span<const std::uint32_t>(compact_shared_spv)
      : variant == SharedVariant::small ? std::span<const std::uint32_t>(small_shared_spv)
      : shared ? std::span<const std::uint32_t>(shared_spv)
      : shader == Shader::move ? std::span<const std::uint32_t>(move_spv)
      : shader == Shader::chain ? std::span<const std::uint32_t>(chain_spv)
      : std::span<const std::uint32_t>(rotate_spv);
  const auto module = device_->createShaderModuleUnique({{}, code.size_bytes(), code.data()});
  const auto bytes = (shader == Shader::chain || shader == Shader::chain4) ? 128u
      : shader == Shader::rotate ? 64u : 56u;
  const vk::PushConstantRange push(vk::ShaderStageFlagBits::eCompute, 0, bytes);
  cached.layout = device_->createPipelineLayoutUnique({{}, {}, push});
  const std::uint32_t constant = (shared || cooperative) ? specialization_value : std::uint32_t(shader == Shader::direct);
  const vk::SpecializationMapEntry map(cooperative ? 2 : shared ? 1 : 0, 0, sizeof(constant));
  const vk::SpecializationInfo specialization(1, &map, sizeof(constant), &constant);
  const vk::PipelineShaderStageCreateInfo stage({}, vk::ShaderStageFlagBits::eCompute,
                                               *module, "main", (dag || shared || cooperative) ? &specialization : nullptr);
  cached.program = device_->createComputePipelineUnique({}, {{}, stage, *cached.layout}).value;
  return cached;
}

} // namespace relocation_vk
