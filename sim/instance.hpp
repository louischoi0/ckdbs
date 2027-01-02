#pragma once

// sim/instance.hpp — one simulated database instance (bench/workplan-
// teststrategy SIM01/SIM04).
//
// Owns the whole engine stack over crashable in-memory devices:
//
//     MemoryPageDevice + MemoryLogDevice        (survive a crash)
//     WalManager / DevicePageStore / Bootstrap  (rebuilt per boot)
//     TrxIdSequence / UndoLog / TransactionManager
//     CommandDispatcher + one Session
//
// The devices outlive the engine: Crash() drops everything either device
// holds that was never synced — the semantics memory_page_device_test.cpp
// and memory_log_device_test.cpp pin — and Reboot() brings a fresh engine
// stack up over the surviving image, taking bootstrap's *existing* path.
// Statements go through CommandDispatcher::Dispatch, the same front door
// every client uses, so the parser, compiler, step VM and write paths are
// all inside the tested surface.
//
// Deliberately not here: no randomness (the workload owns that), no
// verdicts (the loop owns those). This file only makes "an instance you
// can kill" a value.

#include <algorithm>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "kds/base/status.hpp"
#include "kds/bootstrap/bootstrap.hpp"
#include "kds/sched/clock.hpp"
#include "kds/sched/scheduler.hpp"
#include "kds/server/page_reclaim.hpp"
#include "kds/server/superblock_checkpoint_anchor.hpp"
#include "kds/server/command_dispatcher.hpp"
#include "kds/server/mount_recovery.hpp"
#include "kds/server/session.hpp"
#include "kds/stats/cabin_store.hpp"
#include "kds/stats/trail_recorder.hpp"
#include "kds/storage/device_page_store.hpp"
#include "kds/storage/memory_page_device.hpp"
#include "kds/storage/varheap_reuse.hpp"
#include "kds/storage/sim_disk_queue.hpp"
#include "kds/txn/manager.hpp"
#include "kds/txn/trx_id.hpp"
#include "kds/server/volume_census.hpp"
#include "kds/txn/undo_log.hpp"
#include "kds/wal/manager.hpp"
#include "kds/wal/memory_log_device.hpp"
#include "kds/wal/stream.hpp"

namespace kds::sim {

// At namespace scope rather than nested: a nested aggregate's default member
// initializers are not usable in the enclosing class's own default arguments
// (the complete-class-context rule), and Create() wants `= {}`.
struct SimInstanceOptions {
    // The stream's floor (BC-S4, `wal/stream.hpp`): the smallest segment a
    // stream opens, so a run rolls the log as often as one can and its
    // checkpoints recycle what lies below their anchor, and the deepest
    // split's record still fits one.
    std::uint64_t wal_segment_bytes = wal::kMinSegmentSize;
    // **The log's body pool** (WAL-AB-001; `MemoryLogDevice::BeginRun`): a
    // retired segment's bytes lie under a later segment, so the run's
    // crashes, backups and restores read an earlier segment's records
    // wherever the stream has not written. The device's mechanics only:
    // this instance is one core, where a server's mount never pools
    // (`wal.md` §4.2) - the lemmas are the same at every core count, and
    // this is where the corpus's backups are.
    bool pool_bodies = false;
    std::uint32_t extent_pages = 64;
    std::uint32_t initial_pages = 64;
    // The buffer pool's maximum (BE-Q2): the harness runs under a real cap,
    // chosen per seed (`loop.cpp`'s `InstanceOptions`), so eviction runs on
    // every seed rather than in a mode no server has.
    std::size_t buffer_pool_frames = 1024;
    wal::DurabilityClass durability = wal::DurabilityClass::kGroup;

    // **A fault injection, and the only reason it exists**: boot without the
    // recovery phase a real mount runs (server/mount_recovery.hpp). It is
    // how the crash contract's assertion is proved to *fire* — with recovery
    // wired in, no seed loses an acknowledged row any more, so the gate
    // could otherwise only be shown to pass, and a gate that cannot fail is
    // not a gate (docs/workplan-wal-recovery.md RC10).
    //
    // Never true in a production shape, and never a "recovery off" mode: an
    // instance booted this way has a loser's writes on its pages, which
    // txn.md §8's gap then reads as committed.
    bool skip_recovery = false;

