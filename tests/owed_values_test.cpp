#include "file_rig_crash.hpp"
#include "lock_family_fixture.hpp"
#include "two_core_rig.hpp"
#include "view_text.hpp"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <thread>
#include <vector>

#include <gtest/gtest.h>

#include "kds/base/current_core.hpp"
#include "kds/exec/catalog_spills.hpp"
#include "kds/exec/index_ddl.hpp"
#include "kds/sched/unit_stamps.hpp"
#include "kds/storage/btree/btree.hpp"
#include "kds/storage/heap/heap_page.hpp"
#include "kds/storage/insert_placement.hpp"
#include "kds/storage/varheap.hpp"
#include "kds/txn/owed_values.hpp"

// **The release of a superseded spilled value** (VHEAP-AA-001-S2;
// `docs/spec/heap-and-tuple.md` §3.4a). The cells Y1 to Y7 of
// `instructions/v3.7.0/vheap-aa-001-s1-proof.md` §8, each named by the rule
// whose removal fails it; Y7 is a sweep and pins no one rule.

namespace kds::server {
namespace {

using namespace std::chrono_literals;

bool Starts(const std::string& s, const char* prefix) { return s.rfind(prefix, 0) == 0; }

const std::string kOld(100, 'o');  // spills out of a 16-byte cell
const std::string kNew(100, 'n');

bool SlotReads(storage::PageStore& store, const exec::SpillRef& ref) {
    auto page = store.GetForRead(ref.page_id);
    EXPECT_TRUE(page.ok()) << page.status().message();
    return page.ok() && varheap::PageRead(page.value().bytes(), ref.slot).ok();
}

const catalog::TableAccess* AccessIn(catalog::Catalog& catalog, const std::string& table) {
    auto oid = catalog.FindTableOidByName(catalog::kNamespacePublic, table);
    EXPECT_TRUE(oid.ok()) << oid.status().message();
    if (!oid.ok()) return nullptr;
    auto access = catalog.InitTableAccess(oid.value());
    EXPECT_TRUE(access.ok()) << access.status().message();
    return access.ok() ? access.value() : nullptr;
}

// The values `key`'s slot names, live or deleted.
std::vector<exec::SpillRef> SpillsIn(storage::PageStore& store, catalog::Catalog& catalog,
                                     const std::string& table, std::uint64_t key) {
    std::vector<exec::SpillRef> out;
    const catalog::TableAccess* access = AccessIn(catalog, table);
    if (access == nullptr) return out;
    auto at = btree::BtreeLookup(store, access->desc_page_id, key);
    EXPECT_TRUE(at.ok()) << at.status().message();
    if (!at.ok()) return out;
    auto tuple = heap::PageView(at.value().leaf.bytes()).ReadTuple(at.value().slot);
    EXPECT_TRUE(tuple.ok()) << tuple.status().message();
    if (tuple.ok()) EXPECT_TRUE(exec::RowSpills(*access, tuple.value().payload, out).ok());
    return out;
}

std::size_t LiveSlotsOf(storage::PageStore& store, PageId root) {
    std::size_t live = 0;
    for (PageId at = root; at != kInvalidPageId;) {
        auto page = store.GetForRead(at);
        EXPECT_TRUE(page.ok()) << page.status().message();
        if (!page.ok()) return live;
        live += varheap::PageLiveSlots(page.value().bytes());
        at = varheap::PageNextPageId(page.value().bytes());
    }
    return live;
}

// ---- One dispatcher, its stamps published by hand --------------------------

class OwedValuesTest : public LockFamilyTest {
protected:
    void SetUp() override {
        LockFamilyTest::SetUp();
        txns_->SetUnitStamps(&stamps_);
        txns_->SetOwedValues(&owed_);
        dispatcher_->SetUnitStamps(&stamps_);
        ASSERT_TRUE(Starts(Local("CREATE TABLE k (id int64, s varchar(16), v int64) BTREE"),
                           "CREATED"));
        ASSERT_TRUE(Starts(Local("INSERT INTO k VALUES (5, '" + kOld + "', 1)"), "INSERTED"));
        old_ = SpillsIn(store_, boot_->catalog, "k", 5);
        ASSERT_EQ(old_.size(), 1u);
    }
    void TearDown() override {
        dispatcher_->SetAfterPlacementForTest(nullptr);
        dispatcher_->SetUnitStamps(nullptr);
        txns_->SetOwedValues(nullptr);
        txns_->SetUnitStamps(nullptr);
    }
    std::string On(Session& s, const std::string& sql) {
        return dispatcher_->Dispatch(sql, &s).response;
    }
    void Ok(const std::string& sql, Session* s = nullptr) {
        const std::string reply = s != nullptr ? On(*s, sql) : Local(sql);
        ASSERT_FALSE(Starts(reply, "ERR")) << sql << " -> " << reply;
    }
    // `ticks` of core 0 between statements: its word is the counter.
    void Step(int ticks = 6) {
        for (int i = 0; i < ticks; ++i) {
            stamps_.PublishUnits(0, stamps_.Now());
            auto stepped = dispatcher_->StepOwedRelease(64);
            ASSERT_TRUE(stepped.ok()) << stepped.status().message();
        }
    }
    bool OldReads() { return SlotReads(store_, old_.front()); }
    txn::OwedValues::Counters Counts() { return owed_.counters(); }

