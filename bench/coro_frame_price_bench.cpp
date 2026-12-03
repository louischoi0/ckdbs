// A `Coro` frame's price, in-process (GD-S4, GD-Q6).
//
// `instructions/v3.6.0/workorder-gd-coroutine-frame-cost.md` GD-Q6 asks for
// one figure at the milestone's close: **what a frame costs - allocate,
// first resume, destroy - in ns**, with the frame cache and without, so
// that a later order that wants a coroutine on a per-tuple path can ask the
// operator with a number instead of `sched.md` §3's rule alone.
//
// ---- What is measured ------------------------------------------------------
//
// One thread, pinned where the host allows it, no scheduler and no server:
//
//   call      a plain function returning a `Status`, never inlined - what
//             the same body costs with no frame
//   frame     a `Coro` whose body is `co_return Status::OK()`: the call
//             (the frame's allocation and the promise's construction), one
//             `Resume()` to its final suspension, the result read, the
//             destruction (the frame's free). A frame of the cache's
//             smallest class
//   await     a `Coro` that `co_await`s `frame`'s coroutine once: two frames
//             live at once and `AwaitCoro`'s link, resumed in
//             `CoroTask::Poll`'s order (`TryResumeDeepest`: the deepest
//             pending coroutine, then its parent) without `Poll`'s
//             wait-state hooks
//   block N   `AllocateCoroFrame(N)` then `FreeCoroFrame`, the frame's
//             memory alone, at the four sizes a point `SELECT`'s frames
//             have at `165faba7f` (376, 416, 1,304 and 1,552 bytes,
//             `bench/v3.6.2/archive/gd/s1/frames.json`)
//   point4    those four blocks allocated together and freed in reverse,
//             as a point `SELECT`'s nest does
//
// The same source linked against a library built with
// `KDS_CORO_FRAME_CACHE` and against one built without it gives the two
// columns; `CoroFramesAreCached()` is printed so a line cannot be read for
// the other build's.
//
// ---- What is not -----------------------------------------------------------
//
// A loop that allocates and frees one size is the global allocator's best
// case: its thread cache is hot and nothing else allocates between the two
// calls. A statement's frames are made among its other allocations (59 a
// point `SELECT` at GD-S3), so the uncached figure here is a floor of what
// a frame costs a statement, and the difference between the columns likely
// a floor of what the cache saves - argued, not measured. The cached column has the same bias and less of
// it: its list is a thread's own and one load deep.
//
// ---- Reading the numbers ---------------------------------------------------
//
// Median of `--repeats` runs of `--iterations` each, ns an iteration, with
// the minimum and maximum beside it. A Release build, or the number is
// Debug's (`bench/README.md` rule 1). Each loop folds a result into a
// checksum that is printed, so the compiler cannot drop the work, and the
// coroutines are `noinline`, so the frame's allocation cannot be elided.
//
//   kds_coro_frame_price_bench [--iterations N] [--repeats R] [--cpu C]

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string_view>
#include <vector>

#include <sched.h>

#include "kds/base/status.hpp"
#include "kds/sched/coro.hpp"

namespace {

using kds::Status;
using kds::sched::Coro;

[[gnu::noinline]] Status PlainCall(std::uint64_t* sink) {
    ++*sink;
    return Status::OK();
}

[[gnu::noinline]] Coro Leaf(std::uint64_t* sink) {
    ++*sink;
    co_return Status::OK();
}

[[gnu::noinline]] Coro Parent(std::uint64_t* sink) {
    Status s = co_await Leaf(sink);
    co_return s;
}

constexpr std::size_t kPointSelectFrames[] = {376, 416, 1304, 1552};

struct Reading {
    double median = 0, min = 0, max = 0;
};

template <typename Body>
Reading Measure(std::uint64_t iterations, int repeats, Body body) {
    std::vector<double> ns;
    for (int r = 0; r < repeats; ++r) {
        const auto t0 = std::chrono::steady_clock::now();
        for (std::uint64_t i = 0; i < iterations; ++i) body();
        const auto t1 = std::chrono::steady_clock::now();
        ns.push_back(std::chrono::duration<double, std::nano>(t1 - t0).count() /
                     static_cast<double>(iterations));
    }
    std::sort(ns.begin(), ns.end());
    return {ns[ns.size() / 2], ns.front(), ns.back()};
}

void Print(const char* name, const Reading& r) {
    std::printf("%-10s %9.2f %9.2f %9.2f\n", name, r.median, r.min, r.max);
}

}  // namespace

