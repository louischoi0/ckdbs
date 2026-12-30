#pragma once

#include <cstdint>

#include "kds/sched/core_load.hpp"
#include "kds/sched/disk_queue.hpp"
#include "kds/sched/scheduler.hpp"
#include "kds/storage/page_store.hpp"
#include "kds/wal/manager.hpp"

// **Whether the instance is quiet enough for one step of a gather**
// (PLAN-AE-002-S1, R3; the signals are the census's §1). A column gather runs
// behind the workload: before each step its core looks, and where anything is
// in the way no step runs. **Every word read here is one the engine keeps for
// another reader** (R2) - no statement counts anything for a gather - and each
// is a plain word of this reactor's or a relaxed load; no latch is taken.
//
// The other cores are asked as well as this one: a loop of gathers on one
// core was felt on another (CY-Q31).
//
// Reactor-local: one object a dispatcher, looked with on its own thread.

namespace kds::server {

class GatherLook {
public:
    // Fixed before S1's first cell was read. `[provisional]`
    //
    // The share of a core its statements may have had over a window with a
    // step still run beside them.
    static constexpr std::uint32_t kBusySharePpm = 100'000;
    // This core's own window: `CoreLoad`'s, so one rule reads every core.
    static constexpr std::uint64_t kWindowNs = sched::CoreLoad::kWindowNs;

    // What a look found, the first of these that holds.
    enum class Found : std::uint8_t {
        kQuiet = 0,
        kStatements,  // one in progress on some core, a parked one included
        kShare,       // statements had more than the share; or no window yet
        kStale,       // another core has published no window: it is in a hold
        kReads,       // a page read off some reactor is in flight
        kLog,         // the log holds bytes no sync has covered
        kCheckpoint,  // a checkpoint run is in flight
        kPool,        // the pool swept inline or refused a frame since the last look
    };
    static constexpr std::size_t kReasons = 7;
    static const char* Name(Found found) noexcept;

    // `disk` and `wal` may be null: nothing is then in flight there.
    Found Look(const sched::Scheduler& scheduler, const sched::DiskQueue* disk,
               const wal::WalManager* wal, const storage::PageStore& store);

    // What the pool counted, taken as seen: after a step, whose own fault may
    // have been what swept, so that a gather does not give way to itself.
    void SeePool(const storage::PageStore& store) noexcept { pool_ = store.pressure_events(); }

private:
    std::uint64_t window_start_ns_ = 0;
    std::uint64_t window_mark_ns_ = 0;
    std::uint32_t share_ppm_ = 1'000'000;  // no window yet reads as busy
    std::uint64_t pool_ = 0;
};

// **The core one gather runs on, chosen as it starts** (Q6): a batch core
// other than 0, else the core other than 0 whose statements had the least of
// the last window, the highest-numbered on a tie; core 0 where it is the only
// one. No task moves between cores (`sched.md` §3).
std::uint32_t ChooseGatherCore(std::uint32_t cores, std::uint64_t now_ns) noexcept;

}  // namespace kds::server
