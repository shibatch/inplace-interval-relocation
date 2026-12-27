// Derived from Vulformer PR #512 (Boost Software License 1.0).
#include "compressed_relocation_program.hpp"

#include "checked.hpp"

#include <array>
#include <limits>
#include <stdexcept>

namespace relocation_vk::schedule {
namespace {
using Plan = CompressedRelocation;
using Program = Plan::Partition::Program;
using Index = Plan::Index;
constexpr auto none = std::numeric_limits<Index>::max();

// A repeated path can run in either direction. Each displacement is within
// the original interval, even when the order of its occurrences is reversed.
Index offset(const Plan::Node &node, Index i) {
  return node.offset + i * static_cast<Index>(node.stride);
}

Index distance(Index a, Index b) {
  return a < b ? b - a : a - b;
}

// Shared uses may only borrow scratch free at every invocation. Mixed
// widths disable width-specific rewrites in this body's shared children.
struct Binding {
  Index width = 0, begin = 0, end = none;
  void bind(Index lanes, Index first, Index limit) {
    if (width && width != lanes)
      width = none;
    else
      width = lanes;
    begin = std::max(begin, first);
    end = std::min(end, limit);
  }
  void inherit(const Binding &parent) {
    bind(parent.width, parent.begin, parent.end);
  }
};

enum class Space { Managed, Scratch };

// Child indices always precede their parent. A zero width inherits the lane
// width bound by the enclosing window. Only managed addresses are shifted.
struct Op {
  enum class Kind { Copy, Sequence, Repeat } kind;
  Index a, b, width = 0, count = 1;
  std::int64_t stride = 0;
  Space from = Space::Managed, to = Space::Managed;
  bool block_save = false;
};

// A bounded host-side instruction DAG for all stages of one candidate.
// Summaries propagate downward so a shared body can serve different widths.
class Schedule {
  std::vector<Op> ops;
  std::vector<Index> entries;

