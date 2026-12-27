// Vulkan lowering adapted from Vulformer PR #512 (Boost Software License 1.0).
#include "device.hpp"
#include "cooperative.hpp"
#include <cstring>
#include "checked.hpp"
#include "compressed_relocation_program.hpp"
#include "rotation.hpp"

#include <algorithm>
#include <bit>
#include <map>
#include <stdexcept>

namespace relocation_vk {
namespace {

using Index = std::uint64_t;
using Stages = vk::PipelineStageFlags;
using Access = vk::AccessFlags;
constexpr auto compute = vk::PipelineStageFlagBits::eComputeShader;
constexpr auto transfer = vk::PipelineStageFlagBits::eTransfer;
constexpr auto all_stages = compute | transfer;
constexpr auto shader_access = vk::AccessFlagBits::eShaderRead | vk::AccessFlagBits::eShaderWrite;
constexpr auto transfer_access = vk::AccessFlagBits::eTransferRead | vk::AccessFlagBits::eTransferWrite;
constexpr auto all_access = shader_access | transfer_access;

// Keep enough independent offsets for untiled chains after reducing the
// lane count fourfold. Narrower chains can lose more parallelism than they gain.
constexpr Index min_vector_words = 65536;
bool aligned16(Index address) { return address % 16 == 0; }

struct MoveArguments {
  Index source, destination, scratch, words, delta, tile;
  std::uint32_t phase = 0;
};
struct ChainArguments {
  std::uint32_t words = 0, count = 0;
  std::array<Index, schedule::max_chain_links + 1> address{};
};
struct DagArguments {
  Index nodes, groups, direct_addresses, scratch, workers, limit;
  std::uint32_t group_count, stage_boundaries;
};
static_assert(sizeof(MoveArguments) == 56 && sizeof(DagArguments) == 56 &&
              sizeof(ChainArguments) == 128);

struct Operation {
  vk::Buffer source, destination;
  vk::BufferCopy region;
  std::optional<MoveArguments> move;
  std::size_t chain = 0; // One-based index into chain arguments.
  bool barrier = false;
};

Index address(Slice s) {
  return checked::add(s.buffer->address(), s.offset);
}

// Coalesce adjacent accesses since the last dependency. A transfer/compute
// switch is also a boundary, matching the qualified Vulformer recorder.
class Ranges {
  using Key = std::pair<std::uintptr_t, Index>;
  std::map<Key, Index> intervals_;

public:
  bool intersects(Slice s) const {
    const auto id = reinterpret_cast<std::uintptr_t>(s.buffer);
    const auto next = intervals_.lower_bound({id, s.offset});
    if (next != intervals_.end() && next->first.first == id &&
        next->first.second < s.offset + s.size)
      return true;
    if (next == intervals_.begin())
      return false;
    const auto last = std::prev(next);
    return last->first.first == id && last->second > s.offset;
  }

  void insert(Slice s) {
    const auto id = reinterpret_cast<std::uintptr_t>(s.buffer);
    auto begin = s.offset, end = s.offset + s.size;
    auto next = intervals_.lower_bound({id, begin});
    if (next != intervals_.begin()) {
      const auto last = std::prev(next);
      if (last->first.first == id && last->second >= begin) {
        begin = last->first.second;
        end = std::max(end, last->second);
        next = intervals_.erase(last);
      }
    }
    while (next != intervals_.end() && next->first.first == id && next->first.second <= end) {
      end = std::max(end, next->second);
      next = intervals_.erase(next);
    }
    intervals_.emplace_hint(next, Key{id, begin}, end);
  }
};

class Hazards {
  Ranges reads_, writes_;
  std::optional<bool> compute_;

public:
  bool append(Slice source, Slice destination, bool compute_operation) {
    const bool boundary = (compute_ && *compute_ != compute_operation) ||
                          writes_.intersects(source) || reads_.intersects(destination) ||
                          writes_.intersects(destination);
    if (boundary)
      *this = {};
    compute_ = compute_operation;
    reads_.insert(source);
    writes_.insert(destination);
    return boundary;
  }
};

// Preserve the Mesa ANV linear-surface workaround from PR #512. Only
// device-driver detection selects this alternative region encoding.
void driver_regions(vk::BufferCopy copy, bool split, std::vector<vk::BufferCopy> &regions) {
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
bool copy_regions(vk::BufferCopy copy, bool anv, CopyTail tail, std::vector<vk::BufferCopy> &regions) {
  const auto remainder = copy.size % 16;
  const bool split = tail != CopyTail::keep && remainder && copy.size > remainder;
  if (split)
    copy.size -= remainder;
  driver_regions(copy, anv, regions);
  if (split)
    regions.emplace_back(copy.srcOffset + copy.size, copy.dstOffset + copy.size, remainder);
  return split;
}

Slice part(Slice backing, Index start, Index length) {
  if (!backing.buffer || !length || (start | length) % 4 ||
      start > backing.size || length > backing.size - start)
    throw std::invalid_argument("relocation operand exceeds its Vulkan slice");
  return {*backing.buffer, backing.offset + start, length};
}

void check_move_extents(const Move &m, std::span<const Slice> backings) {
  for (const auto at : {m.source, m.destination})
    if (at.buffer_id >= backings.size() || at.byte_offset > backings[at.buffer_id].size ||
        m.bytes > backings[at.buffer_id].size - at.byte_offset)
      throw std::invalid_argument("move exceeds its Vulkan backing");
}

} // namespace

class Encoder {
  Device &owner_;
  Batch &batch_;
  vk::CommandBuffer cmd_;
  const Device::Pipeline *bound_ = nullptr;
  std::size_t movements_ = 0;

