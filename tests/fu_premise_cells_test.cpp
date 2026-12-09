// **The `[quiet-wrong]` premises no cell held** (work order FU,
// `instructions/v3.6.0/workorder-fu-quiet-wrong-premises-no-cell-holds.md`).
// Each cell here fails with its rule removed (FU-R1); the order's stage log
// records the single-mutant run that showed it.
//
// Every interleaving is put in place **on one thread** (FU-R5): two
// dispatchers over one catalog, manager and lock table, and a store that runs
// an action at a chosen fetch - another session's statement, landing exactly
// where a second core's would. No cell here claims that two cores drove it.

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <variant>
#include <vector>

#include <gtest/gtest.h>

#include "kds/bootstrap/bootstrap.hpp"
#include "kds/exec/index_ddl.hpp"
#include "kds/exec/index_maintain.hpp"
#include "kds/parser/parser.hpp"
#include "kds/server/command_dispatcher.hpp"
#include "kds/server/session.hpp"
#include "kds/stats/cabin_store.hpp"
#include "kds/storage/heap/heap_page.hpp"
#include "kds/storage/in_memory_page_store.hpp"
#include "kds/txn/lock_table.hpp"
#include "kds/txn/manager.hpp"
#include "kds/txn/trx_id.hpp"
#include "kds/txn/undo_log.hpp"
#include "act_on_fetch_store.hpp"
#include "view_text.hpp"

namespace kds::server {
namespace {

class FuPremiseTest : public ::testing::Test {
protected:
    // Above the manager, which releases its live transactions' borrows
    // through the table when it dies (`lock_family_test.cpp` says why).
    std::unique_ptr<txn::LockTable> locks_;

    void SetUp() override {
        auto boot = bootstrap::BootstrapDatabase(store_, /*now_unix_seconds=*/8000);
        ASSERT_TRUE(boot.ok()) << boot.status().message();
        boot_.emplace(std::move(boot.value()));
        ids_.emplace(boot_->superblock);
        undo_.emplace(store_, /*wal=*/nullptr);
        auto table = txn::LockTable::Create(/*core_count=*/1, /*max_locks_per_txn=*/4096);
        ASSERT_TRUE(table.ok()) << table.status().message();
        locks_ = std::move(table.value());
        txns_.emplace(*ids_, *undo_, store_, /*wal=*/nullptr, /*visibility=*/nullptr, /*core=*/0,
                      locks_.get());
        // `other_` runs what another session does inside a fetch seam.
        for (auto* d : {&dispatcher_, &other_}) {
            d->emplace(boot_->superblock, boot_->catalog, store_, /*log=*/nullptr,
                       /*clock=*/nullptr, /*wal=*/nullptr, wal::DurabilityClass::kRelaxed,
                       exec::Budget(), /*recorder=*/nullptr, /*replay_enabled=*/false,
                       /*access_statistics=*/false, &cabins_, &*txns_);
            (*d)->set_locks(locks_.get());
        }
    }

    std::string Run(const std::string& sql, Session* s = nullptr) {
        return dispatcher_->Dispatch(sql, s).response;
    }
    void Ok(const std::string& sql, const char* prefix, Session* s = nullptr) {
        const std::string out = Run(sql, s);
        ASSERT_EQ(out.rfind(prefix, 0), 0u) << sql << " -> " << out;
    }
    std::string Other(const std::string& sql, Session* s = nullptr) {
        return other_->Dispatch(sql, s).response;
    }
    const catalog::TableAccess* Access(const char* name) {
        auto oid = boot_->catalog.FindTableOidByName(catalog::kNamespacePublic, name);
        EXPECT_TRUE(oid.ok()) << oid.status().message();
        auto access = boot_->catalog.InitTableAccess(oid.value());
        EXPECT_TRUE(access.ok()) << access.status().message();
        return access.value();
    }

