#include "kds/server/gather_look.hpp"

#include <algorithm>

#include "kds/sched/checkpoint_census.hpp"
#include "kds/sched/core_load.hpp"
#include "kds/server/load_placer.hpp"

namespace kds::server {
namespace {

// A core that has published no window for the placer's bound is in a hold.
bool Stale(const sched::CoreLoad::Slot& slot, std::uint64_t now_ns) noexcept {
    const std::uint64_t ended = slot.window_end_ns.load(std::memory_order_relaxed);
    return now_ns > ended && now_ns - ended > LoadPlacer::kStaleNs;
}

}  // namespace

const char* GatherLook::Name(Found found) noexcept {
    switch (found) {
        case Found::kQuiet: return "quiet";
        case Found::kStatements: return "statements";
        case Found::kShare: return "share";
        case Found::kStale: return "stale";
        case Found::kReads: return "reads";
        case Found::kLog: return "log";
        case Found::kCheckpoint: return "checkpoint";
        case Found::kPool: return "pool";
    }
    return "unknown";
}

GatherLook::Found GatherLook::Look(const sched::Scheduler& scheduler,
                                   const sched::DiskQueue* disk, const wal::WalManager* wal,
                                   const storage::PageStore& store) {
    const std::uint64_t now = scheduler.clock().Now();
    // This core's share, by its own words: the only ones at `cores = 1`. The
    // window rolls whatever else is found.
    const std::uint64_t polled =
        scheduler.polled_ns_total(sched::SchedulingGroup::kForeground);
    if (window_start_ns_ == 0 || now < window_start_ns_) {
        window_start_ns_ = now;
        window_mark_ns_ = polled;
    } else if (now - window_start_ns_ >= kWindowNs) {
        const std::uint64_t span = now - window_start_ns_;
        share_ppm_ = static_cast<std::uint32_t>(
            std::min(polled - window_mark_ns_, span) * 1'000'000 / span);
        window_start_ns_ = now;
        window_mark_ns_ = polled;
    }
    if (scheduler.queued(sched::SchedulingGroup::kForeground) != 0) return Found::kStatements;
    const std::uint32_t cores = sched::CoreLoad::Cores();
    const std::uint32_t own = scheduler.core_id();
    bool shared = share_ppm_ > kBusySharePpm;
    bool stale = false;
    for (std::uint32_t k = 0; k < cores; ++k) {
        if (k == own) continue;
        const sched::CoreLoad::Slot& slot = sched::CoreLoad::Of(k);
        if (slot.queued_foreground.load(std::memory_order_relaxed) != 0) {
            return Found::kStatements;
        }
        shared |= slot.foreground_ppm.load(std::memory_order_relaxed) > kBusySharePpm;
        stale |= Stale(slot, now);
    }
    if (shared) return Found::kShare;
    if (stale) return Found::kStale;
    if (disk != nullptr && disk->submitted() > disk->completed()) return Found::kReads;
    // The manager's mark and not the stream's, which a sync of the writer
    // thread's does not move.
    if (wal != nullptr && wal->appended_lsn() > wal->durable_lsn()) return Found::kLog;
    for (std::uint32_t k = 0; k < std::max<std::uint32_t>(cores, 1); ++k) {
        if (CheckpointCensus::Of(k).run_edges.load(std::memory_order_relaxed) % 2 != 0) {
            return Found::kCheckpoint;
        }
    }
    // Taken as seen only here, so an event another reason hid is still owed.
    const std::uint64_t pool = store.pressure_events();
    if (pool == pool_) return Found::kQuiet;
    pool_ = pool;
    return Found::kPool;
}

std::uint32_t ChooseGatherCore(std::uint32_t cores, std::uint64_t now_ns) noexcept {
    if (cores <= 1) return 0;
    const bool batch = LoadPlacer::IsBatchCore(cores - 1, cores);
    std::uint32_t best = cores - 1;
    std::uint64_t least = ~std::uint64_t{0};
    for (std::uint32_t k = cores - 1; k >= 1; --k) {
        if (batch && !LoadPlacer::IsBatchCore(k, cores)) continue;
        const sched::CoreLoad::Slot& slot = sched::CoreLoad::Of(k);
        const std::uint64_t share =
            Stale(slot, now_ns) ? 1'000'000 : slot.foreground_ppm.load(std::memory_order_relaxed);
        if (share < least) {
            least = share;
            best = k;
        }
    }
    return best;
}

}  // namespace kds::server
