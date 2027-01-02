#include "kds/txn/lock_table.hpp"

#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <functional>
#include <thread>
#include <vector>

#include "kds/sched/clock.hpp"
#include "kds/server/read_borrow.hpp"
#include "kds/sched/coro.hpp"
#include "kds/sched/io_backend.hpp"
#include "kds/sched/scheduler.hpp"
#include "kds/storage/in_memory_page_store.hpp"
#include "kds/txn/manager.hpp"
#include "kds/txn/trx_id.hpp"
#include "kds/txn/undo_log.hpp"
#include "kds/wal/manager.hpp"
#include "kds/wire/error_registry.hpp"

// AO-S1 and AO-S2 (`instructions/v3.0.0/workorder-ao-m2-lock-family.md`).
//
// **S1, the pure core** - the table, its keys, its modes, its
// compatibility, the fence gate, the queue as a data structure, and the
// cap. A conflict is an answer, not a park.
//
// **S2, the wait and the wake on one core** - the last section of this
// file, where two transactions run as coroutines on one real `Scheduler`
// and one of them genuinely parks on the other's borrow. The wait-for
// graph is AO-S4a's and the cutover that gives the table an engine caller
// is AO-S3's.

namespace kds::txn {
namespace {

constexpr catalog::Oid kRel = 4018;
constexpr catalog::Oid kOtherRel = 4026;

// The engine's ask with every out-parameter taken, as one value: what a
// cell reads after a refusal. A conflict leaves a wake registration, which
// `Release` does not withdraw - a cell that counts entries afterwards drops
// it (`DropWake`).
struct Asked {
    bool granted = false;
    std::uint64_t blocking_txn = 0;
    LockWake wake;
};

StatusOr<Asked> Ask(LockTable& table, std::uint64_t txn, const LockKey& key, LockMode mode,
                    LockHoldings& holdings) {
    Asked out;
    auto r = table.TryAcquire(txn, key, mode, holdings, &out.blocking_txn, &out.wake);
    if (!r.ok()) return r.status();
    out.granted = r.value();
    return out;
}

std::unique_ptr<LockTable> MakeTable(std::uint32_t cores = 8,
                                     std::size_t cap = kMaxLocksPerTxnDefault) {
    auto t = LockTable::Create(cores, cap);
    EXPECT_TRUE(t.ok()) << t.status().message();
    return std::move(t.value());
}

// An entry is found by its bucket and an erase moves the last entry into the
// hole: after any order of takes and releases each unit still held refuses
// another transaction, each released one admits it, and the table empties.
TEST(LockTableTest, ManyUnitsAreFoundAfterReleasesInAnyOrder) {
    auto table = MakeTable();
    constexpr std::uint64_t kUnits = 5000;
    LockHoldings bulk;
    for (std::uint64_t id = 0; id < kUnits; ++id) {
        ASSERT_TRUE(Ask(*table, 1, LockKey::Tuple(kRel, id), LockMode::kExclusive, bulk).value().granted);
    }
    ASSERT_EQ(table->EntryCount(), kUnits);
    const auto released = [](std::uint64_t id) { return id % 3 == 0 || id % 7 == 2; };
    for (std::uint64_t id = kUnits; id-- > 0;) {
        if (released(id)) table->ReleaseOne(1, LockKey::Tuple(kRel, id), LockMode::kExclusive, bulk);
    }
    LockHoldings other;
    for (std::uint64_t id = 0; id < kUnits; ++id) {
        std::uint64_t blocker = 0;
        auto took = table->TryAcquire(2, LockKey::Tuple(kRel, id), LockMode::kExclusive, other, &blocker);
        ASSERT_TRUE(took.ok());
        ASSERT_EQ(took.value(), released(id)) << id;
        ASSERT_EQ(blocker, released(id) ? 0u : 1u) << id;
    }
    table->Release(1, bulk);
    table->Release(2, other);
    EXPECT_EQ(table->EntryCount(), 0u);
}

// `size()` before an ask and `NewestIs` after it tell a hold the ask added
// from one a standing hold covered, as `HoldsCovering` before it would.
TEST(LockTableTest, TheNewestBorrowTellsAnAddedHoldFromACoveredOne) {
    auto table = MakeTable();
    LockHoldings holdings;
    const LockKey key = LockKey::Tuple(kRel, 9);
    ASSERT_TRUE(Ask(*table, 1, key, LockMode::kUpdate, holdings).value().granted);
    std::size_t before = holdings.size();
    ASSERT_TRUE(Ask(*table, 1, key, LockMode::kExclusive, holdings).value().granted);
    EXPECT_TRUE(holdings.size() > before && holdings.NewestIs(key, LockMode::kExclusive));
    before = holdings.size();
    ASSERT_TRUE(Ask(*table, 1, key, LockMode::kExclusive, holdings).value().granted);
    EXPECT_EQ(holdings.size(), before) << "a covered ask added a hold";
    table->Release(1, holdings);
}

// ---- The compatibility matrix, one cell per mode pair --------------------

TEST(LockTableTest, TheCompatibilityMatrixIsTheOneAR2States) {
    // AR2 §2: `IS` conflicts only with `X`; `IX` with `S` and `X`; `S` with
    // `IX` and `X`; `X` with everything - and since CP-S2b (CP-Q2 (a)) `U`,
    // the version claim, compatible with `IS` and `S`, refusing `IX`, `U`
    // and `X`. Written out as twenty-five literal expectations rather than
    // looped over `Compatible`, so that a change to the function cannot
    // also change what the cell believes.
    constexpr LockMode kIS = LockMode::kIntentionShared;
    constexpr LockMode kIX = LockMode::kIntentionExclusive;
    constexpr LockMode kS = LockMode::kShared;
    constexpr LockMode kU = LockMode::kUpdate;
    constexpr LockMode kX = LockMode::kExclusive;

    EXPECT_TRUE(Compatible(kIS, kIS));
    EXPECT_TRUE(Compatible(kIS, kIX));
    EXPECT_TRUE(Compatible(kIS, kS));
    EXPECT_TRUE(Compatible(kIS, kU));
    EXPECT_FALSE(Compatible(kIS, kX));

    EXPECT_TRUE(Compatible(kIX, kIS));
    EXPECT_TRUE(Compatible(kIX, kIX));
    EXPECT_FALSE(Compatible(kIX, kS));
    EXPECT_FALSE(Compatible(kIX, kU));
    EXPECT_FALSE(Compatible(kIX, kX));

    EXPECT_TRUE(Compatible(kS, kIS));
    EXPECT_FALSE(Compatible(kS, kIX));
    EXPECT_TRUE(Compatible(kS, kS));
    EXPECT_TRUE(Compatible(kS, kU)) << "a key share admits a version claim: the cell U exists for";
    EXPECT_FALSE(Compatible(kS, kX));

    EXPECT_TRUE(Compatible(kU, kIS));
    EXPECT_FALSE(Compatible(kU, kIX));
    EXPECT_TRUE(Compatible(kU, kS));
    EXPECT_FALSE(Compatible(kU, kU)) << "two version writers of one row serialise, as two X did";
    EXPECT_FALSE(Compatible(kU, kX));

    EXPECT_FALSE(Compatible(kX, kIS));
    EXPECT_FALSE(Compatible(kX, kIX));
    EXPECT_FALSE(Compatible(kX, kS));
    EXPECT_FALSE(Compatible(kX, kU));
    EXPECT_FALSE(Compatible(kX, kX));

    // Symmetric, which is a property of the relation and not of the table's
    // walk order: the table tests a held mode against a wanted one and
    // would answer differently per arrival order if this failed.
    for (LockMode a : {kIS, kIX, kS, kU, kX}) {
        for (LockMode b : {kIS, kIX, kS, kU, kX}) {
            EXPECT_EQ(Compatible(a, b), Compatible(b, a))
                << LockModeName(a) << " vs " << LockModeName(b);
        }
    }
    EXPECT_STREQ(LockModeName(kU), "U");
}

TEST(LockTableTest, EveryConflictingModePairIsRefusedOnOneUnit) {
    // The matrix above as behaviour: for each pair, two transactions on one
    // tuple. The compatible pairs are both granted and the conflicting ones
    // name the holder.
    constexpr LockMode kModes[] = {LockMode::kIntentionShared, LockMode::kIntentionExclusive,
                                   LockMode::kShared, LockMode::kUpdate, LockMode::kExclusive};
    for (LockMode held : kModes) {
        for (LockMode want : kModes) {
            auto table = MakeTable();
            LockHoldings h1;
            LockHoldings h2;
            const LockKey key = LockKey::Tuple(kRel, 7);

            auto first = Ask(*table, 1, key, held, h1);
            ASSERT_TRUE(first.ok());
            EXPECT_TRUE(first.value().granted);

            auto second = Ask(*table, 2, key, want, h2);
            ASSERT_TRUE(second.ok());
            EXPECT_EQ(second.value().granted, Compatible(held, want))
                << "holder " << LockModeName(held) << ", requester " << LockModeName(want);
            if (!second.value().granted) {
                EXPECT_EQ(second.value().blocking_txn, 1u)
                    << "a refused borrow names the holder it waits for - the edge AO-S4a's "
                       "wait-for graph reads";
                EXPECT_EQ(table->WaiterCount(key), 1u)
                    << "a refused ask that wants a wake leaves its registration on the entry";
            }
        }
    }
}

TEST(LockTableTest, ATransactionNeverConflictsWithItself) {
    // A statement that takes `IX` on a unit and then `X` on it must proceed:
    // a transaction cannot deadlock against itself, and the table refusing
    // here would turn an ordinary escalation-free write path into a
    // permanent refusal.
    auto table = MakeTable();
    LockHoldings h;
    const LockKey key = LockKey::Tuple(kRel, 9);

    ASSERT_TRUE(Ask(*table, 1, key, LockMode::kIntentionExclusive, h).value().granted);
    auto second = Ask(*table, 1, key, LockMode::kExclusive, h);
    ASSERT_TRUE(second.ok());
    EXPECT_TRUE(second.value().granted);
    EXPECT_EQ(h.size(), 2u) << "IX does not cover X; this is a second entry";
}

TEST(LockTableTest, ARepeatAcquireOfACoveredModeAddsNoEntryAndSpendsNoCap) {
    // A walk that re-enters a unit it already borrowed must not spend the
    // cap per visit (AR2-R4 counts entries).
    auto table = MakeTable();
    LockHoldings h;
    const LockKey key = LockKey::Relation(kRel);

    ASSERT_TRUE(Ask(*table, 1, key, LockMode::kExclusive, h).value().granted);
    EXPECT_EQ(h.size(), 1u);

    for (LockMode weaker : {LockMode::kIntentionShared, LockMode::kIntentionExclusive,
                            LockMode::kShared, LockMode::kUpdate, LockMode::kExclusive}) {
        auto again = Ask(*table, 1, key, weaker, h);
        ASSERT_TRUE(again.ok());
        EXPECT_TRUE(again.value().granted);
        EXPECT_EQ(h.size(), 1u) << "X covers " << LockModeName(weaker);
    }
    EXPECT_EQ(h.size(), 1u) << "no entry was added by any of the five";
    EXPECT_EQ(table->EntryCount(), 1u);

    // `S` does not cover `IX` and `IX` does not cover `S`, because there is
    // no `SIX` (E1). A transaction needing both holds both entries, which is
    // the honest accounting rather than a silent upgrade.
    EXPECT_FALSE(Covers(LockMode::kShared, LockMode::kIntentionExclusive));
    EXPECT_FALSE(Covers(LockMode::kIntentionExclusive, LockMode::kShared));
}

TEST(LockTableTest, AVersionClaimCoversAShareAndIsCoveredByExclusive) {
    // CP-S2b: `U` is a version claim - at least a key share - so it covers
    // `S`, `IS` and itself and `X` covers it; `S` does not cover it, and it
    // covers neither `IX` nor `X` (the honest accounting, no silent upgrade).
    EXPECT_TRUE(Covers(LockMode::kUpdate, LockMode::kIntentionShared));
    EXPECT_TRUE(Covers(LockMode::kUpdate, LockMode::kShared));
    EXPECT_TRUE(Covers(LockMode::kUpdate, LockMode::kUpdate));
    EXPECT_TRUE(Covers(LockMode::kExclusive, LockMode::kUpdate));
    EXPECT_FALSE(Covers(LockMode::kShared, LockMode::kUpdate));
    EXPECT_FALSE(Covers(LockMode::kUpdate, LockMode::kIntentionExclusive));
    EXPECT_FALSE(Covers(LockMode::kUpdate, LockMode::kExclusive));

    // As behaviour: a holder of `U` re-asking `S` adds no entry - the
    // transaction that updated a parent row references it for free.
    auto table = MakeTable();
    LockHoldings h;
    const LockKey key = LockKey::Tuple(kRel, 7);
    ASSERT_TRUE(Ask(*table, 1, key, LockMode::kUpdate, h).value().granted);
    auto share = Ask(*table, 1, key, LockMode::kShared, h);
    ASSERT_TRUE(share.ok());
    EXPECT_TRUE(share.value().granted);
    EXPECT_EQ(h.size(), 1u) << "U covers S";
}

TEST(LockTableTest, AShareThenAVersionClaimThenAnExistenceClaimAreThreeEntries) {
    // A child writer holds `S(P)` from its forward check, then updates P,
    // then deletes it: `S`, `U`, `X` by one transaction on one row are three
    // records, each granted and none covered (CP-S2b; the order's §8.3 B) -
    // one cap slot more than before `U`, when the `DELETE`'s re-ask was
    // covered by the `UPDATE`'s `X`. Releasing the `U` alone leaves the `S`
    // and the `X`: a release matches by mode.
    auto table = MakeTable();
    LockHoldings h;
    const LockKey key = LockKey::Tuple(kRel, 7);
    auto s = Ask(*table, 1, key, LockMode::kShared, h);
    ASSERT_TRUE(s.ok());
    ASSERT_TRUE(s.value().granted);
    auto u = Ask(*table, 1, key, LockMode::kUpdate, h);
    ASSERT_TRUE(u.ok());
    ASSERT_TRUE(u.value().granted);
    EXPECT_EQ(h.size(), 2u) << "S does not cover U";
    auto x = Ask(*table, 1, key, LockMode::kExclusive, h);
    ASSERT_TRUE(x.ok());
    ASSERT_TRUE(x.value().granted);
    EXPECT_EQ(h.size(), 3u) << "U does not cover X";

    table->ReleaseOne(1, key, LockMode::kUpdate, h);
    EXPECT_EQ(h.size(), 2u);
    LockHoldings other;
    auto foreign = table->TryAcquire(2, key, LockMode::kShared, other);
    ASSERT_TRUE(foreign.ok());
    EXPECT_FALSE(foreign.value()) << "releasing the U dropped the X";
    table->ReleaseOne(1, key, LockMode::kExclusive, h);
    EXPECT_EQ(h.size(), 1u);
    auto foreign_x = table->TryAcquire(2, key, LockMode::kExclusive, other);
    ASSERT_TRUE(foreign_x.ok());
    EXPECT_FALSE(foreign_x.value()) << "releasing the U and the X dropped the S";
    table->Release(1, h);
    EXPECT_EQ(table->EntryCount(), 0u);
}

// CI-S1 (§3.5 A3): a writer's first relation `IX` is its first *covering*
// hold. An `IS` a foreign-key parent read took earlier does not make the
// later `IX` a repeat, or the writer would skip its schema-word re-check.
TEST(LockTableTest, AnEarlierIntentionSharedDoesNotCoverALaterIntentionExclusive) {
    auto table = MakeTable();
    LockHoldings h;
    const LockKey rel = LockKey::Relation(kRel);

    ASSERT_TRUE(Ask(*table, 1, rel, LockMode::kIntentionShared, h).value().granted);
    EXPECT_TRUE(h.Holds(rel));
    EXPECT_TRUE(h.HoldsCovering(rel, LockMode::kIntentionShared));
    EXPECT_FALSE(h.HoldsCovering(rel, LockMode::kIntentionExclusive));

    ASSERT_TRUE(Ask(*table, 1, rel, LockMode::kIntentionExclusive, h).value().granted);
    EXPECT_TRUE(h.HoldsCovering(rel, LockMode::kIntentionExclusive));
    EXPECT_TRUE(h.HoldsCovering(rel, LockMode::kIntentionShared));
}

// ---- What an uncontended borrow costs the table --------------------------

TEST(LockTableTest, AnUncontendedExclusiveRegistersOneEntryAndTheTableEmptiesOnRelease) {
    // **Not AR2-R2's "an uncontended write touches no table entry for its
    // tuple"** - that claim is about the Keystone stamp being the fast path
    // and becomes testable only at AO-S3, where a writer chooses between
    // the stamp and the table. This table registers what it is asked to
    // register; the cell pins that it registers exactly one and gives it
    // all back.
    auto table = MakeTable();
    LockHoldings h;
    EXPECT_EQ(table->EntryCount(), 0u);

    ASSERT_TRUE(Ask(*table, 1, LockKey::Tuple(kRel, 42), LockMode::kExclusive, h).value().granted);
    EXPECT_EQ(table->EntryCount(), 1u) << "one entry per borrowed unit, and no entry for the "
                                          "transaction itself";
    EXPECT_EQ(h.size(), 1u);
    EXPECT_EQ(table->WaiterCount(LockKey::Tuple(kRel, 42)), 0u);

    table->Release(1, h);
    EXPECT_EQ(table->EntryCount(), 0u)
        << "an entry nobody holds and nobody waits on is erased, so the table measures live "
           "borrows rather than every key ever touched";
    EXPECT_TRUE(h.empty());
}

TEST(LockTableTest, TheUnitKindIsInTheKeyBecauseThreeUnitsShareABound) {
    // What the unit kind in AO-R2's key actually buys. For a tuple with
    // `tuple key != 0` the bound alone already separates it from its relation, so
    // a collision census over many tuples measures the hash rather than the
    // design. The keys that need the unit kind are the three carrying the
    // **same** `lo = 0` (four until the slice unit left at CP-S2a): without
    // it they would be one entry, and a relation `X` would be
    // indistinguishable from a tuple `X` on row 0.
    auto table = MakeTable();
    const LockKey rel = LockKey::Relation(kRel);
    const LockKey tuple0 = LockKey::Tuple(kRel, 0);
    const LockKey range0 = LockKey::Range(kRel, 0, 100);

    EXPECT_FALSE(rel == tuple0);
    EXPECT_FALSE(rel == range0);
    EXPECT_FALSE(tuple0 == range0) << "same relation, same lower bound, different unit";
    // The one pair the unit kind alone tells apart: same relation, same
    // interval `[0, 1)`, different unit.
    EXPECT_FALSE(tuple0 == LockKey::Range(kRel, 0, 1))
        << "same relation, same interval, different unit";
    EXPECT_FALSE(LockKey::Relation(kRel) == LockKey::Relation(kOtherRel));

    // Separated in the table and not merely as values: two transactions
    // taking `X` on the relation and on row 0 both succeed, which they
    // could not if the keys collided into one entry.
    LockHoldings h1;
    LockHoldings h2;
    ASSERT_TRUE(Ask(*table, 1, rel, LockMode::kExclusive, h1).value().granted);
    auto row = Ask(*table, 2, tuple0, LockMode::kExclusive, h2);
    ASSERT_TRUE(row.ok());
    EXPECT_TRUE(row.value().granted);
    EXPECT_EQ(table->EntryCount(), 2u);
    table->Release(1, h1);
    table->Release(2, h2);
}

TEST(LockTableTest, TheTableDoesNotInferTheAncestorChain) {
    // The behaviour above, stated as the obligation it puts on a caller.
    // AR2-R3's design is that a relation `X` conflicts with a tuple `X`
    // beneath it **because the tuple's writer takes `IX` at the relation**
    // - the table checks one unit at a time and infers nothing. A caller
    // that borrows a tuple without the intention chain gets a wrong answer
    // quietly, the `[quiet-wrong]` class AR0 marks; AO-S3 is where callers
    // exist and where the obligation becomes checkable.
    auto table = MakeTable();
    LockHoldings ddl;
    LockHoldings writer;
    ASSERT_TRUE(
        Ask(*table, 1, LockKey::Relation(kRel), LockMode::kExclusive, ddl).value().granted);

    auto no_chain = Ask(*table, 2, LockKey::Tuple(kRel, 5), LockMode::kExclusive, writer);
    ASSERT_TRUE(no_chain.ok());
    EXPECT_TRUE(no_chain.value().granted)
        << "the table cannot see that a relation X is held above this tuple; nothing here is "
           "wrong, and everything about it depends on the caller taking IX first";

    // Taken properly, the same writer is refused at the relation entry -
    // one compatibility check, which is what the intention modes are for.
    LockHoldings proper;
    auto chained =
        Ask(*table, 3, LockKey::Relation(kRel), LockMode::kIntentionExclusive, proper);
    ASSERT_TRUE(chained.ok());
    EXPECT_FALSE(chained.value().granted);
    EXPECT_EQ(chained.value().blocking_txn, 1u);
    table->Release(3, proper);
    table->Release(2, writer);
    table->Release(1, ddl);
}

// ---- `cores = 1` ---------------------------------------------------------

TEST(LockTableTest, AtOneCoreNoLatchIsConstructed) {
    // AO-R9: what compiles out at one core is the **synchronization**,
    // never the wait. The table exists, the conflict is still answered, and
    // no `std::mutex` is built.
    auto one = MakeTable(1);
    EXPECT_FALSE(one->latched());
    EXPECT_EQ(one->partition_count(), kLockPartitions);

    auto eight = MakeTable(8);
    EXPECT_TRUE(eight->latched());
    EXPECT_EQ(eight->partition_count(), kLockPartitions) << "the count is fixed (BP-S6)";

    // The conflict is answered at one core exactly as at eight - finding
    // AO-3 H: two sessions on core 0 conflict today, so a borrow model that
    // no-opped at one core would keep the refusal axis 1 exists to remove.
    LockHoldings h1;
    LockHoldings h2;
    const LockKey key = LockKey::Tuple(kRel, 3);
    ASSERT_TRUE(Ask(*one, 1, key, LockMode::kExclusive, h1).value().granted);
    auto blocked = Ask(*one, 2, key, LockMode::kExclusive, h2);
    ASSERT_TRUE(blocked.ok());
    EXPECT_FALSE(blocked.value().granted);
    EXPECT_EQ(blocked.value().blocking_txn, 1u);
}

// ---- The cap -------------------------------------------------------------

TEST(LockTableTest, TheCapRefusesTheEntryPastItAndNeverTruncates) {
    // AO-R10 at a small cap, so the cell is a test and not a benchmark; the
    // shipped value is `kMaxLocksPerTxnDefault` and asserted below.
    constexpr std::size_t kCap = 64;
    auto table = MakeTable(8, kCap);
    LockHoldings h;

    for (std::uint64_t tuple_key = 0; tuple_key < kCap; ++tuple_key) {
        auto r = Ask(*table, 1, LockKey::Tuple(kRel, tuple_key), LockMode::kExclusive, h);
        ASSERT_TRUE(r.ok()) << "at " << tuple_key;
        ASSERT_TRUE(r.value().granted);
    }
    EXPECT_EQ(h.size(), kCap);

    auto over = Ask(*table, 1, LockKey::Tuple(kRel, kCap), LockMode::kExclusive, h);
    ASSERT_FALSE(over.ok());
    EXPECT_EQ(over.status().code(), StatusCode::kResourceExhausted);
    EXPECT_FALSE(IsRetryable(over.status().code()))
        << "a retry meets the same cap, so the wire's retryable bit must not invite one";

    // Never truncates: the borrows it already held are all still held.
    EXPECT_EQ(h.size(), kCap) << "the refusal added nothing and removed nothing";
    EXPECT_EQ(table->EntryCount(), kCap);

    EXPECT_EQ(kMaxLocksPerTxnDefault, 65536u) << "AO-R10's value; E2 is where it may move";
    auto zero = LockTable::Create(8, 0);
    EXPECT_FALSE(zero.ok()) << "a cap of zero is a disabled lock family, not a cap";
}

TEST(LockTableTest, TheCapsRefusalCarriesItsOwnWireDetail) {
    // `kwp_error_test` owns the golden numbering; this asserts the engine
    // side of the same fact - the detail exists, is `ResourceExhausted`'s,
    // and is not one of the three that were there before (protocol.md §11's
    // details are append-only).
    EXPECT_EQ(static_cast<std::uint16_t>(wire::ResourceDetail::kLockCap), 4);
    EXPECT_NE(wire::ResourceDetail::kLockCap, wire::ResourceDetail::kStatementLimit);
    EXPECT_NE(wire::ResourceDetail::kLockCap, wire::ResourceDetail::kPortalLimit);
    EXPECT_NE(wire::ResourceDetail::kLockCap, wire::ResourceDetail::kPortalIdleTimeout);
}

// ---- The range is keyed in key space -------------------------------------

TEST(LockTableTest, ARangeIsFoundAfterThePageItCameFromChangesItsBounds) {
    // E4, ratified, and re-read as the range unit's by CP-Q11 (a) when the
    // slice unit left (CP-S2a): a range is `(rel_oid, [lo, hi))` in **key
    // space**. The structural half of that claim is what makes it survive a
    // btree leaf division - `LockKey` has no page field, so a division has
    // no identity to invalidate - and the behavioural half is that the
    // fence answers at every key it covers and no other.
    auto table = MakeTable();
    LockHoldings fence_holder;
    const LockKey fence = LockKey::Range(kRel, 100, 200);

    ASSERT_TRUE(Ask(*table, 1, fence, LockMode::kShared, fence_holder).value().granted);
    EXPECT_EQ(table->RelationFenceCount(kRel), 1u);

    // A division would move keys between pages here. Nothing in `fence`
    // named a page, so there is nothing to update and nothing to lose.
    EXPECT_EQ(fence, LockKey::Range(kRel, 100, 200)) << "identity is the bounds and nothing else";
    EXPECT_TRUE(table->FenceCoversKey(kRel, 100, /*txn=*/2));
    EXPECT_TRUE(table->FenceCoversKey(kRel, 150, 2));
    EXPECT_TRUE(table->FenceCoversKey(kRel, 199, 2));
    EXPECT_FALSE(table->FenceCoversKey(kRel, 200, 2)) << "the upper bound is exclusive";
    EXPECT_FALSE(table->FenceCoversKey(kRel, 99, 2));
    EXPECT_FALSE(table->FenceCoversKey(kOtherRel, 150, 2)) << "a fence is one relation's";

    // The holder's own fence does not block the holder.
    EXPECT_FALSE(table->FenceCoversKey(kRel, 150, /*txn=*/1));

    table->Release(1, fence_holder);
    EXPECT_EQ(table->RelationFenceCount(kRel), 0u);
    EXPECT_FALSE(table->FenceCoversKey(kRel, 150, 2));
}

TEST(LockTableTest, TheFenceCounterIsTheProbesGateAndARelationLockIsNotAFence) {
    // AO-R3's fast path in place of a persisted lock bit: a writer reads
    // this counter on the `IX` it takes anyway and probes only when it is
    // nonzero. A relation-level `S` is deliberately not counted - it
    // conflicts with the writer's `IX` at the relation entry itself, so the
    // writer never reaches the probe.
    auto table = MakeTable();
    LockHoldings rel_s;
    ASSERT_TRUE(Ask(*table, 1, LockKey::Relation(kRel), LockMode::kShared, rel_s).value().granted);
    EXPECT_EQ(table->RelationFenceCount(kRel), 0u)
        << "a relation `S` is caught by the intention rule, not by the probe";

    LockHoldings writer;
    auto ix = Ask(*table, 2, LockKey::Relation(kRel), LockMode::kIntentionExclusive, writer);
    ASSERT_TRUE(ix.ok());
    EXPECT_FALSE(ix.value().granted) << "IX against S at the relation is one compatibility check";

    // A refused acquire raises no counter it does not hold.
    LockHoldings fence_waiter;
    LockHoldings fence_holder;
    const LockKey fence = LockKey::Range(kOtherRel, 0, 50);
    ASSERT_TRUE(Ask(*table, 3, fence, LockMode::kShared, fence_holder).value().granted);
    EXPECT_EQ(table->RelationFenceCount(kOtherRel), 1u);
    auto refused = Ask(*table, 4, fence, LockMode::kExclusive, fence_waiter);
    ASSERT_TRUE(refused.ok());
    EXPECT_FALSE(refused.value().granted);
    EXPECT_EQ(table->RelationFenceCount(kOtherRel), 1u)
        << "the refused `X` is not a fence and must not have raised the counter";
}

TEST(LockTableTest, ACappedTransactionIsRefusedRatherThanQueued) {
    // The cap is checked before the conflict, so a transaction at its cap
    // meets the refusal immediately. Queuing it would make it wait for a
    // grant this same check refuses on arrival - a wait ending in the
    // refusal it was already owed.
    constexpr std::size_t kCap = 2;
    auto table = MakeTable(8, kCap);
    LockHoldings capped;
    LockHoldings other;

    ASSERT_TRUE(
        Ask(*table, 1, LockKey::Tuple(kRel, 1), LockMode::kExclusive, capped).value().granted);
    ASSERT_TRUE(
        Ask(*table, 1, LockKey::Tuple(kRel, 2), LockMode::kExclusive, capped).value().granted);
    const LockKey contended = LockKey::Tuple(kRel, 3);
    ASSERT_TRUE(Ask(*table, 9, contended, LockMode::kExclusive, other).value().granted);

    auto over = Ask(*table, 1, contended, LockMode::kExclusive, capped);
    ASSERT_FALSE(over.ok()) << "the cap answers before the conflict does";
    EXPECT_EQ(over.status().code(), StatusCode::kResourceExhausted);
    EXPECT_EQ(table->WaiterCount(contended), 0u) << "and nothing was queued behind it";

    // A borrow it already covers still succeeds at the cap: a re-borrow
    // spends nothing, so the covering test runs first.
    auto repeat = Ask(*table, 1, LockKey::Tuple(kRel, 1), LockMode::kExclusive, capped);
    ASSERT_TRUE(repeat.ok());
    EXPECT_TRUE(repeat.value().granted);
    EXPECT_EQ(capped.size(), kCap) << "and spent nothing";

    table->Release(1, capped);
    table->Release(9, other);
}

TEST(LockTableTest, AFenceIsSharedOrExclusiveAndOnlyOverAKeyInterval) {
    // AR2 §2 defines a gap lock as "an `S` **or `X`** fence" (on a slice
    // until CP-S2a, on a range since), and AR2 §3's assertion row took `X`
    // on the interval when the writer changes the group's state. The probe
    // matches both: a gate that saw only `S` would miss half the fences AR2
    // defines.
    auto table = MakeTable();
    LockHoldings x_fence;
    ASSERT_TRUE(Ask(*table, 1, LockKey::Range(kRel, 10, 20), LockMode::kExclusive, x_fence)
                    .value()
                    .granted);
    EXPECT_EQ(table->RelationFenceCount(kRel), 1u);
    EXPECT_TRUE(table->FenceCoversKey(kRel, 15, /*txn=*/2));

    // A range is a fence unit too - a mover borrows one (AR2-R13).
    LockHoldings range_fence;
    ASSERT_TRUE(
        Ask(*table, 3, LockKey::Range(kOtherRel, 0, 64), LockMode::kExclusive, range_fence)
            .value()
            .granted);
    EXPECT_TRUE(table->FenceCoversKey(kOtherRel, 30, 4));

    // A tuple `X` is not a fence: its conflict is found by looking its own
    // key up, which is the ordinary row lock and not a probe.
    LockHoldings row;
    ASSERT_TRUE(Ask(*table, 5, LockKey::Tuple(kOtherRel, 500), LockMode::kExclusive, row)
                    .value()
                    .granted);
    EXPECT_FALSE(table->FenceCoversKey(kOtherRel, 500, 6))
        << "a row lock is not a gap lock; a probe reporting it would refuse writers the tuple key "
           "itself is responsible for";

    table->Release(1, x_fence);
    table->Release(3, range_fence);
    table->Release(5, row);
    EXPECT_EQ(table->RelationFenceCount(kRel), 0u);
}

TEST(LockTableTest, AReleaseThatRemovesNoHolderLeavesTheFenceCounterAlone) {
    // The counter is lowered only when a holder was actually removed. An
    // unconditional decrement underflows to 2^64-1 on a double release, and
    // a permanently nonzero gate sends every writer on the relation through
    // the all-partition scan for the life of the instance - the defect this
    // stage's review found and fixed.
    auto table = MakeTable();
    LockHoldings h;
    const LockKey fence = LockKey::Range(kRel, 0, 10);
    ASSERT_TRUE(Ask(*table, 1, fence, LockMode::kShared, h).value().granted);
    EXPECT_EQ(table->RelationFenceCount(kRel), 1u);

    table->Release(1, h);
    EXPECT_EQ(table->RelationFenceCount(kRel), 0u);

    // Releasing a transaction that holds nothing is a no-op, not an
    // underflow. `LockHoldings` is move-only, so the two-owners route the
    // review used to provoke this is closed at compile time; the arithmetic
    // is pinned anyway.
    table->Release(1, h);
    EXPECT_EQ(table->RelationFenceCount(kRel), 0u);
    EXPECT_EQ(table->EntryCount(), 0u);
}

// ---- Partitions ----------------------------------------------------------

TEST(LockTableTest, DistinctPartitionsCarryDistinctLatchesAndDisjointBorrowsAllGrant) {
    // Two claims, and the cell is named for both because neither alone is
    // "never serialize". **Structural**: two keys in different partitions
    // are serialized by different `Latch` objects, and two threads holding
    // different mutexes cannot wait on each other - that is
    // non-serialization, and the only form of it a unit test can establish
    // (a timing measurement is AO-S7's). **Behavioural**: eight threads
    // taking disjoint borrows are all granted and give everything back,
    // which is a data-race check rather than a concurrency one.
    auto table = MakeTable(8);
    const LockKey a = LockKey::Tuple(kRel, 1);
    LockKey b = LockKey::Tuple(kRel, 2);
    for (std::uint64_t tuple_key = 2; tuple_key < 4096; ++tuple_key) {
        b = LockKey::Tuple(kRel, tuple_key);
        if (table->PartitionOf(b) != table->PartitionOf(a)) break;
    }
    ASSERT_NE(table->PartitionOf(a), table->PartitionOf(b));
    ASSERT_NE(table->LatchOf(a), nullptr) << "at eight cores the partitions are latched";
    EXPECT_NE(table->LatchOf(a), table->LatchOf(b))
        << "different partitions, different mutexes: neither thread can block the other";
    EXPECT_EQ(table->LatchOf(a), table->LatchOf(LockKey::Tuple(kRel, 1)))
        << "and one partition is one mutex, so a key always serializes with itself";

    constexpr int kThreads = 8;
    constexpr int kPerThread = 500;
    std::atomic<int> granted{0};
    std::atomic<int> refused{0};
    std::vector<std::thread> threads;
    threads.reserve(kThreads);
    for (int t = 0; t < kThreads; ++t) {
        threads.emplace_back([&, t] {
            LockHoldings h;
            for (int i = 0; i < kPerThread; ++i) {
                // Disjoint by construction: thread t owns every key with
                // `tuple key % kThreads == t`, so no two threads ever meet on a
                // unit and every acquire must be granted.
                const std::uint64_t tuple_key =
                    static_cast<std::uint64_t>(i) * kThreads + static_cast<std::uint64_t>(t);
                auto r = Ask(*table, static_cast<std::uint64_t>(t) + 1,
                                        LockKey::Tuple(kRel, tuple_key), LockMode::kExclusive, h);
                if (r.ok() && r.value().granted) {
                    granted.fetch_add(1, std::memory_order_relaxed);
                } else {
                    refused.fetch_add(1, std::memory_order_relaxed);
                }
            }
            table->Release(static_cast<std::uint64_t>(t) + 1, h);
        });
    }
    for (std::thread& th : threads) th.join();

    EXPECT_EQ(granted.load(), kThreads * kPerThread);
    EXPECT_EQ(refused.load(), 0);
    EXPECT_EQ(table->EntryCount(), 0u) << "every thread released everything it took";
}

TEST(LockTableTest, ContendedThreadsOnOneUnitProduceExactlyOneHolder) {
    // The other half of the same property: when eight threads *do* meet on
    // one unit, the table admits exactly one and names it to the other
    // seven. Without the partition latch this is where a lost update would
    // appear as two granted exclusives.
    auto table = MakeTable(8);
    const LockKey key = LockKey::Tuple(kRel, 77);
    constexpr int kThreads = 8;

    std::atomic<int> granted{0};
    std::atomic<int> blocked{0};
    std::vector<std::thread> threads;
    std::vector<LockHoldings> holdings(kThreads);
    std::vector<Asked> asked(kThreads);
    threads.reserve(kThreads);
    for (int t = 0; t < kThreads; ++t) {
        threads.emplace_back([&, t] {
            auto r = Ask(*table, static_cast<std::uint64_t>(t) + 1, key, LockMode::kExclusive,
                         holdings[static_cast<std::size_t>(t)]);
            ASSERT_TRUE(r.ok());
            asked[static_cast<std::size_t>(t)] = r.value();
            if (r.value().granted) {
                granted.fetch_add(1, std::memory_order_relaxed);
            } else {
                EXPECT_NE(r.value().blocking_txn, 0u);
                blocked.fetch_add(1, std::memory_order_relaxed);
            }
        });
    }
    for (std::thread& th : threads) th.join();

    EXPECT_EQ(granted.load(), 1) << "an exclusive borrow admits exactly one holder";
    EXPECT_EQ(blocked.load(), kThreads - 1);
    EXPECT_EQ(table->WaiterCount(key), static_cast<std::size_t>(kThreads - 1))
        << "every refused ask left its wake registration, which is what a decide reads before it probes";

    // **The slot half, under a latch that is real.** Every reactor cell in
    // this file runs at one core, where `LatchGuard(nullptr)` is a no-op -
    // so without this the claim the stage rests on (the clear and the wake
    // serialize on one partition latch) has no executing coverage at all.
    // Here eight threads met on one key at eight cores, so the latch did
    // the work; the winner now decides and every loser must see its slot.
    std::size_t with_slot = 0;
    for (const Asked& a : asked) {
        if (a.wake.slot != nullptr) ++with_slot;
    }
    EXPECT_EQ(with_slot, static_cast<std::size_t>(kThreads - 1))
        << "every refusal hands back the slot it registered";

    for (int t = 0; t < kThreads; ++t) {
        table->Release(static_cast<std::uint64_t>(t) + 1, holdings[static_cast<std::size_t>(t)]);
    }
    for (const Asked& a : asked) {
        if (a.wake.slot == nullptr) continue;
        EXPECT_TRUE(LockWaitReady(a.wake.slot)) << "the winner's release woke every loser";
        table->DropWake(a.wake.key, a.wake.slot);
    }
    EXPECT_EQ(table->EntryCount(), 0u)
        << "no holder, no waiter, no entry once each loser dropped its registration";
}

// ---- TXN-AC-001 H1: one advisory key is one lock, two are two -------------

// Where a mask, a sign extension or a wrapped bound would fold two keys: ids
// that differ in bit 63 alone (0 and the least, -1 and the greatest), the
// edges of both types, and a class equal to a live relation's oid.
constexpr std::int64_t kAdvisoryIds[] = {0, 1, -1, 42, INT64_MIN + 42, INT64_MIN, INT64_MAX,
                                         INT32_MIN, INT32_MAX};
constexpr std::int32_t kAdvisoryClasses[] = {
    0, 1, -1, INT32_MIN, INT32_MAX, static_cast<std::int32_t>(kRel)};

TEST(LockTableTest, EveryAdvisoryKeyIsItsOwnLock) {
    for (std::uint32_t cores : {1u, 8u}) {
        SCOPED_TRACE(cores);
        auto table = MakeTable(cores);
        std::vector<LockKey> keys;
        for (std::int32_t cls : kAdvisoryClasses) {
            for (std::int64_t id : kAdvisoryIds) {
                keys.push_back(LockKey::Advisory(cls, id));
                EXPECT_EQ(LockKey::AdvisoryClass(keys.back().rel_oid), cls);
                EXPECT_EQ(LockKey::AdvisoryId(keys.back().lo), id);
            }
        }
        // All of them held exclusive at once, each by another transaction.
        std::vector<LockHoldings> holdings(keys.size());
        for (std::size_t i = 0; i < keys.size(); ++i) {
            auto r = table->TryAcquire(i + 1, keys[i], LockMode::kExclusive, holdings[i]);
            ASSERT_TRUE(r.ok());
            EXPECT_TRUE(r.value()) << "key " << i << " met another key";
        }
        EXPECT_EQ(table->EntryCount(), keys.size());
        // And each is held: a stranger is refused by its holder and no other.
        LockHoldings stranger;
        for (std::size_t i = 0; i < keys.size(); ++i) {
            for (LockMode mode : {LockMode::kShared, LockMode::kExclusive}) {
                std::uint64_t blocker = 0;
                auto r = table->TryAcquire(9999, keys[i], mode, stranger, &blocker);
                ASSERT_TRUE(r.ok());
                EXPECT_FALSE(r.value());
                EXPECT_EQ(blocker, i + 1);
            }
        }
        for (std::size_t i = 0; i < keys.size(); ++i) table->Release(i + 1, holdings[i]);
        EXPECT_EQ(table->EntryCount(), 0u);
    }
}

TEST(LockTableTest, AnAdvisoryKeyMeetsNoUnitOfTheRelationItsClassEquals) {
    constexpr std::int32_t kClass = static_cast<std::int32_t>(kRel);
    const LockKey units[] = {LockKey::Relation(kRel), LockKey::Range(kRel, 0, ~std::uint64_t{0}),
                             LockKey::Tuple(kRel, 42), LockKey::IndexKey(kRel, 42)};
    for (const LockKey& unit : units) {
        for (std::int64_t id : kAdvisoryIds) {
            SCOPED_TRACE(std::string(LockUnitName(unit.unit)) + " " + std::to_string(id));
            const LockKey advisory = LockKey::Advisory(kClass, id);
            EXPECT_FALSE(advisory.Overlaps(unit));
            EXPECT_FALSE(unit.Overlaps(advisory));
            // By the unit's name, whatever interval the key carries.
            EXPECT_FALSE(unit.Overlaps(LockKey{kRel, LockUnit::kAdvisory, 42, 43}));
            // Either order: a range taken second scans for what it meets, and
            // an advisory key taken second must probe for no fence.
            for (bool advisory_first : {true, false}) {
                auto table = MakeTable();
                LockHoldings a;
                LockHoldings b;
                const LockKey& first = advisory_first ? advisory : unit;
                const LockKey& second = advisory_first ? unit : advisory;
                EXPECT_TRUE(Ask(*table, 1, first, LockMode::kExclusive, a).value().granted);
                EXPECT_TRUE(Ask(*table, 2, second, LockMode::kExclusive, b).value().granted);
                table->Release(1, a);
                table->Release(2, b);
                EXPECT_EQ(table->RelationFenceCount(kRel), 0u);
                EXPECT_EQ(table->EntryCount(), 0u);
            }
        }
    }
    // It raises no fence count, so it costs no writer of that relation a scan.
    auto table = MakeTable();
    LockHoldings a;
    ASSERT_TRUE(Ask(*table, 1, LockKey::Advisory(kClass, 42), LockMode::kExclusive, a)
                    .value()
                    .granted);
    EXPECT_EQ(table->RelationFenceCount(kRel), 0u);
}

TEST(LockTableTest, AnAdvisoryKeyIsSharedUpgradedAndCoveredByTheTablesOwnRules) {
    // R3. A covered ask adds nothing; `X` over `S` is a second entry, asked
    // against the other holders; two that both upgrade are a cycle.
    auto table = MakeTable();
    const LockKey key = LockKey::Advisory(7, -1);
    LockHoldings a;
    LockHoldings b;
    ASSERT_TRUE(Ask(*table, 1, key, LockMode::kShared, a).value().granted);
    ASSERT_TRUE(Ask(*table, 1, key, LockMode::kShared, a).value().granted);
    EXPECT_EQ(a.size(), 1u);
    ASSERT_TRUE(Ask(*table, 2, key, LockMode::kShared, b).value().granted);

    auto a_up = Ask(*table, 1, key, LockMode::kExclusive, a);
    ASSERT_TRUE(a_up.ok());
    ASSERT_FALSE(a_up.value().granted) << "an upgrade passed over another's share";
    EXPECT_EQ(a_up.value().blocking_txn, 2u);
    EXPECT_FALSE(table->NoteWaitFor(1, 2));
    auto b_up = Ask(*table, 2, key, LockMode::kExclusive, b);
    ASSERT_TRUE(b_up.ok());
    ASSERT_FALSE(b_up.value().granted);
    EXPECT_TRUE(table->NoteWaitFor(2, b_up.value().blocking_txn)) << "the second is the victim";

    table->DropWake(b_up.value().wake.key, b_up.value().wake.slot);
    table->Release(2, b);
    EXPECT_TRUE(LockWaitReady(a_up.value().wake.slot));
    ASSERT_TRUE(Ask(*table, 1, key, LockMode::kExclusive, a).value().granted);
    EXPECT_EQ(a.size(), 2u);
    ASSERT_TRUE(Ask(*table, 1, key, LockMode::kShared, a).value().granted);
    EXPECT_EQ(a.size(), 2u) << "covered by the exclusive hold";
    table->Release(1, a);
    EXPECT_EQ(table->EntryCount(), 0u);
    EXPECT_EQ(table->WaitEdgeCount(), 0u);
}

TEST(LockTableTest, NoInterleavingGrantsAnAdvisoryKeyInConflictingModes) {
    // H1 under threads: every grant is checked against a ledger the holders
    // keep beside the table - a share adds 1, an exclusive `kX` - written
    // after the grant and taken back before the release, so a sum that does
    // not match is two conflicting grants standing at once.
    auto table = MakeTable(8);
    constexpr int kThreads = 8;
    constexpr int kRounds = 4000;
    constexpr std::int64_t kX = 1000;
    const LockKey keys[] = {LockKey::Advisory(1, 0), LockKey::Advisory(1, INT64_MIN)};
    std::atomic<std::int64_t> ledger[2] = {};
    std::atomic<int> wrong{0};
    std::atomic<int> upgrades{0};
    std::vector<std::thread> threads;
    for (int t = 0; t < kThreads; ++t) {
        threads.emplace_back([&, t] {
            LockHoldings held;
            for (int i = 0; i < kRounds; ++i) {
                const std::uint64_t txn = static_cast<std::uint64_t>(t * kRounds + i + 1);
                const std::size_t k = static_cast<std::size_t>((i + t) % 2);
                const bool share_first = (i / 2 + t) % 3 != 0;
                std::int64_t mine = 0;
                if (share_first && table->TryAcquire(txn, keys[k], LockMode::kShared, held).value()) {
                    if (ledger[k].fetch_add(1) >= kX) wrong.fetch_add(1);
                    mine = 1;
                    std::this_thread::yield();
                }
                if (table->TryAcquire(txn, keys[k], LockMode::kExclusive, held).value()) {
                    if (ledger[k].fetch_add(kX) != mine) wrong.fetch_add(1);
                    if (mine != 0) upgrades.fetch_add(1);
                    mine += kX;
                    std::this_thread::yield();
                }
                ledger[k].fetch_sub(mine);
                table->Release(txn, held);
            }
        });
    }
    for (std::thread& th : threads) th.join();
    EXPECT_EQ(wrong.load(), 0) << "two transactions held one key in conflicting modes";
    EXPECT_GT(upgrades.load(), 0) << "no share was upgraded, so the cell proved half";
    EXPECT_EQ(table->EntryCount(), 0u);
}

// ---- AO-S2: the wait and the wake, on one reactor ------------------------

// A two-session fixture on one reactor. AO-3's finding L records that none
// existed: the nearest shape (`tests/txn_session_test.cpp`'s two sessions
// on one dispatcher) runs over `Dispatch()`, which is synchronous and
// **cannot park**, so it could never have shown a wait. This is that pair
// moved onto a real `sched::Scheduler`, which is what makes the park
// observable at all.
class LockWaitOnOneReactor : public ::testing::Test {
protected:
    sched::ManualClock clock;
    sched::NullIoBackend io;
    sched::Scheduler scheduler{clock, io};
    std::unique_ptr<LockTable> table = MakeTable(1);

