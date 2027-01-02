#include <algorithm>
#include <array>
#include <atomic>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "kds/bootstrap/bootstrap.hpp"
#include "kds/catalog/schema.hpp"
#include "kds/catalog/well_known.hpp"
#include "kds/exec/catalog_spills.hpp"
#include "kds/exec/heap_store.hpp"
#include "kds/server/command_dispatcher.hpp"
#include "kds/server/session.hpp"
#include "kds/server/statement_epoch.hpp"
#include "kds/stats/cabin_store.hpp"
#include "kds/storage/btree/btree.hpp"
#include "kds/storage/heap/heap_page.hpp"
#include "kds/storage/in_memory_page_store.hpp"
#include "kds/storage/tagged_cell.hpp"
#include "kds/storage/varheap.hpp"
#include "kds/txn/lock_table.hpp"
#include "kds/txn/manager.hpp"
#include "kds/wire/row_codec.hpp"
#include "sim/instance.hpp"

// BW (`instructions/v3.3.0/workorder-bw-instant-add-drop-column.md`):
// `ALTER TABLE ... DROP COLUMN` flags the column's catalog row and touches no
// tuple (BW-R6). The column leaves every SQL surface, every other column
// reads what it read, the dependants that name it refuse the drop (BW-R8),
// and the drop is the statement's transaction's (BW-R7).

namespace kds::server {
namespace {

bool IsErr(const std::string& reply) { return reply.rfind("ERR", 0) == 0; }

// One stored row, read off its leaf: its header, and whether every dropped
// cell is clean - zero, with the null bit set where the column has one - and
// the spills its cells name.
struct StoredRow {
    std::uint64_t trx_id = 0;
    bool deleted = false;
    bool clean = false;
    std::vector<exec::SpillRef> spills;
};
StoredRow ReadStoredRow(storage::PageStore& store, const catalog::TableAccess& t,
                        std::uint64_t key) {
    StoredRow row;
    auto at = btree::BtreeLookup(store, t.desc_page_id, key);
    EXPECT_TRUE(at.ok()) << key << ": " << at.status().message();
    if (!at.ok()) return row;
    heap::PageView leaf(at.value().leaf.bytes());
    auto tuple = leaf.ReadTuple(at.value().slot);
    EXPECT_TRUE(tuple.ok()) << tuple.status().message();
    if (!tuple.ok()) return row;
    row.trx_id = tuple.value().trx_id;
    row.deleted = tuple.value().deleted;
    const std::span<const std::byte> payload = tuple.value().payload;
    EXPECT_TRUE(exec::RowSpills(t, payload, row.spills).ok());
    row.clean = true;
    for (std::size_t i = 1; i < t.schema.columns.size(); ++i) {
        if (!t.schema.columns[i].dropped()) continue;
        if (t.layout.null_bits[i] != catalog::kNoNullBit &&
            !catalog::NullBitIsSet(payload, t.layout, i)) {
            row.clean = false;
        }
        for (std::uint32_t b = t.layout.offsets[i]; b < t.layout.cell_ends[i]; ++b) {
            if (payload[b] != std::byte{0}) row.clean = false;
        }
    }
    return row;
}

// Whether a var-heap value is still there to read.
bool SpillLive(storage::PageStore& store, const exec::SpillRef& spill) {
    storage::PageRef pin;
    return varheap::Fetch(store, varheap::VarHeapPtr{spill.page_id, spill.slot}, pin).ok();
}

class AlterColumnTest : public ::testing::Test {
protected:
    void SetUp() override {
        auto boot = bootstrap::BootstrapDatabase(store_, 1000);
        ASSERT_TRUE(boot.ok());
        boot_.emplace(std::move(boot.value()));
        cabins_.emplace();
        ids_.emplace(boot_->superblock);
        undo_.emplace(store_, /*wal=*/nullptr);
        // The lock family, so the relation `X` is a fence in this rig (BW-R7).
        auto table = txn::LockTable::Create(/*core_count=*/1, /*max_locks_per_txn=*/1024);
        ASSERT_TRUE(table.ok()) << table.status().message();
        locks_ = std::move(table.value());
        mgr_.emplace(*ids_, *undo_, store_, /*wal=*/nullptr, /*visibility=*/nullptr, /*core=*/0,
                     locks_.get());
        dispatcher_.emplace(boot_->superblock, boot_->catalog, store_, /*log=*/nullptr,
                            /*clock=*/nullptr, /*wal=*/nullptr, wal::DurabilityClass::kGroup,
                            exec::Budget(), /*recorder=*/nullptr, /*replay_enabled=*/false,
                            /*access_statistics=*/true, &*cabins_, &*mgr_);
        dispatcher_->set_locks(locks_.get());
    }

    std::string Run(const std::string& sql) { return dispatcher_->Dispatch(sql).response; }
    std::string Run(Session& s, const std::string& sql) {
        return dispatcher_->Dispatch(sql, &s).response;
    }
    void Ok(const std::string& sql) {
        const std::string out = Run(sql);
        EXPECT_FALSE(IsErr(out)) << sql << " -> " << out;
    }
    void Refused(const std::string& sql, const std::string& needle) {
        const std::string out = Run(sql);
        EXPECT_TRUE(IsErr(out)) << sql << " -> " << out;
        EXPECT_NE(out.find(needle), std::string::npos) << sql << " -> " << out;
    }
    const catalog::TableAccess* Access(const std::string& table) {
        const auto oid = boot_->catalog.FindTableOidByName(::kds::catalog::kNamespacePublic, table);
        EXPECT_TRUE(oid.ok()) << oid.status().message();
        if (!oid.ok()) return nullptr;
        auto access = boot_->catalog.InitTableAccess(oid.value());
        EXPECT_TRUE(access.ok()) << access.status().message();
        return access.ok() ? access.value() : nullptr;
    }
    // One KWP load chunk of one row, through the load's own seam: the shape
    // it described at LOAD BEGIN, re-resolved by name.
    std::string LoadChunk(const parser::DescribedShape& described,
                          std::vector<parser::AstValue> row) {
        parser::InsertStmt stmt;
        stmt.table_name = "t";
        stmt.described = described;
        stmt.rows.push_back(std::move(row));
        Session session;
        return dispatcher_->ExecuteInsert(stmt, session).response;
    }
    bool DroppedCellsCleanAt(const catalog::TableAccess& t, std::uint64_t key) {
        return ReadStoredRow(store_, t, key).clean;
    }
    // `t (id, s varchar NULL, n int32)`, rows 1..3 each with a spilled `s`,
    // and `s` dropped: three dirty rows for a clean pass.
    const catalog::TableAccess* ThreeDirtyRows() {
        Ok("CREATE TABLE t (id int64, s varchar NULL, n int32)");
        for (int i = 1; i <= 3; ++i) {
            Ok("INSERT INTO t VALUES (" + std::to_string(i) + ", '" + std::string(100, 'x') +
               "', " + std::to_string(i) + ")");
        }
        Ok("ALTER TABLE t DROP COLUMN s");
        return Access("t");
    }

