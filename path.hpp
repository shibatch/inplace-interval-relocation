#pragma once
#include "relocation.hpp"
#include <algorithm>
#include <stdexcept>

namespace relocation::detail {
/// Sentinel for an absent node or a mixed width, reserved outside the valid index range.
constexpr size_t none = std::numeric_limits<size_t>::max();
/// Round a byte count up to a number of positive-width chunks without overflowing a+b.
inline size_t ceilDiv(size_t a, size_t b) { return a/b + (a%b != 0); }
/// Absolute difference of two byte offsets without unsigned underflow.
inline size_t distance(size_t a, size_t b) { return a>b ? a-b : b-a; }

// Section 4. A path owns its endpoint and translation summaries.
// Children are indices into an append-only DAG, never owning pointers.
/// Immutable path summary for one or more consecutive translations in traversal order. Virtual
/// edges participate in connectivity but never issue stores.
class Path {
public:
    /// A single translation, two joined paths, or shifted copies of one path.
    enum class Kind { Leaf, Concat, Repeat };

    /// Create one leaf. Set hole for a virtual edge introduced by completion.
    explicit Path(const Move& move, bool hole)
        : holes_(hole), firstHole_(hole), source_(move.source()),
          destination_(move.destination()), lastSource_(source_), lastDest_(destination_),
          lanes_(hole ? 0 : move.length()) {}

    /// Join compatible paths left then right, using their existing node IDs a and b. Preserve
    /// the outer endpoints and retain a common translation only where both paths allow it.
    static Path concat(size_t a, const Path& left, size_t b, const Path& right) {
        Path path = left;
        path.kind_ = Kind::Concat;
        path.first_ = a;
        path.second_ = b;
        path.edges_ += right.edges_;
        path.holes_ += right.holes_;
        path.lastSource_ = right.lastSource_;
        path.lastDest_ = right.lastDest_;
        path.lanes_ = left.forward()==right.forward() && left.step()==right.step()
                    ? std::min(left.lanes_,right.lanes_) : 0;
        return path;
    }

    /// Represent count positive occurrences of this child with first offset start and spacing
    /// stride. All shifts must fit the original band. Compute the final endpoint without
    /// enumerating occurrences.
    Path repeated(size_t child, size_t start, size_t stride, bool descending, size_t count) const {
        Path path = *this;
        path.kind_ = Kind::Repeat;
        path.first_ = child;
        path.base_ = start;
        path.stride_ = stride;
        path.descending_ = descending;
        path.edges_ *= count;
        path.holes_ *= count;
        const auto last = path.offset(count-1);
        path.source_ += start;
        path.destination_ += start;
        path.lastSource_ += last;
        path.lastDest_ += last;
        const auto shift = std::max(start,last);
        path.lanes_ = lanes_ > shift ? lanes_-shift : 0;
        return path;
    }

    /// Identify which child and repetition accessors are meaningful.
    Kind kind() const { return kind_; }
    /// Left child of Concat or body of Repeat. A leaf has no child.
    size_t first() const { return first_; }
    /// Right child ID for Concat only.
    size_t second() const { return second_; }
    /// Expanded edge count including virtual edges and all repetitions.
    size_t edges() const { return edges_; }
    /// Expanded virtual edge count. Zero means every edge is real.
    size_t holes() const { return holes_; }
    /// Whether the first edge must be skipped when emitting a store.
    bool startsVirtual() const { return firstHole_; }
    /// Source offset of the first edge.
    size_t source() const { return source_; }
    /// Destination offset of the first edge.
    size_t destination() const { return destination_; }
    /// Source offset of the last edge, saved during intermediate reuse.
    size_t lastSource() const { return lastSource_; }
    /// Final destination used to form the next stage's residual move.
    size_t lastDestination() const { return lastDest_; }
    /// Repeat only. Absolute byte interval between successive occurrences.
    size_t stride() const { return stride_; }
    /// Repeat only. Whether offsets decrease in forward path order.
    bool descending() const { return descending_; }
    /// Repeat only. Byte shift of a valid occurrence i in path order.
    size_t offset(size_t i) const { return descending_ ? base_-i*stride_ : base_+i*stride_; }
    /// Whether the first translation moves toward higher addresses.
    bool forward() const { return destination_ > source_; }
    /// Absolute byte displacement of the first translation.
    size_t step() const { return distance(source_,destination_); }
    /// True when successive edges at this width can be executed as one contiguous memmove.
    bool contiguous(size_t width) const { return lanes_ >= width && step() == width; }

private:
    Kind kind_ = Kind::Leaf;
    size_t first_ = none, second_ = none, edges_ = 1, holes_;
    bool firstHole_, descending_ = false;
    size_t source_, destination_, lastSource_, lastDest_, lanes_;
    size_t base_ = 0, stride_ = 0;
};

/// An active label or emitted group. Each byte lane follows the same path at a different
/// offset.
class Band {
    size_t path_, width_;
public:
    /// Associate a stage-local path ID with its current byte width.
    Band(size_t path, size_t width) : path_(path), width_(width) {}
    /// Index of the path shared by all lanes.
    size_t path() const { return path_; }
    /// Number of adjacent byte lanes still represented.
    size_t width() const { return width_; }
    /// Return the prefix after removing bytes lanes from the right. The removal must fit.
    Band shortened(size_t bytes) const { return {path_, width_-bytes}; }
    /// Replace the route while preserving the lane count in the returned band.
    Band withPath(size_t id) const { return {id, width_}; }
};
} // namespace relocation::detail