  Index append(Op op) {
    if (ops.size() >= max_records)
      throw BudgetExceeded{};
    ops.push_back(op);
    return ops.size() - 1;
  }

public:
  Index copy(Index src, Index dst, Index width, Space from = Space::Managed,
             Space to = Space::Managed, bool block_save = false) {
    return append({Op::Kind::Copy, src, dst, width, 1, 0, from, to, block_save});
  }
  Index sequence(Index first, Index second) {
    if (first == none || second == none)
      return first == none ? second : first;
    return append({Op::Kind::Sequence, first, second});
  }
  // Repeat also represents a single shifted use or an explicit width binding.
  Index repeat(Index body, Index shift, Index count = 1, std::int64_t stride = 0,
               Index width = 0) {
    if (!count || body == none)
      return none;
    if (count == 1 && !shift && !width)
      return body;
    return append({Op::Kind::Repeat, body, shift, width, count, stride});
  }
  void enter(Index op) {
    if (op != none)
      entries.push_back(op);
  }
  Index blocked(const Plan::Node &node, const Binding &binding, Index body,
                Index first, Index end);
  void measure(Program &result) const;
  void expand(const Plan &plan, Program &result) const;
};

// An enormous logical count is an ineligible schedule, never a wrapped
// estimate that could pass the work or write limits.
Index product(Index a, Index b) {
  const auto value = checked::try_multiply(a, b);
  if (!value)
    throw BudgetExceeded{};
  return value.value();
}

void accumulate(Index &total, Index amount) {
  const auto value = checked::try_add(total, amount);
  if (!value)
    throw BudgetExceeded{};
  total = value.value();
}

// Count every invocation and store before allocating the transfer list.
// Limit interpreter visits separately from the number of physical copies.
void Schedule::measure(Program &result) const {
  struct Uses {
    Index count = 0, units = 0;
  };
  result.instructions = ops.size();
  std::vector<Uses> uses(ops.size());
  for (const auto entry : entries)
    ++uses[entry].count;
  Index visits = 0;
  for (auto i = ops.size(); i-- > 0;) {
    const auto [count, units] = uses[i];
    if (!count)
      continue;
    accumulate(visits, count);
    const auto &op = ops[i];
    const auto width = op.width ? product(count, op.width) : units;
    if (op.kind == Op::Kind::Copy) {
      if (!width)
        throw std::logic_error("unbound relocation transfer");
      accumulate(result.calls, count);
      if (op.to == Space::Scratch) {
        accumulate(result.saved, width);
        if (op.block_save)
          accumulate(result.blocks, count);
        result.peak = std::max(result.peak, op.b + op.width);
      } else {
        accumulate(result.managed, width);
      }
    } else {
      accumulate(uses[op.a].count, product(count, op.count));
      accumulate(uses[op.a].units, product(width, op.count));
      if (op.kind == Op::Kind::Sequence) {
        accumulate(uses[op.b].count, count);
        accumulate(uses[op.b].units, width);
      }
    }
  }
  if (result.calls > max_transfers)
    result.rejection = "program_transfer_limit";
  else if (visits > 16 * max_records)
    result.rejection = "program_visit_limit";
}

// Lower accepted programs iteratively. Each repeat keeps only the current
// iteration on the stack. Scratch coordinates are relative to the grant.
void Schedule::expand(const Plan &plan, Program &result) const {
  struct Frame {
    Index op, shift, width, iteration = 0;
  };
  result.transfers.reserve(result.calls);
  std::vector<Frame> stack;
  for (const auto root : entries) {
    stack.push_back({root, 0, 0});
    while (!stack.empty()) {
      const auto frame = stack.back();
      stack.pop_back();
      const auto &op = ops[frame.op];
      const auto width = op.width ? op.width : frame.width;
      if (op.kind == Op::Kind::Sequence) {
        stack.push_back({op.b, frame.shift, width});
        stack.push_back({op.a, frame.shift, width});
      } else if (op.kind == Op::Kind::Repeat) {
        if (frame.iteration + 1 < op.count)
          stack.push_back({frame.op, frame.shift, width, frame.iteration + 1});
        const auto shift = op.b + frame.iteration * static_cast<Index>(op.stride);
        stack.push_back({op.a, frame.shift + shift, width});
      } else {
        const auto address = [&](Space space, Index at) {
          return space == Space::Scratch ? Location{0, at * plan.unit}
                                         : plan.location(at + frame.shift);
        };
        result.transfers.push_back({{address(op.from, op.a), address(op.to, op.b),
                                     width * plan.unit},
                                    op.from == Space::Scratch, op.to == Space::Scratch});
      }
    }
  }
  if (result.transfers.size() != result.calls)
    throw std::logic_error("relocation transfer count differs from its instruction DAG");
}

// Probe one repeated body without unrolling an arbitrary nested program.
// In execution order each read must equal the next destination. The last
// read reaches one lane beyond the first destination in the travel direction.
class Chain {
  struct Link { Index source, destination; };
  std::array<Link, 16> links;
  std::size_t size = 0;

public:
  bool read(std::span<const Op> ops, Index body, Index width) {
    struct Item { Index id, shift; };
    std::array<Item, 16> todo{{{body, 0}}};
    std::size_t pending = 1;
    for (int visits = 0; pending; ++visits) {
      if (visits == 64)
        return false;
      const auto [id, shift] = todo[--pending];
      const auto &op = ops[id];
      if (op.width && op.width != width)
        return false;
      const auto free = links.size() - size - pending;
      if (op.kind == Op::Kind::Sequence) {
        if (free < 2)
          return false;
        todo[pending++] = {op.b, shift};
        todo[pending++] = {op.a, shift};
      } else if (op.kind == Op::Kind::Repeat) {
        if (op.count > free)
          return false;
        for (auto i = op.count; i-- > 0;)
          todo[pending++] = {op.a, shift + op.b + i * static_cast<Index>(op.stride)};
      } else {
        if (op.from != Space::Managed || op.to != Space::Managed)
          return false;
        if (size && links[size - 1].source != op.b + shift)
          return false;
        links[size++] = {op.a + shift, op.b + shift};
      }
    }
    return size >= 2;
  }

  // Separate all widened destinations, plus the exposed end of the first
  // band. Testing the largest block also proves every shorter final block.
  bool independent(Index width, Index span, bool descending) const {
    const auto start = links[0].destination, last = links[size - 1].source;
    if ((start > last) != descending || distance(start, last) != width)
      return false;
    for (std::size_t j = 1; j < size; ++j) {
      const auto y = links[j].destination;
      for (std::size_t i = 0; i < j; ++i) {
        const auto x = links[i].destination, gap = distance(x, y);
        if (gap < span || (!i && (x > y) == descending && gap - span < width))
          return false;
      }
    }
    return true;
  }

