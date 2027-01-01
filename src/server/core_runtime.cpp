#include "kds/server/core_runtime.hpp"

#include "kds/base/current_core.hpp"

#include <algorithm>
#include <cstring>
#include <string>
#include <utility>


#include "kds/exec/assertion_catalog.hpp"
#include "kds/exec/catalog_spills.hpp"
#include "kds/exec/step_vm.hpp"
#include "kds/sched/epoll_io_backend.hpp"
#include "kds/sched/wait_state.hpp"
#include "kds/server/mount_recovery.hpp"
#include "kds/storage/page_header.hpp"

namespace kds::server {

// The header states the rule. `DiscardTasks` below destroys every unfinished
// `CoroTask` and the frame it owns while `txn_manager_`, `catalog_` and
// `store_` are still standing, which is what those frames' locals need.
//
// **The listener goes first** (PW5): `~TcpServer`'s `Detach()` unregisters
// the listening fd and every client fd from the reactor, so it runs before
// the body touches the scheduler - the same sequence core 0's teardown has
// (`Expeditor` detaches its listener before its scheduler goes).
CoreRuntime::~CoreRuntime() {
    // **This runs as this core, wherever it is called from** (AM-S2 step 3).
    // The Expeditor calls this on a peer from *core 0's* thread on the way
    // down, and the work below takes page latches and asks the store for
    // the caller's WAL gate, both keyed by `CurrentCore()`.
    const CurrentCoreGuard as_this_core(core_id());
    listener_.reset();
    // **Queued statements go while what they borrow is still here**
    // (BA-S15): `scheduler_` is declared above every borrower and so
    // destroyed after them, and a `SELECT` between slices - or any statement
    // parked on a wait - holds a frame whose destructors reach the
    // dispatcher, the catalog and the transaction manager.
    scheduler_->DiscardTasks();
    // **The WAL gate slot goes back before `wal_` does** (BA-S1): the shared
    // store outlives this runtime. Only this runtime's own gate is cleared.
    if (owned_store_ == nullptr && store_ != nullptr && wal_ != nullptr) {
        store_->ClearCoreWalGate(core_id(), wal_.get());
    }
    // R6-2's cross-owner participant rollback retired (AT-S6); its history
    // is at cf889b63. A transaction is one core's, whole, and ends with its session.
    // The dispatcher's view of the reactor is nulled by hand: the header's
    // teardown argument is that a member destructor may reach back, and a
    // stale reactor pointer is exactly what that argument forbids. Nothing
    // below dispatches today, so this is the contract rather than a live
    // fix.
    if (dispatcher_.has_value()) {
        dispatcher_->set_scheduler_view(nullptr);
    }
    // No `scheduler_.reset()` here: `scheduler_` is declared above every
    // borrower, so reverse-order destruction drops each of them first. The
    // hand-nulled borrows above are for members declared *below* the
    // dispatcher, which reverse order takes first.
}

StatusOr<std::unique_ptr<CoreRuntime>> CoreRuntime::Open(Config config,
                                                         storage::PageDevice& device,
                                                         const sched::Clock& clock, Logger* log) {
    // **Before anything else, because everything below may read it.** The
    // volume's image is required rather than optional: a `CoreRuntime` that
    // does not know what volume it is on answers a legal, silent, wrong
    // zero for every field it was not individually told about
    // (`core_runtime.hpp`'s `Config::superblock`).
    if (config.superblock == nullptr) {
        return Status::InvalidArgument(
            "CoreRuntime: core " + std::to_string(config.core_id) +
            " was given no superblock; a core cannot be opened without the volume's image");
    }
    // And the instance's transaction-id ceiling (AT-S10b), for the same
    // reason: a core that carved from a ceiling of its own would issue ids
    // another core issues too.
    if (config.trx_id_ceiling.superblock == nullptr) {
        return Status::InvalidArgument(
            "CoreRuntime: core " + std::to_string(config.core_id) +
            " was given no transaction-id ceiling; two cores carving from two would issue one "
            "id twice");
    }

    // **This whole pass acts as the core it is opening** (AM-S2 step 3,
    // `base/current_core.hpp`). `Open` runs on the *startup* thread, not on
    // this core's reactor thread, and takes page latches; declaring the
    // identity keeps the page latch's owner field exact rather than a
    // default 0.
    const CurrentCoreGuard as_this_core(config.core_id);

    auto runtime = std::unique_ptr<CoreRuntime>(new CoreRuntime(config, log));
    // The whole decoded image, not a field of it. `anchor` stays on the
    // config: it is a selection over the image - the fold's slot 0 - not a
    // gap in it.
    runtime->superblock_ = *config.superblock;

    // Each core gets its own epoll instance. Sharing one would be shared
    // mutable state between cores (workplan guideline 1) and would also
    // defeat the point: a reactor blocks in *its* backend, and one backend
    // means one core can wake for another's event.
    auto backend = sched::EpollIoBackend::Create();
    if (!backend.ok()) return backend.status();
    runtime->io_backend_ = std::make_unique<sched::EpollIoBackend>(std::move(backend.value()));

    runtime->scheduler_.emplace(clock, *runtime->io_backend_, config.scheduler);
    runtime->scheduler_->SetLogger(log);
    // The ASH sampler's wait signal into the instance's collector (CJ WE13).
    runtime->scheduler_->ash().set_wait_sink(config.optimizer.signals);
    // **The reactor learns its core here**, with no registry: `RunOnce`
    // sets the thread's `CurrentCore()` from it every iteration, so a
    // reactor left at the default runs as core 0 - re-entering core 0's
    // exclusive page latches and taking core 0's WAL gate. The instance's
    // `AttachWakerTable` sets it again with the same id, and a runtime that
    // never gets one keeps this.
    if (Status s = runtime->scheduler_->AttachWakerTable(nullptr, config.core_id); !s.ok()) {
        return s;
    }
    runtime->scheduler_->AttachUnitStamps(config.unit_stamps, config.core_id);

    // **The instance's one stream** (AR0 M0, AL-S1c; AM-S4(d)). This core
    // opens no log device: it appends through core 0's stream under its
    // latch and asks the writer for every sync, keeping `fdatasync` off this
    // reactor. A volume with more than one stream does not mount.
    if (config.shared_stream == nullptr || config.shared_writer == nullptr) {
        // A peer with no stream to attach to would silently open one of
        // its own and write records nobody replays.
        return Status::InvalidArgument(
            "core " + std::to_string(config.core_id) +
            ": this database has one WAL stream, but no stream and writer were handed to "
            "this core to attach to");
    }
    auto wal =
        wal::WalManager::Attach(config.shared_stream, config.shared_writer, clock, config.core_id);
    if (!wal.ok()) return wal.status();
    runtime->wal_ = std::move(wal.value());
    runtime->wal_->SetLogger(log);

    // **The instance's one pool, or this core's own** (AM-S2 step 3). A
    // shared store arrives already opened, logged, gated, budgeted and
    // armed by `Expeditor` - core 0 did all of it before any peer existed -
    // so a peer that borrows one applies none of those again. Applying them
    // would not be redundant, it would be wrong: `SetWalGate` would swap the
    // default gate every core without its own asks.
    //
    // **A peer does set its own WAL gate** (BA-S1, `device_page_store.hpp`'s
    // "Which gate"), before its first writeback - the completion checkpoint
    // below - and `~CoreRuntime` takes it back. Core 0 keeps the store's
    // default, which a core-0 runtime (the rig's, the fixtures') leaves as
    // production has it.
    //
    // The unshared arm is a fixture's: its own store over the device,
    // allocating from the free map above the system range.
    if (config.shared_store != nullptr) {
        runtime->store_ = config.shared_store;
        if (config.core_id != 0) {
            if (Status s = runtime->store_->SetCoreWalGate(config.core_id, runtime->wal_.get());
                !s.ok()) {
                return s;
            }
        }
    } else {
        auto store = storage::DevicePageStore::Open(
            device, storage::FrameCapacity{config.buffer_pool_frames}, kFirstUserPageId);
        if (!store.ok()) return store.status();
        runtime->owned_store_ = std::move(store.value());
        runtime->store_ = runtime->owned_store_.get();
        runtime->store_->SetLogger(log);
        runtime->store_->SetWalGate(runtime->wal_.get());
    }

    // **This core's recovery** (RV1/RV2, server/mount_recovery.hpp) - which
    // on a peer is nothing: one stream, recovered whole by core 0's mount
    // before this core is built (below).
    //
    // The undo log is built here for a reason of its own: recovery's undo phase
    // writes through it, and the rest of the transaction stack must not exist
    // yet, because `TrxIdSequence` caches the transaction ceiling at
    // construction (txn/trx_id.hpp).
    //
    // The page latch (AM-S1): armed from the instance's core count, after
    // the `CurrentCoreGuard` above so the owner field the word records is
    // this core's; `core_count > 1` alone, as the WAL's own arming predicate
    // is. At one core the word is never touched (device_page_store.hpp,
    // "The page latch"). The core count also scales `kPinCeiling`'s debug
    // bound, since `live_pins_` counts every thread reaching the store
    // (AM-S2). Only an owned store is armed here: core 0 armed a shared one
    // with the same two numbers when it opened it.
    if (runtime->owned_store_ != nullptr) {
        runtime->store_->SetLatchArmed(config.core_count > 1, config.core_count);
    }
    runtime->undo_log_.emplace(*runtime->store_, &*runtime->wal_);
    // Timed, as core 0's is (`Expeditor::Open` passes its clock): `SHOW META`
    // prints the whole RC09 block only when `timings.timed` says a clock was
    // there, so an untimed recovery here would silently drop the phase
    // numbers *and* the completion checkpoint's, which the end of `Open` times.
    //
    // **Under one stream a peer recovers nothing** (AR0 M0, AL-R5): core 0
    // recovered the one log whole before this core was built, and a second
    // pass would redo redone pages and undo rolled-back losers. The report
    // stays zeroed, but timed: this core still measures the completion
    // checkpoint at the end of `Open`.
    runtime->recovery_.timings.timed = true;
    // Says why the numbers below it are zero: this core did not scan,
    // rather than scanning and finding nothing.
    runtime->recovery_.ran = false;
    if (log != nullptr && log->enabled(LogLevel::kInfo)) {
        log->Info("recovery", "core " + std::to_string(config.core_id) +
                                  ": one stream, so core 0's mount pass covered this core's "
                                  "records; nothing recovered here");
    }

    // **No completion checkpoint here** (RC08): it runs at the end of `Open`,
    // once the dispatcher whose assertion registry it may snapshot exists,
    // and only on a runtime handed the instance's anchor (AT-S8). Core 0's
    // own runs in Expeditor::Open.
    // **The system range, and nothing else**: the residency floor. A store
    // the Expeditor built already carries it - `SetResidentLimit` is where
    // that store gets it - so this is the arm for a `CoreRuntime` opened
    // directly on a device, which is a test fixture rather than a server.
    if (runtime->owned_store_ != nullptr) {
        runtime->store_->SetResidentLimit(kFirstUserPageId);
    }

    // This core's catalog: every core writes the catalog's pages since
    // AT-S5 and asks the instance's schema word at its task boundaries
    // (AT-S2), so the memo here is this core's cache of shared rows.
    runtime->catalog_.emplace(*runtime->store_, config.inline_cell_width);
    runtime->catalog_->SetLogger(log);
    runtime->catalog_->SetInstanceWords(config.instance_words);  // CT6
    // Every core's catalog writes are logged (RV3), on every core since
    // AT-S5.
    runtime->catalog_->SetWal(runtime->wal_.get());

    // The transaction stack. **Every core carves its own transaction-id
    // window from the instance's ceiling since AT-S10b** - the superblock,
    // latch and persist it was handed (`Config::trx_id_ceiling`) - and
    // issues row ids through the catalog's direct path, as core 0 always
    // has.
    runtime->trx_ids_.emplace(*config.trx_id_ceiling.superblock, config.trx_id_ceiling.persist);
    runtime->trx_ids_->SetLatch(config.trx_id_ceiling.latch);
    runtime->trx_ids_->SetStagedPersist(config.trx_id_ceiling.staged);
    runtime->trx_ids_->SetLead(config.trx_id_ceiling.lead);
    // The undo log is already built - recovery wrote its compensations
    // through it above, before this stack existed.
    // The lock table: the instance's when handed one (AO-S5), else this
    // runtime's own at one core. Settled before the manager, which releases
    // borrows and wait-for edges at a decide (AO-R6).
    if (config.locks != nullptr) {
        runtime->locks_ = config.locks;
    } else if (config.core_count == 1) {
        auto locks = txn::LockTable::Create(/*core_count=*/1);
        if (!locks.ok()) return locks.status();
        runtime->owned_locks_ = std::move(locks.value());
        runtime->locks_ = runtime->owned_locks_.get();
    }
    runtime->txn_manager_.emplace(*runtime->trx_ids_, *runtime->undo_log_, *runtime->store_,
                                  &*runtime->wal_, config.visibility, config.core_id,
                                  runtime->locks_);
    // The schema word a catalog-writing decide moves before its borrows go
    // (AT-S5e): the same word this core's catalog asks at its boundaries.
    runtime->txn_manager_->SetSchemaWord(
        config.instance_words != nullptr ? &config.instance_words->schema_word : nullptr);
    runtime->txn_manager_->SetUnitStamps(config.unit_stamps);
    runtime->txn_manager_->SetOwedValues(config.owed_values);

    // **The instance's Cabin store where one was handed** (AT-S7); this
    // core's own only where nobody did, which is a fixture.
    runtime->cabins_ = config.cabins_store;
    if (config.cabins && runtime->cabins_ == nullptr) {
        runtime->cabin_store_.emplace(config.cabin_limits);
    }
    // **Waystone records here too** (AT-S7): every core writes catalog
    // pages. Built before the dispatcher, which borrows it.
    if (config.waystone_recording) {
        runtime->trail_recorder_.emplace(*runtime->catalog_, *runtime->store_, &clock);
    }
    runtime->dispatcher_.emplace(
        runtime->superblock_, *runtime->catalog_, *runtime->store_, log, &clock,
        &*runtime->wal_, config.durability, config.budget,
        runtime->trail_recorder_ ? &*runtime->trail_recorder_ : nullptr, config.waystone_replay,
        // **The instance's switch, on every core** (AT-S7).
        config.access_statistics,
        runtime->cabins(), &*runtime->txn_manager_,
        config.isolation, config.core_id);
    // Core 0's statement limits, the ones `Expeditor::Open` sets on its own
    // dispatcher (AT-S8; `Config::statement_limits` says what went wrong
    // without them).
    runtime->dispatcher_->set_statement_limits(config.statement_limits);
    runtime->dispatcher_->set_optimizer_surface(config.optimizer);
    runtime->dispatcher_->set_connection_limits(config.connection_limits);
    // This core's mount, for its `SHOW META` recovery block (RC09's field
    // list, docs/spec/client-manual.md) - `Expeditor::Open`'s wiring, per core
    // since PW3b. `recovery_` is declared above the dispatcher and outlives it.
    runtime->dispatcher_->set_recovery(&runtime->recovery_);
    // The lock-wait fault net, copied from core 0's config (R6-5), so a
    // writer waiting on this core is bounded by the instance's one value.
    runtime->dispatcher_->set_lock_wait_fault_net_ns(config.lock_wait_fault_net_ns);
    // The wait-for graph and the admission it gates, on every core (AO-S4b).
    runtime->dispatcher_->set_locks(runtime->locks_);
    // And the instance's assertion registry (AT-S5d), on the same terms: one
    // directory per assertion is what makes a write on this core checked
    // against the rows every other core admitted. Null leaves the
    // dispatcher its own, a fixture's shape.
    runtime->dispatcher_->set_assertions(config.assertions);
    // `SHOW META`'s group-accounting block on this core (sched.md §4). Set
    // on every core, peer or not: the accounting question is about a
    // reactor, and every core runs one. Set on the startup thread, before
    // this runtime's worker exists, so the reactor-local read rule holds.
    // `~CoreRuntime` nulls the view by hand before members are destroyed.
    runtime->dispatcher_->set_scheduler_view(&*runtime->scheduler_);
    // The catalog's one-writer rule, `PeerDdlRefused`, `SetCatalogReadOnly`
    // and the access batch retired (AT-S5, AT-S7); their history is at cf889b63.

    // **Assertion enforcement at mount** (RC07). Here rather than beside
    // `RecoverCoreAtMount` above for `Expeditor::Open`'s reason - the
    // registry lives on the dispatcher, which did not exist yet - and still
    // before the listener binds, so no statement is accepted against an
    // unenforcing constraint.
    //
    // The fault-right self-grant retired with CC7's fault rights (AW-S1b);
    // its history is at cf889b63. One frame table serves every core, so a
    // peer reading a declaration's var-heap page finds the frame core 0
    // wrote and needs no right to it.

    // **The assertion resume is the registry's, not the core's** (AT-S5d).
    // Handed the instance's registry, this core resumes nothing: core 0's
    // mount filled it before any peer was built, for every relation, and a
    // second resume would adopt every directory twice.
    //
    // A runtime with a registry of its own - a fixture - resumes into it
    // exactly as core 0 does, from `redo_start_lsn` rather than
    // `checkpoint_lsn`: the scan must begin at or before the first
    // `ASSERT_SNAPSHOT` any core wrote after its own `CHECKPOINT_BEGIN`,
    // and the anchor's fold bounds only `redo_start_lsn` below every one of
    // them. Widening the scan is safe - the pass folds `ASSERT_*` records
    // after whatever base it finds, and `DedupeEntryLinkage` exists for
    // that overlap.
    if (config.assertions == nullptr) {
        runtime->recovery_ = ResumeAssertionsAfterRecovery(
            *runtime->catalog_, *runtime->store_,
            // **The stream's device.** This core opened none, so there is
            // no `log_device_` to ask; the stream answers core 0's, which
            // it is attached to (`core_runtime.hpp`).
            *runtime->wal_->stream()->device(),
            // **The stream's core, which is never this core**: the scanner
            // validates every segment header against the id it is given.
            // Literal 0: there is one stream and it is core 0's.
            /*stream_core=*/0, config.anchor.redo_start_lsn, runtime->dispatcher_->assertions(),
            runtime->recovery_, log);
    }

    // **This core's checkpointer** (PW3), built wherever the runtime is handed
    // the instance's anchor (AT-S8), which it publishes into directly
    // (`Expeditor`'s `SuperBlockCheckpointAnchor`).
    if (config.checkpoint_anchor != nullptr) {
        runtime->checkpoint_target_.emplace(*runtime->store_);
        runtime->checkpointer_.emplace(
            *runtime->wal_, *runtime->checkpoint_target_, *runtime->txn_manager_,
            *config.checkpoint_anchor,
            config.checkpointer);
        runtime->checkpointer_->SetLogger(log);
        // AS6a's snapshot source - **only for a registry this runtime owns**
        // (AT-S5d). The instance's registry is snapshotted by core 0's
        // checkpoints alone: two cores snapshotting it would put two runs of
        // the same assertions into the one stream, and nothing orders them -
        // each `CHECKPOINT_BEGIN` is appended outside the registry's latch,
        // so the runs can land back to back, and recovery reads the second
        // run's first record while the first run's base is still open (a
        // duplicate group id, a failed pass, and every asserted relation
        // refusing writes for the mount, `assertion_recover.cpp`). A
        // runtime with its own registry - a fixture - snapshots it.
        wal::AssertionSnapshotSource* snapshot_source =
            config.assertions == nullptr ? &runtime->dispatcher_->assertions()
                                         : config.assertion_snapshot_source;
        runtime->checkpointer_->SetAssertionSource(snapshot_source);
        // WAL-AI-001: whether an assertion is declared is the instance
        // registry's to say, on every core; and this core's log word.
        runtime->checkpointer_->SetAssertionPresence(&runtime->dispatcher_->assertions());
        runtime->txn_manager_->SetLogFloor(config.checkpoint_anchor->TxnFloorSlot(config.core_id));
        if (config.pending_leaves) runtime->checkpointer_->SetPendingLeavesSource(config.pending_leaves);

        // **The completion checkpoint** (RC08): an anchor past everything
        // the mount replayed, so the next crash scans from here. On the
        // startup thread, before any worker exists, so it needs no gate.
        // Through the helper core 0 uses rather than `Checkpoint()`: it
        // carries the empty active table (the fact here), the Info line
        // that is this core's evidence its mount bounded the next crash,
        // and the context that names which checkpoint aborted the mount.
        if (Status s = CheckpointAfterRecovery(
                config.core_id, *runtime->wal_, *runtime->checkpoint_target_,
                *config.checkpoint_anchor, log, &runtime->scheduler_->clock(),
                &runtime->recovery_.checkpoint_ns, snapshot_source);
            !s.ok()) {
            return s;
        }
    }

    if (log != nullptr && log->enabled(LogLevel::kDebug)) {
        log->Debug("core", "core " + std::to_string(config.core_id) +
                               " ready: wal stream, page store, catalog, dispatcher");
    }
    return runtime;
}

void CoreRuntime::Run() {
    // As this core, wherever called from - see `~CoreRuntime` (AM-S2 step 3).
    const CurrentCoreGuard as_this_core(core_id());
    BeginTurns();
    scheduler_->Run();
    EndTurns();
}

void CoreRuntime::BeginTurns() {
    // The `system`-group cadences, per core: the WAL drain below and the
    // checkpoint tick further down.
    auto drain = [this]() -> bool {
        // The bool is for the post-task hook below, and through it for the
        // idle policy: **a tick that had a commit staged did work that a
        // parked statement is waiting on**, and a reactor told otherwise
        // would sleep between the staging and the wake-up, putting the
        // drain interval on every commit (Scheduler::SetPostTaskHook).
        // Read before the drain, which is what clears it.
        // Not once the writer kicks a parked committer (BA-R4 part 1,
        // `WalManager::StagedCommitIsWork`).
        Status drained;
        const bool work = wal_->DrainForIdlePolicy(&drained);
        if (!drained.ok() && log_ != nullptr && log_->enabled(LogLevel::kError)) {
            log_->Error("wal", "core " + std::to_string(config_.core_id) +
                                   ": drain failed: " + drained.message());
        }
        return work;
    };

    // **After every iteration's tasks**, which is what makes group commit a
    // group: a statement stages its commit and parks, every other runnable
    // statement does the same, and this syncs once for all of them. The
    // timer below still exists for the D3 loss-window bound, which is about
    // a core with nothing running rather than about a waiting commit.
    scheduler_->SetPostTaskHook(drain);

    if (config_.wal_drain_interval_ns > 0) {
        scheduler_->SubmitEvery(config_.wal_drain_interval_ns, drain);
    }

    // **The idle burn rides the drain tick** (AN-R13), on every core but 0,
    // whose tick is `Expeditor`'s. A burn is a carve here like any other,
    // so it needs nothing from core 0. R6-2's lifetime-ceiling sweep, which
    // rode here too, retired with 2PC (AT-S6); its history is at cf889b63.
    if (config_.core_id != 0 && config_.wal_drain_interval_ns > 0) {
        scheduler_->SubmitEvery(config_.wal_drain_interval_ns,
                                [this] {
                                    (void)txn_manager_->MaybeBurnIdleBlock();
                                    txn_manager_->CarveAheadIfLow();
                                    dispatcher_->TickColumnGather(*scheduler_);
                                });
    }

    // The `system`-group checkpoint cadence of wal.md §11, per core since
    // PW3 (a peer with none left the anchor unadvanced). A no-op where
    // `checkpointer_` is unset.
    //
    // **In phase with every other core** (DH-Q10 (a)): the run is the
    // instance's, one a period (`wal::CheckpointGate`), so every core asks
    // at each period and the gate's rotation gives the turn to the core
    // whose last run is oldest. The stagger AT-S8 put here spread the
    // cores' runs over the period, which is `cores` runs a period; the
    // starvation it answered - the same core winning every tick - is the
    // rotation's to prevent since BI-S2.
    if (checkpointer_.has_value() && config_.checkpoint_interval_ns > 0) {
        // Submits the run as a task and returns (BI-R1).
        scheduler_->SubmitEvery(config_.checkpoint_interval_ns, [this] {
            checkpointer_->SubmitRun(*scheduler_, config_.checkpoint_gate, config_.core_id);
        });
        // The volume check (WAL-AH-001-Q8 (a)), in phase on every core as
        // the cadence's tick: the gate's rotation gives the run to the core
        // in turn.
        if (config_.checkpoint_volume_check_ns > 0) {
            scheduler_->SubmitEvery(config_.checkpoint_volume_check_ns, [this] {
                checkpointer_->SubmitRunIfLogDue(*scheduler_, config_.checkpoint_gate,
                                                 config_.core_id);
            });
        }
    }

    // Per core, on the thread that will run the statements - the audit's
    // counters are core-local (exec/step_vm.cpp), so installing it once on
    // the startup thread would leave every worker unguarded. Its pin half
    // counts this thread's pins, so a core borrowing core 0's pool is
    // audited whole too.
    exec::InstallSuspendAudit();
    // I2 (CJ WE04): a suspension outside every `WaitScope` aborts a debug
    // build on this thread.
    sched::BindWaitContext(config_.core_id);
    sched::SetStrictWaitScopes(true);

    if (log_ != nullptr && log_->enabled(LogLevel::kInfo)) {
        log_->Info("core", "core " + std::to_string(config_.core_id) + " reactor running");
    }
}

void CoreRuntime::EndTurns() {
    sched::SetStrictWaitScopes(false);
    exec::UninstallSuspendAudit();
    if (log_ != nullptr && log_->enabled(LogLevel::kInfo)) {
        log_->Info("core", "core " + std::to_string(config_.core_id) + " reactor stopped");
    }
}

bool CoreRuntime::Turn() {
    // This thread is this core for the turn, and what it was again after
    // it: the two per-thread words a server's reactor thread sets once
    // (`CurrentCore`, the wait context's core slot) are pointed here, so
    // one thread can turn several cores in turn. The wait binding stays the
    // last turned core's between turns; it carries statistics only.
    const CurrentCoreGuard as_this_core(core_id());
    sched::BindWaitContext(core_id());
    return scheduler_->RunOnce();
}

Status CoreRuntime::Checkpoint() {
    // As this core, wherever called from - see `~CoreRuntime` (AM-S2 step 3).
    const CurrentCoreGuard as_this_core(core_id());

    // Nothing to do on a core that has no checkpointer: core 0, whose one
    // lives on `Expeditor`, and any runtime handed no anchor.
    if (!checkpointer_.has_value()) return Status::OK();
    return checkpointer_->RunGated(config_.checkpoint_gate, config_.core_id);
}

void CoreRuntime::AbandonCheckpoint() noexcept {
    if (checkpointer_.has_value()) checkpointer_->Abandon();
}

Status CoreRuntime::ShutdownCheckpoint() {
    // As this core, wherever called from - see `~CoreRuntime` (AM-S2 step 3).
    const CurrentCoreGuard as_this_core(core_id());

    // Pages first, and unconditionally: the flush is this core's own work
    // and wants no checkpointer, while only the publish below does. The
    // header says why the order matters.
    if (Status s = store_->Sync(); !s.ok()) return s;
    return Checkpoint();
}

Status CoreRuntime::ListenAndAttach(std::uint16_t port, const TcpServer::ClientSetup& setup,
                                    const std::string& address) {
    // As this core, wherever called from - see `~CoreRuntime` (AM-S2 step 3).
    const CurrentCoreGuard as_this_core(core_id());
    auto listener = TcpServer::Listen(port, /*reuse_port=*/true, address);
    if (!listener.ok()) return listener.status();
    if (Status s = AttachListener(std::move(listener.value()), setup); !s.ok()) return s;
    if (log_ != nullptr && log_->enabled(LogLevel::kInfo)) {
        log_->Info("core", "core " + std::to_string(config_.core_id) +
                               " listening on port " + std::to_string(port) +
                               " (SO_REUSEPORT)");
    }
    return Status::OK();
}

Status CoreRuntime::HostHandedConnections(ConnectionHandoff& handoff,
                                          const TcpServer::ClientSetup& setup) {
    // As this core, wherever called from - see `~CoreRuntime` (AM-S2 step 3).
    const CurrentCoreGuard as_this_core(core_id());
    if (Status s = AttachListener(TcpServer::Hosting(), setup); !s.ok()) return s;
    if (Status s = listener_->Host(handoff, config_.core_id); !s.ok()) {
        listener_.reset();
        return s;
    }
    if (log_ != nullptr && log_->enabled(LogLevel::kInfo)) {
        log_->Info("core", "core " + std::to_string(config_.core_id) +
                               " runs the connections core 0 hands it (no SO_REUSEPORT)");
    }
    return Status::OK();
}

Status CoreRuntime::AcceptMoves(ConnectionHandoff& handoff, TransactionPlacer* placer) {
    if (!listener_.has_value()) {
        return Status::InvalidArgument("CoreRuntime::AcceptMoves before a listener is attached");
    }
    const CurrentCoreGuard as_this_core(core_id());
    listener_->set_mover(&handoff, placer);
    return listener_->Host(handoff, config_.core_id);
}

Status CoreRuntime::AttachListener(TcpServer server, const TcpServer::ClientSetup& setup) {
    listener_.emplace(std::move(server));
    listener_->Configure(setup);
    if (Status s = listener_->Attach(*scheduler_, *dispatcher_, log_); !s.ok()) {
        listener_.reset();
        return s;
    }
    // STOP accepted on this core must stop the *instance*, not this
    // reactor: a stopped peer's socket would keep receiving a kernel share
    // of new connections nobody drains. So it routes,
    // through the instance's hook, straight to core 0's stop flag - atomic
    // since AU-S3 - plus a kick to end the block it is sitting in; Serve's
    // ordinary tail then broadcasts shutdown to every peer, one stop path
    // whichever core the client landed on. The hook is installed by the
    // instance, so a fixture that wires a listener with no instance around
    // it simply has none and `TcpServer` falls back to stopping the reactor
    // this listener is attached to (`tcp_server.cpp`'s `scheduler_->Stop()`).
    if (instance_stop_) {
        listener_->set_stop_handler([this] { instance_stop_(); });
    }
    return Status::OK();
}

Status CoreRuntime::Sync() {
    // As this core, wherever called from - see `~CoreRuntime` (AM-S2 step 3).
    const CurrentCoreGuard as_this_core(core_id());
    return wal_->SyncAll();
}

}  // namespace kds::server
