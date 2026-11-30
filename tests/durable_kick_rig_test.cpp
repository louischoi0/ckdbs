// **A parked committer is kicked, not polled** (BA-S7 part 1, BA-R4,
// `instructions/v3.0.0/workorder-ba-parallelism.md`), on the two-core rig.
//
// A `group` commit parks on its durability point. Before BA-S7, a peer's
// drain reported the staged commit as work, so its reactor never blocked
// and polled the watermark until the writer's sync landed (BA-S4 counted
// 2.2 billion such passes), and core 0 synced inline on its reactor. Now
// both cores hand the sync to the writer, the drain reports nothing, the
// reactor blocks, and the writer kicks it when the watermark passes.
//
// The rig's idle block is 5 s, so a commit that waited for its reactor's
// block to time out instead of a kick misses the 2 s bound every cell
// below uses.

#include "two_core_rig.hpp"

#include <atomic>
#include <chrono>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "kds/base/contention.hpp"
#include "kds/sched/coro.hpp"
#include "kds/sched/task.hpp"
#include "kds/server/session.hpp"
#include "kds/sched/clock.hpp"
#include "kds/sched/waker_table.hpp"
#include "kds/wal/durability.hpp"
#include "kds/wal/manager.hpp"
#include "kds/wal/memory_log_device.hpp"

