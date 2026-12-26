#include "compiler.hpp"

namespace relocation {
namespace {
// Recognize a short chain of adjacent dependencies, never expanding a long loop.
/// A bounded probe for replacing several dependent iterations with wider copies. A failed
/// probe is discarded and leaves the original program usable.
class Chain {
    std::vector<Move> moves_;
    size_t visits_ = 0;
public:
    /// Flatten a candidate body at width w and payload shift x. Reject non-payload transfers,
    /// inconsistent widths, more than 16 moves or more than 64 visits. Discard partial results
    /// on failure.
    bool read(const std::vector<Instruction>& code, size_t id, size_t w, size_t x=0) {
        if (id==detail::none || ++visits_>64) return false;
        const auto& op=code[id];
        if (op.width() && op.width()!=w) return false;
        if (op.op()==Op::Sequence)
            return read(code,op.first(),w,x) && read(code,op.second(),w,x);
        if (op.op()==Op::Repeat) {
            if (op.count()>16-moves_.size()) return false;
            for (size_t i=0; i<op.count(); ++i)
                if (!read(code,op.first(),w,x+op.offset(i))) return false;
            return true;
        }
        if (op.from()!=Space::Data || op.to()!=Space::Data || moves_.size()==16) return false;
        moves_.emplace_back(op.source()+x,op.destination()+x,w);
        return true;
    }

    /// Check chain continuity, separation of widened destinations and the one-lane closing
    /// displacement in execution direction down. A false result selects ordinary replay.
    bool fits(size_t w, size_t bytes, bool down) const {
        if (moves_.size()<2) return false;
        for (size_t j=1; j<moves_.size(); ++j) {
            if (moves_[j-1].source()!=moves_[j].destination()) return false;
            for (size_t i=0; i<j; ++i) {
                auto x=moves_[i].destination(), y=moves_[j].destination();
                auto gap=detail::distance(x,y);
                if (gap<bytes || (i==0 && (x>y)==down && gap-bytes<w)) return false;
            }
        }
        auto x=moves_.front().destination(), y=moves_.back().source();
        return (x>y)==down && detail::distance(x,y)==w;
    }

    /// Transfer order recovered by a successful read. Valid for the lifetime of this probe.
    const auto& moves() const { return moves_; }
};
} // namespace

/// Try to tile iterations [lo,hi) using scratch free at every use. Save the first source of
/// each tile, execute the interior and restore the saved bytes. Return empty if any check
/// fails.
size_t Plan::Compiler::blocked(size_t id, size_t body, size_t lo, size_t hi) {
    const auto& p=path(id);
    const auto& site=sites_[id];
    auto w=site.width(), count=hi-lo;
    if (!blocking_ || count<2 || !w || w==empty || w!=p.stride() || p.holes()) return empty;
    auto batch=std::min(count,site.freeBytes()/w);
    bool down=!p.descending();
    Chain chain;
    if (batch<2 || !chain.read(out_.instructions(),body,w) || !chain.fits(w,batch*w,down))
        return empty;

    using S=Space;
    auto tile = [&](size_t bytes, size_t base, size_t times) {
        const auto& moves=chain.moves();
        auto tmp=site.temporary();
        auto op=copy(S::Scratch,tmp,S::Data,moves.front().source(),bytes);
        for (size_t i=1; i<moves.size(); ++i)
            op=sequence(op,copy(S::Data,moves[i].destination(),S::Data,moves[i].source(),bytes));
        op=sequence(op,copy(S::Data,moves.front().destination(),S::Scratch,tmp,bytes));
        return loop(op,base,bytes,down,times);
    };
    auto runs=tile(batch*w,p.offset(down ? hi-batch : hi-1),count/batch);
    auto tail=count%batch;
    if (!tail) return runs;
    if (tail==1) return sequence(runs,loop(body,p.offset(lo)));
    return sequence(runs,tile(tail*w,p.offset(down ? lo : lo+tail-1),1));
}

/// Visit occurrences hi-1 through lo, reversing the path stride. Use the original loop when
/// blocking is disabled or cannot be proved safe.
size_t Plan::Compiler::repetitions(size_t id, size_t body, size_t lo, size_t hi) {
    if (lo>=hi) return empty;
    auto optimized=blocked(id,body,lo,hi);
    if (optimized!=empty) return optimized;
    const auto& p=path(id);
    return loop(body,p.offset(hi-1),p.stride(),!p.descending(),hi-lo);
}
} // namespace relocation
