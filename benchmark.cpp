#ifdef _OPENMP
#include <omp.h>
#endif
#include "relocation.hpp"
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string>
#include <tuple>

using namespace relocation;
using Byte = unsigned char;
using Moves = std::vector<Move>;
constexpr size_t K = 4096;
/// The three planning policies share the same replay engine. Wave, Rotate and Full serve as
/// direct baselines.
enum Method { Wave, Rotate, Snapshot, Reuse, Full, Cycle };
constexpr const char* names[] = {"Wave","Rotate","Snapshot","Reuse","Full","Cycle"};

#ifdef AUDIT
/// Single-threaded observer for the counting build. Rotate supplies the reference order for
/// Equal swap on the same pair of buffers.
class Audit {
    using Transfer = std::tuple<void*,const void*,size_t>;
    std::vector<Transfer> reference_;
    Byte* base_ = nullptr;
    size_t bytes_ = 0, calls_ = 0, managed_ = 0, saved_ = 0;
    bool record_ = false;
public:
    /// Reset counters for one method. A Rotate run also begins a new reference trace.
    void begin(Byte* data, size_t n, Method m) {
        base_ = data;
        bytes_ = n;
        calls_ = managed_ = saved_ = 0;
        record_ = m == Rotate;
        if (record_) reference_.clear();
    }
    /// Record one transfer before writing. These fixtures write only to the payload or
    /// scratch. For Equal swap compare both addresses and the byte length at each step.
    void observe(void* dst, const void* src, size_t n) {
        if (uintptr_t(dst)-uintptr_t(base_) < bytes_) managed_ += n;
        else saved_ += n;
        if (bytes_ == (1u<<25)) {
            if (record_) reference_.emplace_back(dst,src,n);
            else if (reference_.at(calls_) != Transfer(dst,src,n))
                throw std::logic_error("Equal swap trace mismatch");
        }
        ++calls_;
    }
    /// Check the trace length and available plan counters, then write one CSV row of observed
    /// counts and amplification.
    void report(const char* label, Method method, const std::optional<Plan>& plan) const {
        if (!reference_.empty() && calls_ != reference_.size())
            throw std::logic_error("Equal swap trace length mismatch");
        if (plan && (calls_ != plan->transfers() || managed_ != plan->managedWrites()
                     || saved_ != plan->scratchWrites()))
            throw std::logic_error("Accounting mismatch");
        std::printf("%s,%s,%zu,%zu,%zu,%zu,%.9f,%.9f\n",label,names[method],bytes_,
                    calls_,managed_,saved_,double(managed_)/bytes_,double(managed_+saved_)/bytes_);
    }
};
static Audit audit;
namespace relocation {
/// Count a transfer and perform it with overlap-safe semantics in the audit build.
void sharedCopy(void* d, const void* s, size_t n) {
    audit.observe(d,s,n);
    std::memmove(d,s,n);
}
}
#elif defined(SHARED_COPY)
namespace relocation { void sharedCopy(void*, const void*, size_t); }
#endif

/// Transfer n bytes between disjoint regions through the selected benchmark backend.
static void copyBytes(Byte* dst, const Byte* src, size_t n) {
#ifdef SHARED_COPY
    sharedCopy(dst,src,n);
#else
    std::memcpy(dst,src,n);
#endif
}
/// Transfer n bytes with overlap allowed through the same backend as plan replay.
static void moveBytes(Byte* dst, const Byte* src, size_t n) {
#ifdef SHARED_COPY
    sharedCopy(dst,src,n);
#else
    std::memmove(dst,src,n);
#endif
}

/// Dedicated baseline for exchanging adjacent blocks. It needs one disjoint temporary buffer
/// and builds no relocation program.
class Rotation {
    Byte* scratch_;
    size_t limit_;
    /// Exchange disjoint intervals of n bytes using three transfers per tile, including the
    /// short tail.
    void exchange(Byte* p, Byte* q, size_t n) const {
        while (n) {
            auto w = std::min(n,limit_);
            copyBytes(scratch_,p,w);
            copyBytes(p,q,w);
            copyBytes(q,scratch_,w);
            p += w;
            q += w;
            n -= w;
        }
    }
public:
    /// Borrow at least limit bytes of separate scratch. The limit must be positive.
    Rotation(Byte* scratch, size_t limit) : scratch_(scratch), limit_(limit) {}
    /// Turn adjacent blocks A,B of positive lengths a,b into B,A. Exchange equal prefixes or
    /// suffixes until one remaining block fits in scratch.
    void run(Byte* p, size_t a, size_t b) const {
        while (a > limit_ && b > limit_) {
            if (a <= b) {
                exchange(p,p+a,a);
                if (a == b) return;
                p += a;
                b -= a;
            } else {
                exchange(p+a-b,p+a,b);
                a -= b;
            }
        }
        if (a <= b) {
            copyBytes(scratch_,p,a);
            moveBytes(p,p+a,b);
            copyBytes(p+b,scratch_,a);
        } else {
            copyBytes(scratch_,p+a,b);
            moveBytes(p+b,p,a);
            copyBytes(p,scratch_,b);
        }
    }
};

