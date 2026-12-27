#include "cooperative.hpp"
#include "checked.hpp"
#include "compressed_relocation_program.hpp"

#include <algorithm>
#include <map>
#include <stdexcept>

namespace relocation_vk::cooperative {
namespace {
using Transfer = CompressedRelocationPartition::Transfer;
using Transfers = std::span<const Transfer>;

std::uint32_t narrow(Index n) {
  if (n > UINT32_MAX)
    throw std::length_error("cooperative descriptor exceeds 32 bits");
  return static_cast<std::uint32_t>(n);
}

Index location(Slice view, Index offset, Index bytes) {
  if (!view.buffer || !bytes || (offset | bytes) % 4 || offset > view.size ||
      bytes > view.size - offset)
    throw std::invalid_argument("invalid cooperative transfer");
  return checked::add(view.buffer->address(), checked::add(view.offset, offset));
}

struct Builder {
  std::span<const Slice> backings;
  Slice scratch;
  CooperativeOptions options;
  Program out{};
  std::vector<Index> descriptors{};
  std::map<Index, Index> occupied{};
  Index groups = 0;
  bool rotating = false, wave = false;

  Index at(Location loc, Index bytes, bool temporary = false) const {
    if (loc.buffer_id >= (temporary ? 1 : backings.size()))
      throw std::invalid_argument("unknown cooperative backing");
    return location(temporary ? scratch : backings[loc.buffer_id], loc.byte_offset, bytes);
  }

  void flush() {
    if (!groups)
      return;
    auto &step = out.steps.emplace_back();
    step.wave = wave;
    auto &args = step.args;
    args.base = narrow(out.data.size());
    args.records = narrow(descriptors.size() / 4);
    args.groups = narrow(groups);
    out.data.insert(out.data.end(), descriptors.begin(), descriptors.end());
    out.counts.rotation_batches += rotating;
    out.counts.cooperative_groups += groups;
    out.counts.lane_slots += groups * options.lanes;
    groups = 0;
    descriptors.clear();
    occupied.clear();
    rotating = false;
  }

  // A batch owns every band it touches, including read-only bands. This
  // conservative test also cuts dependencies on reused scratch slots.
  void chain(std::span<const Index> bands, Index bytes, bool rotation) {
    const Index words = bytes / 4;
    // Each chain lane owns the same offset in every band. Only the
    // independent wave shader can also handle an incomplete last vector.
    const bool vectorized = (wave || words % 4 == 0) &&
        std::ranges::all_of(bands, [](Index address) { return address % 16 == 0; });
    const Index lanes = vectorized ? (words + 3) / 4 : words;
    const Index tiles = (lanes + options.lanes - 1) / options.lanes;
    if (groups + tiles > UINT32_MAX || rotating != rotation)
      flush();
    for (auto start : bands) {
      const auto it = occupied.lower_bound(start);
      if ((it != occupied.end() && it->first < start + bytes) ||
          (it != occupied.begin() && std::prev(it)->second > start)) {
        flush();
        break;
      }
    }
    for (auto start : bands)
      occupied.emplace(start, start + bytes);
    rotating = rotation;
    // low byte = store count, bit 8 distinguishes simultaneous rotation
    // from a sequential chain that may return to its first destination.
    // Bit 9 selects four words per lane for an aligned chain.
    const auto flags = (bands.size() - 1) | (rotation ? 256u : 0u) | (vectorized ? 512u : 0u);
    descriptors.insert(descriptors.end(), {groups, narrow(words), narrow(out.data.size()), flags});
    out.data.insert(out.data.end(), bands.begin(), bands.end());
    groups += tiles;
    out.counts.active_lanes += lanes;
    out.counts.rotations += rotation;
  }

  // Recognize independent save/rotate/restore slices before the terminal
  // snapshot. Each slice uses scratch offset zero, with one final reader.
  std::size_t rotations(Transfers ops) {
    std::size_t i = 0;
    std::vector<Index> bands, sorted;
    while (i < ops.size()) {
      const auto &first = ops[i];
      if (!first.destination_is_scratch || first.destination.byte_offset || first.source_is_scratch)
        break;
      bands.clear();
      bands.push_back(at(first.source, first.bytes));
      auto j = i + 1;
      bool restored = false;
      for (; j < ops.size() && bands.size() <= 128; ++j) {
        const auto &t = ops[j];
        if (t.bytes != first.bytes || t.destination_is_scratch || t.destination != ops[j - 1].source ||
            t.tile_words)
          break;
        if (t.source_is_scratch) {
          if (t.source != first.destination)
            break;
          restored = true;
          bands.push_back(bands.front());
          break;
        }
        bands.push_back(at(t.source, t.bytes));
      }
      if (!restored || bands.size() < 3 || bands.size() > 129)
        break;
      sorted.assign(bands.begin(), bands.end() - 1);
      std::ranges::sort(sorted);
      if (std::adjacent_find(sorted.begin(), sorted.end(),
                             [&](Index a, Index b) { return b - a < first.bytes; }) != sorted.end())
        break;
      chain(bands, first.bytes, true);
      i = j + 1;
    }
    flush();
    return i;
  }

