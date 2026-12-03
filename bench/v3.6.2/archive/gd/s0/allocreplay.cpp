// GD-S0: what one statement's heap allocations cost against the host
// allocator, with nothing else running - the census's sizes for one
// statement allocated in the order given and freed in reverse, in a loop.
//
//     allocreplay <rounds> <size> [<size> ...]
//
// Prints ns per round (one statement's worth) and per allocate/free pair.
// It is a floor for the allocator's share, not the share: the statement's
// own order of frees, its cache state and its other threads are not here.
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <vector>

int main(int argc, char** argv) {
    if (argc < 3) return 2;
    const long rounds = std::atol(argv[1]);
    std::vector<std::size_t> sizes;
    for (int i = 2; i < argc; ++i) sizes.push_back(static_cast<std::size_t>(std::atol(argv[i])));
    std::vector<void*> held(sizes.size());
    volatile unsigned char sink = 0;
    for (int pass = 0; pass < 2; ++pass) {  // the first pass warms the allocator
        const auto t0 = std::chrono::steady_clock::now();
        for (long r = 0; r < rounds; ++r) {
            for (std::size_t i = 0; i < sizes.size(); ++i) {
                held[i] = ::operator new(sizes[i]);
                *static_cast<unsigned char*>(held[i]) = static_cast<unsigned char>(r);
            }
            sink = sink + *static_cast<unsigned char*>(held[0]);
            for (std::size_t i = sizes.size(); i-- > 0;) ::operator delete(held[i]);
        }
        const auto t1 = std::chrono::steady_clock::now();
        const double ns = std::chrono::duration<double, std::nano>(t1 - t0).count() / rounds;
        if (pass == 1) {
            std::printf("allocations %zu rounds %ld ns_per_round %.1f ns_per_pair %.2f\n",
                        sizes.size(), rounds, ns, ns / sizes.size());
        }
    }
    return 0;
}
