#include "compiler.hpp"
#include <numeric>

namespace relocation {
using namespace detail;

namespace {
/// Accumulate n times width into value, throwing std::overflow_error before multiplication or
/// addition could wrap.
void add(size_t& value, size_t n, size_t width=1) {
    if (width && n>(none-value)/width) throw std::overflow_error("Schedule count overflow");
    value += n*width;
}
}

// Section 6. Only the endpoint translations survive into the next stage.
/// Validate the input and compile decreasing checkpoints in order. An intermediate stage
/// passes only unresolved endpoint moves onward. Stop at a terminal stage or when no moves
/// remain.
Plan::Plan(size_t bytes, const Moves& moves, size_t scratch, std::vector<size_t> levels,
           size_t unit, Policy policy, bool blocking) : bytes_(bytes) {
    if (!unit) throw std::invalid_argument("Zero unit");
    capacity_=scratch-scratch%unit;
    if (!capacity_) levels.clear();
    for (size_t i=0; i<levels.size(); ++i)
        if (levels[i]%unit || levels[i]<=capacity_ || (i && levels[i]>=levels[i-1]))
            throw std::invalid_argument("Thresholds must be aligned, decreasing and above scratch");
    levels.push_back(capacity_);

    auto input=normalizeInput(bytes,moves,unit);
    for (auto m : input) moved_+=m.length();
    for (auto threshold : levels) {
        const Planner stage(input, threshold, capacity_, policy);
        bool terminal=stage.partial() || threshold==capacity_;
        Compiler(*this,stage,blocking).compile(terminal);

        ++stages_;
        waves_+=stage.waves();
        cycles_+=stage.cycles().size();
        add(records_,stage.pathCount()+stage.cycles().size()+stage.remaining().size());
        add(records_,stage.waveCopies().size());
        add(ranges_,stage.waveCopies().size());
        for (auto band : stage.cycles()) {
            const auto& p=stage.path(band.path());
            add(ranges_,p.edges()-p.holes(),band.width()/unit);
        }
        for (auto band : stage.remaining()) {
            const auto& p=stage.path(band.path());
            if (!terminal && p.edges()==1) continue;
            add(ranges_,p.edges()-p.holes(),terminal ? 1 : ceilDiv(band.width(),capacity_));
            if (terminal) snapshot_+=band.width();
        }
        if (terminal) {
            active_=stage.remaining().size();
            break;
        }
        input=stage.residual();
        if (input.empty()) break;
    }
    measure();
}

// Count dynamic copies without expanding the program. A width of zero
// inherits a binding. The sum of widths handles differently sized uses.
/// Determine the maximum stack depth bottom-up, then propagate dynamic invocation counts and
/// byte totals from roots to children. This accounts for shared code without executing it.
void Plan::measure() {
    std::vector<size_t> depth(code_.size()), uses(code_.size()), widths(code_.size());
    for (size_t i=0; i<code_.size(); ++i) {
        const auto& op=code_[i];
        size_t d=0;
        if (op.op()!=Op::Copy) d=depth[op.first()];
        if (op.op()==Op::Sequence) d=std::max(d,depth[op.second()]);
        depth[i]=d+1;
        depth_=std::max(depth_,depth[i]);
    }
    for (auto root : roots_) ++uses[root];
    for (size_t i=code_.size(); i-- > 0;) {
        if (!uses[i]) continue;
        const auto& op=code_[i];
        auto n=uses[i], sum=widths[i];
        if (op.width()) { sum=0; add(sum,n,op.width()); }
        if (op.op()==Op::Copy) {
            add(calls_,n);
            add(copied_,sum);
            switch (op.to()) {
            case Space::Data: add(managedCalls_,n); add(managed_,sum); break;
            case Space::Word: add(privateSaves_,n); break;
            case Space::Scratch:
                add(saves_,n);
                add(saved_,sum);
                peak_=std::max(peak_,op.destination()+op.width());
                break;
            }
        } else {
            add(uses[op.first()],n,op.count());
            add(widths[op.first()],sum,op.count());
            if (op.op()==Op::Sequence) {
                add(uses[op.second()],n);
                add(widths[op.second()],sum);
            }
        }
    }
}

/// Return managedWrites() divided by movedBytes(), or NaN if nothing moved.
double Plan::managedWA() const {
    return moved_ ? double(managed_)/moved_ : std::numeric_limits<double>::quiet_NaN();
}
/// Include scratchWrites() in the numerator and omit private-word saves. Zero moved volume
/// yields NaN.
double Plan::inclusiveWA() const {
    return moved_ ? (double(managed_)+saved_)/moved_ : std::numeric_limits<double>::quiet_NaN();
}
} // namespace relocation
