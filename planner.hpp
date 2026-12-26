#pragma once
#include "path.hpp"
#include <list>

namespace relocation::detail {
using Moves = std::vector<Move>;

// A row owns both the order and the index that makes splice constant time.
/// One ordered list of active labels. Each live label has an iterator into this row, so moving
/// a label preserves the positions of the others.
class Row {
    std::list<size_t> order_;
    std::vector<std::list<size_t>::iterator> position_;
public:
    /// Initialize an empty row by sorting label IDs on source or destination offsets.
    void build(const Moves& labels, bool source);
    /// Return the rightmost live label. Requires a nonempty row.
    size_t last() const { return order_.back(); }
    /// Erase a live label. Its saved iterator must never be used again.
    void remove(size_t id) { order_.erase(position_[id]); }
    /// Move the live label id immediately after the distinct live winner, preserving all other
    /// relative order.
    void putAfter(size_t id, size_t winner) {
        order_.splice(std::next(position_[winner]), order_, position_[id]);
    }
    /// Start scanning the active order from its right end.
    auto rbegin() const { return order_.rbegin(); }
    /// Sentinel just before the leftmost label in reverse order.
    auto rend() const { return order_.rend(); }
    /// Sum widths to the right of winner. Stop early once the sum rules out a whole pass.
    size_t suffixWidth(size_t winner, const std::vector<Band>& labels) const;
};

// One reduction. The compiler consumes its read-only result before the next stage.
/// Own both rows and the path DAG for one invocation of PlanRelocation. The result is
/// read-only after construction and all node indices are local to this stage.
class Planner {
public:
    /// Reduce validated nonidentity moves to the given byte threshold. Partial layouts use
    /// capacity instead so all remaining starts fit in scratch.
    Planner(const Moves& moves, size_t threshold, size_t capacity, Policy policy) {
        planRelocation(moves, threshold, capacity, policy);
    }
    /// A copied iterator index would point into the original rows.
    Planner(const Planner&) = delete;
    /// Disallow assignment for the same iterator ownership reason.
    Planner& operator=(const Planner&) = delete;
    /// Look up a valid stage-local path ID. The reference lives as long as this completed
    /// stage.
    const Path& path(size_t id) const { return paths_[id]; }
    /// Closed groups in emission order, including groups containing virtual edges.
    const auto& cycles() const { return cycles_; }
    /// Open roots at the stopping point, in reverse source-row order.
    const auto& remaining() const { return remaining_; }
    /// Transfers in backward wave order, empty when contraction was retained.
    const auto& waveCopies() const { return copies_; }
    /// Number of frontiers in an accepted wave schedule, otherwise zero.
    size_t waves() const { return waves_; }
    /// Number of stored DAG nodes before compilation.
    size_t pathCount() const { return paths_.size(); }
    /// Whether completing the original layout required virtual translations.
    bool partial() const { return partial_; }
    /// Form the next closed stage from open path endpoints, omitting identities.
    Moves residual() const;
    /// Return the zero-based position of the first virtual edge in a path containing a hole.
    size_t firstVirtual(size_t id) const;

private:
    /// Run Section 4 once on fresh state, retaining emitted groups and surviving paths.
    void planRelocation(const Moves& moves, size_t threshold, size_t capacity, Policy policy);
    /// Create leaves and sum active widths. Only the first real labels correspond to physical
    /// requests.
    void initialize(const Moves& labels, size_t real);
    /// Remove the common rightmost label from both rows and record its closed group.
    void emitCycle(size_t label);
    /// Join distinct equal-width end labels, retaining b with the concatenated path.
    void merge(size_t a, size_t b);
    /// Reduce the wider rightmost band until the comparison changes or the threshold is
    /// reached.
    void contractPhase(bool sourceWins, size_t threshold);
    /// Extend the loser with shifted copies of the winner, choosing traversal order from
    /// sourceWins.
    void extend(size_t loser, size_t winner, bool sourceWins,
                size_t start, size_t stride, size_t passes);
    /// Store a new immutable path and return its local ID.
    size_t append(const Path& path);
    /// Append the path obtained by following a then b.
    size_t concatenate(size_t a, size_t b);
    /// Replace the stage only if bounded backward traversal covers all real moves.
    void tryWaves(const Moves& moves, const Moves& completed);

    Row source_, destination_;
    std::vector<Band> labels_, cycles_, remaining_;
    std::vector<Path> paths_;
    size_t active_ = 0, waves_ = 0;
    bool partial_ = false;
    Moves copies_;
};
/// Check bounds, alignment and within-row overlaps before discarding identities.
/// Return maximal translations in increasing source order.
Moves normalizeInput(size_t bytes, const Moves& moves, size_t unit);
/// Append virtual edges from destination-only to source-only bytes to close the mapping.
Moves completeMapping(const Moves& moves);
} // namespace relocation::detail
