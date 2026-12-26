#include "relocation.hpp"
#include <algorithm>
#include <array>
#include <cstring>
#include <iostream>
#include <numeric>
#include <random>
#include <stdexcept>
using namespace relocation;
using Bytes=std::vector<unsigned char>;
using Moves=std::vector<Move>;
static std::mt19937 rng(7162026);
/// Fail the test on a false invariant even in builds with assertions disabled.
static void check(bool ok) {
    if (!ok) throw std::logic_error("Test failed");
}
/// Require the supplied test to reject its input with std::invalid_argument.
template<class Test> void rejects(Test test) {
    try { test(); } catch (const std::invalid_argument&) { return; }
    throw std::logic_error("Invalid input accepted");
}

// Independent direct replay of small schedules. Copy each range via a snapshot.
/// Independent interpreter for small programs. Separate arrays model all three spaces and
/// every read takes a temporary snapshot before the write.
class Audit {
    const Plan& plan_;
    std::array<Bytes,3> spaces_;
    size_t calls_=0, bytes_=0, writes_=0, saves_=0, peak_=0, temporary_=0;
    /// Replay an instruction under the supplied shift and inherited width. Check child order
    /// and both memory bounds while accumulating transfer statistics.
    void visit(size_t id, size_t offset, size_t bound) {
        const auto& op=plan_.instructions().at(id);
        auto w=op.width() ? op.width() : bound;
        if (op.op()==Op::Sequence) {
            check(op.first()<id && op.second()<id);
            visit(op.first(),offset,w);
            visit(op.second(),offset,w);
        } else if (op.op()==Op::Repeat) {
            check(op.first()<id);
            for (size_t i=0;i<op.count();++i) visit(op.first(),offset+op.offset(i),w);
        } else {
            auto s=op.source()+(op.from()==Space::Data ? offset : 0);
            auto d=op.destination()+(op.to()==Space::Data ? offset : 0);
            auto& from=spaces_.at(size_t(op.from()));
            auto& to=spaces_.at(size_t(op.to()));
            check(w && w<=from.size() && s<=from.size()-w && w<=to.size() && d<=to.size()-w);
            Bytes copy(from.begin()+s,from.begin()+s+w);
            std::copy(copy.begin(),copy.end(),to.begin()+d);
            ++calls_;
            bytes_+=w;
            if (op.to()==Space::Data) writes_+=w;
            if (op.to()==Space::Scratch) { saves_+=w; peak_=std::max(peak_,d+w); }
            if (op.to()==Space::Word) ++temporary_;
        }
    }
public:
    /// Borrow the plan and copy the initial payload into an isolated execution environment.
    Audit(const Plan& plan,const Bytes& input)
        : plan_(plan),spaces_{input,Bytes(plan.peakScratch()),Bytes(sizeof(size_t))} {}
    /// Replay every entry once and compare the complete payload and observed counters with
    /// their expected values.
    void verify(const Bytes& expected) {
        for (auto id:plan_.entries()) visit(id,0,0);
        check(spaces_[0]==expected && plan_.transfers()==calls_ && plan_.copyBytes()==bytes_);
        check(writes_==plan_.managedWrites() && saves_==plan_.scratchWrites());
        check(peak_==plan_.peakScratch() && temporary_==plan_.privateSaves());
    }
};

/// Compare a plan against simultaneous moves from an untouched copy. Check scratch limits
/// and independently replay small plans.
void verify(size_t n, const Moves& moves, size_t k, std::vector<size_t> thresholds,
            Policy policy=Policy::FirstReturn, size_t unit=1) {
    Plan plan(n,moves,k,thresholds,unit,policy);
    Bytes input(n);
    for (auto& v:input) v=static_cast<unsigned char>(rng());
    auto expected=input;
    for (auto m:moves)
        std::copy_n(input.data()+m.source(),m.length(),expected.data()+m.destination());
    auto actual=input;
    auto peak=plan.peakScratch();
    check(peak<=k && plan.managedWrites()>=plan.movedBytes());
    Bytes tmp(peak);
    if (peak) {
        rejects([&]{ plan.execute(actual.data(),n,tmp.data(),peak-1); });
        check(actual==input);
    }
    plan.execute(actual.data(),n,tmp.data(),tmp.size());
    check(actual==expected);
    if (n<=512) Audit(plan,input).verify(expected);
}

/// Exercise 20,000 reproducible layouts with independently shuffled rows, varying gaps,
/// scratch capacities and planning policies.
void randomLayouts() {
    for (size_t trial=0;trial<20000;++trial) {
        size_t n=1+rng()%12;
        std::vector<size_t> order(n),length(n),src(n),dst(n);
        std::iota(order.begin(),order.end(),0);
        for (auto& len:length) len=1+rng()%16;
        auto place=[&](auto& row) {
            std::shuffle(order.begin(),order.end(),rng);
            size_t pos=0;
            for (auto i:order) {
                pos+=rng()%(trial%4+1);
                row[i]=pos;
                pos+=length[i];
            }
            return pos;
        };
        size_t a=place(src), b=place(dst);
        Moves moves;
        for (size_t i=0;i<n;++i) moves.emplace_back(src[i],dst[i],length[i]);
        verify(std::max(a,b)+1,moves,trial%12,{128,48,16},
               trial%3 ? Policy::FirstReturn : Policy::PreferWaves);
    }
}