    storage::InMemoryPageStore backing_{kFirstUserPageId};
    testing_race::ActOnFetchStore store_{backing_};
    std::optional<bootstrap::BootstrapResult> boot_;
    std::optional<txn::TrxIdSequence> ids_;
    std::optional<txn::UndoLog> undo_;
    std::optional<txn::TransactionManager> txns_;
    stats::CabinStore cabins_;
    std::optional<CommandDispatcher> dispatcher_;
    std::optional<CommandDispatcher> other_;
    using Table = std::vector<std::vector<std::string>>;
};

// **KG-359, CI-R7** (`index_ddl.cpp`, `IndexStagedRow`; `index.md` §10.3):
// a head writer in flight at the backfill's copy is never trusted resolved
// later. The writer began before the build, so its id sorts below the
// build's and the floor passes it once it rolls back; it writes after the
// announce, so no drain would wait for it. Its rollback lands between the
// copy of its row and `trusted`, at the append's first fetch of the index
// tree's root. **Mutation**: the rule's line removed - `trusted` then
// answers true for the rolled-back writer, the walk stops above its undo,
// and the index holds the rolled-back value's entry and none for the row's
// restored version: `WHERE v = 10` answers nothing, with no error.
//
// The build is driven here through `exec::IndexBuild` as the dispatcher
// drives an online one (`ForCreate`, `Announce`, `Step`, `Finish`), because
// a synchronous dispatcher keeps the `X` build, which waits out every writer.
TEST_F(FuPremiseTest, ARowWhoseHeadWriterRolledBackUnderTheBackfillIsIndexedAtItsRestoredVersion) {
    Ok("CREATE TABLE t (id int64, v int64) BTREE", "CREATED");
    Ok("INSERT INTO t VALUES (1, 10)", "INSERTED");
    Ok("INSERT INTO t VALUES (2, 30)", "INSERTED");
    const auto access = Access("t");

    Session writer;
    Ok("BEGIN", "BEGIN", &writer);
    ASSERT_NE(writer.transaction(), nullptr) << "BEGIN issued no id; the cell needs one below the build's";
    const std::uint64_t writer_id = writer.transaction()->id();

    auto build_txn = txns_->Begin(txn::IsolationLevel::kReadCommitted);
    ASSERT_TRUE(build_txn.ok()) << build_txn.status().message();
    txn::Transaction& build_tx = *build_txn.value();
    ASSERT_LT(writer_id, build_tx.id());

    auto parsed = parser::Parse("CREATE INDEX ix ON t (v)");
    ASSERT_TRUE(parsed.ok()) << parsed.status().message();
    const auto& stmt = std::get<parser::IndexStmt>(parsed.value());
    auto build = exec::IndexBuild::ForCreate(boot_->catalog, store_, stmt, catalog::kNamespacePublic,
                                             &build_tx.view(), build_tx.id(), &*txns_, /*progress=*/nullptr,
                                             access->oid, /*online=*/true);
    ASSERT_TRUE(build.ok()) << build.status().message();
    bool owed = false;
    ASSERT_TRUE(build.value()->Announce(nullptr, &owed).ok());

    // After the announce: the writer's row is the copy's head in flight.
    Ok("UPDATE t SET v = 20 WHERE id = 1", "UPDATED 1", &writer);

    auto root = exec::SlotRoot(store_, access->anchor_page_id, build.value()->index_oid());
    ASSERT_TRUE(root.ok()) << root.status().message();
    // The rollback, then the floor's pass (`InstanceVisibility::Reclaim`),
    // which a commit's publication runs once the commit window has grown
    // to its threshold: called here in place of the commits a busy instance
    // publishes meanwhile. It raises the floor past the rolled-back writer
    // and stops at the build, which is in flight.
    std::string rolled_back;
    store_.OnFetch(root.value(), 1, [&] {
        rolled_back = Other("ROLLBACK", &writer);
        txns_->visibility().Reclaim();
    });
    while (!build.value()->walked()) {
        const Status stepped = build.value()->Step(16);
        ASSERT_TRUE(stepped.ok()) << stepped.message();
    }
    ASSERT_TRUE(store_.fired()) << "the seam never ran; the cell tested nothing";
    ASSERT_EQ(rolled_back.rfind("ROLLBACK", 0), 0u) << rolled_back;
    ASSERT_TRUE(txns_->ResolvedForEveryReader(writer_id))
        << "the floor has not passed the writer; the cell does not reach CI-R7";

    auto finished = build.value()->Finish(Status::OK(), nullptr, nullptr);
    ASSERT_TRUE(finished.ok()) << finished.status().message();
    ASSERT_TRUE(txns_->Commit(build_tx, wal::DurabilityClass::kRelaxed).ok());
    build.value().reset();

    // The arm is the index: shown on the untouched row, since `ANALYZE`
    // prints `index_scanned=` only for a probe that scanned an entry.
    const std::string probe = Run("ANALYZE SELECT id FROM t WHERE v = 30");
    ASSERT_NE(probe.find("index_scanned="), std::string::npos) << "not an index probe: " << probe;
    EXPECT_EQ(Run("SELECT id FROM t WHERE v = 10"), "id\\n1")
        << "the row's restored version has no entry (CI-R7)";
    EXPECT_EQ(Run("SELECT id FROM t WHERE v = 20"), "id") << "the rolled-back value answered";
    EXPECT_EQ(Run("SELECT id FROM t WHERE v = 30"), "id\\n2");
}

// **KG-404, the autocommit half of the retire's horizon premise**
// (`heap-and-tuple.md` §4.1e; `heap_release.cpp`, `HeapSlotRelease::Collect`):
// the release retires a hidden-Keystone heap's tombstone once its deleter is
// resolved for every reader, so a view that can still see the row must be
// registered with the horizon. An autocommit `SELECT`'s view is, through its
// lease (`txn::AutocommitSnapshot`, `RegisterReader`). Here the walk is
// between two data pages when another session deletes rows on the pages
// still ahead of it, commits, and runs the release: the walk still counts
// them. **Mutation**: `AutocommitSnapshot` with no `RegisterReader` - the view
// leaves no mark on the horizon, the release retires the tombstones under
// the walk, and the count drops, with no error.
TEST_F(FuPremiseTest, AnAutocommitWalkParkedBetweenPagesKeepsTheTombstonesAheadOfItFromTheRelease) {
    Ok("CREATE TABLE h (a int64, b int64) HEAP", "CREATED");
    constexpr int kRows = 600;
    constexpr int kDeletedFrom = 500;
    for (int i = 0; i < kRows; ++i) {
        Ok("INSERT INTO h VALUES (" + std::to_string(i) + ", " + std::to_string(i) + ")",
           "INSERTED");
    }
    const auto access = Access("h");
    ASSERT_TRUE(access->heap());
    // The walk's first page holds no row the `DELETE` names, so the seam on
    // the second page's fetch is ahead of every tombstone.
    PageId second = kInvalidPageId;
    {
        auto first = store_.GetForRead(access->desc_page_id);
        ASSERT_TRUE(first.ok()) << first.status().message();
        heap::PageView page(first.value().bytes());
        ASSERT_LT(page.slot_count(), kDeletedFrom);
        second = page.next_page_id();
    }
    ASSERT_NE(second, kInvalidPageId) << "the heap fits one page; the cell needs two";

    std::string deleted;
    store_.OnFetch(second, 1, [&] {
        deleted = Other("DELETE FROM h WHERE a >= " + std::to_string(kDeletedFrom));
        for (int i = 0; i < 50; ++i) {
            auto owed = other_->StepHeapRelease(16);
            ASSERT_TRUE(owed.ok()) << owed.status().message();
        }
    });
    const std::string counted = Run("SELECT COUNT(*) FROM h");
    ASSERT_TRUE(store_.fired()) << "the seam never ran; the cell tested nothing";
    ASSERT_EQ(deleted, "DELETED " + std::to_string(kRows - kDeletedFrom));
    EXPECT_EQ(testing_view::ReadViewText(counted).rows, (Table{{std::to_string(kRows)}}))
        << "the release retired rows the walk's view still sees (KG-404)";
    EXPECT_EQ(testing_view::ReadViewText(Run("SELECT COUNT(*) FROM h")).rows,
              (Table{{std::to_string(kDeletedFrom)}}));
}


// **KG-404, the `READ ONLY` halves** (goal run G1796779690596): a
// `BEGIN READ ONLY` transaction holds no id and one session-held lease
// (`RegisterReader`), re-pointed at each `READ COMMITTED` statement's view
// (`RefreshReader`). The release must not retire a tombstone that view can
// still see. **Mutation**: the lease not registered - the release retires
// the 100 tombstones and the reader counts 500.
class FuReadOnlyLeaseTest : public FuPremiseTest {
protected:
    static constexpr int kRows = 600;
    static constexpr int kDeletedFrom = 500;

