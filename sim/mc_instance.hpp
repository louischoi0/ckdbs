#pragma once

// sim/mc_instance.hpp - one simulated **multi-core** instance (EC,
// `instructions/v3.6.0/workorder-ec-multi-core-crash-harness.md`).
//
// `SimInstance` (`sim/instance.hpp`) is one dispatcher and one session; this
// is N `CoreRuntime`s over one store, one WAL stream, one lock table, one
// visibility state, one assertion registry, one wake registry and one
// checkpoint gate - the arrangement `Expeditor` wires above one core and
// `tests/two_core_rig.hpp` wires for two - on the sim's crashable in-memory
// devices, and **on one thread**:
//
//   - no core has a thread: a driver calls `TurnCore(i)`, one scheduler
//     iteration of core i (`CoreRuntime::Turn`, EC-S0), with every reactor's
//     idle block at 0 so a turn never waits;
//   - the WAL writer has no thread (`WalWriter::Threading::kManual`): a
//     driver calls `StepWriter()`, one pass of it, as one more actor;
//   - no data-sync thread and no page reader are started: a data-file sync
//     runs where it is asked, as it does in `SimInstance`;
//   - every clock the engine was handed is `clock()`, a `ManualClock` the
//     driver advances.
//
// So what runs between two calls of a driver is one core alone, which is the
// engine's own rule for a reactor, and the order of the calls is the whole
// schedule (EC-R1). An interleaving inside one turn - two threads in one
// latch's critical section - is not something this can produce (EC-R6).
//
// **Core 0 is a `CoreRuntime` here and an `Expeditor` in a server**, as on
// the two-core rig. What that leaves out is core 0's tick: the heap slot release, the unasked index purge, the plan
// capture writer, the transaction-id lead, and - unless `McOptions::reclaim` asks for them - the
// btree retire, the unlinked leaves' free and the dropped-relation reclaim with its mount-time
// collection, which a driver then steps by `ReclaimTick()`. What it keeps is the mount -
// recovery, the advisory discard, the assertion registry's resume, each
// core's completion checkpoint - in `Expeditor::Open`'s order, and every
// core's cadence checkpoint under the instance's gate.
//
// The devices outlive the engine, as `SimInstance`'s do: `Crash*()` cuts
// them and tears the stack down, `Mount(cores)` brings a new stack up over
// what survived, at any core count - nothing on disk names a core.

#include <atomic>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <vector>

#include "kds/base/current_core.hpp"
#include "kds/base/latch.hpp"
#include "kds/base/status.hpp"
#include "kds/bootstrap/bootstrap.hpp"
#include "kds/exec/assertion_check.hpp"
#include "kds/exec/tombstone_retire.hpp"
#include "kds/sched/clock.hpp"
#include "kds/sched/unit_stamps.hpp"
#include "kds/sched/waker_table.hpp"
#include "kds/server/core_runtime.hpp"
#include "kds/server/mount_recovery.hpp"
#include "kds/server/page_reclaim.hpp"
#include "kds/server/statement_epoch.hpp"
#include "kds/server/superblock_checkpoint_anchor.hpp"
#include "kds/stats/cabin_store.hpp"
#include "kds/storage/device_page_store.hpp"
#include "kds/storage/memory_page_device.hpp"
#include "kds/storage/varheap_reuse.hpp"
#include "kds/txn/instance_visibility.hpp"
#include "kds/txn/lock_table.hpp"
#include "kds/txn/undo_log.hpp"
#include "kds/wal/checkpointer.hpp"
#include "kds/wal/manager.hpp"
#include "kds/wal/memory_log_device.hpp"

