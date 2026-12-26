#include "relocation.hpp"
#include <cstring>
#include <stdexcept>

namespace relocation {
#ifdef SHARED_COPY
/// Optional benchmark hook with memmove overlap semantics, supplied by the selected benchmark
/// build.
void sharedCopy(void*, const void*, size_t);
#endif

// Each executor owns its stack and private word. No allocation during replay.
/// Replay one plan with a private temporary and an explicit traversal stack.
class Plan::Interpreter {
    /// One pending instruction with its inherited payload shift, byte width and current
    /// iteration.
    class Frame {
        size_t id_, offset_, width_, index_;
    public:
        /// Schedule id in the given context, starting at iteration zero unless resuming a
        /// repeat.
        Frame(size_t id, size_t offset, size_t width, size_t index=0)
            : id_(id), offset_(offset), width_(width), index_(index) {}
        /// Instruction index in the plan's code array.
        size_t id() const { return id_; }
        /// Current zero-based iteration of a repeat.
        size_t index() const { return index_; }
        /// Resolve an instruction's explicit width or inherit the enclosing binding.
        size_t width(const Instruction& op) const { return op.width() ? op.width() : width_; }
        /// Apply iteration shifts only to the payload. Scratch and private saves keep fixed
        /// addresses.
        size_t offset(Space s) const { return s==Space::Data ? offset_ : 0; }
        /// Resume the same repeat one iteration later without changing its parent binding.
        Frame next() const { return {id_,offset_,width_,index_+1}; }
        /// Enter a sequence child with the same offset and width and a fresh iteration index.
        Frame child(size_t id) const { return {id,offset_,width_}; }
        /// Bind the current repeat iteration to its body, accumulating shifts across nested
        /// loops.
        Frame iteration(const Instruction& op) const {
            return {op.first(),offset_+op.offset(index_),width(op)};
        }
    };
    const Plan& plan_;
    unsigned char *data_, *scratch_;
    unsigned char word_[sizeof(size_t)];
    std::vector<Frame> stack_;

    /// Select the base address for the requested address space.
    unsigned char* address(Space s) {
        if (s==Space::Data) return data_;
        return s==Space::Scratch ? scratch_ : word_;
    }
public:
    /// Borrow validated buffers and reserve enough frames before any transfer starts.
    Interpreter(const Plan& p, void* data, void* scratch)
        : plan_(p),data_(static_cast<unsigned char*>(data)),scratch_(static_cast<unsigned char*>(scratch)) {
        stack_.reserve(p.depth_);
    }
    /// Execute one instruction subtree to completion with an optional initial payload shift.
    /// Push the second sequence child first so the first child runs first.
    void run(size_t root, size_t offset=0) {
        stack_.emplace_back(root,offset,0);
        while (!stack_.empty()) {
            auto f=stack_.back();
            stack_.pop_back();
            const auto& op=plan_.code_[f.id()];
            if (op.op()==Op::Sequence) {
                stack_.push_back(f.child(op.second()));
                stack_.push_back(f.child(op.first()));
            } else if (op.op()==Op::Repeat) {
                if (f.index()+1<op.count()) stack_.push_back(f.next());
                stack_.push_back(f.iteration(op));
            } else {
                auto dst=address(op.to())+op.destination()+f.offset(op.to());
                auto src=address(op.from())+op.source()+f.offset(op.from());
#ifdef SHARED_COPY
                sharedCopy(dst,src,f.width(op));
#else
                std::memmove(dst,src,f.width(op));
#endif
            }
        }
    }
    /// Execute the half-open range [begin,end) of entry positions in order.
    void range(size_t begin, size_t end) {
        for (size_t i=begin; i<end; ++i) run(plan_.roots_[i]);
    }
};

/// Reject missing required buffers or a short payload or slot before replay. The caller
/// guarantees that the declared extents are valid and disjoint.
void Plan::check(void* data, size_t bytes, void* scratch, size_t available) const {
    if (bytes<bytes_ || (moved_ && !data) || available<peak_ || (peak_ && !scratch))
        throw std::invalid_argument("Missing or undersized buffer");
}

/// Validate the buffers, create one interpreter and process the entire entry list in
/// dependency order.
void Plan::execute(void* data, size_t bytes, void* scratch, size_t available) const {
    check(data,bytes,scratch,available);
    Interpreter(*this,data,scratch).range(0,roots_.size());
}

} // namespace relocation