    // One transaction's whole life as a coroutine: take the borrow,
    // parking for it if somebody else holds it, then wait to be told to
    // decide, then release.
    struct Session {
        LockHoldings holdings;
        // `pred` and `decide_pred` must be members: `WaitUntil` holds a
        // `const std::function<bool()>*`, so the object outlives the
        // frame's suspension.
        std::function<bool()> pred;
        bool granted = false;
        bool released = false;
        int parks = 0;
        bool may_decide = false;
        std::function<bool()> decide_pred;
    };

    sched::Coro Borrow(Session& s, std::uint64_t txn, LockKey key, LockMode mode) {
        for (;;) {
            auto r = Ask(*table, txn, key, mode, s.holdings);
            if (!r.ok()) co_return r.status();
            if (r.value().granted) break;
            // **The park.** The predicate reads the slot and nothing else -
            // it must not reach the table, because it runs once per reactor
            // iteration for as long as the wait lasts.
            ++s.parks;
            s.pred = [slot = r.value().wake.slot] { return LockWaitReady(slot); };
            co_await sched::WaitUntil{&s.pred};
            // **And the re-check**, which is the loop going round again.
            // AO-3's finding G: a wait breaks the premise that nothing
            // suspends between reading a header and overwriting it, so the
            // grant is never assumed from the wake.
        }
        s.granted = true;

        s.decide_pred = [&s] { return s.may_decide; };
        co_await sched::WaitUntil{&s.decide_pred};

        table->Release(txn, s.holdings);
        s.released = true;
        co_return Status::OK();
    }

