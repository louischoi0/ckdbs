#pragma once

// AV-S1: the deterministic two-core rig
// (`instructions/v3.0.0/workorder-av-two-core-rig.md`).
//
// Two `CoreRuntime`s over **one** `DevicePageStore`, **one** WAL stream,
// **one** `InstanceVisibility` and **one** `WakerTable` - the arrangement
// `Expeditor::Open`/`Start` wires at `cores = 2`, and since AM-S2 step 3 the
// only arrangement a mountable volume has (AV-R2). Both reactors run on
// their own threads through `CoreRuntime::Run()`, production's own body,
// and the one cross-core primitive between them is `WakerTable::Kick`,
// reached through a `SimWakerTable` that logs every kick and holds it until
// the cell advances the tick (AV-R1's mark: the seam is the table).
//
// **What is deterministic, and what is not** (AV-R3): the delay each kick
// draws is a pure function of `(seed, dst, tick)`, so what a kick costs in
// ticks reproduces from the seed; which kicks happen, and at which tick, is
// the two threads' interleaving, which nothing reproduces - the peer's own
// anchor send is a kick the cell never asked for. A cell that needs a state
// reached first reaches it by a barrier - an atomic the task flips, or the
// scheduler's cross-thread-safe `idle_blocks()` - and reads the kick log
// per destination.
//
// **Core 0 is a `CoreRuntime` here and an `Expeditor` in production.** The
// AV-S0 read (the order's §8 table) lists what that leaves out; what it
// leaves in is everything `CoreRuntime::Open` and the wake registry wire for
// every core, so what the rig exercises is production's code - and since
// AT-S10d that includes no transport, the ring having retired. The two
// things a
// core-0 runtime lacked and this rig needed are landed in the runtime
// rather than worked around here: it persists page 0 when it carves an id
// block, and its reactor takes a `SchedulerConfig`.
//
// **Nothing here depends on machinery AW-S1b deleted** (AV-R4): no lease,
// no fault grant, no claim by stamp. Two runtimes over a shared store need
// none of it.
//
// ---- Threading -------------------------------------------------------------
//
// The rig's own thread builds everything, then `Start()` hands each runtime
// to its worker and touches it no more, but for the two things
// `core_runtime.hpp` names as safe from another thread - `Stop()` and a
// kick - which is how `Stop()` here ends both reactors. A cell that wants a
// task parked on a reactor submits it **before** `Start()`; after it, a
// task reaches a reactor only the way production's do, by shared state and
// a kick - `Post()`, whose inbox a pump task on each reactor drains into its
// own scheduler. A `Submit()` from the cell's thread after `Start()` races
// the reactor's own queue (TSan, BS-S1).
//
// **Teardown is `Expeditor`'s order**: join both reactors, then quiesce the
// WAL writer's kick (`WalManager::StopKicking`), and only then destroy a
// runtime - the writer thread kicks through `sim_` and lives until `wal_`
// is reset, after both cores.

#include <array>
#include <atomic>
#include <chrono>
#include <filesystem>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

#include <unistd.h>

#include "kds/base/status.hpp"
#include "kds/bootstrap/bootstrap.hpp"
#include "kds/catalog/well_known.hpp"
#include "kds/sched/clock.hpp"
#include "kds/sched/coro.hpp"
#include "kds/sched/sim_waker_table.hpp"
#include "kds/sched/unit_stamps.hpp"
#include "kds/server/core_runtime.hpp"
#include "kds/stats/cabin_store.hpp"
#include "kds/server/superblock.hpp"
#include "kds/server/superblock_checkpoint_anchor.hpp"
#include "kds/storage/device_page_store.hpp"
#include "kds/storage/file_page_device.hpp"
#include "kds/storage/memory_page_device.hpp"
#include "kds/storage/varheap_reuse.hpp"
#include "kds/txn/instance_visibility.hpp"
#include "kds/txn/lock_table.hpp"
#include "kds/wal/file_log_device.hpp"
#include "kds/wal/manager.hpp"

namespace kds::server {

// **A log device whose `Sync` can be held** (BA-S1c), for a cell that needs
// a commit paused inside its `fdatasync`. Everything else forwards. The
// stream syncs its device outside its latch (`WalStream::Sync`), so a held
// sync blocks only the thread that asked for it - a `strict` committer on
// its own reactor, or the writer thread - and every other core still
// appends, until one rolls a segment: the roll syncs through the same gate
// under the stream latch, so a held sync then blocks every appender.
class GatedLogDevice final : public wal::LogDevice {
public:
    explicit GatedLogDevice(wal::LogDevice& inner) : inner_(inner) {}

