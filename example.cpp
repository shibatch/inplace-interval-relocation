#include "relocation.hpp"
#include <iostream>
#include <string>

/// Verify the paper's partial relocation and a tiled swap with a short tail.
int main() {
    using relocation::Plan;
    // ABCDE -> CDCAB (Section 1)
    const auto plan = Plan::fast(5, {{0,3,2}, {2,0,2}});
    std::string payload="ABCDE";
    std::vector<unsigned char> scratch(plan.peakScratch());
    plan.execute(payload.data(),payload.size(),scratch.data(),scratch.size());
    std::cout << payload << '\n';
    if (payload!="CDCAB") return 1;

    constexpr size_t width=64*4096+17;
    const auto swap = Plan::fast(2*width, {{0,width,width},{width,0,width}});
    const std::string input=std::string(width,'A')+std::string(width,'B');
    auto result=input;
    scratch.resize(swap.peakScratch());
    swap.execute(result.data(),result.size(),scratch.data(),scratch.size());
    if (result!=std::string(width,'B')+std::string(width,'A')) return 1;
    std::cout << "Swap: " << swap.transfers() << " transfers\n";
}