namespace kds::server {
namespace {

using namespace std::chrono_literals;

bool StartsWith(const std::string& reply, std::string_view prefix) {
    return reply.rfind(prefix, 0) == 0;
}

struct Script {
    Session* session = nullptr;
    std::vector<std::string> lines;
    std::vector<DispatchOutcome> outs;
    std::function<bool()> go_pred;
    std::atomic<bool> go{false};
    std::atomic<std::size_t> done{0};
};

sched::Coro RunScript(CommandDispatcher& d, Script& s) {
    s.go_pred = [&s] { return s.go.load(std::memory_order_acquire); };
    {
        // A test driver standing in for a client: the reactor runs strict (CJ WE04, I2).
        sched::WaitScope rig_idle(stats::WaitEvent::kIdleClient);
        co_await sched::WaitUntil{&s.go_pred};
    }
    s.outs.resize(s.lines.size());
    for (std::size_t i = 0; i < s.lines.size(); ++i) {
        co_await d.DispatchAsync(s.lines[i], s.session, &s.outs[i]);
        s.done.store(i + 1, std::memory_order_release);
    }
    co_return Status::OK();
}

// `rows` `group` inserts on core `core`, each answered within the bound.
void GroupCommitsAreKicked(std::uint32_t core) {
    auto opened = TwoCoreRig::Open({});
    ASSERT_TRUE(opened.ok()) << opened.status().message();
    std::unique_ptr<TwoCoreRig> rig = std::move(opened.value());
    CommandDispatcher& d = rig->core(core).dispatcher();
    ASSERT_TRUE(StartsWith(d.Dispatch("CREATE TABLE t (id int64, v int64)").response, "CREATED"));
    ASSERT_TRUE(rig->wal().KicksDurableWaiters()) << "the rig wires the writer's kick";

    Session session;
    session.set_durability(wal::DurabilityClass::kGroup);
    Script script;
    script.session = &session;
    constexpr int kRows = 5;
    for (int i = 0; i < kRows; ++i) script.lines.push_back("INSERT INTO t VALUES (" + std::to_string(i) + ")");
    rig->core(core).scheduler().Submit(
        sched::MakeCoroTask(sched::SchedulingGroup::kForeground, RunScript(d, script)));
    struct StopAtExit {
        TwoCoreRig& rig;
        ~StopAtExit() { rig.Stop(); }
    } stop_at_exit{*rig};

    // One commit at a time, each inside the bound: every one parks, and
    // only a kick ends its reactor's 5 s block in time. The start is set
    // before the reactor turns, so no test kick is needed - a single one can
    // be skipped (`WakerTable::Kick`) - and every commit is woken by the
    // writer alone.
    const Contention::Snapshot before = Contention::Read();
    script.go.store(true, std::memory_order_release);
    rig->Start();
    for (int i = 0; i < kRows; ++i) {
        ASSERT_TRUE(Within(2000ms, [&] { return script.done.load() > static_cast<std::size_t>(i); }))
            << "commit " << i << " on core " << core << " was not kicked; kicks skipped "
            << rig->wakers().kicks_skipped();
        EXPECT_TRUE(StartsWith(script.outs[i].response, "INSERTED")) << script.outs[i].response;
    }
    const Contention::Snapshot after = Contention::Read();
    // Every sync was the writer's; none ran on a reactor.
    EXPECT_EQ(after.of(Tally::kSyncsInline), before.of(Tally::kSyncsInline));
    EXPECT_GE(after.of(Tally::kSyncsWriter) - before.of(Tally::kSyncsWriter),
              static_cast<std::uint64_t>(kRows));
}

TEST(DurableKickRigTest, APeersGroupCommitIsKickedByTheWriter) {
    // Red before BA-S7 only in its cost: the peer polled, answered in time.
    GroupCommitsAreKicked(1);
}

TEST(DurableKickRigTest, AnIdleReactorDoesNotSpinOnAStagedCommit) {
    // The drain no longer reports a staged commit as work: with the
    // writer's sync held at the gate, the parked commit's reactor blocks
    // rather than taking a drain pass per iteration.
    TwoCoreRig::Options options;
    options.gated_log_sync = true;
    auto opened = TwoCoreRig::Open(options);
    ASSERT_TRUE(opened.ok()) << opened.status().message();
    std::unique_ptr<TwoCoreRig> rig = std::move(opened.value());
    CommandDispatcher& d1 = rig->core(1).dispatcher();
    ASSERT_TRUE(StartsWith(d1.Dispatch("CREATE TABLE t (id int64, v int64)").response, "CREATED"));

    Session session;
    session.set_durability(wal::DurabilityClass::kGroup);
    Script script;
    script.session = &session;
    script.lines = {"INSERT INTO t VALUES (1)"};
    rig->core(1).scheduler().Submit(
        sched::MakeCoroTask(sched::SchedulingGroup::kForeground, RunScript(d1, script)));
    struct StopAtExit {
        TwoCoreRig& rig;
        ~StopAtExit() {
            rig.log_gate().Release();
            rig.Stop();
        }
    } stop_at_exit{*rig};
    rig->log_gate().Hold();
    script.go.store(true, std::memory_order_release);
    rig->Start();
    ASSERT_TRUE(Within(2000ms, [&] { return rig->log_gate().parked() >= 1; }))
        << "the writer never reached its sync";

    const std::uint64_t passes = Contention::Read().of(Tally::kDrainPassesPending);
    std::this_thread::sleep_for(300ms);
    // A spinning reactor takes a pass per iteration - hundreds of thousands
    // in 300 ms (BA-S4). A blocked one takes the post-task pass of the
    // statement that parked, and one per kick or timer at most.
    EXPECT_LT(Contention::Read().of(Tally::kDrainPassesPending) - passes, 100u);
    EXPECT_EQ(script.done.load(), 0u) << "the commit answered before its sync landed";

    rig->log_gate().Release();
    ASSERT_TRUE(Within(2000ms, [&] { return script.done.load() == 1; }))
        << "the sync landed and the parked commit was not kicked";
    EXPECT_TRUE(StartsWith(script.outs[0].response, "INSERTED")) << script.outs[0].response;
}

// **Core 0's arm** - the one rig cores never take, because both rig cores
// are attached to the stream. Under `Expeditor` core 0 owns it, and a
// `group` commit's drain on an owning manager synced inline until BA-S7.
class NullWakers final : public sched::WakeRegistry {
public:
    void Register(std::uint32_t, std::atomic<std::uint8_t>*, const sched::Waker*) override {}
    void Kick(std::uint32_t) const noexcept override {}
    std::uint64_t kicks() const noexcept override { return 0; }
};

// One `group` commit drained on an owning manager with a writer: which arm
// synced it.
void DrainOneGroupCommit(bool with_registry, std::uint64_t& inline_syncs,
                         std::uint64_t& writer_syncs) {
    auto device = wal::MemoryLogDevice::Create(wal::kDefaultSegmentSize);
    ASSERT_TRUE(device.ok()) << device.status().message();
    sched::ManualClock clock;
    // Ahead of the manager, so it outlives the writer that kicks through it.
    NullWakers wakers;
    auto opened = wal::WalManager::Open(device.value().get(), clock, /*core_id=*/0);
    ASSERT_TRUE(opened.ok()) << opened.status().message();
    wal::WalManager& wal = *opened.value();
    wal.StartWriter();
    if (with_registry) wal.SetWakeRegistry(&wakers);
    EXPECT_EQ(wal.KicksDurableWaiters(), with_registry);

    const Contention::Snapshot before = Contention::Read();
    auto lsn = wal.Commit(/*txn_id=*/7, wal::DurabilityClass::kGroup);
    ASSERT_TRUE(lsn.ok()) << lsn.status().message();
    ASSERT_TRUE(wal.DrainOnce().ok());
    ASSERT_TRUE(Within(2000ms, [&] { return wal.IsDurable(lsn.value()); }));
    const Contention::Snapshot after = Contention::Read();
    inline_syncs = after.of(Tally::kSyncsInline) - before.of(Tally::kSyncsInline);
    writer_syncs = after.of(Tally::kSyncsWriter) - before.of(Tally::kSyncsWriter);
}

TEST(DurableKickRigTest, AnOwningManagersGroupSyncIsTheWritersOnceTheWriterKicks) {
    std::uint64_t inline_syncs = 0, writer_syncs = 0;
    DrainOneGroupCommit(/*with_registry=*/true, inline_syncs, writer_syncs);
    EXPECT_EQ(inline_syncs, 0u);
    EXPECT_GE(writer_syncs, 1u);
}

TEST(DurableKickRigTest, WithNoRegistryAnOwningManagersGroupSyncStaysInline) {
    // No registry, so nothing would kick a parked committer: the drain
    // syncs inline, as before BA-S7. Every in-process rig and tool is this
    // shape; a served instance has a registry at any core count since FA-S4
    // (`GroupSyncPolicyTest`, below, for what a one-core one does with it).
    std::uint64_t inline_syncs = 0, writer_syncs = 0;
    DrainOneGroupCommit(/*with_registry=*/false, inline_syncs, writer_syncs);
    EXPECT_EQ(inline_syncs, 1u);
}

// **A kick is not leave to defer a `strict` commit** (FA-S4,
// `WalManager::KeepStrictCommitsInline`): a one-core instance takes the
// writer's kick for its `group` commits and keeps `strict` on the
// statement's stack. `DefersStrictCommits` is what a dispatcher asks.
TEST(DurableKickRigTest, AKickAloneDoesNotDeferAStrictCommit) {
    auto device = wal::MemoryLogDevice::Create(wal::kDefaultSegmentSize);
    ASSERT_TRUE(device.ok()) << device.status().message();
    sched::ManualClock clock;
    NullWakers wakers;  // ahead of the manager: it outlives the writer that kicks through it
    auto opened = wal::WalManager::Open(device.value().get(), clock, /*core_id=*/0);
    ASSERT_TRUE(opened.ok()) << opened.status().message();
    wal::WalManager& wal = *opened.value();
    wal.StartWriter();

    EXPECT_FALSE(wal.KicksDurableWaiters());
    EXPECT_FALSE(wal.DefersStrictCommits()) << "no kick, and a strict commit defers";

    wal.SetWakeRegistry(&wakers);
    EXPECT_TRUE(wal.KicksDurableWaiters());
    EXPECT_TRUE(wal.DefersStrictCommits())
        << "the multi-core shape: the writer kicks and a strict commit does not defer";

    wal.KeepStrictCommitsInline();
    EXPECT_TRUE(wal.KicksDurableWaiters()) << "keeping strict inline took the kick away";
    EXPECT_FALSE(wal.DefersStrictCommits())
        << "the one-core shape: the writer kicks and a strict commit still defers";
    wal.StopKicking();
}

// ---- FA-S4: a one-core `group` sync, inline while the device is fast -------
//
// `WalManager::SyncGroupInlineWhileFast`. Handing a batch's sync to the
// writer frees the reactor for the sync's length and costs the batch two
// thread wake-ups; the owner's drain therefore keeps the sync while it is
// fast and gives the next run of them away once one was not.

// A log device whose sync takes as long as the cell says, on the manager's
// own clock - advanced only by a sync made on the cell's thread, which is
// the inline one; the writer's syncs are not timed by the drain.
class TimedSyncDevice final : public wal::LogDevice {
public:
    TimedSyncDevice(wal::LogDevice& inner, sched::ManualClock& clock)
        : inner_(inner), clock_(clock), owner_(std::this_thread::get_id()) {}
    void SetSyncTime(sched::MonoTimeNs ns) noexcept { sync_ns_ = ns; }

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
    Status DetachBelow(std::uint64_t segment_no) override { return inner_.DetachBelow(segment_no); }
    Status ReclaimDetached() override { return inner_.ReclaimDetached(); }
    std::uint64_t segments_removed() const noexcept override { return inner_.segments_removed(); }
    Status Sync() override {
        if (std::this_thread::get_id() == owner_) clock_.Advance(sync_ns_);
        return inner_.Sync();
    }

private:
    wal::LogDevice& inner_;
    sched::ManualClock& clock_;
    const std::thread::id owner_;
    sched::MonoTimeNs sync_ns_ = 0;
};

// An owning manager wired as a one-core instance wires its own: a writer
// that kicks, and the inline-while-fast drain.
struct OneCoreWal {
    OneCoreWal() {
        auto device = wal::MemoryLogDevice::Create(wal::kDefaultSegmentSize);
        if (!device.ok()) return;
        memory = std::move(device.value());
        timed.emplace(*memory, clock);
        auto opened = wal::WalManager::Open(&*timed, clock, /*core_id=*/0);
        if (!opened.ok()) return;
        wal = std::move(opened.value());
        wal->StartWriter();
        wal->SetWakeRegistry(&wakers);
        wal->SyncGroupInlineWhileFast();
    }
    ~OneCoreWal() {
        if (wal != nullptr) wal->StopKicking();
    }
    bool ok() const noexcept { return wal != nullptr; }

