#include "planner.hpp"

namespace relocation::detail {
namespace {
using Range = std::pair<size_t,size_t>;
using Ranges = std::vector<Range>;

/// Convert the selected row to sorted half-open intervals. Adjacent intervals are valid.
/// Overlap within the row throws std::invalid_argument.
Ranges sortedRanges(const Moves& moves, bool source) {
    Ranges ranges;
    for (auto m : moves) {
        auto start = source ? m.source() : m.destination();
        ranges.emplace_back(start, start+m.length());
    }
    std::sort(ranges.begin(),ranges.end());
    for (size_t i=1; i<ranges.size(); ++i)
        if (ranges[i].first < ranges[i-1].second)
            throw std::invalid_argument("Overlapping intervals within a row");
    return ranges;
}

/// Return the pieces of a outside b. Both inputs must be sorted and internally disjoint.
Ranges difference(const Ranges& a, const Ranges& b) {
    Ranges result;
    size_t j = 0;
    for (auto [lo,hi] : a) {
        while (j<b.size() && b[j].second<=lo) ++j;
        for (auto k=j; k<b.size() && b[k].first<hi; ++k) {
            if (lo<b[k].first) result.emplace_back(lo,b[k].first);
            lo = std::max(lo,b[k].second);
        }
        if (lo<hi) result.emplace_back(lo,hi);
    }
    return result;
}
} // namespace

// Validate identities too, before omitting them from the physical work.
/// Reject zero lengths, out-of-bounds endpoints, misalignment and overlapping rows. The caller
/// supplies a positive unit.
Moves normalizeInput(size_t bytes, const Moves& input, size_t unit) {
    for (auto m : input) {
        if (!m.length() || m.length()>bytes || std::max(m.source(),m.destination())>bytes-m.length())
            throw std::invalid_argument("Invalid interval bounds");
        if (m.source()%unit || m.destination()%unit || m.length()%unit)
            throw std::invalid_argument("Unaligned move");
    }
    sortedRanges(input,true);
    sortedRanges(input,false);
    Moves real;
    for (auto m : input) if (!m.identity()) real.push_back(m);
    // In source order, extend each translation to the maximal matching run.
    // Both ends are in bounds, so neither endpoint nor the new length can wrap.
    std::sort(real.begin(), real.end(), [](Move a, Move b) {
        return a.source() < b.source();
    });
    size_t used = 0;
    for (auto m : real) {
        if (used) {
            const auto last = real[used-1];
            if (last.source()+last.length() == m.source() &&
                last.destination()+last.length() == m.destination()) {
                real[used-1] = Move(last.source(), last.destination(), last.length()+m.length());
                continue;
            }
        }
        real[used++] = m;
    }
    real.erase(real.begin()+used, real.end());
    return real;
}

/// Match gaps by increasing address, splitting at the shorter remaining run. The real moves
/// stay at the front so leaf creation can identify virtual edges by index.
Moves completeMapping(const Moves& moves) {
    auto src = sortedRanges(moves,true), dst = sortedRanges(moves,false);
    auto starts = difference(src,dst);
    auto ends = difference(dst,src);
    Moves result = moves;
    size_t i=0, j=0;
    while (i<ends.size()) {
        auto& [d,de] = ends[i];
        auto& [s,se] = starts[j];
        auto width = std::min(de-d,se-s);
        result.emplace_back(d,s,width);
        d += width;
        s += width;
        if (d==de) ++i;
        if (s==se) ++j;
    }
    return result;
}

// Optional reverse waves. Only replace a DAG if the waves cover every move.
/// Starting at destination-only bytes, copy each safe frontier and follow its sources
/// backward. Keep the original plan if a cycle or the work limit prevents complete coverage.
void Planner::tryWaves(const Moves& moves, const Moves& completed) {
    Ranges frontier;
    size_t volume=0, terminal=0, bits=0;
    for (auto m : moves) volume += m.length();
    for (size_t i=moves.size(); i<completed.size(); ++i) {
        auto m = completed[i];
        frontier.emplace_back(m.source(),m.source()+m.length());
        terminal += m.length();
    }
    if (terminal<=sizeof(size_t)) return;
    for (size_t i=moves.size(); i; i/=2) ++bits;
    auto records = paths_.size()+cycles_.size()+remaining_.size();
    size_t limit = 32 + 32*records/(moves.size()*bits);
    auto order = moves;
    std::sort(order.begin(),order.end(),[](Move a,Move b){return a.destination()<b.destination();});
    Moves copies;
    size_t covered=0, count=0;
    while (!frontier.empty() && count<limit && covered<volume) {
        std::sort(frontier.begin(),frontier.end());
        Ranges next;
        size_t j=0, first=copies.size();
        for (auto [lo,hi] : frontier) {
            while (j<order.size() && order[j].destination()+order[j].length()<=lo) ++j;
            for (auto k=j; k<order.size() && order[k].destination()<hi; ++k) {
                auto m = order[k];
                auto d = std::max(lo,m.destination());
                auto length = std::min(hi,m.destination()+m.length())-d;
                auto s = m.source()+(d-m.destination());
                next.emplace_back(s,s+length);
                covered += length;
                if (copies.size()>first) {
                    auto last = copies.back();
                    if (last.source()+last.length()==s && last.destination()+last.length()==d) {
                        copies.back() = Move(last.source(),last.destination(),last.length()+length);
                        continue;
                    }
                }
                copies.emplace_back(s,d,length);
            }
        }
        ++count;
        frontier.swap(next);
    }
    if (covered==volume) {
        copies_ = std::move(copies);
        waves_ = count;
        cycles_.clear();
        remaining_.clear();
        paths_.clear();
    }
}
} // namespace relocation::detail
