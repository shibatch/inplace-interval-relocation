#include <cstddef>
#include <cstdint>

namespace relocation {
// Separate translation unit so both methods call the same byte loop.
/// Copy n bytes with memmove semantics. On the benchmark's flat address space, a destination
/// starting inside the source requires a backward walk.
void sharedCopy(void* dst, const void* src, std::size_t n) {
    auto d = static_cast<unsigned char*>(dst);
    auto s = static_cast<const unsigned char*>(src);
    if (reinterpret_cast<std::uintptr_t>(d) - reinterpret_cast<std::uintptr_t>(s) < n) {
        while (n) { --n; d[n] = s[n]; }
    } else {
        for (std::size_t i = 0; i < n; ++i) d[i] = s[i];
    }
}
}