namespace kds::sim {

struct McOptions {
    std::uint32_t cores = 2;
    std::uint64_t wal_segment_bytes = wal::kMinSegmentSize;
    std::size_t buffer_pool_frames = 1024;
    // Every core's cadences, on the virtual clock. A checkpoint interval of
    // 0 runs no cadence checkpoint; above one core the gate is rotated by
    // it, as `Expeditor::Start` rotates it.
    sched::MonoTimeNs checkpoint_interval_ns = 0;
    sched::MonoTimeNs wal_drain_interval_ns = 1'000'000;
    // **The idle test** (WAL-AG-001): a cadence period is not taken while
    // the asking core's log since its last cadence run is at or under this
    // percent of the harness's base; 0 takes every period. The harness
    // states no `max_wal_size_mb`: its base is its log device's 512 KiB
    // segment, standing where the server's checkpoint threshold bytes do
    // (`Expeditor::Config::CheckpointWalBytes`), and it asks for no run by
    // volume.
    std::uint32_t checkpoint_skip_log_percent = 0;
    // **The log's body pool** (WAL-AB-001; `MemoryLogDevice::BeginRun`): a
    // retired segment's bytes lie under a later segment, as the server's
    // device leaves them in a build that pools. The mount's own policy: on
    // only at two cores and above, whatever this says.
    bool pool_bodies = false;
    // **Core 0's page frees** (WAL-AI-001, census 8.4): the btree retire, the
    // unlinked leaves' free and the dropped-relation reclaim, wired as
    // `Expeditor` wires them and stepped by `ReclaimTick()`. Both frees are
    // gated on the durable redo start, so they are where one that passed a
    // record recovery still needs reaches a reused page.
    bool reclaim = false;
    // The heap slot release stepped at one `ReclaimTick` in this many, so a
    // job lies across the sessions' statements.
    std::uint32_t heap_release_every = 1;

    // **The deleted heap keys that make a run** (`HeapSpace::SetDeadRun`):
    // the tick's purge ahead of the slot release, one key at a time by
    // default; at `HeapSpace::kDeadRun` a seed's deletes mostly make none.
    std::size_t heap_dead_run = 1;
};

// The instance's checkpoint anchor with its runs counted: every run of any
// core that lands ends in one successful `Publish`, or in the `Commit` after
// its `Encode`, on the core that ran it - so a driver knows how many runs completed and whose each was.
// (The fold's own LSN says less: it is held at the mount's anchor until every
// core has published once, `superblock_checkpoint_anchor.cpp`'s warm-up.)
class RunCountingAnchor final : public wal::CheckpointAnchor {
public:
    explicit RunCountingAnchor(wal::CheckpointAnchor& inner) : inner_(inner) {}
    Status Publish(const wal::CheckpointAnchorRecord& anchor) override {
        const Status s = inner_.Publish(anchor);
        if (s.ok()) run_cores_.push_back(CurrentCore());
        return s;
    }
    StatusOr<PageId> Encode(const wal::CheckpointAnchorRecord& anchor) override {
        if (anchor.cores_bounded) {
            ++bounded_;
            bool past = begins_.size() > 1;
            for (const auto& [core, begin] : begins_) {
                past = past && (core == anchor.core_id || anchor.redo_start_lsn > begin);
            }
            if (past) ++past_every_begin_;
        }
        begins_[anchor.core_id] = anchor.checkpoint_lsn;
        return inner_.Encode(anchor);
    }
    std::atomic<wal::Lsn>* TxnFloorSlot(std::uint32_t core) noexcept override {
        return inner_.TxnFloorSlot(core);
    }
    wal::Lsn CoresBound(std::uint32_t publishing_core) const override {
        return inner_.CoresBound(publishing_core);
    }
    wal::Lsn NewestTxnFloor() const noexcept override { return inner_.NewestTxnFloor(); }
    // Counted here, not at `Encode`: between the two a cadence run still
    // writes page 0 and syncs it, parking at each, and a run that fails
    // there never commits.
    wal::RecycleOutcome Commit() override {
        const wal::RecycleOutcome outcome = inner_.Commit();
        run_cores_.push_back(CurrentCore());
        return outcome;
    }
    const std::vector<std::uint32_t>& run_cores() const noexcept { return run_cores_; }
    std::uint64_t bounded() const noexcept { return bounded_; }
    // Bounded landings above every other core's latest begin record: each
    // other core's word had passed it.
    std::uint64_t past_every_begin() const noexcept { return past_every_begin_; }

private:
    wal::CheckpointAnchor& inner_;
    std::uint64_t bounded_ = 0;
    std::uint64_t past_every_begin_ = 0;
    std::map<std::uint32_t, wal::Lsn> begins_;
    std::vector<std::uint32_t> run_cores_;
};

class McInstance {
public:
    static StatusOr<std::unique_ptr<McInstance>> Create(McOptions options);
    ~McInstance();