    // While held, every `Sync` waits; `parked()` counts the ones waiting.
    void Hold() noexcept { held_.store(true, std::memory_order_release); }
    void Release() noexcept { held_.store(false, std::memory_order_release); }
    int parked() const noexcept { return parked_.load(std::memory_order_acquire); }
    // Every `Sync` from here on fails, after any hold: a device that loses
    // its sync, which fail-stops the log.
    void FailSyncs() noexcept { fail_.store(true, std::memory_order_release); }

    std::uint64_t segment_size() const noexcept override { return inner_.segment_size(); }
    std::uint64_t first_segment() const noexcept override { return inner_.first_segment(); }
    std::uint64_t end_segment() const noexcept override { return inner_.end_segment(); }
    Status CreateSegment(std::uint64_t segment_no,
                         std::span<const std::byte> header = {}) override {
        return inner_.CreateSegment(segment_no, header);
    }
    Status WriteAt(std::uint64_t segment_no, std::uint64_t offset,
                   std::span<const std::byte> in) override {
        return inner_.WriteAt(segment_no, offset, in);
    }
    Status ReadAt(std::uint64_t segment_no, std::uint64_t offset,
                  std::span<std::byte> out) override {
        return inner_.ReadAt(segment_no, offset, out);
    }
    Status DetachBelow(std::uint64_t segment_no) override {
        return inner_.DetachBelow(segment_no);
    }
    Status ReclaimDetached() override { return inner_.ReclaimDetached(); }
    std::uint64_t segments_removed() const noexcept override {
        return inner_.segments_removed();
    }
    Status Sync() override {
        if (held_.load(std::memory_order_acquire)) {
            parked_.fetch_add(1, std::memory_order_acq_rel);
            while (held_.load(std::memory_order_acquire)) {
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
            parked_.fetch_sub(1, std::memory_order_acq_rel);
        }
        if (fail_.load(std::memory_order_acquire)) return Status::IoError("gated sync failed");
        return inner_.Sync();
    }

private:
    wal::LogDevice& inner_;
    std::atomic<bool> fail_{false};
    std::atomic<bool> held_{false};
    std::atomic<int> parked_{0};
};

class TwoCoreRig {
public:
    struct Options {
        // The kick's delay and seed (`sim_waker_table.hpp`). Zero delay is
        // the production path with a log line in front of it.
        sched::SimWakerConfig wake;
        // Both reactors' idle block. Long by default, so a reactor that
        // times out instead of waking fails a cell rather than passing it
        // slowly; a cell about block expiry sets it short.
        int max_idle_block_ms = 5000;
        // The peer's `system` tick (the idle burn, AN-R13). Off by default
        // so an idle reactor's block is the whole block; a cell that wants
        // production's tick turns it on.
        sched::MonoTimeNs wal_drain_interval_ns = 0;
        // **A volume a crash can be taken of** (AT-S21). Off, the pages
        // live in a `MemoryPageDevice` as they always have. On, they live
        // in `kds.db` in the rig's directory, beside the log in `wal/` -
        // `Expeditor::Open`'s layout for `data_file` and `wal_dir` - so
        // `Snapshot()` can copy what a crash would leave and
        // a cell can bring the copy up through production's mount
        // (`Expeditor::Open`; `insert_log_crash_rig_test.cpp`'s `Mount`).
        bool file_backed = false;
        // The rig's directory, when a cell names one - and then the cell's to
        // remove, not the rig's; empty, a fresh one under the system temp
        // dir the rig removes. Named by a death test's child, stopped
        // mid-statement, so the parent can mount what it left
        // (`bad_alloc_death_test.cpp`).
        std::filesystem::path dir;
        // **The stream's syncs through a `GatedLogDevice`** (BA-S1c), which
        // `log_gate()` then holds and releases.
        bool gated_log_sync = false;
        // The log's segment size (BC-S1): small, so a run crosses rolls.
        std::uint64_t wal_segment_bytes = wal::kDefaultSegmentSize;
        // **Both cores checkpoint into page 0's fold** (BC-S1): core 0 is
        // handed a checkpointer as `Expeditor` holds one, and both publish
        // into one `SuperBlockCheckpointAnchor` under the superblock latch -
        // production's anchor, where the default rig's peer publishes into
        // an in-memory stand-in and core 0 publishes nothing.
        bool fold_anchor = false;
        // **And the fold's durable advances recycle the log** (BC-S3), as
        // `Expeditor` wires it. Off by default, so a cell that compares a
        // recovery reading below the anchor still has the segments to read.
        bool recycle = false;
        // The pool's capacity. Roomy by default, so nothing a cell touches is
        // evicted; a cell about a page that is not resident (DE) sets it
        // small and writes its load back as it goes.
        std::size_t buffer_pool_frames = 4096;
        // **The instance's start stamps** (BTREE-AB-001 Q5 (a')), as
        // `Expeditor` wires them: both reactors publish their units' and
        // transactions' words, and core 0's dispatcher stamps an unlink. With
        // them the instance's queue of superseded values
        // (`txn/owed_values.hpp`), on both cores' managers, and its emptied
        // var-heap pages (`storage/varheap_reuse.hpp`), on the store.
        bool unit_stamps = false;
    };