    // One `group` commit staged and drained as a reactor's hook drains;
    // which arm synced it.
    enum class By { kInline, kWriter };
    By CommitAndDrain() {
        const Contention::Snapshot before = Contention::Read();
        auto lsn = wal->Commit(next_txn++, wal::DurabilityClass::kGroup);
        EXPECT_TRUE(lsn.ok()) << lsn.status().message();
        Status drained;
        const bool work = wal->DrainForIdlePolicy(&drained);
        EXPECT_TRUE(drained.ok()) << drained.message();
        // An inline sync is over when the drain returns.
        const bool inline_sync =
            Contention::Read().of(Tally::kSyncsInline) != before.of(Tally::kSyncsInline);
        // **The hook's answer is who must wake the committers**: this
        // reactor's next turn after an inline sync, the writer's kick after
        // a hand-off. Wrong one way a commit waits out an idle block; wrong
        // the other the reactor never blocks.
        EXPECT_EQ(work, inline_sync) << "the drain's answer to the idle policy is wrong";
        EXPECT_TRUE(Within(2000ms, [&] { return wal->IsDurable(lsn.value()); }))
            << "a staged group commit was never made durable";
        if (!inline_sync) {
            // The writer counts its sync a moment after the watermark moves,
            // and the drain counts a hand-off run down by that count: wait
            // for it, so a cell's batch counts are exact.
            EXPECT_TRUE(Within(2000ms, [&] {
                return Contention::Read().of(Tally::kSyncsWriter) !=
                       before.of(Tally::kSyncsWriter);
            })) << "the writer made a commit durable and counted no sync";
        }
        return inline_sync ? By::kInline : By::kWriter;
    }

