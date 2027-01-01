#include "file_rig_crash.hpp"
#include "lock_family_fixture.hpp"
#include "two_core_rig.hpp"
#include "view_text.hpp"

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "kds/base/current_core.hpp"
#include "kds/catalog/catalog.hpp"
#include "kds/exec/catalog_spills.hpp"
#include "kds/exec/tombstone_retire.hpp"
#include "kds/storage/btree/btree.hpp"
#include "kds/storage/heap/heap_page.hpp"
#include "kds/storage/varheap.hpp"

// **The engine's retire of a delete-marked row** (KEY-AA-001-S3;
// `docs/spec/heap-and-tuple.md` §4.1e; the proof's RT1 to RT6 and cells X17,
// X18 and X28, `instructions/v3.6.0/key-aa-001-s1-proof.md` §2, §9).
//
// What each cell pins is the rule in its name: a `DELETE` writes no retire
// (R3); a tombstone is retired only once its deleter has decided and every
// reader is past it (RT1), as the slot the exclusive hold reads (RT2), its
// values released after it (RT3), under the relation's `IX` (RT4); an
// `INSERT` at a full leaf retires the leaf's resolved tombstones in place of
// a split (RT6), and one naming a deleted key retires its tombstone first
// where no reader is behind the delete.

namespace kds::server {
namespace {

bool Starts(const std::string& s, const char* prefix) { return s.rfind(prefix, 0) == 0; }

// ---- The queue -------------------------------------------------------------

TEST(RetireQueueTest, AVisitStrikesItsLeafsNotesAndKeepsOneForALeafNotYetEmptied) {
    exec::RetireQueue q;
    for (std::uint64_t key : {10u, 11u, 12u, 40u}) q.Add(7, key);
    q.BeginStep();
    auto first = q.Take();
    ASSERT_TRUE(first.has_value());
    EXPECT_EQ(first->key, 10u);
    // The leaf held keys 10 to 20 and still holds a tombstone a reader needs.
    q.Settle(7, 10, 20, /*again=*/true);
    EXPECT_EQ(q.counters().pending, 2u) << "the leaf's one kept note, and key 40's";
    auto second = q.Take(7);
    ASSERT_TRUE(second.has_value());
    EXPECT_EQ(second->key, 40u) << "the kept note was served before it was due";
    q.Settle(7, 40, 40, /*again=*/false);
    EXPECT_FALSE(q.Take().has_value());
    for (std::uint64_t step = 1; step < exec::RetireQueue::kRetrySteps; ++step) {
        q.BeginStep();
        EXPECT_FALSE(q.Take().has_value()) << "due " << step << " steps after the visit";
    }
    q.BeginStep();
    auto kept = q.Take();
    ASSERT_TRUE(kept.has_value());
    EXPECT_EQ(kept->key, 10u);
    EXPECT_EQ(q.counters().pending, 0u);
}

// A `DELETE` that marks a row on the leaf while it is being visited: the
// visit's scan may have passed the row, so its note outlives the visit.
TEST(RetireQueueTest, ANoteAddedUnderAVisitIsNotStruckByIt) {
    exec::RetireQueue q;
    q.Add(7, 10);
    q.Add(7, 12);
    q.BeginStep();
    auto taken = q.Take();
    ASSERT_TRUE(taken.has_value());
    q.Add(7, 15);  // marked after the visit's note was taken
    q.Add(7, 12);  // and a key deleted again under the visit
    q.Settle(7, 10, 20, /*again=*/false);
    EXPECT_EQ(q.counters().pending, 2u) << "the visit struck a note added under it";
    auto first = q.Take(7);
    ASSERT_TRUE(first.has_value());
    EXPECT_EQ(first->key, 12u);
    auto second = q.Take(7);
    ASSERT_TRUE(second.has_value());
    EXPECT_EQ(second->key, 15u);
    // A later visit, with nothing added under it, strikes what it covers.
    q.Add(7, 16);
    q.BeginStep();
    ASSERT_TRUE(q.Take().has_value());
    q.Settle(7, 10, 20, /*again=*/false);
    EXPECT_EQ(q.counters().pending, 0u);
}

TEST(RetireQueueTest, AFullQueueDropsANoteAndCountsIt) {
    exec::RetireQueue q;
    for (std::uint64_t key = 1; key <= exec::RetireQueue::kMaxNotes; ++key) q.Add(7, key);
    q.Add(7, exec::RetireQueue::kMaxNotes + 1);
    q.Add(8, 1);
    const exec::RetireQueue::Counters c = q.counters();
    EXPECT_EQ(c.pending, exec::RetireQueue::kMaxNotes);
    EXPECT_EQ(c.noted, exec::RetireQueue::kMaxNotes);
    EXPECT_EQ(c.dropped, 2u);
    // A key noted twice is one note, and a relation gone takes its notes.
    q.Add(7, 1);
    EXPECT_EQ(q.counters().dropped, 2u);
    q.Forget(7);
    EXPECT_EQ(q.counters().pending, 0u);
}

TEST(RetireQueueTest, RelationsAreServedInTurn) {
    exec::RetireQueue q;
    q.Add(7, 1);
    q.Add(7, 2);
    q.Add(9, 1);
    q.BeginStep();
    std::vector<std::uint64_t> served;
    while (auto note = q.Take()) served.push_back(note->oid);
    EXPECT_EQ(served, (std::vector<std::uint64_t>{7, 9, 7}));
}

// ---- One dispatcher --------------------------------------------------------

class TombstoneRetireTest : public LockFamilyTest {
protected:
    void SetUp() override {
        LockFamilyTest::SetUp();
        ASSERT_TRUE(Starts(Local("CREATE TABLE k (id int64, s varchar(16)) BTREE"), "CREATED"));
        ASSERT_TRUE(Starts(Local("INSERT INTO k VALUES (5, '" + kLong + "')"), "INSERTED"));
        ASSERT_TRUE(Starts(Local("INSERT INTO k VALUES (9, 'nine')"), "INSERTED"));
    }
    std::string On(Session& s, const std::string& sql) {
        return dispatcher_->Dispatch(sql, &s).response;
    }
    // A REPEATABLE READ transaction whose snapshot is minted here.
    void BeginReader(Session& s) {
        ASSERT_FALSE(Starts(On(s, "SET ISOLATION LEVEL REPEATABLE READ"), "ERR"));
        ASSERT_TRUE(Starts(On(s, "BEGIN"), "BEGIN"));
        ASSERT_FALSE(Starts(On(s, "SELECT id FROM k"), "ERR"));
    }
    std::uint64_t Counted(const std::string& table, const std::string& column) {
        return std::stoull(
            testing_view::RelationField(*dispatcher_, "relation_stats", table, column)
                .value_or("0"));
    }
    const catalog::TableAccess* Access(const std::string& table) {
        auto oid = boot_->catalog.FindTableOidByName(catalog::kNamespacePublic, table);
        EXPECT_TRUE(oid.ok()) << oid.status().message();
        if (!oid.ok()) return nullptr;
        auto access = boot_->catalog.InitTableAccess(oid.value());
        EXPECT_TRUE(access.ok()) << access.status().message();
        return access.ok() ? access.value() : nullptr;
    }
    // What `key`'s slot holds: no keyed slot, a tombstone, or a live row.
    enum class Slot { kNone, kTombstone, kLive };
    struct Held {
        Slot slot = Slot::kNone;
        std::uint64_t undo_ptr = 0;
        std::vector<exec::SpillRef> spills;
    };
    Held SlotOf(const std::string& table, std::uint64_t key) {
        Held out;
        const catalog::TableAccess* access = Access(table);
        if (access == nullptr) return out;
        auto at = btree::BtreeLookup(store_, access->desc_page_id, key);
        if (!at.ok()) return out;
        auto tuple = heap::PageView(at.value().leaf.bytes()).ReadTuple(at.value().slot);
        EXPECT_TRUE(tuple.ok()) << tuple.status().message();
        if (!tuple.ok()) return out;
        out.slot = tuple.value().deleted ? Slot::kTombstone : Slot::kLive;
        out.undo_ptr = tuple.value().undo_ptr;
        EXPECT_TRUE(exec::RowSpills(*access, tuple.value().payload, out.spills).ok());
        return out;
    }
    bool Reads(const exec::SpillRef& ref) {
        auto page = store_.GetForRead(ref.page_id);
        EXPECT_TRUE(page.ok()) << page.status().message();
        return page.ok() && varheap::PageRead(page.value().bytes(), ref.slot).ok();
    }
    // The driver, `steps` ticks of it.
    void Step(int steps = 1) {
        for (int i = 0; i < steps; ++i) {
            auto stepped = dispatcher_->StepTombstoneRetire(64);
            ASSERT_TRUE(stepped.ok()) << stepped.status().message();
        }
    }
    std::uint64_t Pending() { return dispatcher_->retire_queue().counters().pending; }
    // Rows `1..n` of a new `(id, v)` btree `table`, and how many fill its
    // one leaf: the count after which the next row splits it.
    std::uint64_t LeafCapacity() {
        EXPECT_TRUE(Starts(Local("CREATE TABLE cap (id int64, v int64) BTREE"), "CREATED"));
        for (std::uint64_t id = 1;; ++id) {
            EXPECT_TRUE(Starts(Local("INSERT INTO cap VALUES (" + std::to_string(id) + ", 0)"),
                               "INSERTED"));
            if (Counted("cap", "leaves") == 2) return id - 1;
            if (id > 2000) {
                ADD_FAILURE() << "a leaf never filled";
                return 0;
            }
        }
    }
    void FillOneLeaf(const std::string& table, std::uint64_t rows) {
        ASSERT_TRUE(Starts(Local("CREATE TABLE " + table + " (id int64, v int64) BTREE"),
                           "CREATED"));
        for (std::uint64_t id = 1; id <= rows; ++id) {
            ASSERT_TRUE(Starts(
                Local("INSERT INTO " + table + " VALUES (" + std::to_string(id) + ", 0)"),
                "INSERTED"));
        }
        ASSERT_EQ(Counted(table, "leaves"), 1u);
    }

