#include "planner.hpp"
#include <numeric>

namespace relocation::detail {

// PlanRelocation(M), Section 4. With threshold zero the loop reduces both
// rows completely. Section 6 uses exactly this loop with an earlier stop.
/// Complete and reduce a fresh pair of rows. Both rows always describe the same active labels,
/// and active_ counts their total width once. Return the stage through the read-only queries
/// in planner.hpp.
void Planner::planRelocation(const Moves& moves, size_t threshold, size_t capacity, Policy policy) {
    // 1. Complete the partial permutation and order both rows.
    const auto labels = completeMapping(moves);
    partial_ = labels.size() != moves.size();
    if (partial_) threshold = capacity;
    source_.build(labels, true);
    destination_.build(labels, false);

    // 2. One leaf per label, including the virtual translations.
    initialize(labels, moves.size());

    // 3. Compare the last two labels in the active prefix.
    while (active_ > threshold) {
        const auto a = source_.last();
        const auto b = destination_.last();
        if (a == b)
            emitCycle(a);                                      // 3a
        else if (labels_[a].width() == labels_[b].width())
            merge(a, b);                                       // 3b
        else
            contractPhase(labels_[a].width() > labels_[b].width(), threshold); // 3c
    }

    // 4. Paths and groups are complete. An early stop also retains open roots.
    for (auto it = source_.rbegin(); it != source_.rend(); ++it)
        remaining_.push_back(labels_[*it]);
    if (partial_ && policy == Policy::PreferWaves) tryWaves(moves, labels);
}

/// Step 2. Preserve the label IDs established by completion so either row indexes the same
/// band. The suffix starting at real consists of virtual edges.
void Planner::initialize(const Moves& labels, size_t real) {
    for (size_t i=0; i<labels.size(); ++i) {
        auto leaf = append(Path(labels[i], i >= real));
        labels_.emplace_back(leaf, labels[i].length());
        active_ += labels[i].length();
    }
}

/// Step 3a. A common last label already closes its path. Transfer its width from the active
/// domain to the emitted groups.
void Planner::emitCycle(size_t a) {
    cycles_.push_back(labels_[a]);
    active_ -= labels_[a].width();
    source_.remove(a);
    destination_.remove(a);
}

/// Step 3b. The destination of b meets the source of a over their full width. Retain b in the
/// source row and move it to a's destination position.
void Planner::merge(size_t a, size_t b) {
    active_ -= labels_[a].width();
    labels_[b] = labels_[b].withPath(concatenate(labels_[b].path(), labels_[a].path()));
    source_.remove(a);
    destination_.putAfter(b, a);
    destination_.remove(a);
}

/// Step 3c. The longer end label wins. Batch complete passes over the opposite suffix, then
/// shorten the winner one band at a time until the threshold or a new comparison.
void Planner::contractPhase(bool sourceWins, size_t threshold) {
    auto winner = sourceWins ? source_.last() : destination_.last();
    Row& other = sourceWins ? destination_ : source_;
    auto& label = labels_[winner];
    auto width = label.width();
    auto pass = other.suffixWidth(winner, labels_);

    // Whole passes restore the opposite row's order. Leave the winner nonempty.
    if (pass < width) {
        auto times = std::min((width-1)/pass, ceilDiv(active_-threshold, pass));
        auto end = width;
        for (auto it=other.rbegin(); *it!=winner; ++it) {
            end -= labels_[*it].width();
            auto start = sourceWins ? end : end-(times-1)*pass;
            extend(*it, winner, sourceWins, start, pass, times);
        }
        label = label.shortened(times*pass);
        active_ -= times*pass;
    }
    // At most one incomplete pass remains.
    while (active_ > threshold && label.width() > labels_[other.last()].width()) {
        auto loser = other.last();
        auto amount = labels_[loser].width();
        label = label.shortened(amount);
        active_ -= amount;
        extend(loser, winner, sourceWins, label.width(), 0, 1);
        other.putAfter(loser, winner);
    }
}

/// Add times occurrences of the winner starting at byte offset start. A source win follows the
/// loser and a destination win precedes it. Only the loser's path ID changes.
void Planner::extend(size_t loser, size_t winner, bool sourceWins,
                     size_t start, size_t stride, size_t times) {
    auto part = labels_[winner].path();
    if (start || times > 1)
        part = append(path(part).repeated(part, start, stride, sourceWins, times));
    auto old = labels_[loser].path();
    labels_[loser] = labels_[loser].withPath(sourceWins ? concatenate(old,part)
                                                        : concatenate(part,old));
}

/// Allocate the next node ID. A vector reallocation may invalidate references, so paths keep
/// child IDs.
size_t Planner::append(const Path& path) {
    paths_.push_back(path);
    return paths_.size()-1;
}

/// Build the summary of a followed by b without expanding either path.
size_t Planner::concatenate(size_t a, size_t b) {
    return append(Path::concat(a,path(a),b,path(b)));
}

/// After intermediate execution the only pending translation of each open band joins its first
/// source to its final destination. Drop fixed points.
Moves Planner::residual() const {
    Moves next;
    for (auto band : remaining_) {
        const auto& p = path(band.path());
        if (p.source() != p.lastDestination())
            next.emplace_back(p.source(), p.lastDestination(), band.width());
    }
    return next;
}

/// Descend to the earliest hole without unfolding repeats. Skip a left subtree only when its
/// entire edge count is real.
size_t Planner::firstVirtual(size_t id) const {
    size_t rank = 0;
    while (path(id).kind() != Path::Kind::Leaf) {
        const auto& p = path(id);
        id = p.first();
        if (p.kind() == Path::Kind::Concat && !path(id).holes()) {
            rank += path(id).edges();
            id = p.second();
        }
    }
    return rank;
}

/// Establish the initial address order and save a stable iterator for each label.
void Row::build(const Moves& labels, bool source) {
    std::vector<size_t> ids(labels.size());
    std::iota(ids.begin(),ids.end(),0);
    auto key = [&](size_t i) { return source ? labels[i].source() : labels[i].destination(); };
    std::sort(ids.begin(),ids.end(),[&](size_t a,size_t b){ return key(a)<key(b); });
    position_.resize(ids.size());
    for (auto i : ids) position_[i] = order_.insert(order_.end(),i);
}

/// Measure a candidate pass in the opposite row. A partial sum reaching the winner width
/// already proves that a complete pass cannot leave a positive winner.
size_t Row::suffixWidth(size_t winner, const std::vector<Band>& labels) const {
    size_t sum = 0;
    for (auto it=rbegin(); *it!=winner && sum<labels[winner].width(); ++it)
        sum += labels[*it].width();
    return sum;
}
} // namespace relocation::detail