    static StatusOr<std::unique_ptr<TwoCoreRig>> Open() { return Open(Options{}); }
    static StatusOr<std::unique_ptr<TwoCoreRig>> Open(Options options) {
        auto rig = std::unique_ptr<TwoCoreRig>(new TwoCoreRig(options));
        if (Status s = rig->Build(); !s.ok()) return s;
        return rig;
    }

    TwoCoreRig(const TwoCoreRig&) = delete;
    TwoCoreRig& operator=(const TwoCoreRig&) = delete;

    ~TwoCoreRig() {
        Stop();
        // **The writer stops kicking before either runtime goes**, whether
        // or not the rig was started (`Build` sets the registry): it kicks
        // from its own thread through `sim_` into the real table, and a
        // kick in flight would read the entry `~Scheduler` unregisters or
        // wake a `Waker` being destroyed (`WalManager::StopKicking`).
        if (wal_ != nullptr) wal_->StopKicking();
        // The runtimes first, each as its own core (`~CoreRuntime` takes the
        // guard), and the peer before core 0 for the reason `Expeditor`
        // drops peers ahead of its own stack: a peer borrows the stream,
        // the pool and the visibility that core 0's side of this rig owns.
        cores_[1].reset();
        cores_[0].reset();
        // The log closes before its directory goes - the writer thread joins
        // in `~WalManager` - and the rest follows in reverse declaration
        // order: the sim table, the real table, the visibility, the store,
        // the device.
        wal_.reset();
        log_device_.reset();
        // A directory the cell named is the cell's to remove.
        if (options_.dir.empty()) {
            std::error_code ec;
            std::filesystem::remove_all(dir_, ec);
        }
    }

    CoreRuntime& core(std::uint32_t id) noexcept { return *cores_[id]; }

