#pragma once
#include <cstddef>
#include <limits>
#include <utility>
#include <vector>

namespace relocation {
using std::size_t;

// A translation of a half-open byte interval. The layout checks both endpoints.
/// One request to read [from, from + length) from the original payload and write it at to. All
/// offsets and lengths are in bytes.
class Move {
    size_t from_, to_, length_;
public:
    /// Store the requested translation. Plan validates it together with the other moves.
    Move(size_t from, size_t to, size_t length)
        : from_(from), to_(to), length_(length) {}
    /// First byte to read in the original buffer.
    size_t source() const { return from_; }
    /// First byte to overwrite in the result.
    size_t destination() const { return to_; }
    /// Number of consecutive bytes in this interval.
    size_t length() const { return length_; }
    /// True when the interval stays in place and requires no physical copy.
    bool identity() const { return from_ == to_; }
};

/// FirstReturn uses contraction. PreferWaves also tries a bounded backward traversal on
/// partial layouts.
enum class Policy { FirstReturn, PreferWaves };
/// Address spaces for the payload, caller-owned scratch and the private word.
enum class Space { Data, Scratch, Word };
/// A single transfer, two ordered children, or a child repeated at shifted offsets.
enum class Op { Copy, Sequence, Repeat };

// Read-only instruction. Child indices always refer to earlier instructions.
/// One node in the compiled program. Inspect op() before using the operands. A repeat shifts
/// only payload addresses, so every iteration can reuse the same scratch.
class Instruction {
    Op op_;
    Space from_ = Space::Data, to_ = Space::Data;
    bool down_ = false;
    size_t a_, b_, width_, stride_ = 0, count_ = 1;
    /// Initialize the operands shared by the three factory methods.
    Instruction(Op op, size_t a, size_t b, size_t w)
        : op_(op), a_(a), b_(b), width_(w) {}
public:
    /// Transfer w bytes between space-relative offsets with memmove semantics. A zero width
    /// inherits the enclosing width.
    static Instruction copy(Space to, size_t dst, Space from, size_t src, size_t w) {
        Instruction i(Op::Copy, src, dst, w);
        i.from_ = from;
        i.to_ = to;
        return i;
    }
    /// Execute the first instruction to completion before starting the second.
    static Instruction sequence(size_t first, size_t second) {
        return Instruction(Op::Sequence, first, second, 0);
    }
    /// Execute child count times at base plus or minus i * step. A nonzero width binds the
    /// child width even for a single iteration.
    static Instruction repeat(size_t child, size_t base, size_t step, bool down,
                              size_t count, size_t width = 0) {
        Instruction i(Op::Repeat, child, base, width);
        i.stride_ = step;
        i.down_ = down;
        i.count_ = count;
        return i;
    }
    /// Select the interpretation of the operands below.
    Op op() const { return op_; }
    /// Copy only. Address space read by this transfer.
    Space from() const { return from_; }
    /// Copy only. Address space written by this transfer.
    Space to() const { return to_; }
    /// Copy only. Source offset before enclosing shifts.
    size_t source() const { return a_; }
    /// Copy only. Destination offset before enclosing shifts.
    size_t destination() const { return b_; }
    /// Sequence's first child or Repeat's body index in the instruction array.
    size_t first() const { return a_; }
    /// Sequence only. Index of the child executed last.
    size_t second() const { return b_; }
    /// Fixed byte width or zero to inherit the current width.
    size_t width() const { return width_; }
    /// Number of body invocations for Repeat, one otherwise.
    size_t count() const { return count_; }
    /// Repeat only. Payload displacement for iteration i, with i less than count().
    size_t offset(size_t i) const { return down_ ? b_ - i*stride_ : b_ + i*stride_; }
};

// An immutable schedule. Building it never touches the payload.
/// A reusable program for simultaneous interval moves. The plan owns its instructions and
/// borrows the payload and scratch only during each execution.
class Plan {
public:
    /// Compile moves for a payload of the specified byte size. Sources must be disjoint from
    /// other sources and destinations from other destinations. Cross-row overlap is allowed.
    /// The planner coalesces adjacent source runs with adjacent destinations in the same order.
    /// @param scratch Scratch budget rounded down to a multiple of unit. Zero permits
    /// private-word saves only.
    /// @param thresholds Optional decreasing intermediate byte limits above the rounded
    /// budget. Ignored for zero budget. Partial layouts skip intermediate execution.
    /// @param unit Positive alignment of every offset, length and effective threshold.
    /// @param policy Whether to try reverse waves for partial layouts.
    /// @param blocking Allow compatible repeated copies to share a wider scratch transfer.
    /// @throws std::invalid_argument For invalid ranges, alignment or thresholds.
    /// @throws std::overflow_error If a checked schedule counter exceeds size_t.
    Plan(size_t bytes, const std::vector<Move>& moves, size_t scratch = 0,
         std::vector<size_t> thresholds = {}, size_t unit = 1,
         Policy policy = Policy::FirstReturn, bool blocking = true);

