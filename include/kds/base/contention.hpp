#pragma once

#include <array>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <string_view>

#include "kds/base/current_core.hpp"

// **BA's census instrument** (`instructions/v3.0.0/workorder-ba-parallelism.md`
// BA-R0, BA-S2): where one core waited for another, how often, and for how
// long. `SHOW META`'s `contention` block prints it.
//
// **Waits are counted only on the contended branch.** A `Latch` tries first
// and reads the clock only when the try failed (`latch.hpp`), so an
// uncontended acquisition costs what it cost before. Most tallies sit on
// paths that already waited, refused or ran a carve or a checkpoint; BP-S1's
// census tallies (below) are the exception, counted once per call on paths
// that run uncontended, a few per row at most.
//
// **Per core, summed when read.** Each slot is one cache-line-aligned block
// written by its own core's thread, so the instrument adds no line two cores
// write. A thread that never declared a core (the WAL writer, a test's
// driver) writes slot 0 beside core 0, which is why the writes are relaxed
// read-modify-writes rather than plain stores. `Read` sums the counts and
// takes the maximum of the longest-run fields; it is a statistic, read
// without a fence against the writers, and two reads bracket a delta.
//
// **Process-wide, like the page latch's word and `CurrentCore`.** One engine
// runs per process in production. A test reads a delta across the cell it
// drives rather than an absolute value, since the suite runs many instances
// in one process.