    // **What a crash at this instant would leave** (AT-S21), for a
    // `file_backed` rig: the log flushed - not synced, a flushed record is
    // in the file, which is what a kill leaves of it - and then the data
    // file and the log directory copied to `to`. The pages are whatever the
    // store has written back so far and nothing else: nothing here syncs
    // the pool, so a dirty frame is lost exactly as a crash loses it.
    //
    // `flush_log = false` takes the crash before the flush: the log file
    // holds only what the writer had already put there.
    Status Snapshot(const std::filesystem::path& to, bool flush_log = true) {
        if (!options_.file_backed) {
            return Status::InvalidArgument("a snapshot needs a file_backed rig");
        }
        if (flush_log) {
            if (Status s = wal_->Flush(); !s.ok()) return s;
        }
        std::error_code ec;
        std::filesystem::create_directories(to, ec);
        if (ec) return Status::IoError("snapshot: " + ec.message());
        std::filesystem::copy_file(dir_ / "kds.db", to / "kds.db",
                                   std::filesystem::copy_options::overwrite_existing, ec);
        if (ec) return Status::IoError("snapshot: " + ec.message());
        std::filesystem::copy(dir_ / "wal", to / "wal",
                              std::filesystem::copy_options::recursive |
                                  std::filesystem::copy_options::overwrite_existing,
                              ec);
        if (ec) return Status::IoError("snapshot: " + ec.message());
        return Status::OK();
    }
    storage::DevicePageStore& store() noexcept { return *store_; }
    // `Options::unit_stamps`' instance; null when it is off.
    sched::UnitStamps* unit_stamps() noexcept {
        return unit_stamps_.has_value() ? &*unit_stamps_ : nullptr;
    }
    txn::OwedValues* owed_values() noexcept {
        return owed_values_.has_value() ? &*owed_values_ : nullptr;
    }
    varheap::PageReuse* varheap_reuse() noexcept {
        return varheap_reuse_.has_value() ? &*varheap_reuse_ : nullptr;
    }
    // The volume's device, and - unless the rig is file-backed - the memory
    // device it is, for a cell that sets its modes.
    storage::PageDevice& device() noexcept { return *device_; }
    storage::MemoryPageDevice* memory_device() noexcept {
        return options_.file_backed ? nullptr
                                    : static_cast<storage::MemoryPageDevice*>(device_.get());
    }
    // The instance's one stream and its device: what a cell checkpoints
    // into, and what a mount's scan reads back.
    wal::WalManager& wal() noexcept { return *wal_; }
    wal::FileLogDevice& log_device() noexcept { return *log_device_; }
    // The fold page 0 holds, on a `fold_anchor` rig: what a mount of a
    // crash image taken now would start its recovery from.
    WalAnchorFields folded_anchor() {
        LatchGuard hold(&superblock_latch_);
        return boot_->superblock.wal_anchor(0);
    }
    // The anchor a `fold_anchor` rig's checkpoints publish into, for a cell that
    // runs a `wal::Checkpointer` of its own over a target it scripts.
    wal::CheckpointAnchor& checkpoint_anchor() noexcept { return *fold_anchor_; }
    // Engaged only on a `gated_log_sync` rig.
    GatedLogDevice& log_gate() noexcept { return *log_gate_; }
    sched::SimWakerTable& wake() noexcept { return *sim_; }
    // The real table under the sim: what was actually written, and the
    // registry a teardown kicks through.
    sched::WakerTable& wakers() noexcept { return *wakers_; }
    // The instance's lock table (AO-S5), the one both runtimes' managers
    // release into, kicking through the sim.
    txn::LockTable& locks() noexcept { return *locks_; }
    // The instance's visibility state, both cores' one.
    txn::InstanceVisibility& visibility() noexcept { return *visibility_; }

    // Both reactors on their own threads, production's `Run()`. The pumps
    // go first, once: a restarted rig keeps the ones it has.
    void Start() {
        if (started_) return;
        started_ = true;
        for (std::uint32_t id = 0; id < 2; ++id) {
            if (!pumped_) {
                sched::TaskPtr pump = sched::MakeCoroTask(
                    sched::SchedulingGroup::kForeground,
                    Pump(cores_[id]->scheduler(), inboxes_[id]));
                // A host, as `TcpServer::Host` is: it never ends, so as a
                // unit it would hold its core's start-stamp word for good.
                pump->set_unit(false);
                cores_[id]->scheduler().Submit(std::move(pump));
            }
            threads_[id] = std::thread([core = cores_[id].get()] { core->Run(); });
        }
        pumped_ = true;
    }

    // A task for core `id`'s reactor from any thread, started or not: into
    // its inbox, then a kick. The pump submits it on the reactor's thread.
    void Post(std::uint32_t id, sched::TaskPtr task) {
        {
            std::lock_guard<std::mutex> guard(inboxes_[id].mu);
            inboxes_[id].tasks.push_back(std::move(task));
        }
        wakers_->Kick(id);
    }

    // Flag, then kick - through the **real** table, so a teardown never
    // waits on the cell to advance the sim's tick - then join. `Expeditor::
    // BroadcastShutdown`'s shape, and the same two calls `core_runtime.hpp`
    // admits from another thread.
    void Stop() {
        if (!started_) return;
        for (std::uint32_t id = 0; id < 2; ++id) {
            cores_[id]->scheduler().Stop();
            wakers_->Kick(id);
        }
        for (auto& thread : threads_) {
            if (thread.joinable()) thread.join();
        }
        started_ = false;
    }

private:
    explicit TwoCoreRig(Options options) : options_(options) {}

    struct Inbox {
        std::mutex mu;
        std::vector<sched::TaskPtr> tasks;
    };