    void Run(int iterations) {
        for (int i = 0; i < iterations; ++i) scheduler.RunOnce();
    }
};

TEST_F(LockWaitOnOneReactor, T2ParksOnT1sRowAndProceedsWhenT1Decides) {
    const LockKey row = LockKey::Tuple(kRel, 5);
    Session t1;
    Session t2;
    scheduler.Submit(
        sched::MakeCoroTask(sched::SchedulingGroup::kForeground, Borrow(t1, 1, row, LockMode::kExclusive)));
    scheduler.Submit(
        sched::MakeCoroTask(sched::SchedulingGroup::kForeground, Borrow(t2, 2, row, LockMode::kExclusive)));

    Run(4);
    EXPECT_TRUE(t1.granted) << "the first asker holds the row";
    EXPECT_FALSE(t2.granted);
    EXPECT_EQ(t2.parks, 1) << "the second asker parked rather than being refused - axis 1, the "
                              "whole point of M2";
    EXPECT_EQ(table->WaiterCount(row), 1u);

    // The reactor keeps turning and the parked task costs a predicate call
    // per iteration and no resume (`sched.md` §3: waiting is suspension,
    // not occupation).
    Run(20);
    EXPECT_FALSE(t2.granted) << "nothing granted it while the holder still held";
    EXPECT_EQ(t2.parks, 1) << "and it did not spin round the acquire loop";

    // T1 decides. Its release wakes the queue.
    t1.may_decide = true;
    Run(4);
    EXPECT_TRUE(t1.released);
    EXPECT_TRUE(t2.granted) << "the woken waiter re-asked and was granted";
    EXPECT_EQ(table->WaiterCount(row), 0u);

    t2.may_decide = true;
    Run(4);
    EXPECT_TRUE(t2.released);
    EXPECT_EQ(table->EntryCount(), 0u) << "Release leaves no entry";
}

// ---- AO-R6: the borrows go back at the decide, and last ----------------

// The manager half of AO-S2. Without a cell here the two `Release` calls
// added to `Commit` and `Abort` never execute in the suite - nothing else
// in the tree constructs a `TransactionManager` with a lock table, since
// AO-S3 is the stage that wires one - and the ordering AO-R6 turns on
// would be pinned by nothing.
class BorrowsReleasedAtDecide : public ::testing::Test {
protected:
    void SetUp() override {
        superblock_ = server::SuperBlock::CreateFresh(/*now_unix_seconds=*/1000);
        ids_ = std::make_unique<TrxIdSequence>(superblock_);
        undo_ = std::make_unique<UndoLog>(store_, /*wal=*/nullptr);
        table_ = MakeTable(1);
        mgr_ = std::make_unique<TransactionManager>(*ids_, *undo_, store_, /*wal=*/nullptr,
                                                    /*visibility=*/nullptr, /*core=*/0,
                                                    table_.get());
    }