namespace kds {

// One per `Latch` row of `rules.md` §3, plus the raw mutexes BA-R0 names.
// `kOther` is a latch no row describes.
enum class LatchKind : std::uint8_t {
    kOther,
    kFrameTable,          // DevicePageStore's structure latch
    kFreeMap,             // DevicePageStore's free-map latch
    kFreeMapFlush,        // DevicePageStore's free-map flush latch, held across device I/O
    kWindow,              // InstanceVisibility's window latch
    kLockPartition,       // a lock-table partition
    kLockWaitFor,         // the lock table's wait-for graph latch
    kWalStream,           // WalStream's stream latch
    kWalSyncGate,         // WalStream's sync gate (`sync_mutex_`)
    kAssertionDirectory,  // AssertionEnforcer's directory latch and chain latches
    kOptimizer,           // the Cabin controller's view board: the tick's
                          // publish tries it, a reader holds it for a
                          // pointer copy (DL-S3)
    kSuperblock,          // the superblock latch
    kCabinPartition,      // a CabinStore partition
    kHandoff,             // a connection-handoff inbox (D19's fallback)
    kStatsRing,           // a statistics store's part (`docs/rules/rules.md` §3a):
                          // a record tries it and never waits, so a wait
                          // counted here is a reader's or a collection task's
    kPlanTable,           // the captured plans', the administrator's plans',
                          // the plan advice's and the template table's
                          // (FQ-S2) latches: plan tables, not statistics
                          // (DL-Q18)
    kCount,
};

inline constexpr std::size_t kLatchKindCount = static_cast<std::size_t>(LatchKind::kCount);

// The `SHOW META` spelling of each kind, in enum order.
inline constexpr std::array<const char*, kLatchKindCount> kLatchKindNames = {
    "other",          "frame_table",   "free_map",      "free_map_flush", "window",
    "lock_partition", "lock_wait_for", "wal_stream",    "wal_sync_gate",  "assertion_dir",
    "optimizer",      "superblock",    "cabin_partition", "handoff",      "stats_ring",
    "plan_table",
};
static_assert(kLatchKindNames.back() != nullptr, "a LatchKind without a name");

// Counts BA-R0 asks for beside the latches.
enum class Tally : std::uint8_t {
    kPageLatchWaits,      // a page-latch acquisition that spun at least once
    kPageLatchSpinTurns,  // the turns those acquisitions spun
    kSyncsInline,         // a WAL device sync run inline on the owning core
    kSyncsWriter,         // a WAL device sync run by the writer thread
    kDrainPassesPending,  // a drain pass taken with a group commit staged
    kCeilingWaits,        // a statement that waited for the snapshot ceiling (BA-S1c)
    kCeilingWaitNs,       // the nanoseconds those waits took
    kCarves,              // a transaction-id carve
    kCheckpointRuns,      // a checkpoint run that was not gated away
    // The seven sites a stale descent is refused `TxnConflict` at.
    kRefusalBtreeDescend,
    kRefusalBtreeParent,
    kRefusalBtreeSecure,
    kRefusalBtreeLookup,
    kRefusalIndexDescend,
    kRefusalIndexParent,
    kRefusalIndexSecure,
    kStructuralReruns,    // a statement re-run after a structural refusal (BA-S14)
    // BP-S1's census (`workorder-bp-per-core-residue.md` §6.1).
    kCatalogMemoDrops,    // a catalog memo dropped whole: a statement head's
                          // revalidation, or the Cabin optimizer's tick
    kWordMovesRoot,       // a schema-word move for a root a level grew over
    kWordMovesCabin,      // ... for a Cabin's create or drop
    kWordMovesSchema,     // ... for any other catalog write
    kWordMovesResolve,    // ... for a catalog-writing transaction's
                          // resolution: two per DDL (the manager's, and the
                          // catalog's own invalidation)
    kInFlightAsks,        // an `InstanceVisibility::InFlight` question, from
                          // any caller (row checks, polls, catalog reads)
    kInFlightMisses,      // ... answered "no", having read every table
    kInFlightMissIdsRead, // the ids those misses scanned
    kCheckpointPagesWritten,  // pages a checkpoint step or the run task's
                              // publish wrote back (the cadence's path); a
                              // synchronous run counts the pages its step
                              // asked for and its publish's flush none
    kDataSyncs,           // data-file device syncs, every caller
    kFenceWalks,          // a `FenceCoversKey` walk (a fence was held); each
                          // latches every partition but on a conflict, so
                          // partitions read is the walks times the count
    // BQ-S1 (`workorder-bq-wal-segment-roll.md`): what the WAL segment roll
    // cost the cores it did not run on.
    kWalDrainLatchWaitNs,   // the WAL drain's waits on the stream latch
    kWalRollBlockedWaits,   // stream-latch waits that overlapped a roll's hold
    kWalRollBlockedWaitNs,  // the part of those waits the roll's hold covered
    // BM-S1 (`workorder-bm-scan-row-kernel.md` §5.1): a `LookupCommit` - a
    // read view's question the floor did not answer, or a horizon wait's
    // (`ResolvedForEveryReader`); under the window latch above one core
    // (BP-H2).
    kWindowLookups,
    // DE (`storage/miss_refusal.hpp`): a statement head discarded and run
    // again because a page it fetched would have had to be waited for.
    kMissReruns,
    // DK's D2 (`workorder-dk-descent-low-key.md` DK-Q11): a descent's move
    // right along the leaf chain in place of a restart from the root,
    // counted once per hop, on the failed-coverage path only.
    kDescentHops,
    // DO-Q1 (a) (`workorder-do-frame-table-long-holds.md`): a hold of the
    // frame table's structure latch that walks every resident frame - the
    // checkpoint's two dirty tables, `Flush`'s collection, the refusal
    // census and the census readers - counted, summed, and counted again
    // past each of three lengths. Armed stores only; two clock reads a walk.
    kFrameTableWalks,
    kFrameTableWalkNs,
    kFrameTableWalksOver100us,
    kFrameTableWalksOver1ms,
    kFrameTableWalksOver10ms,
    // EX-S4: of `kRefusalBtreeDescend`'s refusals, those whose named root
    // carried the grown-over mark - a stale root, not split churn.
    kRefusalBtreeDescendStaleRoot,
    // EN-S2 and CR-S1 (`txn.md` §5): a `READ COMMITTED` statement re-run
    // because its row's writer committed after its view, claiming the row
    // first. A re-run that waited for the ceiling is among `kCeilingWaits`,
    // which no tally separates.
    kClaimFirstReruns,
    // GC-S1 (`workorder-gc-commit-wait-outside-the-sync.md`, H1): a flush,
    // a roll's seal or a detach that found another thread's unlatched flush
    // in flight and spun until it ended, and the time it spun.
    kWalFlushWaitOuts,
    kWalFlushWaitOutNs,
    // TXN-AA-003-S1 (`workorder-txn-aa-003-reclaim-skips-the-window-latch.md`
    // H1, H1a): the undo purge's horizon source's passes - one a call that
    // ran `Reclaim`, one a call `reclaim_skip_ids` returned before the
    // window latch, and the passes that ended with the floor more than
    // `reclaim_skip_ids` ids below the candidate (pinned by a commit a live
    // snapshot cannot see; at 0, any pinned pass).
    kHorizonReclaims,
    kHorizonReclaimsSkipped,
    kHorizonReclaimsPinned,
    // SCHED-AA-001-S4 (`docs/spec/template.md` §4): the turns a `CALL` body
    // gave its core at a statement boundary for a parked commit the durable
    // mark covered. Counted only under `call_yields_to_durable_commit`.
    kCallCommitYields,
    kCount,
};

inline constexpr std::size_t kTallyCount = static_cast<std::size_t>(Tally::kCount);

inline constexpr std::array<const char*, kTallyCount> kTallyNames = {
    "page_latch_waits",       "page_latch_spin_turns",  "syncs_inline",
    "syncs_writer",           "drain_passes_pending",   "ceiling_waits",
    "ceiling_wait_us",        "carves",                 "checkpoint_runs",
    "refused_btree_descend",  "refused_btree_parent",   "refused_btree_secure",
    "refused_btree_lookup",   "refused_index_descend",  "refused_index_parent",
    "refused_index_secure",   "structural_reruns",      "catalog_memo_drops",
    "word_moves_root",        "word_moves_cabin",       "word_moves_schema",
    "word_moves_resolve",     "inflight_asks",          "inflight_misses",
    "inflight_miss_ids_read", "checkpoint_pages_written", "data_syncs",
    "fence_walks",            "wal_drain_latch_wait_us",
    "wal_roll_blocked_waits", "wal_roll_blocked_wait_us",
    "visibility_window_lookups", "miss_reruns",
    "descent_hops",           "frame_table_walks",      "frame_table_walk_us",
    "frame_table_walks_over_100us", "frame_table_walks_over_1ms",
    "frame_table_walks_over_10ms",
    "refused_btree_descend_stale_root", "claim_first_reruns",
    "wal_flush_wait_outs",    "wal_flush_wait_out_us",
    "horizon_reclaims",       "horizon_reclaims_skipped", "horizon_reclaims_pinned",
    "call_commit_yields",
};
static_assert(kTallyNames.back() != nullptr, "a Tally without a name");

// The tallies kept in nanoseconds, which `SHOW META` prints as
// microseconds: exactly those whose name ends `_us`, the rule the roll
// totals follow too (`wal/stream.hpp`).
constexpr bool IsNsTally(Tally t) noexcept {
    return std::string_view(kTallyNames[static_cast<std::size_t>(t)]).ends_with("_us");
}

// The longest single run of a periodic stall, in nanoseconds.
enum class Longest : std::uint8_t {
    kCarveNs,
    kCheckpointNs,
    kFrameTableWalkNs,  // the longest of `Tally::kFrameTableWalks`' holds
    kCount,
};

inline constexpr std::size_t kLongestCount = static_cast<std::size_t>(Longest::kCount);

inline constexpr std::array<const char*, kLongestCount> kLongestNames = {
    "carve_longest_us",
    "checkpoint_longest_us",
    "frame_table_walk_longest_us",
};
static_assert(kLongestNames.back() != nullptr, "a Longest without a name");

// Nanoseconds since `start`, as the instrument stores them.
inline std::uint64_t NsSince(std::chrono::steady_clock::time_point start) noexcept {
    return static_cast<std::uint64_t>(
        std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() -
                                                             start)
            .count());
}