    // **The advisory features, per instance** (SIM06). Off here and on in
    // the server's defaults, because the harness's interest in them is the
    // invariant, not the feature: toggling any of the three may never
    // change a result (invariant 8 for Waystone; the Cabin and the access
    // statistics carry the same promise in their own specs). The oracle
    // does not know they exist, and the loop's paired run puts two
    // instances that differ only in these three side by side.
    bool waystone = false;           // trail recording *and* replay
    bool cabins = false;             // the value-observed store
    bool access_statistics = true;   // sys.access_stats, the server default

    // **DE-Q12: the read that leaves a reactor, on one thread.** The page
    // device answers "would wait" for a page until the disk queue has named
    // it (`MemoryPageDevice::NoWait::kUntilWarmed`), and the dispatcher is
    // given B-sim inline (`sim_disk_queue.hpp`), so a refused `SELECT` is
    // discarded and run again inside `Dispatch` with the read made at the
    // request. Nothing real waits; what runs is the refusal, the discard and
    // the run-again, under every crash the harness takes.
    bool read_off_reactor = false;

    // **The window over the rows a statement has named** (IO-AF-001, `page.md` §12.1), in
    // pages; 0 is off. The loop runs it with the switch above, whose device
    // makes a page wait: every second page asked is there in time.
    std::uint32_t read_ahead_pages = 0;
    // **`WARM`'s task, run between statements** (IO-AE-001 H5, H6;
    // `docs/spec/page.md` §12.3): the instance gets a scheduler over its
    // manual clock, B-sim **deferred**, and the page device's "would wait",
    // so a warm the loop issues parks on a read `TurnWarms` completes later
    // or never. A `SELECT` run by `Dispatch` reads in place beside a queue
    // that completes later (`MissRefusalAdmitted`). A parked warm is a unit
    // whose stamp holds the free of an unlinked leaf and of a superseded
    // value, so under `lock_table` the scheduler publishes this core's word.
    bool warm = false;

    // **The lock family, as a server has it** (DD): a lock table given to the
    // transaction manager and the dispatcher, so a statement whose fence is
    // a row's tuple unit - `PURGE INDEX` - runs here instead of being refused
    // for want of one. Off by default: every corpus seed ran without it.
    bool lock_table = false;

    // **The heap slot release stepped at one `ReclaimStep` in this many**
    // (`ckdbs-sim --heap`): a release job then lies across several
    // statements, as a server's does, and a tombstone's index entries may be
    // purged by a job that did not retire it.
    std::uint32_t heap_release_every = 1;

    // **The deleted heap keys that make a run** (`HeapSpace::SetDeadRun`):
    // the tick's purge ahead of the slot release, one key at a time by
    // default; at `HeapSpace::kDeadRun` a seed's deletes mostly make none.
    std::size_t heap_dead_run = 1;

    // **The unasked index purge** (DW): the dispatcher's driver, with a floor
    // of one write, offered and stepped beside the reclaim's step as core 0's
    // tick does both - so its passes run, and are crashed, under the harness.
    // It needs `lock_table`. The relation statistics it reads are the
    // process's, so every boot empties them, as a server's restart does: a
    // seed's passes then depend on the seed alone.
    bool index_purge_driver = false;

    // **The unlink of an emptied leaf and its free** (BTREE-AB-001 F3): the
    // retire's driver unlinks a leaf it leaves with no keyed slot, and the
    // tick frees it after the grace, against stamps the harness publishes as
    // a reactor would between statements; the mount frees what a crash left
    // pending, and a drop's reclaim takes its relation's. Needs `lock_table`.
    bool unlink_emptied_leaves = false;
};

// A base backup the harness took (BR-S8): the data pages as the fuzzy copy
// read them, the log's segments from the start to the stop, and the window.
struct SimBackupImage {
    std::uint64_t backup_id = 0;
    wal::Lsn start = 0;
    wal::Lsn stop = 0;
    std::uint32_t pages = 0;           // data pages copied
    std::vector<std::byte> data;       // pages * kPageSize
    std::uint64_t first_segment = 0;   // segment(start)
    std::vector<std::vector<std::byte>> segments;  // first_segment onward, to the stop's
};

// A log device holding `segments` from `first` onward, synced: a backup's
// window, or a standby's log directory.
StatusOr<std::unique_ptr<wal::MemoryLogDevice>> LogDeviceOf(
    std::uint64_t segment_size, std::uint64_t first,
    const std::vector<std::vector<std::byte>>& segments);

// A page device holding `image`'s copy as a restore lays it out: page 0 marked
// owed, the unwritten pages forgotten.
StatusOr<std::unique_ptr<storage::MemoryPageDevice>> LayOutBackup(
    const SimInstanceOptions& options, const SimBackupImage& image);

class SimInstance {
public:
    using Options = SimInstanceOptions;

