// Derived from Vulformer PR #512 (Boost Software License 1.0).
#include "compressed_relocation_program.hpp"

#include "checked.hpp"

#include <algorithm>
#include <limits>
#include <map>
#include <numeric>
#include <stdexcept>

namespace relocation_vk {
namespace {
using Plan = CompressedRelocation;
using Index = Plan::Index;
using Wide = __uint128_t;
constexpr Index max_direct_edges = 8;
constexpr auto absent = std::numeric_limits<Index>::max();

Index add(Index a, Index b) {
  const auto sum = checked::try_add(a, b);
  if (!sum)
    throw std::overflow_error("compressed relocation address space is too large");
  return sum.value();
}

// Never permit an inclusive byte total that cannot be represented by
// the movement owner, even for an unusually large exact rational cap.
Index relocation_allowance(const Plan &plan, Index numerator, Index denominator) {
  if (!denominator || numerator < denominator)
    throw std::invalid_argument("invalid compressed relocation amplification bound");
  if (!plan.unit || plan.writes > absent / plan.unit)
    throw std::overflow_error("compressed relocation payload overflows");
  return static_cast<Index>(std::min<Wide>(Wide(numerator - denominator) * plan.writes / denominator,
                                          absent / plan.unit - plan.writes));
}

Index divide_up(Index n, Index d) {
  return n / d + (n % d != 0);
}

Index cuts(Index n, Index limit) {
  return n ? (n - 1) / limit : 0;
}

Index span(Index n, Index limit) {
  return n ? divide_up(n, divide_up(n, limit)) : 0;
}

struct Interval { Index begin, end; };

std::vector<Interval> difference(std::span<const Interval> a, std::span<const Interval> b) {
  std::vector<Interval> result;
  std::size_t j = 0;
  for (const auto &[begin, end] : a) {
    auto x = begin;
    while (j < b.size() && b[j].end <= x)
      ++j;
    while (j < b.size() && b[j].begin < end) {
      if (x < b[j].begin)
        result.push_back({x, b[j].begin});
      x = b[j].end;
      if (x >= end)
        break;
      ++j;
    }
    if (x < end)
      result.push_back({x, end});
  }
  return result;
}

class Row {
public:
  explicit Row(std::span<const Index> labels)
      : last(labels.back()), previous(labels.size(), absent), next(labels.size(), absent) {
    for (std::size_t i = 1; i < labels.size(); ++i) {
      previous[labels[i]] = labels[i - 1];
      next[labels[i - 1]] = labels[i];
    }
  }
  void pop() {
    last = previous[last];
    if (last != absent)
      next[last] = absent;
  }
  void replace(Index old, Index label) {
    const auto p = previous[old], n = next[old];
    previous[label] = p;
    next[label] = n;
    if (p != absent)
      next[p] = label;
    if (n != absent)
      previous[n] = label;
    else
      last = label;
  }
  void move_last_after(Index label) {
    const auto moved = last;
    pop();
    const auto n = next[label];
    next[label] = moved;
    previous[moved] = label;
    next[moved] = n;
    if (n != absent)
      previous[n] = moved;
    else
      last = moved;
  }
  Index last;
  std::vector<Index> previous, next;
};
} // namespace

CompressedRelocation plan_compressed_relocation(
    std::span<const Move> requested, Index unit) {
  const auto moves = normalize_moves(requested, unit);
  Plan plan;
  plan.unit = unit;
  if (moves.empty())
    return plan;

  // Each backing occupies its own disjoint logical address interval.
  std::map<std::uint32_t, Index> backing_extents;
  for (const auto &move : moves) {
    for (const auto address : {move.source, move.destination}) {
      auto &end = backing_extents[address.buffer_id];
      end = std::max(end, add(address.byte_offset / unit, move.bytes / unit));
    }
  }
  Index base = 0;
  for (auto &[id, end] : backing_extents) {
    // A one-unit hole prevents fusion across a physical buffer boundary.
    if (!plan.backings.empty())
      base = add(base, 1);
    plan.backings.push_back({base, id});
    const auto next = add(base, end);
    end = base;
    base = next;
  }
  const auto logical = [&](Location address) {
    return backing_extents.at(address.buffer_id) + address.byte_offset / unit;
  };
  std::vector<Interval> sources, destinations;
  for (const auto &move : moves) {
    const auto s = logical(move.source), d = logical(move.destination), n = move.bytes / unit;
    plan.moves.push_back({s, d, n, false});
    sources.push_back({s, s + n});
    destinations.push_back({d, d + n});
    plan.writes = add(plan.writes, n);
  }
  std::ranges::sort(destinations, {}, &Interval::begin);
  auto outgoing = difference(destinations, sources);
  auto incoming = difference(sources, destinations);
  std::size_t i = 0, j = 0;
  while (i < outgoing.size() && j < incoming.size()) {
    auto &a = outgoing[i], &b = incoming[j];
    const auto n = std::min(a.end - a.begin, b.end - b.begin);
    plan.moves.push_back({a.begin, b.begin, n, true});
    a.begin += n;
    b.begin += n;
    i += a.begin == a.end;
    j += b.begin == b.end;
  }
  if (i != outgoing.size() || j != incoming.size())
    throw std::logic_error("compressed relocation completion is unbalanced");

  schedule::reduce(plan, 0);
  return plan;
}

// Each stage starts from a completed permutation. Stopping with active
// width <= threshold preserves exactly the endpoint paths for the next step.
std::vector<Plan::Group> schedule::reduce(Plan &plan, Index threshold) {
  using Kind = Plan::Kind;
  if (plan.moves.empty())
    return {};
  // Limit extra work for a candidate independently of complete reduction.
  const auto check_size = [&] {
    if (threshold && plan.nodes.size() >= max_records)
      throw BudgetExceeded{};
  };
  std::vector<Index> lengths, roots, top_labels(plan.moves.size()), bottom_labels;
  lengths.reserve(plan.moves.size());
  roots.reserve(plan.moves.size());
  std::iota(top_labels.begin(), top_labels.end(), Index{0});
  bottom_labels = top_labels;
  std::ranges::sort(top_labels, {}, [&](auto k) { return plan.moves[k].source; });
  std::ranges::sort(bottom_labels, {}, [&](auto k) { return plan.moves[k].destination; });
  for (const auto &m : plan.moves) {
    auto k = lengths.size();
    lengths.push_back(m.length);
    roots.push_back(k);
    check_size();
    plan.nodes.push_back({Kind::Leaf, k, 0, 0, 0, 1, 1,
                          !m.virtual_edge && m.source != m.destination, m.virtual_edge});
  }
  const auto concat = [&](Index a, Index b) {
    const auto &l = plan.nodes[a], &r = plan.nodes[b];
    check_size();
    plan.nodes.push_back({Kind::Concat, a, b, 0, 0, 1, l.edges + r.edges,
                          l.writes + r.writes, l.virtuals + r.virtuals});
    return plan.nodes.size() - 1;
  };
  const auto repeat = [&](Index k, Index offset, std::int64_t stride, Index count) {
    const auto &child = plan.nodes[k];
    check_size();
    plan.nodes.push_back({Kind::Repeat, k, 0, offset, stride, count,
                          child.edges * count, child.writes * count, child.virtuals * count});
    return plan.nodes.size() - 1;
  };

  Index remaining = 0;
  for (const auto n : lengths)
    remaining = add(remaining, n);
  Row top(top_labels), bottom(bottom_labels);
  std::vector<Index> suffix;
  while (remaining > threshold) {
    const auto a = top.last, b = bottom.last;
    if (a == b) {
      remaining -= lengths[a];
      plan.groups.push_back({lengths[a], roots[a]});
      top.pop();
      bottom.pop();
      continue;
    }
    if (lengths[a] == lengths[b]) {
      roots[b] = concat(roots[b], roots[a]);
      remaining -= lengths[a];
      top.pop();
      bottom.pop();
      bottom.replace(a, b);
      continue;
    }

    const bool upper = lengths[a] > lengths[b];
    const auto win = upper ? a : b;
    auto &row = upper ? bottom : top;
    auto &height = lengths[win];
    const auto extend = [&](Index loser, Index offset, std::int64_t stride, Index count) {
      const auto part = repeat(roots[win], offset, stride, count);
      roots[loser] = upper ? concat(roots[loser], part) : concat(part, roots[loser]);
    };
    suffix.clear();
    Index weight = 0;
    for (auto k = row.last; k != win && weight < height; k = row.previous[k]) {
      suffix.push_back(k);
      weight += lengths[k];
    }
    if (weight < height) {
      const auto turns = std::min((height - 1) / weight,
                                  divide_up(remaining - threshold, weight));
      Index prefix = 0;
      for (const auto loser : suffix) {
        prefix += lengths[loser];
        const auto offset = height - prefix;
        // For one turn the stride is unused. For two or more it fits int64.
        const auto stride = turns > 1 ? static_cast<std::int64_t>(weight) : 0;
        if (upper)
          extend(loser, offset, -stride, turns);
        else
          extend(loser, offset - (turns - 1) * weight, stride, turns);
      }
      height -= turns * weight;
      remaining -= turns * weight;
    }
    while (remaining > threshold && row.last != win && height > lengths[row.last]) {
      const auto loser = row.last;
      const auto n = lengths[loser];
      height -= n;
      remaining -= n;
      extend(loser, height, 0, 1);
      row.move_last_after(win);
    }
  }
  std::vector<Plan::Group> active;
  for (auto i = top.last; i != absent; i = top.previous[i])
    active.push_back({lengths[i], roots[i]});
  return active;
}

Location CompressedRelocation::location(Index address) const {
  const auto &buffer = *std::prev(std::ranges::upper_bound(backings, address, {}, &Backing::origin));
  return {buffer.buffer_id, (address - buffer.origin) * unit};
}

CompressedRelocation::Move CompressedRelocation::edge_at(Index root, Index offset, Index rank) const {
  for (;;) {
    const auto &node = nodes[root];
    switch (node.kind) {
    case Kind::Leaf: {
      const auto &m = moves[node.left];
      return {m.source + offset, m.destination + offset, 1, m.virtual_edge};
    }
    case Kind::Concat:
      if (rank < nodes[node.left].edges) {
        root = node.left;
      } else {
        rank -= nodes[node.left].edges;
        root = node.right;
      }
      break;
    case Kind::Repeat: {
      const auto edges = nodes[node.left].edges;
      offset += node.offset + (rank / edges) * static_cast<Index>(node.stride);
      rank %= edges;
      root = node.left;
      break;
    }
    }
  }
}

CompressedRelocation::Index CompressedRelocation::virtual_rank(Index root, Index ordinal) const {
  Index rank = 0;
  for (;;) {
    const auto &node = nodes[root];
    if (node.kind == Kind::Leaf)
      return rank;
    const auto &left = nodes[node.left];
    if (node.kind == Kind::Repeat) {
      rank += (ordinal / left.virtuals) * left.edges;
      ordinal %= left.virtuals;
      root = node.left;
    } else if (ordinal < left.virtuals) {
      root = node.left;
    } else {
      ordinal -= left.virtuals;
      rank += left.edges;
      root = node.right;
    }
  }
}

CompressedRelocation::Partition CompressedRelocation::partition(Index limit, bool closed_only) const {
  if (!limit)
    throw std::invalid_argument("compressed relocation segment limit is zero");
  Partition result;
  result.limit = limit;
  result.closed_only = closed_only;
  result.runs.reserve(nodes.size());
  for (const auto &node : nodes) {
    RunSummary out;
    if (!node.virtuals) {
      out.prefix = out.suffix = node.edges;
    } else if (node.kind == Kind::Concat) {
      const auto &l = result.runs[node.left], &r = result.runs[node.right];
      if (!nodes[node.left].virtuals) {
        out = r;
        out.prefix += nodes[node.left].edges;
      } else if (!nodes[node.right].virtuals) {
        out = l;
        out.suffix += nodes[node.right].edges;
      } else {
        const auto bridge = l.suffix + r.prefix;
        out = {l.prefix, r.suffix, l.cuts + r.cuts + cuts(bridge, limit),
               std::max({l.longest, r.longest, bridge}),
               std::max({l.span, r.span, span(bridge, limit)})};
      }
    } else if (node.kind == Kind::Repeat) {
      out = result.runs[node.left];
      const auto bridge = out.suffix + out.prefix;
      out.cuts *= node.count;
      if (node.count > 1) {
        out.cuts += (node.count - 1) * cuts(bridge, limit);
        out.longest = std::max(out.longest, bridge);
        out.span = std::max(out.span, span(bridge, limit));
      }
    }
    result.runs.push_back(out);
  }
  for (const auto &g : groups) {
    const auto &node = nodes[g.root];
    if (!node.writes || (closed_only && node.virtuals))
      continue;
    result.scratch += group_scratch(g, result);
    result.segments += group_segments(g, result);
    const auto &run = result.runs[g.root];
    const auto boundary = node.virtuals ? run.prefix + run.suffix : node.edges;
    result.longest = std::max({result.longest, run.longest, boundary});
    result.span = std::max({result.span, run.span, span(boundary, limit)});
  }
  return result;
}

CompressedRelocation::Index CompressedRelocation::group_segments(
    const Group &g, const Partition &p) const {
  const auto &node = nodes[g.root];
  if (p.ordered() || !node.writes || (p.closed_only && node.virtuals))
    return 0;
  if (!node.virtuals)
    return g.width * divide_up(node.edges, p.limit);
  return g.width * node.virtuals + group_scratch(g, p);
}

bool CompressedRelocation::uses_direct_cycle(const Group &group, const Partition &p) const {
  const auto &node = nodes[group.root];
  return !p.ordered() && node.edges >= 2 && node.edges <= max_direct_edges &&
         node.writes == node.edges && node.edges <= p.limit;
}

CompressedRelocation::Index CompressedRelocation::group_scratch(
    const Group &g, const Partition &p) const {
  const auto &node = nodes[g.root];
  if (p.ordered() || !node.writes || (p.closed_only && node.virtuals))
    return 0;
  if (!node.virtuals)
    return node.edges > p.limit ? g.width * divide_up(node.edges, p.limit) : 0;
  const auto &run = p.runs[g.root];
  return g.width * (run.cuts + cuts(run.prefix + run.suffix, p.limit));
}

CompressedRelocation::Partition CompressedRelocation::choose_partition(
    Index scratch_bytes, Index numerator, Index denominator, bool closed_only) const {
  const auto by_writes = relocation_allowance(*this, numerator, denominator);
  const auto budget = static_cast<Index>(std::min<Wide>(scratch_bytes / unit, by_writes));
  Index lo = 1, hi = std::max(Index{1}, partition(absent, closed_only).longest);
  while (lo < hi) {
    const auto mid = lo + (hi - lo) / 2;
    if (partition(mid, closed_only).scratch <= budget)
      hi = mid;
    else
      lo = mid + 1;
  }
  return partition(lo, closed_only);
}

CompressedRelocation::Shape CompressedRelocation::shape() const {
  const auto summary = partition(absent);
  Shape result;
  for (const auto &g : groups) {
    const auto &node = nodes[g.root];
    if (!node.writes)
      continue;
    result.max_width = std::max(result.max_width, g.width);
    if (node.virtuals) {
      const auto &run = summary.runs[g.root];
      result.open_paths += g.width * node.virtuals;
      result.open_units += g.width * node.writes;
      result.max_open = std::max({result.max_open, run.longest, run.prefix + run.suffix});
    } else {
      result.max_closed = std::max(result.max_closed, node.edges);
    }
  }
  return result;
}

namespace {
constexpr Index min_tile_words = schedule::tile_units, max_tile_delta = 16384;

// Charge every Move boundary save, even when a later Move can reuse the
// same words. Ordered schedules reserve the low end for live saved values.
void account_transfer(Plan::Partition &p, Plan::Partition::Transfer &move, Index unit,
                      Index free_units, Index &remaining_writes) {
  if (!move.overlapping()) {
    ++p.copy_regions;
    return;
  }
  ++p.overlap_moves;
  ++p.move_dispatches;
  const auto words = move.bytes / unit;
  p.overlap_units += words;
  const auto delta = (std::max(move.source.byte_offset, move.destination.byte_offset) -
                      std::min(move.source.byte_offset, move.destination.byte_offset)) / unit;
  if (!delta)
    throw std::logic_error("identity reached relocation Move lowering");
  const auto boundaries = std::min(words - 1, std::min(free_units, remaining_writes) / delta);
  if (boundaries && words > min_tile_words && delta < max_tile_delta) {
    const auto tile = std::max({min_tile_words, delta + 1, divide_up(words, boundaries + 1)});
    if (tile < words) {
      const auto staged = (words - 1) / tile * delta;
      move.tile_words = tile;
      remaining_writes -= staged;
      p.tile_saves += staged;
      p.tile_peak = std::max(staged, p.tile_peak);
      ++p.move_dispatches;
    }
  }
}

// A single displacement chain would serialize a large skewed exchange.
// Reserve only enough scratch for its tile boundaries, at most a quarter
// of the grant, and release any unused portion for other tiled Moves.
Index tile_reserve(const Plan &plan, Index capacity) {
  Index reserve = 0;
  for (const auto &m : plan.moves) {
    const auto delta = std::max(m.source, m.destination) - std::min(m.source, m.destination);
    if (!m.virtual_edge && delta < m.length / 2 && delta < min_tile_words)
      reserve = std::max<Index>(reserve, std::min<Wide>(capacity / 4,
          Wide((m.length - 1) / min_tile_words) * delta));
  }
  return reserve;
}
} // namespace

CompressedRelocation::Partition CompressedRelocation::choose_execution(
    const Options &options) const {
  const auto scratch_bytes = options.scratch_bytes;
  const auto numerator = options.write_numerator, denominator = options.write_denominator;
  if (!writes || options.mode == Mode::dag) {
    auto dag = choose_partition(scratch_bytes, numerator, denominator);
    dag.lowering_reason = "dag";
    return dag;
  }
  // Bound the candidate before any Vulkan preparation. The complete input
  // remains available for compressed execution if the trial exceeds a limit.
  constexpr std::size_t max_operations = schedule::max_commands, max_interval_visits = 1u << 20;
  const auto extra = relocation_allowance(*this, numerator, denominator);
  const auto geometry = shape();
  // Bound exploration by visits, regions and commands regardless of wave count.
  const auto scratch_units = scratch_bytes / unit;
  const bool auto_bands = options.mode == Mode::automatic && options.automatic_bands;
  const auto compute = [&](std::string_view reason) {
    std::string_view rejection;
    // Short cycles fit in the direct shader's private words. Compile every
    // other closed layout and any unfinished open trial with a funded grant.
    const bool forced_program = options.mode == Mode::snapshot || options.mode == Mode::reuse;
    if (options.mode != Mode::waves && scratch_units && extra &&
        (forced_program || geometry.open_units || geometry.max_closed > max_direct_edges)) {
      const auto reserved = options.boundary_staging ? tile_reserve(*this, scratch_units) : 0;
      const auto capacity = scratch_units - reserved;
      auto program = schedule::select_program(*this, capacity, extra, options);
      rejection = program.rejection;
      if (rejection.empty()) {
        Partition ordered;
        ordered.lowering_reason = program.stages > 1 ? "reuse" : "snapshot";
        if (reason.starts_with("open_paths_exceed"))
          ordered.fallback_reason = reason;
        ordered.provisional = program.managed - writes;
        ordered.program = std::move(program);
        auto remaining = extra - ordered.extra_write_units();
        for (auto &move : ordered.program.transfers)
          account_transfer(ordered, move, unit,
                           options.boundary_staging ? scratch_units - ordered.program.peak : 0, remaining);
        // Group equal-width links once before applying the physical
        // ceiling. The independent expansion bound already passed.
        auto pending = std::span(ordered.program.transfers);
        while (!pending.empty()) {
          const auto links = options.chain_dispatch ? schedule::copy_chain_size(pending) : 1;
          if (links > 1) {
            static_assert(schedule::max_chain_links <= UINT8_MAX);
            pending.front().chain_length = static_cast<std::uint8_t>(links);
            ordered.program.chained_regions += links;
            ++ordered.program.chain_dispatches;
          }
          pending = pending.subspan(links);
        }
        if (options.logical_command_limit && ordered.program.calls > max_operations)
          rejection = "program_logical_command_limit";
        else if (ordered.command_bound() <= max_operations) {
          // Reuse rotations amortize descriptor setup across many chains.
          ordered.prefer_bands = auto_bands && ordered.program.stages > 1 &&
                                 ordered.program.chain_dispatches >= 64;
          return ordered;
        } else
          rejection = "program_command_limit";
      }
    }
    auto result = choose_partition(scratch_bytes, numerator, denominator);
    result.lowering_reason = reason;
    if (rejection.empty() && options.mode != Mode::automatic)
      rejection = options.mode == Mode::waves ? reason : "scratch_or_write_limit";
    result.program.rejection = rejection;
    return result;
  };
  if (options.mode == Mode::snapshot || options.mode == Mode::reuse)
    return compute("forced_program");
  if (!geometry.open_units)
    return compute("closed_only");
  auto result = choose_partition(scratch_bytes, numerator, denominator, true);

  std::vector<Move> pending, next;
  for (const auto &move : moves)
    if (!move.virtual_edge && move.source != move.destination)
      pending.push_back(move);
  std::ranges::sort(pending, {}, &Move::destination);

  // pending is in destination order. Every surviving piece of a move
  // stays within that move's disjoint source interval, in the same order.
  // Sort once, then replace each source index by its range of survivors.
  std::vector<std::size_t> sources(pending.size()), next_sources, starts;
  std::iota(sources.begin(), sources.end(), 0);
  std::ranges::sort(sources, {}, [&](auto i) { return pending[i].source; });
  std::size_t visits = 0;
  Index copied = 0;
  // Charge extra writes across every tiled Move and the closed partition.
  // The payload scratch is reused after each Move's final reader.
  Index remaining_writes = extra - result.scratch;
  const auto pair = [](const auto &copy) {
    return std::pair(copy.source.buffer_id, copy.destination.buffer_id);
  };
  while (copied < geometry.open_units) {
    if (pending.size() > max_interval_visits - visits)
      return compute("open_paths_exceed_interval_visit_limit");
    visits += pending.size();
    starts.clear();
    starts.reserve(pending.size() + 1);

    std::vector<relocation_vk::Move> wave;
    next.clear();
    std::size_t first = 0;
    for (const auto &move : pending) {
      starts.push_back(next.size());
      const auto dest_end = move.destination + move.length;
      const auto source_end = move.source + move.length;
      auto remainder = move.destination;
      bool too_many = false;
      const auto keep_until = [&](Index end) {
        if (remainder < end)
          next.push_back({move.source + (remainder - move.destination),
                          remainder, end - remainder, false});
      };
      const auto emit = [&](Index begin, Index end) {
        if (begin >= end)
          return;
        if (++result.wave_intersections > max_operations) {
          too_many = true;
          return;
        }
        keep_until(begin);
        const auto src = move.source + (begin - move.destination);
        append_move(wave,
            {location(src), location(begin), static_cast<std::size_t>((end - begin) * unit)});
        copied += end - begin;
        remainder = end;
      };
      const auto allow = [&](Index begin, Index end) {
        if (begin >= end)
          return;
        const auto read = move.source + (begin - move.destination);
        const auto intersection_begin = std::max(begin, move.source);
        const auto intersection_end = std::min(end, source_end);
        if (intersection_begin >= intersection_end ||
            (read <= intersection_begin && intersection_end <= read + (end - begin))) {
          emit(begin, end);
        } else {
          // The chosen read interval does not cover all of the old values
          // in this destination. Retain its ordinary reverse-wave ends.
          emit(begin, intersection_begin);
          emit(intersection_end, end);
        }
      };
      auto begin = move.destination;
      while (first < sources.size() && pending[sources[first]].source + pending[sources[first]].length <= begin)
        ++first;
      for (auto i = first; i < sources.size() && pending[sources[i]].source < dest_end; ++i) {
        if (++visits > max_interval_visits)
          return compute("open_paths_exceed_interval_visit_limit");
        const auto &other = pending[sources[i]];
        if (&other == &move)
          continue;
        allow(begin, other.source);
        begin = std::max(begin, other.source + other.length);
        if (begin >= dest_end)
          break;
      }
      allow(begin, dest_end);
      if (too_many)
        return compute("open_paths_exceed_region_limit");
      keep_until(dest_end);
    }
    if (wave.empty() || copied > geometry.open_units)
      throw std::logic_error("reverse Move waves differ from the compressed open paths");
    if (!std::ranges::is_sorted(wave, {}, pair))
      std::ranges::stable_sort(wave, {}, pair);

    auto &emitted = result.waves.emplace_back();
    emitted.reserve(wave.size());
    for (const auto &copy : wave) {
      Partition::Transfer move{copy};
      account_transfer(result, move, unit, options.boundary_staging ? scratch_units : 0, remaining_writes);
      if (!move.overlapping())
        result.wave_pairs += emitted.empty() || emitted.back().overlapping() ||
                             pair(emitted.back()) != pair(move);
      emitted.push_back(move);
    }
    if (result.command_bound() > max_operations)
      return compute("open_paths_exceed_command_limit");
    if (copied == geometry.open_units)
      break;
    starts.push_back(next.size());
    next_sources.clear();
    next_sources.reserve(next.size());
    for (auto parent : sources)
      for (auto i = starts[parent]; i < starts[parent + 1]; ++i)
        next_sources.push_back(i);
    sources.swap(next_sources);
    pending.swap(next);
  }
  result.wave_units = copied;
  // Prefer dense copy batches or a long untiled Move with very few
  // independent residues. Keep mixed cursor schedules on their own path.
  if (auto_bands && !result.segments) {
    result.prefer_bands = result.copy_regions >= 64 && result.copy_regions >= 2 * result.wave_pairs;
    if (result.overlap_moves == 1 && !result.copy_regions && !result.tile_saves &&
        result.overlap_units >= schedule::tile_units) {
      const auto &move = result.waves.front().front();
      const auto a = move.source.byte_offset, b = move.destination.byte_offset;
      result.prefer_bands = (std::max(a, b) - std::min(a, b)) / unit < 128;
    }
  }
  result.lowering_reason = result.overlap_moves ? "bounded_open_moves" : "bounded_open_paths";
  return result;
}

// Internal runs occur in DAG order, followed by the root's wraparound run.
// Counts let one worker locate its run and credit without visiting other runs.
CompressedRelocation::Segment CompressedRelocation::segment(
    const Group &g, const Partition &p, Index worker) const {
  const auto &root = nodes[g.root];
  const auto x = worker % g.width, ordinal = worker / g.width;
  Index k = ordinal, start = 0, n = root.edges, preceding_paths = 0;
  const auto internal = [&](Index id) {
    return nodes[id].virtuals ? nodes[id].virtuals - 1 + p.runs[id].cuts : 0;
  };
  if (root.virtuals) {
    const auto &run = p.runs[g.root];
    if (k >= internal(g.root)) {
      k -= internal(g.root);
      preceding_paths = root.virtuals - 1;
      start = n - run.suffix;
      n = run.suffix + run.prefix;
    } else {
      auto id = g.root;
      for (;;) {
        const auto &node = nodes[id], &left = nodes[node.left];
        const auto &a = p.runs[node.left];
        const auto on_left = internal(node.left);
        if (node.kind == Kind::Repeat) {
          const auto bridge = a.suffix + a.prefix;
          const auto period = on_left + divide_up(bridge, p.limit);
          const auto turn = k / period;
          k %= period;
          preceding_paths += turn * left.virtuals;
          start += turn * left.edges;
          if (k < on_left) {
            id = node.left;
          } else {
            k -= on_left;
            preceding_paths += left.virtuals - 1;
            start += left.edges - a.suffix;
            n = bridge;
            break;
          }
        } else {
          if (k < on_left) {
            id = node.left;
            continue;
          }
          k -= on_left;
          const auto &right = nodes[node.right];
          const auto bridge = a.suffix + p.runs[node.right].prefix;
          const auto between = left.virtuals && right.virtuals ? divide_up(bridge, p.limit) : 0;
          if (k < between) {
            preceding_paths += left.virtuals - 1;
            start += left.edges - a.suffix;
            n = bridge;
            break;
          }
          k -= between;
          preceding_paths += left.virtuals;
          start += left.edges;
          id = node.right;
        }
      }
    }
  }
  const auto count = divide_up(n, p.limit);
  const auto lo = static_cast<Index>(Wide(k) * n / count);
  const auto hi = static_cast<Index>(Wide(k + 1) * n / count);
  Segment result{g.root, x, static_cast<Index>((Wide(start) + lo) % root.edges),
                 hi - lo, {}};
  if (root.virtuals ? k != 0 : count > 1)
    result.scratch = (ordinal - preceding_paths - (root.virtuals != 0)) * g.width + x;
  return result;
}
} // namespace relocation_vk
