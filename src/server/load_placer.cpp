#include "kds/server/load_placer.hpp"

#include <array>

#include "kds/sched/scheduler.hpp"
#include "kds/server/session.hpp"

namespace kds::server {

// **The staleness test's premise, held by the build** (FB-S3, KG-103): an
// idle reactor publishes once its blocks add up to a window, so a word
// older than `kStaleNs` means a hold only while one idle block stays under
// three windows. The server runs the scheduler's default block - no key
// sets it - so the default is what must stay under that.
static_assert(static_cast<std::uint64_t>(sched::SchedulerConfig{}.max_idle_block_ms) *
                      1'000'000ULL <
                  LoadPlacer::kStaleNs - sched::CoreLoad::kWindowNs,
              "an idle block of three windows or more makes an idle core read as held");

std::uint32_t LoadPlacer::Decide(std::span<const CoreView> cores, std::uint32_t core,
                                 std::uint64_t now_ns, std::uint64_t moved_at_ns,
                                 bool left_this_window, Side side) noexcept {
    if (core >= cores.size()) return core;
    const auto n = static_cast<std::uint32_t>(cores.size());
    const auto inside = [&](std::uint32_t k) {
        return OnSide(k, n, side);
    };
    // Compared as sums, not differences: another core's word may be newer
    // than this core's, and a move time later than this window's end.
    const auto fresh = [&](std::uint32_t k) { return cores[k].window_end_ns + kStaleNs >= now_ns; };
    if (!inside(core)) {
        // The partition's move: the side's least-busy fresh core, or its
        // least-busy one when every word on it is stale - a session is never
        // left outside its side for want of a fresh word. Every session of a
        // core that changed sides leaves it within one window, on the same
        // busy words, so of the cores a margin does not tell apart it is the
        // one holding the fewest connections, which counts those that left
        // before it.
        std::uint32_t best = core;
        for (std::uint32_t k = 0; k < n; ++k) {
            if (!inside(k)) continue;
            if (best == core || (fresh(k) && !fresh(best)) ||
                (fresh(k) == fresh(best) && cores[k].busy_ppm < cores[best].busy_ppm)) {
                best = k;
            }
        }
        if (best == core) return core;
        const bool is_fresh = fresh(best);
        const std::uint64_t near = std::uint64_t{cores[best].busy_ppm} + kMarginPpm;
        for (std::uint32_t k = 0; k < n; ++k) {
            if (inside(k) && fresh(k) == is_fresh && cores[k].busy_ppm <= near &&
                cores[k].sessions < cores[best].sessions) {
                best = k;
            }
        }
        return best;
    }
    if (left_this_window || now_ns < moved_at_ns + kDwellNs) return core;
    std::uint32_t least = core;
    for (std::uint32_t k = 0; k < n; ++k) {
        if (k == core || !inside(k) || !fresh(k)) continue;
        if (cores[k].busy_ppm < cores[least].busy_ppm) least = k;
    }
    const CoreView& here = cores[core];
    const std::uint32_t gap = here.busy_ppm - cores[least].busy_ppm;
    const std::uint32_t share =
        here.busy_ppm / (here.active_sessions > 0 ? here.active_sessions : 1);
    if (gap > kMarginPpm && share < gap) return least;
    // Between saturated cores the busy words are equal whatever each carries,
    // so there the active sessions are compared: one leaves for a core with
    // at least two fewer. Only from the core that ran the most, or every
    // crowded core would send one to the same place in one window and the
    // crowd would move there.
    if (here.busy_ppm < kSaturatedPpm) return core;
    std::uint32_t fewest = core;
    for (std::uint32_t k = 0; k < n; ++k) {
        if (k == core || !inside(k) || !fresh(k)) continue;
        if (cores[k].active_sessions > here.active_sessions ||
            (cores[k].active_sessions == here.active_sessions && k < core)) {
            return core;
        }
        if (cores[k].active_sessions < cores[fewest].active_sessions) fewest = k;
    }
    return here.active_sessions >= cores[fewest].active_sessions + 2 ? fewest : core;
}

std::uint32_t LoadPlacer::Place(std::uint32_t core, Session& session) {
    const std::uint32_t n = sched::CoreLoad::Cores();
    std::array<CoreView, sched::CoreLoad::kSlots> view{};
    for (std::uint32_t k = 0; k < n; ++k) {
        const sched::CoreLoad::Slot& s = sched::CoreLoad::Of(k);
        view[k] = {s.busy_ppm.load(std::memory_order_relaxed),
                   s.active_sessions.load(std::memory_order_relaxed),
                   s.window_end_ns.load(std::memory_order_relaxed),
                   s.sessions.load(std::memory_order_relaxed)};
    }
    const Side side = sched::CoreLoad::BatchSessions().load(std::memory_order_relaxed) == 0
                          ? Side::kAny
                          : IsBatchPriority(session.priority()) ? Side::kBatch
                                                                : Side::kInteractive;
    // This core's words are its own, written on this reactor
    // (`core_load.hpp`): its latest window end is the clock the dwell and
    // the staleness are read on, and the per-window guard's mark.
    sched::CoreLoad::Slot& mine = sched::CoreLoad::Of(core);
    const std::uint64_t now = view[core].window_end_ns;
    const std::uint32_t there =
        Decide(std::span<const CoreView>(view.data(), n), core, now, session.moved_at_ns(),
               mine.moved_out_in.load(std::memory_order_relaxed) == now, side);
    if (there != core) {
        if (!OnSide(core, n, side)) {
            sched::CoreLoad::Bump(mine.partition_moves_out);
        }
        mine.moved_out_in.store(now, std::memory_order_relaxed);
        session.set_moved_at_ns(now);
    }
    return there;
}

}  // namespace kds::server
