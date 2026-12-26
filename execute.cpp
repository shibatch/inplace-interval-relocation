#include "relocation.hpp"
#include <cstring>
#include <stdexcept>
#ifdef _OPENMP
#include <omp.h>
#endif

namespace relocation {
#ifdef SHARED_COPY
/// Optional benchmark hook with memmove overlap semantics, supplied by the selected benchmark
/// build.
void sharedCopy(void*, const void*, size_t);
#endif

// Each executor owns its stack and private word. No allocation during replay.
/// A worker-local interpreter for a borrowed immutable plan. The stack holds suspended
/// instructions and the private word holds small cycle saves. No state is shared between
/// workers except the plan and payload.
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

    /// Select the base address for this worker's chosen memory space.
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

#ifdef _OPENMP
/// Validate the complete slot array before writing. Run ordered gaps on the first worker and
/// distribute only independent roots and outer iterations. Join the team before advancing to
/// the next group.
void Plan::executeParallel(void* data, size_t bytes, void* scratch, size_t available,
                           size_t slotBytes, int workers) const {
    if (workers<1 || slotBytes>available/size_t(workers) || (slotBytes && !scratch))
        throw std::invalid_argument("Invalid worker count or scratch slots");
    check(data,bytes,scratch,slotBytes);
    if (workers==1 || independent_.empty()) return execute(data,bytes,scratch,slotBytes);

    std::vector<Interpreter> team;
    team.reserve(workers);
    for (int i=0; i<workers; ++i) {
        auto slot=slotBytes ? static_cast<unsigned char*>(scratch)+i*slotBytes : nullptr;
        team.emplace_back(*this,data,slot);
    }
    size_t cursor=0;
    for (auto [begin,end] : independent_) {
        team.front().range(cursor,begin);
        // Only outer slice loops are independent. Inner repetitions stay ordered.
        #pragma omp parallel num_threads(workers)
        {
            size_t tid=omp_get_thread_num(), count=omp_get_num_threads();
            for (size_t j=begin; j<end; ++j) {
                auto root=roots_[j];
                const auto& op=code_[root];
                if (op.op()==Op::Repeat && op.count()>1) {
                    #pragma omp for schedule(static) nowait
                    for (size_t i=0; i<op.count(); ++i)
                        team[tid].run(op.first(),op.offset(i));
                } else if ((j-begin)%count==tid) team[tid].run(root);
            }
        }
        cursor=end;
    }
    team.front().range(cursor,roots_.size());
}
#endif
} // namespace relocation