  // Split only when the next movement is known, never after an exact
  // multiple at the end. A command buffer starts with no bound pipeline.
  void begin_movement() {
    if (movements_ == max_movements_per_submit) {
      owner_.end_submission(batch_);
      cmd_ = owner_.begin_submission(batch_);
      bound_ = nullptr;
      dependency(); // Make earlier writes visible to the new submission.
      movements_ = 0;
    }
    ++movements_;
  }

  Stages stages_;
  Access access_;
  static constexpr auto dependencies =
      all_stages | vk::PipelineStageFlagBits::eHost;

  void barrier(Stages from, Stages to, Access source, Access destination) {
    cmd_.pipelineBarrier(from, to, {}, vk::MemoryBarrier(source, destination), {}, {});
    ++batch_.counts_.barriers;
  }

public:
  Encoder(Device &owner, Batch &batch, bool has_compute)
      : owner_(owner), batch_(batch), cmd_(*batch.submissions_.back().command),
        stages_(has_compute ? all_stages : Stages(transfer)),
        access_(has_compute ? all_access : transfer_access) {
    barrier(dependencies, stages_, all_access | vk::AccessFlagBits::eHostWrite, access_);
  }

  void dependency() { barrier(stages_, stages_, access_, access_); }
  void finish() { barrier(stages_, all_stages, access_, all_access); }

  template <class Args>
  void dispatch(Device::Shader shader, const Args &args, Index x, std::uint32_t y = 1,
                std::uint32_t shared_words = 0) {
    begin_movement();
    const auto &pipeline = owner_.pipeline(shader, shared_words, x);
    if (&pipeline != bound_) {
      cmd_.bindPipeline(vk::PipelineBindPoint::eCompute, *pipeline.program);
      bound_ = &pipeline;
    }
    cmd_.pushConstants(*pipeline.layout, vk::ShaderStageFlagBits::eCompute, 0, sizeof(args), &args);
    cmd_.dispatch(static_cast<std::uint32_t>(std::min<Index>(x, owner_.dispatch_limit_)), y, 1);
    ++batch_.counts_.dispatches;
  }

  Device::Shader move_shader(MoveArguments &args) const {
    // Tiled moves retain their movement WG count. Untiled residue chains
    // lost throughput on RTX, but wide shifts benefited on Intel Mesa.
    if (!args.tile && (!owner_.split_driver_ || args.delta < min_vector_words))
      return Device::Shader::move;
    const bool saves = args.tile && args.tile < args.words;
    if (!aligned16(args.source | args.destination | (saves ? args.scratch : 0)) ||
        (args.words | args.delta | args.tile) % 4 != 0)
      return Device::Shader::move;
    // Scale all indices together to preserve the tile count, order and
    // scratch extent. A single streaming tile has no external boundaries.
    args.words /= 4;
    args.delta /= 4;
    args.tile /= 4;
    return Device::Shader::move4;
  }