    McInstance(const McInstance&) = delete;
    McInstance& operator=(const McInstance&) = delete;

    // ---- The schedule's two kinds of actor --------------------------------
    // One scheduler iteration of core `id`; the thread is the caller's core
    // again afterwards.
    bool TurnCore(std::uint32_t id) { return cores_[id]->Turn(); }
    // One pass of the WAL writer; false when nothing was asked of it.
    bool StepWriter() { return wal_->writer()->StepManual(); }
    // Core 0's tick over `McOptions::reclaim`'s three drivers and the heap
    // slot release, one bounded step of each; nothing without the option.
    Status ReclaimTick();
    // No statement is in flight on `core`. **The driver's to say**: a
    // session here is one task for a whole phase, where a server's unit is a
    // statement, so the reactor's own word would hold every leaf's free back
    // to the phase's end. A statement begun later holds no page from before.
    void NoteQuiet(std::uint32_t core);
    // Over every incarnation of this instance: leaves `ReclaimTick` freed,
    // and dropped relations it reclaimed whole.
    std::uint64_t LeavesFreed() const noexcept { return leaves_freed_; }
    std::uint64_t OwedReleased() const noexcept { return owed_released_; }
    std::uint64_t VarHeapSetBack() const noexcept { return varheap_set_back_; }
    std::uint64_t VarHeapFilled() const noexcept {
        return varheap_filled_ + (varheap_reuse_ ? varheap_reuse_->counters().slots_filled : 0);
    }
    std::uint64_t VarHeapHanded() const noexcept {
        return varheap_handed_ + (varheap_reuse_ ? varheap_reuse_->counters().slots_handed : 0);
    }
    std::uint64_t RelationsReclaimed() const noexcept { return relations_reclaimed_; }
    std::uint64_t HeadEntriesPurged() const noexcept { return head_entries_purged_; }

    // ---- Crash and mount --------------------------------------------------
    // Both devices revert to their last-synced image; the stack is torn down.
    void Crash();
    // The same, with the log cut inside its unsynced run, keeping `keep_log_bytes` of it
    // (`MemoryLogDevice::Crash(keep)`), and - `persist_pages` - the page
    // device keeping a seed-chosen subset of its unsynced writes, else none
    // of them. With `tear`, about half of the kept pages of a logged class
    // land torn (`MemoryPageDevice::CrashPersisting`); answers how many.
    std::size_t CrashCut(std::uint64_t keep_log_bytes, bool persist_pages, std::uint64_t page_seed,
                         bool tear = false);
    std::uint64_t UnsyncedLogBytes() const noexcept { return log_device_->UnsyncedBytes(); }
    // The bodies the log device's pool handed to creations, over every run
    // of this instance: a pooled pass in which it is 0 exercised nothing.
    std::uint64_t BodiesTaken() const noexcept { return log_device_->body_pool().taken; }
    // Cadence landings the cores' terms bounded (WAL-AI-001), over every
    // incarnation of this instance so far.
    std::uint64_t BoundedLandings() const noexcept {
        return bounded_before_ + (counted_ ? counted_->bounded() : 0);
    }
    // `RunCountingAnchor::past_every_begin`, likewise.
    std::uint64_t LandingsPastEveryBegin() const noexcept {
        return past_every_begin_before_ + (counted_ ? counted_->past_every_begin() : 0);
    }
    // Cadence periods the gate's idle test did not take (WAL-AG-001).
    std::uint64_t IdleSkipped() const noexcept { return gate_ ? gate_->idle_skipped() : 0; }
    // A new stack over what the devices hold, at `cores`. Legal only after a
    // crash.
    Status Mount(std::uint32_t cores);
    bool running() const noexcept { return !cores_.empty(); }
    std::uint32_t cores() const noexcept { return static_cast<std::uint32_t>(cores_.size()); }
    server::CoreRuntime& core(std::uint32_t id) noexcept { return *cores_[id]; }
    sched::ManualClock& clock() noexcept { return clock_; }
    txn::LockTable& locks() noexcept { return *locks_; }
    wal::WalManager& wal() noexcept { return *wal_; }
    storage::DevicePageStore& store() noexcept { return *store_; }
    // What the last mount's recovery did; zeroed on fresh devices.
    const server::MountRecovery& recovery() const noexcept { return recovery_; }
    // The core of every checkpoint run completed since the stack came up, in
    // order - the mount's completion checkpoints first, one a core.
    const std::vector<std::uint32_t>& run_cores() const noexcept { return counted_->run_cores(); }

private:
    McInstance() = default;
    Status Boot(std::uint32_t cores);
    void TearDown();
    void TearDownWithoutPower();
    // The carve's persist, as `Expeditor::PersistTrxIdCeiling` and the
    // two-core rig make it: the encode under the superblock latch, page 0
    // alone persisted outside it.
    Status PersistSuperBlock();