    // **A restore** (BR-S8): fresh devices laid out from `image` - its pages,
    // its segments as the live run, page 0 marked owed - and booted, which
    // recovers past the stop or refuses.
    static StatusOr<std::unique_ptr<SimInstance>> CreateFromBackup(Options options,
                                                                   const SimBackupImage& image);

    // **An instance over devices something else wrote**, booted as a restart
    // boots its own: what a promotion of a standby's volume is (`standby.hpp`).
    static StatusOr<std::unique_ptr<SimInstance>> CreateOverDevices(
        Options options, std::unique_ptr<storage::MemoryPageDevice> pages,
        std::unique_ptr<wal::MemoryLogDevice> log);
    // The same, not booted: `Reboot` does it, and may be cut and run again.
    static std::unique_ptr<SimInstance> OverDevices(Options options,
                                                    std::unique_ptr<storage::MemoryPageDevice> pages,
                                                    std::unique_ptr<wal::MemoryLogDevice> log);

    // **A base backup, taken the way `BackupControl` takes one** (BR-S2,
    // S5): `BackupStart` reads the anchor's durable redo start and pins it
    // against the recycler and the reclaim; `BackupCopy` copies the next
    // `pages` data pages as they stand now (a device read is whole here, as
    // the fence makes a file's); `BackupStop` copies the tail, logs
    // BACKUP_END sealed and synced, writes and copies the maps, copies the
    // log's window and releases the pin. False / an error when no anchor has
    // been published yet.
    bool BackupStart();
    Status BackupCopy(std::uint32_t pages);
    StatusOr<SimBackupImage> BackupStop();
    bool backup_open() const noexcept { return backup_.has_value(); }

    // **The WAL archive** (HA-AA-001): from `StartArchive` on, every segment
    // sealed and durable, as the archiver takes them - before the recycler
    // can, which waits for it. The first is the segment `from` lies in.
    void StartArchive(wal::Lsn from);
    void ArchiveSealed();
    const std::map<std::uint64_t, std::vector<std::byte>>& archive() const { return archive_; }
    void StopArchive() {
        archive_next_.reset();
        archive_.clear();
    }

    // Fresh devices, fresh database (bootstrap's fresh path).
    static StatusOr<std::unique_ptr<SimInstance>> Create(Options options = {});

    // Power-cut: both devices revert to their last-synced image and the
    // engine stack is torn down. No destructor flushes anything on the way
    // out (verified: every component's destructor is defaulted), so what
    // survives is exactly what a real crash would leave.
    void Crash();

    // H2: `Crash()` with the **log** cut inside its unsynced run rather
    // than at the last `Sync()`, keeping its first `keep_bytes`. The page
    // device still takes the whole crash; the page half of a power cut, a
    // torn page among it, is `CrashWithPowerCut`'s.
    //
    // What this reaches that `Crash()` cannot: a log whose readable prefix
    // ends part-way through one statement's records. Use
    // `UnsyncedLogBytes()` to choose a cut inside the run.
    void CrashWithLogPrefix(std::uint64_t keep_bytes);

    // How many log bytes are unsynced right now - the range a
    // `CrashWithLogPrefix` cut is meaningful in.
    std::uint64_t UnsyncedLogBytes() const noexcept;

    // **BS-S4's realistic power cut**: the log cut as `CrashWithLogPrefix`
    // cuts it, and the page device persisting an arbitrary subset of its
    // unsynced writes, one maybe torn (`MemoryPageDevice::CrashPersisting`).
    // Every write-back waits for the log past its page's LSN to be durable
    // (`EnsureDurable`), so any subset is one a recovery owes the whole
    // contract over; a torn page of a logged class it heals (DB-R1), any
    // other it may refuse (DB-Q6).
    storage::MemoryPageDevice::PowerCut CrashWithPowerCut(std::uint64_t keep_log_bytes,
                                                          std::uint64_t page_seed, bool tear);
    // Whether the last power cut's torn page was of a class the write fetch
    // images (`DevicePageStore::ImagedClass`), read off the bytes the torn
    // write carried.
    bool last_tear_imaged() const noexcept { return last_tear_imaged_; }