  void copies(std::span<const Operation> ops, std::span<const ChainArguments> chains = {},
              CopyTail tail = CopyTail::regions) {
    std::vector<vk::BufferCopy> regions;
    for (std::size_t i = 0; i < ops.size();) {
      const auto &op = ops[i++];
      if (op.barrier)
        dependency();
      if (op.chain) {
        auto args = chains[op.chain - 1];
        const bool vectorized = args.words >= min_vector_words && args.words % 4 == 0 &&
            std::all_of(args.address.begin(), args.address.begin() + args.count + 1, aligned16);
        if (vectorized)
          args.words /= 4;
        dispatch(vectorized ? Device::Shader::chain4 : Device::Shader::chain,
                 args, 1 + (args.words - 1) / 128);
        ++batch_.counts_.chain_dispatches;
      } else if (op.move) {
        auto args = *op.move;
        const auto shader = move_shader(args);
        if (args.tile) {
          const auto boundaries = (args.words - 1) / args.tile;
          dispatch(shader, args, 1 + (boundaries * args.delta - 1) / 128);
          dependency();
          args.phase = 1;
          dispatch(shader, args, boundaries + 1);
          dependency(); // Another Move can reuse the same scratch prefix.
        } else {
          dispatch(shader, args, 1 + (args.delta - 1) / 128);
        }
      } else {
        regions.clear();
        const bool split = copy_regions(op.region, owner_.split_driver_, tail, regions);
        if (tail == CopyTail::commands && split) {
          // Experimental control for the copy-tail suite only.
          const auto last = regions.back();
          regions.pop_back();
          begin_movement();
          cmd_.copyBuffer(op.source, op.destination, regions);
          ++batch_.counts_.copy_commands;
          batch_.counts_.copy_regions += regions.size();
          regions.assign(1, last);
        }
        while (!owner_.split_driver_ && tail != CopyTail::commands && i < ops.size() &&
               !ops[i].barrier && !ops[i].move && !ops[i].chain &&
               ops[i].source == op.source && ops[i].destination == op.destination)
          copy_regions(ops[i++].region, false, tail, regions);
        begin_movement();
        cmd_.copyBuffer(op.source, op.destination, regions);
        ++batch_.counts_.copy_commands;
        batch_.counts_.copy_regions += regions.size();
      }
    }
  }