namespace detail {
// One cache-line-aligned block per core (see the header comment).
struct alignas(64) ContentionSlot {
    std::array<std::atomic<std::uint64_t>, kLatchKindCount> waits{};
    std::array<std::atomic<std::uint64_t>, kLatchKindCount> wait_ns{};
    // TXN-AA-001-S1: of `waits`, those that fell to the mutex's park - all
    // of them unless the latch spins (`latch.hpp`, `latch_spin_us`).
    std::array<std::atomic<std::uint64_t>, kLatchKindCount> parks{};
    std::array<std::atomic<std::uint64_t>, kTallyCount> tallies{};
    std::array<std::atomic<std::uint64_t>, kLongestCount> longest_ns{};
#ifdef KDS_LATCH_HOLD_CENSUS
    // DO-Q1 (a)'s bench half: every acquisition of every latch kind, and
    // how long it was held, in a build configured with
    // `-DKDS_LATCH_HOLD_CENSUS=ON` only (`latch.hpp`).
    std::array<std::atomic<std::uint64_t>, kLatchKindCount> holds{};
    std::array<std::atomic<std::uint64_t>, kLatchKindCount> hold_ns{};
    std::array<std::atomic<std::uint64_t>, kLatchKindCount> hold_longest_ns{};
#endif
};
// `kMaxCores` (superblock.hpp): no instance has more cores than that.
inline constexpr std::uint32_t kContentionSlots = 64;
inline std::array<ContentionSlot, kContentionSlots> g_contention{};
}  // namespace detail