    // Never finishes: `Stop()` ends the reactor around it.
    static sched::Coro Pump(sched::Scheduler& scheduler, Inbox& inbox) {
        std::function<bool()> ready = [&inbox] {
            std::lock_guard<std::mutex> guard(inbox.mu);
            return !inbox.tasks.empty();
        };
        for (;;) {
            {
                // The core's own reactor runs strict (CJ WE04, I2): the pump's
                // idle wait is background idle time.
                sched::WaitScope idle(stats::WaitEvent::kIdleBackground);
                co_await sched::WaitUntil{&ready};
            }
            std::vector<sched::TaskPtr> taken;
            {
                std::lock_guard<std::mutex> guard(inbox.mu);
                taken.swap(inbox.tasks);
            }
            for (sched::TaskPtr& task : taken) scheduler.Submit(std::move(task));
        }
    }

    // `Expeditor::PersistTrxIdCeiling`'s shape over the bootstrap image:
    // the encode under the superblock latch, page 0's persist outside it.
    Status PersistSuperBlock() {
        {
            LatchGuard hold(&superblock_latch_);
            auto page = store_->Get(server::kSuperBlockPageId);
            if (!page.ok()) return page.status();
            boot_->superblock.Encode(page.value().bytes());
        }
        // Page 0 alone, as `Expeditor::PersistTrxIdCeiling` persists it
        // (BA-S13).
        return store_->PersistPage(server::kSuperBlockPageId);
    }