  DagArguments dag_arguments(const CompressedRelocation &plan,
                             const CompressedRelocationPartition &p,
                             std::span<const Slice> backings, Index scratch, bool &direct_only) {
    std::vector<Index> metadata;
    if (plan.nodes.size() > UINT32_MAX || plan.groups.size() > UINT32_MAX ||
        p.runs.size() != plan.nodes.size())
      throw std::length_error("compressed relocation metadata exceeds shader indices");
    const auto to_device = [&](Index logical, Index units) {
      const auto loc = plan.location(logical);
      if (loc.buffer_id >= backings.size())
        throw std::invalid_argument("compressed leaf has an unknown backing");
      return address(part(backings[loc.buffer_id], loc.byte_offset, checked::multiply(units, plan.unit)));
    };
    // The words match the 11 fields of Node in relocation_compressed.comp.
    for (std::size_t i = 0; i < plan.nodes.size(); ++i) {
      const auto &node = plan.nodes[i];
      auto left = node.left, right = node.right;
      if (node.kind == CompressedRelocation::Kind::Leaf && node.writes) {
        const auto &move = plan.moves.at(left);
        left = to_device(move.source, move.length);
        right = to_device(move.destination, move.length);
      }
      const auto &run = p.runs[i];
      metadata.insert(metadata.end(), {static_cast<Index>(node.kind), left, right,
          node.offset, static_cast<Index>(node.stride), node.count, node.edges,
          node.virtuals, run.prefix, run.suffix, run.cuts});
    }
    const auto groups_offset = metadata.size() * sizeof(Index);
    Index workers = 0, scratch_used = 0, logical_workers = 0;
    std::vector<Index> direct_addresses;
    direct_only = true;
    std::uint32_t groups = 0;
    for (const auto &group : plan.groups) {
      const auto count = plan.group_segments(group, p);
      if (!count)
        continue;
      if (plan.nodes.at(group.root).edges > UINT32_MAX)
        throw std::length_error("compressed relocation exceeds Vulkan chain extent");
      logical_workers += count;
      const auto offset = direct_addresses.size();
      Index direct_count = 0;
      if (!p.shared_words && plan.uses_direct_cycle(group, p)) {
        direct_count = plan.nodes[group.root].edges;
        for (Index rank = 0; rank < direct_count; ++rank) {
          const auto edge = plan.edge_at(group.root, 0, rank);
          direct_addresses.push_back(to_device(edge.source, group.width));
        }
      } else {
        direct_only = false;
      }
      // Direct cycles have one worker per offset and no saved boundaries.
      // The low 32 bits index direct_addresses. Bit 32 selects uvec4 loads.
      const bool vectorized = direct_count && group.width >= min_vector_words && group.width % 4 == 0 &&
          std::all_of(direct_addresses.begin() + offset, direct_addresses.end(), aligned16);
      const Index stride = vectorized ? 4 : 1;
      workers += count / stride;
      metadata.insert(metadata.end(), {workers, scratch_used, group.width / stride, group.root,
                                       offset | (Index(vectorized) << 32), direct_count});
      scratch_used += plan.group_scratch(group, p);
      ++groups;
    }
    if (logical_workers != p.segments || scratch_used != p.scratch)
      throw std::logic_error("compressed relocation metadata differs from partition");
    if (direct_addresses.size() > UINT32_MAX)
      throw std::length_error("compressed relocation exceeds direct address index range");
    const auto addresses_offset = metadata.size() * sizeof(Index);
    metadata.insert(metadata.end(), direct_addresses.begin(), direct_addresses.end());
    const auto bytes = metadata.size() * sizeof(Index);
    batch_.metadata_ = owner_.allocate(bytes, true);
    auto mapped = owner_.device_->mapMemory(*batch_.metadata_.memory_, 0, bytes);
    std::memcpy(mapped, metadata.data(), bytes);
    owner_.device_->unmapMemory(*batch_.metadata_.memory_);
    batch_.counts_.metadata_bytes = bytes;
    const auto origin = batch_.metadata_.address();
    return {origin, origin + groups_offset, origin + addresses_offset,
            scratch, workers, p.limit, groups, static_cast<std::uint32_t>(p.scratch != 0)};
  }

  void dag(DagArguments args, bool direct, bool after_copies, std::uint32_t shared_words) {
    if (after_copies)
      barrier(stages_, compute, access_, shader_access);
    const auto shader = direct ? Device::Shader::direct : Device::Shader::dag;
    const auto groups = 1 + (args.workers - 1) / 128;
    if (args.stage_boundaries) {
      dispatch(shader, args, groups);
      barrier(compute, compute, shader_access, shader_access);
      args.stage_boundaries = 0;
    }
    if (shared_words)
      dispatch(Device::Shader::shared, args, args.workers, 1, shared_words);
    else
      dispatch(shader, args, groups);
  }