    static constexpr int kPastRetry = static_cast<int>(exec::RetireQueue::kRetrySteps) + 1;
    // Long enough to spill out of a 16-byte inline cell.
    const std::string kLong = std::string(100, 'o');
};

// R3, RT1, RT3, RT5.
TEST_F(TombstoneRetireTest, ADeleteWritesNoRetireAndTheDriverRetiresItsTombstoneAndReleasesItsValue) {
    const std::uint64_t purged = Counted("k", "purged");
    ASSERT_EQ(Local("DELETE FROM k WHERE id = 5"), "DELETED 1");
    const Held tomb = SlotOf("k", 5);
    ASSERT_EQ(tomb.slot, Slot::kTombstone) << "the DELETE retired its own row (R3)";
    ASSERT_EQ(tomb.spills.size(), 1u);
    EXPECT_TRUE(Reads(tomb.spills.front()));
    EXPECT_EQ(Counted("k", "purged"), purged);
    EXPECT_EQ(Pending(), 1u) << "the DELETE left no note";

    Step();
    EXPECT_EQ(SlotOf("k", 5).slot, Slot::kNone) << "the driver left the tombstone";
    EXPECT_FALSE(Reads(tomb.spills.front())) << "the retired row's value was not released";
    EXPECT_EQ(Counted("k", "purged"), purged + 1);
    EXPECT_EQ(Pending(), 0u);
    EXPECT_EQ(SlotOf("k", 9).slot, Slot::kLive);
    EXPECT_NE(Local("SELECT s FROM k WHERE id = 9").find("nine"), std::string::npos);
    EXPECT_EQ(testing_view::MetaField(Local("SHOW META"), "retire_notes_pending"), "0");
    EXPECT_EQ(testing_view::MetaField(Local("SHOW META"), "retire_notes_dropped"), "0");
}

// RT1: a reader behind the delete.
TEST_F(TombstoneRetireTest, ATombstoneAReaderStillNeedsIsKeptAndRetiredOnceThatReaderEnds) {
    Session reader;
    BeginReader(reader);
    ASSERT_EQ(Local("DELETE FROM k WHERE id = 5"), "DELETED 1");
    const Held tomb = SlotOf("k", 5);
    Step();
    EXPECT_EQ(SlotOf("k", 5).slot, Slot::kTombstone)
        << "retired under a reader whose snapshot predates the delete";
    EXPECT_TRUE(Reads(tomb.spills.front()));
    EXPECT_NE(On(reader, "SELECT s FROM k WHERE id = 5").find(kLong), std::string::npos)
        << "the reader lost the row it is entitled to";
    EXPECT_EQ(Pending(), 1u) << "the leaf's note was not kept";
    // Not asked again at once: the note is due a second of ticks later.
    Step(2);
    EXPECT_EQ(Pending(), 1u);
    ASSERT_TRUE(Starts(On(reader, "COMMIT"), "COMMIT"));
    Step(kPastRetry);
    EXPECT_EQ(SlotOf("k", 5).slot, Slot::kNone);
    EXPECT_FALSE(Reads(tomb.spills.front()));
    EXPECT_EQ(Pending(), 0u);
}

// RT1 under a view that holds no transaction id (BH-S1's Census A row 5): a
// `READ ONLY` transaction's snapshot is registered with the horizon across
// its statements, so the retire keeps the row it is owed.
TEST_F(TombstoneRetireTest, ATombstoneAReadOnlyTransactionStillNeedsIsKeptAcrossItsStatements) {
    Session reader;
    ASSERT_TRUE(Starts(On(reader, "BEGIN READ ONLY ISOLATION LEVEL REPEATABLE READ"), "BEGIN"));
    ASSERT_NE(On(reader, "SELECT s FROM k WHERE id = 5").find(kLong), std::string::npos);
    ASSERT_EQ(Local("DELETE FROM k WHERE id = 5"), "DELETED 1");
    // A second statement boundary, so the hold is across statements.
    ASSERT_FALSE(Starts(On(reader, "SELECT id FROM k WHERE id = 9"), "ERR"));
    Step();
    EXPECT_EQ(SlotOf("k", 5).slot, Slot::kTombstone)
        << "retired under a read-only view that predates the delete";
    EXPECT_NE(On(reader, "SELECT s FROM k WHERE id = 5").find(kLong), std::string::npos)
        << "the read-only view lost the row it was owed";
    ASSERT_TRUE(Starts(On(reader, "COMMIT"), "COMMIT"));
    Step(kPastRetry);
    EXPECT_EQ(SlotOf("k", 5).slot, Slot::kNone) << "the ended view still held the horizon";
}

// RT1: a deleter in flight; and a delete rolled back is no tombstone.
TEST_F(TombstoneRetireTest, AnUndecidedDeletesTombstoneIsKeptAndItsRollbackLeavesTheRow) {
    const std::uint64_t purged = Counted("k", "purged");
    Session deleter;
    ASSERT_TRUE(Starts(On(deleter, "BEGIN"), "BEGIN"));
    ASSERT_EQ(On(deleter, "DELETE FROM k WHERE id = 5"), "DELETED 1");
    Step();
    EXPECT_EQ(SlotOf("k", 5).slot, Slot::kTombstone) << "an undecided delete was retired";
    EXPECT_EQ(Pending(), 1u);
    ASSERT_TRUE(Starts(On(deleter, "ROLLBACK"), "ROLLBACK"));
    Step(kPastRetry);
    EXPECT_EQ(SlotOf("k", 5).slot, Slot::kLive);
    EXPECT_NE(Local("SELECT s FROM k WHERE id = 5").find(kLong), std::string::npos);
    EXPECT_EQ(Counted("k", "purged"), purged);
    EXPECT_EQ(Pending(), 0u);
}

// RT4, X17: a DDL's `X` on the relation refuses the step its `IX`.
TEST_F(TombstoneRetireTest, AStepIsRefusedItsIxWhileADdlHoldsTheRelation) {
    ASSERT_EQ(Local("DELETE FROM k WHERE id = 5"), "DELETED 1");
    Session ddl;
    ASSERT_TRUE(Starts(On(ddl, "BEGIN"), "BEGIN"));
    ASSERT_FALSE(Starts(On(ddl, "CREATE INDEX kx ON k (s)"), "ERR"));
    Step();
    EXPECT_EQ(SlotOf("k", 5).slot, Slot::kTombstone) << "retired under a build's X";
    EXPECT_EQ(Pending(), 1u) << "the refused step lost its note";
    ASSERT_TRUE(Starts(On(ddl, "COMMIT"), "COMMIT"));
    Step(kPastRetry);
    EXPECT_EQ(SlotOf("k", 5).slot, Slot::kNone);
    EXPECT_EQ(Pending(), 0u);
}

// A relation dropped under its notes ends them.
TEST_F(TombstoneRetireTest, ADroppedRelationsNotesAreForgotten) {
    ASSERT_EQ(Local("DELETE FROM k WHERE id = 5"), "DELETED 1");
    ASSERT_FALSE(Starts(Local("DROP TABLE k"), "ERR"));
    Step();
    EXPECT_EQ(Pending(), 0u);
}

// X28, RT6.
TEST_F(TombstoneRetireTest, AnInsertAtAFullLeafRetiresItsResolvedTombstonesInPlaceOfASplit) {
    const std::uint64_t rows = LeafCapacity();
    ASSERT_GT(rows, 8u);
    const std::string next = std::to_string(rows + 1);

    // The leaf's tombstones resolved for every reader: retired, no split.
    FillOneLeaf("f", rows);
    ASSERT_EQ(Local("DELETE FROM f WHERE id <= 3"), "DELETED 3");
    const std::uint64_t purged = Counted("f", "purged");
    ASSERT_TRUE(Starts(Local("INSERT INTO f VALUES (" + next + ", 0)"), "INSERTED"));
    EXPECT_EQ(Counted("f", "leaves"), 1u) << "the full leaf split with resolved tombstones on it";
    EXPECT_EQ(Counted("f", "purged"), purged + 3);
    for (std::uint64_t id = 1; id <= 3; ++id) EXPECT_EQ(SlotOf("f", id).slot, Slot::kNone);
    EXPECT_EQ(SlotOf("f", 4).slot, Slot::kLive);
    EXPECT_NE(Local("SELECT COUNT(*) FROM f").find(std::to_string(rows - 2)), std::string::npos);

    // A reader behind the delete: nothing is retired, and the leaf splits.
    FillOneLeaf("g", rows);
    Session reader;
    ASSERT_FALSE(Starts(On(reader, "SET ISOLATION LEVEL REPEATABLE READ"), "ERR"));
    ASSERT_TRUE(Starts(On(reader, "BEGIN"), "BEGIN"));
    ASSERT_FALSE(Starts(On(reader, "SELECT id FROM g WHERE id = 1"), "ERR"));
    ASSERT_EQ(Local("DELETE FROM g WHERE id <= 3"), "DELETED 3");
    const std::uint64_t kept = Counted("g", "purged");
    ASSERT_TRUE(Starts(Local("INSERT INTO g VALUES (" + next + ", 0)"), "INSERTED"));
    EXPECT_EQ(Counted("g", "leaves"), 2u);
    EXPECT_EQ(Counted("g", "purged"), kept) << "retired under a reader that needs the rows";
    EXPECT_EQ(SlotOf("g", 2).slot, Slot::kTombstone);
    EXPECT_NE(On(reader, "SELECT COUNT(*) FROM g").find(std::to_string(rows)),
              std::string::npos)
        << "the reader lost a row";
    ASSERT_TRUE(Starts(On(reader, "COMMIT"), "COMMIT"));

    // The deleter in flight - the inserting transaction itself - is no
    // reason to retire: its own tombstones stay, and its rollback finds them.
    FillOneLeaf("h", rows);
    Session self;
    ASSERT_TRUE(Starts(On(self, "BEGIN"), "BEGIN"));
    ASSERT_EQ(On(self, "DELETE FROM h WHERE id <= 3"), "DELETED 3");
    ASSERT_TRUE(Starts(On(self, "INSERT INTO h VALUES (" + next + ", 0)"), "INSERTED"));
    EXPECT_EQ(Counted("h", "leaves"), 2u);
    ASSERT_TRUE(Starts(On(self, "ROLLBACK"), "ROLLBACK"));
    EXPECT_NE(Local("SELECT COUNT(*) FROM h").find(std::to_string(rows)), std::string::npos);
}

// Retire first (proof §3.6): no reader behind the delete.
TEST_F(TombstoneRetireTest, ADeletedKeyNamedAgainWithNoReaderBehindIsRetiredFirstAndPlacedPlain) {
    ASSERT_EQ(Local("DELETE FROM k WHERE id = 5"), "DELETED 1");
    const Held tomb = SlotOf("k", 5);
    const std::uint64_t purged = Counted("k", "purged");
    const std::uint64_t rebinds = Counted("k", "key_rebinds");
    const std::uint64_t debt = Counted("k", "rebind_spills");
    Session s;
    ASSERT_TRUE(Starts(On(s, "BEGIN"), "BEGIN"));
    ASSERT_TRUE(Starts(On(s, "INSERT INTO k VALUES (5, 'again')"), "INSERTED"));
    const Held row = SlotOf("k", 5);
    EXPECT_EQ(row.slot, Slot::kLive);
    EXPECT_EQ(row.undo_ptr, 0u) << "placed over the tombstone, not as a plain insert";
    EXPECT_EQ(Counted("k", "purged"), purged + 1);
    EXPECT_EQ(Counted("k", "key_rebinds"), rebinds);
    EXPECT_EQ(Counted("k", "rebind_spills"), debt) << "a value was left to the queue";
    EXPECT_FALSE(Reads(tomb.spills.front())) << "the tombstone's value was not released";
    // The retire is no transaction's: the rollback takes the row and leaves
    // no tombstone behind.
    ASSERT_TRUE(Starts(On(s, "ROLLBACK"), "ROLLBACK"));
    EXPECT_EQ(SlotOf("k", 5).slot, Slot::kNone);
    ASSERT_TRUE(Starts(Local("INSERT INTO k VALUES (5, 'third')"), "INSERTED"));
    EXPECT_NE(Local("SELECT s FROM k WHERE id = 5").find("third"), std::string::npos);
}

// A reader behind the delete: the row is the slot's next version (IO-1 to
// IO-8), and the reader keeps the row it is entitled to.
TEST_F(TombstoneRetireTest, ADeletedKeyNamedAgainUnderAReaderBehindIsPlacedOverItsTombstone) {
    Session reader;
    BeginReader(reader);
    ASSERT_EQ(Local("DELETE FROM k WHERE id = 5"), "DELETED 1");
    const Held tomb = SlotOf("k", 5);
    const std::uint64_t purged = Counted("k", "purged");
    const std::uint64_t rebinds = Counted("k", "key_rebinds");
    ASSERT_TRUE(Starts(Local("INSERT INTO k VALUES (5, 'again')"), "INSERTED"));
    EXPECT_EQ(Counted("k", "purged"), purged) << "retired under a reader that needs the row";
    EXPECT_EQ(Counted("k", "key_rebinds"), rebinds + 1);
    EXPECT_NE(SlotOf("k", 5).undo_ptr, 0u);
    EXPECT_TRUE(Reads(tomb.spills.front()));
    EXPECT_NE(On(reader, "SELECT s FROM k WHERE id = 5").find(kLong), std::string::npos);
    EXPECT_NE(Local("SELECT s FROM k WHERE id = 5").find("again"), std::string::npos);
    ASSERT_TRUE(Starts(On(reader, "COMMIT"), "COMMIT"));
}

// ---- Two cores: RT2, the window between the judgment and the retire --------
//
// The row purge's races between its phases, re-pointed at the driver (X18;
// the statement and its rig went at KEY-AA-001-S4): core 0's
// step judges the leaf shared, and core 1's statement runs before the step
// takes it exclusive.

class TombstoneRetireRigTest : public ::testing::Test {
protected:
    void SetUp() override {
        auto opened = TwoCoreRig::Open();
        ASSERT_TRUE(opened.ok()) << opened.status().message();
        rig_ = std::move(opened.value());
        CurrentCoreGuard as(0);
        crash_rig::Ok(d(0), "CREATE TABLE t (id int64, v int64) BTREE");
        crash_rig::Ok(d(0), "INSERT INTO t VALUES (5, 1)");
        crash_rig::Ok(d(0), "INSERT INTO t VALUES (9, 1)");
        crash_rig::Ok(d(0), "DELETE FROM t WHERE id = 5");
        // Core 1's `INSERT` is placed over the tombstone, in the slot the
        // step judged, where retire first would take the tombstone itself.
        d(1).SetRetireOnInsert(false);
    }
    void TearDown() override {
        if (rig_) d(0).SetRetireSeamForTest(nullptr);
    }
    CommandDispatcher& d(std::uint32_t core) { return rig_->core(core).dispatcher(); }
    std::string On(std::uint32_t core, const std::string& sql) {
        CurrentCoreGuard as(core);
        return d(core).Dispatch(sql).response;
    }
    // Core 0's step, with `between` run between its two holds.
    void StepWith(std::function<void()> between) {
        bool fired = false;
        d(0).SetRetireSeamForTest([&] {
            if (fired) return;
            fired = true;
            between();
        });
        {
            CurrentCoreGuard as(0);
            auto stepped = d(0).StepTombstoneRetire(64);
            EXPECT_TRUE(stepped.ok()) << stepped.status().message();
        }
        d(0).SetRetireSeamForTest(nullptr);
        EXPECT_TRUE(fired) << "the step never judged a tombstone resolved";
    }
    std::uint64_t Purged() {
        CurrentCoreGuard as(0);
        return std::stoull(
            testing_view::RelationField(d(0), "relation_stats", "t", "purged").value_or("0"));
    }