    // Log sync + store sync through the dispatcher's own SYNC — the same
    // path a client's SYNC takes — then a checkpoint, then tear the stack down
    // without a crash. What the devices hold afterwards is the clean-shutdown
    // image.
    //
    // The checkpoint is what `Expeditor::Serve` does on its way out, and for its
    // reason: without one the anchor stays wherever the last tick left it, so the
    // *next* mount re-reads every record this run wrote and redoes none of them.
    Status CleanShutdown();

    // One checkpoint to completion, publishing the superblock anchor. Three
    // callers, the server's three: the tail of a mount (RC08), a clean
    // shutdown, and the cadence tick mid-run (BC-S4), after which the log is
    // recycled below the anchor and the crash that follows is recovered from
    // a log whose head is gone.
    // `at_mount`: the boot's completion checkpoint, which writes its pages
    // first (`CheckpointAfterRecovery`); the run's own leave them dirty.
    Status RunCheckpoint(bool at_mount = false);

    // **A cadence run abandoned mid-steps** (BI-S2): `Start` and one step of
    // a few pages, and then nothing - no `CHECKPOINT_END`, no publish - which
    // is the log a crash leaves under a run parked between steps, and what
    // shutdown's `Checkpointer::Abandon` leaves behind it. The next
    // `RunCheckpoint` starts fresh; a crash before it recovers from the
    // previous anchor.
    Status AbandonCheckpointMidSteps();

    // **A checkpoint whose begin record lists the live transactions** (DZ-S1),
    // as a cadence or shutdown run's does: `RunCheckpoint` is the mount's,
    // which lists none because none is live after recovery. Run whole, on
    // this thread: `Start`'s collection and then `BeginWith`, the order the
    // cadence's task takes them in across its yields.
    Status RunLiveCheckpoint();

    // **Another core's checkpoint** (HA-AA-001), whole: its begin record
    // lists no transaction, none of this instance's being that core's, and it
    // snapshots no assertion, core 0 alone doing so. Its anchor is its own.
    Status RunPeerCheckpoint();

    // Recycling's counts over the instance's life (BC-S4): advances of the
    // durable redo start the recycler was handed, and segments the log
    // device removed. Both survive a reboot; the device does.
    std::uint64_t recycles() const noexcept { return recycles_; }
    // Entries the unasked index purge removed over the instance's life (DW):
    // what shows a seed's driver did more than run.
    std::uint64_t unasked_purged_entries() const noexcept { return unasked_purged_entries_; }
    // Tombstones the retire's driver took over the instance's life
    // (KEY-AA-001): the driver's own, not an `INSERT`'s.
    std::uint64_t unasked_retired_rows() const noexcept { return unasked_retired_rows_; }
    // Deleted heap keys' entries purged ahead of the slot release.
    std::uint64_t head_entries_purged() const noexcept { return head_entries_purged_; }
    // BTREE-AB-001 F3: leaves unlinked and freed, across boots.
    std::uint64_t leaves_unlinked() const noexcept { return leaves_unlinked_; }
    std::uint64_t leaves_freed() const noexcept { return leaves_freed_; }
    std::uint64_t owed_released() const noexcept { return owed_released_; }
    std::uint64_t varheap_set_back() const noexcept { return varheap_set_back_; }
    std::uint64_t varheap_handed() const noexcept {
        return varheap_handed_ + (varheap_reuse_ ? varheap_reuse_->counters().slots_handed : 0);
    }
    std::uint64_t varheap_filled() const noexcept {
        return varheap_filled_ + (varheap_reuse_ ? varheap_reuse_->counters().slots_filled : 0);
    }
    std::uint64_t segments_recycled() const noexcept { return log_device_->segments_removed(); }
    // Bodies the log's pool handed to creations, over every run of this
    // instance (`pool_bodies`).
    std::uint64_t bodies_taken() const noexcept { return log_device_->body_pool().taken; }
    // Detaches the recycler's detach-only arm had refused.
    std::uint64_t detach_refusals() const noexcept { return detach_refusals_; }