    sched::UnitStamps stamps_{1};
    txn::OwedValues owed_{1};
    std::vector<exec::SpillRef> old_;
};

TEST_F(OwedValuesTest, AnAssignedValueIsReleasedAfterItsCommitAndCountedWhole) {
    Ok("UPDATE k SET s = '" + kNew + "' WHERE id = 5");
    EXPECT_EQ(Counts().noted.values, 1u);
    EXPECT_EQ(Counts().noted.bytes, kOld.size());
    EXPECT_EQ(Counts().pending.values, 1u);
    EXPECT_TRUE(OldReads()) << "released with no step";
    Step();
    EXPECT_FALSE(OldReads()) << "the replaced value was never released";
    EXPECT_EQ(Counts().released.values, 1u);
    EXPECT_EQ(Counts().released.bytes, kOld.size());
    EXPECT_EQ(Counts().pending.values, 0u);
    EXPECT_EQ(Counts().refused.values, 0u);
    EXPECT_NE(Local("SELECT s FROM k WHERE id = 5").find(kNew), std::string::npos);
    const std::string meta = Local("SHOW META");
    EXPECT_EQ(testing_view::MetaField(meta, "owed_values_released"), "1");
    EXPECT_EQ(testing_view::MetaField(meta, "owed_bytes_released"), "100");
    EXPECT_EQ(testing_view::MetaField(meta, "owed_values_pending"), "0");
}

TEST_F(OwedValuesTest, AColumnNotAssignedAndAValueNotSpilledOweNothing) {
    Ok("UPDATE k SET v = 2 WHERE id = 5");
    Ok("INSERT INTO k VALUES (6, 'short', 1)");
    Ok("UPDATE k SET s = 'other' WHERE id = 6");
    Step();
    EXPECT_EQ(Counts().noted.values, 0u);
    EXPECT_TRUE(OldReads()) << "a carried value was released";
}

// A transaction that replaces a value it wrote itself owes both.
TEST_F(OwedValuesTest, EveryValueOneTransactionReplacedIsOwedOnce) {
    Session s;
    Ok("BEGIN", &s);
    Ok("UPDATE k SET s = '" + kNew + "' WHERE id = 5", &s);
    const auto middle = SpillsIn(store_, boot_->catalog, "k", 5);
    ASSERT_EQ(middle.size(), 1u);
    Ok("UPDATE k SET s = '" + kOld + "' WHERE id = 5", &s);
    EXPECT_EQ(Counts().noted.values, 0u) << "handed over before the commit";
    Step();
    EXPECT_TRUE(OldReads());
    Ok("COMMIT", &s);
    EXPECT_EQ(Counts().noted.values, 2u);
    Step();
    EXPECT_EQ(Counts().released.values, 2u);
    EXPECT_FALSE(OldReads());
    EXPECT_FALSE(SlotReads(store_, middle.front()));
    EXPECT_NE(Local("SELECT s FROM k WHERE id = 5").find(kOld), std::string::npos);
}

TEST_F(OwedValuesTest, AValueOfManyChunksIsReleasedWhole) {
    const std::string chunked(3 * 8000 + 11, 'c');
    Ok("UPDATE k SET s = '" + chunked + "' WHERE id = 5");
    Step();
    const PageId root = AccessIn(boot_->catalog, "k")->varheap_page_id;
    ASSERT_EQ(LiveSlotsOf(store_, root), varheap::ChunkCount(chunked.size()));
    Ok("UPDATE k SET s = '" + kNew + "' WHERE id = 5");
    Step();
    EXPECT_EQ(LiveSlotsOf(store_, root), 1u) << "a chunk was left";
    EXPECT_EQ(Counts().released.values, 2u);
}

// Y1 (RL1's resolve): the reader holds a lease and no stamp.
TEST_F(OwedValuesTest, Y1AValueAnIdleOlderReaderStillNeedsIsKeptUntilItEnds) {
    Session reader;
    Ok("SET ISOLATION LEVEL REPEATABLE READ", &reader);
    Ok("BEGIN READ ONLY", &reader);
    Ok("SELECT id FROM k", &reader);
    Ok("UPDATE k SET s = '" + kNew + "' WHERE id = 5");
    Step();
    EXPECT_EQ(Counts().pending.values, 1u);
    EXPECT_TRUE(OldReads());
    EXPECT_NE(On(reader, "SELECT s FROM k WHERE id = 5").find(kOld), std::string::npos);
    Ok("COMMIT", &reader);
    Step();
    EXPECT_EQ(Counts().released.values, 1u);
    EXPECT_FALSE(OldReads());
}

// Y2 (OW4): every end but a commit drops the notes.
TEST_F(OwedValuesTest, Y2ARolledBackUpdateOwesNothingAndTheOldValueReads) {
    Session s;
    Ok("BEGIN", &s);
    Ok("UPDATE k SET s = '" + kNew + "' WHERE id = 5", &s);
    Ok("ROLLBACK", &s);
    EXPECT_EQ(Counts().noted.values, 0u);
    Step();
    EXPECT_TRUE(OldReads()) << "a live value was released";
    EXPECT_NE(Local("SELECT s FROM k WHERE id = 5").find(kOld), std::string::npos);
}

TEST_F(OwedValuesTest, NothingMovesWhileADdlIsOpen) {
    Ok("UPDATE k SET s = '" + kNew + "' WHERE id = 5");
    Session ddl;
    Ok("BEGIN", &ddl);
    Ok("CREATE TABLE other (id int64)", &ddl);
    // No stamp either: the DDL's own stamp would hold the grace, so the
    // counter is what shows the clause itself.
    const std::uint64_t counter = stamps_.Now();
    Step();
    EXPECT_EQ(stamps_.Now(), counter) << "a batch was stamped while a DDL was open";
    EXPECT_EQ(Counts().pending.values, 1u);
    EXPECT_TRUE(OldReads());
    Ok("COMMIT", &ddl);
    Step();
    EXPECT_EQ(Counts().released.values, 1u);
}

// The same clause at the second ask: the DDL opens after the first stamp.
TEST_F(OwedValuesTest, AStampedBatchIsNotStampedAgainWhileADdlIsOpen) {
    Ok("UPDATE k SET s = '" + kNew + "' WHERE id = 5");
    Step(1);
    Session ddl;
    Ok("BEGIN", &ddl);
    Ok("CREATE TABLE other (id int64)", &ddl);
    const std::uint64_t counter = stamps_.Now();
    Step();
    EXPECT_EQ(stamps_.Now(), counter) << "the batch was stamped again while a DDL was open";
    Ok("COMMIT", &ddl);
    Step();
    EXPECT_EQ(Counts().released.values, 1u);
}

// W2: the values of a tombstone a row was placed over, IO-8's.
TEST_F(OwedValuesTest, ATombstonesValuesAreOwedByTheRowPlacedOverIt) {
    dispatcher_->SetRetireOnInsert(false);
    Ok("DELETE FROM k WHERE id = 5");
    Ok("INSERT INTO k VALUES (5, '" + kNew + "', 2)");
    EXPECT_EQ(Counts().noted.values, 1u);
    Step();
    EXPECT_EQ(Counts().released.values, 1u);
    EXPECT_FALSE(OldReads());
    EXPECT_NE(Local("SELECT s FROM k WHERE id = 5").find(kNew), std::string::npos);
}

// Y3 (OW2): the first placement over the tombstone is taken back and the
// statement run again inside its transaction.
class OwedValuesTakenBackTest : public OwedValuesTest {
protected:
    // Refuses the first placement as a stale descent is, `then` run first.
    void RefuseOnce(std::function<void()> then = {}) {
        dispatcher_->SetAfterPlacementForTest([this, then]() -> Status {
            if (++placements_ > 1) return Status::OK();
            if (then) then();
            storage::NoteStructuralRefusal();
            return Status::TxnConflict("a stale descent, the cell's");
        });
    }
    int placements_ = 0;
};

TEST_F(OwedValuesTakenBackTest, Y3APlacementTakenBackAndMadeAgainOwesItsTombstoneOnce) {
    dispatcher_->SetRetireOnInsert(false);
    Ok("DELETE FROM k WHERE id = 5");
    Session s;
    Ok("BEGIN", &s);
    RefuseOnce();
    const std::string reply = RunAsync("INSERT INTO k VALUES (5, '" + kNew + "', 2)", s).response;
    ASSERT_TRUE(Starts(reply, "INSERTED")) << reply;
    ASSERT_EQ(placements_, 2) << "the statement was not run again";
    ASSERT_FALSE(Starts(RunAsync("COMMIT", s).response, "ERR"));
    EXPECT_EQ(Counts().noted.values, 1u) << "owed by a placement that was taken back";
    Step();
    EXPECT_EQ(Counts().released.values, 1u);
}

TEST_F(OwedValuesTakenBackTest, Y3APlacementTakenBackWhoseTombstoneIsThenRetiredOwesNothing) {
    // The reader puts the first placement over the tombstone; ended under it,
    // the second finds the tombstone resolved and retires it, values and all.
    auto lease = txns_->RegisterReader(txns_->MintReadView(txn::kNoTrxId), 0);
    ASSERT_TRUE(lease.ok());
    Ok("DELETE FROM k WHERE id = 5");
    Session s;
    Ok("BEGIN", &s);
    RefuseOnce([&] { lease.value().Release(); });
    const std::string reply = RunAsync("INSERT INTO k VALUES (5, '" + kNew + "', 2)", s).response;
    ASSERT_TRUE(Starts(reply, "INSERTED")) << reply;
    ASSERT_EQ(placements_, 2) << "the statement was not run again";
    ASSERT_FALSE(OldReads()) << "the second placement did not retire the tombstone";
    ASSERT_FALSE(Starts(RunAsync("COMMIT", s).response, "ERR"));
    EXPECT_EQ(Counts().noted.values, 0u) << "a value the retire released is owed again";
}

// Y6 (RL2's oid): the note stands for one that names a page the dropped
// relation had and another has taken since - `u`'s own live value.
TEST_F(OwedValuesTest, Y6ADroppedRelationsNotesReleaseNothingOfThePagesNewOwner) {
    const std::uint32_t dropped =
        static_cast<std::uint32_t>(AccessIn(boot_->catalog, "k")->oid);
    Ok("CREATE TABLE u (id int64, s varchar(16)) BTREE");
    Ok("INSERT INTO u VALUES (1, '" + kNew + "')");
    const auto theirs = SpillsIn(store_, boot_->catalog, "u", 1);
    ASSERT_EQ(theirs.size(), 1u);
    Ok("UPDATE k SET s = '" + kNew + "' WHERE id = 5");
    Ok("DROP TABLE k");
    owed_.Add(txn::kAlwaysVisibleTrxId,
              {{dropped, theirs[0].len, {theirs[0].page_id, theirs[0].slot}}});
    EXPECT_EQ(Counts().pending.values, 2u);
    Step();
    EXPECT_TRUE(SlotReads(store_, theirs[0])) << "another relation's value was released";
    EXPECT_NE(Local("SELECT s FROM u WHERE id = 1").find(kNew), std::string::npos);
    EXPECT_EQ(Counts().pending.values, 0u) << "a dropped relation's notes were kept";
    EXPECT_EQ(Counts().released.values, 0u);
    EXPECT_EQ(Counts().forgotten.values, 2u) << "noted, and accounted for nowhere";
}

// RL2's `IX`: the value is ready when the drop takes its `X`, and the drop
// can still be rolled back.
TEST_F(OwedValuesTest, AReadyValueWaitsForTheDropThatHoldsItsRelation) {
    Ok("UPDATE k SET s = '" + kNew + "' WHERE id = 5");
    for (int i = 0; i < 4; ++i) {  // every stage, and no release
        stamps_.PublishUnits(0, stamps_.Now());
        ASSERT_TRUE(dispatcher_->StepOwedRelease(0).ok());
    }
    ASSERT_EQ(owed_.ReadyRelations().size(), 1u);
    Session ddl;
    Ok("BEGIN", &ddl);
    Ok("DROP TABLE k", &ddl);
    Step();
    EXPECT_EQ(Counts().pending.values, 1u);
    EXPECT_TRUE(OldReads()) << "released under a drop's X";
    Ok("ROLLBACK", &ddl);
    Step();
    EXPECT_EQ(Counts().released.values, 1u);
}

// A relation with more ready than one step releases holds back no other.
TEST_F(OwedValuesTest, ARelationWithMoreReadyThanAStepReleasesLeavesTheNextItsTurn) {
    Ok("CREATE TABLE u (id int64, s varchar(16)) BTREE");
    Ok("INSERT INTO u VALUES (1, '" + kOld + "')");
    const auto theirs = SpillsIn(store_, boot_->catalog, "u", 1);
    for (int i = 10; i < 20; ++i) {
        Ok("INSERT INTO k VALUES (" + std::to_string(i) + ", '" + kOld + "', 1)");
    }
    Ok("UPDATE k SET s = 'in' WHERE id >= 10");
    Ok("UPDATE u SET s = 'in' WHERE id = 1");
    for (int i = 0; i < 4; ++i) {
        stamps_.PublishUnits(0, stamps_.Now());
        ASSERT_TRUE(dispatcher_->StepOwedRelease(0).ok());
    }
    ASSERT_EQ(owed_.ReadyRelations().size(), 2u);
    ASSERT_TRUE(dispatcher_->StepOwedRelease(2).ok());
    ASSERT_TRUE(dispatcher_->StepOwedRelease(2).ok());
    EXPECT_FALSE(SlotReads(store_, theirs[0])) << "the second relation had no turn";
    EXPECT_EQ(Counts().released.values, 4u);
}

// RL4: a value leaves the queue before its release, and a failure is counted
// and not tried again, with the ones beside it released.
TEST_F(OwedValuesTest, ARefusedReleaseIsCountedOnceAndHoldsBackNoOther) {
    const std::uint32_t oid = static_cast<std::uint32_t>(AccessIn(boot_->catalog, "k")->oid);
    owed_.Add(txn::kAlwaysVisibleTrxId, {{oid, 100, {old_[0].page_id, 4000}}});
    Ok("UPDATE k SET s = '" + kNew + "' WHERE id = 5");
    int failures = 0;
    for (int i = 0; i < 8; ++i) {
        stamps_.PublishUnits(0, stamps_.Now());
        if (!dispatcher_->StepOwedRelease(64).ok()) ++failures;
    }
    EXPECT_EQ(failures, 1);
    EXPECT_EQ(Counts().refused.values, 1u);
    EXPECT_EQ(Counts().released.values, 1u);
    EXPECT_EQ(Counts().pending.values, 0u);
    EXPECT_FALSE(OldReads());
}

TEST_F(OwedValuesTest, AStepReleasesNoMoreThanItsBudget) {
    const PageId root = AccessIn(boot_->catalog, "k")->varheap_page_id;
    for (int i = 10; i < 40; ++i) {
        Ok("INSERT INTO k VALUES (" + std::to_string(i) + ", '" + kOld + "', 1)");
    }
    Ok("UPDATE k SET s = 'in' WHERE id >= 10");
    ASSERT_EQ(LiveSlotsOf(store_, root), 31u);
    for (int i = 0; i < 6 && Counts().released.values == 0; ++i) {
        stamps_.PublishUnits(0, stamps_.Now());
        ASSERT_TRUE(dispatcher_->StepOwedRelease(7).ok());
    }
    EXPECT_EQ(Counts().released.values, 7u);
    Step(2);
    EXPECT_EQ(LiveSlotsOf(store_, root), 1u);
}

// A commit's backlog of many batches waits each grace out once: with a unit open
// across its first steps, every batch has its stamp by the time the unit ends.
// RL1: values that join a batch already waiting take its stamp forward with
// them, and never join the batch at the front, which would then wait for good.
TEST_F(OwedValuesTest, AValueThatJoinsAWaitingBatchWaitsAGraceOfItsOwn) {
    const auto oid = static_cast<std::uint32_t>(AccessIn(boot_->catalog, "k")->oid);
    const auto advance = [&] { owed_.Advance(*txns_, stamps_); };
    const auto ready = [&] {
        std::vector<std::uint32_t> lens;
        while (const auto value = owed_.TakeReady(oid)) lens.push_back(value->len);
        return lens;
    };
    std::uint64_t before_the_join = 0;
    for (const std::uint32_t len : {101u, 102u, 103u}) {
        before_the_join = stamps_.Now();  // the second batch's stamp, at the third
        owed_.Add(txn::kAlwaysVisibleTrxId, {txn::OwedValue{oid, len, {old_[0].page_id, 4000}}});
        advance();
    }
    // What the second batch's first value waited for is past; what the one that
    // joined it waits for is not.
    stamps_.PublishUnits(0, before_the_join);
    advance();
    advance();
    EXPECT_TRUE(ready().empty());
    stamps_.PublishUnits(0, stamps_.Now());
    advance();
    advance();
    EXPECT_EQ(ready(), (std::vector<std::uint32_t>{101}));
    stamps_.PublishUnits(0, stamps_.Now());
    advance();
    EXPECT_EQ(ready(), (std::vector<std::uint32_t>{102, 103}));
}

// The tick's cadence: often from the step that found much moved, for twenty
// steps past the last such one, and never where nothing is held or a step failed.
TEST(ReleaseCadenceTest, IsQuickWhileMuchMovesAndForTwentyStepsAfter) {
    using C = txn::ReleaseCadence;
    C cadence;
    std::uint64_t moved = C::kQuickMoves - 1;
    EXPECT_EQ(cadence.After(moved, true), C::kIdleNs);
    EXPECT_EQ(cadence.After(moved += C::kQuickMoves, true), C::kBusyNs);
    for (std::uint32_t i = 1; i < C::kQuickSteps; ++i) {
        EXPECT_EQ(cadence.After(++moved, true), C::kBusyNs) << i;
    }
    EXPECT_EQ(cadence.After(++moved, true), C::kIdleNs);
    EXPECT_EQ(cadence.After(moved += C::kQuickMoves, false), C::kIdleNs);
    EXPECT_EQ(cadence.After(moved, true), C::kBusyNs);
}

TEST_F(OwedValuesTest, ABacklogWaitsEachGraceOnceAndNotOnceABatch) {
    constexpr std::size_t kBatches = 8;
    const auto oid = static_cast<std::uint32_t>(AccessIn(boot_->catalog, "k")->oid);
    owed_.Add(txn::kAlwaysVisibleTrxId,
              std::vector<txn::OwedValue>(kBatches * txn::OwedValues::kBatchValues,
                                          txn::OwedValue{oid, 100, {old_[0].page_id, 4000}}));
    // One step a grace's length: each unit begun before it ends at the next.
    const auto steps = [&](std::size_t n) {
        for (std::size_t i = 0; i < n; ++i) ASSERT_TRUE(dispatcher_->StepOwedRelease(0).ok());
    };
    for (int grace = 0; grace < 2; ++grace) {
        steps(kBatches + 1);
        stamps_.PublishUnits(0, stamps_.Now());
    }
    steps(kBatches);
    std::size_t ready = 0;
    while (owed_.TakeReady(oid).has_value()) ++ready;
    EXPECT_EQ(ready, kBatches * txn::OwedValues::kBatchValues);
}

TEST(OwedValuesQueueTest, AFullQueueDropsWhatDoesNotFitAndCountsIt) {
    txn::OwedValues q(1);
    std::vector<txn::OwedValue> most(txn::OwedValues::kMaxValues - 1,
                                     txn::OwedValue{7, 10, {3, 1}});
    q.Add(1, std::move(most));
    q.Add(2, {{7, 20, {3, 1}}, {7, 30, {3, 2}}, {7, 40, {3, 3}}});
    const txn::OwedValues::Counters c = q.counters();
    EXPECT_EQ(c.pending.values, txn::OwedValues::kMaxValues);
    EXPECT_EQ(c.noted.values, txn::OwedValues::kMaxValues);
    EXPECT_EQ(c.dropped.values, 2u);
    EXPECT_EQ(c.dropped.bytes, 70u);
}

// ---- Y4, Y5: the purge's judge under the driver ----------------------------
//
// Two cores with no reactor running, the words published by the cell as each
// core's iteration would. `PURGE INDEX` judges on core 0 and the driver steps
// under its seam, between the copy of an older version and its decode.

class OwedValuesJudgeTest : public ::testing::Test {
protected:
    void SetUp() override {
        TwoCoreRig::Options options;
        options.unit_stamps = true;
        auto opened = TwoCoreRig::Open(options);
        ASSERT_TRUE(opened.ok()) << opened.status().message();
        rig_ = std::move(opened.value());
        Ok(0, "CREATE TABLE t (id int64, k int64, s varchar(16)) BTREE");
        Ok(0, "CREATE INDEX by_k ON t (k)");
        Ok(0, "INSERT INTO t VALUES (5, 1, '" + kOld + "')");
        Publish(0, stamps().Now());
        Publish(1, stamps().Now());
    }
    void TearDown() override {
        exec::SetOlderVersionSeamForTest(nullptr);
        if (rig_) rig_->core(1).transactions().SetMintSeamForTest(nullptr);
    }
    CommandDispatcher& d(std::uint32_t core) { return rig_->core(core).dispatcher(); }
    sched::UnitStamps& stamps() { return *rig_->unit_stamps(); }
    void Publish(std::uint32_t core, std::uint64_t word) { stamps().PublishUnits(core, word); }
    std::string On(std::uint32_t core, const std::string& sql, Session* s = nullptr) {
        CurrentCoreGuard as(core);
        return d(core).Dispatch(sql, s).response;
    }
    void Ok(std::uint32_t core, const std::string& sql, Session* s = nullptr) {
        const std::string reply = On(core, sql, s);
        ASSERT_FALSE(Starts(reply, "ERR")) << sql << " -> " << reply;
    }
    void Step() {
        CurrentCoreGuard as(0);
        auto stepped = d(0).StepOwedRelease(64);
        ASSERT_TRUE(stepped.ok()) << stepped.status().message();
    }
    txn::OwedValues::Counters Counts() {
        return rig_->core(0).transactions().owed_values()->counters();
    }
    // `PURGE INDEX` as a unit begun now on core 0, `held` run once under its
    // seam; core 0's word stays the unit's until it ends.
    std::string Judge(std::function<void()> held) {
        const std::uint64_t begun = stamps().Now();
        Publish(0, begun);
        bool fired = false;
        exec::SetOlderVersionSeamForTest([&] {
            if (std::exchange(fired, true)) return;
            held();
        });
        const std::string reply = On(0, "PURGE INDEX by_k");
        exec::SetOlderVersionSeamForTest(nullptr);
        EXPECT_TRUE(fired) << "the judge read no older version";
        return reply;
    }