    Transaction* Begin() {
        auto txn = mgr_->Begin(IsolationLevel::kReadCommitted);
        EXPECT_TRUE(txn.ok()) << txn.status().message();
        return txn.ok() ? txn.value() : nullptr;
    }

    storage::InMemoryPageStore store_;
    server::SuperBlock superblock_{};
    std::unique_ptr<TrxIdSequence> ids_;
    std::unique_ptr<UndoLog> undo_;
    std::unique_ptr<LockTable> table_;
    std::unique_ptr<TransactionManager> mgr_;
};

TEST_F(BorrowsReleasedAtDecide, ACommitGivesEveryBorrowBackAndWakesWhoWasQueued) {
    Transaction* t1 = Begin();
    ASSERT_NE(t1, nullptr);
    const LockKey row = LockKey::Tuple(kRel, 31);
    ASSERT_TRUE(Ask(*table_, t1->id(), LockKey::Relation(kRel),
                                LockMode::kIntentionExclusive, t1->borrows())
                    .value()
                    .granted);
    ASSERT_TRUE(Ask(*table_, t1->id(), row, LockMode::kExclusive, t1->borrows())
                    .value()
                    .granted);
    EXPECT_EQ(t1->borrows().size(), 2u);
    EXPECT_EQ(table_->EntryCount(), 2u);

    // A second transaction queues behind the row.
    LockHoldings peer;
    auto refused = Ask(*table_, 999, row, LockMode::kExclusive, peer);
    ASSERT_TRUE(refused.ok());
    ASSERT_FALSE(refused.value().granted);
    ASSERT_FALSE(LockWaitReady(refused.value().wake.slot));

    ASSERT_TRUE(mgr_->Commit(*t1, wal::DurabilityClass::kGroup).ok());
    EXPECT_TRUE(t1->borrows().empty()) << "the decide gave them all back";
    EXPECT_TRUE(LockWaitReady(refused.value().wake.slot)) << "and woke who was queued behind them";
    EXPECT_EQ(table_->WaiterCount(row), 1u) << "a wake is not a grant";

    // The peer re-asks and is now admitted, which is the wait ending in the
    // grant it waited for rather than in a refusal.
    auto retry = Ask(*table_, 999, row, LockMode::kExclusive, peer);
    ASSERT_TRUE(retry.ok());
    EXPECT_TRUE(retry.value().granted);
    table_->Release(999, peer);
    EXPECT_EQ(table_->EntryCount(), 0u);
}

TEST_F(BorrowsReleasedAtDecide, AnAbortGivesThemBackToo) {
    // AO-5's S2 row asks for the abort arm by name. It is the same release
    // on the same list, reached after the compensations have already put
    // every page back - so a waiter woken here reads the prior version
    // rather than a half-undone one.
    Transaction* t1 = Begin();
    ASSERT_NE(t1, nullptr);
    const LockKey row = LockKey::Tuple(kRel, 32);
    ASSERT_TRUE(Ask(*table_, t1->id(), row, LockMode::kExclusive, t1->borrows())
                    .value()
                    .granted);
    LockHoldings peer;
    auto refused = Ask(*table_, 999, row, LockMode::kExclusive, peer);
    ASSERT_TRUE(refused.ok());
    ASSERT_FALSE(refused.value().granted);

    ASSERT_TRUE(mgr_->Abort(*t1).ok());
    EXPECT_TRUE(LockWaitReady(refused.value().wake.slot));
    auto retry = Ask(*table_, 999, row, LockMode::kExclusive, peer);
    ASSERT_TRUE(retry.ok());
    EXPECT_TRUE(retry.value().granted) << "the loser's row is free the moment it decides";
    table_->Release(999, peer);
    EXPECT_EQ(table_->EntryCount(), 0u);
}

TEST_F(BorrowsReleasedAtDecide, AManagerTornDownWithALiveTransactionGivesItsBorrowsBack) {
    // The lock table is the instance's and outlives a core's manager. A
    // transaction still open at teardown would otherwise leave its holders
    // in the table forever, with every waiter behind them parked forever.
    Transaction* t1 = Begin();
    ASSERT_NE(t1, nullptr);
    ASSERT_TRUE(Ask(*table_, t1->id(), LockKey::Tuple(kRel, 33), LockMode::kExclusive,
                                t1->borrows())
                    .value()
                    .granted);
    EXPECT_EQ(table_->EntryCount(), 1u);

    mgr_.reset();
    EXPECT_EQ(table_->EntryCount(), 0u)
        << "the transactions ceased to exist, so their tenancies did too";
}

TEST_F(BorrowsReleasedAtDecide, AnAdvisoryKeyGoesWithTheTransactionHoweverItEnds) {
    // TXN-AC-001 H3 at the table: a commit, an abort and a manager torn down
    // each give the key back, wake who waited, and leave no entry and no edge.
    enum class End { kCommit, kAbort, kTeardown };
    const LockKey key = LockKey::Advisory(1001, 42);
    for (End end : {End::kCommit, End::kAbort, End::kTeardown}) {
        SCOPED_TRACE(static_cast<int>(end));
        Transaction* holder = Begin();
        ASSERT_NE(holder, nullptr);
        // Held at both modes: two holder records, both to be released.
        for (LockMode mode : {LockMode::kShared, LockMode::kExclusive}) {
            ASSERT_TRUE(
                Ask(*table_, holder->id(), key, mode, holder->borrows()).value().granted);
        }
        EXPECT_EQ(holder->borrows().size(), 2u) << "no silent upgrade";
        LockHoldings peer;
        auto refused = Ask(*table_, 999, key, LockMode::kShared, peer);
        ASSERT_TRUE(refused.ok());
        ASSERT_FALSE(refused.value().granted);
        EXPECT_EQ(refused.value().blocking_txn, holder->id());
        ASSERT_FALSE(table_->NoteWaitFor(999, holder->id()));
        ASSERT_FALSE(table_->NoteWaitFor(holder->id(), 998));

        switch (end) {
            case End::kCommit:
                ASSERT_TRUE(mgr_->Commit(*holder, wal::DurabilityClass::kGroup).ok());
                break;
            case End::kAbort:
                ASSERT_TRUE(mgr_->Abort(*holder).ok());
                break;
            case End::kTeardown:
                mgr_.reset();  // the last arm: nothing begins after it
                break;
        }
        EXPECT_TRUE(LockWaitReady(refused.value().wake.slot));
        EXPECT_EQ(table_->WaitEdgeCount(), 1u) << "the holder's own edge outlived it";
        table_->ClearWaitFor(999);
        EXPECT_TRUE(Ask(*table_, 999, key, LockMode::kExclusive, peer).value().granted);
        table_->Release(999, peer);
        EXPECT_EQ(table_->EntryCount(), 0u);
        EXPECT_EQ(table_->WaitEdgeCount(), 0u);
    }
}

TEST_F(BorrowsReleasedAtDecide, AnAdvisoryKeyIsNoWriteAndAnyOtherUnitHeldExclusiveIs) {
    // R9: left out by its unit, never by its mode.
    Transaction* t = Begin();
    ASSERT_NE(t, nullptr);
    ASSERT_TRUE(
        Ask(*table_, t->id(), LockKey::Advisory(1, 5), LockMode::kExclusive, t->borrows())
            .value()
            .granted);
    EXPECT_TRUE(t->wrote_nothing()) << "a transaction that only locked reads as a writer";
    // The same two numbers as a row's: the unit is all that differs.
    for (const LockKey& unit : {LockKey::Tuple(1, 5), LockKey::IndexKey(1, 5),
                                LockKey::Range(1, 5, 6), LockKey::Relation(1)}) {
        SCOPED_TRACE(LockUnitName(unit.unit));
        ASSERT_TRUE(
            Ask(*table_, t->id(), unit, LockMode::kExclusive, t->borrows()).value().granted);
        EXPECT_FALSE(t->wrote_nothing()) << "a write unit was left out beside an advisory key";
        table_->ReleaseOne(t->id(), unit, LockMode::kExclusive, t->borrows());
        EXPECT_TRUE(t->wrote_nothing());
    }
    ASSERT_TRUE(mgr_->Abort(*t).ok());
}

TEST_F(LockWaitOnOneReactor, ThreeWaitersOnOneRowAreAllWokenAndOneWins) {
    // A wake is not a grant. All three re-ask; one is granted and the other
    // two queue again on the slots they already hold - which is why handing
    // the same waiter a fresh slot on a re-ask would strand the predicate
    // the first park is still holding.
    const LockKey row = LockKey::Tuple(kRel, 7);
    Session holder;
    Session a;
    Session b;
    Session c;
    scheduler.Submit(sched::MakeCoroTask(sched::SchedulingGroup::kForeground,
                                         Borrow(holder, 1, row, LockMode::kExclusive)));
    std::uint64_t next = 10;
    for (auto* s : {&a, &b, &c}) {
        scheduler.Submit(sched::MakeCoroTask(sched::SchedulingGroup::kForeground,
                                             Borrow(*s, next++, row, LockMode::kExclusive)));
    }
    Run(6);
    ASSERT_TRUE(holder.granted);
    EXPECT_EQ(table->WaiterCount(row), 3u);

    holder.may_decide = true;
    Run(6);
    const int granted = static_cast<int>(a.granted) + static_cast<int>(b.granted) +
                        static_cast<int>(c.granted);
    EXPECT_EQ(granted, 1) << "an exclusive borrow admits one, whoever the reactor reached first";
    EXPECT_EQ(table->WaiterCount(row), 2u) << "the other two re-asked and queued again";
    EXPECT_GE(a.parks + b.parks + c.parks, 4)
        << "each parked once, and the two that lost the re-ask parked a second time";
}

TEST_F(LockWaitOnOneReactor, ACompatibleWaiterIsGrantedWithoutDisturbingTheHolder) {
    // Two readers do not queue at all: `S` against `S` is compatible, so
    // the second is granted on its first ask and never parks. The cell
    // exists because a lock manager that queued every second arrival would
    // pass every conflict test in this file and still serialize reads.
    const LockKey fence = LockKey::Range(kRel, 0, 100);
    Session first;
    Session second;
    scheduler.Submit(sched::MakeCoroTask(sched::SchedulingGroup::kForeground,
                                         Borrow(first, 1, fence, LockMode::kShared)));
    scheduler.Submit(sched::MakeCoroTask(sched::SchedulingGroup::kForeground,
                                         Borrow(second, 2, fence, LockMode::kShared)));
    Run(4);
    EXPECT_TRUE(first.granted);
    EXPECT_TRUE(second.granted);
    EXPECT_EQ(second.parks, 0);
    EXPECT_EQ(table->WaiterCount(fence), 0u);
    EXPECT_EQ(table->RelationFenceCount(kRel), 2u) << "two fences, two counts";

    first.may_decide = true;
    second.may_decide = true;
    Run(4);
    EXPECT_EQ(table->RelationFenceCount(kRel), 0u);
    EXPECT_EQ(table->EntryCount(), 0u);
}

TEST(LockTableTest, AWakeIsNotAGrant) {
    // `WakeWaiters` flips slots and changes no holder. Stated as its own
    // cell because the alternative design - handing the grant out at wake
    // time - is the one that loses a lock: the grant would be decided under
    // the releasing transaction's latch and consumed after it, with nothing
    // holding the unit in between.
    auto table = MakeTable();
    const LockKey key = LockKey::Tuple(kRel, 21);
    LockHoldings holder;
    LockHoldings waiter;
    ASSERT_TRUE(Ask(*table, 1, key, LockMode::kExclusive, holder).value().granted);
    auto refused = Ask(*table, 2, key, LockMode::kExclusive, waiter);
    ASSERT_TRUE(refused.ok());
    ASSERT_FALSE(refused.value().granted);
    ASSERT_NE(refused.value().wake.slot, nullptr) << "a refusal always carries what to park on";
    EXPECT_FALSE(LockWaitReady(refused.value().wake.slot));

    table->WakeWaiters(key);
    EXPECT_TRUE(LockWaitReady(refused.value().wake.slot)) << "the slot flipped";
    EXPECT_EQ(table->WaiterCount(key), 1u) << "and nothing was granted";

    // The woken waiter re-asks and is still refused, because the holder
    // still holds - the re-check is what makes that answer right.
    auto again = Ask(*table, 2, key, LockMode::kExclusive, waiter);
    ASSERT_TRUE(again.ok());
    EXPECT_FALSE(again.value().granted);
    EXPECT_EQ(again.value().wake.slot, refused.value().wake.slot)
        << "a re-ask keeps the slot the waiter is parked on; a fresh one would strand the "
           "predicate and the next decide would flip something nobody is watching";
    EXPECT_FALSE(LockWaitReady(again.value().wake.slot))
        << "and the re-ask consumed the wake, under the same latch that delivers one. A slot "
           "left flipped satisfies WaitUntil::await_ready on entry, so the acquire loop spins "
           "the reactor inside one resume() instead of parking - the hang this stage had to fix, "
           "and the only assertion that catches its return by failing rather than by hanging";

    table->Release(1, holder);
    table->Release(2, waiter);
    table->DropWake(again.value().wake.key, again.value().wake.slot);
    EXPECT_EQ(table->EntryCount(), 0u);
}

// ---- AO-S6b: the fence has two sides ------------------------------------
//
// Until this sub-stage the fence was a probe nobody called: `AcquireInner`
// tested `e.key == key` and nothing else, so a range `X` and a tuple `X`
// inside it were different keys in different partitions and both were
// granted. These cells are the containment the acquire path now enforces,
// in both directions.

TEST(LockTableTest, AFenceRefusesAWriteInsideIt) {
    auto table = MakeTable();
    LockHoldings fence_holder;
    ASSERT_TRUE(
        Ask(*table, 1, LockKey::Range(kRel, 10, 20), LockMode::kExclusive, fence_holder)
            .value()
            .granted);

    LockHoldings writer;
    auto inside = table->TryAcquire(2, LockKey::Tuple(kRel, 15), LockMode::kExclusive, writer);
    ASSERT_TRUE(inside.ok());
    EXPECT_FALSE(inside.value()) << "a tuple inside a range X is not free, and before this "
                                    "sub-stage the exact-key test granted it";

    // Outside the interval is untouched: the fence is a key window, not a
    // relation-wide stop.
    auto outside = table->TryAcquire(2, LockKey::Tuple(kRel, 25), LockMode::kExclusive, writer);
    ASSERT_TRUE(outside.ok());
    EXPECT_TRUE(outside.value());
    // And the upper bound stays exclusive at the acquire path, not only at
    // the probe `ARangeIsFoundAfter...` tests directly.
    auto at_hi = table->TryAcquire(2, LockKey::Tuple(kRel, 20), LockMode::kExclusive, writer);
    ASSERT_TRUE(at_hi.ok());
    EXPECT_TRUE(at_hi.value());

    // A transaction's own fence does not stand in its own way.
    auto own = table->TryAcquire(1, LockKey::Tuple(kRel, 15), LockMode::kExclusive, fence_holder);
    ASSERT_TRUE(own.ok());
    EXPECT_TRUE(own.value());
}

TEST(LockTableTest, AWriteInsideAFenceRefusesTheFence) {
    // The other side, and the one the counter alone could never give: the
    // writer got there first, so no counter reading would have told it
    // anything. The fence-taker publishes and then scans for descendants.
    auto table = MakeTable();
    LockHoldings writer;
    ASSERT_TRUE(
        Ask(*table, 1, LockKey::Tuple(kRel, 15), LockMode::kExclusive, writer).value().granted);

    LockHoldings fence_holder;
    auto fence =
        Ask(*table, 2, LockKey::Range(kRel, 10, 20), LockMode::kExclusive, fence_holder);
    ASSERT_TRUE(fence.ok());
    EXPECT_FALSE(fence.value().granted);
    EXPECT_EQ(fence.value().blocking_txn, 1u) << "the blocker is named, so a caller can report it";

    // A fence that covers no held key is granted.
    LockHoldings elsewhere;
    auto clear = Ask(*table, 3, LockKey::Range(kRel, 100, 200), LockMode::kExclusive, elsewhere);
    ASSERT_TRUE(clear.ok());
    EXPECT_TRUE(clear.value().granted);
}

TEST(LockTableTest, ARefusedFenceLeavesTheTableAsItFoundIt) {
    // The verify publishes before it scans, so a refusal is an *unwind*
    // rather than a path never taken - which makes "leaves nothing behind"
    // a claim that has to be checked rather than assumed. A fence counter
    // left raised is the expensive failure: every writer on the relation
    // pays the all-partition scan for the life of the instance.
    auto table = MakeTable();
    LockHoldings writer;
    ASSERT_TRUE(
        Ask(*table, 1, LockKey::Tuple(kRel, 15), LockMode::kExclusive, writer).value().granted);
    const std::size_t entries_before = table->EntryCount();

    // Asked with no wake, so "as it found it" is checkable whole: a wake
    // would leave a registration on the row's entry by design.
    LockHoldings fence_holder;
    auto fence = table->TryAcquire(2, LockKey::Range(kRel, 10, 20), LockMode::kExclusive,
                                   fence_holder);
    ASSERT_TRUE(fence.ok());
    ASSERT_FALSE(fence.value());

    EXPECT_EQ(table->RelationFenceCount(kRel), 0u)
        << "the counter was raised before the entry was published and must come back down with it";
    EXPECT_EQ(table->EntryCount(), entries_before) << "the entry the verify published is gone";
    EXPECT_EQ(table->WaiterCount(LockKey::Tuple(kRel, 15)), 0u)
        << "and no registration was left on the row that refused it";
    EXPECT_EQ(fence_holder.size(), 0u)
        << "and the ledger record with it, or the cap is spent on a borrow nobody holds and "
           "Release lowers the fence counter a second time";
    EXPECT_FALSE(table->FenceCoversKey(kRel, 15, /*txn=*/3))
        << "a third transaction must not meet a fence that was refused";

    // The refusal is repeatable rather than a one-shot: nothing about the
    // first attempt makes the second answer differently.
    auto again =
        table->TryAcquire(2, LockKey::Range(kRel, 10, 20), LockMode::kExclusive, fence_holder);
    ASSERT_TRUE(again.ok());
    EXPECT_FALSE(again.value());
    EXPECT_EQ(table->RelationFenceCount(kRel), 0u);
}

TEST(LockTableTest, AFencesModeDecidesWhichDescendantsItAdmits) {
    // The compatibility table decides, not a fixed "any fence blocks any
    // tuple" pair - so an `S` fence over a key an `S` reader holds is
    // granted, and the same fence in `X` is not.
    auto table = MakeTable();
    LockHoldings reader;
    ASSERT_TRUE(
        Ask(*table, 1, LockKey::Tuple(kRel, 15), LockMode::kShared, reader).value().granted);

    LockHoldings s_fence;
    auto shared = Ask(*table, 2, LockKey::Range(kRel, 10, 20), LockMode::kShared, s_fence);
    ASSERT_TRUE(shared.ok());
    EXPECT_TRUE(shared.value().granted) << "S over S is compatible at a distance as it is in place";

    LockHoldings x_fence;
    auto exclusive = Ask(*table, 3, LockKey::Range(kRel, 10, 20), LockMode::kExclusive, x_fence);
    ASSERT_TRUE(exclusive.ok());
    EXPECT_FALSE(exclusive.value().granted);

    // And the writer's side reads the same table: the `S` fence now
    // standing admits another reader and refuses a writer.
    LockHoldings other_reader;
    auto read_inside = table->TryAcquire(4, LockKey::Tuple(kRel, 12), LockMode::kShared, other_reader);
    ASSERT_TRUE(read_inside.ok());
    EXPECT_TRUE(read_inside.value());
    LockHoldings other_writer;
    auto write_inside =
        table->TryAcquire(5, LockKey::Tuple(kRel, 12), LockMode::kExclusive, other_writer);
    ASSERT_TRUE(write_inside.ok());
    EXPECT_FALSE(write_inside.value());
}

TEST(LockTableTest, AVersionClaimFenceAdmitsAShareAndRefusesAWriterInsideIt) {
    // CP-S2b's fence rule: an interval unit in any non-intention mode is a
    // fence. A range `U` - an `UPDATE`'s declared window - raises the
    // counter, admits a foreign key's tuple `S` inside it, refuses a tuple
    // `U` or `X` inside it naming the fence, and refuses an overlapping
    // window in `U` or `X`; and from the other side, a window asked over a
    // standing tuple `S` is granted and over a standing tuple `U` refused.
    // Before CP-S2b a range `U` raised no counter and was invisible to
    // every tuple probe, so a point write inside an `UPDATE`'s window would
    // have proceeded and the bulk statement been refused mid-walk.
    auto table = MakeTable();
    LockHoldings window;
    ASSERT_TRUE(Ask(*table, 1, LockKey::Range(kRel, 10, 20), LockMode::kUpdate, window)
                    .value()
                    .granted);
    EXPECT_EQ(table->RelationFenceCount(kRel), 1u) << "a range U is a fence";

    LockHoldings share;
    auto s = table->TryAcquire(2, LockKey::Tuple(kRel, 15), LockMode::kShared, share);
    ASSERT_TRUE(s.ok());
    EXPECT_TRUE(s.value()) << "a key share under an UPDATE's window must be admitted";

    LockHoldings point;
    std::uint64_t blocker = 0;
    LockWake wake;
    auto u = table->TryAcquire(3, LockKey::Tuple(kRel, 15), LockMode::kUpdate, point, &blocker,
                               &wake);
    ASSERT_TRUE(u.ok());
    EXPECT_FALSE(u.value()) << "a point UPDATE inside an UPDATE's window must wait";
    EXPECT_EQ(blocker, 1u);
    EXPECT_EQ(wake.key, LockKey::Range(kRel, 10, 20)) << "registered on the fence's entry";
    LockHoldings deleter;
    auto x = table->TryAcquire(4, LockKey::Tuple(kRel, 15), LockMode::kExclusive, deleter);
    ASSERT_TRUE(x.ok());
    EXPECT_FALSE(x.value()) << "a point DELETE inside an UPDATE's window must wait";
    auto outside = table->TryAcquire(3, LockKey::Tuple(kRel, 25), LockMode::kUpdate, point);
    ASSERT_TRUE(outside.ok());
    EXPECT_TRUE(outside.value()) << "outside the window nothing stands";

    LockHoldings second;
    auto overlap = table->TryAcquire(5, LockKey::Range(kRel, 12, 18), LockMode::kUpdate, second);
    ASSERT_TRUE(overlap.ok());
    EXPECT_FALSE(overlap.value()) << "two UPDATE windows overlapping must wait";
    auto erase = table->TryAcquire(5, LockKey::Range(kRel, 12, 18), LockMode::kExclusive, second);
    ASSERT_TRUE(erase.ok());
    EXPECT_FALSE(erase.value()) << "a DELETE window over an UPDATE window must wait";
    EXPECT_EQ(table->RelationFenceCount(kRel), 1u) << "a refused window raised the counter";
    // A range `S` over the window is admitted - `S`/`U` is compatible at a
    // distance as it is in place - and is the second fence.
    LockHoldings share_window;
    auto s_over = table->TryAcquire(6, LockKey::Range(kRel, 12, 18), LockMode::kShared, share_window);
    ASSERT_TRUE(s_over.ok());
    EXPECT_TRUE(s_over.value()) << "an S window over an UPDATE window must be admitted";
    EXPECT_EQ(table->RelationFenceCount(kRel), 2u);

    table->Release(1, window);
    table->Release(6, share_window);
    EXPECT_EQ(table->RelationFenceCount(kRel), 0u) << "lowered through the same predicate";

    // The other order: the share stands first, then the window.
    auto table2 = MakeTable();
    LockHoldings share2;
    ASSERT_TRUE(
        Ask(*table2, 2, LockKey::Tuple(kRel, 15), LockMode::kShared, share2).value().granted);
    LockHoldings window2;
    auto over_share = table2->TryAcquire(1, LockKey::Range(kRel, 10, 20), LockMode::kUpdate, window2);
    ASSERT_TRUE(over_share.ok());
    EXPECT_TRUE(over_share.value()) << "a bulk UPDATE's window must pass open child writers' shares";
    LockHoldings point2;
    ASSERT_TRUE(
        Ask(*table2, 3, LockKey::Tuple(kRel, 40), LockMode::kUpdate, point2).value().granted);
    LockHoldings window3;
    auto over_point = table2->TryAcquire(4, LockKey::Range(kRel, 30, 50), LockMode::kUpdate, window3);
    ASSERT_TRUE(over_point.ok());
    EXPECT_FALSE(over_point.value()) << "a window over an open point UPDATE must wait";
}

TEST(LockTableTest, AProbeInUpdateModeIsAdmittedByAShareAndRefusedByAWriter) {
    // The reverse check's probe (CP-S2b, item 2): asked in `U` on a child
    // row, it is admitted by a grandchild writer's `S` on that row - a
    // holder that is not writing it - and given back by mode, leaving the
    // `S`; and it is refused by the row's own writer in `U` or `X`, with a
    // wake on the row. In `S` the probe would be admitted by a child
    // `UPDATE`'s `U` and the parent `DELETE` would re-run on a pre-flipped
    // slot until the net refused it.
    auto table = MakeTable();
    LockHoldings grandchild;
    const LockKey row = LockKey::Tuple(kRel, 5);
    ASSERT_TRUE(Ask(*table, 1, row, LockMode::kShared, grandchild).value().granted);

    LockHoldings prober;
    auto probe = table->TryAcquire(2, row, LockMode::kUpdate, prober);
    ASSERT_TRUE(probe.ok());
    EXPECT_TRUE(probe.value()) << "a share admits the probe";
    table->ReleaseOne(2, row, LockMode::kUpdate, prober);
    EXPECT_EQ(prober.size(), 0u);
    EXPECT_EQ(table->EntryCount(), 1u);
    LockHoldings stranger;
    auto over_share = table->TryAcquire(9, row, LockMode::kExclusive, stranger);
    ASSERT_TRUE(over_share.ok());
    EXPECT_FALSE(over_share.value()) << "the give-back dropped the share";

    LockHoldings writer;
    ASSERT_TRUE(Ask(*table, 3, row, LockMode::kUpdate, writer).value().granted);
    std::uint64_t blocker = 0;
    LockWake wake;
    auto refused = table->TryAcquire(2, row, LockMode::kUpdate, prober, &blocker, &wake);
    ASSERT_TRUE(refused.ok());
    EXPECT_FALSE(refused.value()) << "the row's writer in U must refuse the probe";
    EXPECT_EQ(blocker, 3u);
    EXPECT_NE(wake.slot, nullptr);
    EXPECT_EQ(table->WaiterCount(row), 1u);
}

TEST(LockTableTest, TwoOverlappingFencesMeetEachOther) {
    // The review finding against this stage's first draft. The scan looked
    // at tuple units only, so two ranges over one relation conflicted only
    // where their bounds were byte-identical - and a predicate-declared
    // unit (AO-0 item 14) makes unequal-but-overlapping the ordinary case:
    // `WHERE id > 1` and `WHERE id BETWEEN 2 AND 3` both write row 2. The
    // per-row borrow they replaced met at `Tuple(rel, 2)`, so granting
    // both would make the coarse declaration *weaker* in detection than
    // the thing it replaces.
    auto table = MakeTable();
    LockHoldings wide;
    ASSERT_TRUE(Ask(*table, 1, LockKey::Range(kRel, 2, 1u << 20), LockMode::kExclusive, wide)
                    .value()
                    .granted);

    LockHoldings narrow;
    auto overlapping = Ask(*table, 2, LockKey::Range(kRel, 2, 4), LockMode::kExclusive, narrow);
    ASSERT_TRUE(overlapping.ok());
    EXPECT_FALSE(overlapping.value().granted) << "the two intervals meet at key 2";
    EXPECT_EQ(overlapping.value().blocking_txn, 1u);

    // Adjacent but disjoint is not overlapping: `hi` is exclusive on both
    // sides, so `[2, 20)` and `[20, 30)` share no key.
    LockHoldings adjacent;
    auto after = Ask(*table, 3, LockKey::Range(kRel, 1u << 20, 1u << 21), LockMode::kExclusive,
                                adjacent);
    ASSERT_TRUE(after.ok());
    EXPECT_TRUE(after.value().granted);

    // A fence over another relation never meets this one.
    LockHoldings elsewhere;
    auto other_rel = Ask(*table, 4, LockKey::Range(kOtherRel, 2, 4), LockMode::kExclusive,
                                    elsewhere);
    ASSERT_TRUE(other_rel.ok());
    EXPECT_TRUE(other_rel.value().granted);

    // And a transaction's own overlapping fence is not a conflict with
    // itself - which is also what excludes the asker's own just-published
    // entry from its own scan.
    LockHoldings second_of_one;
    auto own = Ask(*table, 1, LockKey::Range(kRel, 3, 5), LockMode::kExclusive, second_of_one);
    ASSERT_TRUE(own.ok());
    EXPECT_TRUE(own.value().granted);
}

// ---- AO-S6e-b: the read borrow's two table properties ---------------------

TEST(LockTableTest, AnIntentionModeOnAnIntervalUnitNeitherFencesNorIsFenced) {
    // AO-0 item 27, ratified as built 2026-09-29: an intention mode on an
    // interval unit and a bulk write's declared range `X` overlap in key
    // space and **do not conflict**, in either order. The rule is one
    // `FenceCoversKey` has applied from the tuple's side since AO-S6b ("an
    // intention mode on a range key is not one and fences nothing") and
    // `ConflictingOverlap` from the fence's side since AO-S6e-b.
    //
    // **A table property with no engine caller since CP-S2a**: its one live
    // instance was the read borrow's slice `IS`, a positioned reader's
    // declaration of where it was, and the slice unit left with it (CP-Q3
    // (a): no mover exists to wait on a position). The rule stays, and so
    // does this pin, because it is the operator's ratification and the fence
    // rule CP states - "an interval unit in any non-intention mode is a
    // fence" - is this rule said from the other side. The cell takes a range
    // `IS` directly, as the table admits one.
    //
    // Why it is the rule and not raw compatibility: a declared range says
    // which rows a statement will *write*, and MVCC already answers a
    // concurrent reader from its snapshot - so making the writer wait for
    // readers would buy it nothing and cost a bulk write every scan on the
    // relation. What a read's declaration is for is an operation that
    // changes where a key *lives*, and that is DDL's relation `X`, which
    // meets a reader at the relation entry (AO-R12).
    auto table = MakeTable();
    LockHoldings reader;
    LockHoldings writer;

    // The intention holder first: its range is published, and the writer's
    // own scan is what must pass it.
    ASSERT_TRUE(Ask(*table, 1, LockKey::Range(kRel, 100, 400), LockMode::kIntentionShared,
                               reader)
                    .value()
                    .granted);
    auto declared = Ask(*table, 2, LockKey::Range(kRel, 200, 300), LockMode::kExclusive, writer);
    ASSERT_TRUE(declared.ok()) << declared.status().message();
    EXPECT_TRUE(declared.value().granted)
        << "a declared write range waited for an intention holder, which no writer needs";

    // A range `IS` raises no fence counter either, so a writer taking a
    // tuple inside it pays no scan and is not refused.
    EXPECT_EQ(table->RelationFenceCount(kRel), 1u) << "the range X is the only fence here";
    EXPECT_FALSE(table->FenceCoversKey(kRel, 150, /*txn=*/3))
        << "a range IS is not a fence over the keys it spans";

    // And the other order: the writer's fence first, the intention holder's
    // range after - granted, as a fence stops no intention.
    auto table2 = MakeTable();
    LockHoldings writer2;
    LockHoldings reader2;
    ASSERT_TRUE(Ask(*table2, 2, LockKey::Range(kRel, 200, 300), LockMode::kExclusive, writer2)
                    .value()
                    .granted);
    auto position = Ask(*table2, 1, LockKey::Range(kRel, 100, 400), LockMode::kIntentionShared,
                                    reader2);
    ASSERT_TRUE(position.ok()) << position.status().message();
    EXPECT_TRUE(position.value().granted)
        << "an intention holder waited for a writer's declared range";

    // The tuple side is untouched: a real `X` inside the fence still
    // conflicts, which is the property AO-S6c-c rests on.
    LockHoldings inside;
    auto row = Ask(*table2, 3, LockKey::Tuple(kRel, 250), LockMode::kExclusive, inside);
    ASSERT_TRUE(row.ok()) << row.status().message();
    EXPECT_FALSE(row.value().granted) << "the fence must still stop a write of a key it spans";
}

TEST(LockTableTest, AWakeRegistrationIsFlippedByTheReleaseAndTakesNoQueuePosition) {
    // AO-S6e-b's `TryAcquire(..., wake)`. What a **statement** needs when
    // the holder is on another core: the release flips the slot and kicks
    // the asker's core, and a live reader is no transaction `IsInFlight`
    // could answer for, so the wait has to be on the unit's own slot. What
    // it must *not* take is a queue
    // position - the asker's transaction is unwound between the ask and the
    // park, and the registration has to outlive it.
    auto table = MakeTable();
    LockHoldings reader;
    LockHoldings ddl;
    const LockKey rel = LockKey::Relation(kRel);

    ASSERT_TRUE(Ask(*table, 1, rel, LockMode::kIntentionShared, reader).value().granted);

    std::uint64_t blocker = 0;
    LockWake registered;
    auto refused = table->TryAcquire(2, rel, LockMode::kExclusive, ddl, &blocker, &registered);
    ASSERT_TRUE(refused.ok()) << refused.status().message();
    EXPECT_FALSE(refused.value());
    EXPECT_EQ(blocker, 1u);
    const std::shared_ptr<LockWaitSlot> wake = registered.slot;
    ASSERT_NE(wake, nullptr);
    EXPECT_TRUE(registered.key == rel) << "a same-key refusal is registered on the key asked for";
    EXPECT_FALSE(LockWaitReady(wake)) << "a registration starts unflipped or the park never parks";
    EXPECT_TRUE(ddl.empty()) << "a refused ask holds nothing";

    // The DDL transaction is unwound - which is what happens between the
    // ask and the park - and the registration outlives it.
    table->Release(2, ddl);
    EXPECT_FALSE(LockWaitReady(wake)) << "the asker's own unwind must not flip its slot";

    // The holder's release is what flips it.
    table->Release(1, reader);
    EXPECT_TRUE(LockWaitReady(wake));

    // And the registration is the caller's to remove. Until it goes the
    // entry stays alive, holding a waiter nobody will flip again.
    EXPECT_EQ(table->EntryCount(), 1u);
    table->DropWake(rel, wake);
    EXPECT_EQ(table->EntryCount(), 0u);

    // Dropping one the table no longer knows about is not an error.
    table->DropWake(rel, wake);
    EXPECT_EQ(table->EntryCount(), 0u);
}

TEST(LockTableTest, AWakeRegistrationAdmitsNobodyAndBlocksNobody) {
    // The other half of "a wake is not a grant": the registration is a
    // wake-up address and nothing else. It admits its own asker to nothing
    // - the re-run asks again - and it must not stand in another asker's
    // way, or a statement waiting for a reader would block every other
    // statement on the relation while it waits.
    auto table = MakeTable();
    LockHoldings reader;
    LockHoldings ddl;
    LockHoldings other;
    const LockKey rel = LockKey::Relation(kRel);

    ASSERT_TRUE(Ask(*table, 1, rel, LockMode::kIntentionShared, reader).value().granted);
    LockWake wake;
    ASSERT_FALSE(
        table->TryAcquire(2, rel, LockMode::kExclusive, ddl, /*blocker=*/nullptr, &wake).value());
    ASSERT_NE(wake.slot, nullptr);

    auto second_reader = Ask(*table, 3, rel, LockMode::kIntentionShared, other);
    ASSERT_TRUE(second_reader.ok()) << second_reader.status().message();
    EXPECT_TRUE(second_reader.value().granted)
        << "a waiting DDL's registration refused a compatible reader";
}

// ---- AY-S2: the containment wake -------------------------------------------
//
// A refusal the verify arm finds - a fence over a held tuple, a tuple under
// a held fence - is registered on the entry whose holder refused it, under
// the latch that saw that holder, and that holder's release flips it.

TEST(LockTableTest, AFenceRefusedByARowIsWokenByTheRowsRelease) {
    auto table = MakeTable();
    LockHoldings row;
    LockHoldings fence;
    const LockKey tuple = LockKey::Tuple(kRel, 150);
    ASSERT_TRUE(Ask(*table, 1, tuple, LockMode::kExclusive, row).value().granted);

    std::uint64_t blocker = 0;
    LockWake wake;
    auto refused =
        table->TryAcquire(2, LockKey::Range(kRel, 100, 200), LockMode::kExclusive, fence,
                          &blocker, &wake);
    ASSERT_TRUE(refused.ok()) << refused.status().message();
    EXPECT_FALSE(refused.value());
    EXPECT_EQ(blocker, 1u);
    ASSERT_NE(wake.slot, nullptr) << "a cross-unit refusal came back with nothing to park on";
    EXPECT_TRUE(wake.key == tuple) << "registered somewhere other than the row that refused it";
    EXPECT_EQ(table->WaiterCount(tuple), 1u);
    EXPECT_TRUE(fence.empty()) << "the unwound fence left a borrow in the ledger";
    EXPECT_FALSE(LockWaitReady(wake.slot));

    // The fence's own unwind happened before the ask returned, and flips
    // nothing of its own. The row's release is what wakes it.
    table->Release(1, row);
    EXPECT_TRUE(LockWaitReady(wake.slot));
    table->DropWake(wake.key, wake.slot);
    EXPECT_EQ(table->EntryCount(), 0u) << "the registration kept the row's entry alive";
    EXPECT_EQ(table->RelationFenceCount(kRel), 0u);
}

TEST(LockTableTest, ARowRefusedByAFenceIsWokenByTheFencesRelease) {
    auto table = MakeTable();
    LockHoldings fence;
    LockHoldings row;
    const LockKey range = LockKey::Range(kRel, 100, 200);
    ASSERT_TRUE(Ask(*table, 1, range, LockMode::kExclusive, fence).value().granted);

    std::uint64_t blocker = 0;
    LockWake wake;
    auto refused =
        table->TryAcquire(2, LockKey::Tuple(kRel, 150), LockMode::kShared, row, &blocker, &wake);
    ASSERT_TRUE(refused.ok()) << refused.status().message();
    EXPECT_FALSE(refused.value());
    EXPECT_EQ(blocker, 1u);
    ASSERT_NE(wake.slot, nullptr);
    EXPECT_TRUE(wake.key == range) << "registered somewhere other than the fence that refused it";
    EXPECT_FALSE(LockWaitReady(wake.slot));

    table->Release(1, fence);
    EXPECT_TRUE(LockWaitReady(wake.slot));
    table->DropWake(wake.key, wake.slot);
    EXPECT_EQ(table->EntryCount(), 0u);
    EXPECT_EQ(table->RelationFenceCount(kRel), 0u);
}

TEST(LockTableTest, TwoOverlappingAsksThatBothPublishFirstAreBothRefusedAndBothWoken) {
    // The interleaving `lock_table.hpp`'s publish-then-verify note calls
    // "never both granted, not never both refused": two overlapping fences
    // each publish before either scans, each scan finds the other, and each
    // unwinds. The seam holds both threads at both points, so the scans run
    // after both publications and the unwinds after both scans - the one
    // order no single thread produces.
    //
    // What AY-S2 owes this shape: each scan registers on the other's entry
    // before the other's unwind removes its holder, so each unwind flips
    // the other's slot - neither waits for the fault net - and the two
    // edges the dispatcher draws close a cycle, so a waiter that holds
    // anything is a deadlock victim rather than a wait (AO-R7).
    //
    // Run twice since CP-S2b: with both fences in `X`, and with both in `U`
    // - an `UPDATE`'s window is a fence now, and the argument names no mode.
    const auto pair_in = [&](LockMode mode) {
        SCOPED_TRACE(std::string("both fences in ") + LockModeName(mode));
        auto table = MakeTable(/*cores=*/2);
        std::mutex mu;
        std::condition_variable cv;
        int arrived[2] = {0, 0};
        table->SetVerifyHookForTest([&](std::uint64_t, LockTable::VerifyPoint point) {
            const int at = point == LockTable::VerifyPoint::kPublished ? 0 : 1;
            std::unique_lock<std::mutex> lock(mu);
            ++arrived[at];
            cv.notify_all();
            // Bounded, so an ask that stops reaching a point fails the cell
            // rather than hanging the suite.
            EXPECT_TRUE(
                cv.wait_for(lock, std::chrono::seconds(5), [&] { return arrived[at] >= 2; }))
                << "the other ask never reached the same point";
        });

        struct Ask {
            std::uint64_t txn;
            LockKey key;
            LockHoldings holdings;
            std::uint64_t blocker = 0;
            LockWake wake;
            bool granted = true;
        };
        Ask a{1, LockKey::Range(kRel, 100, 200)};
        Ask b{2, LockKey::Range(kRel, 150, 250)};
        auto run = [&](Ask& ask) {
            auto r = table->TryAcquire(ask.txn, ask.key, mode, ask.holdings, &ask.blocker,
                                       &ask.wake);
            ASSERT_TRUE(r.ok()) << r.status().message();
            ask.granted = r.value();
        };
        std::thread ta([&] { run(a); });
        std::thread tb([&] { run(b); });
        ta.join();
        tb.join();
        table->SetVerifyHookForTest(nullptr);

        ASSERT_FALSE(a.granted);
        ASSERT_FALSE(b.granted) << "both scans ran after both publications, so both must refuse";
        EXPECT_EQ(a.blocker, 2u);
        EXPECT_EQ(b.blocker, 1u);
        ASSERT_NE(a.wake.slot, nullptr);
        ASSERT_NE(b.wake.slot, nullptr);
        EXPECT_TRUE(a.wake.key == b.key) << "a registered somewhere other than b's fence";
        EXPECT_TRUE(b.wake.key == a.key);
        EXPECT_TRUE(LockWaitReady(a.wake.slot)) << "b's unwind did not wake a";
        EXPECT_TRUE(LockWaitReady(b.wake.slot)) << "a's unwind did not wake b";

        // The edges the two waits draw: the second closes the cycle.
        EXPECT_FALSE(table->NoteWaitFor(a.txn, a.blocker));
        EXPECT_TRUE(table->NoteWaitFor(b.txn, b.blocker)) << "the mutual refusal is not a cycle";
        table->ClearWaitFor(a.txn);

        table->DropWake(a.wake.key, a.wake.slot);
        table->DropWake(b.wake.key, b.wake.slot);
        EXPECT_EQ(table->EntryCount(), 0u);
        EXPECT_EQ(table->RelationFenceCount(kRel), 0u);
    };
    pair_in(LockMode::kExclusive);
    pair_in(LockMode::kUpdate);
}

// ---- The wait-for graph, without a dispatcher ----------------------------

TEST(LockTableTest, AnEdgeThatClosesACycleIsRefusedAndRecordsNothing) {
    // AO-R7 at the table (AY-S1), beside the dispatcher cells in
    // `lock_family_test.cpp` that reach it through a parked statement. The
    // walk goes from the holder along recorded edges; reaching the waiter
    // means the new edge closes a cycle, and the waiter is the victim.
    auto table = MakeTable();
    EXPECT_FALSE(table->NoteWaitFor(1, 2)) << "1 -> 2 is a chain, not a cycle";
    EXPECT_FALSE(table->NoteWaitFor(2, 3)) << "1 -> 2 -> 3 is a chain, not a cycle";
    EXPECT_EQ(table->WaitEdgeCount(), 2u);

    // 3 -> 1 closes the three-cycle two edges deep, which a check one edge
    // deep would miss. Refused, and nothing recorded: the victim does not
    // park, so an edge left behind would stand until its decide and make a
    // later waiter's walk find a cycle through a transaction not waiting.
    EXPECT_TRUE(table->NoteWaitFor(3, 1)) << "the three-cycle was not found";
    EXPECT_EQ(table->WaitEdgeCount(), 2u) << "the victim's edge was recorded";

    // A two-cycle and a self-wait close too.
    EXPECT_TRUE(table->NoteWaitFor(2, 1));
    EXPECT_TRUE(table->NoteWaitFor(4, 4)) << "a transaction waiting for itself is a cycle of one";

    // A second call replaces the waiter's edge rather than adding one: a
    // transaction waits for one thing at a time. 2 -> 4 leaves 1 -> 2 -> 4,
    // so 3 -> 1 is a chain now.
    EXPECT_FALSE(table->NoteWaitFor(2, 4));
    EXPECT_EQ(table->WaitEdgeCount(), 2u);
    EXPECT_FALSE(table->NoteWaitFor(3, 1));
    EXPECT_EQ(table->WaitEdgeCount(), 3u);

    // A cleared wait takes its edge with it, and nothing else. With 1 -> 2
    // standing, 4 -> 3 would close 3 -> 1 -> 2 -> 4; cleared, it is a chain.
    table->ClearWaitFor(1);
    EXPECT_EQ(table->WaitEdgeCount(), 2u);
    EXPECT_FALSE(table->NoteWaitFor(4, 3)) << "the cleared edge still closed a cycle";
    EXPECT_EQ(table->WaitEdgeCount(), 3u);
}

// ---- A resolution made again forgets what the first declared (EZ-S1) -----
//
// KG-071: `ResolveNames` resolves twice when a DDL opened between the head
// and the first resolve; what the first declared and the second does not
// bind again is given back, and what both bind keeps its one ask.
// **Mutations**: `EndRedo` releasing nothing (the stale relation's `X`
// refused), or releasing everything (the re-bound relation's `X` granted).
TEST(LockTableTest, AReadBorrowGivesBackWhatOnlyTheDiscardedResolveDeclared) {
    auto table = MakeTable();
    std::uint64_t taken = 0;
    const std::uint64_t reader = server::ReadHolderId(0, 1);
    server::ReadBorrow borrow(table.get(), reader, &taken, nullptr);
    const std::size_t mark = borrow.mark();
    borrow.Position(kRel, 0);
    borrow.Position(kOtherRel, 0);
    ASSERT_EQ(taken, 2u);

    borrow.BeginRedo(mark);
    borrow.Position(kRel, 0);  // bound again: kept, not asked again
    borrow.EndRedo();
    EXPECT_EQ(taken, 2u);

    LockHoldings ddl;
    auto stale = table->TryAcquire(7, LockKey::Relation(kOtherRel), LockMode::kExclusive, ddl);
    ASSERT_TRUE(stale.ok());
    EXPECT_TRUE(stale.value()) << "the discarded resolve's IS is still held";
    auto kept = table->TryAcquire(7, LockKey::Relation(kRel), LockMode::kExclusive, ddl);
    ASSERT_TRUE(kept.ok());
    EXPECT_FALSE(kept.value()) << "the relation bound again lost its IS";
    table->Release(7, ddl);
}

}  // namespace
}  // namespace kds::txn