    McOptions options_{};
    sched::ManualClock clock_;

    // Device layer - survives crash and mount.
    std::unique_ptr<storage::MemoryPageDevice> page_device_;
    std::unique_ptr<wal::MemoryLogDevice> log_device_;

    // The instance's shared structures - rebuilt per mount, in
    // `Expeditor::Open`'s order.
    std::unique_ptr<wal::WalManager> wal_;
    std::unique_ptr<storage::DevicePageStore> store_;
    std::optional<bootstrap::BootstrapResult> boot_;
    std::optional<txn::UndoLog> undo_;  // the mount's recovery writes through it
    server::MountRecovery recovery_;
    std::optional<txn::InstanceVisibility> visibility_;
    std::optional<exec::AssertionEnforcer> assertions_;
    std::optional<server::SuperBlockCheckpointAnchor> anchor_;
    std::optional<RunCountingAnchor> counted_;
    std::uint64_t bounded_before_ = 0;  // of incarnations torn down
    std::uint64_t past_every_begin_before_ = 0;
    std::optional<wal::CheckpointGate> gate_;
    std::optional<sched::WakerTable> wakers_;
    std::unique_ptr<txn::LockTable> locks_;
    std::optional<stats::CabinStore> cabins_;
    std::optional<stats::IndexStats> index_stats_;
    std::optional<stats::AccessStats> access_stats_;
    std::optional<catalog::InstanceWords> words_;
    std::uint64_t reclaim_ticks_ = 0;  // `McOptions::heap_release_every`'s count
    std::optional<exec::HeapSpace> heap_space_;  // every core's, as a server's is
    Latch superblock_latch_{LatchKind::kSuperblock};
    // `McOptions::reclaim`'s, engaged with it.
    std::optional<sched::UnitStamps> unit_stamps_;
    std::optional<txn::OwedValues> owed_values_;
    std::optional<varheap::PageReuse> varheap_reuse_;
    std::uint64_t owed_released_ = 0;
    std::uint64_t owed_asks_ = 0;
    std::uint64_t varheap_set_back_ = 0;
    std::uint64_t varheap_handed_ = 0;  // as the next
    std::uint64_t varheap_filled_ = 0;  // of the boots before this one
    std::optional<server::StatementEpochs> epochs_;
    std::optional<exec::RetireQueue> retire_queue_;
    server::ReclaimCounters reclaim_counters_;
    std::optional<server::PageReclaimer> reclaimer_;
    std::vector<std::uint64_t> quiet_stamps_;  // `NoteQuiet`'s, one a core
    std::uint64_t leaves_freed_ = 0;
    std::uint64_t relations_reclaimed_ = 0;
    std::uint64_t head_entries_purged_ = 0;
    // Last, so they die first: every runtime borrows everything above.
    std::vector<std::unique_ptr<server::CoreRuntime>> cores_;
};

}  // namespace kds::sim