class Contention {
public:
    struct Snapshot {
        std::array<std::uint64_t, kLatchKindCount> waits{};
        std::array<std::uint64_t, kLatchKindCount> wait_ns{};
        std::array<std::uint64_t, kLatchKindCount> parks{};
        std::array<std::uint64_t, kTallyCount> tallies{};
        std::array<std::uint64_t, kLongestCount> longest_ns{};
#ifdef KDS_LATCH_HOLD_CENSUS
        std::array<std::uint64_t, kLatchKindCount> holds{};
        std::array<std::uint64_t, kLatchKindCount> hold_ns{};
        std::array<std::uint64_t, kLatchKindCount> hold_longest_ns{};
#endif

        std::uint64_t waits_of(LatchKind k) const noexcept {
            return waits[static_cast<std::size_t>(k)];
        }
        std::uint64_t wait_ns_of(LatchKind k) const noexcept {
            return wait_ns[static_cast<std::size_t>(k)];
        }
        std::uint64_t parks_of(LatchKind k) const noexcept {
            return parks[static_cast<std::size_t>(k)];
        }
        std::uint64_t of(Tally t) const noexcept { return tallies[static_cast<std::size_t>(t)]; }
        std::uint64_t of(Longest l) const noexcept {
            return longest_ns[static_cast<std::size_t>(l)];
        }
    };

    // A contended acquisition of a `kind` latch that waited `ns`.
    static void LatchWait(LatchKind kind, std::uint64_t ns) noexcept {
        Slot& s = Mine();
        const auto i = static_cast<std::size_t>(kind);
        s.waits[i].fetch_add(1, std::memory_order_relaxed);
        s.wait_ns[i].fetch_add(ns, std::memory_order_relaxed);
    }

    // A contended acquisition of a `kind` latch that parked on the mutex.
    static void LatchPark(LatchKind kind) noexcept {
        Mine().parks[static_cast<std::size_t>(kind)].fetch_add(1, std::memory_order_relaxed);
    }

    static void Add(Tally t, std::uint64_t n = 1) noexcept {
        Mine().tallies[static_cast<std::size_t>(t)].fetch_add(n, std::memory_order_relaxed);
    }

    // This thread's own slot's running wait, for a caller that brackets its
    // own work with two reads (the WAL drain, BQ-S1). A slot is written only
    // by its core's thread, or by threads that declared none (slot 0).
    static std::uint64_t MineWaitNs(LatchKind kind) noexcept {
        return Mine().wait_ns[static_cast<std::size_t>(kind)].load(std::memory_order_relaxed);
    }