    void Fill() {
        Ok("CREATE TABLE h (a int64, b int64) HEAP", "CREATED");
        for (int i = 0; i < kRows; ++i) {
            Ok("INSERT INTO h VALUES (" + std::to_string(i) + ", " + std::to_string(i) + ")",
               "INSERTED");
        }
    }
    void DeleteAndRelease() {
        ASSERT_EQ(Other("DELETE FROM h WHERE a >= " + std::to_string(kDeletedFrom)),
                  "DELETED " + std::to_string(kRows - kDeletedFrom));
        for (int i = 0; i < 50; ++i) {
            auto owed = other_->StepHeapRelease(16);
            ASSERT_TRUE(owed.ok()) << owed.status().message();
        }
    }
    Table Count(Session* s = nullptr) {
        return testing_view::ReadViewText(Run("SELECT COUNT(*) FROM h", s)).rows;
    }
};

TEST_F(FuReadOnlyLeaseTest, ARepeatableReadReadOnlyTransactionKeepsTheTombstonesItSeesFromTheRelease) {
    Fill();
    Session reader;
    Ok("BEGIN READ ONLY ISOLATION LEVEL REPEATABLE READ", "BEGIN", &reader);
    ASSERT_EQ(Count(&reader), (Table{{std::to_string(kRows)}}));  // the view is minted
    DeleteAndRelease();
    EXPECT_EQ(Count(&reader), (Table{{std::to_string(kRows)}}))
        << "the release retired rows a READ ONLY view still sees (KG-404)";
    Ok("COMMIT", "COMMIT", &reader);
    EXPECT_EQ(Count(), (Table{{std::to_string(kDeletedFrom)}}));
}

// A `READ COMMITTED` statement's view, re-pointed at its head, held across
// a park between two pages while the delete commits and the release runs.
TEST_F(FuReadOnlyLeaseTest, AReadCommittedReadOnlyStatementParkedBetweenPagesKeepsTheTombstonesAheadOfIt) {
    Fill();
    const auto access = Access("h");
    PageId second = kInvalidPageId;
    {
        auto first = store_.GetForRead(access->desc_page_id);
        ASSERT_TRUE(first.ok()) << first.status().message();
        heap::PageView page(first.value().bytes());
        ASSERT_LT(page.slot_count(), kDeletedFrom);
        second = page.next_page_id();
    }
    ASSERT_NE(second, kInvalidPageId) << "the heap fits one page; the cell needs two";
    Session reader;
    Ok("BEGIN READ ONLY ISOLATION LEVEL READ COMMITTED", "BEGIN", &reader);
    ASSERT_EQ(Count(&reader), (Table{{std::to_string(kRows)}}));  // a first statement
    store_.OnFetch(second, 1, [&] { DeleteAndRelease(); });
    const Table counted = Count(&reader);  // the second statement re-points the lease
    ASSERT_TRUE(store_.fired()) << "the seam never ran; the cell tested nothing";
    EXPECT_EQ(counted, (Table{{std::to_string(kRows)}}))
        << "the release retired rows a re-pointed READ ONLY view still sees (KG-404)";
    EXPECT_EQ(Count(&reader), (Table{{std::to_string(kDeletedFrom)}}));
    Ok("COMMIT", "COMMIT", &reader);
}
}  // namespace
}  // namespace kds::server