/// Own a contiguous allocation with room to align its usable start to a cache line.
class Buffer {
    std::vector<Byte> storage_;
public:
    /// Reserve n usable bytes plus the maximum possible alignment padding.
    explicit Buffer(size_t n) : storage_(n+63) {}
    /// Return a 64-byte-aligned address valid while this buffer remains in place.
    Byte* data() { return storage_.data() + ((-uintptr_t(storage_.data())) & 63); }
};

/// Own one dense permutation fixture and its independent reference result. Reuse the
/// allocations while restoring identical input bytes before each method.
class Benchmark {
    const char* label_;
    Moves moves_;
    size_t n_, limit_;
    Buffer payload_, scratch_;
    std::vector<Byte> expected_;

    /// Deterministic initial byte at payload offset i, also used to compute the reference
    /// output.
    static Byte value(size_t i) {
        uint32_t x = uint32_t(i)*2654435761u;
        x ^= x>>16;
        return Byte((x*2246822519u)>>24);
    }
    /// Sum all interval lengths. For these dense layouts the result is the payload size.
    static size_t volume(const Moves& moves) {
        size_t n = 0;
        for (auto m : moves) n += m.length();
        return n;
    }
    /// Run and verify one method. Trial zero is a warm-up for timing builds. Exclude
    /// initialization, output verification and plan destruction from the measured interval.
    void run(Method method, int trial) {
        auto p = payload_.data(), s = scratch_.data();
        for (size_t i=0; i<n_; ++i) p[i] = value(i);
        size_t k = method == Full ? n_ : method == Cycle ? 0 : limit_;
        std::optional<Plan> plan;
#ifdef AUDIT
        (void)trial;
        audit.begin(p,n_,method);
#else
        using Clock = std::chrono::steady_clock;
        auto start = Clock::now();
#endif
        if (method == Reuse) plan.emplace(n_,moves_,k,std::vector<size_t>{4194304,262144,32768});
        if (method == Snapshot || method == Cycle) plan.emplace(n_,moves_,k);
#ifndef AUDIT
        auto ready = plan ? Clock::now() : start;
#endif
        if (plan) plan->execute(p,n_,s,k);
        else if (method == Rotate) Rotation(s,k).run(p,moves_[0].length(),moves_[1].length());
        else if (method == Wave) {
            moveBytes(s,p,1);
            for (size_t i=1; i<n_; ++i) moveBytes(p+i-1,p+i,1);
            moveBytes(p+n_-1,s,1);
        } else {
            copyBytes(s,p,n_);
            for (auto m : moves_) copyBytes(p+m.destination(),s+m.source(),m.length());
        }
#ifndef AUDIT
        auto end = Clock::now();
#endif
        if (!std::equal(expected_.begin(),expected_.end(),p)) throw std::logic_error(label_);
#ifdef AUDIT
        audit.report(label_,method,plan);
#else
        using Ms = std::chrono::duration<double,std::milli>;
        if (trial) std::printf("%s,%s,%d,%zu,%zu,%.6f,%.6f,%.6f\n",label_,names[method],
            trial,n_,k,Ms(ready-start).count(),Ms(end-ready).count(),Ms(end-start).count());
#endif
    }
public:
    /// Prepare a complete disjoint permutation with a positive working limit k. The label must
    /// remain valid through measure(). Reject out-of-range intervals.
    Benchmark(const char* label, Moves moves, size_t k=K)
        : label_(label), moves_(std::move(moves)), n_(volume(moves_)), limit_(k),
          payload_(n_), scratch_(n_), expected_(n_) {
        for (auto m : moves_) if (m.length()>n_ || m.source()>n_-m.length() || m.destination()>n_-m.length()) throw std::invalid_argument(label_);
        for (auto m : moves_)
            for (size_t i=0; i<m.length(); ++i) expected_[m.destination()+i] = value(m.source()+i);
    }
#ifdef _OPENMP
    /// Time independent replays of one immutable Reuse plan. Rotate team size
    /// each round and verify the entire payload outside the timed interval.
    void scaling() {
        using Clock = std::chrono::steady_clock;
        using Ms = std::chrono::duration<double,std::milli>;
        const Plan plan(n_,moves_,K,{4194304,262144,32768});
        Buffer slots(8*K);
        auto p=payload_.data();
        for (int round=0; round<=12; ++round) {
            for (int i=0; i<4; ++i) {
                int workers=1<<((round+i)%4);
                int observed=0;
                #pragma omp parallel num_threads(workers)
                {
                    #pragma omp single
                    observed=omp_get_num_threads();
                }
                if (observed!=workers) throw std::runtime_error("OpenMP team size unavailable");
                for (size_t j=0; j<n_; ++j) p[j]=value(j);
                auto start=Clock::now();
                plan.executeParallel(p,n_,slots.data(),workers*K,K,workers);
                auto end=Clock::now();
                if (!std::equal(expected_.begin(),expected_.end(),p)) throw std::logic_error(label_);
                if (round) std::printf("%s,%d,%d,%zu,%zu,%zu,%.6f\n",label_,round,workers,n_,
                                       workers*K,plan.transfers(),Ms(end-start).count());
            }
        }
    }
#endif
    /// Run each method once per round, rotating the first method. A trials value of zero runs
    /// only the counting round.
    void measure(const std::vector<Method>& methods, int trials=5) {
        for (int t=0; t<=trials; ++t)
            for (size_t i=0; i<methods.size(); ++i) run(methods[(i+t)%methods.size()],t);
    }
};