  // Only the first read needs staging. Interior reads all precede the
  // corresponding writes and each widened store is an ordinary copy.
  Index emit(Schedule &code, Index temporary, Index span) const {
    auto op = code.copy(links[0].source, temporary, span, Space::Managed, Space::Scratch, true);
    for (std::size_t i = 1; i < size; ++i)
      op = code.sequence(op, code.copy(links[i].source, links[i].destination, span));
    return code.sequence(op, code.copy(temporary, links[0].destination, span, Space::Scratch));
  }
};

// Reverse the repetition direction for execution. A descending transfer
// starts at the lowest address of the block. A single leftover lane uses
// the original body without requiring a scratch save.
Index Schedule::blocked(const Plan::Node &node, const Binding &binding, Index body,
                        Index first, Index end) {
  const auto width = binding.width, count = end - first;
  if (!width || width == none || node.virtuals || count < 2 || binding.begin >= binding.end ||
      static_cast<Index>(node.stride < 0 ? -node.stride : node.stride) != width)
    return none;
  const auto lanes = std::min(count, (binding.end - binding.begin) / width);
  const bool descending = node.stride > 0;
  Chain chain;
  if (lanes < 2 || !chain.read(ops, body, width) ||
      !chain.independent(width, lanes * width, descending))
    return none;
  const auto span = lanes * width, blocks = count / lanes;
  const auto stride = blocks > 1 ? static_cast<std::int64_t>(span) : 0;
  const auto start = offset(node, descending ? end - lanes : end - 1);
  const auto main = repeat(chain.emit(*this, binding.begin, span), start, blocks,
                           descending ? -stride : stride);
  const auto tail = count % lanes;
  if (!tail)
    return main;
  const auto final = tail == 1 ? body : chain.emit(*this, binding.begin, tail * width);
  return sequence(main, repeat(final, offset(node, descending ? first : first + tail - 1)));
}

// Forward endpoints of a path. The compiler emits real stores backwards.
struct Path {
  Index source, destination, last_source, last_destination, lanes;
  bool starts_virtual;
  Index body = none;

  bool forward() const { return destination > source; }
  Index step() const { return distance(source, destination); }
  bool contiguous(Index width) const { return lanes >= width && step() == width; }
};

// Compile one threshold's shared paths. The stage may die as soon as its
// entry points and endpoint translations have been emitted.
class Stage {
  const Plan &graph;
  Schedule &code;
  const Index capacity;
  const bool repeat_blocking;
  std::vector<Path> paths;
  std::vector<Binding> bindings;

