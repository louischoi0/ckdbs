#pragma once

// sim/mc_instance.hpp - one simulated **multi-core** instance (EC,
// `instructions/v3.2.0/workorder-ec-multi-core-crash-harness.md`).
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
// the two-core rig. What that leaves out is core 0's tick: the dropped-
// relation reclaim and its mount-time collection, the heap slot release, the unasked index purge, the plan
// capture writer and the transaction-id lead. What it keeps is the mount -
// recovery, the advisory discard, the assertion registry's resume, each
// core's completion checkpoint - in `Expeditor::Open`'s order, and every
// core's cadence checkpoint under the instance's gate.
//
// The devices outlive the engine, as `SimInstance`'s do: `Crash*()` cuts
// them and tears the stack down, `Mount(cores)` brings a new stack up over
// what survived, at any core count - nothing on disk names a core.

#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

#include "kds/base/current_core.hpp"
#include "kds/base/latch.hpp"
#include "kds/base/status.hpp"
#include "kds/bootstrap/bootstrap.hpp"
#include "kds/exec/assertion_check.hpp"
#include "kds/sched/clock.hpp"
#include "kds/sched/waker_table.hpp"
#include "kds/server/core_runtime.hpp"
#include "kds/server/mount_recovery.hpp"
#include "kds/server/superblock_checkpoint_anchor.hpp"
#include "kds/stats/cabin_store.hpp"
#include "kds/storage/device_page_store.hpp"
#include "kds/storage/memory_page_device.hpp"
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
        return inner_.Encode(anchor);
    }
    // Counted here, not at `Encode`: between the two a cadence run still
    // writes page 0 and syncs it, parking at each, and a run that fails
    // there never commits.
    wal::RecycleOutcome Commit() override {
        const wal::RecycleOutcome outcome = inner_.Commit();
        run_cores_.push_back(CurrentCore());
        return outcome;
    }
    const std::vector<std::uint32_t>& run_cores() const noexcept { return run_cores_; }

private:
    wal::CheckpointAnchor& inner_;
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

    // ---- Crash and mount --------------------------------------------------
    // Both devices revert to their last-synced image; the stack is torn down.
    void Crash();
    // The same, with the log cut inside its unsynced run, keeping `keep_log_bytes` of it
    // (`MemoryLogDevice::Crash(keep)`), and - `persist_pages` - the page
    // device keeping a seed-chosen subset of its unsynced writes, none torn
    // (`MemoryPageDevice::CrashPersisting`), else none of them.
    void CrashCut(std::uint64_t keep_log_bytes, bool persist_pages, std::uint64_t page_seed);
    std::uint64_t UnsyncedLogBytes() const noexcept { return log_device_->UnsyncedBytes(); }
    // **The cut inside the log sync that was naming** (DY-R5,
    // `MemoryLogDevice::CutNextNamingSync`): every log write is durable -
    // that sync's `fdatasync`s returned - the first `names` of the segments
    // a roll entered and no sync had named are named, and the rest are gone
    // with what was written into them. The pages as `CrashCut`'s.
    void CrashInNamingSync(std::uint64_t names, bool persist_pages, std::uint64_t page_seed);
    // The log segments a roll entered that no sync has named yet, and the
    // log's run.
    std::uint64_t UnnamedLogSegments() const noexcept {
        return log_device_->end_segment() - log_device_->named_end();
    }
    std::uint64_t LogSegments() const noexcept { return log_device_->end_segment(); }
    // The bytes left in the log segment being appended to.
    std::uint64_t LogRoomInSegment() const noexcept {
        const std::uint64_t size = log_device_->segment_size();
        return size - wal_->stream()->append_lsn() % size;
    }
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
    std::optional<wal::CheckpointGate> gate_;
    std::optional<sched::WakerTable> wakers_;
    std::unique_ptr<txn::LockTable> locks_;
    std::optional<stats::CabinStore> cabins_;
    std::optional<stats::IndexStats> index_stats_;
    std::optional<stats::AccessStats> access_stats_;
    std::optional<catalog::InstanceWords> words_;
    Latch superblock_latch_{LatchKind::kSuperblock};
    // Last, so they die first: every runtime borrows everything above.
    std::vector<std::unique_ptr<server::CoreRuntime>> cores_;
};

}  // namespace kds::sim