/// Construct the pair of translations that swaps adjacent blocks of lengths a and b.
static Moves swapBlocks(size_t a, size_t b) { return {{0,b,a},{a,0,b}}; }
#ifndef AUDIT
/// Read the next requested layout from the ordered stream supplied by bench/run.py.
/// Suites request their layouts in generator order. Reject missing or truncated input.
static Moves layout(const std::string& name, size_t count) {
    std::string label;
    size_t n, source, destination, length;
    while (std::cin >> label >> n) {
        Moves moves;
        for (size_t i=0; i<n; ++i) {
            if (!(std::cin >> source >> destination >> length))
                throw std::runtime_error("Truncated layout: "+label);
            if (label==name) moves.emplace_back(source,destination,length);
        }
        if (label==name && moves.size()==count) return moves;
    }
    throw std::runtime_error("Missing or invalid layout: "+name);
}
#endif

/// Emit the audit table or a timing CSV for the default suite, --extended, --pairs or --policies. Unknown
/// options return status 2 in the timing build.
int main([[maybe_unused]] int argc, [[maybe_unused]] char** argv) {
    const auto equal = swapBlocks(16777216,16777216);
    const auto fib = swapBlocks(9227465,14930352);
    const auto coprime = swapBlocks(2097152,2097151);
    const std::vector<Method> pair{Rotate,Snapshot,Reuse};
#ifdef AUDIT
    std::puts("Layout,Method,V,C,WD,WT,AD,A");
    Benchmark("Equal swap",equal).measure(pair,0);
    Benchmark("Fibonacci swap",fib).measure(pair,0);
    Benchmark("Coprime rotation",coprime).measure(pair,0);
    std::fputs("Equal swap: all three ordered transfer traces match.\n",stderr);
#else
#ifdef _OPENMP
    if (argc==2 && std::string(argv[1])=="--scaling") {
        omp_set_dynamic(0);
        std::puts("case,trial,workers,V,reserved,transfers,execute_ms");
        Benchmark("Equal",equal).scaling();
        Benchmark("Fibonacci",fib).scaling();
        Benchmark("Random",layout("random-1024",1024)).scaling();
        return 0;
    }
#endif
    std::puts("case,method,trial,V,limit,plan_ms,execute_ms,combined_ms");
    std::string option = argc>1 ? argv[1] : "";
    if (option=="--extended") {
        const std::vector<Method> extra{Snapshot,Reuse,Full};
        Benchmark("Near-equal swap",layout("near-equal-swap",2)).measure(extra);
        Benchmark("Three blocks",layout("three-blocks",3)).measure(extra);
        Benchmark("Random 64",layout("random-64",64)).measure(extra);
        Benchmark("Random 256",layout("random-256",256)).measure(extra);
    } else if (option=="--pairs") {
        Benchmark("Equal",equal).measure(pair,42);
        Benchmark("Fibonacci",fib).measure(pair,42);
    } else if (option=="--policies") {
        const std::vector<Method> policies{Cycle,Snapshot,Reuse};
        Benchmark("Coprime rotation",coprime).measure(policies);
        Benchmark("Skew swap",layout("skew-swap",2)).measure(policies);
        Benchmark("Equal swap",equal).measure(policies);
        Benchmark("Fibonacci swap",fib).measure(policies);
        Benchmark("Random 16",layout("random-16",16)).measure(policies);
    } else if (option.empty()) {
        const std::vector<Method> all{Rotate,Snapshot,Reuse,Full};
        Benchmark("Left",swapBlocks(1,4194303),1).measure({Wave,Rotate,Snapshot});
        Benchmark("Coprime",coprime).measure(all);
        Benchmark("Equal",equal).measure(all);
        Benchmark("Fibonacci",fib).measure(all);
        Benchmark("Random",layout("random-1024",1024)).measure({Snapshot,Reuse,Full});
    } else return 2;
#endif
}