    std::unique_ptr<TwoCoreRig> rig_;
};

TEST_F(OwedValuesJudgeTest, Y4AJudgeThatCopiedAVersionIsWaitedForThoughItsWriterResolves) {
    Session reader;
    Ok(1, "SET ISOLATION LEVEL REPEATABLE READ", &reader);
    Ok(1, "BEGIN READ ONLY", &reader);
    Ok(1, "SELECT id FROM t", &reader);
    Ok(0, "UPDATE t SET s = '" + kNew + "' WHERE id = 5");
    const std::string reply = Judge([&] {
        Ok(1, "COMMIT", &reader);
        for (int i = 0; i < 6; ++i) {
            Publish(1, stamps().Now());
            Step();
        }
        EXPECT_EQ(Counts().released.values, 0u);
    });
    EXPECT_FALSE(Starts(reply, "ERR")) << reply;
    for (int i = 0; i < 4; ++i) {
        Publish(0, stamps().Now());
        Publish(1, stamps().Now());
        Step();
    }
    EXPECT_EQ(Counts().released.values, 1u);
}

TEST_F(OwedValuesJudgeTest, Y5AJudgeToldNotResolvedByAMintUnderWayIsWaitedForByTheSecondStamp) {
    std::atomic<int> at{0};       // 1: the ceiling is read; 2: the bound is stored
    std::atomic<int> allowed{0};
    rig_->core(1).transactions().SetMintSeamForTest([&](bool stored) {
        const int point = stored ? 2 : 1;
        if (at.load() >= point) return;  // a later mint of the thread
        at.store(point);
        while (allowed.load() < point) std::this_thread::sleep_for(1ms);
    });
    std::thread mint([&] {
        Session s;
        Ok(1, "BEGIN", &s);
        Ok(1, "COMMIT", &s);
    });
    // A cell that ends early lets the mint go and joins it.
    struct Joined {
        std::atomic<int>& allowed;
        std::thread& mint;
        ~Joined() {
            allowed.store(2);
            if (mint.joinable()) mint.join();
        }
    } const joined{allowed, mint};
    ASSERT_TRUE(Within(5000ms, [&] { return at.load() == 1; }));
    // The mint holds a ceiling below this commit and has stored nothing: the
    // writer is judged resolved, and the first stamp taken.
    Ok(0, "UPDATE t SET s = '" + kNew + "' WHERE id = 5");
    const std::uint64_t before = stamps().Now();
    Publish(0, before);
    Step();
    ASSERT_EQ(stamps().Now(), before + 1) << "the writer was not judged resolved";
    // The store puts the horizon back below the writer.
    allowed.store(1);
    ASSERT_TRUE(Within(5000ms, [&] { return at.load() == 2; }));
    const std::string reply = Judge([&] {
        allowed.store(2);
        mint.join();
        for (int i = 0; i < 6; ++i) {
            Publish(1, stamps().Now());
            Step();
        }
        EXPECT_EQ(Counts().released.values, 0u);
        EXPECT_GE(stamps().Now(), before + 2) << "the second stamp was not reached";
    });
    EXPECT_FALSE(Starts(reply, "ERR")) << reply;
    for (int i = 0; i < 4; ++i) {
        Publish(0, stamps().Now());
        Publish(1, stamps().Now());
        Step();
    }
    EXPECT_EQ(Counts().released.values, 1u);
}

// ---- Two reactors, and a reader held across the driver's ticks -------------

struct Script {
    Session session;
    std::vector<std::string> lines;
    std::vector<DispatchOutcome> outs;
    std::atomic<std::size_t> done{0};
    std::function<void()> after;  // on the core's thread
};

sched::Coro RunScript(CommandDispatcher& d, Script& s) {
    s.outs.resize(s.lines.size());
    for (std::size_t i = 0; i < s.lines.size(); ++i) {
        co_await d.DispatchAsync(s.lines[i], &s.session, &s.outs[i]);
        s.done.store(i + 1, std::memory_order_release);
    }
    if (s.after) s.after();
    co_return Status::OK();
}

TEST(OwedValuesRigTest, ALateReaderReadsEveryValueWholeUnderTheDriversTicks) {
    constexpr int kRows = 1200;
    TwoCoreRig::Options options;
    options.unit_stamps = true;
    options.max_idle_block_ms = 5;
    auto opened = TwoCoreRig::Open(options);
    ASSERT_TRUE(opened.ok()) << opened.status().message();
    TwoCoreRig& rig = *opened.value();
    {
        CurrentCoreGuard as(0);
        crash_rig::Ok(rig.core(0).dispatcher(),
                      "CREATE TABLE t (id int64, s varchar(16), pad varchar(2000)) BTREE");
        for (int at = 1; at <= kRows; at += 100) {
            std::string sql = "INSERT INTO t VALUES ";
            for (int id = at; id < at + 100; ++id) {
                sql += (id == at ? "(" : ", (") + std::to_string(id) + ", '" + kOld + "', 'x')";
            }
            crash_rig::Ok(rig.core(0).dispatcher(), sql);
        }
    }
    // The held reader: idle in its transaction while everything is written
    // twice, then a walk that yields while the driver is behind it.
    Script reader;
    reader.lines = {"SET ISOLATION LEVEL REPEATABLE READ", "SET PRIORITY analytic",
                    "BEGIN READ ONLY", "SELECT id FROM t WHERE id = 1"};
    Script late;
    Script writer;
    for (const std::string& value : {kNew, std::string(100, 'm')}) {
        for (int at = 1; at <= kRows; at += 50) {
            writer.lines.push_back("UPDATE t SET s = '" + value + "' WHERE id BETWEEN " +
                                   std::to_string(at) + " AND " + std::to_string(at + 49));
        }
    }
    rig.core(0).scheduler().SubmitEvery(1'000'000, [&rig] {
        auto stepped = rig.core(0).dispatcher().StepOwedRelease(256);
        EXPECT_TRUE(stepped.ok()) << stepped.status().message();
    });
    const auto submit = [&rig](std::uint32_t core, Script& s) {
        rig.Post(core, sched::MakeCoroTask(sched::SchedulingGroup::kForeground,
                                           RunScript(rig.core(core).dispatcher(), s)));
    };
    const auto ended = [&rig](std::uint32_t core, Script& s) {
        return KickUntil(rig, core, [&] { return s.done.load() == s.lines.size(); }, 60000ms);
    };
    rig.Start();
    submit(1, reader);
    ASSERT_TRUE(ended(1, reader));
    submit(1, writer);  // a peer's commits hand over while core 0 steps
    ASSERT_TRUE(ended(1, writer));
    for (const DispatchOutcome& out : writer.outs) {
        ASSERT_FALSE(Starts(out.response, "ERR")) << out.response;
    }
    std::this_thread::sleep_for(50ms);  // ticks that find nothing resolved
    const txn::OwedValues& owed = *rig.core(0).transactions().owed_values();
    EXPECT_EQ(owed.counters().noted.values, 2u * kRows);
    EXPECT_EQ(owed.counters().released.values, 0u) << "released under a reader";

    reader.done.store(0);
    reader.lines = {"SELECT s FROM t", "COMMIT", "SELECT s FROM t"};
    submit(1, reader);
    ASSERT_TRUE(ended(1, reader));
    EXPECT_TRUE(KickUntil(rig, 1, [&] {
        rig.wakers().Kick(0);
        return owed.counters().pending.values == 0;
    }, 20000ms)) << owed.counters().pending.values << " values are still held";
    rig.Stop();

    const auto count = [](const std::string& reply, const std::string& value) {
        std::size_t n = 0;
        for (std::size_t at = reply.find(value); at != std::string::npos;
             at = reply.find(value, at + value.size())) {
            ++n;
        }
        return n;
    };
    EXPECT_EQ(count(reader.outs[0].response, kOld), static_cast<std::size_t>(kRows))
        << reader.outs[0].response.substr(0, 300);
    EXPECT_EQ(count(reader.outs[2].response, std::string(100, 'm')),
              static_cast<std::size_t>(kRows))
        << reader.outs[2].response.substr(0, 300);
    EXPECT_EQ(owed.counters().released.values, 2u * kRows);
    EXPECT_EQ(owed.counters().refused.values, 0u);
    const PageId root = AccessIn(rig.core(0).catalog(), "t")->varheap_page_id;
    EXPECT_EQ(LiveSlotsOf(rig.store(), root), static_cast<std::size_t>(kRows));
}

// ---- Y7: a crash at every record of E1 to E4 -------------------------------

TEST(OwedValuesCrashTest, Y7AnUpdateItsCommitAndItsReleasesCutAtEveryRecordKeepWhatIsCommitted) {
    // Row 5's value is a chain of chunks, row 9's one slot.
    const std::string chain(3 * 8000 + 11, 'c');
    crash_rig::TempDir before;
    crash_rig::TempDir after;
    {
        TwoCoreRig::Options options;
        options.file_backed = true;
        options.unit_stamps = true;
        auto opened = TwoCoreRig::Open(options);
        ASSERT_TRUE(opened.ok()) << opened.status().message();
        TwoCoreRig& rig = *opened.value();
        CurrentCoreGuard as(0);
        CommandDispatcher& d = rig.core(0).dispatcher();
        crash_rig::Ok(d, "CREATE TABLE t (id int64, s varchar(16)) BTREE");
        crash_rig::Ok(d, "INSERT INTO t VALUES (5, '" + chain + "')");
        crash_rig::Ok(d, "INSERT INTO t VALUES (9, '" + kOld + "')");
        ASSERT_TRUE(rig.Snapshot(before.path).ok());
        crash_rig::Ok(d, "UPDATE t SET s = '" + kNew + "' WHERE id >= 5");
        for (int i = 0; i < 4; ++i) {
            rig.unit_stamps()->PublishUnits(0, rig.unit_stamps()->Now());
            rig.unit_stamps()->PublishUnits(1, rig.unit_stamps()->Now());
            auto stepped = d.StepOwedRelease(64);
            ASSERT_TRUE(stepped.ok()) << stepped.status().message();
        }
        ASSERT_EQ(rig.core(0).transactions().owed_values()->counters().released.values, 2u);
        ASSERT_TRUE(rig.Snapshot(after.path).ok());
    }
    std::size_t cuts_after_commit = 0;
    std::size_t least = SIZE_MAX;
    crash_rig::CutEverywhere(before.path, after.path, [&](Expeditor& db, bool committed,
                                                          const std::string& where) {
        CurrentCoreGuard as(0);
        SCOPED_TRACE(where);
        const std::string five = db.dispatcher().Dispatch("SELECT s FROM t WHERE id = 5").response;
        const std::string nine = db.dispatcher().Dispatch("SELECT s FROM t WHERE id = 9").response;
        EXPECT_TRUE(five == "s\\n" + (committed ? kNew : chain)) << five.substr(0, 200);
        EXPECT_TRUE(nine == "s\\n" + (committed ? kNew : kOld)) << nine.substr(0, 200);
        const std::size_t live =
            LiveSlotsOf(db.store(), AccessIn(db.catalog(), "t")->varheap_page_id);
        if (committed) {
            ++cuts_after_commit;
            least = std::min(least, live);
        } else {
            EXPECT_EQ(live, varheap::ChunkCount(chain.size()) + 1);
        }
        crash_rig::Ok(db.dispatcher(), "UPDATE t SET s = '" + kOld + "' WHERE id = 5");
    });
    EXPECT_GT(cuts_after_commit, varheap::ChunkCount(chain.size())) << "no cut between chunks";
    EXPECT_EQ(least, 2u) << "the whole log leaves only the current values";
}

}  // namespace
}  // namespace kds::server