    /// Build a byte-oriented plan. scratchBytes limits caller-owned temporary
    /// data at execution time. Zero disables external scratch. Supply only the
    /// peakScratch() bytes required by the result. No data pointers are retained.
    static Plan fast(size_t bytes, const std::vector<Move>& moves,
                     size_t scratchBytes = 4096) {
        std::vector<size_t> levels{4194304, 262144, 32768};
        // The last stage already handles everything that fits in scratch.
        while (!levels.empty() && levels.back() <= scratchBytes) levels.pop_back();
        return Plan(bytes, moves, scratchBytes, std::move(levels), 1, Policy::PreferWaves);
    }

    /// Apply the plan once in entry order. Each destination receives the original source
    /// bytes. Other bytes stay unchanged. Supply the planned payload size or more and a
    /// disjoint scratch area of at least peakScratch() bytes, optional at zero peak. Invalid
    /// sizes or missing required buffers throw std::invalid_argument before the first write.
    void execute(void* data, size_t bytes, void* scratch = nullptr, size_t available = 0) const;
    /// Read-only instruction array in child-before-parent order. Indices are local to this
    /// plan.
    const std::vector<Instruction>& instructions() const { return code_; }
    /// Root indices in execution order. Shared children may run many times.
    const std::vector<size_t>& entries() const { return roots_; }
    /// Moved volume V in bytes, excluding identity intervals.
    size_t movedBytes() const { return moved_; }
    /// Sum of path, cycle, open-root and wave-copy records across planning stages.
    size_t records() const { return records_; }
    /// Number of reductions actually performed, including any final reduction.
    size_t stages() const { return stages_; }
    /// Number of backward frontiers committed by the reverse-wave policy.
    size_t waves() const { return waves_; }
    /// Total groups of closed cycles emitted across the stages.
    size_t cycleGroups() const { return cycles_; }
    /// Open paths retained at the terminal checkpoint.
    size_t activePaths() const { return active_; }
    /// Bytes saved together for the terminal snapshot, excluding earlier saves.
    size_t finalSnapshot() const { return snapshot_; }
    /// Logical managed ranges counted by the paper model before instruction optimizations.
    size_t managedRanges() const { return ranges_; }
    /// Minimum caller scratch bytes for execution. Excludes the execution stack and private word.
    size_t peakScratch() const { return peak_; }
    /// Dynamic transfer count after expanding all repeats, including both kinds of saves.
    size_t transfers() const { return calls_; }
    /// Transfers whose destination is the managed payload.
    size_t managedCalls() const { return managedCalls_; }
    /// Transfers into the private word.
    size_t privateSaves() const { return privateSaves_; }
    /// Transfers into caller-provided scratch, including repeated reuse of a slot.
    size_t scratchSaves() const { return saves_; }
    /// Total transfer widths including private saves. Each copy contributes its length once.
    size_t copyBytes() const { return copied_; }
    /// Cumulative payload bytes written, counting repeated writes to the same address.
    size_t managedWrites() const { return managed_; }
    /// Cumulative bytes written to caller scratch, independent of peak occupancy.
    size_t scratchWrites() const { return saved_; }
    /// Payload writes divided by V. Returns NaN for zero moved volume.
    double managedWA() const;
    /// Payload plus caller-scratch writes divided by V. Excludes private saves and returns NaN
    /// for zero V.
    double inclusiveWA() const;

private:
    /// Translates one reduction into this plan's instruction array.
    class Compiler;
    /// Replays the finished program with a private stack.
    class Interpreter;
    /// Append one node after its children and return its stable array index.
    size_t append(Instruction op);
    /// Schedule a root for execution, ignoring the empty-program sentinel.
    void enter(size_t id);
    /// Compute stack depth and dynamic transfer statistics from the completed program.
    void measure();
    /// Check payload size and one scratch slot. Buffer disjointness remains the caller's
    /// responsibility.
    void check(void*, size_t, void*, size_t) const;
    size_t bytes_, capacity_, depth_ = 0;
    size_t moved_ = 0, records_ = 0, stages_ = 0, waves_ = 0;
    size_t cycles_ = 0, active_ = 0, snapshot_ = 0, ranges_ = 0;
    size_t peak_ = 0, calls_ = 0, managedCalls_ = 0, privateSaves_ = 0;
    size_t saves_ = 0, copied_ = 0, managed_ = 0, saved_ = 0;
    std::vector<Instruction> code_;
    std::vector<size_t> roots_;
};
} // namespace relocation
