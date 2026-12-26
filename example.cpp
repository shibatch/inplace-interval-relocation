#include "relocation.hpp"
#include <iostream>
#include <string>

/// Verify the paper's partial relocation and a tiled swap with a short tail. In OpenMP builds
/// compare parallel replay on fresh data with the serial result.
int main() {
    using relocation::Plan;
    // ABCDE -> CDCAB (Section 1)
    Plan plan(5, {{0,3,2}, {2,0,2}});
    std::string payload="ABCDE";
    plan.execute(payload.data(),payload.size());
    std::cout << payload << '\n';
    if (payload!="CDCAB") return 1;

    constexpr size_t width=64*4096+17, slot=4096;
    const Plan swap(2*width, {{0,width,width},{width,0,width}},slot);
    const std::string input=std::string(width,'A')+std::string(width,'B');
    auto serial=input;
    std::vector<unsigned char> scratch(slot);
    swap.execute(serial.data(),serial.size(),scratch.data(),scratch.size());
    if (serial!=std::string(width,'B')+std::string(width,'A')) return 1;
    std::cout << "Serial: " << swap.transfers() << " transfers\n";
#ifdef _OPENMP
    auto parallel=input;
    constexpr int workers=4;
    scratch.resize(workers*slot);
    swap.executeParallel(parallel.data(),parallel.size(),scratch.data(),scratch.size(),slot,workers);
    if (parallel!=serial) return 1;
    std::cout << "OpenMP: identical result\n";
#endif
}