  Index repetitions(Index id, Index first, Index end);
  Index translation(const Path &path, Index width, Index lo, Index hi);
  Index full(Index id, Index width);
  void annotate(std::span<const Plan::Group> active, bool terminal);
  void prepare();
  Index window(Index id, Index width, Index lo, Index hi);
  void slices(Plan::Group group, bool cycle);
  void snapshot(std::span<const Plan::Group> active);

public:
  Stage(const Plan &graph, Schedule &code, Index capacity, bool blocking)
      : graph(graph), code(code), capacity(capacity), repeat_blocking(blocking),
        bindings(graph.nodes.size()) {}
  std::vector<Plan::Move> emit(std::vector<Plan::Group> active, bool terminal);
};

// Keep a shared repeat compact when a wide chain cannot be proved safe.
Index Stage::repetitions(Index id, Index first, Index end) {
  const auto &node = graph.nodes[id];
  const auto body = paths[node.left].body;
  if (body == none)
    return none;
  const auto blocked = repeat_blocking ? code.blocked(node, bindings[id], body, first, end) : none;
  if (blocked != none)
    return blocked;
  return code.repeat(body, offset(node, end - 1), end - first, -node.stride);
}

// Every edge advances by exactly one lane width. A single overlap-safe
// Move covers the low-to-high address interval in either direction.
Index Stage::translation(const Path &path, Index width, Index lo, Index hi) {
  const auto src = path.forward() ? path.source + lo * width : path.source - (hi - 1) * width;
  return code.copy(src, path.forward() ? src + width : src - width, (hi - lo) * width);
}

Index Stage::full(Index id, Index width) {
  const auto &path = paths[id];
  if (bindings[id].width != width && graph.nodes[id].edges > 1 && path.contiguous(width))
    return translation(path, width, 0, graph.nodes[id].edges);
  return path.body;
}

// A sliced path holds the saved prefix. A snapshot tail can reuse the
// released prefix or the unused suffix, whichever is larger at this point.
void Stage::annotate(std::span<const Plan::Group> active, bool terminal) {
  const auto mark = [&](Plan::Group group, bool open) {
    const auto width = std::min(group.width, capacity);
    auto &site = bindings[group.root];
    if (open) {
      site.bind(group.width, 0, capacity);
    } else {
      site.bind(width, width, capacity);
      if (const auto tail = group.width % width)
        site.bind(tail, width, capacity);
    }
  };
  for (const auto group : graph.groups)
    mark(group, graph.nodes[group.root].virtuals != 0);
  Index used = 0, released = 0;
  if (terminal)
    for (const auto group : active) {
      if (group.width > capacity - used)
        throw std::logic_error("relocation snapshot exceeds scratch");
      used += group.width;
    }
  for (const auto group : active) {
    if (!terminal)
      mark(group, false);
    else if (released >= capacity - used)
      bindings[group.root].bind(group.width, 0, released);
    else
      bindings[group.root].bind(group.width, used, capacity);
    released += group.width;
  }
  for (auto i = graph.nodes.size(); i-- > 0;) {
    const auto &node = graph.nodes[i];
    if (node.kind == Plan::Kind::Leaf || !bindings[i].width)
      continue;
    bindings[node.left].inherit(bindings[i]);
    if (node.kind == Plan::Kind::Concat)
      bindings[node.right].inherit(bindings[i]);
  }
}

// Build shared bodies bottom-up. Adjacent equal translations fuse only
// when the entire shared range also covers the actual binding width.
void Stage::prepare() {
  paths.reserve(graph.nodes.size());
  for (const auto &node : graph.nodes) {
    if (node.kind == Plan::Kind::Leaf) {
      const auto &m = graph.moves[node.left];
      paths.push_back({m.source, m.destination, m.source, m.destination,
                       m.virtual_edge ? 0 : m.length, m.virtual_edge,
                       m.virtual_edge ? none : code.copy(m.source, m.destination, 0)});
      continue;
    }
    const auto id = paths.size();
    const auto width = bindings[id].width;
    auto path = paths[node.left];
    if (node.kind == Plan::Kind::Concat) {
      const auto &right = paths[node.right];
      path.last_source = right.last_source;
      path.last_destination = right.last_destination;
      path.lanes = path.forward() == right.forward() && path.step() == right.step()
          ? std::min(path.lanes, right.lanes) : 0;
    } else {
      const auto last = offset(node, node.count - 1);
      path.source += node.offset;
      path.destination += node.offset;
      path.last_source += last;
      path.last_destination += last;
      path.lanes -= std::min(path.lanes, std::max(last, node.offset));
    }
    if (width && width != none && node.edges > 1 && path.contiguous(width))
      path.body = translation(path, width, 0, node.edges);
    else if (node.kind == Plan::Kind::Concat)
      path.body = code.sequence(paths[node.right].body, path.body);
    else
      path.body = repetitions(id, 0, node.count);
    paths.push_back(path);
  }
}

// Emit a prefix or suffix in reverse edge order. At most one child is
// partial at each level. Accumulate complete siblings on either side.
Index Stage::window(Index id, Index width, Index lo, Index hi) {
  Index before = none, after = none, shift = 0;
  const auto shifted = [&](Index body) { return code.repeat(body, shift); };
  while (lo < hi) {
    const auto &node = graph.nodes[id];
    if (!lo && hi == node.edges) {
      before = code.sequence(before, shifted(full(id, width)));
      break;
    }
    if (paths[id].contiguous(width)) {
      before = code.sequence(before, shifted(translation(paths[id], width, lo, hi)));
      break;
    }
    const auto n = graph.nodes[node.left].edges;
    if (node.kind == Plan::Kind::Concat) {
      if (hi <= n) {
        id = node.left;
      } else if (lo >= n) {
        lo -= n;
        hi -= n;
        id = node.right;
      } else if (!lo) {
        after = code.sequence(shifted(full(node.left, width)), after);
        hi -= n;
        id = node.right;
      } else {
        before = code.sequence(before, shifted(full(node.right, width)));
        hi = n;
        id = node.left;
      }
    } else {
      const auto first = checked::try_ceil_div(lo, n).value(), end = hi / n;
      if (first < end) {
        const auto complete = shifted(repetitions(id, first, end));
        if (!lo)
          after = code.sequence(complete, after);
        else
          before = code.sequence(before, complete);
      }
      if (!lo) {
        hi %= n;
        if (hi)
          shift += offset(node, end);
      } else {
        shift += offset(node, lo / n);
        lo %= n;
        if (!lo)
          break;
        hi = n;
      }
      id = node.left;
    }
  }
  return code.repeat(code.sequence(before, after), 0, 1, 0, width);
}

// Closed cycles save the first source. Intermediate paths save the last
// source and install it at the start for the residual endpoint translation.
void Stage::slices(Plan::Group group, bool cycle) {
  const auto &node = graph.nodes[group.root];
  const auto &path = paths[group.root];
  for (Index pos = 0; pos < group.width;) {
    const auto width = std::min(capacity, group.width - pos);
    const auto times = (group.width - pos) / width;
    const auto save = code.copy(cycle ? path.source : path.last_source,
                                0, width, Space::Managed, Space::Scratch);
    const auto middle = window(group.root, width, cycle ? 1 : 0,
                               cycle ? node.edges : node.edges - 1);
    const auto restore = code.copy(0, cycle ? path.destination : path.source,
                                   width, Space::Scratch);
    const auto body = code.sequence(save, code.sequence(middle, restore));
    code.enter(code.repeat(body, pos, times, times > 1 ? static_cast<std::int64_t>(width) : 0));
    pos += times * width;
  }
}

// Every surviving start must be saved before the first tail writes any
// endpoint. A virtual first edge consumes its slot without a restore.
void Stage::snapshot(std::span<const Plan::Group> active) {
  Index used = 0;
  for (const auto [width, root] : active) {
    code.enter(code.copy(paths[root].source, used, width, Space::Managed, Space::Scratch));
    used += width;
  }
  used = 0;
  for (const auto [width, root] : active) {
    code.enter(window(root, width, 1, graph.nodes[root].edges));
    if (!paths[root].starts_virtual)
      code.enter(code.copy(used, paths[root].destination, width, Space::Scratch));
    used += width;
  }
}

// Each emitted component is independent of the surviving endpoints.
// Rotate a nonterminal path only when it has internal destinations.
std::vector<Plan::Move> Stage::emit(std::vector<Plan::Group> active, bool terminal) {
  if (repeat_blocking && terminal && !active.empty())
    std::iter_swap(active.begin(), std::ranges::max_element(active, {}, &Plan::Group::width));
  annotate(active, terminal);
  prepare();
  for (const auto group : graph.groups) {
    const auto &node = graph.nodes[group.root];
    if (node.virtuals) {
      const auto cut = graph.virtual_rank(group.root, 0);
      code.enter(window(group.root, group.width, 0, cut));
      code.enter(window(group.root, group.width, cut + 1, node.edges));
    } else {
      slices(group, true);
    }
  }
  std::vector<Plan::Move> residual;
  if (terminal) {
    snapshot(active);
  } else {
    for (const auto group : active) {
      const auto &path = paths[group.root];
      if (graph.nodes[group.root].edges > 1)
        slices(group, false);
      if (path.source != path.last_destination)
        residual.push_back({path.source, path.last_destination, group.width, false});
    }
  }
  return residual;
}

// Keep only compact code until a complete candidate has won. There is no
// device work, placement mutation or re-planning at expansion time.
struct Trial {
  Schedule code;
  Program summary;