/// Run invalid-input, boundary, rotation, staging and random tests. Any failed invariant
/// terminates the suite.
int main() {
    rejects([]{ Plan(8,{{0,1,0}}); });
    rejects([]{ Plan(8,{{0,0,2},{1,4,2}}); });
    rejects([]{ Plan(8,{{0,4,2},{3,5,2}}); });
    rejects([]{ Plan(8,{{0,7,2}}); });
    rejects([]{ Plan(8,{{0,1,2}},0,{},2); });
    rejects([]{ Plan(8,{},4,{8,12}); });
    rejects([]{ Plan(8,{},4,{},0); });
    verify(0,{},0,{});
    verify(5,{{0,3,2},{2,0,2}},0,{});
    verify(80,{{8,56,20},{56,8,20}},7,{44,24,12},Policy::FirstReturn,4);
    verify(256,{{0,80,176}},4096,{},Policy::PreferWaves);
    check(Plan(256,{{0,80,176}},4096,{},4,Policy::PreferWaves).waves()==3);
    for (size_t k: {0,1,8,9,16,32,64}) {
        verify(201,{{0,67,67},{67,134,67},{134,0,67}},k,{});
        verify(164,{{0,15,15},{15,0,15},{30,97,67},{97,30,67}},k,{});
    }
    for (size_t a=1;a<=33;++a)
        for (size_t b=1;b<=33;++b) verify(a+b,{{0,b,a},{a,0,b}},0,{});
    for (size_t a=10;a<84;++a)
        for (size_t b:{a+1,2*a+1}) for (size_t k=1;k<=13;++k) {
            verify(a+b,{{0,b,a},{a,0,b}},k,{96,32});
            verify(a+b,{{0,a,b},{b,0,a}},k,{});
        }
    {
        verify(200006,{{0,100003,100003},{100003,0,100003}},4096,{},Policy::FirstReturn,1);
        verify(317811,{{0,196418,121393},{121393,0,196418}},4096,{65536,16384,8192},Policy::FirstReturn,1);
    }
    check(Plan(4194303,{{0,2097151,2097152},{2097152,0,2097151}},4096).transfers()==1541);
    check(Plan(24157817,{{0,14930352,9227465},{9227465,0,14930352}},4096,
               {4194304,262144,32768}).transfers()==7774);
    size_t length=std::numeric_limits<size_t>::max()/4;
    check(Plan(3*length+1,{{0,1,length},{2*length+1,2*length,length}}).movedBytes()==2*length);
    // Only boundaries adjacent in both rows and in the same order disappear.
    verify(12, {{4,8,4},{8,0,4},{0,4,4}}, 3, {});
    verify(16, {{4,10,2},{0,6,2},{2,8,2},{12,12,4}}, 4, {}, Policy::FirstReturn,2);
    verify(12, {{0,6,2},{2,9,2}}, 4, {});  // gap in the destination
    verify(12, {{0,6,2},{3,8,2}}, 4, {});  // gap in the source
    verify(12, {{0,8,2},{2,6,2}}, 4, {});  // reversed destinations
    rejects([] { Plan(10,{{0,4,2},{2,6,2},{5,5,1}}); });
    const size_t a=16777223, b=8388621, c=5592410, n=a+b+c;
    const Moves split{{a,c+a,b},{a+b,0,c},{0,c,a}};
    const Moves joined{{0,c,a+b},{a+b,0,c}};
    for (const auto& levels : std::vector<std::vector<size_t>>{{},{4194304,262144,32768}}) {
        const Plan x(n,split,4096,levels), y(n,joined,4096,levels);
        check(x.records()==y.records() && x.transfers()==y.transfers());
        check(x.managedWrites()==y.managedWrites() && x.scratchWrites()==y.scratchWrites());
        check(x.transfers()==(levels.empty()?8213u:8214u));
    }
    // Public speed preset used in the README and the general benchmark.
    check(Plan::fast(n,split).transfers()==8214);
    check(Plan::fast(256,{{0,80,176}}).waves()==3);
    check(Plan::fast(0,{}).peakScratch()==0);
    rejects([] { Plan::fast(10,{{0,5,6}}); });
    // Exercise the public scratch budget at and around all three stage boundaries.
    {
        constexpr size_t half = 65553;
        const Moves swap{{0,half,half},{half,0,half}};
        Bytes input(2*half);
        for (size_t i=0; i<input.size(); ++i) input[i] = static_cast<unsigned char>(i);
        Bytes expected = input;
        std::rotate(expected.begin(), expected.begin()+half, expected.end());
        for (size_t limit : {0,1,7,4096,32767,32768,32769,65536,262143,262144,
                             262145,4194303,4194304,4194305}) {
            const auto plan = Plan::fast(input.size(), swap, limit);
            check(plan.peakScratch() <= limit);
            Bytes data = input, scratch(plan.peakScratch());
            if (scratch.empty()) plan.execute(data.data(),data.size());
            else {
                rejects([&]{ plan.execute(data.data(),data.size(),scratch.data(),scratch.size()-1); });
                check(data == input);
                plan.execute(data.data(),data.size(),scratch.data(),scratch.size());
            }
            check(data == expected);
            if (limit == 65536) check(plan.peakScratch() > 4096);
        }
        check(Plan::fast(n,split,4096).transfers() == Plan::fast(n,split).transfers());
    }
    randomLayouts();
    std::cout<<"Passed 20,000 randomized layouts and all targeted cases.\n";
}