    // The log stopped after a failed device write (`wal/stream.hpp`'s
    // fail-stop): the instance refuses every write until it is restarted.
    bool log_stopped() const noexcept { return wal_ != nullptr && wal_->stream()->stopped(); }

    // Crashes that landed between a detach and its reclaim, and so brought
    // detached segments back for the next mount to skip.
    std::uint64_t crashes_reviving_segments() const noexcept { return crashes_reviving_segments_; }

    // Brings the engine back up over whatever the devices hold. Legal after
    // Crash() or CleanShutdown(); a defect if the engine is still up.
    Status Reboot();

    bool running() const { return dispatcher_.has_value(); }

    // What the last Boot()'s recovery did. Zeroed on the first boot of fresh
    // devices, which is honest: there was nothing to recover. Exposed because
    // the harness is where "a mount after a clean stop reads almost nothing" is
    // checkable at all.
    const server::MountRecovery& recovery() const noexcept { return recovery_; }

    // One statement through the front door, on this instance's session.
    // Never fails outward — errors come back as "ERR ..." replies, exactly
    // as a client sees them.
    std::string Execute(std::string_view sql);

    // **DROP TABLE page reclamation, as a mount runs it** (BF-R8): the
    // tombstones this boot found pending, freed before the harness reads.
    // Null after a boot that skipped recovery.
    server::PageReclaimer* reclaimer() { return reclaimer_ ? &*reclaimer_ : nullptr; }
    // `SimInstanceOptions::warm`: `reads` of the reads asked for are made, the
    // clock moves on, and the reactor turns once.
    void TurnWarms(std::size_t reads);
    // Every frame a sweep may take, the dirty ones written back first.
    void EmptyPool();
    // Page reads the reactor stood still for in every turn, which warms alone
    // run in: H6 asks for none.
    std::uint64_t reads_waited_in_turns() const noexcept { return reads_waited_in_turns_; }
    const server::WarmCounters& warm_counters() const noexcept {
        return dispatcher_->warm_counters();
    }

    // One bounded step, as core 0's tick runs it (`Expeditor::ReclaimStep`);
    // and every job driven to its end, which the harness owes a reboot
    // before it reads the volume.
    Status ReclaimStep();
    Status SettleReclaim();
    const server::ReclaimCounters& reclaim_counters() const noexcept { return reclaim_counters_; }

    server::CommandDispatcher& dispatcher() { return *dispatcher_; }
    server::Session& session() { return session_; }
    storage::DevicePageStore& store() { return *store_; }
    catalog::Catalog& catalog() { return boot_->catalog; }
    server::SuperBlock& superblock() { return boot_->superblock; }
    storage::MemoryPageDevice& page_device() { return *page_device_; }
    wal::MemoryLogDevice& log_device() { return *log_device_; }
    txn::TransactionManager& txn_manager() { return *txn_; }
    // DV's volume census of this instance, which the caller holds quiescent
    // (`server/volume_census.hpp`).
    StatusOr<server::VolumeCensus> RunCensus();

private:
    // Builds `anchor_` at the boot's first checkpoint.
    void EnsureAnchor();
    SimInstance() = default;

    // Engine bring-up over the current device contents; shared by Create()
    // and Reboot().
    Status Boot();

    // The mount's raise of the transaction-id ceiling made durable
    // (`Expeditor::PersistSuperBlock`'s shape): encode the superblock into
    // page 0 and sync the store.
    Status PersistSuperBlock();

    // Reverse construction order, no I/O.
    void TearDown();

    // The log's half of every crash - whole, or cut at `keep_bytes` - and
    // the count of the ones that brought detached segments back.
    void CrashLog(std::optional<std::uint64_t> keep_bytes);

    // The recycler `RunCheckpoint`'s anchor is handed (BC-R5's inline arm:
    // the harness runs no writer thread). **Three advances in four detach
    // without reclaiming**, so the detached segments are still on the
    // device - their directory sync has not run - and a crash before the
    // next advance brings them back (`MemoryLogDevice::Crash`), which is the
    // window between an unlink and its directory sync.
    void Recycle(wal::Lsn durable_redo_start);