    std::unique_ptr<TwoCoreRig> rig_;
};

TEST_F(TombstoneRetireRigTest, ARowPlacedAtTheKeyBetweenTheJudgmentAndTheRetireIsNotRetired) {
    std::string placed;
    StepWith([&] { placed = On(1, "INSERT INTO t VALUES (5, 2)"); });
    ASSERT_TRUE(Starts(placed, "INSERTED")) << placed;
    EXPECT_EQ(crash_rig::Ids(d(0), "SELECT id FROM t"), (std::vector<std::uint64_t>{5, 9}))
        << "the row placed at the judged key was retired";
    EXPECT_NE(On(0, "SELECT v FROM t WHERE id = 5").find("2"), std::string::npos);
}

TEST_F(TombstoneRetireRigTest, AKeyDeletedAgainByAnUndecidedDeleterBetweenThePhasesIsKept) {
    // Core 1 names the key again and deletes it in a transaction left open:
    // the slot is delete-marked at the retire, by a deleter nobody judged.
    Session open;
    std::string deleted;
    StepWith([&] {
        CurrentCoreGuard as(1);
        (void)d(1).Dispatch("INSERT INTO t VALUES (5, 2)");
        (void)d(1).Dispatch("BEGIN", &open);
        deleted = d(1).Dispatch("DELETE FROM t WHERE id = 5", &open).response;
    });
    ASSERT_EQ(deleted, "DELETED 1");
    {
        CurrentCoreGuard as(1);
        ASSERT_TRUE(Starts(d(1).Dispatch("ROLLBACK", &open).response, "ROLLBACK"));
    }
    EXPECT_EQ(crash_rig::Ids(d(0), "SELECT id FROM t"), (std::vector<std::uint64_t>{5, 9}))
        << "an undecided delete's tombstone was retired on the earlier deleter's verdict";
}

}  // namespace
}  // namespace kds::server