    storage::InMemoryPageStore store_{kFirstUserPageId};
    std::optional<bootstrap::BootstrapResult> boot_;
    std::optional<stats::CabinStore> cabins_;
    std::optional<txn::TrxIdSequence> ids_;
    std::optional<txn::UndoLog> undo_;
    std::unique_ptr<txn::LockTable> locks_;
    std::optional<txn::TransactionManager> mgr_;
    std::optional<CommandDispatcher> dispatcher_;
};

// ---- Gone from every surface; nothing else moves --------------------------

TEST_F(AlterColumnTest, ADroppedColumnLeavesEverySurfaceAndTheOthersReadAsBefore) {
    Ok("CREATE TABLE t (id int64, a int32, b varchar)");
    Ok("INSERT INTO t VALUES (10, 'one')");
    Ok("INSERT INTO t VALUES (20, 'two')");

    EXPECT_EQ(Run("ALTER TABLE t DROP COLUMN a"), "DROPPED COLUMN t.a");

    EXPECT_EQ(Run("SELECT * FROM t"), "id,b\\n1,one\\n2,two");
    EXPECT_EQ(Run("SELECT b FROM t WHERE b = 'two'"), "b\\ntwo");
    EXPECT_TRUE(IsErr(Run("SELECT a FROM t")));
    EXPECT_TRUE(IsErr(Run("SELECT * FROM t WHERE a = 10")));
    EXPECT_TRUE(IsErr(Run("UPDATE t SET a = 1")));
    const std::string described = Run("DESCRIBE t");
    EXPECT_EQ(described.find("|a|"), std::string::npos) << described;
    EXPECT_EQ(described.find(",a,"), std::string::npos) << described;
    EXPECT_EQ(Run("SELECT name FROM sys.columns WHERE rel_name = 't'"), "name\\nid\\nb");

    // Positional VALUES count live columns: the body, or the key and the body.
    Ok("INSERT INTO t VALUES (NULL, 'three')");
    Ok("INSERT INTO t VALUES (9, 'nine')");
    Refused("INSERT INTO t VALUES (1, 'x', 'y')", "expected 2 value(s)");
    Ok("UPDATE t SET b = 'TWO' WHERE id = 2");
    EXPECT_EQ(Run("SELECT * FROM t"), "id,b\\n1,one\\n2,TWO\\n3,three\\n9,nine");
}

// BW-Q9 [quiet-wrong]: after an ADD, a row written for the old columns -
// key named - has the length the short, key-issued form had; after a DROP,
// a key-issued row has the full form's. Either would put every value one
// column over with no error, so a changed relation takes every live column,
// the key NULL to have it issued.
TEST_F(AlterColumnTest, AChangedColumnSetRefusesTheShortFormThatWouldShiftValues) {
    Ok("CREATE TABLE t (id int64, v int64) SPARE 2");
    Ok("INSERT INTO t VALUES (8)");      // short form, key issued: allowed before the change
    Ok("INSERT INTO t VALUES (NULL, 9)");  // a NULL key asks for one too
    Ok("ALTER TABLE t ADD COLUMN a int64 NULL");
    Refused("INSERT INTO t VALUES (9, 8)", "changed by ALTER TABLE");
    Ok("INSERT INTO t VALUES (NULL, 7, 6)");
    Ok("INSERT INTO t VALUES (20, 5, 4)");
    EXPECT_EQ(Run("SELECT * FROM t"), "id,v,a\\n1,8,NULL\\n2,9,NULL\\n3,7,6\\n20,5,4");

    Ok("CREATE TABLE u (id int64, a int64, b int64)");
    Ok("ALTER TABLE u DROP COLUMN a");
    Refused("INSERT INTO u VALUES (5)", "changed by ALTER TABLE");
    Ok("INSERT INTO u VALUES (NULL, 5)");
    EXPECT_EQ(Run("SELECT * FROM u"), "id,b\\n1,5");
}

// BW-Q10 [quiet-wrong]: a KWP load's rows are positional against the shape
// it described at LOAD BEGIN. A drop and an add of equal net width before a
// chunk would put a dropped column's value in the added one, so the chunk -
// which re-resolves by name - is refused unless the relation is the one, in
// the shape, it described. Driven through the load's own seam.
TEST_F(AlterColumnTest, ALoadChunkAgainstAChangedShapeIsRefused) {
    Ok("CREATE TABLE t (id int64, a int64, b int64) SPARE 1");
    const auto oid = boot_->catalog.FindTableOidByName(::kds::catalog::kNamespacePublic, "t");
    ASSERT_TRUE(oid.ok());
    auto access = boot_->catalog.InitTableAccess(oid.value());
    ASSERT_TRUE(access.ok());
    const parser::DescribedShape described{oid.value(),
                                           catalog::ColumnSetDigest(access.value()->schema)};

    const auto chunk = [&](std::int64_t a, std::int64_t b) {
        std::vector<parser::AstValue> row(3);  // a NULL key: issue one
        row[1].type = parser::ValueType::kInt;
        row[1].int_val = a;
        row[2].type = parser::ValueType::kInt;
        row[2].int_val = b;
        return LoadChunk(described, std::move(row));
    };
    EXPECT_FALSE(IsErr(chunk(1, 2)));

    Ok("ALTER TABLE t DROP COLUMN a");
    Ok("ALTER TABLE t ADD COLUMN c int64 NULL");  // three live columns again
    const std::string refused = chunk(3, 4);
    EXPECT_TRUE(IsErr(refused)) << refused;
    EXPECT_NE(refused.find("begin a new load"), std::string::npos) << refused;
    EXPECT_EQ(Run("SELECT * FROM t"), "id,b,c\\n1,2,NULL");
}

// A dropped NOT NULL varchar's cell is zero - the `kNull` tag - in every row
// written after the drop; a decode that read it would refuse the row.
TEST_F(AlterColumnTest, ADroppedNotNullVarcharIsNeverDecoded) {
    Ok("CREATE TABLE t (id int64, s varchar, n int32)");
    Ok("INSERT INTO t VALUES ('before', 1)");
    Ok("ALTER TABLE t DROP s");
    Ok("INSERT INTO t VALUES (NULL, 2)");
    EXPECT_EQ(Run("SELECT * FROM t"), "id,n\\n1,1\\n2,2");
    EXPECT_EQ(Run("SELECT COUNT(*) FROM t WHERE n > 0"), "count(*)\\n2");
}

// CD-S1: every row written after a drop is born clean - each dropped cell
// zero and, where the column has a null bit, the bit set - on every path that
// places a row (a prepared statement binds by text, so it is the literal
// path). An UPDATE copies the before-image, so it carries the bit; a row from
// before the drop keeps the bit clear until a clean pass, and reads alike.
TEST_F(AlterColumnTest, ARowWrittenAfterADropIsBornClean) {
    Ok("CREATE TABLE t (id int64, a int32 NULL, s varchar NULL, k int64, n int32) SPARE 1");
    Ok("ALTER TABLE t ADD COLUMN x varchar(16) NULL");
    Ok("INSERT INTO t VALUES (1, 9, 'before-the-drop-and-long-enough-to-spill', 8, 1, 'xx')");
    Ok("ALTER TABLE t DROP COLUMN a");
    Ok("ALTER TABLE t DROP COLUMN s");
    Ok("ALTER TABLE t DROP COLUMN k");  // NOT NULL: no bit, a zero cell
    Ok("ALTER TABLE t DROP COLUMN x");
    const catalog::TableAccess* t = Access("t");
    ASSERT_NE(t, nullptr);

    Ok("INSERT INTO t VALUES (NULL, 2)");
    Ok("INSERT INTO t VALUES (NULL, 3), (NULL, 4)");
    Ok("INSERT INTO t (n) VALUES (5)");
    Ok("INSERT INTO t VALUES (6, 6) ON CONFLICT DO NOTHING");
    Ok("INSERT INTO t SELECT id + 10, n FROM t WHERE n = 2");
    std::vector<parser::AstValue> row(2);  // the KWP load's chunk, its key named
    row[0].type = parser::ValueType::kInt;
    row[0].int_val = 7;
    row[1].type = parser::ValueType::kInt;
    row[1].int_val = 7;
    EXPECT_FALSE(IsErr(LoadChunk(
        parser::DescribedShape{t->oid, catalog::ColumnSetDigest(t->schema)}, std::move(row))));
    Ok("UPDATE t SET n = n + 100 WHERE id = 2");

    EXPECT_FALSE(DroppedCellsCleanAt(*Access("t"), 1));  // written before the drop; its bytes stay
    for (const std::uint64_t key : {2, 3, 4, 5, 6, 7, 12}) {
        EXPECT_TRUE(DroppedCellsCleanAt(*Access("t"), key)) << key;
    }
    EXPECT_EQ(Run("SELECT * FROM t"),
              "id,n\\n1,1\\n2,102\\n3,3\\n4,4\\n5,5\\n6,6\\n7,7\\n12,2");
}

TEST_F(AlterColumnTest, ADroppedNameIsFreeAndUnreachable) {
    Ok("CREATE TABLE t (id int64, a int32, b int32)");
    Ok("ALTER TABLE t DROP COLUMN a");
    Refused("ALTER TABLE t DROP COLUMN a", "no column named 'a'");
    Refused("CREATE INDEX ix ON t (a)", "no column 'a'");
    Refused("CREATE CABIN ON t(a)", "'a'");
    EXPECT_EQ(Run("ALTER TABLE t RENAME COLUMN b TO a"), "RENAMED COLUMN t.b TO a");
    Ok("INSERT INTO t VALUES (NULL, 5)");
    EXPECT_EQ(Run("SELECT a FROM t"), "a\\n5");
}

TEST_F(AlterColumnTest, ThePkAnAbsentColumnAndASystemRelationAreRefused) {
    Ok("CREATE TABLE t (id int64, a int32)");
    Refused("ALTER TABLE t DROP COLUMN id", "tuple key");
    Refused("ALTER TABLE t DROP COLUMN zz", "byte 26");
    Refused("ALTER TABLE sys.tables DROP COLUMN name", "catalog relation");
}

// ---- BW-R8: what names the column refuses the drop -------------------------

TEST_F(AlterColumnTest, EveryDependantRefusesTheDropNamingItself) {
    Ok("CREATE TABLE p (id int64, v int64) BTREE");
    Ok("CREATE TABLE t (id int64, k int64, c int64, pid int64 REFERENCES p, st varchar, "
       "cab int64, free int64) BTREE");
    Ok("CREATE INDEX ix_k ON t (k) COVERING (c)");
    Ok("CREATE TRANSITION flow ON t(st) ON INSERT ('new') ON UPDATE ('new' => 'done')");
    Ok("CREATE CABIN ON t(cab)");

    Refused("ALTER TABLE t DROP COLUMN k", "index 'ix_k'");
    Refused("ALTER TABLE t DROP COLUMN c", "index 'ix_k'");
    Refused("ALTER TABLE t DROP COLUMN pid", "references 'p'");
    Refused("ALTER TABLE t DROP COLUMN st", "transition 'flow'");
    Refused("ALTER TABLE t DROP COLUMN cab", "Cabin");
    EXPECT_EQ(Run("ALTER TABLE t DROP COLUMN free"), "DROPPED COLUMN t.free");

    Ok("CREATE TABLE q (id int64, v int64, w int64)");
    Ok("CREATE ASSERTION cap ON q GROUP BY (v) CHECK COUNT(*) <= 5");
    Refused("ALTER TABLE q DROP COLUMN w", "assertion 'cap'");

    // A key held by an index, which no statement can drop: named as the key.
    Ok("CREATE TABLE k (a varchar, b int64, PRIMARY KEY (a, b)) HEAP SPARE 1");
    Refused("ALTER TABLE k DROP COLUMN b", "primary key, which is declared at CREATE TABLE");
    Refused("ALTER TABLE k ALTER COLUMN b TYPE int32",
            "primary key, which is declared at CREATE TABLE");
}

// ---- BW-R7: the statement's transaction's ---------------------------------

TEST_F(AlterColumnTest, ARolledBackDropRestoresTheColumnWithItsValues) {
    Ok("CREATE TABLE t (id int64, a int32, b varchar)");
    Ok("INSERT INTO t VALUES (10, 'one')");

    Session session;
    ASSERT_FALSE(IsErr(Run(session, "BEGIN")));
    EXPECT_EQ(Run(session, "ALTER TABLE t DROP COLUMN a"), "DROPPED COLUMN t.a");
    EXPECT_EQ(Run(session, "SELECT * FROM t"), "id,b\\n1,one");
    ASSERT_FALSE(IsErr(Run(session, "INSERT INTO t VALUES (NULL, 'two')")));
    ASSERT_FALSE(IsErr(Run(session, "ROLLBACK")));

    EXPECT_EQ(Run("SELECT * FROM t"), "id,a,b\\n1,10,one");
    Ok("INSERT INTO t VALUES (30, 'three')");
    EXPECT_EQ(Run("SELECT a FROM t WHERE b = 'three'"), "a\\n30");
}

// `RENAME COLUMN` is transactionless, so a name an undecided drop frees is
// not free yet: taken, it would outlive the rollback as a second live `a`.
TEST_F(AlterColumnTest, AnUndecidedDropKeepsItsNameFromARename) {
    Ok("CREATE TABLE t (id int64, a int32, b int32)");
    Ok("INSERT INTO t VALUES (10, 20)");

    Session session;
    ASSERT_FALSE(IsErr(Run(session, "BEGIN")));
    EXPECT_EQ(Run(session, "ALTER TABLE t DROP COLUMN a"), "DROPPED COLUMN t.a");
    const std::string renamed = Run(session, "ALTER TABLE t RENAME COLUMN b TO a");
    EXPECT_TRUE(IsErr(renamed)) << renamed;
    ASSERT_FALSE(IsErr(Run(session, "ROLLBACK")));

    EXPECT_EQ(Run("SELECT * FROM t"), "id,a,b\\n1,10,20");
    EXPECT_EQ(Run("SELECT name FROM sys.columns WHERE rel_name = 't'"), "name\\nid\\na\\nb");
}

// AUDIT_001 15-4: the other way round. The transaction rewrote the column's
// row, so its rollback puts the whole row back, name included: a rename in
// between would be undone after it was acknowledged, and a sibling that took
// the old name would leave two live columns of it.
TEST_F(AlterColumnTest, AColumnItsOwnTransactionRewroteIsNotRenamed) {
    Ok("CREATE TABLE t (id int64, x int32, d decimal(10, 2))");
    Ok("INSERT INTO t VALUES (5, 1.25)");

    Session session;
    ASSERT_FALSE(IsErr(Run(session, "BEGIN")));
    ASSERT_FALSE(IsErr(Run(session, "ALTER TABLE t ALTER COLUMN d TYPE decimal(12, 2)")));
    const std::string renamed = Run(session, "ALTER TABLE t RENAME COLUMN d TO e");
    EXPECT_TRUE(IsErr(renamed)) << renamed;
    EXPECT_NE(renamed.find("(byte 28)"), std::string::npos) << renamed;
    EXPECT_TRUE(IsErr(Run(session, "ALTER TABLE t RENAME COLUMN x TO d")));
    // A column the transaction did not write is renamed as ever.
    EXPECT_EQ(Run(session, "ALTER TABLE t RENAME COLUMN x TO y"), "RENAMED COLUMN t.x TO y");
    ASSERT_FALSE(IsErr(Run(session, "ROLLBACK")));
    EXPECT_EQ(Run("SELECT name FROM sys.columns WHERE rel_name = 't'"), "name\\nid\\ny\\nd");
    EXPECT_EQ(Run("SELECT d FROM t"), "d\\n1.25");

    // Committed, the rewrite no longer holds the name.
    ASSERT_FALSE(IsErr(Run(session, "BEGIN")));
    ASSERT_FALSE(IsErr(Run(session, "ALTER TABLE t ALTER COLUMN d TYPE decimal(12, 2)")));
    ASSERT_FALSE(IsErr(Run(session, "COMMIT")));
    EXPECT_EQ(Run("ALTER TABLE t RENAME COLUMN d TO e"), "RENAMED COLUMN t.d TO e");
}

// A column the transaction itself made goes whole at the rollback, its name
// with it, so its rename is admitted: a created table's, an added one, and
// one that took a dropped column's position.
TEST_F(AlterColumnTest, AColumnItsOwnTransactionMadeIsRenamed) {
    Ok("CREATE TABLE t (id int64, a int32) SPARE 1");
    Ok("ALTER TABLE t ADD COLUMN gone int32 NULL");
    Ok("ALTER TABLE t DROP COLUMN gone");
    Ok("PURGE DROPPED COLUMNS FROM t");

    Session session;
    ASSERT_FALSE(IsErr(Run(session, "BEGIN")));
    ASSERT_FALSE(IsErr(Run(session, "CREATE TABLE made (id int64, v int32)")));
    EXPECT_EQ(Run(session, "ALTER TABLE made RENAME COLUMN v TO w"),
              "RENAMED COLUMN made.v TO w");
    ASSERT_FALSE(IsErr(Run(session, "ALTER TABLE t ADD COLUMN b int32 NULL")));
    EXPECT_EQ(Run(session, "ALTER TABLE t RENAME COLUMN b TO c"), "RENAMED COLUMN t.b TO c");
    ASSERT_FALSE(IsErr(Run(session, "ROLLBACK")));
    EXPECT_EQ(Run("SELECT name FROM sys.columns WHERE rel_name = 't'"),
              "name\\nid\\na");
}

// The overwrite is in place, so another session resolves an open drop's
// schema; its `INSERT` meets the `X` before it counts values against that
// schema, rather than being refused on a column set that rolls back.
TEST_F(AlterColumnTest, AnOpenDropFencesAnotherWriterBeforeItCountsValues) {
    Ok("CREATE TABLE t (id int64, a int32, b varchar)");

    Session dropper;
    Session writer;
    ASSERT_FALSE(IsErr(Run(dropper, "BEGIN")));
    EXPECT_EQ(Run(dropper, "ALTER TABLE t DROP COLUMN a"), "DROPPED COLUMN t.a");
    // Three values: the arity of the schema the drop may yet roll back to.
    const std::string fenced = Run(writer, "INSERT INTO t VALUES (7, 10, 'one')");
    EXPECT_TRUE(IsErr(fenced)) << fenced;
    EXPECT_EQ(fenced.find("value(s)"), std::string::npos) << fenced;
    ASSERT_FALSE(IsErr(Run(dropper, "ROLLBACK")));

    EXPECT_FALSE(IsErr(Run(writer, "INSERT INTO t VALUES (7, 10, 'one')")));
    EXPECT_EQ(Run("SELECT * FROM t"), "id,a,b\\n7,10,one");
}

// ---- CD-S2: PURGE DROPPED COLUMNS cleans dropped cells in place ------------
//
// `instructions/v3.4.0/workorder-cd-dropped-column-cleaning.md` §2-§3. The
// waits on the asynchronous path are `lock_family_test.cpp`'s
// `CleanDroppedWaitTest`; here the synchronous path answers a wait with its
// refusal at once.

// Every dropped cell - a spilled varchar, a nullable int, a NOT NULL int with
// no bit, a slot varchar - of every row, a delete-marked one included, is
// zeroed with its bit set; the header's writer and delete mark stay; every
// spill a dropped cell named is released, once. A re-run writes nothing.
TEST_F(AlterColumnTest, ACleanZeroesEveryDroppedCellOnceAndReleasesItsSpills) {
    Ok("CREATE TABLE t (id int64, s varchar NULL, a int32 NULL, k int64, n int32) SPARE 1");
    Ok("ALTER TABLE t ADD COLUMN x varchar(16) NULL");
    const std::string spilled(100, 'x');
    for (int i = 1; i <= 3; ++i) {
        Ok("INSERT INTO t VALUES (" + std::to_string(i) + ", '" + spilled + "', 7, 8, " +
           std::to_string(i) + ", 'longer-than-thirteen')");
    }
    Ok("DELETE FROM t WHERE id = 3");
    for (const char* c : {"s", "a", "k", "x"}) Ok(std::string("ALTER TABLE t DROP COLUMN ") + c);
    const catalog::TableAccess* t = Access("t");
    ASSERT_NE(t, nullptr);

    std::vector<StoredRow> before;
    for (std::uint64_t key = 1; key <= 3; ++key) {
        before.push_back(ReadStoredRow(store_, *Access("t"), key));
        ASSERT_FALSE(before.back().clean) << key;
        ASSERT_EQ(before.back().spills.size(), 2u) << key;
    }
    EXPECT_EQ(Run("PURGE DROPPED COLUMNS FROM t"),
              "PURGED DROPPED COLUMNS t: 4 column(s) clean, 3 row(s) cleaned, 6 spill(s) "
              "released");
    for (std::uint64_t key = 1; key <= 3; ++key) {
        const StoredRow after = ReadStoredRow(store_, *Access("t"), key);
        EXPECT_TRUE(after.clean) << key;
        EXPECT_TRUE(after.spills.empty()) << key;
        EXPECT_EQ(after.trx_id, before[key - 1].trx_id) << key;
        EXPECT_EQ(after.deleted, key == 3) << key;
        for (const exec::SpillRef& spill : before[key - 1].spills) {
            EXPECT_FALSE(SpillLive(store_, spill)) << key;
        }
    }
    EXPECT_EQ(Run("PURGE DROPPED COLUMNS FROM t"),
              "PURGED DROPPED COLUMNS t: 4 column(s) clean, 0 row(s) cleaned, 0 spill(s) "
              "released");
    EXPECT_EQ(Run("SELECT * FROM t"), "id,n\\n1,1\\n2,2");
}

// A dropped varchar is read for its column's width, not to the row's end: a
// varchar(4096) before another column was refused "tagged cell ... outside
// the legal width range" and the clean never finished.
TEST_F(AlterColumnTest, ACleanReadsAWideDroppedVarcharForItsWidth) {
    Ok("CREATE TABLE t (id int64, s varchar(4096) NULL, n int64)");
    Ok("INSERT INTO t VALUES (1, '" + std::string(5000, 'x') + "', 1)");
    Ok("ALTER TABLE t DROP COLUMN s");
    const StoredRow before = ReadStoredRow(store_, *Access("t"), 1);
    ASSERT_EQ(before.spills.size(), 1u);
    EXPECT_EQ(Run("PURGE DROPPED COLUMNS FROM t"),
              "PURGED DROPPED COLUMNS t: 1 column(s) clean, 1 row(s) cleaned, 1 spill(s) "
              "released");
    EXPECT_FALSE(SpillLive(store_, before.spills.front()));
    EXPECT_EQ(Run("SELECT * FROM t"), "id,n\\n1,1");
}

// More rows than two batches (512 each): the walk resumes at the first dirty
// key past each batch and reaches every row.
TEST_F(AlterColumnTest, ACleanCrossesItsBatchesAndReachesEveryRow) {
    Ok("CREATE TABLE t (id int64, a int32 NULL, n int32)");
    constexpr int kRows = 1100;
    for (int base = 0; base < kRows; base += 100) {
        std::string values;
        for (int i = base + 1; i <= base + 100; ++i) {
            values += (values.empty() ? "(" : ", (") + std::to_string(i) + ", 7, 1)";
        }
        Ok("INSERT INTO t VALUES " + values);
    }
    Ok("ALTER TABLE t DROP COLUMN a");
    const catalog::TableAccess* t = Access("t");
    ASSERT_NE(t, nullptr);
    EXPECT_EQ(Run("PURGE DROPPED COLUMNS FROM t"),
              "PURGED DROPPED COLUMNS t: 1 column(s) clean, 1100 row(s) cleaned, 0 spill(s) "
              "released");
    for (std::uint64_t key = 1; key <= kRows; ++key) {
        ASSERT_TRUE(DroppedCellsCleanAt(*Access("t"), key)) << key;
    }
    EXPECT_EQ(Run("PURGE DROPPED COLUMNS FROM t"),
              "PURGED DROPPED COLUMNS t: 1 column(s) clean, 0 row(s) cleaned, 0 spill(s) "
              "released");
}

// ---- CD-S3: the flag, set only by a complete attempt ------------------------

// A refused attempt flags nothing; the attempt that finds every row clean
// flags every dropped column, slot or declared.
TEST_F(AlterColumnTest, OnlyACompleteAttemptFlagsEveryDroppedColumn) {
    Ok("CREATE TABLE t (id int64, d varchar NULL, n int32) SPARE 2");
    Ok("ALTER TABLE t ADD COLUMN x varchar(16) NULL");
    Ok("ALTER TABLE t ADD COLUMN y int64 NULL");
    Ok("INSERT INTO t VALUES (1, 'declared', 1, 'slot', 5)");
    Ok("ALTER TABLE t DROP COLUMN d");
    Ok("ALTER TABLE t DROP COLUMN x");
    EXPECT_EQ(Run("SELECT name, spare_free FROM sys.tables WHERE name = 't'"),
              "name,spare_free\\nt,0");
    const auto flags = [&] {
        const catalog::TableAccess* t = Access("t");
        std::string out;
        for (const catalog::SysColumnRow& c : t->schema.columns) out += c.slot_clean() ? '1' : '0';
        return out;
    };

    Session w;
    ASSERT_FALSE(IsErr(Run(w, "BEGIN")));
    ASSERT_FALSE(IsErr(Run(w, "UPDATE t SET n = 2 WHERE id = 1")));
    EXPECT_TRUE(IsErr(Run("PURGE DROPPED COLUMNS FROM t")));
    EXPECT_EQ(flags(), "00000");
    ASSERT_FALSE(IsErr(Run(w, "COMMIT")));

    EXPECT_EQ(Run("PURGE DROPPED COLUMNS FROM t"),
              "PURGED DROPPED COLUMNS t: 2 column(s) clean, 1 row(s) cleaned, 0 spill(s) "
              "released");
    EXPECT_EQ(flags(), "01010");
    // Visible nowhere else: the dropped columns stay dropped.
    EXPECT_EQ(Run("SELECT * FROM t"), "id,n,y\\n1,2,5");
    EXPECT_EQ(Run("PURGE DROPPED COLUMNS FROM t"),
              "PURGED DROPPED COLUMNS t: 2 column(s) clean, 0 row(s) cleaned, 0 spill(s) "
              "released");
    EXPECT_EQ(flags(), "01010");
}

// CD-OI-10 (a), `[quiet-wrong]` for a later reuse: a column Cabin lands on a
// position between DROP COLUMN's restrict and its write - a column CREATE
// CABIN takes no relation lock - from either origin. No statement can name
// the column to drop it; the clean sweeps both.
TEST_F(AlterColumnTest, ACabinLeftOnADroppedColumnIsSwept) {
    Ok("CREATE TABLE t (id int64, a int32 NULL, b int32 NULL, n int32)");
    Ok("INSERT INTO t VALUES (1, 2, 3, 4)");
    const catalog::TableAccess* t = Access("t");
    ASSERT_NE(t, nullptr);
    const catalog::Oid oid = t->oid;
    std::uint64_t cabins[2] = {0, 0};
    const auto land = [&](std::uint16_t pos, std::uint8_t origin, std::uint64_t* id) {
        dispatcher_->SetBeforeDropColumnWriteForTest([&, pos, origin, id] {
            auto created = boot_->catalog.CreateCabin(oid, pos, origin);
            ASSERT_TRUE(created.ok()) << created.status().message();
            *id = created.value();
        });
    };
    land(1, catalog::kCabinOriginUser, &cabins[0]);
    Ok("ALTER TABLE t DROP COLUMN a");
    land(2, catalog::kCabinOriginAuto, &cabins[1]);
    Ok("ALTER TABLE t DROP COLUMN b");
    dispatcher_->SetBeforeDropColumnWriteForTest(nullptr);
    ASSERT_TRUE(boot_->catalog.FindCabinOnColumn(oid, 1).value().has_value());
    ASSERT_TRUE(boot_->catalog.FindCabinOnColumn(oid, 2).value().has_value());

    EXPECT_EQ(Run("PURGE DROPPED COLUMNS FROM t"),
              "PURGED DROPPED COLUMNS t: 2 column(s) clean, 1 row(s) cleaned, 0 spill(s) "
              "released, cabin " +
                  std::to_string(cabins[0]) + " dropped, cabin " + std::to_string(cabins[1]) +
                  " dropped");
    EXPECT_FALSE(boot_->catalog.FindCabinOnColumn(oid, 1).value().has_value());
    EXPECT_FALSE(boot_->catalog.FindCabinOnColumn(oid, 2).value().has_value());
    EXPECT_EQ(Run("SELECT * FROM t WHERE n = 4"), "id,n\\n1,4");
}

// ---- CD-S4: an ADD takes a clean dropped slot ------------------------------

// `t (id, n) SPARE 1` whose one slot an added `x` took, two rows - `x`
// spilled in one, NULL in the other - and `x` dropped: the slot is held.
// With no vacant slot, ADD is refused until the clean frees the dropped one,
// and the refusal says so; then the new column takes the slot at the dropped
// column's position, reads NULL in every older row - through a snapshot
// opened before the ADD too - and is written and read like any other.
TEST_F(AlterColumnTest, AReusingAddReadsNullInEveryOlderRow) {
    Ok("CREATE TABLE t (id int64, n int32) SPARE 1");
    Ok("ALTER TABLE t ADD COLUMN x varchar(16) NULL");
    Ok("INSERT INTO t VALUES (1, 1, 'longer-than-thirteen-bytes')");
    Ok("INSERT INTO t VALUES (2, 2, NULL)");
    Ok("ALTER TABLE t DROP COLUMN x");
    EXPECT_EQ(Run("SELECT name, spare_free FROM sys.tables WHERE name = 't'"),
              "name,spare_free\\nt,0");
    Refused("ALTER TABLE t ADD COLUMN y int64 NULL",
            "1 slot(s) are held by dropped columns, and PURGE DROPPED COLUMNS frees them");

    Ok("PURGE DROPPED COLUMNS FROM t");
    EXPECT_EQ(Run("SELECT name, spare_free FROM sys.tables WHERE name = 't'"),
              "name,spare_free\\nt,1");
    Session reader;
    ASSERT_FALSE(IsErr(Run(reader, "BEGIN ISOLATION LEVEL REPEATABLE READ")));
    ASSERT_EQ(Run(reader, "SELECT * FROM t"), "id,n\\n1,1\\n2,2");
    EXPECT_EQ(Run("ALTER TABLE t ADD COLUMN y int64 NULL"), "ADDED COLUMN t.y");
    EXPECT_EQ(Run(reader, "SELECT * FROM t"), "id,n,y\\n1,1,NULL\\n2,2,NULL");
    ASSERT_FALSE(IsErr(Run(reader, "COMMIT")));

    const catalog::TableAccess* t = Access("t");
    ASSERT_NE(t, nullptr);
    ASSERT_EQ(t->schema.columns.size(), 3u);  // no position added
    EXPECT_EQ(catalog::NameView(t->schema.columns[2].name), "y");
    EXPECT_EQ(t->schema.columns[2].generation, 1u);
    EXPECT_TRUE(t->schema.columns[2].in_slot());
    EXPECT_FALSE(t->schema.columns[2].dropped());
    EXPECT_EQ(Run("SELECT * FROM t"), "id,n,y\\n1,1,NULL\\n2,2,NULL");
    EXPECT_EQ(Run("SELECT name, spare_free FROM sys.tables WHERE name = 't'"),
              "name,spare_free\\nt,0");

    Ok("INSERT INTO t VALUES (NULL, 3, 30)");
    Ok("UPDATE t SET y = 5 WHERE id = 1");
    EXPECT_EQ(Run("SELECT * FROM t"), "id,n,y\\n1,1,5\\n2,2,NULL\\n3,3,30");
    EXPECT_EQ(Run("SELECT id FROM t WHERE y IS NULL"), "id\\n2");
    Refused("INSERT INTO t VALUES (9)", "changed by ALTER TABLE");
}

// CD-OI-4 (a): the reuse rewrites the dropped row in place, its oid - its
// Keystone word - kept, so a rollback restores the dropped, clean row and
// the slot is free again; the next ADD moves the generation once.
TEST_F(AlterColumnTest, ARolledBackReusingAddRestoresTheDroppedCleanRow) {
    Ok("CREATE TABLE t (id int64, n int32) SPARE 1");
    Ok("ALTER TABLE t ADD COLUMN x int64 NULL");
    Ok("INSERT INTO t VALUES (1, 1, 7)");
    Ok("ALTER TABLE t DROP COLUMN x");
    Ok("PURGE DROPPED COLUMNS FROM t");
    const std::uint64_t dropped_oid = Access("t")->schema.columns[2].oid;

    Session s;
    ASSERT_FALSE(IsErr(Run(s, "BEGIN")));
    ASSERT_EQ(Run(s, "ALTER TABLE t ADD COLUMN y int64 NULL"), "ADDED COLUMN t.y");
    ASSERT_FALSE(IsErr(Run(s, "INSERT INTO t VALUES (NULL, 2, 20)")));
    ASSERT_FALSE(IsErr(Run(s, "ROLLBACK")));

    const catalog::SysColumnRow& back = Access("t")->schema.columns[2];
    EXPECT_EQ(back.oid, dropped_oid);
    EXPECT_TRUE(back.dropped());
    EXPECT_TRUE(back.slot_clean());
    EXPECT_EQ(back.generation, 0u);
    EXPECT_EQ(Run("SELECT * FROM t"), "id,n\\n1,1");

    EXPECT_EQ(Run("ALTER TABLE t ADD COLUMN z int64 NULL"), "ADDED COLUMN t.z");
    const catalog::SysColumnRow& z = Access("t")->schema.columns[2];
    EXPECT_EQ(z.oid, dropped_oid);
    EXPECT_EQ(z.generation, 1u);
    EXPECT_EQ(Run("SELECT * FROM t"), "id,n,z\\n1,1,NULL");
}

// A middle slot reused while the slot after it holds a live column: the new
// column takes the dropped one's offset and bit, the live column's bytes and
// bit never move, and a reader filling its schema inside the open ADD binds
// that same layout and reads NULL.
TEST_F(AlterColumnTest, AReusedMiddleSlotLeavesTheNextSlotsColumnWhereItWas) {
    Ok("CREATE TABLE t (id int64, n int32) SPARE 2");
    Ok("ALTER TABLE t ADD COLUMN a varchar(16) NULL");
    Ok("ALTER TABLE t ADD COLUMN b int64 NULL");
    Ok("INSERT INTO t VALUES (1, 1, 'a-value-that-spills-out', 11)");
    Ok("INSERT INTO t VALUES (2, 2, NULL, 22)");
    const catalog::TableAccess* before = Access("t");
    const std::uint32_t a_offset = before->layout.offsets[2];
    const std::uint16_t a_bit = before->layout.null_bits[2];
    const std::uint32_t b_offset = before->layout.offsets[3];
    const std::uint16_t b_bit = before->layout.null_bits[3];
    Ok("ALTER TABLE t DROP COLUMN a");
    Ok("PURGE DROPPED COLUMNS FROM t");

    Session s;
    ASSERT_FALSE(IsErr(Run(s, "BEGIN")));
    ASSERT_EQ(Run(s, "ALTER TABLE t ADD COLUMN c int64 NULL"), "ADDED COLUMN t.c");
    const catalog::TableAccess* open = Access("t");  // the unfiltered fill a reader makes
    EXPECT_EQ(catalog::NameView(open->schema.columns[2].name), "c");
    EXPECT_EQ(open->layout.offsets[2], a_offset);
    EXPECT_EQ(open->layout.null_bits[2], a_bit);
    EXPECT_EQ(open->layout.offsets[3], b_offset);
    EXPECT_EQ(open->layout.null_bits[3], b_bit);
    EXPECT_EQ(Run("SELECT * FROM t"), "id,n,c,b\\n1,1,NULL,11\\n2,2,NULL,22");
    ASSERT_FALSE(IsErr(Run(s, "COMMIT")));

    Ok("UPDATE t SET c = 5 WHERE id = 2");
    EXPECT_EQ(Run("SELECT * FROM t"), "id,n,c,b\\n1,1,NULL,11\\n2,2,5,22");
}

// CD-OI-5 (a), `[quiet-wrong]`: after a DROP, a clean and a reusing ADD of
// the same type the column counts are what the load described, so only the
// digest tells the slot's new column from the dropped one.
TEST_F(AlterColumnTest, ALoadDescribedBeforeADropIsRefusedAfterTheReuse) {
    Ok("CREATE TABLE t (id int64, n int64) SPARE 1");
    Ok("ALTER TABLE t ADD COLUMN x int64 NULL");
    const catalog::TableAccess* before = Access("t");
    ASSERT_NE(before, nullptr);
    const parser::DescribedShape described{before->oid,
                                           catalog::ColumnSetDigest(before->schema)};
    const std::size_t physical = before->schema.columns.size();
    const std::uint32_t live = before->layout.live_columns;
    const auto chunk = [&](std::int64_t n, std::int64_t x) {
        std::vector<parser::AstValue> row(3);
        row[1].type = parser::ValueType::kInt;
        row[1].int_val = n;
        row[2].type = parser::ValueType::kInt;
        row[2].int_val = x;
        return LoadChunk(described, std::move(row));
    };
    EXPECT_FALSE(IsErr(chunk(1, 10)));

    Ok("ALTER TABLE t DROP COLUMN x");
    Ok("PURGE DROPPED COLUMNS FROM t");
    Ok("ALTER TABLE t ADD COLUMN y int64 NULL");
    const catalog::TableAccess* after = Access("t");
    ASSERT_EQ(after->schema.columns.size(), physical);
    ASSERT_EQ(after->layout.live_columns, live);
    const std::string refused = chunk(2, 20);
    EXPECT_TRUE(IsErr(refused)) << refused;
    EXPECT_NE(refused.find("begin a new load"), std::string::npos) << refused;
    EXPECT_EQ(Run("SELECT * FROM t"), "id,n,y\\n1,1,NULL");
}

// CD-S0 P5: a column CREATE CABIN takes no relation lock, so one can name an
// open ADD's column and outlive its rollback, on a position no column holds.
// The next ADD there drops it rather than inherit it, and says so.
TEST_F(AlterColumnTest, ACabinLeftByARolledBackAddIsDroppedByTheNextAdd) {
    Ok("CREATE TABLE t (id int64, n int32) SPARE 1");
    const catalog::Oid oid = Access("t")->oid;
    Session s;
    ASSERT_FALSE(IsErr(Run(s, "BEGIN")));
    ASSERT_EQ(Run(s, "ALTER TABLE t ADD COLUMN x int64 NULL"), "ADDED COLUMN t.x");
    auto cabin = boot_->catalog.CreateCabin(oid, 2, catalog::kCabinOriginUser);
    ASSERT_TRUE(cabin.ok()) << cabin.status().message();
    ASSERT_FALSE(IsErr(Run(s, "ROLLBACK")));
    ASSERT_TRUE(boot_->catalog.FindCabinOnColumn(oid, 2).value().has_value());

    EXPECT_EQ(Run("ALTER TABLE t ADD COLUMN y int64 NULL"),
              "ADDED COLUMN t.y, cabin " + std::to_string(cabin.value()) + " dropped");
    EXPECT_FALSE(boot_->catalog.FindCabinOnColumn(oid, 2).value().has_value());
}

// Positions stay at most declared + spare: each cycle's ADD takes the slot
// the last one's DROP left, and a reused position's access shapes go.
TEST_F(AlterColumnTest, CyclesOfDropCleanAndAddAddNoPosition) {
    Ok("CREATE TABLE t (id int64, n int32) SPARE 1");
    const catalog::Oid oid = Access("t")->oid;
    for (int cycle = 0; cycle < 5; ++cycle) {
        const std::string c = "c" + std::to_string(cycle);
        Ok("ALTER TABLE t ADD COLUMN " + c + " varchar(16) NULL");
        Ok("INSERT INTO t (n, " + c + ") VALUES (" + std::to_string(cycle) +
           ", 'value-of-cycle-" + std::to_string(cycle) + "')");
        EXPECT_EQ(Run("SELECT n FROM t WHERE " + c + " = 'value-of-cycle-" +
                      std::to_string(cycle) + "'"),
                  "n\\n" + std::to_string(cycle))
            << cycle;
        auto shapes = dispatcher_->access_stats().Snapshot();
        EXPECT_TRUE(std::any_of(shapes.begin(), shapes.end(),
                                [&](const stats::AccessShape& r) {
                                    return r.rel_id == oid && (r.column_mask & (1u << 2)) != 0;
                                }))
            << cycle;
        Ok("ALTER TABLE t DROP COLUMN " + c);
        Ok("PURGE DROPPED COLUMNS FROM t");
        EXPECT_EQ(Access("t")->schema.columns.size(), 3u) << cycle;
        // The next ADD forgets the dropped column's shapes at its position.
        if (cycle + 1 < 5) continue;
        Ok("ALTER TABLE t ADD COLUMN last int64 NULL");
        shapes = dispatcher_->access_stats().Snapshot();
        EXPECT_FALSE(std::any_of(shapes.begin(), shapes.end(),
                                 [&](const stats::AccessShape& r) {
                                     return r.rel_id == oid && (r.column_mask & (1u << 2)) != 0;
                                 }));
    }
    EXPECT_EQ(Access("t")->schema.columns[2].generation, 5u);
    EXPECT_EQ(Run("SELECT COUNT(*) FROM t WHERE last IS NULL"), "count(*)\\n5");
}

TEST_F(AlterColumnTest, ACleanIsRefusedWithItsByte) {
    Ok("CREATE TABLE u (id int64, n int32)");
    Refused("PURGE DROPPED COLUMNS FROM u", "nothing to clean (byte 27)");
    Refused("PURGE DROPPED COLUMNS FROM nope", "byte 27");
    ASSERT_NE(ThreeDirtyRows(), nullptr);
    Refused("PURGE DROPPED COLUMNS FROM t WHERE id = 1", "a WHERE is not implemented (byte 29)");
    Refused("PURGE DROPPED FROM t", "expected 'COLUMNS', got 'FROM' at byte 14");
    Session s;
    ASSERT_FALSE(IsErr(Run(s, "BEGIN")));
    const std::string inside = Run(s, "PURGE DROPPED COLUMNS FROM t");
    EXPECT_TRUE(IsErr(inside)) << inside;
    EXPECT_EQ(StatusFromErrorReply(inside).code(), StatusCode::kNotImplemented) << inside;
    EXPECT_NE(inside.find("(byte 0)"), std::string::npos) << inside;
    ASSERT_FALSE(IsErr(Run(s, "ROLLBACK")));
    EXPECT_EQ(StatusFromErrorReply(Run("PURGE DROPPED COLUMNS FROM u")).code(),
              StatusCode::kNotImplemented);
}

// A heap's hidden key and a Transition's history are no obstacle: the clean
// retires no key (§1 item 1). An FK child is cleaned too.
TEST_F(AlterColumnTest, AHeapAGovernedRelationAndAnFkChildAreCleaned) {
    const std::string spilled(100, 'y');
    Ok("CREATE TABLE h (v int32, w varchar NULL) HEAP");
    Ok("INSERT INTO h VALUES (1, '" + spilled + "')");
    Ok("ALTER TABLE h DROP COLUMN w");
    EXPECT_EQ(Run("PURGE DROPPED COLUMNS FROM h"),
              "PURGED DROPPED COLUMNS h: 1 column(s) clean, 1 row(s) cleaned, 1 spill(s) "
              "released");

    Ok("CREATE TABLE g (id int64, st varchar, c varchar NULL)");
    Ok("CREATE TRANSITION flow ON g(st) ON INSERT ('new') ON UPDATE ('new' => 'done')");
    Ok("INSERT INTO g VALUES (1, 'new', '" + spilled + "')");
    Ok("ALTER TABLE g DROP COLUMN c");
    EXPECT_EQ(Run("PURGE DROPPED COLUMNS FROM g"),
              "PURGED DROPPED COLUMNS g: 1 column(s) clean, 1 row(s) cleaned, 1 spill(s) "
              "released");

    Ok("CREATE TABLE p (id int64, v int32)");
    Ok("INSERT INTO p VALUES (1, 1)");
    Ok("CREATE TABLE c (id int64, pid int64 REFERENCES p, z varchar NULL)");
    Ok("INSERT INTO c VALUES (1, 1, '" + spilled + "')");
    Ok("ALTER TABLE c DROP COLUMN z");
    EXPECT_EQ(Run("PURGE DROPPED COLUMNS FROM c"),
              "PURGED DROPPED COLUMNS c: 1 column(s) clean, 1 row(s) cleaned, 1 spill(s) "
              "released");
    EXPECT_EQ(Run("SELECT * FROM c"), "id,pid\\n1,1");
}

// The per-row gate, `[quiet-wrong]` (§3 point 1): an undecided writer copied
// the dirty row into its undo, and its rollback writes that image back, so
// its head is not cleaned until it decides. The rows around it are, and stay
// clean; a re-run after either decide finishes the relation.
TEST_F(AlterColumnTest, AnUndecidedWritersRowIsCleanedOnlyAfterItsDecide) {
    const catalog::TableAccess* t = ThreeDirtyRows();
    ASSERT_NE(t, nullptr);
    Session rolls_back;
    Session commits;
    ASSERT_FALSE(IsErr(Run(rolls_back, "BEGIN")));
    ASSERT_FALSE(IsErr(Run(rolls_back, "UPDATE t SET n = n + 10 WHERE id = 1")));
    ASSERT_FALSE(IsErr(Run(commits, "BEGIN")));
    ASSERT_FALSE(IsErr(Run(commits, "UPDATE t SET n = n + 10 WHERE id = 2")));
    const std::vector<exec::SpillRef> one = ReadStoredRow(store_, *Access("t"), 1).spills;
    const std::vector<exec::SpillRef> two = ReadStoredRow(store_, *Access("t"), 2).spills;
    ASSERT_EQ(one.size(), 1u);
    ASSERT_EQ(two.size(), 1u);

    const std::string refused = Run("PURGE DROPPED COLUMNS FROM t");
    EXPECT_EQ(StatusFromErrorReply(refused).code(), StatusCode::kTxnConflict) << refused;
    EXPECT_NE(refused.find("tuple key 1"), std::string::npos) << refused;
    EXPECT_NE(refused.find("has not decided"), std::string::npos) << refused;
    EXPECT_NE(refused.find("2 row(s) are blocked, 1 were cleaned"), std::string::npos) << refused;
    EXPECT_FALSE(DroppedCellsCleanAt(*Access("t"), 1));
    EXPECT_FALSE(DroppedCellsCleanAt(*Access("t"), 2));
    EXPECT_TRUE(DroppedCellsCleanAt(*Access("t"), 3));
    EXPECT_TRUE(SpillLive(store_, one.front()));
    EXPECT_TRUE(SpillLive(store_, two.front()));

    ASSERT_FALSE(IsErr(Run(rolls_back, "ROLLBACK")));
    ASSERT_FALSE(IsErr(Run(commits, "COMMIT")));
    EXPECT_FALSE(DroppedCellsCleanAt(*Access("t"), 1));  // the rollback wrote the dirty image back
    EXPECT_EQ(Run("PURGE DROPPED COLUMNS FROM t"),
              "PURGED DROPPED COLUMNS t: 1 column(s) clean, 2 row(s) cleaned, 2 spill(s) "
              "released");
    for (std::uint64_t key = 1; key <= 3; ++key) EXPECT_TRUE(DroppedCellsCleanAt(*Access("t"), key)) << key;
    EXPECT_FALSE(SpillLive(store_, one.front()));
    EXPECT_FALSE(SpillLive(store_, two.front()));
    EXPECT_EQ(Run("SELECT * FROM t"), "id,n\\n1,1\\n2,12\\n3,3");
}

// The same gate where the undecided writer deleted the dirty row and placed the
// key again over its tombstone (KEY-AA-001 IO-2): the new image is written after
// the drop and would be clean, while the undo under it holds the dirty one, which
// a rollback puts back and an older snapshot reads. Flagged clean over it, the
// column's slot was given to a new column, and the row's stale bytes read as that
// column's value.
TEST_F(AlterColumnTest, ARowPlacedOverADirtyTombstoneHoldsTheCleanUntilItsDecide) {
    Ok("CREATE TABLE t (id int64, n int32) SPARE 1 BTREE");
    Ok("ALTER TABLE t ADD COLUMN x int64 NULL");
    Ok("INSERT INTO t VALUES (1, 1, 7)");
    Ok("INSERT INTO t VALUES (2, 2, 8)");
    Ok("ALTER TABLE t DROP COLUMN x");
    Session w;
    ASSERT_FALSE(IsErr(Run(w, "BEGIN")));
    ASSERT_FALSE(IsErr(Run(w, "DELETE FROM t WHERE id = 1")));
    ASSERT_FALSE(IsErr(Run(w, "INSERT INTO t (id, n) VALUES (1, 11)")));
    std::string refused = Run("PURGE DROPPED COLUMNS FROM t");
    EXPECT_NE(refused.find("has not decided"), std::string::npos) << refused;
    ASSERT_FALSE(IsErr(Run(w, "ROLLBACK")));
    EXPECT_FALSE(DroppedCellsCleanAt(*Access("t"), 1));

    // Decided, with a snapshot older than the delete open.
    Session r;
    ASSERT_FALSE(IsErr(Run(r, "BEGIN ISOLATION LEVEL REPEATABLE READ")));
    ASSERT_EQ(Run(r, "SELECT n FROM t WHERE id = 1"), "n\\n1");
    ASSERT_FALSE(IsErr(Run(w, "BEGIN")));
    ASSERT_FALSE(IsErr(Run(w, "DELETE FROM t WHERE id = 1")));
    ASSERT_FALSE(IsErr(Run(w, "INSERT INTO t (id, n) VALUES (1, 12)")));
    ASSERT_FALSE(IsErr(Run(w, "COMMIT")));
    refused = Run("PURGE DROPPED COLUMNS FROM t");
    EXPECT_NE(refused.find("snapshot"), std::string::npos) << refused;
    ASSERT_FALSE(IsErr(Run(r, "COMMIT")));

    Ok("PURGE DROPPED COLUMNS FROM t");
    Ok("ALTER TABLE t ADD COLUMN y int64 NULL");
    EXPECT_EQ(Run("SELECT * FROM t"), "id,n,y\\n1,12,NULL\\n2,2,NULL");
}

// The rollback alone, read through the column that took the slot.
TEST_F(AlterColumnTest, ARolledBackRebindBringsNoDroppedValueIntoAReusedSlot) {
    Ok("CREATE TABLE t (id int64, n int32) SPARE 1 BTREE");
    Ok("ALTER TABLE t ADD COLUMN x int64 NULL");
    Ok("INSERT INTO t VALUES (1, 1, 7)");
    Ok("ALTER TABLE t DROP COLUMN x");
    Session w;
    ASSERT_FALSE(IsErr(Run(w, "BEGIN")));
    ASSERT_FALSE(IsErr(Run(w, "DELETE FROM t WHERE id = 1")));
    ASSERT_FALSE(IsErr(Run(w, "INSERT INTO t (id, n) VALUES (1, 11)")));
    const std::string purged = Run("PURGE DROPPED COLUMNS FROM t");
    ASSERT_FALSE(IsErr(Run(w, "ROLLBACK")));
    // A second run would clean the row whatever the first had flagged.
    if (IsErr(purged)) Ok("PURGE DROPPED COLUMNS FROM t");
    Ok("ALTER TABLE t ADD COLUMN y int64 NULL");
    EXPECT_EQ(Run("SELECT * FROM t"), "id,n,y\\n1,1,NULL");
}

// The reader arm of the gate: a repeatable-read snapshot older than a row's
// writer may walk that row's undo chain, so the row and its spill stay until
// the snapshot ends; the reader still reads its version.
TEST_F(AlterColumnTest, AnOlderSnapshotKeepsItsRowDirtyAndItsSpillLive) {
    const catalog::TableAccess* t = ThreeDirtyRows();
    ASSERT_NE(t, nullptr);
    Session r;
    ASSERT_FALSE(IsErr(Run(r, "BEGIN ISOLATION LEVEL REPEATABLE READ")));
    ASSERT_EQ(Run(r, "SELECT n FROM t WHERE id = 1"), "n\\n1");
    Ok("UPDATE t SET n = 21 WHERE id = 1");
    const std::vector<exec::SpillRef> held = ReadStoredRow(store_, *Access("t"), 1).spills;
    ASSERT_EQ(held.size(), 1u);

    const std::string refused = Run("PURGE DROPPED COLUMNS FROM t");
    EXPECT_EQ(StatusFromErrorReply(refused).code(), StatusCode::kTxnConflict) << refused;
    EXPECT_NE(refused.find("tuple key 1"), std::string::npos) << refused;
    EXPECT_NE(refused.find("snapshot"), std::string::npos) << refused;
    EXPECT_FALSE(DroppedCellsCleanAt(*Access("t"), 1));
    EXPECT_TRUE(SpillLive(store_, held.front()));
    EXPECT_TRUE(DroppedCellsCleanAt(*Access("t"), 2));
    EXPECT_EQ(Run(r, "SELECT n FROM t WHERE id = 1"), "n\\n1");

    ASSERT_FALSE(IsErr(Run(r, "COMMIT")));
    EXPECT_EQ(Run("PURGE DROPPED COLUMNS FROM t"),
              "PURGED DROPPED COLUMNS t: 1 column(s) clean, 1 row(s) cleaned, 1 spill(s) "
              "released");
    EXPECT_FALSE(SpillLive(store_, held.front()));
}

// The statement epoch, `[quiet-wrong]` (§3 point 3): a statement on another
// core that revalidated below the drop may still decode the dropped column as
// live, so nothing is cleaned until its slot moves on. Core 1's slot is
// driven by hand.
TEST_F(AlterColumnTest, AStatementOnAnOlderSchemaWordHoldsTheClean) {
    catalog::InstanceWords words;
    words.schema_word.store(1);
    StatementEpochs epochs(/*cores=*/2);
    boot_->catalog.SetInstanceWords(&words);
    dispatcher_->SetStatementEpochs(&epochs);
    struct Unwire {
        CommandDispatcher* dispatcher;
        catalog::Catalog* catalog;
        ~Unwire() {
            dispatcher->SetStatementEpochs(nullptr);
            catalog->SetInstanceWords(nullptr);
        }
    } unwire{&*dispatcher_, &boot_->catalog};
    Ok("CREATE TABLE t (id int64, s varchar NULL, n int32)");
    Ok("INSERT INTO t VALUES (1, '" + std::string(100, 'x') + "', 1)");
    epochs.Enter(1);
    epochs.Publish(1, words.schema_word.load());  // bound before the drop
    Ok("ALTER TABLE t DROP COLUMN s");

    const std::string refused = Run("PURGE DROPPED COLUMNS FROM t");
    EXPECT_EQ(StatusFromErrorReply(refused).code(), StatusCode::kTxnConflict) << refused;
    EXPECT_NE(refused.find("older statement"), std::string::npos) << refused;
    const catalog::TableAccess* t = Access("t");
    ASSERT_NE(t, nullptr);
    EXPECT_FALSE(DroppedCellsCleanAt(*Access("t"), 1));

    epochs.Leave(1);
    EXPECT_EQ(Run("PURGE DROPPED COLUMNS FROM t"),
              "PURGED DROPPED COLUMNS t: 1 column(s) clean, 1 row(s) cleaned, 1 spill(s) "
              "released");
}

// ---- Storage still walks a dropped column -----------------------------------

// `RowSpills` is purge's and the sweep's reader: a dropped varchar's spill is
// still a reference, so it is still released when its row is reclaimed.
TEST(AlterColumnStorageTest, ADroppedVarcharsSpillIsStillAReference) {
    catalog::TableAccess access{};
    catalog::SysColumnRow id{};
    id.type_val = catalog::kTypeValInt64;
    catalog::SysColumnRow s{};
    s.pos = 1;
    s.type_val = catalog::kTypeValVarchar;
    s.flags = catalog::SysColumnRow::kColumnDropped;
    access.schema.columns = {id, s};
    auto layout = catalog::RowLayout::Build(access.schema, storage::kDefaultInlineCellWidth);
    ASSERT_TRUE(layout.ok()) << layout.status().message();
    access.layout = layout.value();

    std::vector<std::byte> payload(access.layout.row_size, std::byte{0});
    const varheap::VarHeapPtr ptr{77, 3};
    ASSERT_TRUE(storage::EncodeSpilledCell(std::span(payload).subspan(access.layout.offsets[1],
                                                                      storage::kDefaultInlineCellWidth),
                                           500, varheap::EncodePtr(ptr))
                    .ok());
    std::vector<exec::SpillRef> spills;
    ASSERT_TRUE(exec::RowSpills(access, payload, spills).ok());
    ASSERT_EQ(spills.size(), 1u);
    EXPECT_EQ(spills[0], (exec::SpillRef{77, 3, 500}));
}

// A KWP load's rows carry the fields the descriptor names, and the insert
// path expands them: a dropped column is not among them.
TEST(AlterColumnStorageTest, TheWireDescriptorNamesLiveColumnsOnly) {
    catalog::Schema schema;
    catalog::SysColumnRow id{};
    id.type_val = catalog::kTypeValInt64;
    catalog::SysColumnRow a{};
    a.pos = 1;
    a.type_val = catalog::kTypeValInt32;
    catalog::SetName(a.name, "a");
    a.flags = catalog::SysColumnRow::kColumnDropped;
    catalog::SysColumnRow b{};
    b.pos = 2;
    b.type_val = catalog::kTypeValInt32;
    catalog::SetName(b.name, "b");
    schema.columns = {id, a, b};
    const auto fields = wire::DescribeSchema(schema);
    ASSERT_EQ(fields.size(), 2u);
    EXPECT_EQ(fields[1].name, "b");
}

// ---- Durable, and undone at mount ------------------------------------------

TEST(AlterColumnRecoveryTest, ACommittedDropSurvivesACrashAndAnOpenOneIsUndone) {
    auto created = sim::SimInstance::Create();
    ASSERT_TRUE(created.ok()) << created.status().message();
    sim::SimInstance& db = *created.value();
    ASSERT_FALSE(IsErr(db.Execute("CREATE TABLE t (id int64, a int32, b int32, c int32)")));
    ASSERT_FALSE(IsErr(db.Execute("INSERT INTO t VALUES (1, 2, 3)")));
    ASSERT_EQ(db.Execute("ALTER TABLE t DROP COLUMN a"), "DROPPED COLUMN t.a");

    // An open transaction's drop, its records synced, then the power cut.
    ASSERT_FALSE(IsErr(db.Execute("BEGIN")));
    ASSERT_EQ(db.Execute("ALTER TABLE t DROP COLUMN b"), "DROPPED COLUMN t.b");
    ASSERT_FALSE(IsErr(db.Execute("SYNC")));
    db.Crash();
    const Status rebooted = db.Reboot();
    ASSERT_TRUE(rebooted.ok()) << rebooted.message();

    EXPECT_EQ(db.Execute("SELECT * FROM t"), "id,b,c\\n1,2,3");
}


// ---- ADD COLUMN (BW-S3) ------------------------------------------------------

TEST_F(AlterColumnTest, RowsThatPredateAnAddedColumnReadNullInEveryType) {
    Ok("CREATE TABLE t (id int64, v int32) SPARE 8");
    Ok("INSERT INTO t VALUES (1)");
    Ok("UPDATE t SET v = 2 WHERE id = 1");  // an updated row carries the vacant bits
    for (const char* add : {"ALTER TABLE t ADD COLUMN a int64 NULL",
                            "ALTER TABLE t ADD b bool NULL",
                            "ALTER TABLE t ADD COLUMN c date NULL",
                            "ALTER TABLE t ADD COLUMN d decimal(30, 2) NULL",
                            "ALTER TABLE t ADD COLUMN e char(4) NULL",
                            "ALTER TABLE t ADD COLUMN f varchar(16) NULL"}) {
        const std::string out = Run(add);
        EXPECT_EQ(out.rfind("ADDED COLUMN t.", 0), 0u) << add << " -> " << out;
    }
    EXPECT_EQ(Run("SELECT * FROM t"), "id,v,a,b,c,d,e,f\\n1,2,NULL,NULL,NULL,NULL,NULL,NULL");
    EXPECT_EQ(Run("SELECT COUNT(*) FROM t WHERE a IS NULL AND f IS NULL"), "count(*)\\n1");
    EXPECT_EQ(Run("SELECT name, spare_slots, spare_free FROM sys.tables WHERE name = 't'"),
              "name,spare_slots,spare_free\\nt,8,2");
}

TEST_F(AlterColumnTest, AnAddedColumnTakesValuesInlineAndSpilledAndIsUpdated) {
    Ok("CREATE TABLE t (id int64, v int32) SPARE 2");
    Ok("INSERT INTO t VALUES (1)");
    Ok("ALTER TABLE t ADD COLUMN s varchar(16) NULL");
    Ok("ALTER TABLE t ADD COLUMN n int64 NULL");
    const std::string longer(100, 'z');
    Ok("INSERT INTO t VALUES (NULL, 2, 'short', 7)");
    Ok("INSERT INTO t VALUES (NULL, 3, '" + longer + "', NULL)");
    EXPECT_EQ(Run("SELECT s, n FROM t WHERE id = 2"), "s,n\\nshort,7");
    EXPECT_EQ(Run("SELECT s FROM t WHERE id = 3"), "s\\n" + longer);
    Ok("UPDATE t SET n = 9, s = 'fill' WHERE id = 1");
    EXPECT_EQ(Run("SELECT * FROM t"),
              "id,v,s,n\\n1,1,fill,9\\n2,2,short,7\\n3,3," + longer + ",NULL");
    EXPECT_EQ(Run("SELECT id FROM t WHERE n = 9"), "id\\n1");
}

TEST_F(AlterColumnTest, AnAddAfterADropTakesTheNextSlotNeverTheDroppedOne) {
    Ok("CREATE TABLE t (id int64, v int32) SPARE 2");
    Ok("ALTER TABLE t ADD COLUMN a int64 NULL");
    Ok("INSERT INTO t VALUES (NULL, 1, 11)");
    Ok("ALTER TABLE t DROP COLUMN a");
    Ok("ALTER TABLE t ADD COLUMN a int64 NULL");  // the name is free; the slot is not
    // Slot 0's bytes still hold 11; the new `a` lives in slot 1 and reads NULL.
    EXPECT_EQ(Run("SELECT * FROM t"), "id,v,a\\n1,1,NULL");
    Refused("ALTER TABLE t ADD COLUMN b int64 NULL", "column slots are taken");
}

TEST_F(AlterColumnTest, WhatAnAddCannotHoldIsRefusedWithItsByte) {
    Ok("CREATE TABLE plain (id int64, v int32)");
    Refused("ALTER TABLE plain ADD COLUMN a int64 NULL", "reserved no column slots");

    Ok("CREATE TABLE t (id int64, v int32) SPARE 2");
    Refused("ALTER TABLE t ADD COLUMN a int64", "must be declared NULL");
    Refused("ALTER TABLE t ADD COLUMN a int64 NOT NULL", "must be declared NULL");
    Refused("ALTER TABLE t ADD COLUMN s varchar NULL", "varchar(16)");
    Refused("ALTER TABLE t ADD COLUMN s varchar(32) NULL", "varchar(16)");
    Refused("ALTER TABLE t ADD COLUMN c char(17) NULL", "16 bytes");
    Refused("ALTER TABLE t ADD COLUMN v int64 NULL", "already has a column named 'v'");
    Refused("ALTER TABLE t ADD COLUMN p int64 NULL REFERENCES t", "CREATE TABLE only");
    Refused("ALTER TABLE t ADD COLUMN q int64 NULL CABIN", "CREATE CABIN");
    Refused("ALTER TABLE t ADD COLUMN f float NULL", "float");
    Refused("ALTER TABLE sys.tables ADD COLUMN x int64 NULL", "catalog relation");
    // Nothing was taken by a refusal.
    EXPECT_EQ(Run("SELECT name, spare_free FROM sys.tables WHERE name = 't'"),
              "name,spare_free\\nt,2");
}

TEST_F(AlterColumnTest, ARolledBackAddFreesItsSlotAndTakesItsRowsWithIt) {
    Ok("CREATE TABLE t (id int64, v int32) SPARE 1");
    Ok("INSERT INTO t VALUES (1)");

    Session session;
    ASSERT_FALSE(IsErr(Run(session, "BEGIN")));
    EXPECT_EQ(Run(session, "ALTER TABLE t ADD COLUMN a int64 NULL"), "ADDED COLUMN t.a");
    ASSERT_FALSE(IsErr(Run(session, "INSERT INTO t VALUES (NULL, 2, 22)")));
    EXPECT_EQ(Run(session, "SELECT * FROM t"), "id,v,a\\n1,1,NULL\\n2,2,22");
    ASSERT_FALSE(IsErr(Run(session, "ROLLBACK")));

    EXPECT_EQ(Run("SELECT * FROM t"), "id,v\\n1,1");
    EXPECT_EQ(Run("ALTER TABLE t ADD COLUMN b int64 NULL"), "ADDED COLUMN t.b");
    EXPECT_EQ(Run("SELECT * FROM t"), "id,v,b\\n1,1,NULL");
}

TEST_F(AlterColumnTest, ACabinServesAnAddedColumnAndANullableOnlyObjectIsRefused) {
    Ok("CREATE TABLE t (id int64, v int32) BTREE SPARE 3");
    Ok("INSERT INTO t VALUES (1)");
    Ok("ALTER TABLE t ADD COLUMN st varchar(16) NULL");
    Ok("ALTER TABLE t ADD COLUMN c int64 NULL");
    Ok("CREATE CABIN ON t(c)");
    Ok("INSERT INTO t VALUES (NULL, 2, NULL, 5)");
    EXPECT_EQ(Run("SELECT id FROM t WHERE c = 5"), "id\\n2");
    Ok("INSERT INTO t VALUES (NULL, 3, 'new', 6)");
    Ok("UPDATE t SET st = 'done' WHERE id = 3");
    EXPECT_EQ(Run("SELECT st FROM t WHERE id = 3"), "st\\ndone");
    // An added column is nullable (BW-R5), and neither an index (null.md D2)
    // nor a Transition (CN-4) takes a nullable column.
    Refused("CREATE INDEX ix ON t (c)", "nullable");
    Refused("CREATE TRANSITION flow ON t(st) ON INSERT ('new') ON UPDATE ('new' => 'done')",
            "nullable");
}

// ---- Durable, and undone at mount (ADD) -----------------------------------

TEST(AlterColumnRecoveryTest, ACommittedAddSurvivesACrashAndAnOpenOneIsUndone) {
    auto created = sim::SimInstance::Create();
    ASSERT_TRUE(created.ok()) << created.status().message();
    sim::SimInstance& db = *created.value();
    ASSERT_FALSE(IsErr(db.Execute("CREATE TABLE t (id int64, v int32) SPARE 2")));
    ASSERT_FALSE(IsErr(db.Execute("INSERT INTO t VALUES (1)")));
    ASSERT_EQ(db.Execute("ALTER TABLE t ADD COLUMN a int64 NULL"), "ADDED COLUMN t.a");
    ASSERT_FALSE(IsErr(db.Execute("INSERT INTO t VALUES (NULL, 2, 20)")));

    ASSERT_FALSE(IsErr(db.Execute("BEGIN")));
    ASSERT_EQ(db.Execute("ALTER TABLE t ADD COLUMN b int64 NULL"), "ADDED COLUMN t.b");
    ASSERT_FALSE(IsErr(db.Execute("INSERT INTO t VALUES (NULL, 3, 30, 300)")));
    ASSERT_FALSE(IsErr(db.Execute("SYNC")));
    db.Crash();
    const Status rebooted = db.Reboot();
    ASSERT_TRUE(rebooted.ok()) << rebooted.message();

    EXPECT_EQ(db.Execute("SELECT * FROM t"), "id,v,a\\n1,1,NULL\\n2,2,20");
    EXPECT_EQ(db.Execute("ALTER TABLE t ADD COLUMN b int64 NULL"), "ADDED COLUMN t.b");
}

// ---- CD-S4: an assertion declared after a drop survives the reuse ---------

// CD-S0 P5: an assertion persists no position and re-resolves its names, so
// one declared after a DROP, across a clean and a reusing ADD and a restart,
// revives and enforces over the columns it named.
TEST(AlterColumnRecoveryTest, AnAssertionDeclaredAfterADropEnforcesAcrossTheReuse) {
    auto created = sim::SimInstance::Create();
    ASSERT_TRUE(created.ok()) << created.status().message();
    sim::SimInstance& db = *created.value();
    ASSERT_FALSE(IsErr(db.Execute("CREATE TABLE q (id int64, v int64) SPARE 1")));
    ASSERT_FALSE(IsErr(db.Execute("ALTER TABLE q ADD COLUMN x int64 NULL")));
    ASSERT_FALSE(IsErr(db.Execute("INSERT INTO q VALUES (1, 1, 9)")));
    ASSERT_FALSE(IsErr(db.Execute("ALTER TABLE q DROP COLUMN x")));
    ASSERT_FALSE(IsErr(db.Execute("CREATE ASSERTION cap ON q GROUP BY (v) CHECK COUNT(*) <= 2")));
    ASSERT_FALSE(IsErr(db.Execute("PURGE DROPPED COLUMNS FROM q")));
    ASSERT_EQ(db.Execute("ALTER TABLE q ADD COLUMN y int64 NULL"), "ADDED COLUMN q.y");
    ASSERT_FALSE(IsErr(db.Execute("SYNC")));
    db.Crash();
    const Status rebooted = db.Reboot();
    ASSERT_TRUE(rebooted.ok()) << rebooted.message();

    EXPECT_FALSE(IsErr(db.Execute("INSERT INTO q VALUES (NULL, 1, 5)")));
    EXPECT_TRUE(IsErr(db.Execute("INSERT INTO q VALUES (NULL, 1, 6)")))
        << "the assertion did not revive over v";
    EXPECT_EQ(db.Execute("SELECT * FROM q"), "id,v,y\\n1,1,NULL\\n2,1,5");
}

// ---- CD-S2: a clean is durable, and is no transaction's (P1) ---------------

// CD-S0 P1, pinned: each clean is a HEAP_OVERWRITE on a B+ tree leaf at
// `kNoTxnId` carrying the header's writer. The inserts are checkpointed, so
// their commits lie below the scan and a record naming one of them would make
// it a loser; the crash keeps the log and loses every page written since, so
// redo must replay each clean. With the pass half done - one row held by an
// open writer - every clean replays with its header unchanged, the open
// writer is the only loser and its row alone is undone, and a re-run
// finishes the relation.
TEST(AlterColumnRecoveryTest, ACleanSurvivesACrashAndMakesNoLoser) {
    auto created = sim::SimInstance::Create();
    ASSERT_TRUE(created.ok()) << created.status().message();
    sim::SimInstance& db = *created.value();
    ASSERT_FALSE(IsErr(db.Execute("CREATE TABLE t (id int64, s varchar NULL, n int32)")));
    for (int i = 1; i <= 3; ++i) {
        ASSERT_FALSE(IsErr(db.Execute("INSERT INTO t VALUES (" + std::to_string(i) + ", '" +
                                      std::string(100, 'x') + "', " + std::to_string(i) + ")")));
    }
    ASSERT_FALSE(IsErr(db.Execute("ALTER TABLE t DROP COLUMN s")));
    ASSERT_FALSE(IsErr(db.Execute("SYNC")));
    ASSERT_TRUE(db.RunCheckpoint().ok());
    const auto table = [&db]() -> const catalog::TableAccess* {
        auto oid = db.catalog().FindTableOidByName(::kds::catalog::kNamespacePublic, "t");
        EXPECT_TRUE(oid.ok());
        auto access = db.catalog().InitTableAccess(oid.value());
        EXPECT_TRUE(access.ok());
        return access.ok() ? access.value() : nullptr;
    };
    std::vector<std::uint64_t> writers;
    for (std::uint64_t key = 1; key <= 3; ++key) {
        writers.push_back(ReadStoredRow(db.store(), *table(), key).trx_id);
    }

    Session w;
    ASSERT_FALSE(IsErr(db.dispatcher().Dispatch("BEGIN", &w).response));
    ASSERT_FALSE(IsErr(db.dispatcher().Dispatch("UPDATE t SET n = 20 WHERE id = 2", &w).response));
    const std::string refused = db.Execute("PURGE DROPPED COLUMNS FROM t");
    ASSERT_NE(refused.find("2 were cleaned"), std::string::npos) << refused;
    // A strict commit syncs the log through every clean, and no page.
    ASSERT_FALSE(IsErr(db.Execute("CREATE TABLE fence (id int64)")));
    ASSERT_FALSE(IsErr(db.Execute("SET DURABILITY strict")));
    ASSERT_FALSE(IsErr(db.Execute("INSERT INTO fence VALUES (1)")));
    db.Crash();
    const Status rebooted = db.Reboot();
    ASSERT_TRUE(rebooted.ok()) << rebooted.message();

    EXPECT_EQ(db.recovery().losers, 1u) << "a clean's record named a writer";
    for (std::uint64_t key = 1; key <= 3; ++key) {
        const StoredRow row = ReadStoredRow(db.store(), *table(), key);
        EXPECT_EQ(row.clean, key != 2) << key;
        EXPECT_EQ(row.trx_id, writers[key - 1]) << key;
    }
    EXPECT_EQ(db.Execute("SELECT * FROM t"), "id,n\\n1,1\\n2,2\\n3,3");
    EXPECT_EQ(db.Execute("PURGE DROPPED COLUMNS FROM t"),
              "PURGED DROPPED COLUMNS t: 1 column(s) clean, 1 row(s) cleaned, 1 spill(s) "
              "released");
}

// ---- AL12: a decimal's precision raised (TYPE-AB-001-S1) -------------------

// The catalog row alone moves: every stored value reads as it did, and what
// the old precision refused is admitted. Both widths, `NULL` and `NOT NULL`,
// and a column in a slot.
TEST_F(AlterColumnTest, ARaisedPrecisionMovesNoRowAndAdmitsWhatTheOldOneRefused) {
    Ok("CREATE TABLE t (id int64, a decimal(4,2), w decimal(19,2) NULL) SPARE 1");
    Ok("ALTER TABLE t ADD COLUMN s decimal(4,2) NULL");
    Ok("INSERT INTO t VALUES (1, '99.99', '-5.25', NULL)");
    Ok("INSERT INTO t VALUES (2, '-99.99', NULL, '1.50')");
    const std::string before = Run("SELECT * FROM t");
    const std::uint64_t writer = ReadStoredRow(store_, *Access("t"), 1).trx_id;
    EXPECT_TRUE(IsErr(Run("INSERT INTO t VALUES (3, '100.00', NULL, NULL)")));

    EXPECT_EQ(Run("ALTER TABLE t ALTER COLUMN a TYPE decimal(18,2)"),
              "ALTERED COLUMN t.a TYPE decimal(18,2)");
    Ok("ALTER TABLE t ALTER w TYPE decimal(38,2)");
    Ok("ALTER TABLE t ALTER S TYPE DECIMAL(5,2)");  // a name in any case

    EXPECT_EQ(Run("SELECT * FROM t"), before);
    EXPECT_EQ(ReadStoredRow(store_, *Access("t"), 1).trx_id, writer);
    Ok("INSERT INTO t VALUES (3, '1234567890123456.78', '123456789012345678901234567890.12', "
       "'999.99')");
    EXPECT_EQ(Run("SELECT a, w, s FROM t WHERE id = 3"),
              "a,w,s\\n1234567890123456.78,123456789012345678901234567890.12,999.99");
    EXPECT_EQ(Run("SELECT id FROM t WHERE a = '-99.99'"), "id\\n2");
    EXPECT_EQ(Run("SELECT name, type FROM sys.columns WHERE rel_name = 't' AND name = 'a'"),
              "name,type\\na,decimal(18,2)");
    const catalog::SysColumnRow& a = Access("t")->schema.columns[1];
    EXPECT_TRUE(a.notnull);
    EXPECT_FALSE(Access("t")->schema.columns[2].notnull);
}

TEST_F(AlterColumnTest, EveryOtherTypeChangeIsRefusedAtTheTypesByte) {
    Ok("CREATE TABLE t (id int64, a decimal(10,2), n int32, s varchar(32), c char(4), b bool, "
       "e int32, PRIMARY KEY (id)) BTREE");
    const auto refused = [&](const std::string& column, const std::string& type,
                             StatusCode code) {
        const std::string sql = "ALTER TABLE t ALTER COLUMN " + column + " TYPE " + type;
        const DispatchOutcome out = dispatcher_->Dispatch(sql);
        EXPECT_TRUE(IsErr(out.response)) << sql << " -> " << out.response;
        EXPECT_EQ(out.status.code(), code) << sql << " -> " << out.response;
        EXPECT_NE(out.response.find("(byte " + std::to_string(sql.rfind(type)) + ")"),
                  std::string::npos)
            << sql << " -> " << out.response;
    };
    refused("a", "decimal(9,2)", StatusCode::kNotImplemented);    // narrowed
    refused("a", "decimal(12,3)", StatusCode::kNotImplemented);   // another scale
    refused("a", "decimal(19,2)", StatusCode::kNotImplemented);   // the other width
    refused("a", "int64", StatusCode::kNotImplemented);
    refused("n", "int64", StatusCode::kNotImplemented);
    refused("n", "date", StatusCode::kInvalidArgument);           // no such CAST
    refused("s", "varchar(64)", StatusCode::kNotImplemented);
    refused("c", "char(8)", StatusCode::kNotImplemented);
    refused("id", "int32", StatusCode::kNotImplemented);
    refused("a", "decimal(10,2)", StatusCode::kAlreadyExists);    // its own type
    refused("id", "int64", StatusCode::kAlreadyExists);
    refused("s", "varchar(32)", StatusCode::kAlreadyExists);
    refused("a", "nonsense", StatusCode::kNotFound);
    // With a slot free, what no slot answers: a width, a wide cell, the tuple
    // key, a pair CAST refuses in CAST's words.
    Ok("CREATE TABLE u (id int64, s varchar(16), c char(4), b bool, n int32) SPARE 1");
    const auto of_u = [&](const std::string& column, const std::string& type,
                          const std::string& needle) {
        const std::string sql = "ALTER TABLE u ALTER COLUMN " + column + " TYPE " + type;
        Refused(sql, needle);
        Refused(sql, "(byte " + std::to_string(sql.rfind(type)) + ")");
    };
    of_u("s", "varchar(32)", "width");
    of_u("c", "char(8)", "width");
    of_u("n", "varchar(32)", "its cell is 32 bytes");
    of_u("n", "char(17)", "its cell is 17 bytes");
    of_u("id", "int32", "tuple key");
    of_u("b", "int32", "CAST from bool to int32 is not supported");
    of_u("n", "date", "CAST from int32 to date is not supported");
    EXPECT_EQ(Run("SELECT name, spare_free FROM sys.tables WHERE name = 'u'"),
              "name,spare_free\\nu,1");
    Refused("ALTER TABLE t ALTER COLUMN a TYPE decimal(39,2)", "(byte 34)");
    Refused("ALTER TABLE t ALTER COLUMN zz TYPE decimal(12,2)", "byte 27");
    Refused("ALTER TABLE sys.tables ALTER COLUMN name TYPE int64", "catalog relation");
    EXPECT_EQ(Access("t")->schema.columns[1].len, catalog::PackDecimalLen(10, 2));
}

// ---- AL12: a conversion through a slot (TYPE-AB-001-S2) ---------------------

// Every row's value is CAST of what it held, NULL kept; the column keeps its
// name and its nullability, ends where its slot is, and the reply says where.
TEST_F(AlterColumnTest, AConversionWritesEveryRowAndTakesTheColumnsName) {
    Ok("CREATE TABLE t (id int64, a int32, b decimal(10,4) NULL, z int64) SPARE 3");
    Ok("INSERT INTO t VALUES (1, 7, '1.2345', 10), (2, -7, NULL, 20)");
    Ok("UPDATE t SET z = 21 WHERE id = 2");
    const std::uint64_t writer = ReadStoredRow(store_, *Access("t"), 2).trx_id;

    EXPECT_EQ(Run("ALTER TABLE t ALTER COLUMN a TYPE int64"),
              "ALTERED COLUMN t.a TYPE int64: 2 row(s) converted, now column 4 of 4");
    EXPECT_EQ(Run("SELECT * FROM t"), "id,b,z,a\\n1,1.2345,10,7\\n2,NULL,21,-7");
    EXPECT_EQ(ReadStoredRow(store_, *Access("t"), 2).trx_id, writer);  // no version made
    // Rounded, as CAST rounds.
    EXPECT_EQ(Run("ALTER TABLE t ALTER b TYPE decimal(10,2)"),
              "ALTERED COLUMN t.b TYPE decimal(10,2): 2 row(s) converted, now column 4 of 4");
    EXPECT_EQ(Run("SELECT id, a, b FROM t"), "id,a,b\\n1,7,1.23\\n2,-7,NULL");
    // A converted column converts again, while a slot is left.
    EXPECT_EQ(Run("ALTER TABLE t ALTER a TYPE varchar(16)"),
              "ALTERED COLUMN t.a TYPE varchar(16): 2 row(s) converted, now column 4 of 4");
    EXPECT_EQ(Run("SELECT id FROM t WHERE a = '-7'"), "id\\n2");
    Refused("ALTER TABLE t ALTER a TYPE int32", "PURGE DROPPED COLUMNS frees them");
    Ok("PURGE DROPPED COLUMNS FROM t");
    // The clean slot reused is the first: not the last column.
    EXPECT_EQ(Run("ALTER TABLE t ALTER a TYPE int32"),
              "ALTERED COLUMN t.a TYPE int32: 2 row(s) converted, now column 3 of 4");
    EXPECT_EQ(Run("SELECT * FROM t"), "id,z,a,b\\n1,10,7,1.23\\n2,21,-7,NULL");
    Ok("INSERT INTO t (id, z, a, b) VALUES (3, 30, 8, '9.99')");
    EXPECT_EQ(Run("SELECT a, b FROM t WHERE id = 3"), "a,b\\n8,9.99");
}

// Each pair's value as `CAST` answers it, through the statement and through the
// query beside it.
TEST_F(AlterColumnTest, AConversionIsCastForEveryFamily) {
    const struct {
        const char* from;
        const char* value;
        const char* to;
        const char* cast;
        const char* shown;
    } pairs[] = {
        {"int32", "5", "float64", "float64", "5"},
        {"int64", "5", "decimal(38,2)", "decimal(38,2)", "5.00"},
        {"decimal(19,2)", "'12.50'", "int32", "int32", "13"},
        {"varchar", "'2026-12-27'", "date", "date", "2026-12-27"},
        {"varchar", "'0a0b'", "bytea(16)", "bytea", "0a0b"},
        {"varchar", "'018f3b1e-7b1c-7000-8000-000000000001'", "uuid", "uuid",
         "018f3b1e-7b1c-7000-8000-000000000001"},
        {"date", "'2026-12-27'", "char(10)", "char(10)", "2026-12-27"},
        {"uuid", "'018f3b1e-7b1c-7000-8000-000000000001'", "varchar(16)", "varchar",
         "018f3b1e-7b1c-7000-8000-000000000001"},
        {"char(4)", "'42'", "uint64", "uint64", "42"},
        {"varchar", "'[1, 2.50,-0]'", "vector(3) OUT OF ROW", "vector(3)", "[1,2.5,0]"},
        {"vector(3)", "'[1,2.5,0]'", "varchar(16)", "varchar", "[1,2.5,0]"},
    };
    int n = 0;
    for (const auto& p : pairs) {
        const std::string t = "f" + std::to_string(n++);
        Ok("CREATE TABLE " + t + " (id int64, c " + p.from + ") SPARE 1");
        Ok("INSERT INTO " + t + " VALUES (1, " + p.value + ")");
        const std::string cast = Run("SELECT CAST(c AS " + std::string(p.cast) + ") AS c FROM " + t);
        Ok("ALTER TABLE " + t + " ALTER COLUMN c TYPE " + p.to);
        EXPECT_EQ(Run("SELECT c FROM " + t), std::string("c\\n") + p.shown) << p.from << p.to;
        EXPECT_EQ(Run("SELECT c FROM " + t), cast) << p.from << " to " << p.to;
    }
}

// Many leaves, so each pass resumes across slices, on a btree and on a heap;
// old values spilled and new ones spilling, each readable after.
TEST_F(AlterColumnTest, AConversionCrossesItsSlicesAndItsSpills) {
    for (const std::string kind : {"BTREE", "HEAP"}) {
        const std::string t = "t" + kind;
        Ok("CREATE TABLE " + t + " (k int64 PRIMARY KEY, pad char(400), c int64, s varchar) " +
           kind + " SPARE 2");
        constexpr int kRows = 700;
        for (int base = 0; base < kRows; base += 50) {
            std::string values;
            for (int i = base + 1; i <= base + 50; ++i) {
                values += (values.empty() ? "(" : ", (") + std::to_string(i) + ", 'p', " +
                          std::to_string(1000000000000000LL + i) + ", '" +
                          (i % 7 == 0 ? std::string(80, 'a') : std::string("ab")) + "')";
            }
            Ok("INSERT INTO " + t + " VALUES " + values);
        }
        Ok("DELETE FROM " + t + " WHERE k = 350");
        EXPECT_NE(Run("ALTER TABLE " + t + " ALTER c TYPE varchar(16)").find("699 row(s) converted"),
                  std::string::npos);
        EXPECT_NE(Run("ALTER TABLE " + t + " ALTER s TYPE bytea(16)").find("699 row(s) converted"),
                  std::string::npos);
        EXPECT_EQ(Run("SELECT COUNT(*) FROM " + t + " WHERE c >= '1000000000000001' AND c <= "
                      "'1000000000000700'"),
                  "count(*)\\n699");
        for (const int k : {1, 7, 349, 351, 700}) {
            EXPECT_EQ(Run("SELECT c, s FROM " + t + " WHERE k = " + std::to_string(k)),
                      "c,s\\n" + std::to_string(1000000000000000LL + k) + "," +
                          (k % 7 == 0 ? [] {
                              std::string h;
                              for (int i = 0; i < 40; ++i) h += "aa";
                              return h;
                          }() : std::string("ab")))
                << t << k;
        }
    }
}

// A conversion to a vector (TYPE-AC-001-S2) over values of every length, and the
// row a delete left behind: what does not convert there is a vector all the
// same, so an index's backfill, which decodes it, reads a row and no corruption.
TEST_F(AlterColumnTest, AConversionToAVectorLeavesADeletedRowReadable) {
    for (const std::string kind : {"BTREE", "HEAP"}) {
        const std::string t = "v" + kind;
        Ok("CREATE TABLE " + t + " (id int64 PRIMARY KEY, s varchar, n int64) " + kind + " SPARE 3");
        std::string wide = "[0.5";
        for (int i = 1; i < 300; ++i) wide += ",-0.25";
        wide += "]";
        Ok("INSERT INTO " + t + " VALUES (1, '" + wide + "', 1), (2, 'no vector', 2), (3, '[1,2,3]', 3)");
        const std::string alter = "ALTER TABLE " + t + " ALTER COLUMN s TYPE ";
        Refused(alter + "vector(300) OUT OF ROW", "does not convert to vector(300)");
        Ok("UPDATE " + t + " SET s = '" + wide + "' WHERE id = 3");
        Ok("DELETE FROM " + t + " WHERE id = 2");
        EXPECT_NE(Run(alter + "vector(300) OUT OF ROW").find("2 row(s) converted"), std::string::npos);
        EXPECT_EQ(Run("SELECT id FROM " + t + " WHERE s = '" + wide + "' ORDER BY id"), "id\\n1\\n3");
        Ok("CREATE INDEX " + t + "_n ON " + t + "(n)");
        Ok("CREATE UNIQUE INDEX " + t + "_u ON " + t + "(n)");
        EXPECT_EQ(Run("SELECT id FROM " + t + " WHERE n = 3"), "id\\n3");
        Refused(alter + "vector(299) OUT OF ROW", "nothing is cut and nothing padded");
        Ok(alter + "varchar(16)");
        EXPECT_EQ(Run("SELECT s FROM " + t + " WHERE id = 3"), "s\\n" + wide);
        EXPECT_EQ(Run("SELECT id, n FROM " + t + " ORDER BY id"), "id,n\\n1,1\\n3,3");
    }
}

// A value CAST refuses, in the last row: named by its key, nothing written and
// no slot taken. So is one whose text outgrows the longest value.
TEST_F(AlterColumnTest, AValueThatDoesNotConvertRefusesWithNothingWritten) {
    Ok("CREATE TABLE t (id int64, s varchar, v decimal(12,2)) SPARE 1");
    Ok("INSERT INTO t VALUES (1, '12', '1.00'), (2, '13', '2.00'), (41, 'x', '3000000000.00')");
    const std::string before = Run("SELECT * FROM t");
    const auto refused = [&](const std::string& sql, const std::string& needle) {
        const DispatchOutcome out = dispatcher_->Dispatch(sql);
        EXPECT_TRUE(IsErr(out.response)) << out.response;
        EXPECT_NE(out.response.find("tuple key 41"), std::string::npos) << out.response;
        EXPECT_NE(out.response.find(needle), std::string::npos) << out.response;
        EXPECT_NE(out.response.find("(byte "), std::string::npos) << out.response;
        EXPECT_NE(out.response.find("nothing was changed"), std::string::npos) << out.response;
    };
    refused("ALTER TABLE t ALTER COLUMN s TYPE int32", "does not convert to int32");
    refused("ALTER TABLE t ALTER COLUMN v TYPE int32", "does not convert to int32");
    refused("ALTER TABLE t ALTER COLUMN v TYPE decimal(4,2)", "does not convert");
    EXPECT_EQ(Run("SELECT * FROM t"), before);
    EXPECT_EQ(Run("SELECT name, spare_free FROM sys.tables WHERE name = 't'"),
              "name,spare_free\\nt,1");
    EXPECT_EQ(Access("t")->schema.columns.size(), 3u);
    Ok("UPDATE t SET s = '14' WHERE id = 41");
    Ok("ALTER TABLE t ALTER COLUMN s TYPE int32");
    EXPECT_EQ(Run("SELECT id, s FROM t"), "id,s\\n1,12\\n2,13\\n41,14");

    // 600 KiB of bytes are 1.2 MiB of hexadecimal, past the 1 MiB cap.
    Ok("CREATE TABLE w (id int64, b bytea) SPARE 1");
    Ok("INSERT INTO w VALUES (41, '" + std::string(1228800, 'a') + "')");
    refused("ALTER TABLE w ALTER COLUMN b TYPE varchar(16)", "does not convert");
}

// H5 [quiet-wrong]: a slot has a null bit whatever its column declares, so the
// flag must refuse the NULL. Every door a row comes through.
TEST_F(AlterColumnTest, AConvertedNotNullColumnRefusesNull) {
    Ok("CREATE TABLE t (id int64, a int32, n int32 NULL) SPARE 2");
    Ok("INSERT INTO t VALUES (1, 5, 6)");
    Ok("ALTER TABLE t ALTER a TYPE int64");
    Ok("ALTER TABLE t ALTER n TYPE int64");
    EXPECT_TRUE(Access("t")->schema.columns[3].notnull);
    EXPECT_FALSE(Access("t")->schema.columns[4].notnull);
    Refused("INSERT INTO t VALUES (2, NULL, 1)", "NOT NULL");
    Refused("INSERT INTO t (n) VALUES (1)", "a");
    Refused("UPDATE t SET a = NULL WHERE id = 1", "NOT NULL");
    Refused("UPDATE t SET a = n - n + NULL WHERE id = 1", "NOT NULL");
    std::vector<parser::AstValue> row(3);  // a load's row, every value NULL
    const catalog::TableAccess* t = Access("t");
    EXPECT_TRUE(IsErr(LoadChunk(
        parser::DescribedShape{t->oid, catalog::ColumnSetDigest(t->schema)}, std::move(row))));
    Ok("INSERT INTO t VALUES (2, 9, NULL)");
    EXPECT_EQ(Run("SELECT * FROM t"), "id,a,n\\n1,5,6\\n2,9,NULL");
    // So it can be indexed, and dropped, cleaned and its slot reused nullable.
    Ok("CREATE UNIQUE INDEX ix ON t (a)");
    Refused("INSERT INTO t VALUES (3, 9, 1)", "ix");
    EXPECT_EQ(Run("SELECT id FROM t WHERE a = 9"), "id\\n2");
    Ok("DROP INDEX ix");
    Ok("ALTER TABLE t DROP a");
    Ok("PURGE DROPPED COLUMNS FROM t");
    Ok("ALTER TABLE t ADD c int32 NULL");
    EXPECT_EQ(Run("SELECT id, c FROM t"), "id,c\\n1,NULL\\n2,NULL");
}

// A row no reader reaches does not refuse the statement, and under NOT NULL
// still holds a value a later index build can read.
TEST_F(AlterColumnTest, ADeletedRowsValueDoesNotRefuseAConversion) {
    Ok("CREATE TABLE t (id int64, a varchar, b varchar NULL) BTREE SPARE 3");
    Ok("INSERT INTO t VALUES (1, '1', '1'), (2, 'x', 'x'), (3, '3', NULL)");
    Ok("DELETE FROM t WHERE id = 2");
    Ok("ALTER TABLE t ALTER a TYPE int32");
    Ok("ALTER TABLE t ALTER b TYPE int32");
    Ok("CREATE UNIQUE INDEX ix ON t (a)");
    Ok("ALTER TABLE t ADD c int32 NULL");
    EXPECT_EQ(Run("SELECT * FROM t"), "id,a,b,c\\n1,1,1,NULL\\n3,3,NULL,NULL");
    Ok("INSERT INTO t VALUES (2, 2, 2, 2)");  // over the tombstone
    EXPECT_EQ(Run("SELECT a, b FROM t WHERE id = 2"), "a,b\\n2,2");
}

// [quiet-wrong]: the heap's slot release takes the index entries of a row
// deleted after its collect, so the slot stands delete-marked with no entry and
// its key is free. Written by key, the dead row's value landed in the column of
// the live row that took the key.
TEST_F(AlterColumnTest, ADeadHeapSlotsValueNeverReachesTheRowThatTookItsKey) {
    Ok("CREATE TABLE t (id int64 PRIMARY KEY, a int32) SPARE 2 HEAP");
    Ok("INSERT INTO t VALUES (1, 1), (2, 2), (3, 30), (4, 40), (5, 50)");
    const auto step = [&] {
        const auto more = dispatcher_->StepHeapRelease(16);
        ASSERT_TRUE(more.ok()) << more.status().message();
    };
    // Row 2's slot freed: the row taking key 3 again lands before the dead one.
    Ok("DELETE FROM t WHERE id = 2");
    for (int i = 0; i < 8; ++i) step();
    ASSERT_EQ(dispatcher_->last_heap_release().freed, 1u);
    Ok("DELETE FROM t WHERE id = 4");
    step();  // the collect
    Ok("DELETE FROM t WHERE id = 3");
    Ok("DELETE FROM t WHERE id = 5");
    step();  // the purge
    Ok("INSERT INTO t VALUES (3, 33)");
    EXPECT_EQ(Run("ALTER TABLE t ALTER a TYPE int64"),
              "ALTERED COLUMN t.a TYPE int64: 2 row(s) converted, now column 2 of 2");
    EXPECT_EQ(Run("SELECT * FROM t WHERE id = 3"), "id,a\\n3,33");
    // Every slot holds a value of the type, the dead ones too: a build that is
    // not online reads them.
    Ok("CREATE UNIQUE INDEX ix ON t (a)");
    EXPECT_EQ(Run("SELECT id FROM t WHERE a = 33"), "id\\n3");
    EXPECT_EQ(Run("SELECT id FROM t WHERE a = 30"), "id");
}

// [quiet-wrong] for the reuse: the purge located the same slot by key, met no
// row, and flagged the column clean over its bytes. The slot's release then
// read the old integer as the next column's spill.
TEST_F(AlterColumnTest, ADeadHeapSlotIsCleanedBeforeItsColumnIsFlagged) {
    Ok("CREATE TABLE t (id int64 PRIMARY KEY, b int32) SPARE 1 HEAP");
    Ok("ALTER TABLE t ADD COLUMN x int64 NULL");
    Ok("INSERT INTO t VALUES (1, 1, 11), (2, 2, 12), (3, 3, 30), (4, 4, 40), (5, 5, 50)");
    const auto step = [&] {
        const auto more = dispatcher_->StepHeapRelease(16);
        ASSERT_TRUE(more.ok()) << more.status().message();
    };
    Ok("DELETE FROM t WHERE id = 4");
    step();  // the collect
    Ok("DELETE FROM t WHERE id = 3");
    Ok("DELETE FROM t WHERE id = 5");
    step();  // the purge of the index
    Ok("INSERT INTO t VALUES (3, 3, 33)");
    Ok("ALTER TABLE t DROP COLUMN x");
    const std::string purged = Run("PURGE DROPPED COLUMNS FROM t");
    EXPECT_NE(purged.find("1 column(s) clean, 5 row(s) cleaned"), std::string::npos) << purged;
    Ok("ALTER TABLE t ADD COLUMN x varchar(16) NULL");
    std::uint64_t retired = 0;
    for (int i = 0; i < 12; ++i) {
        step();
        retired = std::max<std::uint64_t>(retired, dispatcher_->last_heap_release().retired);
    }
    EXPECT_EQ(retired, 2u) << "the release never read the dead slots";
    EXPECT_EQ(Run("SELECT * FROM t WHERE id = 3"), "id,b,x\\n3,3,NULL");
}

// [quiet-wrong]: an in-place write reaches no older version, so a row some
// reader still reads below, or whose writer has not decided, holds it off.
TEST_F(AlterColumnTest, AnUndecidedWriterAndAnOlderSnapshotHoldAConversion) {
    Ok("CREATE TABLE t (id int64, a int32) SPARE 1");
    Ok("INSERT INTO t VALUES (1, 1), (2, 2)");
    Session w;
    ASSERT_FALSE(IsErr(Run(w, "BEGIN")));
    ASSERT_FALSE(IsErr(Run(w, "UPDATE t SET a = 10 WHERE id = 1")));
    std::string out = Run("ALTER TABLE t ALTER a TYPE int64");
    EXPECT_EQ(StatusFromErrorReply(out).code(), StatusCode::kTxnConflict) << out;
    ASSERT_FALSE(IsErr(Run(w, "ROLLBACK")));

    Session r;
    ASSERT_FALSE(IsErr(Run(r, "BEGIN ISOLATION LEVEL REPEATABLE READ")));
    ASSERT_EQ(Run(r, "SELECT a FROM t WHERE id = 2"), "a\\n2");
    Ok("UPDATE t SET a = 20 WHERE id = 2");
    out = Run("ALTER TABLE t ALTER a TYPE int64");
    EXPECT_EQ(StatusFromErrorReply(out).code(), StatusCode::kTxnConflict) << out;
    EXPECT_NE(out.find("tuple key 2"), std::string::npos) << out;
    EXPECT_NE(out.find("snapshot"), std::string::npos) << out;
    EXPECT_EQ(Access("t")->schema.columns.size(), 2u);
    EXPECT_EQ(Run(r, "SELECT a FROM t WHERE id = 2"), "a\\n2");
    ASSERT_FALSE(IsErr(Run(r, "COMMIT")));

    // A snapshot that reads every head reads the converted cells.
    Session after;
    ASSERT_FALSE(IsErr(Run(after, "BEGIN ISOLATION LEVEL REPEATABLE READ")));
    ASSERT_EQ(Run(after, "SELECT a FROM t"), "a\\n1\\n20");
    Ok("ALTER TABLE t ALTER a TYPE int64");
    EXPECT_EQ(Run(after, "SELECT a FROM t"), "a\\n1\\n20");
    ASSERT_FALSE(IsErr(Run(after, "COMMIT")));

    // A write after it rolls back to the converted value.
    ASSERT_FALSE(IsErr(Run(w, "BEGIN")));
    ASSERT_FALSE(IsErr(Run(w, "UPDATE t SET a = 5000000000 WHERE id = 1")));
    ASSERT_FALSE(IsErr(Run(w, "ROLLBACK")));
    EXPECT_EQ(Run("SELECT a FROM t"), "a\\n1\\n20");
}

TEST_F(AlterColumnTest, AConversionIsRefusedInATransactionAndLeavesItAlive) {
    Ok("CREATE TABLE t (id int64, a int32, d decimal(4,2)) SPARE 1");
    Session s;
    ASSERT_FALSE(IsErr(Run(s, "BEGIN")));
    ASSERT_FALSE(IsErr(Run(s, "INSERT INTO t VALUES (1, 1, '1.00')")));
    const std::string out = Run(s, "ALTER TABLE t ALTER a TYPE int64");
    EXPECT_EQ(StatusFromErrorReply(out).code(), StatusCode::kNotImplemented) << out;
    EXPECT_NE(out.find("(byte 27)"), std::string::npos) << out;
    EXPECT_FALSE(IsErr(Run(s, "ALTER TABLE t ALTER d TYPE decimal(6,2)")));  // the catalog's one
    ASSERT_FALSE(IsErr(Run(s, "COMMIT")));
    EXPECT_EQ(Run("SELECT * FROM t"), "id,a,d\\n1,1,1.00");
}

TEST_F(AlterColumnTest, EveryDependantRefusesAConversionNamingItself) {
    Ok("CREATE TABLE p (id int64, v int64) BTREE");
    Ok("CREATE TABLE t (id int64, k int32, c int32, pid int64 REFERENCES p, st varchar, "
       "cab int32, x int32, free int32) BTREE SPARE 1");
    Ok("CREATE INDEX ix_k ON t (k) COVERING (c)");
    Ok("CREATE TRANSITION flow ON t(st) ON INSERT ('new') ON UPDATE ('new' => 'done')");
    Ok("CREATE CABIN ON t(cab)");
    Ok("CREATE CABIN ON t (x > 10)");
    Refused("ALTER TABLE t ALTER k TYPE int64", "index 'ix_k'");
    Refused("ALTER TABLE t ALTER c TYPE int64", "index 'ix_k'");
    Refused("ALTER TABLE t ALTER pid TYPE int32", "references 'p'");
    Refused("ALTER TABLE t ALTER st TYPE char(16)", "transition 'flow'");
    Refused("ALTER TABLE t ALTER cab TYPE int64", "Cabin");
    Refused("ALTER TABLE t ALTER x TYPE int64", "Cabin");
    Ok("CREATE VIEW v AS SELECT id, free FROM t");
    Refused("ALTER TABLE t ALTER free TYPE int64", "view");
    Ok("DROP VIEW v");
    Ok("CREATE PLAN pl FOR SELECT t.id FROM p JOIN t ON p.id = t.pid WHERE p.id = 1 "
       "VARIANT only ELSE ORDER (p, t)");
    Refused("ALTER TABLE t ALTER free TYPE int64", "plan 'pl'");
    Ok("ALTER PLAN pl DISABLE");
    Ok("ALTER TABLE t ALTER free TYPE int64");

    Ok("CREATE TABLE q (id int64, v int32, w int32) SPARE 1");
    Ok("CREATE ASSERTION cap ON q GROUP BY (v) CHECK COUNT(*) <= 5");
    Refused("ALTER TABLE q ALTER w TYPE int64", "assertion 'cap'");
    Ok("DROP ASSERTION cap");
    Ok("CREATE TEMPLATE tm (i int64) AS SELECT id FROM q WHERE id = $i; END");
    Refused("ALTER TABLE q ALTER w TYPE int64", "template 'tm'");
}

// [quiet-wrong]: a Cabin left on the slot's position would serve the converted
// column from a set that saw none of its rows.
TEST_F(AlterColumnTest, ACabinLeftOnTheSlotIsDroppedByAConversion) {
    Ok("CREATE TABLE t (id int64, a int32) SPARE 1");
    Ok("INSERT INTO t VALUES (1, 7)");
    const catalog::Oid oid = Access("t")->oid;
    Session s;
    ASSERT_FALSE(IsErr(Run(s, "BEGIN")));
    ASSERT_EQ(Run(s, "ALTER TABLE t ADD COLUMN x int64 NULL"), "ADDED COLUMN t.x");
    auto cabin = boot_->catalog.CreateCabin(oid, 2, catalog::kCabinOriginUser);
    ASSERT_TRUE(cabin.ok()) << cabin.status().message();
    ASSERT_FALSE(IsErr(Run(s, "ROLLBACK")));
    EXPECT_EQ(Run("ALTER TABLE t ALTER a TYPE int64"),
              "ALTERED COLUMN t.a TYPE int64: 1 row(s) converted, now column 2 of 2, cabin " +
                  std::to_string(cabin.value()) + " dropped");
    EXPECT_FALSE(boot_->catalog.FindCabinOnColumn(oid, 2).value().has_value());
    EXPECT_EQ(Run("SELECT id FROM t WHERE a = 7"), "id\\n1");
}

// Every part of the statement is durable once it answers.
TEST(AlterColumnRecoveryTest, AConversionStandsOverACrash) {
    auto created = sim::SimInstance::Create();
    ASSERT_TRUE(created.ok()) << created.status().message();
    sim::SimInstance& db = *created.value();
    ASSERT_FALSE(IsErr(db.Execute("CREATE TABLE t (id int64, a int64, b int32) SPARE 1")));
    // One value's text spills, so the redo covers the spill as well as the cell.
    ASSERT_FALSE(IsErr(db.Execute("INSERT INTO t VALUES (1, 1234567890123456, 5), (2, 7, 6)")));
    const std::string altered = db.Execute("ALTER TABLE t ALTER a TYPE varchar(16)");
    ASSERT_FALSE(IsErr(altered)) << altered;
    db.Crash();
    const Status rebooted = db.Reboot();
    ASSERT_TRUE(rebooted.ok()) << rebooted.message();

    EXPECT_EQ(db.Execute("SELECT * FROM t"), "id,b,a\\n1,5,1234567890123456\\n2,6,7");
    EXPECT_TRUE(IsErr(db.Execute("INSERT INTO t VALUES (3, 7, NULL)")));
    EXPECT_FALSE(IsErr(db.Execute("INSERT INTO t VALUES (3, 7, 'text')")));
}

// None of these reads a precision, so each stands over a raise and goes on
// answering: an index and its unique check, a Cabin of each kind, an
// assertion, an administrator's plan.
TEST_F(AlterColumnTest, AnIndexACabinAnAssertionAndAPlanStandOverARaise) {
    Ok("CREATE TABLE p (id int64, a decimal(10,2)) BTREE");
    Ok("CREATE TABLE t (id int64, a decimal(10,2), b decimal(10,2), k int64) BTREE");
    Ok("CREATE UNIQUE INDEX ix_a ON t (a) COVERING (b)");
    Ok("CREATE CABIN ON t(b)");
    Ok("CREATE CABIN ON t (b > '10.00')");
    Ok("CREATE ASSERTION cap ON t GROUP BY (b) CHECK COUNT(*) <= 2");
    Ok("INSERT INTO p VALUES (1, '7.00')");
    Ok("INSERT INTO t VALUES (1, '7.00', '3.00', 1), (2, '-8.00', '30.00', 1)");
    EXPECT_EQ(Run("SELECT id FROM t WHERE b = '3.00'"), "id\\n1");  // observed by the Cabin
    const std::string join = "SELECT t.id FROM p JOIN t ON p.a = t.a WHERE p.id = 1";
    Ok("CREATE PLAN pl FOR " + join + " VARIANT only ELSE ORDER (p, t) ACCESS t INDEX");
    const auto in_force = [&] {
        const std::string plan = Run("ANALYZE " + join);
        return plan.find("IndexProbe") != std::string::npos &&
               plan.find("order=plan") != std::string::npos;
    };
    EXPECT_TRUE(in_force()) << Run("ANALYZE " + join);


    Ok("ALTER TABLE t ALTER COLUMN a TYPE decimal(18,2)");
    Ok("ALTER TABLE t ALTER COLUMN b TYPE decimal(18,2)");

    EXPECT_EQ(Run("SELECT id FROM t WHERE a = '-8.00'"), "id\\n2");
    EXPECT_EQ(Run("SELECT id FROM t WHERE b = '3.00'"), "id\\n1");
    Ok("INSERT INTO t VALUES (3, '1.00', '3.00', 2)");
    EXPECT_EQ(Run("SELECT id FROM t WHERE b = '3.00'"), "id\\n1\\n3");
    EXPECT_EQ(Run("SELECT id FROM t WHERE b > '10.00'"), "id\\n2");
    // `p.a` is still decimal(10,2): the join reads the scale alone, and keeps
    // its probe and its plan.
    EXPECT_TRUE(in_force()) << Run("ANALYZE " + join);
    EXPECT_EQ(Run(join), "t.id\\n1");
    Refused("INSERT INTO t VALUES (4, '7.00', '0.00', 3)", "ix_a");
    Refused("INSERT INTO t VALUES (4, '9.00', '3.00', 1)", "cap");
    // Past the old precision, in the index, the Cabin and the assertion.
    Ok("INSERT INTO t VALUES (5, '-1234567890123.00', '1234567890123.00', 1)");
    EXPECT_EQ(Run("SELECT id FROM t WHERE a = '-1234567890123.00'"), "id\\n5");
    EXPECT_EQ(Run("SELECT id FROM t WHERE b > '10.00'"), "id\\n2\\n5");
}

// An assertion's key is coerced by the column as it is now, not as it was when
// the assertion was adopted: before a raise a value past the precision is
// refused with no group made for it, and after one it is counted.
TEST_F(AlterColumnTest, AnAssertionsKeyColumnIsStillHeldToItsDeclaredPrecision) {
    Ok("CREATE TABLE t (id int64, a decimal(4,2), w decimal(19,2)) BTREE");
    Ok("CREATE ASSERTION one ON t GROUP BY (a, w) CHECK COUNT(*) <= 1");
    Ok("INSERT INTO t VALUES (1, '1.00', '1.00')");
    Refused("INSERT INTO t VALUES (2, '500.00', '1.00')", "precision 4");
    Refused("INSERT INTO t VALUES (2, '5.00', '123456789012345678.00')", "precision 19");
    const std::string held = Run("SELECT reserved, aborted FROM sys.assertions");
    ASSERT_FALSE(IsErr(held)) << held;
    Refused("UPDATE t SET a = '500.00' WHERE id = 1", "precision 4");
    EXPECT_EQ(Run("SELECT reserved, aborted FROM sys.assertions"), held);
    Ok("ALTER TABLE t ALTER COLUMN a TYPE decimal(6,2)");
    Ok("INSERT INTO t VALUES (2, '500.00', '1.00')");
    Refused("INSERT INTO t VALUES (3, '500.00', '1.00')", "one");
    Ok("DELETE FROM t WHERE id = 2");
    Ok("UPDATE t SET a = '500.00' WHERE id = 1");
}

// A key UPDATE of a row whose summed value is negative asks for the group the
// row arrives in, from its values as written.
TEST_F(AlterColumnTest, AKeyUpdateIntoARaisedAssertionColumnIsAdmitted) {
    Ok("CREATE TABLE t (id int64, d decimal(4,2), v int64) BTREE");
    Ok("CREATE ASSERTION cap ON t GROUP BY (d) CHECK SUM(v) <= 100");
    Ok("INSERT INTO t VALUES (1, '1.00', -5)");
    Ok("ALTER TABLE t ALTER COLUMN d TYPE decimal(8,2)");
    Ok("UPDATE t SET id = 2, d = '1234.56' WHERE id = 1");
    EXPECT_EQ(Run("SELECT * FROM t"), "id,d,v\\n2,1234.56,-5");
}

TEST_F(AlterColumnTest, AViewOfTheColumnAndATemplateOfTheRelationRefuseARaise) {
    Ok("CREATE TABLE t (id int64, a decimal(10,2), b decimal(10,2)) BTREE");
    Ok("CREATE VIEW v AS SELECT id, a FROM t");
    Refused("ALTER TABLE t ALTER COLUMN a TYPE decimal(12,2)", "view 'v'");
    Refused("ALTER TABLE t ALTER COLUMN a TYPE decimal(12,2)", "byte 27");
    Ok("ALTER TABLE t ALTER COLUMN b TYPE decimal(12,2)");  // the view does not name it
    Ok("CREATE TEMPLATE r (k int64) AS SELECT id FROM t WHERE id = $k; END");
    Refused("ALTER TABLE t ALTER COLUMN b TYPE decimal(13,2)", "template 'r'");
}

// The statement's transaction's, as DROP COLUMN's is: undone whole, twice
// raised, with the rows only the raised type could hold.
TEST_F(AlterColumnTest, ARolledBackRaiseRestoresThePrecision) {
    Ok("CREATE TABLE t (id int64, a decimal(4,2))");
    Ok("INSERT INTO t VALUES (1, '1.00')");
    Session session;
    Session other;
    ASSERT_FALSE(IsErr(Run(session, "BEGIN")));
    ASSERT_FALSE(IsErr(Run(session, "ALTER TABLE t ALTER a TYPE decimal(6,2)")));
    ASSERT_FALSE(IsErr(Run(session, "ALTER TABLE t ALTER a TYPE decimal(8,2)")));
    ASSERT_FALSE(IsErr(Run(session, "INSERT INTO t VALUES (2, '123456.00')")));
    // No other writer stores a value of a precision that may be undone.
    EXPECT_TRUE(IsErr(Run(other, "INSERT INTO t VALUES (3, '5555.00')")));
    ASSERT_FALSE(IsErr(Run(session, "ROLLBACK")));

    EXPECT_EQ(Access("t")->schema.columns[1].len, catalog::PackDecimalLen(4, 2));
    EXPECT_EQ(Run("SELECT * FROM t"), "id,a\\n1,1.00");
    EXPECT_TRUE(IsErr(Run("INSERT INTO t VALUES (3, '5555.00')")));
}

TEST(AlterColumnRecoveryTest, ACommittedRaiseSurvivesACrashAndAnOpenOneIsUndone) {
    auto created = sim::SimInstance::Create();
    ASSERT_TRUE(created.ok()) << created.status().message();
    sim::SimInstance& db = *created.value();
    ASSERT_FALSE(IsErr(db.Execute("CREATE TABLE t (id int64, a decimal(4,2), b decimal(4,2), "
                                  "k int64)")));
    ASSERT_FALSE(IsErr(db.Execute("CREATE ASSERTION cap ON t GROUP BY (a) CHECK COUNT(*) <= 1")));
    ASSERT_EQ(db.Execute("ALTER TABLE t ALTER a TYPE decimal(8,2)"),
              "ALTERED COLUMN t.a TYPE decimal(8,2)");
    ASSERT_FALSE(IsErr(db.Execute("INSERT INTO t VALUES (1, '4000.00', '1.00', 7)")));
    ASSERT_FALSE(IsErr(db.Execute("BEGIN")));
    ASSERT_FALSE(IsErr(db.Execute("ALTER TABLE t ALTER b TYPE decimal(8,2)")));
    ASSERT_FALSE(IsErr(db.Execute("INSERT INTO t VALUES (2, '1.00', '2000.00', 8)")));
    ASSERT_FALSE(IsErr(db.Execute("SYNC")));
    db.Crash();
    const Status rebooted = db.Reboot();
    ASSERT_TRUE(rebooted.ok()) << rebooted.message();

    EXPECT_EQ(db.Execute("SELECT * FROM t"), "id,a,b,k\\n1,4000.00,1.00,7");
    EXPECT_TRUE(IsErr(db.Execute("INSERT INTO t VALUES (2, '1.00', '2000.00', 8)")));
    EXPECT_TRUE(IsErr(db.Execute("INSERT INTO t VALUES (2, '4000.00', '1.00', 7)")))
        << "the assertion did not revive over the raised column";
    EXPECT_FALSE(IsErr(db.Execute("INSERT INTO t VALUES (2, '1000.00', '1.00', 7)")));
}

// A heap's tombstone can stand with no Keystone index entry (`index.md`
// IX1b), so the clean goes to the slot its walk found dirty and not to the row
// the key names now. Flagged clean over that tombstone's stale bytes, the slot
// was given to a `varchar` whose cell those bytes then were: retiring the
// tombstone read them as a spill and freed another row's value
// (`ckdbs-sim --heap` seed 250).
TEST(AlterColumnHeapTest, ACleanReachesATombstoneTheKeystoneIndexNoLongerNames) {
    sim::SimInstance::Options options;
    options.lock_table = true;
    auto created = sim::SimInstance::Create(options);
    ASSERT_TRUE(created.ok()) << created.status().message();
    sim::SimInstance& db = *created.value();
    const auto ok = [&db](const std::string& sql, const char* prefix) {
        const std::string reply = db.Execute(sql);
        ASSERT_EQ(reply.rfind(prefix, 0), 0u) << sql << " -> " << reply;
    };
    const auto release = [&db](std::uint64_t retired) {
        for (int i = 0; i < 64 && db.dispatcher().last_heap_release().retired != retired; ++i) {
            auto owed = db.dispatcher().StepHeapRelease(16);
            ASSERT_TRUE(owed.ok()) << owed.status().message();
        }
        ASSERT_EQ(db.dispatcher().last_heap_release().retired, retired);
    };
    const std::string value(100, 'v');
    ok("CREATE TABLE p (id int64 PRIMARY KEY, s varchar NULL) SPARE 1 HEAP", "CREATED");
    ok("ALTER TABLE p ADD COLUMN x uuid NULL", "ADDED");
    // Row 1's value is in the var-heap; row 5's `x` is the bytes of a cell
    // naming it: the spilled tag, a length, the pointer (`tagged_cell.hpp`).
    ok("INSERT INTO p VALUES (1, '" + value + "', NULL)", "INSERTED");
    std::vector<exec::SpillRef> spills;
    {
        auto oid = db.catalog().FindTableOidByName(::kds::catalog::kNamespacePublic, "p");
        ASSERT_TRUE(oid.ok()) << oid.status().message();
        auto access = db.catalog().InitTableAccess(oid.value());
        ASSERT_TRUE(access.ok()) << access.status().message();
        auto row = exec::LocateRow(db.store(), *access.value(), 1);
        ASSERT_TRUE(row.ok()) << row.status().message();
        auto tuple = heap::PageView(row.value().leaf.bytes()).ReadTuple(row.value().slot);
        ASSERT_TRUE(tuple.ok()) << tuple.status().message();
        ASSERT_TRUE(exec::RowSpills(*access.value(), tuple.value().payload, spills).ok());
    }
    ASSERT_EQ(spills.size(), 1u);
    std::array<std::uint8_t, 16> cell{};
    cell[storage::kCellTagOffset] = static_cast<std::uint8_t>(storage::CellTag::kSpilled);
    cell[storage::kCellSpilledLenOffset] = 100;
    const std::uint64_t ptr =
        varheap::EncodePtr(varheap::VarHeapPtr{spills[0].page_id, spills[0].slot});
    for (std::size_t i = 0; i < 8; ++i) {
        cell[storage::kCellSpilledPtrOffset + i] = static_cast<std::uint8_t>(ptr >> (8 * i));
    }
    std::string uuid;
    for (std::size_t i = 0; i < cell.size(); ++i) {
        if (i == 4 || i == 6 || i == 8 || i == 10) uuid += '-';
        uuid += "0123456789abcdef"[cell[i] >> 4];
        uuid += "0123456789abcdef"[cell[i] & 15];
    }
    ok("INSERT INTO p VALUES (5, NULL, '" + uuid + "')", "INSERTED");
    ok("INSERT INTO p VALUES (7, NULL, NULL)", "INSERTED");

    // One release job: its collect passes the page before key 5's DELETE, and
    // its purge takes key 5's Keystone entry after it.
    ok("DELETE FROM p WHERE id = 7", "DELETED 1");
    ASSERT_TRUE(db.dispatcher().StepHeapRelease(16).ok());
    ok("DELETE FROM p WHERE id = 5", "DELETED 1");
    release(1);
    ASSERT_EQ(db.dispatcher().last_heap_release().removed, 2u) << "the entries of keys 5 and 7";

    ok("ALTER TABLE p DROP COLUMN x", "DROPPED");
    EXPECT_EQ(db.Execute("PURGE DROPPED COLUMNS FROM p"),
              "PURGED DROPPED COLUMNS p: 1 column(s) clean, 1 row(s) cleaned, 0 spill(s) "
              "released");
    ok("ALTER TABLE p ADD COLUMN y varchar(16) NULL", "ADDED");
    // The next job retires key 5's tombstone, whose cells it reads for spills.
    for (int i = 0; i < 64; ++i) {
        auto owed = db.dispatcher().StepHeapRelease(16);
        ASSERT_TRUE(owed.ok()) << owed.status().message();
        if (!owed.value()) break;
    }
    ok("INSERT INTO p VALUES (9, '" + std::string(100, 'w') + "', NULL)", "INSERTED");
    EXPECT_EQ(db.Execute("SELECT s FROM p WHERE id = 1"), "s\\n" + value);
}

}  // namespace
}  // namespace kds::server