    Options options_{};
    sched::ManualClock clock_;
    // The open backup: its pin bounds `Recycle` and the reclaim (census §3
    // item 4), and its copy grows by `BackupCopy`.
    struct OpenBackup {
        SimBackupImage image;
        std::uint32_t start_capacity = 0;
        std::uint32_t copied = 0;
    };
    std::optional<OpenBackup> backup_;
    std::map<std::uint64_t, std::vector<std::byte>> archive_;
    std::optional<std::uint64_t> archive_next_;  // null: no archive
    wal::Lsn Pinned(wal::Lsn d) const noexcept {
        return backup_.has_value() ? std::min(d, backup_->image.start) : d;
    }
    std::uint64_t recycles_ = 0;
    std::uint64_t unasked_purged_entries_ = 0;
    std::uint64_t reclaim_steps_ = 0;  // `heap_release_every`'s count
    std::uint64_t unasked_retired_rows_ = 0;
    std::uint64_t head_entries_purged_ = 0;
    std::uint64_t leaves_unlinked_ = 0;
    std::uint64_t leaves_freed_ = 0;
    // This boot's retire queue counts already added to the two above.
    std::uint64_t leaves_unlinked_seen_ = 0;
    std::uint64_t leaves_freed_seen_ = 0;
    void CountLeaves();
    // One boot's start stamps (`sched/unit_stamps.hpp`), where the unlink
    // is on; nothing in them outlives a crash, as nothing in a server's does.
    std::optional<sched::UnitStamps> unit_stamps_;
    std::optional<txn::OwedValues> owed_values_;  // where a lock table is
    std::optional<varheap::PageReuse> varheap_reuse_;  // the same
    std::uint64_t owed_asks_ = 0;
    std::uint64_t varheap_set_back_ = 0;          // across every boot
    std::uint64_t varheap_handed_ = 0;            // as the next
    std::uint64_t varheap_filled_ = 0;            // of the boots before this one
    std::uint64_t owed_released_ = 0;             // across every boot
    bool last_tear_imaged_ = false;
    std::uint64_t crashes_reviving_segments_ = 0;
    std::uint64_t detach_refusals_ = 0;

    // Device layer — survives crash and reboot.
    std::unique_ptr<storage::MemoryPageDevice> page_device_;
    // DE-Q12; B-sim since IO-AA-001-S2, inline (`sim_disk_queue.hpp`): the
    // single-core harness has no reactor to park on. After the device it
    // reads, before the dispatcher that holds it.
    std::optional<storage::SimDiskQueue> disk_queue_;
    std::unique_ptr<wal::MemoryLogDevice> log_device_;

    // Engine stack — rebuilt per boot. The recorder and the Cabin store
    // hold references into the catalog and the store, so they are rebuilt
    // with them; a Cabin's entry sets are memory-resident by design
    // (docs/spec/cabin.md), so a reboot forgets them, exactly as a server
    // restart does.
    std::unique_ptr<wal::WalManager> wal_;
    std::unique_ptr<storage::DevicePageStore> store_;
    std::optional<bootstrap::BootstrapResult> boot_;
    std::optional<txn::TrxIdSequence> trx_ids_;
    std::optional<txn::UndoLog> undo_;
    std::unique_ptr<txn::LockTable> locks_;
    std::optional<txn::TransactionManager> txn_;
    std::optional<stats::TrailRecorder> trail_recorder_;
    std::optional<stats::CabinStore> cabin_store_;
    std::optional<server::CommandDispatcher> dispatcher_;
    // `warm`: the reactor its tasks run on. Its tasks go first of all
    // (`TearDown`), since a parked one borrows the dispatcher.
    sched::NullIoBackend io_;
    std::optional<sched::Scheduler> scheduler_;
    void Turn();
    // This core's word, as its reactor's iteration publishes it.
    void PublishUnits();
    std::uint64_t reads_waited_in_turns_ = 0;
    server::Session session_;
    server::MountRecovery recovery_;
    // **One anchor object per boot** (BF-R12), as `Expeditor` holds one:
    // its durable redo start is the `D` a reclaim is gated on, and a fresh
    // object per checkpoint started it over at 0.
    std::optional<server::SuperBlockCheckpointAnchor> anchor_;
    server::ReclaimCounters reclaim_counters_;
    std::optional<server::PageReclaimer> reclaimer_;
    wal::Lsn reclaim_gate_ = 0;
};

}  // namespace kds::sim