  void rotate(VulkanRotationArguments args) {
    const bool vectorized = args.chunks == 1 && args.cycles >= min_vector_words &&
                            args.cycles % 4 == 0 && aligned16(args.values);
    const auto groups = vectorized ? (Index(args.cycles) + 511) / 512 : vulkan_rotation_groups(args);
    const auto x = std::min<Index>(groups, owner_.dispatch_limit_);
    const auto y = args.chunks == 1 ? 1 : 1 + (groups - 1) / x;
    if (y > owner_.dispatch_y_)
      throw std::length_error("rotation exceeds Vulkan dispatch extent");
    if (args.chunks > 1) {
      dispatch(Device::Shader::rotate, args, x, static_cast<std::uint32_t>(y));
      dependency();
    }
    args.phase = vectorized ? 2 : 1;
    dispatch(Device::Shader::rotate, args, x, static_cast<std::uint32_t>(y));
  }
};

Batch Device::record(const CompressedRelocation &plan, const CompressedRelocationPartition &p,
                     std::span<const Slice> backings, Slice scratch) {
  if (p.prefer_bands) {
    if (scratch.size < checked::multiply(p.peak_scratch_units(), plan.unit))
      throw std::invalid_argument("Vulkan scratch is smaller than the planned requirement");
    return record_cooperative(plan, p, backings, scratch, {128, 0});
  }
  return record_standard(plan, p, backings, scratch);
}

Batch Device::record_standard(const CompressedRelocation &plan, const CompressedRelocationPartition &p,
                              std::span<const Slice> backings, Slice scratch) {
  if (plan.unit != 4)
    throw std::invalid_argument("Vulkan requires four-byte transfer units");
  if (p.shared_words && (p.shared_words > info_.shared_bytes / 4 || !p.limit ||
                         p.ordered() || !p.waves.empty()))
    throw std::invalid_argument("invalid shared DAG schedule");
  const auto peak = checked::multiply(p.peak_scratch_units(), plan.unit);
  if (scratch.size < peak || (peak && !scratch.buffer))
    throw std::invalid_argument("Vulkan scratch is smaller than the planned requirement");
  validate_backings(backings, scratch);
  for (const auto &b : plan.backings)
    if (b.buffer_id >= backings.size())
      throw std::invalid_argument("compressed relocation has an unknown backing");
  if (p.ordered() && (!p.waves.empty() || p.segments || p.scratch ||
                      p.program.calls != p.program.transfers.size()))
    throw std::logic_error("compressed relocation mixes incompatible schedules");
  const auto reserved = checked::multiply(p.program.peak, plan.unit);
  const auto scratch_address = peak ? address(scratch) : 0;
  const auto tile_address = checked::add(scratch_address, reserved);
  std::vector<Operation> ops;
  std::vector<ChainArguments> chains;
  Hazards hazards;
  Index managed = 0, saved = 0, tiled = 0;
  const auto append = [&](const CompressedRelocationPartition::Transfer &region,
                          bool wave_boundary, ChainArguments *chain = nullptr) {
    const auto endpoint = [&](Location at, bool temporary) {
      if ((!temporary && at.buffer_id >= backings.size()) || (temporary && at.buffer_id))
        throw std::invalid_argument("compressed transfer has an unknown backing");
      auto s = temporary ? scratch : backings[at.buffer_id];
      if (temporary)
        s.size = reserved;
      return part(s, at.byte_offset, region.bytes);
    };
    const auto src = endpoint(region.source, region.source_is_scratch);
    const auto dst = endpoint(region.destination, region.destination_is_scratch);
    const auto words = region.bytes / plan.unit;
    auto &counter = region.destination_is_scratch ? saved : managed;
    counter = checked::add(counter, words);
    if (chain) {
      if (!chain->count) {
        chain->words = static_cast<std::uint32_t>(words);
        chain->address[0] = address(dst);
      }
      chain->address[++chain->count] = address(src);
      return;
    }
    const bool overlap = region.overlapping();
    Operation copy{src.buffer->handle(), dst.buffer->handle(), {src.offset, dst.offset, region.bytes}, {}, 0};
    copy.barrier = (p.ordered() ? hazards.append(src, dst, overlap) : wave_boundary) ||
                   (!ops.empty() && ops.back().chain);
    if (overlap) {
      const auto delta = (std::max(src.offset, dst.offset) - std::min(src.offset, dst.offset)) / plan.unit;
      if (src.buffer != dst.buffer || !delta || delta >= words ||
          (region.tile_words && (region.tile_words <= delta || region.tile_words >= words)))
        throw std::logic_error("invalid overlapping Move geometry");
      if (region.tile_words) {
        const auto heads = (words - 1) / region.tile_words * delta;
        if (heads > p.tile_peak)
          throw std::logic_error("Move exceeds its tile scratch");
        tiled = checked::add(tiled, heads);
      }
      copy.move = MoveArguments{address(src), address(dst), tile_address, words, delta, region.tile_words};
    }
    ops.push_back(copy);
  };

  for (const auto &wave : p.waves) {
    bool boundary = !ops.empty();
    for (const auto &region : wave) {
      append(region, boundary);
      boundary = false;
    }
  }
  auto pending = std::span(p.program.transfers);
  while (!pending.empty()) {
    const auto count = pending.front().chain_length;
    if (!count || count > schedule::max_chain_links || count > pending.size())
      throw std::logic_error("invalid relocation chain length");
    if (count == 1) {
      append(pending.front(), false);
    } else {
      auto &args = chains.emplace_back();
      for (const auto &region : pending.first(count))
        append(region, false, &args);
      Operation op{};
      op.barrier = !ops.empty();
      op.chain = chains.size();
      ops.push_back(op);
    }
    pending = pending.subspan(count);
  }
  Index chain_regions = 0;
  for (const auto &chain : chains)
    chain_regions += chain.count;
  if (chains.size() != p.program.chain_dispatches || chain_regions != p.program.chained_regions ||
      managed != p.wave_units + p.program.managed || saved != p.program.saved ||
      tiled != p.tile_saves || (p.ordered() && managed != plan.writes + p.provisional))
    throw std::logic_error("compressed transfer traffic differs from selected plan");

  auto batch = begin_batch();
  auto &counts = batch.counts_;
  counts.managed_bytes = checked::multiply(checked::add(plan.writes, p.provisional), plan.unit);
  counts.scratch_writes = checked::multiply(p.staged_units(), plan.unit);
  counts.peak_scratch = peak;
  counts.dag_workers = p.segments;
  counts.logical_transfers = ops.size() - chains.size() + chain_regions;
  if (p.segments)
    counts.logical_transfers = checked::add(counts.logical_transfers,
                                           checked::add(plan.writes - p.wave_units, p.scratch));
  if (plan.writes) {
    Encoder encoder(*this, batch, p.segments || p.overlap_moves || !chains.empty());
    encoder.copies(ops, chains);
    if (p.segments) {
      bool direct_only = false;
      const auto args = encoder.dag_arguments(plan, p, backings, scratch_address, direct_only);
      encoder.dag(args, direct_only, !ops.empty(), p.shared_words);
    }
    encoder.finish();
    if (!counts.movement_commands() || counts.movement_commands() > p.command_bound())
      throw std::logic_error("recorded Vulkan commands exceed the schedule bound");
  }
  end_submission(batch);
  return batch;
}

Batch Device::record_cooperative(const CompressedRelocation &plan,
                                 const CompressedRelocationPartition &p,
                                 std::span<const Slice> backings, Slice scratch,
                                 CooperativeOptions options) {
  if (plan.unit != 4 || !std::has_single_bit(options.lanes) || options.lanes < 16 ||
      options.lanes > 128 || options.words_per_lane > 128 ||
      (p.ordered() && (!p.waves.empty() || p.segments || p.scratch)))
    throw std::invalid_argument("invalid cooperative options or schedule");
  validate_backings(backings, scratch);
  if (!plan.writes || p.shared_words)
    return record_standard(plan, p, backings, scratch);
  // Temporary operands that vanish during lowering need no device address.
  // Validate the remaining external writes against the original budget.
  auto program = cooperative::compile(plan, p, backings, scratch, options);
  const auto &stats = program.counts;
  const auto commands = program.steps.size() + p.dag_dispatches() +
      std::count_if(program.steps.begin(), program.steps.end(), [](auto &s) { return s.tile; });
  if (!stats.managed_bytes || commands > schedule::max_commands)
    return record_standard(plan, p, backings, scratch);
  if (stats.peak_scratch > scratch.size || stats.scratch_writes > p.staged_units()*4 ||
      stats.peak_scratch > p.peak_scratch_units()*4)
    throw std::invalid_argument("invalid cooperative scratch extent");
  const auto scratch_address = stats.peak_scratch ? address(scratch) : 0;
  auto batch = begin_batch();
  batch.counts_ = stats;
  batch.counts_.cooperative = true;
  if (stats.metadata_bytes) {
    batch.cooperative_ = allocate(stats.metadata_bytes, true);
    auto mapped = device_->mapMemory(*batch.cooperative_.memory_, 0, stats.metadata_bytes);
    std::memcpy(mapped, program.data.data(), stats.metadata_bytes);
    device_->unmapMemory(*batch.cooperative_.memory_);
  }
  Encoder encoder(*this, batch, true);
  bool first = true;
  for (auto &step : program.steps) {
    if (!first)
      encoder.dependency();
    first = false;
    if (step.words) {
      Operation op{};
      const auto delta = (std::max(step.src, step.dst)-std::min(step.src, step.dst))/4;
      MoveArguments args{step.src, step.dst, scratch_address + p.program.peak*4,
                         step.words, delta, step.tile};
      if (!step.tile && delta < 128) {
        // Too few independent residues to fill a group. Stream one tile
        // in dependency order using shared stripes, without external cuts.
        args.tile = step.words;
        args.phase = 1;
        const auto shader = encoder.move_shader(args);
        encoder.dispatch(shader, args, 1);
      } else {
        op.move = args;
        encoder.copies(std::span(&op, 1), {});
      }
    } else {
      step.args.table = batch.cooperative_.address();
      step.args.scratch = scratch_address;
      encoder.dispatch(step.wave ? Shader::wave : Shader::cooperative,
                       step.args, step.args.groups, 1, options.lanes);
    }
  }
  if (stats.dag_workers) {
    bool direct = false;
    const auto args = encoder.dag_arguments(plan, p, backings, scratch_address, direct);
    batch.counts_.metadata_bytes += stats.metadata_bytes;
    encoder.dag(args, direct, !first, std::min<Index>(128, p.span));
  }
  encoder.finish();
  end_submission(batch);
  return batch;
}

Batch Device::record_copy(std::span<const Slice> backings, Slice destination, CopyTail tail) {
  return record_snapshot({}, backings, destination, true, tail);
}

Batch Device::record_full(std::span<const Move> requested, std::span<const Slice> backings,
                          Slice scratch) {
  return record_snapshot(requested, backings, scratch, false, CopyTail::regions);
}

Batch Device::record_snapshot(std::span<const Move> requested, std::span<const Slice> backings,
                              Slice scratch, bool copy_only, CopyTail tail) {
  validate_backings(backings, scratch);
  for (const auto &move : requested)
    check_move_extents(move, backings);
  const auto moves = normalize_moves(requested, 4);
  auto batch = begin_batch();
  if (copy_only || !moves.empty()) {
    std::vector<Index> offsets;
    Index total = 0;
    std::vector<Operation> ops;
    for (const auto data : backings) {
      offsets.push_back(total);
      if (!data.size)
        continue;
      const auto temp = part(scratch, total, data.size);
      ops.push_back({data.buffer->handle(), temp.buffer->handle(), {data.offset, temp.offset, data.size}, {}, 0});
      total = checked::add(total, data.size);
    }
    auto &counts = batch.counts_;
    counts.peak_scratch = counts.scratch_writes = total;
    bool separate = true;
    for (const auto &move : moves) {
      const auto src = part(scratch, offsets[move.source.buffer_id] + move.source.byte_offset, move.bytes);
      const auto dst = part(backings[move.destination.buffer_id], move.destination.byte_offset, move.bytes);
      ops.push_back({src.buffer->handle(), dst.buffer->handle(), {src.offset, dst.offset, move.bytes}, {}, 0, separate});
      counts.managed_bytes = checked::add(counts.managed_bytes, static_cast<Index>(move.bytes));
      separate = false;
    }
    counts.logical_transfers = ops.size();
    Encoder encoder(*this, batch, false);
    encoder.copies(ops, {}, tail);
    encoder.finish();
  }
  end_submission(batch);
  return batch;
}

Batch Device::record_rotation(std::span<const Move> requested, std::span<const Slice> backings,
                              Slice scratch) {
  validate_backings(backings, scratch);
  for (const auto &move : requested)
    check_move_extents(move, backings);
  const auto moves = normalize_moves(requested, 4);
  if (moves.size() != 2 || !scratch.size)
    throw std::invalid_argument("Rotate requires an adjacent two-range exchange and positive scratch");
  const auto &left = moves.front(), &right = moves.back();
  const auto base = left.source.byte_offset;
  const auto id = left.source.buffer_id;
  if (right.source.buffer_id != id || left.destination.buffer_id != id ||
      right.destination.buffer_id != id || right.source.byte_offset != base + left.bytes ||
      right.destination.byte_offset != base || left.destination.byte_offset != base + right.bytes)
    throw std::invalid_argument("Rotate requires an adjacent two-range exchange in one backing");
  const auto bytes = checked::add(left.bytes, right.bytes);
  auto args = vulkan_rotation_geometry(bytes, left.bytes, scratch.size);
  args.values = address(part(backings[id], base, bytes));
  args.heads = address(scratch);
  auto batch = begin_batch();
  batch.counts_.managed_bytes = bytes;
  batch.counts_.scratch_writes = batch.counts_.peak_scratch = vulkan_rotation_head_bytes(args);
  batch.counts_.logical_transfers = args.words + batch.counts_.scratch_writes / 4;
  Encoder encoder(*this, batch, true);
  encoder.rotate(args);
  encoder.finish();
  end_submission(batch);
  return batch;
}

} // namespace relocation_vk
