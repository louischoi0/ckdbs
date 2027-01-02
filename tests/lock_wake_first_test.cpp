// **`lock_wake = first`** (TXN-AA-001-S2, Q2 (a); `txn.md` §5): a release
// wakes the waiters the unit could admit, a woken waiter keeps its place
// while its statement runs again, and every way out of a woken wait either
// holds the unit or passes the wake on (the order's R7). Table-level: a
// woken waiter's re-run is a fresh transaction id asking with the carried
// registration handed in, as the dispatcher does (`CarryWake`).

#include "kds/txn/lock_table.hpp"

#include <gtest/gtest.h>

#include <memory>
#include <vector>

namespace kds::txn {
namespace {

constexpr catalog::Oid kRel = 4318;

struct Asked {
    bool granted = false;
    LockWake wake;
};

// `carried`, when given, is the woken registration handed in.
Asked Ask(LockTable& table, std::uint64_t txn, const LockKey& key, LockMode mode,
          LockHoldings& holdings, const LockWake* carried = nullptr) {
    Asked out;
    if (carried != nullptr) out.wake = *carried;
    auto r = table.TryAcquire(txn, key, mode, holdings, nullptr, &out.wake);
    EXPECT_TRUE(r.ok()) << r.status().message();
    out.granted = r.ok() && r.value();
    return out;
}

std::unique_ptr<LockTable> MakeFirstTable() {
    auto t = LockTable::Create(/*core_count=*/2);
    EXPECT_TRUE(t.ok()) << t.status().message();
    t.value()->SetWakePolicy(LockWakePolicy::kFirst);
    return std::move(t.value());
}

bool Woken(const Asked& a) { return LockWaitReady(a.wake.slot); }

// A holder of `key` in `X` and three writers refused behind it, in order.
struct HotRow {
    std::unique_ptr<LockTable> table = MakeFirstTable();
    LockKey key = LockKey::Tuple(kRel, 7);
    LockHoldings holder, a_hold, b_hold, c_hold;
    Asked a, b, c;