  void ordinary(Transfers ops, bool reverse_wave = false) {
    wave = reverse_wave;
    while (!ops.empty()) {
      const auto &first = ops.front();
      const auto n = wave ? 1 : schedule::copy_chain_size(ops);
      const auto bytes = first.bytes;
      std::array<Index, schedule::max_chain_links + 1> bands;
      bands[0] = at(first.destination, bytes, first.destination_is_scratch);
      for (std::size_t i = 0; i < n; ++i) {
        const auto &t = ops[i];
        bands[i + 1] = at(t.source, bytes, t.source_is_scratch);
        if (t.destination_is_scratch) {
          out.counts.scratch_writes += bytes;
          out.counts.peak_scratch =
              std::max(out.counts.peak_scratch, t.destination.byte_offset + bytes);
        }
      }
      if (first.overlapping()) {
        flush();
        auto &m = out.steps.emplace_back();
        m.src = bands[1];
        m.dst = bands[0];
        m.words = bytes / 4;
        m.tile = first.tile_words;
      } else {
        chain(std::span(bands).first(n + 1), bytes, false);
      }
      ops = ops.subspan(n);
    }
    flush();
    wave = false;
  }

  bool cycles(Transfers ops);
};

// A terminal snapshot saves disjoint sources, then writes each destination
// once. Prove that the tail is a permutation before splitting into WG tiles.
// Bound temporary CPU storage independently of backing size.
bool Builder::cycles(Transfers ops) {
  if (!options.words_per_lane || ops.empty())
    return false;
  constexpr Index limit = 1u << 20;
  Index saved = 0, words = 0;
  std::size_t first = 0;
  for (const auto &t : ops) {
    if (t.destination_is_scratch) {
      if (words || t.source_is_scratch || t.destination.byte_offset != saved * 4)
        return false;
      saved += t.bytes / 4;
      ++first;
    } else {
      words += t.bytes / 4;
    }
    if (words > limit || saved > limit || t.tile_words)
      return false;
  }
  if (!words || !saved || saved > words)
    return false;
  struct Range {
    Index start, length, index;
  };
  std::vector<Range> ranges;
  std::vector<Index> frozen, dest;
  frozen.reserve(saved);
  dest.reserve(words);
  for (const auto &t : ops.first(first)) {
    const auto src = at(t.source, t.bytes);
    for (Index i = 0; i < t.bytes; i += 4)
      frozen.push_back(src + i);
  }
  for (const auto &t : ops.subspan(first)) {
    const auto dst = at(t.destination, t.bytes);
    ranges.push_back({dst, t.bytes, dest.size()});
    for (Index i = 0; i < t.bytes; i += 4)
      dest.push_back(dst + i);
  }
  std::ranges::sort(ranges, {}, &Range::start);
  for (std::size_t i = 1; i < ranges.size(); ++i)
    if (ranges[i - 1].start + ranges[i - 1].length > ranges[i].start)
      return false;
  std::vector<std::uint32_t> next(words, UINT32_MAX);
  std::uint32_t index = 0;
  const Range *last = nullptr;
  for (const auto &t : ops.subspan(first)) {
    const auto src = t.source_is_scratch ? 0 : at(t.source, t.bytes);
    const auto offset = t.source.byte_offset / 4;
    if (t.source_is_scratch && offset + t.bytes / 4 > saved)
      return false;
    for (Index j = 0; j < t.bytes / 4; ++j) {
      const auto addr = t.source_is_scratch ? frozen[offset + j] : src + 4 * j;
      if (!last || addr < last->start || addr >= last->start + last->length) {
        const auto it = std::ranges::upper_bound(ranges, addr, {}, &Range::start);
        if (it == ranges.begin())
          return false;
        last = &*std::prev(it);
        if (addr >= last->start + last->length)
          return false;
      }
      auto &link = next[last->index + (addr - last->start) / 4];
      // A managed source already written would refer to a new value.
      if (link != UINT32_MAX || (!t.source_is_scratch && last->index < index - j))
        return false;
      link = index++;
    }
  }
  const Index width = options.words_per_lane * Index(options.lanes);
  const auto begin = out.data.size();
  Index slots = 0, active = 0;
  for (std::uint32_t root = 0; root < words; ++root) {
    if (next[root] == UINT32_MAX)
      continue;
    auto cursor = root;
    do {
      const auto src = dest[cursor];
      const auto base = out.data.size();
      do {
        const auto n = next[cursor];
        next[cursor] = UINT32_MAX;
        cursor = n;
        out.data.push_back(dest[cursor]);
      } while (cursor != root && out.data.size() - base < width);
      const Index length = out.data.size() - base;
      active += (length + options.words_per_lane - 1) / options.words_per_lane;
      const Index slot = cursor == root && src == dest[root] ? 0 : ++slots;
      descriptors.insert(descriptors.end(), {base, length, src, slot});
    } while (cursor != root);
  }
  if (slots > saved) {
    out.data.resize(begin);
    descriptors.clear();
    return false;
  }
  const auto count = narrow(descriptors.size() / 4);
  Arguments args{0, 0, narrow(out.data.size()), count, count, 2, options.words_per_lane};
  out.data.insert(out.data.end(), descriptors.begin(), descriptors.end());
  if (slots) {
    auto &save = out.steps.emplace_back().args;
    save = args;
    save.mode = 1;
    save.groups = (count + options.lanes - 1) / options.lanes;
  }
  out.steps.emplace_back().args = args;
  out.counts.active_lanes += active;
  out.counts.lane_slots += Index(count) * options.lanes;
  out.counts.cycle_groups = count;
  out.counts.cooperative_groups += count;
  out.counts.scratch_writes += slots * 4;
  out.counts.peak_scratch = std::max(out.counts.peak_scratch, slots * 4);
  return true;
}

} // namespace

Program compile(const CompressedRelocation &plan, const CompressedRelocationPartition &p,
                std::span<const Slice> backings, Slice scratch, CooperativeOptions options) {
  Builder b{backings, scratch, options};
  auto &c = b.out.counts;
  c.managed_bytes = (plan.writes + p.provisional) * 4;
  c.logical_transfers = p.program.calls;
  for (const auto &wave : p.waves) {
    b.ordinary(wave, true);
    c.logical_transfers += wave.size();
  }
  if (p.ordered()) {
    Transfers ops = p.program.transfers;
    // Interspersed blocked repeats may interrupt a run of rotations. Keep
    // these operations ordered, then resume at the next independent slice.
    // A discarded save cannot feed a later read, even across batch cuts.
    Index initialized = 0;
    auto available = [&](const Transfer &t) {
      if (t.source_is_scratch && checked::add(t.source.byte_offset, Index(t.bytes)) > initialized)
        return false;
      if (t.destination_is_scratch && t.destination.byte_offset <= initialized)
        initialized = std::max(initialized, checked::add(t.destination.byte_offset, Index(t.bytes)));
      return true;
    };
    if (p.program.stages > 1) {
      while (!ops.empty()) {
        const auto skip = b.rotations(ops);
        if (skip) {
          initialized = 0;
          ops = ops.subspan(skip);
        }
        if (ops.empty())
          break;
        const auto next = std::ranges::find_if(ops.subspan(1), [](const auto &t) {
          return t.destination_is_scratch && !t.destination.byte_offset;
        });
        const auto n = static_cast<std::size_t>(next - ops.subspan(1).begin()) + 1;
        if (n == ops.size())
          break;
        if (!std::ranges::all_of(ops.first(n), available))
          return {};
        b.ordinary(ops.first(n));
        ops = ops.subspan(n);
      }
    }
    if (!std::ranges::all_of(ops, available))
      return {};
    if (!b.cycles(ops))
      b.ordinary(ops);
  }
  if (p.segments) {
    const auto direct = [&](const auto &g) {
      return !plan.group_segments(g, p) || plan.uses_direct_cycle(g, p);
    };
    if (std::ranges::all_of(plan.groups, direct)) {
      for (const auto &g : plan.groups) {
        if (!plan.group_segments(g, p))
          continue;
        std::vector<Index> bands;
        for (auto rank = plan.nodes[g.root].edges; rank; --rank) {
          const auto edge = plan.edge_at(g.root, 0, rank - 1);
          bands.push_back(b.at(plan.location(edge.source), g.width * 4));
        }
        bands.push_back(bands.front());
        b.chain(bands, g.width * 4, true);
      }
      b.flush();
    } else {
      c.dag_workers = p.segments;
    }
    c.logical_transfers += plan.writes - p.wave_units + p.scratch;
  }
  c.scratch_writes += (p.tile_saves + p.scratch) * 4;
  if (p.tile_saves || p.scratch)
    c.peak_scratch = std::max(c.peak_scratch, p.peak_scratch_units() * 4);
  c.metadata_bytes = b.out.data.size() * sizeof(Index);
  return std::move(b.out);
}

} // namespace relocation_vk::cooperative