int main(int argc, char** argv) {
    std::uint64_t iterations = 2'000'000;
    int repeats = 9;
    int cpu = -1;
    for (int i = 1; i < argc; i += 2) {
        const std::string_view flag = argv[i];
        char* end = nullptr;
        const long long value = i + 1 < argc ? std::strtoll(argv[i + 1], &end, 10) : -1;
        if (i + 1 == argc || end == argv[i + 1] || *end != '\0' || value < 0) {
            std::fprintf(stderr, "%s needs a non-negative integer\n", argv[i]);
            return 2;
        }
        if (flag == "--iterations") iterations = static_cast<std::uint64_t>(value);
        else if (flag == "--repeats") repeats = static_cast<int>(value);
        else if (flag == "--cpu") cpu = static_cast<int>(value);
        else {
            std::fprintf(stderr, "unknown flag %s\n", argv[i]);
            return 2;
        }
    }
    if (iterations == 0 || repeats <= 0) {
        std::fprintf(stderr, "--iterations and --repeats must be positive\n");
        return 2;
    }
    bool pinned = false;
    if (cpu >= 0) {
        cpu_set_t set;
        CPU_ZERO(&set);
        CPU_SET(cpu, &set);
        pinned = sched_setaffinity(0, sizeof(set), &set) == 0;
    }

    std::uint64_t sink = 0;
    std::uint64_t failed = 0;
    std::printf("cache %s  iterations %llu  repeats %d  cpu %d (%s)\n",
                kds::sched::CoroFramesAreCached() ? "on" : "off",
                static_cast<unsigned long long>(iterations), repeats, cpu,
                pinned ? "pinned" : "not pinned");
    std::printf("%-10s %9s %9s %9s   ns an iteration\n", "cell", "median", "min", "max");

    Print("call", Measure(iterations, repeats, [&] {
              if (!PlainCall(&sink).ok()) ++failed;
          }));
    Print("frame", Measure(iterations, repeats, [&] {
              Coro c = Leaf(&sink);
              c.Resume();
              if (!c.done() || !c.result().ok()) ++failed;
          }));
    Print("await", Measure(iterations, repeats, [&] {
              Coro c = Parent(&sink);
              // `CoroTask::Poll`'s walk: the first resume suspends the
              // parent on its child, the second runs the child, the third
              // takes its result.
              for (int polls = 0; !c.done() && polls < 4; ++polls) {
                  if (!c.TryResumeDeepest()) ++failed;
              }
              if (!c.done() || !c.result().ok()) ++failed;
          }));
    for (const std::size_t bytes : kPointSelectFrames) {
        char name[32];
        std::snprintf(name, sizeof(name), "block %zu", bytes);
        Print(name, Measure(iterations, repeats, [&] {
                  void* p = kds::sched::AllocateCoroFrame(bytes);
                  std::memcpy(p, &sink, sizeof(sink));  // the block is touched, as a frame's is
                  sink += reinterpret_cast<std::uintptr_t>(p) & 1;
                  kds::sched::FreeCoroFrame(p, bytes);
              }));
    }
    Print("point4", Measure(iterations, repeats, [&] {
              void* p[std::size(kPointSelectFrames)];
              for (std::size_t i = 0; i < std::size(kPointSelectFrames); ++i) {
                  p[i] = kds::sched::AllocateCoroFrame(kPointSelectFrames[i]);
                  std::memcpy(p[i], &sink, sizeof(sink));
              }
              for (std::size_t i = std::size(kPointSelectFrames); i-- > 0;) {
                  kds::sched::FreeCoroFrame(p[i], kPointSelectFrames[i]);
              }
              ++sink;
          }));

    const auto stats = kds::sched::CoroFrameCache::StatsOfThisThread();
    std::printf("checksum %llu  failed %llu\n", static_cast<unsigned long long>(sink),
                static_cast<unsigned long long>(failed));
    std::printf("this thread's cache: recycled %llu  global_allocs %llu  foreign_frees %llu  "
                "cached_bytes %llu\n",
                static_cast<unsigned long long>(stats.recycled),
                static_cast<unsigned long long>(stats.global_allocs),
                static_cast<unsigned long long>(stats.foreign_frees),
                static_cast<unsigned long long>(stats.cached_bytes));
    return failed == 0 ? 0 : 1;
}