    explicit HotRow(LockMode waiters = LockMode::kUpdate) {
        EXPECT_TRUE(Ask(*table, 1, key, LockMode::kExclusive, holder).granted);
        a = Ask(*table, 10, key, waiters, a_hold);
        b = Ask(*table, 20, key, waiters, b_hold);
        c = Ask(*table, 30, key, waiters, c_hold);
        EXPECT_FALSE(a.granted || b.granted || c.granted);
    }
};

TEST(LockWakeFirstTest, TheDefaultIsEveryWaiter) {
    auto t = LockTable::Create(2);
    ASSERT_TRUE(t.ok());
    EXPECT_EQ(t.value()->wake_policy(), LockWakePolicy::kEvery) << "R1: today's wake by default";
}

TEST(LockWakeFirstTest, AReleaseWakesOnlyTheFirstOfMutuallyExclusiveWaiters) {
    // H3's shape: under `every` all three re-run and two lose.
    HotRow row;
    row.table->Release(1, row.holder);
    EXPECT_TRUE(Woken(row.a));
    EXPECT_FALSE(Woken(row.b)) << "a woken U is a claim a second U would lose to";
    EXPECT_FALSE(Woken(row.c));
    EXPECT_EQ(row.table->WokenWaiterCount(row.key), 1u);
}

TEST(LockWakeFirstTest, CompatibleWaitersAreWokenTogetherAndAnExclusiveOneIsSkippedNotABarrier) {
    auto table = MakeFirstTable();
    const LockKey key = LockKey::Tuple(kRel, 8);
    LockHoldings holder, s1h, xh, s2h;
    ASSERT_TRUE(Ask(*table, 1, key, LockMode::kExclusive, holder).granted);
    const Asked s1 = Ask(*table, 10, key, LockMode::kShared, s1h);
    const Asked x = Ask(*table, 20, key, LockMode::kExclusive, xh);
    const Asked s2 = Ask(*table, 30, key, LockMode::kShared, s2h);
    table->Release(1, holder);
    EXPECT_TRUE(Woken(s1));
    EXPECT_FALSE(Woken(x)) << "the woken S's claim refuses an X";
    EXPECT_TRUE(Woken(s2)) << "an S the unit admits beside the first is woken: an ask never "
                              "queues, so a waiter is not held behind one it does not conflict "
                              "with (no wait the detector cannot see)";
    for (const Asked* w : {&s1, &x, &s2}) table->DropWake(w->wake.key, w->wake.slot);
    EXPECT_EQ(table->EntryCount(), 0u);
}

TEST(LockWakeFirstTest, AWaiterLeftAsleepFollowsTheUnitToItsNewHolder) {
    // AUDIT_001 19-1: 10 and 20 wait behind 1; 10 is woken and granted, 20
    // sleeps. 20's edge must come to name 10, or 10 -> 20 closes a cycle the
    // graph does not show.
    HotRow row;
    std::uint64_t a_drawn = 1, b_drawn = 1, c_drawn = 1;
    ASSERT_FALSE(row.table->NoteWaitFor(10, 1));
    ASSERT_FALSE(row.table->NoteWaitFor(20, 1));
    EXPECT_FALSE(BlockerMoved(*row.b.wake.slot, 1));
    row.table->Release(1, row.holder);
    EXPECT_FALSE(BlockerMoved(*row.b.wake.slot, 1)) << "a claim is no holder";
    row.table->ClearWaitFor(10);
    ASSERT_TRUE(Ask(*row.table, 10, row.key, LockMode::kUpdate, row.a_hold, &row.a.wake).granted);
    EXPECT_FALSE(row.table->FollowBlocker(10, *row.a.wake.slot, &a_drawn));
    // 10 parks on something 20 holds before 20 polls: 20's poll closes it.
    ASSERT_FALSE(row.table->NoteWaitFor(10, 20));
    ASSERT_TRUE(BlockerMoved(*row.b.wake.slot, b_drawn));
    EXPECT_TRUE(row.table->FollowBlocker(20, *row.b.wake.slot, &b_drawn));
    EXPECT_EQ(b_drawn, 10u);
    row.table->ClearWaitFor(10);
    row.table->ClearWaitFor(20);
    // A waiter outside the graph takes the name and draws nothing.
    EXPECT_FALSE(row.table->FollowBlocker(0, *row.c.wake.slot, &c_drawn));
    EXPECT_EQ(c_drawn, 10u);
    EXPECT_EQ(row.table->WaitEdgeCount(), 0u);
}

TEST(LockWakeFirstTest, AWaiterNamesNobodyOnceAnUndecidedHolderGaveTheUnitBack) {
    // AUDIT_001 19-1's review: 50 takes the unit past 10's claim and gives it
    // back undecided, as a foreign key's probe does. 20, held off by that
    // claim alone, must not keep an edge to 50, or 50's next wait behind 20 is
    // refused as a deadlock that is none.
    HotRow row;
    std::uint64_t drawn = 1;
    ASSERT_FALSE(row.table->NoteWaitFor(20, 1));
    row.table->Release(1, row.holder);
    LockHoldings probe;
    ASSERT_TRUE(Ask(*row.table, 50, row.key, LockMode::kUpdate, probe).granted);
    EXPECT_FALSE(row.table->FollowBlocker(20, *row.b.wake.slot, &drawn));
    EXPECT_EQ(drawn, 50u) << "a cycle through the probe is real while it holds";
    row.table->ReleaseOne(50, row.key, LockMode::kUpdate, probe);
    ASSERT_FALSE(Woken(row.b)) << "10's claim stands";
    EXPECT_FALSE(row.table->FollowBlocker(20, *row.b.wake.slot, &drawn));
    EXPECT_FALSE(row.table->NoteWaitFor(50, 20)) << "20 does not wait behind 50";
    row.table->ClearWaitFor(50);
    // The claim's grant names its holder, as ever.
    ASSERT_TRUE(Ask(*row.table, 10, row.key, LockMode::kUpdate, row.a_hold, &row.a.wake).granted);
    EXPECT_FALSE(row.table->FollowBlocker(20, *row.b.wake.slot, &drawn));
    EXPECT_EQ(drawn, 10u);
    row.table->ClearWaitFor(20);
}

TEST(LockWakeFirstTest, AWaiterBehindSeveralSharedHoldersFollowsTheOneThatIsLeft) {
    auto table = MakeFirstTable();
    const LockKey key = LockKey::Tuple(kRel, 8);
    LockHoldings s1h, s2h, xh;
    ASSERT_TRUE(Ask(*table, 1, key, LockMode::kShared, s1h).granted);
    ASSERT_TRUE(Ask(*table, 2, key, LockMode::kShared, s2h).granted);
    const Asked x = Ask(*table, 20, key, LockMode::kExclusive, xh);
    ASSERT_FALSE(x.granted);
    std::uint64_t drawn = 1;
    ASSERT_FALSE(BlockerMoved(*x.wake.slot, drawn));
    table->Release(1, s1h);
    EXPECT_FALSE(Woken(x));
    ASSERT_TRUE(BlockerMoved(*x.wake.slot, drawn));
    EXPECT_FALSE(table->FollowBlocker(20, *x.wake.slot, &drawn));
    EXPECT_EQ(drawn, 2u);
    table->Release(2, s2h);
    EXPECT_TRUE(Woken(x));
    table->ClearWaitFor(20);
}

TEST(LockWakeFirstTest, AGrantedReRunPassesTheWakeAtItsReleaseNotAtTheDrop) {
    // R7, the grant: the woken waiter's re-run (a new id) is granted; its
    // old registration's drop selects again, and the next waiter is held off
    // by the new holder - its release wakes it.
    HotRow row;
    row.table->Release(1, row.holder);
    LockHoldings rerun;
    ASSERT_TRUE(Ask(*row.table, 11, row.key, LockMode::kUpdate, rerun, &row.a.wake).granted);
    row.table->DropWake(row.a.wake.key, row.a.wake.slot);
    EXPECT_FALSE(Woken(row.b)) << "a wake to lose: the re-run holds the unit";
    row.table->Release(11, rerun);
    EXPECT_TRUE(Woken(row.b));
    EXPECT_FALSE(Woken(row.c));
}

TEST(LockWakeFirstTest, AReRunRefusedOnTheSameUnitKeepsItsPlaceAndItsSlot) {
    // R7, a refusal on the same unit: a barger took the unit between the
    // wake and the re-ask.
    HotRow row;
    row.table->Release(1, row.holder);
    ASSERT_TRUE(Woken(row.a));
    LockHoldings barger;
    ASSERT_TRUE(Ask(*row.table, 2, row.key, LockMode::kExclusive, barger).granted)
        << "a wake is not a grant: barging is admitted";
    LockHoldings rerun;
    const Asked again = Ask(*row.table, 11, row.key, LockMode::kUpdate, rerun, &row.a.wake);
    ASSERT_FALSE(again.granted);
    EXPECT_EQ(again.wake.slot, row.a.wake.slot) << "re-armed in place, not registered at the back";
    EXPECT_FALSE(Woken(again)) << "the wake consumed under the latch that saw the barger";
    EXPECT_EQ(row.table->WaiterCount(row.key), 3u);
    row.table->Release(2, barger);
    EXPECT_TRUE(Woken(again)) << "first again at the barger's release";
    EXPECT_FALSE(Woken(row.b));
}

TEST(LockWakeFirstTest, AReRunRefusedOnAnotherUnitPassesTheWakeAtTheDrop) {
    // R7, a refusal elsewhere (and the net, a victim and a cancel, which
    // leave the same way: the dispatcher drops the registration).
    HotRow row;
    row.table->Release(1, row.holder);
    LockHoldings other_holder, rerun;
    const LockKey other = LockKey::Tuple(kRel, 9);
    ASSERT_TRUE(Ask(*row.table, 3, other, LockMode::kExclusive, other_holder).granted);
    const Asked elsewhere = Ask(*row.table, 11, other, LockMode::kUpdate, rerun, &row.a.wake);
    ASSERT_FALSE(elsewhere.granted);
    EXPECT_NE(elsewhere.wake.slot, row.a.wake.slot) << "registered on the unit that refused it";
    EXPECT_FALSE(Woken(row.b)) << "the carried registration still claims the row";
    row.table->DropWake(row.a.wake.key, row.a.wake.slot);
    EXPECT_TRUE(Woken(row.b)) << "the drop passed the wake on";
    EXPECT_FALSE(Woken(row.c));
    row.table->DropWake(elsewhere.wake.key, elsewhere.wake.slot);
    row.table->Release(3, other_holder);
}

TEST(LockWakeFirstTest, ADropOfAnUnwokenWaiterUnderAHolderWakesNobody) {
    // The net's and a victim's exit: the holder still holds, and its release
    // is what wakes.
    HotRow row;
    row.table->DropWake(row.a.wake.key, row.a.wake.slot);
    EXPECT_FALSE(Woken(row.b));
    row.table->Release(1, row.holder);
    EXPECT_TRUE(Woken(row.b)) << "the next waiter is first now";
}

TEST(LockWakeFirstTest, AnAbandonedWokenWaiterIsErasedAndHoldsNoClaim) {
    // R7, a closed session: the frame parked on the slot is destroyed, and
    // with it every copy of the slot but the table's.
    HotRow row;
    row.table->Release(1, row.holder);
    ASSERT_TRUE(Woken(row.a));
    row.a.wake.slot.reset();
    // The next selection on the unit - here a holder's release - erases it.
    LockHoldings passer;
    ASSERT_TRUE(Ask(*row.table, 4, row.key, LockMode::kShared, passer).granted);
    row.table->Release(4, passer);
    EXPECT_EQ(row.table->WaiterCount(row.key), 2u);
    EXPECT_TRUE(Woken(row.b));
}

TEST(LockWakeFirstTest, AWakeHoldGivesTheRegistrationBackWhenItsFrameGoes) {
    // R7, a closed session, at once: `WakeHold` drops the registration, and
    // the drop passes the wake.
    HotRow row;
    row.table->Release(1, row.holder);
    {
        WakeHold hold(row.table.get(), row.a.wake.key, row.a.wake.slot);
    }
    EXPECT_EQ(row.table->WaiterCount(row.key), 2u);
    EXPECT_TRUE(Woken(row.b));

    // Disarmed - every ordinary exit - it gives nothing back.
    {
        WakeHold hold(row.table.get(), row.b.wake.key, row.b.wake.slot);
        hold.Disarm();
    }
    EXPECT_EQ(row.table->WaiterCount(row.key), 2u);
}

TEST(LockWakeFirstTest, AWakeHoldUnderEveryDoesNothing) {
    auto t = LockTable::Create(2);
    ASSERT_TRUE(t.ok());
    LockTable& table = *t.value();
    const LockKey key = LockKey::Tuple(kRel, 11);
    LockHoldings holder, waiter;
    ASSERT_TRUE(Ask(table, 1, key, LockMode::kExclusive, holder).granted);
    const Asked w = Ask(table, 10, key, LockMode::kExclusive, waiter);
    { WakeHold hold(&table, w.wake.key, w.wake.slot); }
    EXPECT_EQ(table.WaiterCount(key), 1u) << "R1: today's behaviour under the default";
    table.DropWake(w.wake.key, w.wake.slot);
    table.Release(1, holder);
}

TEST(LockWakeFirstTest, UnderEveryAHandedInWakeIsOverwrittenAsBefore) {
    // R1: only `kFirst` reads a handed-in registration.
    auto t = LockTable::Create(2);
    ASSERT_TRUE(t.ok());
    LockTable& table = *t.value();
    const LockKey key = LockKey::Tuple(kRel, 12);
    LockHoldings holder, first, rerun;
    ASSERT_TRUE(Ask(table, 1, key, LockMode::kExclusive, holder).granted);
    const Asked a = Ask(table, 10, key, LockMode::kExclusive, first);
    const Asked again = Ask(table, 11, key, LockMode::kExclusive, rerun, &a.wake);
    EXPECT_NE(again.wake.slot, a.wake.slot);
    EXPECT_EQ(table.WaiterCount(key), 2u);
    table.Release(1, holder);
    EXPECT_TRUE(Woken(a));
    EXPECT_TRUE(Woken(again)) << "every waiter, as before the setting";
    table.DropWake(a.wake.key, a.wake.slot);
    table.DropWake(again.wake.key, again.wake.slot);
}

TEST(LockWakeFirstTest, AWokenDrainReArmedByABargingWriterKeepsItsPlace) {
    // An online `CREATE INDEX`'s drain re-arms its own registration in place
    // (`IntentionWriters`): woken at the last writer's release, it is first;
    // a writer barging in before it looks re-arms it, still first.
    auto table = MakeFirstTable();
    const LockKey rel = LockKey::Relation(kRel);
    LockHoldings writer, barger, ddl_hold;
    ASSERT_TRUE(Ask(*table, 1, rel, LockMode::kIntentionExclusive, writer).granted);
    LockWake drain;
    ASSERT_EQ(table->IntentionWriters(rel, 50, nullptr, &drain).size(), 1u);
    const Asked x = Ask(*table, 60, rel, LockMode::kExclusive, ddl_hold);
    ASSERT_FALSE(x.granted);
    table->WakeWaiters(rel);
    EXPECT_FALSE(Woken(x)) << "the writer still holds the X off";
    // The drain waits for decides, not admission, so any wake reaches it.
    EXPECT_TRUE(LockWaitReady(drain.slot));
    ASSERT_EQ(table->IntentionWriters(rel, 50, nullptr, &drain).size(), 1u);
    EXPECT_FALSE(LockWaitReady(drain.slot)) << "re-armed, and not flipped straight back";

    table->Release(1, writer);
    EXPECT_TRUE(LockWaitReady(drain.slot));
    EXPECT_FALSE(Woken(x)) << "the woken drain's claim refuses the X";

    ASSERT_TRUE(Ask(*table, 3, rel, LockMode::kIntentionExclusive, barger).granted);
    const LockWake before = drain;
    ASSERT_EQ(table->IntentionWriters(rel, 50, nullptr, &drain).size(), 1u);
    EXPECT_EQ(drain.slot, before.slot) << "re-armed in place";
    EXPECT_FALSE(LockWaitReady(drain.slot));
    EXPECT_FALSE(Woken(x));
    table->Release(3, barger);
    EXPECT_TRUE(LockWaitReady(drain.slot)) << "first again";
    table->DropWake(drain.key, drain.slot);
    EXPECT_TRUE(Woken(x)) << "the drain's drop passed the wake";
    table->DropWake(x.wake.key, x.wake.slot);
    EXPECT_EQ(table->EntryCount(), 0u);
}

TEST(LockWakeFirstTest, ADrainIsWokenAtAMembersDecideWhileALaterWriterHolds) {
    // The drain waits for the writers it snapshotted (`among`), not for the
    // relation to be free: a writer that began after it holds `IX` too, and
    // must not keep the member's release from waking the drain - or an
    // online build on a busy relation waits for the net.
    auto table = MakeFirstTable();
    const LockKey rel = LockKey::Relation(kRel);
    LockHoldings member, later;
    ASSERT_TRUE(Ask(*table, 1, rel, LockMode::kIntentionExclusive, member).granted);
    LockWake drain;
    std::vector<std::uint64_t> waiting = table->IntentionWriters(rel, 50, nullptr, &drain);
    ASSERT_EQ(waiting.size(), 1u);
    ASSERT_TRUE(Ask(*table, 2, rel, LockMode::kIntentionExclusive, later).granted);
    table->Release(1, member);
    EXPECT_TRUE(LockWaitReady(drain.slot)) << "the member decided";
    EXPECT_TRUE(table->IntentionWriters(rel, 50, &waiting, &drain).empty())
        << "drained: the later writer is not a member";
    table->DropWake(drain.key, drain.slot);
    table->Release(2, later);
    EXPECT_EQ(table->EntryCount(), 0u);
}

}  // namespace
}  // namespace kds::txn