    static void Max(Longest l, std::uint64_t ns) noexcept {
        RaiseTo(Mine().longest_ns[static_cast<std::size_t>(l)], ns);
    }

#ifdef KDS_LATCH_HOLD_CENSUS
    // One hold of a `kind` latch, `ns` long (the census build's `Latch`).
    static void LatchHold(LatchKind kind, std::uint64_t ns) noexcept {
        Slot& s = Mine();
        const auto i = static_cast<std::size_t>(kind);
        s.holds[i].fetch_add(1, std::memory_order_relaxed);
        s.hold_ns[i].fetch_add(ns, std::memory_order_relaxed);
        RaiseTo(s.hold_longest_ns[i], ns);
    }
#endif

    // One whole-table walk of the frame table that held its latch `ns`
    // (DO-Q1 (a)).
    static void FrameTableWalk(std::uint64_t ns) noexcept {
        Add(Tally::kFrameTableWalks);
        Add(Tally::kFrameTableWalkNs, ns);
        if (ns > 100'000) Add(Tally::kFrameTableWalksOver100us);
        if (ns > 1'000'000) Add(Tally::kFrameTableWalksOver1ms);
        if (ns > 10'000'000) Add(Tally::kFrameTableWalksOver10ms);
        Max(Longest::kFrameTableWalkNs, ns);
    }

    static Snapshot Read() noexcept {
        Snapshot out;
        for (const Slot& s : detail::g_contention) {
            for (std::size_t i = 0; i < kLatchKindCount; ++i) {
                out.waits[i] += s.waits[i].load(std::memory_order_relaxed);
                out.wait_ns[i] += s.wait_ns[i].load(std::memory_order_relaxed);
                out.parks[i] += s.parks[i].load(std::memory_order_relaxed);
            }
            for (std::size_t i = 0; i < kTallyCount; ++i) {
                out.tallies[i] += s.tallies[i].load(std::memory_order_relaxed);
            }
            for (std::size_t i = 0; i < kLongestCount; ++i) {
                const std::uint64_t v = s.longest_ns[i].load(std::memory_order_relaxed);
                if (v > out.longest_ns[i]) out.longest_ns[i] = v;
            }
#ifdef KDS_LATCH_HOLD_CENSUS
            for (std::size_t i = 0; i < kLatchKindCount; ++i) {
                out.holds[i] += s.holds[i].load(std::memory_order_relaxed);
                out.hold_ns[i] += s.hold_ns[i].load(std::memory_order_relaxed);
                const std::uint64_t v = s.hold_longest_ns[i].load(std::memory_order_relaxed);
                if (v > out.hold_longest_ns[i]) out.hold_longest_ns[i] = v;
            }
#endif
        }
        return out;
    }

private:
    using Slot = detail::ContentionSlot;
    static void RaiseTo(std::atomic<std::uint64_t>& cell, std::uint64_t ns) noexcept {
        std::uint64_t seen = cell.load(std::memory_order_relaxed);
        while (seen < ns && !cell.compare_exchange_weak(seen, ns, std::memory_order_relaxed)) {
        }
    }
    static Slot& Mine() noexcept {
        return detail::g_contention[CurrentCore() % detail::kContentionSlots];
    }
};

// One run of a periodic stall: counted under `count`, and its length kept
// if it is the longest yet under `longest`.
class StallTimer {
public:
    StallTimer(Tally count, Longest longest) noexcept
        : count_(count), longest_(longest), start_(std::chrono::steady_clock::now()) {}
    ~StallTimer() {
        Contention::Add(count_);
        Contention::Max(longest_, NsSince(start_));
    }
    StallTimer(const StallTimer&) = delete;
    StallTimer& operator=(const StallTimer&) = delete;

private:
    Tally count_;
    Longest longest_;
    std::chrono::steady_clock::time_point start_;
};

}  // namespace kds
