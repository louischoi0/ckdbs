#include "sim/mc_instance.hpp"

#include <utility>

#include "kds/base/current_core.hpp"
#include "kds/catalog/catalog.hpp"
#include "kds/server/restore.hpp"
#include "kds/server/superblock.hpp"
#include "kds/storage/page_header.hpp"

namespace kds::sim {

namespace {
// The catalog's creation stamp, as `SimInstance` fixes it: a seed's volume
// carries no wall-clock byte.
constexpr std::uint64_t kMountTime = 1000;
}  // namespace

StatusOr<std::unique_ptr<McInstance>> McInstance::Create(McOptions options) {
    std::unique_ptr<McInstance> instance(new McInstance());
    instance->options_ = options;

    auto page_device = storage::MemoryPageDevice::Create(/*extent_pages=*/64, /*initial_pages=*/64);
    if (!page_device.ok()) return page_device.status();
    instance->page_device_ = std::move(page_device.value());

    auto log_device = wal::MemoryLogDevice::Create(options.wal_segment_bytes);
    if (!log_device.ok()) return log_device.status();
    instance->log_device_ = std::move(log_device.value());

    if (Status s = instance->Boot(options.cores); !s.ok()) {
        instance->TearDown();
        return s;
    }
    return instance;
}

McInstance::~McInstance() { TearDown(); }

Status McInstance::Boot(std::uint32_t cores) {
    if (cores == 0) return Status::InvalidArgument("McInstance: cores must be at least 1");
    // The mount is core 0's, on the startup thread (`current_core.hpp`).
    const CurrentCoreGuard as_core_zero(0);

    // ---- The stream and the store: `Expeditor::Open`'s stack --------------
    // The device's open (P1), and the mount's policy for the pool.
    log_device_->BeginRun(options_.pool_bodies && cores > 1 ? wal::BodyPool::kOn
                                                            : wal::BodyPool::kOff);
    wal::WalManagerConfig wal_config;
    wal_config.shared_stream = true;
    auto wal = wal::WalManager::Open(log_device_.get(), clock_, /*core_id=*/0, wal_config);
    if (!wal.ok()) return wal.status();
    wal_ = std::move(wal.value());
    // The writer with no thread (EC-Q3 (a)): its passes are `StepWriter()`'s.
    wal_->StartWriter(wal::WalWriter::Threading::kManual);

    auto store = storage::DevicePageStore::Open(
        *page_device_, storage::FrameCapacity{options_.buffer_pool_frames},
        server::kFirstUserPageId);
    if (!store.ok()) return store.status();
    store_ = std::move(store.value());
    store_->SetWalGate(wal_.get());
    store_->SetResidentLimit(server::kFirstUserPageId);
    // A failed data-file sync stops the instance (BI-Q3 (a)), as the log's
    // fail-stop does.
    store_->data_sync().SetFailureHandler(
        [this](const Status& failure) { (void)wal_->stream()->FailStop(failure); });
    // The page latch and the pinner count, from the core count: the store is
    // shared, so this is the one arming site.
    store_->SetLatchArmed(cores > 1, cores);

    auto boot = bootstrap::BootstrapDatabase(*store_, kMountTime,
                                             storage::kDefaultInlineCellWidth, cores,
                                             /*log=*/nullptr);
    if (!boot.ok()) return boot.status();
    boot_.emplace(std::move(boot.value()));
    boot_->catalog.SetWal(wal_.get());
    const server::WalAnchorFields mount_anchor = boot_->superblock.wal_anchor(0);

    // ---- Recovery, where the expeditor runs it ----------------------------
    undo_.emplace(*store_, wal_.get());
    {
        const storage::DrainOnPressure mount_drain(*store_);  // BE-Q11
        auto recovered = server::RecoverCoreAtMount(/*core_id=*/0, mount_anchor, *log_device_,
                                                    *store_, *undo_, wal_.get(), /*log=*/nullptr,
                                                    /*clock=*/nullptr);
        if (!recovered.ok()) return recovered.status();
        recovery_ = recovered.value();
        boot_->catalog.DropCache();
        if (recovery_.next_trx_id > boot_->superblock.next_trx_id()) {
            if (Status s = boot_->superblock.SetNextTrxId(recovery_.next_trx_id); !s.ok()) {
                return s;
            }
            if (Status s = PersistSuperBlock(); !s.ok()) return s;
        }
        if (Status s = server::DiscardAdvisoryState(boot_->catalog, /*waystone_recording=*/false,
                                                    store_.get());
            !s.ok()) {
            return s;
        }
    }

    // ---- The instance's shared state --------------------------------------
    visibility_.emplace(/*shared=*/cores > 1);
    assertions_.emplace(/*shared=*/cores > 1);
    recovery_ = server::ResumeAssertionsAfterRecovery(
        boot_->catalog, *store_, *log_device_, /*stream_core=*/0, mount_anchor.redo_start_lsn,
        *assertions_, recovery_, /*log=*/nullptr);

    anchor_.emplace(boot_->superblock, *store_);
    anchor_->SetLatch(&superblock_latch_);
    anchor_->SetRecycler([wal = wal_.get()](wal::Lsn redo_start, bool tried) {
        return wal->RecycleBelow(redo_start, tried);
    });
    counted_.emplace(*anchor_);
    gate_.emplace();
    // The harness's base (`McOptions::checkpoint_skip_log_percent`).
    gate_->SetIdleSkip(options_.checkpoint_skip_log_percent, wal_->segment_size(),
                       static_cast<std::uint64_t>(options_.checkpoint_interval_ns));
    if (cores > 1 && options_.checkpoint_interval_ns > 0) {
        gate_->SetRotation(static_cast<std::uint64_t>(options_.checkpoint_interval_ns));
    }

    wakers_.emplace(cores);
    auto locks = txn::LockTable::Create(cores);
    if (!locks.ok()) return locks.status();
    locks_ = std::move(locks.value());
    locks_->SetWakeRegistry(&*wakers_);
    visibility_->SetWakeRegistry(&*wakers_);
    wal_->SetWakeRegistry(&*wakers_);
    cabins_.emplace();
    index_stats_.emplace();
    access_stats_.emplace();
    words_.emplace();
    heap_space_.emplace();
    if (options_.reclaim) {
        unit_stamps_.emplace(cores);
        owed_values_.emplace(cores);
        varheap_reuse_.emplace(cores);
        store_->SetVarHeapReuse(&*varheap_reuse_);
        quiet_stamps_.assign(cores, 0);
        epochs_.emplace(cores);
        retire_queue_.emplace();
        // The leaves the mount found pending: listed before the completion
        // checkpoints, whose begin records name them, and freed by a tick.
        for (const wal::CheckpointPendingLeaf& leaf : recovery_.pending_leaves) {
            retire_queue_->Pend(
                exec::RetireQueue::PendingLeaf{0, leaf.page_id, leaf.unlink_lsn, 0, 0},
                /*unlinked=*/false);
        }
    }

    // ---- The cores: `Expeditor::Start`'s fan-out, minus the listeners -----
    for (std::uint32_t id = 0; id < cores; ++id) {
        server::CoreRuntime::Config config;
        config.core_id = id;
        config.superblock = &boot_->superblock;
        config.core_count = boot_->superblock.core_count();
        config.inline_cell_width = boot_->superblock.inline_cell_width();
        config.anchor = boot_->superblock.wal_anchor(0);
        config.shared_store = store_.get();
        config.shared_stream = wal_->stream();
        config.shared_writer = wal_->writer();
        config.visibility = &*visibility_;
        config.locks = locks_.get();
        config.instance_words = &*words_;
        config.cabins_store = &*cabins_;
        config.assertions = &*assertions_;
        // Core 0's checkpoints name the assertions, as `Expeditor`'s do.
        config.assertion_snapshot_source = id == 0 ? &*assertions_ : nullptr;
        config.optimizer.index_stats = &*index_stats_;
        config.optimizer.access_stats = &*access_stats_;
        config.checkpoint_anchor = &*counted_;
        config.checkpoint_gate = &*gate_;
        if (options_.reclaim) {
            config.unit_stamps = &*unit_stamps_;
            config.owed_values = &*owed_values_;
            config.pending_leaves = [queue = &*retire_queue_] {
                std::vector<wal::CheckpointPendingLeaf> out;
                for (const exec::RetireQueue::PendingLeaf& leaf : queue->PendingLeaves()) {
                    out.push_back(wal::CheckpointPendingLeaf{leaf.page, leaf.unlink_lsn});
                }
                return out;
            };
        }
        config.checkpoint_interval_ns = options_.checkpoint_interval_ns;
        config.wal_drain_interval_ns = options_.wal_drain_interval_ns;
        config.trx_id_ceiling = {&boot_->superblock, &superblock_latch_,
                                 [this] { return PersistSuperBlock(); }};
        // A turn never waits: the driver owns the thread.
        config.scheduler.max_idle_block_ms = 0;
        auto core = server::CoreRuntime::Open(config, *page_device_, clock_, /*log=*/nullptr);
        if (!core.ok()) return core.status();
        core.value()->dispatcher().SetHeapSpace(&*heap_space_);
        cores_.push_back(std::move(core.value()));
        if (Status s = cores_.back()->scheduler().AttachWakerTable(&*wakers_, id); !s.ok()) {
            return s;
        }
    }

    // The write fetch's image, on once the mount is done (DB-R2).
    if (Status s = catalog::RegisterUnloggedClasses(*store_); !s.ok()) return s;
    store_->EnableFetchImages(true);

    if (options_.reclaim) {
        // `Expeditor::Open`'s reclaimer, over core 0's catalog.
        reclaim_counters_.Reset();
        reclaimer_.emplace(cores_[0]->catalog(), *store_, reclaim_counters_, /*log=*/nullptr);
        reclaimer_->SetPendingLeaves(
            [queue = &*retire_queue_](catalog::Oid oid) { return queue->ClaimPagesOf(oid); });
        if (Status s = reclaimer_->CollectAtMount(recovery_.scan_end, recovery_.undone_creates,
                                                  recovery_.undo_end);
            !s.ok()) {
            return s;
        }
        for (auto& core : cores_) {
            core->dispatcher().SetStatementEpochs(&*epochs_);
            core->dispatcher().SetReclaimQueue(&*reclaimer_);
            core->dispatcher().SetRetireQueue(&*retire_queue_);
        }
        cores_[0]->dispatcher().SetUnlinkEmptiedLeaves(true);
        cores_[0]->dispatcher().SetUnitStamps(&*unit_stamps_);
        // Every heap queued for its slot release once, as a server's mount
        // does: the queue and the free slots' hints are memory only.
        auto tables = cores_[0]->catalog().ListTables();
        if (!tables.ok()) return tables.status();
        for (const catalog::SysObjectRow& object : tables.value()) {
            auto access = cores_[0]->catalog().InitTableAccess(object.oid);
            if (access.ok() && access.value()->heap()) heap_space_->NoteDead(object.oid);
        }
    }

    for (std::uint32_t id = 0; id < cores; ++id) {
        const CurrentCoreGuard as(id);
        cores_[id]->BeginTurns();
    }
    return Status::OK();
}

void McInstance::NoteQuiet(std::uint32_t core) {
    if (options_.reclaim) quiet_stamps_[core] = unit_stamps_->Now();
}

Status McInstance::ReclaimTick() {
    if (!options_.reclaim) return Status::OK();
    const CurrentCoreGuard as(0);
    auto stepped = cores_[0]->dispatcher().StepTombstoneRetire(16);
    if (!stepped.ok()) return stepped.status();
    heap_space_->SetDeadRun(options_.heap_dead_run);
    auto purged = cores_[0]->dispatcher().PurgeDeadHeapKeys();
    if (!purged.ok()) return purged.status();
    head_entries_purged_ += purged.value();
    // One page or leaf a step, so a job lies across many of the schedule's.
    if (++reclaim_ticks_ % options_.heap_release_every == 0) {
        auto released = cores_[0]->dispatcher().StepHeapRelease(1);
        if (!released.ok()) return released.status();
    }
    const wal::Lsn durable = anchor_->durable_redo_start();
    for (std::uint32_t id = 0; id < cores(); ++id) {
        unit_stamps_->PublishUnits(id, quiet_stamps_[id]);
    }
    auto freed = exec::FreePendingLeaves(*store_, *retire_queue_, &*unit_stamps_, durable, wal_.get());
    if (!freed.ok()) return freed.status();
    leaves_freed_ += freed.value().freed;
    // Once in sixteen, as `SimInstance::ReclaimStep`.
    if (++owed_asks_ % 16 == 0) {
        const std::uint64_t released = owed_values_->counters().released.values;
        const std::uint64_t set_back = varheap_reuse_->counters().set_back;
        auto owed_step = cores_[0]->dispatcher().StepOwedRelease(16);
        if (!owed_step.ok()) return owed_step.status();
        owed_released_ += owed_values_->counters().released.values - released;
        varheap_set_back_ += varheap_reuse_->counters().set_back - set_back;
    }
    const std::uint64_t owed = reclaim_counters_.pending.load();
    if (owed == 0) return Status::OK();
    if (Status s = reclaimer_->Step(durable, &*epochs_, wal_->appended_lsn()); !s.ok()) return s;
    const std::uint64_t left = reclaim_counters_.pending.load();
    if (left < owed) relations_reclaimed_ += owed - left;
    return Status::OK();
}

Status McInstance::PersistSuperBlock() {
    {
        LatchGuard hold(&superblock_latch_);
        auto page = store_->Get(server::kSuperBlockPageId);
        if (!page.ok()) return page.status();
        boot_->superblock.Encode(page.value().bytes());
    }
    return store_->PersistPage(server::kSuperBlockPageId);
}

void McInstance::TearDown() {
    // Every parked frame first, each on its own core: a frame's destructors
    // release what a statement held (a borrow, a lock wait's slot) into
    // structures the cores still own.
    for (std::uint32_t id = static_cast<std::uint32_t>(cores_.size()); id-- > 0;) {
        const CurrentCoreGuard as(id);
        cores_[id]->scheduler().DiscardTasks();
    }
    if (!cores_.empty()) {
        const CurrentCoreGuard as(0);
        cores_[0]->EndTurns();  // the thread's audit and strict scopes, once
    }
    if (wal_ != nullptr) wal_->StopKicking();
    // Peers before core 0, `Expeditor`'s order.
    while (!cores_.empty()) cores_.pop_back();
    reclaimer_.reset();
    retire_queue_.reset();
    epochs_.reset();
    unit_stamps_.reset();
    owed_values_.reset();
    if (store_ != nullptr) store_->SetVarHeapReuse(nullptr);
    if (varheap_reuse_.has_value()) {
        varheap_filled_ += varheap_reuse_->counters().slots_filled;
        varheap_handed_ += varheap_reuse_->counters().slots_handed;
    }
    varheap_reuse_.reset();
    locks_.reset();
    wakers_.reset();
    gate_.reset();
    if (counted_) {
        bounded_before_ += counted_->bounded();
        past_every_begin_before_ += counted_->past_every_begin();
    }
    counted_.reset();
    anchor_.reset();
    assertions_.reset();
    visibility_.reset();
    cabins_.reset();
    index_stats_.reset();
    access_stats_.reset();
    words_.reset();
    heap_space_.reset();
    undo_.reset();
    boot_.reset();
    store_.reset();
    wal_.reset();
}

void McInstance::TearDownWithoutPower() {
    // **The power goes first, the stack dies second, the cut is taken last.**
    // Tearing the stack down runs engine code - a parked statement's frame
    // rolls its work back as it dies - and none of it may reach a device: the
    // log refuses every operation from here, and the page device loses power
    // at its next write, which does not land. What the devices hold when the
    // caller cuts them is therefore what they held at this call.
    log_device_->LosePower();
    page_device_->LosePowerAtWrite(/*skip=*/0, [] {});
    TearDown();
}

void McInstance::Crash() {
    TearDownWithoutPower();
    page_device_->Crash();
    log_device_->Crash();
}

std::size_t McInstance::CrashCut(std::uint64_t keep_log_bytes, bool persist_pages,
                                 std::uint64_t page_seed, bool tear) {
    TearDownWithoutPower();
    std::size_t torn = 0;
    if (persist_pages) {
        // A page of an unlogged class refuses the mount torn, by contract.
        // Read off the page's type alone: the harness makes no headerless page
        // and no relation of an unlogged owner.
        storage::MemoryPageDevice::TearKept logged;
        if (tear) {
            logged = [](std::span<const std::byte, kPageSize> image) {
                return storage::IsLoggedPageType(storage::ReadPageHeader(image).page_type);
            };
        }
        torn = page_device_->CrashPersisting(page_seed, /*tear=*/false, logged).kept_torn;
    } else {
        page_device_->Crash();
    }
    log_device_->Crash(keep_log_bytes);
    return torn;
}

Status McInstance::Mount(std::uint32_t cores) {
    if (running()) return Status::InvalidArgument("McInstance::Mount on a running instance");
    recovery_ = server::MountRecovery{};
    if (Status s = Boot(cores); !s.ok()) {
        TearDown();
        return s;
    }
    return Status::OK();
}

}  // namespace kds::sim