    Status Build() {
        static std::atomic<int> counter{0};
        dir_ = !options_.dir.empty()
                   ? options_.dir
                   : std::filesystem::temp_directory_path() /
                         ("kds_two_core_rig_" + std::to_string(::getpid()) + "_" +
                          std::to_string(counter.fetch_add(1)));
        std::filesystem::create_directories(dir_);

        // ---- The volume: `Expeditor::Open`'s stack, over memory --------
        // (or over `kds.db`, when a cell will take a crash of it).
        if (options_.file_backed) {
            auto device = storage::FilePageDevice::Open((dir_ / "kds.db").string());
            if (!device.ok()) return device.status();
            device_ = std::move(device.value());
        } else {
            auto device = storage::MemoryPageDevice::Create(/*extent_pages=*/64);
            if (!device.ok()) return device.status();
            device_ = std::move(device.value());
        }
        auto store = storage::DevicePageStore::Open(
            *device_, ::kds::storage::FrameCapacity{options_.buffer_pool_frames}, kFirstUserPageId);
        if (!store.ok()) return store.status();
        store_ = std::move(store.value());
        // EV3's floor, `Expeditor::Open`'s one install site.
        store_->SetResidentLimit(kFirstUserPageId);

        auto boot = bootstrap::BootstrapDatabase(*store_, /*now_unix_seconds=*/1000,
                                                 storage::kDefaultInlineCellWidth,
                                                 /*cores=*/2, /*log=*/nullptr);
        if (!boot.ok()) return boot.status();
        boot_.emplace(std::move(boot.value()));
        if (Status s = store_->Sync(); !s.ok()) return s;

        // The instance's one stream, its writer, and the gate (AR0 M0).
        std::filesystem::create_directories(dir_ / "wal");
        auto log_device = wal::FileLogDevice::Open(kds::kUnnamedVolumeId, (dir_ / "wal").string(), /*core_id=*/0,
                                                   options_.wal_segment_bytes);
        if (!log_device.ok()) return log_device.status();
        log_device_ = std::move(log_device.value());
        wal::LogDevice* stream_device = log_device_.get();
        if (options_.gated_log_sync) {
            log_gate_.emplace(*log_device_);
            stream_device = &*log_gate_;
        }
        wal::WalManagerConfig wal_config;
        wal_config.shared_stream = true;
        auto wal = wal::WalManager::Open(stream_device, clock_, /*core_id=*/0, wal_config);
        if (!wal.ok()) return wal.status();
        wal_ = std::move(wal.value());
        wal_->StartWriter();
        store_->SetWalGate(wal_.get());
        // The page latch and the pinner count, from the core count (AM-S1,
        // AM-S2): the store is shared, so this is the one arming site.
        store_->SetLatchArmed(true, /*concurrent_pinners=*/2);
        // The instance's visibility state (AN-R1), one for both cores.
        visibility_.emplace();

        // ---- The fan-out: `Expeditor::Start`'s, minus the listeners -----
        wakers_.emplace(/*core_count=*/2);
        sim_.emplace(*wakers_, options_.wake);
        // The instance's lock table (AO-S5), `Expeditor::Open`'s, kicking
        // through the sim (AU-S2) - so a decide's wake to a waiter on the
        // other core is logged and held like any other kick.
        auto locks = txn::LockTable::Create(/*core_count=*/2);
        if (!locks.ok()) return locks.status();
        locks_ = std::move(locks.value());
        locks_->SetWakeRegistry(&*sim_);
        // And a commit marker's lift kicks a statement parked on the ceiling
        // (BA-R1c), through the same sim.
        visibility_->SetWakeRegistry(&*sim_);
        // BA-R4 part 1, as `Expeditor` wires it: the writer kicks a core
        // whose committer parked on a durability point.
        wal_->SetWakeRegistry(&*sim_);

        if (options_.fold_anchor) {
            fold_anchor_.emplace(boot_->superblock, *store_);
            fold_anchor_->SetLatch(&superblock_latch_);
            if (options_.recycle) {
                // Recycling as `Expeditor` wires it (BC-R5).
                fold_anchor_->SetRecycler(
                    [wal = wal_.get()](wal::Lsn redo_start, bool tried) {
                        return wal->RecycleBelow(redo_start, tried);
                    });
            }
        }

        if (options_.unit_stamps) unit_stamps_.emplace(/*cores=*/2);
        if (options_.unit_stamps) owed_values_.emplace(/*cores=*/2);
        if (options_.unit_stamps) {
            varheap_reuse_.emplace(/*cores=*/2);
            store_->SetVarHeapReuse(&*varheap_reuse_);
        }
        for (std::uint32_t id = 0; id < 2; ++id) {
            CoreRuntime::Config config;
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
            config.instance_words = &words_;  // CT6: one set for both cores
            // **The instance's Cabin store** (AT-S7), as `Expeditor` hands
            // it: both cores observe into one and serve from one, which is
            // production's shape and the thing a rig that built two would
            // stop being able to see.
            config.cabins_store = &cabins_;
            config.assertions = &assertions_;
            // The instance's index usage counts (DF-S3), as `Expeditor`
            // hands them: one store both cores' reads fold into.
            config.optimizer.index_stats = &index_stats_;
            // And the instance's access statistics (DA-R6), on the same terms.
            config.optimizer.access_stats = &access_stats_;
            // The peer's checkpointer publishes into an anchor, as
            // `Expeditor`'s peers do (AT-S8); a rig never remounts, so an
            // in-memory one stands in for page 0. Core 0's is `Expeditor`'s
            // in production and a rig has none.
            if (options_.fold_anchor) {
                config.checkpoint_anchor = &*fold_anchor_;
                config.checkpoint_gate = &checkpoint_gate_;
            } else if (id != 0) {
                config.checkpoint_anchor = &peer_anchor_;
                config.checkpoint_gate = &checkpoint_gate_;
            }
            // The instance's transaction-id ceiling (AT-S10b), as
            // `Expeditor` hands it: both cores carve from the bootstrap
            // image under one latch and persist page 0 through the store.
            config.trx_id_ceiling = {&boot_->superblock, &superblock_latch_,
                                     [this] { return PersistSuperBlock(); }};
            config.wal_drain_interval_ns = options_.wal_drain_interval_ns;
            config.scheduler.max_idle_block_ms = options_.max_idle_block_ms;
            if (unit_stamps_.has_value()) config.unit_stamps = &*unit_stamps_;
            if (owed_values_.has_value()) config.owed_values = &*owed_values_;
            auto core = CoreRuntime::Open(config, *device_, clock_, /*log=*/nullptr);
            if (!core.ok()) return core.status();
            cores_[id] = std::move(core.value());
            cores_[id]->dispatcher().SetHeapSpace(&heap_space_);
            // Core 0's dispatcher alone stamps an unlink, as `Expeditor`'s.
            if (id == 0 && unit_stamps_.has_value()) {
                cores_[id]->dispatcher().SetUnitStamps(&*unit_stamps_);
            }
            // The registry, through the sim, so this reactor can be kicked
            // and the kick is logged.
            if (Status s = cores_[id]->scheduler().AttachWakerTable(&*sim_, id); !s.ok()) {
                return s;
            }
        }

        // **Core 0's two id-lease grant handlers stood here** until AT-S10b,
        // with a first transaction-id block carved for the peer: both cores
        // carve their own windows from one ceiling now.
        return Status::OK();
    }