  Program finish(const Plan &plan) {
    if (summary.rejection.empty())
      code.expand(plan, summary);
    return std::move(summary);
  }
};

Trial evaluate(const Plan &plan, Index capacity, Index extra_writes,
               std::span<const Index> stops, bool blocking) {
  Trial trial;
  auto &result = trial.summary;
  if (!capacity || !plan.writes) {
    result.rejection = capacity ? "empty" : "no_scratch";
    return trial;
  }
  if (!stops.empty() && plan.moves.back().virtual_edge) {
    result.rejection = "program_open_reuse";
    return trial;
  }
  for (std::size_t i = 0; i < stops.size(); ++i)
    if (stops[i] <= capacity || (i && stops[i] >= stops[i - 1]))
      throw std::invalid_argument("relocation stops must decrease above capacity");
  try {
    if (plan.moves.size() > max_records)
      throw BudgetExceeded{};
    auto &code = trial.code;
    auto pending = plan.moves;
    for (std::size_t i = 0; !pending.empty(); ++i) {
      const bool terminal = i == stops.size();
      Plan graph;
      graph.moves = std::move(pending);
      auto active = reduce(graph, terminal ? capacity : stops[i]);
      pending = Stage(graph, code, capacity, blocking).emit(std::move(active), terminal);
      ++result.stages;
    }
    code.measure(result);
    if (result.managed < plan.writes || (stops.empty() && result.managed != plan.writes) ||
        result.peak > capacity)
      throw std::logic_error("relocation program has inconsistent traffic");
    if (result.saved > extra_writes || result.managed - plan.writes > extra_writes - result.saved)
      result.rejection = "program_write_limit";
  } catch (const BudgetExceeded &) {
    result.rejection = "program_metadata_limit";
    trial.code = {};
  }
  return trial;
}
} // namespace

// A chain is S1 -> D, S2 -> S1, S3 -> S2, ... . Every band is disjoint
// from the earlier bands, except for an optional final read from D. Each
// shader lane therefore owns its entire dependency chain at one word offset.
// Bounded by the push block, this scan is linear in the program length.
std::size_t copy_chain_size(std::span<const Plan::Partition::Transfer> ops) {
  if (ops.empty())
    return 0;
  const auto bytes = ops.front().bytes;
  if (!bytes || bytes % 4 || bytes / 4 > UINT32_MAX || ops.front().overlapping())
    return 1;
  const auto limit = std::min(ops.size(), max_chain_links);
  for (std::size_t i = 1; i < limit; ++i) {
    const auto &next = ops[i], &previous = ops[i - 1];
    if (next.bytes != bytes || next.overlapping() ||
        next.destination_is_scratch != previous.source_is_scratch ||
        next.destination != previous.source)
      return i;
    // The current destination was checked against its own source above.
    // All preceding distinct bands appear once as earlier destinations.
    for (std::size_t j = 0; j < i; ++j) {
      const auto &old = ops[j];
      if (next.source_is_scratch != old.destination_is_scratch ||
          next.source.buffer_id != old.destination.buffer_id)
        continue;
      const auto gap = distance(next.source.byte_offset, old.destination.byte_offset);
      if (gap < bytes)
        return !j && !gap ? i + 1 : i;
    }
  }
  return limit;
}

Program compile(const Plan &plan, Index capacity, Index extra_writes,
                std::span<const Index> stops, bool blocking) {
  return evaluate(plan, capacity, extra_writes, stops, blocking).finish(plan);
}

// Select from complete, budgeted summaries. Reuse an intermediate level
// only for closed permutations that actually contract at that threshold.
Program select_program(const Plan &plan, Index capacity, Index extra_writes,
                       const Options &options) {
  auto best = evaluate(plan, capacity, extra_writes, {}, options.repeat_blocking);
  if (options.mode == Mode::snapshot)
    return best.finish(plan);
  if (!capacity || !plan.writes || plan.moves.back().virtual_edge) {
    if (options.mode == Mode::reuse)
      best.summary.rejection = "reuse_needs_scratch_and_closed_paths";
    return best.finish(plan);
  }
  // Work back from the actual grant in factors of four. The first
  // threshold is at most half the payload and half the extra write
  // credit. The exact traffic check still applies to the entire trial.
  std::array<Index, 8> stops{};
  std::size_t n = 0;
  const auto largest = std::min(plan.writes, extra_writes) / 2;
  if (options.fixed_checkpoints) {
    for (const Index bytes : {32768ull, 262144ull, 4194304ull}) {
      const auto units = bytes / plan.unit;
      if (units > capacity && units < plan.writes)
        stops[n++] = units;
    }
  } else {
    for (Index factor = 2; n < stops.size() && capacity <= largest / factor; factor *= 4)
      stops[n++] = capacity * factor;
  }
  if (n) {
    std::ranges::reverse(std::span(stops).first(n));
    // Residual translations can introduce a short displacement even when
    // none of the original ranges has one. Leave tile heads for that case.
    const auto margin = options.boundary_staging ? std::min(capacity / 8, plan.writes / tile_units) : 0;
    auto reuse = evaluate(plan, capacity - margin, extra_writes, std::span(stops).first(n),
                          options.repeat_blocking);
    if (options.mode == Mode::reuse)
      return reuse.finish(plan);
    const auto &a = reuse.summary, &b = best.summary;
    if (a.rejection.empty() &&
        (!b.rejection.empty() || a.calls < b.calls ||
         (a.calls == b.calls && a.managed + a.saved < b.managed + b.saved)))
      best = std::move(reuse);
  }
  if (options.mode == Mode::reuse)
    best.summary.rejection = "reuse_no_checkpoint";
  return best.finish(plan);
}
} // namespace relocation_vk::schedule
