#include "compiler.hpp"

namespace relocation {
using namespace detail;
using S = Space;

/// Add a node whose children, if any, already exist. Return its index for later references.
size_t Plan::append(Instruction op) {
    code_.push_back(op);
    return code_.size()-1;
}
/// Add a nonempty program to the ordered list of execution roots.
void Plan::enter(size_t id) {
    if (id!=none) roots_.push_back(id);
}
/// Mark entries [begin,current end) as one independent group. A stage boundary still orders
/// this group with respect to later stages.
void Plan::finishSlices(size_t begin) {
    if (begin<roots_.size()) independent_.emplace_back(begin,roots_.size());
}

/// Emit one copy. A width of zero obtains its size from the enclosing path window.
size_t Plan::Compiler::copy(S to, size_t dst, S from, size_t src, size_t width) {
    return out_.append(Instruction::copy(to,dst,from,src,width));
}
/// Compose two programs in order without allocating a node for an empty side.
size_t Plan::Compiler::sequence(size_t a, size_t b) {
    if (a==empty || b==empty) return a==empty ? b : a;
    return out_.append(Instruction::sequence(a,b));
}
/// Emit a repeated body with a payload shift. Preserve a single iteration when its base
/// displacement is nonzero.
size_t Plan::Compiler::loop(size_t body, size_t base, size_t step, bool down, size_t count) {
    if (body==empty || !count) return empty;
    if (count==1 && !base) return body;
    return out_.append(Instruction::repeat(body,base,step,down,count));
}

/// Use caller scratch only if it reduces the number of slices compared with a private word.
size_t Plan::Compiler::cycleStep(Band band) const {
    const auto word = sizeof(size_t);
    if (capacity_>word && ceilDiv(band.width(),capacity_) < ceilDiv(band.width(),word))
        return capacity_;
    return word;
}

/// Emit waves, closed groups and open paths in dependency order. When blocking is enabled,
/// restoring the widest terminal band first releases room for later tiles.
void Plan::Compiler::compile(bool terminal) {
    auto active = stage_.remaining();
    if (blocking_ && terminal && !active.empty()) {
        auto widest = std::max_element(active.begin(),active.end(),
            [](Band a, Band b){ return a.width()<b.width(); });
        std::iter_swap(active.begin(),widest);
    }
    annotate(active,terminal);
    for (auto m : stage_.waveCopies())
        out_.enter(copy(S::Data,m.destination(),S::Data,m.source(),m.length()));

    const auto begin = out_.entries().size();
    for (auto band : stage_.cycles()) {
        auto id = band.path();
        if (path(id).holes()==0) {
            slices(band,true);
        } else {
            auto cut = stage_.firstVirtual(id);
            out_.enter(window(id,band.width(),0,cut));
            out_.enter(window(id,band.width(),cut+1,path(id).edges()));
        }
    }
    if (!terminal)
        for (auto band : active)
            if (path(band.path()).edges()>1) slices(band,false);
    if (!stage_.partial()) out_.finishSlices(begin);
    if (terminal) snapshot(active);
}

// Snapshot saves every start before restoring any path.
/// All starts must be safe before any path writes. Walk each tail backward and use its saved
/// start for the first real store unless that edge is virtual.
void Plan::Compiler::snapshot(const std::vector<Band>& active) {
    size_t offset=0;
    for (auto band : active) {
        out_.enter(copy(S::Scratch,offset,S::Data,path(band.path()).source(),band.width()));
        offset += band.width();
    }
    offset=0;
    for (auto band : active) {
        const auto& p = path(band.path());
        out_.enter(window(band.path(),band.width(),1,p.edges()));
        if (!p.startsVirtual())
            out_.enter(copy(S::Data,p.destination(),S::Scratch,offset,band.width()));
        offset += band.width();
    }
}

// A cycle saves the first source. Reuse saves the last, then writes it at the start.
/// Emit one loop for equal-width slices and a shorter tail if needed. A cycle saves its first
/// source. An intermediate path rotates its last source to the start for the next stage.
void Plan::Compiler::slices(Band band, bool cycle) {
    const auto& p = path(band.path());
    auto step = cycle ? cycleStep(band) : capacity_;
    auto temp = cycle && step==sizeof(size_t) ? S::Word : S::Scratch;
    for (size_t pos=0; pos<band.width();) {
        auto w = std::min(step,band.width()-pos);
        auto count = (band.width()-pos)/w;
        auto save = copy(temp,0,S::Data,cycle ? p.source() : p.lastSource(),w);
        auto middle = window(band.path(),w,cycle ? 1 : 0,p.edges()-(cycle ? 0 : 1));
        auto restore = copy(S::Data,cycle ? p.destination() : p.source(),temp,0,w);
        auto body = sequence(save,sequence(middle,restore));
        out_.enter(loop(body,pos,w,false,count));
        pos += w*count;
    }
}

// First mark the scratch interval available at each root, then propagate
// constraints towards the leaves. All children precede their parents.
/// Mark each root's live width and free scratch interval. For snapshot paths, choose the
/// larger of the already released prefix and the unused suffix. Propagate constraints to
/// children.
void Plan::Compiler::annotate(const std::vector<Band>& active, bool terminal) {
    auto mark = [&](Band band, size_t step, size_t begin, size_t end) {
        auto& site = sites_[band.path()];
        site.bind(std::min(step,band.width()),begin,end);
        if (band.width()%step) site.bind(band.width()%step,begin,end);
    };
    for (auto band : stage_.cycles()) {
        bool open = path(band.path()).holes()!=0;
        auto step = open ? band.width() : cycleStep(band);
        auto held = open || step==sizeof(size_t) ? 0 : std::min(step,band.width());
        mark(band,step,held,capacity_);
    }
    size_t used=0, released=0;
    if (terminal) for (auto band : active) used += band.width();
    for (auto band : active) {
        if (!terminal) mark(band,capacity_,std::min(capacity_,band.width()),capacity_);
        else if (released>=capacity_-used) mark(band,band.width(),0,released);
        else mark(band,band.width(),used,capacity_);
        released += band.width();
    }
    for (size_t id=sites_.size(); id-- > 0;) {
        const auto& p = path(id);
        if (!sites_[id].width() || p.kind()==Path::Kind::Leaf) continue;
        sites_[p.first()].inherit(sites_[id]);
        if (p.kind()==Path::Kind::Concat) sites_[p.second()].inherit(sites_[id]);
    }
}

/// For a contiguous run [lo,hi), compute its lowest source address and emit one memmove
/// covering all lanes, even when the ranges overlap.
size_t Plan::Compiler::translation(const Path& p, size_t w, size_t lo, size_t hi) {
    auto src = p.forward() ? p.source()+lo*w : p.source()-(hi-1)*w;
    return copy(S::Data,p.forward() ? src+w : src-w,S::Data,src,(hi-lo)*w);
}

// Compile shared blocks once, with an explicit stack even for deep DAGs.
/// Compile an entire subtree in postorder. Concatenation emits its right child first. Cache
/// width-specific translations only when shared uses agree on that width.
size_t Plan::Compiler::full(size_t root, size_t w) {
    const auto& top = path(root);
    if (top.edges()>1 && top.contiguous(w)) return translation(top,w,0,top.edges());
    if (sites_[root].ready()) return sites_[root].code();
    std::vector<size_t> todo{root};
    while (!todo.empty()) {
        auto id = todo.back();
        const auto& p = path(id);
        auto& site = sites_[id];
        if (p.holes()==p.edges()) site.remember(empty);
        else if (p.edges()>1 && site.width()==w && p.contiguous(w))
            site.remember(translation(p,w,0,p.edges()));
        else if (p.kind()==Path::Kind::Leaf)
            site.remember(copy(S::Data,p.destination(),S::Data,p.source(),0));
        else {
            auto a = p.first(), b = p.kind()==Path::Kind::Concat ? p.second() : a;
            if (!sites_[a].ready()) { todo.push_back(a); continue; }
            if (!sites_[b].ready()) { todo.push_back(b); continue; }
            if (p.kind()==Path::Kind::Concat)
                site.remember(sequence(sites_[b].code(),sites_[a].code()));
            else
                site.remember(repetitions(id,sites_[a].code(),0,p.edges()/path(a).edges()));
        }
        todo.pop_back();
    }
    return sites_[root].code();
}

// Visit a prefix or suffix in reverse. Only one child at a time is partial.
/// Compile [lo,hi) in edge coordinates. The range must touch at least one end of the path.
/// Collect complete children on either side of the partial child, then bind w once.
size_t Plan::Compiler::window(size_t id, size_t w, size_t lo, size_t hi) {
    size_t before=empty, after=empty, offset=0;
    while (lo<hi) {
        const auto& p = path(id);
        bool whole = lo==0 && hi==p.edges();
        if (whole || p.contiguous(w)) {
            auto op = whole ? full(id,w) : translation(p,w,lo,hi);
            before = sequence(before,loop(op,offset));
            break;
        }
        auto child = p.first(), n = path(child).edges();
        if (p.kind()==Path::Kind::Concat) {
            if (hi<=n) id=child;
            else if (lo>=n) { id=p.second(); lo-=n; hi-=n; }
            else if (lo==0) {
                after=sequence(loop(full(child,w),offset),after);
                id=p.second();
                hi-=n;
            } else {
                before=sequence(before,loop(full(p.second(),w),offset));
                id=child;
                hi=n;
            }
        } else {
            auto first=ceilDiv(lo,n), end=hi/n;
            if (first<end) {
                auto op=loop(repetitions(id,full(child,w),first,end),offset);
                if (!lo) after=sequence(op,after);
                else before=sequence(before,op);
            }
            if (!lo) {
                hi%=n;
                if (hi) offset+=p.offset(end);
            } else {
                auto index=lo/n;
                lo%=n;
                if (!lo) break;
                offset+=p.offset(index);
                hi=n;
            }
            id=child;
        }
    }
    auto body=sequence(before,after);
    return body==empty ? empty : out_.append(Instruction::repeat(body,0,0,false,1,w));
}
} // namespace relocation
