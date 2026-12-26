// General interval comparison. Both methods get the original list and the same
// scratch cap. Build with -DMEASURE_METADATA only for the separate allocation audit.
#include "planner.hpp"
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <stdexcept>
#include <string>

#ifdef MEASURE_METADATA
#include "allocation.hpp"
#endif

using namespace relocation;
using namespace relocation::detail;
using Byte = unsigned char;
using Clock = std::chrono::steady_clock;
constexpr size_t K = 4096;

/// Direct path and cycle traversal with one visited bit per buffer byte.
/// An instance contains the visited state of a single execution.
class Direct {
    // Within a run, source = destination + delta (unsigned modular addition).
    // A zero displacement denotes a gap after normalization.
    struct Run { size_t end, delta; };
    std::vector<Run> runs;
    std::vector<size_t> page;
    std::vector<uint64_t> seen;
    Moves ends;

    /// Find the inverse translation at x, starting with its 4 KiB page.
    const Run& lookup(size_t x) const {
        size_t i = page[x >> 12];
        while (runs[i].end <= x) ++i;
        return runs[i];
    }

    /// Mark destinations [x,x+n), including partial words at both ends.
    void mark(size_t x, size_t n) {
        while (n) {
            auto w = std::min(n, 64 - x%64);
            seen[x/64] |= (~uint64_t(0) >> (64-w)) << (x%64);
            x += w;
            n -= w;
        }
    }

    /// Copy one path or cycle backward. Each lookup narrows the batch to offsets
    /// that follow the same route. Return the number of adjacent positions handled.
    size_t walk(Byte* p, Byte* temp, size_t start, size_t width, bool cycle) {
        auto x = start;
        Byte saved = p[x];
        for (;;) {
            auto r = lookup(x);
            width = std::min(width, r.end-x);
            if (!r.delta) break;
            seen[x/64] |= uint64_t(1) << (x%64);
            size_t y = x + r.delta;
            if (y == start) {
                p[x] = saved;
                break;
            }
            p[x] = p[y];
            x = y;
        }
        // The first byte is complete. Follow its route again for the rest.
        if (width > 1) {
            size_t len = width-1;
            if (cycle) std::memcpy(temp, p+start+1, len);
            x = start;
            for (;;) {
                auto r = lookup(x);
                if (!r.delta) break;
                mark(x+1, len);
                size_t y = x + r.delta;
                if (y == start) {
                    std::memcpy(p+x+1, temp, len);
                    break;
                }
                std::memmove(p+x+1, p+y+1, len);
                x = y;
            }
        }
        return width;
    }

public:
    /// Build destination runs and an index for n bytes. The virtual moves from
    /// completeMapping identify path ends only. They never write payload data.
    Direct(size_t n, const Moves& input) : seen((n+63)/64) {
        auto a = normalizeInput(n, input, 1);
        auto b = completeMapping(a);
        ends.assign(b.begin()+a.size(), b.end());
        std::sort(a.begin(), a.end(), [](Move x, Move y) {
            return x.destination() < y.destination();
        });
        size_t pos = 0;
        for (auto m : a) {
            if (pos < m.destination()) runs.push_back({m.destination(), 0});
            pos = m.destination() + m.length();
            runs.push_back({pos, m.source()-m.destination()});
        }
        if (pos < n) runs.push_back({n, 0});
        for (size_t x=0, i=0; x<n; x+=K) {
            while (runs[i].end <= x) ++i;
            page.push_back(i);
        }
    }

    /// Consume paths from destination-only positions. Every remaining unvisited
    /// destination belongs to a cycle. tmp must provide K disjoint bytes.
    void execute(Byte* p, Byte* tmp) {
        for (auto m : ends)
            for (size_t i=0; i<m.length();)
                i += walk(p, tmp, m.source()+i, std::min(K, m.length()-i), false);
        size_t pos = 0;
        for (auto r : runs) {
            if (r.delta) {
                while (pos < r.end) {
                    auto mask = ~seen[pos/64] & (~uint64_t(0) << (pos%64));
                    if (!mask) {
                        pos = (pos/64+1)*64;
                        continue;
                    }
                    pos = pos/64*64 + __builtin_ctzll(mask);
                    if (pos >= r.end) break;
                    pos += walk(p, tmp, pos, K, true);
                }
            }
            pos = r.end;
        }
    }
};

#ifndef MEASURE_METADATA
/// Reset the common buffer before each call, with a fixed input for both methods.
static void fillPayload(std::vector<Byte>& a) {
    uint32_t x = 71;
    for (auto& v : a) {
        x = x*1664525u + 1013904223u;
        v = x >> 24;
    }
}

/// Measure construction and execution together. Check gaps as well as destinations.
static void measure(const std::string& name, size_t n, const Moves& moves, int trials) {
    std::vector<Byte> p(n), expected(n), tmp(K);
    fillPayload(p);
    expected = p;
    for (auto m : moves)
        std::memcpy(expected.data()+m.destination(), p.data()+m.source(), m.length());
    for (int t=0; t<=trials; ++t) {
        for (int i=0; i<2; ++i) {
            fillPayload(p);
            bool direct = (t+i)%2 == 0;
            auto a = Clock::now(), b = a, c = a;
            if (direct) {
                Direct plan(n, moves);
                b = Clock::now();
                plan.execute(p.data(), tmp.data());
                c = Clock::now();
            } else {
                auto plan = Plan::fast(n, moves);
                b = Clock::now();
                plan.execute(p.data(), n, tmp.data(), K);
                c = Clock::now();
            }
            if (p != expected) throw std::logic_error(name + (direct ? " Direct" : " Fast"));
            using Ms = std::chrono::duration<double,std::milli>;
            std::cout << name << ' ' << t << ' ' << (direct ? "Direct" : "Fast") << ' '
                      << Ms(b-a).count() << ' ' << Ms(c-b).count() << ' '
                      << Ms(c-a).count() << std::endl;
        }
    }
}
#else
/// Measure each constructor independently, with the caller's move list already live.
static void measure(const std::string& name, size_t n, const Moves& moves, int) {
    const auto d = constructionBytes([&] { return Direct(n, moves); });
    const auto p = constructionBytes([&] { return Plan::fast(n, moves); });
    std::cout << name << ' ' << d.first << ' ' << d.second << ' '
              << p.first << ' ' << p.second << std::endl;
}
#endif

/// Read the deterministic fixtures streamed by run.py. Zero trials checks one pair.
int main(int argc, char** argv) {
    int trials = argc == 2 ? std::stoi(argv[1]) : 10;
    std::string name;
    size_t count;
    while (std::cin >> name >> count) {
        Moves moves;
        size_t n = 0;
        for (size_t i=0, s, d, w; i<count; ++i) {
            if (!(std::cin >> s >> d >> w) || w > size_t(-1)-std::max(s,d)) return 1;
            moves.emplace_back(s,d,w);
            n = std::max(n, std::max(s,d)+w);
        }
        measure(name, n, moves, trials);
    }
}