    // An inline sync the device takes too long over, then fast ones: how
    // many batches the writer was given before the drain synced inline
    // again. `limit` bounds a run that never ends.
    std::uint32_t RunAfterASlowSync(std::uint32_t limit) {
        timed->SetSyncTime(wal::WalManager::kInlineSyncBudgetNs + 1);
        EXPECT_EQ(CommitAndDrain(), By::kInline) << "the slow sync was not this thread's";
        timed->SetSyncTime(0);
        std::uint32_t handed = 0;
        while (handed <= limit && CommitAndDrain() == By::kWriter) ++handed;
        return handed;
    }

    sched::ManualClock clock;
    NullWakers wakers;  // ahead of the manager: it outlives the writer that kicks through it
    std::unique_ptr<wal::MemoryLogDevice> memory;
    std::optional<TimedSyncDevice> timed;
    std::unique_ptr<wal::WalManager> wal;
    std::uint64_t next_txn = 7;
};

TEST(GroupSyncPolicyTest, AOneCoreDrainKeepsTheSyncWhileTheDeviceIsFast) {
    OneCoreWal w;
    ASSERT_TRUE(w.ok());
    ASSERT_TRUE(w.wal->KicksDurableWaiters());
    for (int i = 0; i < 8; ++i) {
        EXPECT_EQ(w.CommitAndDrain(), OneCoreWal::By::kInline) << "commit " << i;
    }
    // Under the budget is fast, however much of it a sync used.
    w.timed->SetSyncTime(wal::WalManager::kInlineSyncBudgetNs / 4);
    EXPECT_EQ(w.CommitAndDrain(), OneCoreWal::By::kInline);
    EXPECT_EQ(w.CommitAndDrain(), OneCoreWal::By::kInline)
        << "a sync under the budget was read as slow";
}

TEST(GroupSyncPolicyTest, AnInlineSyncPastTheBudgetHandsTheNextRunToTheWriter) {
    OneCoreWal w;
    ASSERT_TRUE(w.ok());
    // The slow one is made inline: nothing said the device had turned. Then
    // exactly a run is the writer's, however fast the device is by now, and
    // the drain tries it again.
    EXPECT_EQ(w.RunAfterASlowSync(4 * wal::WalManager::kGroupHandoffSyncs),
              wal::WalManager::kGroupHandoffSyncs);
    EXPECT_EQ(w.CommitAndDrain(), OneCoreWal::By::kInline) << "one inline sync and back";
}

TEST(GroupSyncPolicyTest, ARunThatEndsOnASlowSyncIsFollowedByOneTwiceAsLong) {
    OneCoreWal w;
    ASSERT_TRUE(w.ok());
    std::uint32_t expected = wal::WalManager::kGroupHandoffSyncs;
    for (int round = 0; round < 3; ++round) {
        // The inline sync that ended the last run is this round's slow one.
        EXPECT_EQ(w.RunAfterASlowSync(4 * expected), expected) << "round " << round;
        expected *= 2;
    }
}

TEST(GroupSyncPolicyTest, ALongRunOfFastInlineSyncsForgivesTheBackOff) {
    OneCoreWal w;
    ASSERT_TRUE(w.ok());
    ASSERT_EQ(w.RunAfterASlowSync(4 * wal::WalManager::kGroupHandoffSyncs),
              wal::WalManager::kGroupHandoffSyncs);
    // `RunAfterASlowSync` ended on the first fast inline sync of the run.
    for (std::uint32_t i = 1; i < wal::WalManager::kInlineForgiveRun; ++i) {
        ASSERT_EQ(w.CommitAndDrain(), OneCoreWal::By::kInline) << i;
    }
    EXPECT_EQ(w.RunAfterASlowSync(4 * wal::WalManager::kGroupHandoffSyncs),
              wal::WalManager::kGroupHandoffSyncs)
        << "a long clean run left the back-off where a slow device had put it";
    // And without one it is not forgiven: the next run is twice as long.
    EXPECT_EQ(w.RunAfterASlowSync(8 * wal::WalManager::kGroupHandoffSyncs),
              2 * wal::WalManager::kGroupHandoffSyncs);
}

// Above one core nothing asks for it, and every `group` sync stays the
// writer's however fast the device is.
TEST(GroupSyncPolicyTest, WithoutThePolicyAKickingWritersGroupSyncIsNeverInline) {
    auto device = wal::MemoryLogDevice::Create(wal::kDefaultSegmentSize);
    ASSERT_TRUE(device.ok()) << device.status().message();
    sched::ManualClock clock;
    NullWakers wakers;
    auto opened = wal::WalManager::Open(device.value().get(), clock, /*core_id=*/0);
    ASSERT_TRUE(opened.ok()) << opened.status().message();
    wal::WalManager& wal = *opened.value();
    wal.StartWriter();
    wal.SetWakeRegistry(&wakers);
    const Contention::Snapshot before = Contention::Read();
    for (std::uint64_t txn = 7; txn < 12; ++txn) {
        auto lsn = wal.Commit(txn, wal::DurabilityClass::kGroup);
        ASSERT_TRUE(lsn.ok()) << lsn.status().message();
        Status drained;
        EXPECT_FALSE(wal.DrainForIdlePolicy(&drained))
            << "a hand-off answered the idle policy that this reactor has work";
        ASSERT_TRUE(drained.ok()) << drained.message();
        ASSERT_TRUE(Within(2000ms, [&] { return wal.IsDurable(lsn.value()); }));
    }
    EXPECT_EQ(Contention::Read().of(Tally::kSyncsInline), before.of(Tally::kSyncsInline));
    wal.StopKicking();
}

}  // namespace
}  // namespace kds::server
