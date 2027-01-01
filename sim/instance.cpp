#include "sim/instance.hpp"

#include <array>
#include <cstring>
#include <utility>

#include "kds/server/mount_recovery.hpp"
#include "kds/server/restore.hpp"
#include "kds/storage/free_map.hpp"
#include "kds/wal/payload.hpp"
#include "kds/server/superblock.hpp"
#include "kds/server/superblock_checkpoint_anchor.hpp"
#include "kds/storage/page_store_checkpoint_target.hpp"

namespace kds::sim {

// Fixed and deliberately unrealistic: the harness has no wall clock
// ([OPEN: sim clock] in bench/workplan-teststrategy), and last_mount_time
// is the only consumer. A constant keeps two runs of one seed
// byte-identical.
constexpr std::uint64_t kMountTime = 1000;

StatusOr<std::unique_ptr<SimInstance>> SimInstance::Create(Options options) {
    std::unique_ptr<SimInstance> instance(new SimInstance());
    instance->options_ = options;

    auto page_device = storage::MemoryPageDevice::Create(options.extent_pages,
                                                         options.initial_pages);
    if (!page_device.ok()) return page_device.status();
    instance->page_device_ = std::move(page_device.value());

    auto log_device = wal::MemoryLogDevice::Create(options.wal_segment_bytes);
    if (!log_device.ok()) return log_device.status();
    instance->log_device_ = std::move(log_device.value());

    if (Status s = instance->Boot(); !s.ok()) return s;
    return instance;
}

Status SimInstance::Boot() {
    // The device's open: a run's pool starts empty, and holds nothing the
    // run did not build.
    log_device_->BeginRun(options_.pool_bodies ? wal::BodyPool::kOn : wal::BodyPool::kOff);
    auto wal = wal::WalManager::Open(log_device_.get(), clock_, /*core_id=*/0);
    if (!wal.ok()) return wal.status();
    wal_ = std::move(wal.value());

    auto store = storage::DevicePageStore::Open(
        *page_device_, storage::FrameCapacity{options_.buffer_pool_frames},
        server::kFirstUserPageId);
    if (!store.ok()) return store.status();
    store_ = std::move(store.value());
    store_->SetWalGate(wal_.get());
    // A failed data-file sync stops the instance (BI-Q3 (a)); here, as the
    // log's fail-stop does, and the loop crashes and restarts it.
    store_->data_sync().SetFailureHandler(
        [this](const Status& failure) { (void)wal_->stream()->FailStop(failure); });

    auto boot = bootstrap::BootstrapDatabase(*store_, kMountTime);
    if (!boot.ok()) return boot.status();
    boot_.emplace(std::move(boot.value()));
    // RV3, exactly where the expeditor arms it: after bootstrap (which is
    // entitled to run unlogged), before recovery and everything else.
    boot_->catalog.SetWal(wal_.get());

    // **Recovery, exactly where the expeditor runs it** (RV1,
    // server/mount_recovery.hpp). The harness is a full instance, and a
    // reboot that skipped the phase a real mount runs would grade an engine
    // this project does not ship: SIM04's crash contract is what recovery is
    // *for*, so the loop must be measuring the recovered image.
    //
    // The undo log comes first because undo writes through it, and the id
    // sequence comes after because it caches the transaction ceiling at
    // construction (txn/trx_id.hpp) - the same ordering Expeditor::Open has.
    // Whether this boot owes the two steps that have to follow the dispatcher
    // (see below). A local: both the set and the read are inside this function.
    const bool run_recovery_tail = !options_.skip_recovery;
    wal::Lsn reclaim_gate = 0;

    undo_.emplace(*store_, wal_.get());
    // Recovery in drain mode, as the expeditor runs it (BE-Q11).
    std::optional<storage::DrainOnPressure> mount_drain;
    mount_drain.emplace(*store_);
    if (!options_.skip_recovery) {
        // The harness bootstraps a real database and recovers the same
        // volume the bootstrap wrote (AR0 M0). It used to hand the topology
        // down explicitly; since AM-S4(d) there is one, so `RecoverCoreAtMount`
        // no longer asks - and the `wal_dir`/`anchors` pair it passed empty
        // went with the cross-stream resolver those two fed.
        auto recovered = server::RecoverCoreAtMount(
            /*core_id=*/0, boot_->superblock.wal_anchor(0), *log_device_, *store_, *undo_,
            wal_.get(), /*log=*/nullptr, /*clock=*/nullptr);
        if (!recovered.ok()) return recovered.status();
        recovery_ = recovered.value();
        // BF-R4's gate for a tombstone this boot finds pending, as
        // `Expeditor::Open` takes it: where the recovery scan ended.
        reclaim_gate = recovery_.scan_end;
        // RV3 D3a, exactly as the expeditor does it: redo mutated catalog
        // pages, so whatever the cache holds predates them.
        boot_->catalog.DropCache();
        if (recovered.value().next_trx_id > boot_->superblock.next_trx_id()) {
            if (Status s = boot_->superblock.SetNextTrxId(recovered.value().next_trx_id); !s.ok()) {
                return s;
            }
            if (Status s = PersistSuperBlock(); !s.ok()) return s;
        }
        // **The mount's advisory discard, exactly where the expeditor runs
        // it** (BR-S8, `restore.hpp`): after recovery and before the
        // completion checkpoint that persists it. A reboot after a crash is
        // the case it is for - a Waystone directory whose child's allocation
        // bit the crash lost is replaced here, or the next `CreateNew` hands
        // the id to another relation and the trail writes into it - so a
        // harness that skipped it would grade a mount this project does not
        // ship.
        // Under the harness's own recording switch, as the expeditor passes
        // `waystone_recording`, so an opted pattern is renewed only where a
        // recorder will write into it (CF-S1b).
        if (Status s = server::DiscardAdvisoryState(boot_->catalog, options_.waystone, &*store_);
            !s.ok()) {
            return s;
        }

        // The completion checkpoint (RC08), for the reason the harness runs
        // recovery at all: without it every reboot rescans from the head of the
        // stream, because nothing here runs the periodic checkpointer - so the
        // harness would be measuring a mount cost no server pays and missing
        // the one property RC08 adds.
    } else if (auto counted = boot_->catalog.RecountOptedPatterns(); !counted.ok()) {
        // **No renewal ran, so nothing set the opted count** (CF-S1c): the
        // discard above is what sets it, and a boot that skips it counts the
        // chain itself, or every opted row would go unasked for the run.
        return counted.status();
    }

    // The persist callback, exactly as the expeditor wires it: the harness
    // is a full instance, and the null-persist path is the socket-free
    // tests' — ids reissued across a restart would be *this harness's*
    // fault, not the engine's.
    mount_drain.reset();
    trx_ids_.emplace(boot_->superblock, [this] { return PersistSuperBlock(); });
    if (options_.lock_table) {
        // One table a boot, as a server builds one a start: nothing in it is
        // persisted (`txn.md` §5), so nothing outlives a crash.
        auto table = txn::LockTable::Create(/*core_count=*/1);
        if (!table.ok()) return table.status();
        locks_ = std::move(table.value());
    }
    txn_.emplace(*trx_ids_, *undo_, *store_, wal_.get(), /*visibility=*/nullptr, /*core=*/0,
                 locks_.get());
    leaves_unlinked_seen_ = 0;
    leaves_freed_seen_ = 0;
    unit_stamps_.reset();
    owed_values_.reset();
    if (varheap_reuse_.has_value()) {
        varheap_filled_ += varheap_reuse_->counters().slots_filled;
        varheap_handed_ += varheap_reuse_->counters().slots_handed;
    }
    varheap_reuse_.reset();
    store_->SetVarHeapReuse(nullptr);
    if (options_.lock_table) {
        // What was owed at the crash is leaked, as at a server's restart.
        unit_stamps_.emplace(1U);
        txn_->SetUnitStamps(&*unit_stamps_);
        owed_values_.emplace(1U);
        txn_->SetOwedValues(&*owed_values_);
        varheap_reuse_.emplace(1U);
        store_->SetVarHeapReuse(&*varheap_reuse_);
    }

    // The advisory features, wired exactly as Expeditor::Open wires them
    // and gated by the same three switches (SIM06).
    if (options_.cabins) cabin_store_.emplace(stats::CabinLimits{});
    if (options_.waystone) trail_recorder_.emplace(boot_->catalog, *store_, &clock_);

    dispatcher_.emplace(boot_->superblock, boot_->catalog, *store_, /*log=*/nullptr,
                        options_.warm ? &clock_ : nullptr, wal_.get(), options_.durability,
                        exec::Budget(),
                        trail_recorder_ ? &*trail_recorder_ : nullptr,
                        /*replay_enabled=*/options_.waystone,
                        options_.access_statistics,
                        cabin_store_ ? &*cabin_store_ : nullptr, &*txn_);
    if (locks_ != nullptr) dispatcher_->set_locks(locks_.get());
    // The instance's one dispatcher, so its own heap space is the instance's.
    dispatcher_->SetHeapSpace(&dispatcher_->heap_space());
    if (options_.unlink_emptied_leaves) {
        dispatcher_->SetUnlinkEmptiedLeaves(true);
    }
    if (unit_stamps_.has_value()) dispatcher_->SetUnitStamps(&*unit_stamps_);
    if (options_.index_purge_driver) {
        // The driver's signal is the process's relation statistics, which a
        // server's restart empties: emptied here at every boot, so a pass is
        // bought by writes of this boot alone, whatever ran in the process
        // before it.
        stats::RelationStats::ResetForTest();
        dispatcher_->EnableIndexPurgeDriver(/*min_writes=*/1);
    }
    session_ = server::Session();
    store_->SetReadAhead(options_.read_ahead_pages);
    if (options_.read_off_reactor) {
        // DE-Q12. The mode outlives a crash - it is the device's - and is set
        // again here so a reboot's first statement meets it too.
        page_device_->SetNoWait(storage::MemoryPageDevice::NoWait::kUntilWarmed);
        disk_queue_.emplace(*page_device_, /*seed=*/0, /*deferred=*/false);
        dispatcher_->set_disk_queue(&*disk_queue_);
    }

    if (options_.warm) {
        page_device_->SetNoWait(storage::MemoryPageDevice::NoWait::kUntilWarmed);
        disk_queue_.emplace(*page_device_, /*seed=*/0, /*deferred=*/true);
        dispatcher_->set_disk_queue(&*disk_queue_);
        scheduler_.emplace(clock_, io_);
        if (unit_stamps_.has_value()) scheduler_->AttachUnitStamps(&*unit_stamps_, /*core=*/0);
        dispatcher_->set_scheduler(&*scheduler_);
        // Past the widest a server takes: a turn is 100 us of this clock.
        dispatcher_->warm_rate().Set(1'000'000);
    }

    // Assertion enforcement and the completion checkpoint, in the expeditor's
    // order and for its reason (RC07/RC08): the registry lives on the dispatcher
    // that has only just been built, and the checkpoint has to be written *after*
    // it is refilled, because that checkpoint becomes the anchor the next mount
    // folds its directories from.
    if (run_recovery_tail) {
        recovery_ = server::ResumeAssertionsAfterRecovery(
            boot_->catalog, *store_, *log_device_, /*stream_core=*/0,
            boot_->superblock.wal_anchor(0).checkpoint_lsn, dispatcher_->assertions(),
            recovery_, /*log=*/nullptr);
        if (Status s = RunCheckpoint(/*at_mount=*/true); !s.ok()) return s;
        // **The unlinked leaves the scan found pending, freed** (BTREE-AB-001
        // Q6 (a)), where the expeditor frees them: after the completion
        // checkpoint, against its redo start.
        for (const wal::CheckpointPendingLeaf& leaf : recovery_.pending_leaves) {
            dispatcher_->retire_queue().Pend(
                exec::RetireQueue::PendingLeaf{0, leaf.page_id, leaf.unlink_lsn, 0, 0},
                /*unlinked=*/false);
        }
        if (!recovery_.pending_leaves.empty()) {
            auto freed = exec::FreePendingLeaves(*store_, dispatcher_->retire_queue(),
                                                 /*stamps=*/nullptr,
                                                 Pinned(anchor_->durable_redo_start()),
                                                 /*wal=*/nullptr);
            if (!freed.ok()) return freed.status();
            CountLeaves();
        }
        // The mount-time reclaim (BF-R8), collected after the completion
        // checkpoint and driven to its end here - the harness has no tick,
        // and what a later statement may find is a reclaimed volume. A
        // refused job is the harness's to report (`reclaim_refused`).
        reclaimer_.emplace(boot_->catalog, *store_, reclaim_counters_, /*log=*/nullptr);
        reclaimer_->SetPendingLeaves([this](catalog::Oid oid) {
            return dispatcher_->retire_queue().ClaimPagesOf(oid);
        });
        if (Status s = reclaimer_->CollectAtMount(reclaim_gate, recovery_.undone_creates,
                                                  recovery_.undo_end);
            !s.ok()) {
            return s;
        }
        // The highest gate a job of this mount waits on: an undone create's
        // is the log's end after undo (DV-S2).
        reclaim_gate_ = recovery_.undone_creates.empty()
                            ? reclaim_gate
                            : std::max(reclaim_gate, recovery_.undo_end);
    }
    // The write fetch's image, on once the mount is done (DB-R2), where the
    // expeditor turns it on.
    if (Status s = catalog::RegisterUnloggedClasses(*store_); !s.ok()) return s;
    store_->EnableFetchImages(true);
    return Status::OK();
}

void SimInstance::StartArchive(wal::Lsn from) {
    archive_.clear();
    archive_next_ = from / log_device_->segment_size();
}

void SimInstance::ArchiveSealed() {
    if (!archive_next_.has_value() || wal_ == nullptr) return;
    const std::uint64_t size = log_device_->segment_size();
    for (; *archive_next_ < wal_->durable_lsn() / size; ++*archive_next_) {
        std::vector<std::byte> bytes(size);
        if (!log_device_->ReadAt(*archive_next_, 0, bytes).ok()) return;
        archive_[*archive_next_] = std::move(bytes);
    }
}

void SimInstance::Recycle(wal::Lsn durable_redo_start) {
    ArchiveSealed();
    durable_redo_start = Pinned(durable_redo_start);  // an open backup's start
    ++recycles_;
    if (recycles_ % 4 != 0) {
        // The detach alone: the removal's directory sync is still to come.
        // A refused detach is counted, so a run that never recycles says so
        // rather than passing on a log it never shortened.
        if (!wal_->stream()->DetachBelow(durable_redo_start).ok()) ++detach_refusals_;
        return;
    }
    // The production path, which reclaims this advance's segments and every
    // one an earlier advance left detached.
    wal_->RecycleBelow(durable_redo_start);
}

Status SimInstance::ReclaimStep() {
    // The heap slot release too, as core 0's tick steps it beside the
    // reclaim (DN-R2): its frees and reuses run under the harness's crashes.
    // Beside it, every tick, the runs of deleted keys' entries.
    dispatcher_->heap_space().SetDeadRun(options_.heap_dead_run);
    auto purged = dispatcher_->PurgeDeadHeapKeys();
    if (!purged.ok()) return purged.status();
    head_entries_purged_ += purged.value();
    if (++reclaim_steps_ % options_.heap_release_every == 0) {
        if (auto owed = dispatcher_->StepHeapRelease(16); !owed.ok()) return owed.status();
    }
    // And the btree retire's driver (KEY-AA-001, `heap-and-tuple.md` §4.1e),
    // stepped on the same tick: the leaves the stream's `DELETE`s noted, with
    // a lock table only (the driver does nothing without one). Counted off
    // the process's relation statistics, read around the step.
    {
        const auto retired = [] {
            std::uint64_t n = 0;
            for (const auto& [oid, activity] : stats::RelationStats::Snapshot()) {
                n += activity.purged.get();
            }
            return n;
        };
        const std::uint64_t before = retired();
        const auto owed = dispatcher_->StepTombstoneRetire(16);
        unasked_retired_rows_ += retired() - before;
        if (!owed.ok()) return owed.status();
    }
    // And the unlinked leaves' free (BTREE-AB-001 Q5 (a')). Between
    // statements nothing runs on the harness's one core but a parked `WARM`,
    // so its word is the counter or that warm's stamp (`PublishUnits`).
    if (unit_stamps_.has_value() && anchor_.has_value()) {
        PublishUnits();
        auto freed = exec::FreePendingLeaves(*store_, dispatcher_->retire_queue(), &*unit_stamps_,
                                             Pinned(anchor_->durable_redo_start()), wal_.get());
        if (!freed.ok()) return freed.status();
    }
    CountLeaves();
    // And the superseded values (VHEAP-AA-001), against the same word. Once in
    // sixteen: a slot is handed over where an append of its length came since the
    // step before, and between two statements none does.
    if (owed_values_.has_value() && ++owed_asks_ % 16 == 0) {
        PublishUnits();
        const std::uint64_t before = owed_values_->counters().released.values;
        const std::uint64_t set_back = varheap_reuse_->counters().set_back;
        if (auto owed = dispatcher_->StepOwedRelease(64); !owed.ok()) return owed.status();
        owed_released_ += owed_values_->counters().released.values - before;
        varheap_set_back_ += varheap_reuse_->counters().set_back - set_back;
    }
    // And the unasked index purge (DW), where the seed runs one.
    if (const exec::IndexPurgeDriver* driver = dispatcher_->index_purge_driver()) {
        dispatcher_->QueueIndexPurges();
        const std::uint64_t removed = driver->counts().removed;
        const auto owed = dispatcher_->StepIndexPurge(16);
        unasked_purged_entries_ += driver->counts().removed - removed;
        if (!owed.ok()) return owed.status();
    }
    if (!reclaimer_.has_value() || reclaim_counters_.pending.load() == 0) return Status::OK();
    return reclaimer_->Step(Pinned(anchor_->durable_redo_start()));
}

void SimInstance::PublishUnits() {
    if (scheduler_.has_value()) {
        Turn();  // the reactor publishes, a parked warm's stamp counted
    } else {
        unit_stamps_->PublishUnits(0, unit_stamps_->Now());
    }
}

void SimInstance::TurnWarms(std::size_t reads) {
    for (; reads > 0 && disk_queue_->CompleteOne(); --reads) {
    }
    clock_.Advance(100'000);  // half a warm's back-off
    Turn();
}

void SimInstance::EmptyPool() {
    const std::size_t all = options_.buffer_pool_frames;
    (void)store_->EvictColdFrames(all);
    // A refused write leaves its frame dirty and resident, as a tick's does.
    if (store_->DrainDirtyEvictionQueue().ok()) (void)store_->EvictColdFrames(all);
}

void SimInstance::Turn() {
    const std::uint64_t before = page_device_->waited_reads();
    scheduler_->RunOnce();
    reads_waited_in_turns_ += page_device_->waited_reads() - before;
}

StatusOr<server::VolumeCensus> SimInstance::RunCensus() {
    if (!reclaimer_) return Status::NotFound("no reclaimer on this boot");
    std::vector<PageId> undo;
    if (undo_) undo_->AppendOwnedPages(undo);
    return server::RunVolumeCensus(*store_, boot_->catalog, *reclaimer_,
                                   page_device_->page_capacity(), undo);
}

Status SimInstance::SettleReclaim() {
    if (!reclaimer_.has_value()) return Status::OK();
    // A gate the completion checkpoint did not open will not open by
    // stepping: the harness runs no cadence checkpoint here.
    if (reclaimer_->jobs() != 0 && anchor_->durable_redo_start() < reclaim_gate_) {
        return Status::IoError("the redo start " + std::to_string(anchor_->durable_redo_start()) +
                                " never reached the reclaim's gate " +
                                std::to_string(reclaim_gate_));
    }
    while (reclaimer_->jobs() != 0 && reclaim_counters_.refused.load() == 0) {
        if (Status s = reclaimer_->Step(Pinned(anchor_->durable_redo_start())); !s.ok()) return s;
    }
    return Status::OK();
}

void SimInstance::EnsureAnchor() {
    // The boot's one anchor, built at its first checkpoint (BF-R12).
    if (anchor_.has_value()) return;
    anchor_.emplace(boot_->superblock, *store_);
    // Its publishes are synchronous, so it is never asked to try (CZ-Q20).
    anchor_->SetRecycler([this](wal::Lsn d, bool /*tried*/) {
        Recycle(d);
        return true;
    });
}

Status SimInstance::RunLiveCheckpoint() {
    EnsureAnchor();
    storage::PageStoreCheckpointTarget target(*store_);
    wal::Checkpointer checkpointer(*wal_, target, *txn_, *anchor_);
    checkpointer.SetAssertionSource(&dispatcher_->assertions());
    return checkpointer.RunToCompletion();
}

Status SimInstance::RunPeerCheckpoint() {
    storage::PageStoreCheckpointTarget target(*store_);
    wal::NoActiveTransactions none;
    wal::InMemoryCheckpointAnchor anchor;
    return wal::Checkpointer(*wal_, target, none, anchor).RunToCompletion();
}

namespace {
// The wall clock every simulated CHECKPOINT_END carries (ED-S1): fixed, so
// a seeded run - and the golden log - writes the same bytes every time.
std::uint64_t SimWallTimeUs() { return 1'800'000'000'000'000ull; }
}  // namespace

Status SimInstance::RunCheckpoint(bool at_mount) {
    storage::PageStoreCheckpointTarget target(*store_);
    EnsureAnchor();
    // The begin record lists the unlinked leaves not yet freed (BTREE-AB-001
    // Q6 (a)): at the mount, what the scan found; after it, the retire's list.
    std::vector<wal::CheckpointPendingLeaf> pending = recovery_.pending_leaves;
    if (!at_mount) {
        pending.clear();
        for (const exec::RetireQueue::PendingLeaf& leaf : dispatcher_->retire_queue().PendingLeaves()) {
            pending.push_back(wal::CheckpointPendingLeaf{leaf.page, leaf.unlink_lsn});
        }
    }
    return server::CheckpointAfterRecovery(/*core_id=*/0, *wal_, target, *anchor_,
                                           /*log=*/nullptr, /*clock=*/nullptr,
                                           /*elapsed_ns=*/nullptr, &dispatcher_->assertions(),
                                           at_mount, &SimWallTimeUs, pending);
}

void SimInstance::CountLeaves() {
    const exec::RetireQueue::Counters c = dispatcher_->retire_queue().counters();
    leaves_unlinked_ += c.leaves_unlinked - leaves_unlinked_seen_;
    leaves_freed_ += c.leaves_freed - leaves_freed_seen_;
    leaves_unlinked_seen_ = c.leaves_unlinked;
    leaves_freed_seen_ = c.leaves_freed;
}

Status SimInstance::AbandonCheckpointMidSteps() {
    if (!anchor_.has_value()) return Status::OK();  // no anchor yet to fall back to
    storage::PageStoreCheckpointTarget target(*store_);
    wal::NoActiveTransactions none;
    wal::Checkpointer checkpointer(*wal_, target, none, *anchor_,
                                   wal::CheckpointerConfig{.pages_per_step = 4});
    checkpointer.SetAssertionSource(&dispatcher_->assertions());  // a real BEGIN carries its run
    if (Status s = checkpointer.Start(); !s.ok()) return s;
    if (auto stepped = checkpointer.Step(); !stepped.ok()) return stepped.status();
    checkpointer.Abandon();
    return Status::OK();
}

void SimInstance::TearDown() {
    // Reverse of Boot(). The session first: it may hold a pointer into the
    // transaction manager it sits above. An open backup ends with the run,
    // as a server restart ends one: no BACKUP_END, no backup.
    backup_.reset();
    session_ = server::Session();
    reclaimer_.reset();
    reclaim_counters_.Reset();
    anchor_.reset();
    if (scheduler_.has_value()) {
        scheduler_->DiscardTasks();
        dispatcher_->set_scheduler(nullptr);
        scheduler_.reset();
    }
    dispatcher_.reset();
    disk_queue_.reset();
    trail_recorder_.reset();
    cabin_store_.reset();
    txn_.reset();
    locks_.reset();
    undo_.reset();
    trx_ids_.reset();
    boot_.reset();
    store_.reset();
    wal_.reset();
}

void SimInstance::Crash() {
    // The devices lose their unsynced halves *first*: from this moment the
    // image is what a power cut left, and tearing the stack down afterwards
    // cannot write (no component has a flushing destructor — that property
    // is what makes this two-liner a crash rather than a shutdown).
    page_device_->Crash();
    CrashLog(std::nullopt);
    TearDown();
}

void SimInstance::CrashLog(std::optional<std::uint64_t> keep_bytes) {
    const std::uint64_t first_before = log_device_->first_segment();
    if (keep_bytes.has_value()) {
        log_device_->Crash(*keep_bytes);
    } else {
        log_device_->Crash();
    }
    // A crash between a detach and its reclaim brings the detached segments
    // back (BC-S4): counted, so a run can say it reached that window.
    if (log_device_->first_segment() < first_before) ++crashes_reviving_segments_;
}

void SimInstance::CrashWithLogPrefix(std::uint64_t keep_bytes) {
    // H2: the same power cut, with the log cut **inside** its unsynced run
    // instead of at the last `Sync()`. What that reaches which `Crash()`
    // cannot is a log whose readable prefix ends part-way through what one
    // statement wrote — an `UNDO_WRITE` durable while the `HEAP_INSERT` it
    // can undo is not, which is recovery's H1 case.
    //
    // The **page** device takes the whole crash here: between statements a
    // store has no unsynced page (BS-A9), and the page half of a power cut
    // is `CrashWithPowerCut`'s.
    page_device_->Crash();
    CrashLog(keep_bytes);
    TearDown();
}

storage::MemoryPageDevice::PowerCut SimInstance::CrashWithPowerCut(std::uint64_t keep_log_bytes,
                                                                    std::uint64_t page_seed,
                                                                    bool tear) {
    const storage::MemoryPageDevice::PowerCut cut = page_device_->CrashPersisting(page_seed, tear);
    // Classed off the bytes the torn write carried, by the store that wrote
    // them (DB-Q6): the frame itself may be freed or re-created by then.
    last_tear_imaged_ = cut.torn_written.has_value() && store_ != nullptr &&
                        store_->ImagedClass(*cut.torn, *cut.torn_written);
    CrashLog(keep_log_bytes);
    TearDown();
    return cut;
}

std::uint64_t SimInstance::UnsyncedLogBytes() const noexcept {
    return log_device_->UnsyncedBytes();
}

Status SimInstance::CleanShutdown() {
    // The dispatcher's own SYNC: log first, then the store, the same order
    // and the same code a client's SYNC runs.
    const std::string reply = Execute("SYNC");
    if (reply.rfind("OK", 0) != 0) {
        return Status::IoError("clean shutdown: SYNC answered: " + reply);
    }
    // The anchor, on the way out. `Expeditor::Serve` does this for the reason
    // this harness has to as well: a stop that syncs and publishes nothing
    // leaves the next mount re-reading every record this run wrote.
    if (Status s = RunCheckpoint(); !s.ok()) return s;
    TearDown();
    return Status::OK();
}

Status SimInstance::PersistSuperBlock() {
    // Expeditor::PersistSuperBlock's shape: encode into the resident frame,
    // then sync the store so the raised ceiling is really on the platter.
    auto page = store_->Get(server::kSuperBlockPageId);
    if (!page.ok()) return page.status();
    boot_->superblock.Encode(page.value().bytes());
    return store_->Sync();
}

Status SimInstance::Reboot() {
    if (running()) {
        return Status::InvalidArgument("Reboot() while the engine is up; Crash() or "
                                       "CleanShutdown() first");
    }
    return Boot();
}

bool SimInstance::BackupStart() {
    if (backup_.has_value() || !anchor_.has_value()) return false;
    const wal::Lsn d = anchor_->durable_redo_start();
    if (d == 0) return false;
    OpenBackup open;
    open.image.backup_id = 1;
    open.image.start = d;
    std::array<std::byte, wal::kBackupMarkPayloadSize> payload{};
    (void)wal::EncodeBackupMark(payload, {open.image.backup_id, d});
    if (!wal_->Append({wal::RecordType::kBackupBegin, wal::kNoTxnId, kInvalidPageId, 0}, payload)
             .ok()) {
        return false;
    }
    open.start_capacity = page_device_->page_capacity();
    open.image.data.resize(static_cast<std::size_t>(open.start_capacity) * kPageSize);
    backup_.emplace(std::move(open));
    return true;
}

namespace {

// Reads `[first, end)` of `device` into `data`, growing it as needed.
Status CopyDevicePages(storage::PageDevice& device, std::uint32_t first, std::uint32_t end,
                       std::vector<std::byte>& data) {
    if (end <= first) return Status::OK();
    if (data.size() < static_cast<std::size_t>(end) * kPageSize) {
        data.resize(static_cast<std::size_t>(end) * kPageSize);
    }
    return device.ReadPageRunFenced(
        first, end - first,
        std::span<std::byte>(data.data() + static_cast<std::size_t>(first) * kPageSize,
                             static_cast<std::size_t>(end - first) * kPageSize));
}

}  // namespace

Status SimInstance::BackupCopy(std::uint32_t pages) {
    if (!backup_.has_value()) return Status::OK();
    const std::uint32_t end = std::min(backup_->start_capacity, backup_->copied + pages);
    if (Status s = CopyDevicePages(*page_device_, backup_->copied, end, backup_->image.data);
        !s.ok()) {
        return s;
    }
    backup_->copied = end;
    return Status::OK();
}

StatusOr<SimBackupImage> SimInstance::BackupStop() {
    if (!backup_.has_value()) return Status::InvalidArgument("no backup is open");
    SimBackupImage& image = backup_->image;
    // The rest of the copy and the tail the device grew, before the stop.
    const std::uint32_t capacity = page_device_->page_capacity();
    if (Status s = CopyDevicePages(*page_device_, backup_->copied, capacity, image.data); !s.ok()) {
        return s;
    }
    std::array<std::byte, wal::kBackupMarkPayloadSize> payload{};
    (void)wal::EncodeBackupMark(payload, {image.backup_id, image.start});
    auto ended = wal_->AppendAndSeal(
        {wal::RecordType::kBackupEnd, wal::kNoTxnId, kInvalidPageId, 0}, payload);
    if (!ended.ok()) return ended.status();
    image.stop = ended.value() + wal::EncodedRecordSize(payload.size());
    if (Status s = wal_->SyncAll(); !s.ok()) return s;
    // The maps after the stop (census §3 item 1), from memory, as STOP
    // takes them: never written to this instance's device.
    for (const storage::DevicePageStore::MapImage& map : store_->MapImages()) {
        if (map.page_id >= capacity) continue;
        std::memcpy(image.data.data() + static_cast<std::size_t>(map.page_id) * kPageSize,
                    map.bytes.data(), kPageSize);
    }
    image.pages = capacity;
    image.data.resize(static_cast<std::size_t>(capacity) * kPageSize);
    // The window's log, as STOP's worker copies it.
    const std::uint64_t size = log_device_->segment_size();
    image.first_segment = image.start / size;
    for (std::uint64_t seg = image.first_segment; seg <= (image.stop - 1) / size; ++seg) {
        std::vector<std::byte> bytes(size);
        if (Status s = log_device_->ReadAt(seg, 0, bytes); !s.ok()) return s;
        image.segments.push_back(std::move(bytes));
    }
    SimBackupImage taken = std::move(image);
    backup_.reset();  // the pin goes with it
    return taken;
}

StatusOr<std::unique_ptr<wal::MemoryLogDevice>> LogDeviceOf(
    std::uint64_t segment_size, std::uint64_t first,
    const std::vector<std::vector<std::byte>>& segments) {
    auto created = wal::MemoryLogDevice::Create(segment_size);
    if (!created.ok()) return created.status();
    wal::MemoryLogDevice& log = *created.value();
    // Numbered from 0, as the device numbers them; the ones below the first
    // are created empty and detached, so the live run begins at it.
    for (std::uint64_t seg = 0; seg < first + segments.size(); ++seg) {
        if (Status s = log.CreateSegment(seg); !s.ok()) return s;
        if (seg < first) continue;
        if (Status s = log.WriteAt(seg, 0, segments[seg - first]); !s.ok()) return s;
    }
    if (Status s = log.Sync(); !s.ok()) return s;
    if (first > 0) {
        if (Status s = log.DetachBelow(first); !s.ok()) return s;
        if (Status s = log.ReclaimDetached(); !s.ok()) return s;
    }
    return created;
}

StatusOr<std::unique_ptr<storage::MemoryPageDevice>> LayOutBackup(
    const SimInstanceOptions& options, const SimBackupImage& image) {
    auto device = storage::MemoryPageDevice::Create(options.extent_pages, options.initial_pages);
    if (!device.ok()) return device.status();
    if (Status s = device.value()->EnsureCapacity(image.pages); !s.ok()) return s;
    if (Status s = device.value()->WritePageRun(0, image.pages, image.data); !s.ok()) return s;
    if (Status s = device.value()->Sync(); !s.ok()) return s;
    // `LayOutRestore`'s preparation; the mount's discard is `Boot`'s, as
    // at every mount (`restore.hpp`).
    if (Status s = server::PrepareRestoredVolume(*device.value(),
                                                 {image.start, image.stop, image.backup_id});
        !s.ok()) {
        return s;
    }
    return device;
}

StatusOr<std::unique_ptr<SimInstance>> SimInstance::CreateFromBackup(Options options,
                                                                     const SimBackupImage& image) {
    auto pages = LayOutBackup(options, image);
    if (!pages.ok()) return pages.status();
    auto log = LogDeviceOf(options.wal_segment_bytes, image.first_segment, image.segments);
    if (!log.ok()) return log.status();
    return CreateOverDevices(options, std::move(pages.value()), std::move(log.value()));
}

std::unique_ptr<SimInstance> SimInstance::OverDevices(
    Options options, std::unique_ptr<storage::MemoryPageDevice> pages,
    std::unique_ptr<wal::MemoryLogDevice> log) {
    std::unique_ptr<SimInstance> instance(new SimInstance());
    instance->options_ = options;
    instance->page_device_ = std::move(pages);
    instance->log_device_ = std::move(log);
    return instance;
}

StatusOr<std::unique_ptr<SimInstance>> SimInstance::CreateOverDevices(
    Options options, std::unique_ptr<storage::MemoryPageDevice> pages,
    std::unique_ptr<wal::MemoryLogDevice> log) {
    auto instance = OverDevices(options, std::move(pages), std::move(log));
    if (Status s = instance->Boot(); !s.ok()) return s;
    return instance;
}

std::string SimInstance::Execute(std::string_view sql) {
    return dispatcher_->Dispatch(sql, &session_).response;
}

}  // namespace kds::sim
