#pragma once
#include "planner.hpp"

namespace relocation {

// One cache per stage. A shared path can use only scratch free at every site.
/// Compile one stage into an existing plan. Paths describe forward connectivity while emitted
/// transfers generally walk backward to preserve unread sources. The empty sentinel represents
/// a program with no physical transfer.
class Plan::Compiler {
    using Path = detail::Path;
    using Band = detail::Band;
    static constexpr size_t empty = detail::none;

    /// Constraints and cached code for one path shared by several roots. A specialization must
    /// work at every use, including a shorter final slice.
    class Site {
        size_t width_ = 0, begin_ = 0, end_ = empty;
        size_t code_ = empty;
        bool compiled_ = false;
    public:
        /// Intersect the free scratch range with [begin,end) and record whether all widths
        /// agree.
        void bind(size_t width, size_t begin, size_t end) {
            width_ = !width_ || width_ == width ? width : empty;
            begin_ = std::max(begin_,begin);
            end_ = std::min(end_,end);
        }
        /// Pass the parent's constraints to a child reached under the same binding.
        void inherit(const Site& parent) { bind(parent.width_,parent.begin_,parent.end_); }
        /// Common byte width, zero before binding or empty for mixed widths.
        size_t width() const { return width_; }
        /// Number of scratch bytes simultaneously free at all known uses.
        size_t freeBytes() const { return end_>begin_ ? end_-begin_ : 0; }
        /// First usable scratch offset when freeBytes() is positive.
        size_t temporary() const { return begin_; }
        /// Cache a completed program, including a valid empty result.
        void remember(size_t id) { compiled_=true; code_=id; }
        /// True after compilation, even if the path contains only virtual edges.
        bool ready() const { return compiled_; }
        /// Cached instruction ID or empty. Call only after ready() succeeds.
        size_t code() const { return code_; }
    };

    Plan& out_;
    const detail::Planner& stage_;
    const size_t capacity_;
    const bool blocking_;
    std::vector<Site> sites_;

    /// Borrow a node by its valid stage-local ID.
    const Path& path(size_t i) const { return stage_.path(i); }
    /// Choose a private word or a scratch slice according to the number of chunks required.
    size_t cycleStep(Band band) const;
    /// Propagate common width and scratch constraints to every reachable child before
    /// emission.
    void annotate(const std::vector<Band>& active, bool terminal);
    /// Emit independent slices of a closed cycle or a nonterminal path with at least two
    /// edges.
    void slices(Band band, bool cycle);
    /// Save all terminal starts, then restore each path in order. The total width must fit
    /// capacity.
    void snapshot(const std::vector<Band>& active);

    /// Emit a transfer between the given byte offsets, inheriting the lane width when width is
    /// zero.
    size_t copy(Space to, size_t dst, Space from, size_t src, size_t width);
    /// Return a program executing a before b, dropping empty operands.
    size_t sequence(size_t a, size_t b);
    /// Shift payload offsets by base and then by signed step for count invocations. Zero count
    /// yields empty.
    size_t loop(size_t body, size_t base, size_t step=0, bool down=false, size_t count=1);
    /// Combine edges [lo,hi) of a contiguous path of width w into one overlapping copy.
    size_t translation(const Path&, size_t w, size_t lo, size_t hi);
    /// Emit all edges of root in reverse order at width w. Reuse compatible compiled children.
    size_t full(size_t root, size_t w);
    /// Emit a prefix, suffix or whole path [lo,hi) in reverse order, binding w for its
    /// descendants.
    size_t window(size_t id, size_t w, size_t lo, size_t hi);
    /// Execute iterations [lo,hi) backward, trying a wider blocked schedule first.
    size_t repetitions(size_t id, size_t body, size_t lo, size_t hi);
    /// Return a tiled program if the repeated body passes the dependency and scratch checks,
    /// otherwise empty.
    size_t blocked(size_t id, size_t body, size_t lo, size_t hi);
public:
    /// Borrow the output plan and completed stage for one compilation. Allocate one cache slot
    /// per path.
    Compiler(Plan& out, const detail::Planner& stage, bool blocking)
        : out_(out), stage_(stage), capacity_(out.capacity_), blocking_(blocking),
          sites_(stage.pathCount()) {}
    /// Append this stage's entries. Terminal stages finish with a snapshot. Intermediate
    /// stages leave endpoint translations for the next reduction.
    void compile(bool terminal);
};
} // namespace relocation
