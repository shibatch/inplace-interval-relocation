// Separate allocation audit. Count live requested heap bytes, excluding the common
// input, payload and scratch. Headers, allocator rounding and stack storage are excluded.
#include <cstddef>
#include <cstdlib>
#include <new>
static size_t liveBytes, highWater;
struct alignas(std::max_align_t) Header { size_t size; };
void* operator new(std::size_t n) {
    if(n>size_t(-1)-sizeof(Header)) throw std::bad_alloc();
    auto h=static_cast<Header*>(std::malloc(sizeof(Header)+n));
    if(!h) throw std::bad_alloc();
    h->size=n; liveBytes+=n;
    if(liveBytes>highWater) highWater=liveBytes;
    return h+1;
}
void operator delete(void* p) noexcept {
    if(!p)return;
    auto h=static_cast<Header*>(p)-1;
    liveBytes-=h->size;
    std::free(h);
}
void operator delete(void* p,std::size_t) noexcept {::operator delete(p);}

/// Count peak and retained heap requests above the baseline on entry.
/// The benchmark runs one constructor at a time with no other allocations.
template<class Factory>
static std::pair<size_t,size_t> constructionBytes(Factory make) {
    const auto base = liveBytes;
    highWater = base;
    std::pair<size_t,size_t> result;
    {
        auto object = make();
        result = {highWater-base, liveBytes-base};
    }
    if (liveBytes != base) throw std::logic_error("Unbalanced metadata audit");
    return result;
}