    Options options_;
    std::filesystem::path dir_;
    sched::SystemClock clock_;
    stats::IndexStats index_stats_;  // outlives both cores' dispatchers
    stats::AccessStats access_stats_;  // the same
    std::unique_ptr<storage::PageDevice> device_;
    std::unique_ptr<storage::DevicePageStore> store_;
    std::optional<bootstrap::BootstrapResult> boot_;
    std::unique_ptr<wal::FileLogDevice> log_device_;
    std::optional<GatedLogDevice> log_gate_;
    std::unique_ptr<wal::WalManager> wal_;
    std::optional<txn::InstanceVisibility> visibility_;
    std::optional<sched::WakerTable> wakers_;
    std::optional<sched::SimWakerTable> sim_;
    stats::CabinStore cabins_;
    exec::HeapSpace heap_space_;
    std::unique_ptr<txn::LockTable> locks_;
    catalog::InstanceWords words_;                 // CT6: one set for both cores
    wal::InMemoryCheckpointAnchor peer_anchor_;    // AT-S8: page 0's stand-in
    std::optional<SuperBlockCheckpointAnchor> fold_anchor_;  // BC-S1: page 0's own
    wal::CheckpointGate checkpoint_gate_;          // AT-S8: one for both cores
    exec::AssertionEnforcer assertions_{/*shared=*/true};  // AT-S5d: one for both cores
    Latch superblock_latch_{LatchKind::kSuperblock};  // AT-S10b: the one ceiling both cores carve from
    std::array<std::thread, 2> threads_;
    std::optional<sched::UnitStamps> unit_stamps_;  // `Options::unit_stamps`
    std::optional<txn::OwedValues> owed_values_;    // `Options::unit_stamps`
    std::optional<varheap::PageReuse> varheap_reuse_;  // `Options::unit_stamps`
    // Before the runtimes, which hold the pumps that read them.
    std::array<Inbox, 2> inboxes_;
    // Last, so they die first: every runtime borrows everything above.
    std::array<std::unique_ptr<CoreRuntime>, 2> cores_;
    bool started_ = false;
    bool pumped_ = false;
};

// ---- What every cell on the rig needs, beside the rig --------------------

// Spins until `pred` holds or `limit` passes; the value is whether it held.
template <typename Pred>
bool Within(std::chrono::milliseconds limit, Pred pred) {
    const auto deadline = std::chrono::steady_clock::now() + limit;
    while (!pred()) {
        if (std::chrono::steady_clock::now() >= deadline) return pred();
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    return true;
}

// A cell's own barrier across cores: kick `core` through the **real** table
// until `pred` holds. Repeated rather than once, because a single kick is
// best-effort by the registry's own contract - a reactor between its last
// look and its flag raise skips it and sleeps the whole block - and a
// barrier that lost that race would fail the cell for the mechanism's
// accepted cost. The real table rather than the sim's, so no barrier
// depends on a tick nobody advances and none lands in the log the cells
// read; what the barrier's kicks do reach is the destination's
// `wakes_received()`, so a cell asserting on that takes a baseline after
// its last barrier.
template <typename Pred>
bool KickUntil(TwoCoreRig& rig, std::uint32_t core, Pred pred,
               std::chrono::milliseconds limit = std::chrono::milliseconds(2000)) {
    const auto deadline = std::chrono::steady_clock::now() + limit;
    while (!pred()) {
        if (std::chrono::steady_clock::now() >= deadline) return pred();
        rig.wakers().Kick(core);
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    return true;
}

// The kicks the log holds for one destination. **The engine's own kicks are
// in the log too** - a lock-table decide and a stop kick through the same
// table - so a cell reads the log per destination rather than assuming it
// holds only what the cell asked for.
inline std::vector<sched::SimWakerTable::Record> KicksTo(TwoCoreRig& rig, std::uint32_t dst) {
    std::vector<sched::SimWakerTable::Record> to;
    for (const sched::SimWakerTable::Record& r : rig.wake().log()) {
        if (r.dst == dst) to.push_back(r);
    }
    return to;
}

}  // namespace kds::server
