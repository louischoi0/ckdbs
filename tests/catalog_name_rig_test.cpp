// **One name, one row, across a transaction that has not decided** (AT-S17,
// the AT-close order's Q2), on the two-core rig.
//
// The held page (`catalog_name_race_test.cpp`) makes a name's check and
// its write one act, and it holds the name only until the latch drops. A
// `CREATE` or a `DROP` inside an open transaction decides later than that,
// so what keeps a second core from taking the name in between is what the
// check *sees*:
//
//   - **an uncommitted create** is seen because the check is unfiltered
//     (`ddl-transactional.md`'s duplicate check) - the row is on the page
//     whoever wrote it;
//   - **an uncommitted drop** is not seen by that check at all - the retype
//     already hid the name - and its rollback brings the name back. Before
//     AT-S17 the only defence was the dispatcher's pending-drop test, which
//     ran only when *the asking core* had DDL open, so a create, a namespace
//     create or a rename on the other core took the name, and the drop's
//     rollback left two rows claiming it.
//
// The statements are driven synchronously from the test thread, before the
// reactors start: the question is what one core's catalog read sees of
// another core's transaction, not an interleaving.

#include "two_core_rig.hpp"
#include "index_by_name.hpp"

#include <memory>
#include <string>

#include <gtest/gtest.h>

#include "kds/server/session.hpp"

namespace kds::server {
namespace {

std::unique_ptr<TwoCoreRig> OpenRig() {
    auto opened = TwoCoreRig::Open(TwoCoreRig::Options{});
    EXPECT_TRUE(opened.ok()) << opened.status().message();
    return opened.ok() ? std::move(opened.value()) : nullptr;
}

bool StartsWith(const std::string& reply, std::string_view prefix) {
    return reply.rfind(prefix, 0) == 0;
}

int RelationsNamed(TwoCoreRig& rig, std::string_view name) {
    auto tables = rig.core(0).catalog().ListTables();
    EXPECT_TRUE(tables.ok()) << tables.status().message();
    int rows = 0;
    if (tables.ok()) {
        for (const catalog::SysObjectRow& row : tables.value()) {
            rows += catalog::NameView(row.name) == name ? 1 : 0;
        }
    }
    return rows;
}

int NamespacesNamed(TwoCoreRig& rig, std::string_view name) {
    auto spaces = rig.core(0).catalog().ListNamespaces();
    EXPECT_TRUE(spaces.ok()) << spaces.status().message();
    int rows = 0;
    if (spaces.ok()) {
        for (const catalog::SysObjectRow& row : spaces.value()) {
            rows += catalog::NameView(row.name) == name ? 1 : 0;
        }
    }
    return rows;
}

TEST(CatalogNameRigTest, ACreateOnOneCoreSeesAnotherCoresUncommittedCreateOfTheName) {
    // The work order's transactional cell: core 0 creates `t` inside an open
    // transaction, and core 1's create of `t` is refused - `EXISTS`, the
    // duplicate check's own answer - rather than admitted beside it.
    auto rig = OpenRig();
    ASSERT_NE(rig, nullptr);
    CommandDispatcher& d0 = rig->core(0).dispatcher();
    CommandDispatcher& d1 = rig->core(1).dispatcher();

    Session ddl;
    ASSERT_TRUE(StartsWith(d0.Dispatch("BEGIN", &ddl).response, "BEGIN"));
    const std::string made = d0.Dispatch("CREATE TABLE t (id int64, v int64)", &ddl).response;
    ASSERT_TRUE(StartsWith(made, "CREATED")) << made;

    const std::string second = d1.Dispatch("CREATE TABLE t (id int64, w int64)").response;
    EXPECT_TRUE(StartsWith(second, "EXISTS oid=")) << second;

    ASSERT_TRUE(StartsWith(d0.Dispatch("COMMIT", &ddl).response, "COMMIT"));
    EXPECT_EQ(RelationsNamed(*rig, "t"), 1);
}

TEST(CatalogNameRigTest, ACreateOnOneCoreIsRefusedWhileAnotherCoresDropOfTheNameIsOpen) {
    // Red at `4d1e970`: core 1 answered `CREATED`, and the rollback below
    // left two relations named `t`.
    //
    // **Mutation**: drop the pending-drop arm of `Catalog::CheckNameFree` -
    // this cell, the rename's and the namespace's each fail, 3 runs in 3.
    auto rig = OpenRig();
    ASSERT_NE(rig, nullptr);
    CommandDispatcher& d0 = rig->core(0).dispatcher();
    CommandDispatcher& d1 = rig->core(1).dispatcher();
    ASSERT_TRUE(StartsWith(d0.Dispatch("CREATE TABLE t (id int64, v int64)").response, "CREATED"));

    Session ddl;
    ASSERT_TRUE(StartsWith(d0.Dispatch("BEGIN", &ddl).response, "BEGIN"));
    const std::string dropped = d0.Dispatch("DROP TABLE t", &ddl).response;
    ASSERT_TRUE(StartsWith(dropped, "DROPPED TABLE")) << dropped;

    const std::string second = d1.Dispatch("CREATE TABLE t (id int64, w int64)").response;
    EXPECT_TRUE(StartsWith(second, "ERR")) << second;
    EXPECT_NE(second.find("being dropped"), std::string::npos) << second;

    ASSERT_TRUE(StartsWith(d0.Dispatch("ROLLBACK", &ddl).response, "ROLLBACK"));
    EXPECT_EQ(RelationsNamed(*rig, "t"), 1);
}

TEST(CatalogNameRigTest, ARenameOnOneCoreIsRefusedWhileAnotherCoresDropOfTheNameIsOpen) {
    // `RENAME TO` had no pending-drop test on any core, and it is not
    // transactional - so the rename lands for good and the drop's rollback
    // restores the name beside it. Red at `4d1e970`.
    auto rig = OpenRig();
    ASSERT_NE(rig, nullptr);
    CommandDispatcher& d0 = rig->core(0).dispatcher();
    CommandDispatcher& d1 = rig->core(1).dispatcher();
    ASSERT_TRUE(StartsWith(d0.Dispatch("CREATE TABLE t (id int64, v int64)").response, "CREATED"));
    ASSERT_TRUE(StartsWith(d0.Dispatch("CREATE TABLE u (id int64, v int64)").response, "CREATED"));

    Session ddl;
    ASSERT_TRUE(StartsWith(d0.Dispatch("BEGIN", &ddl).response, "BEGIN"));
    ASSERT_TRUE(StartsWith(d0.Dispatch("DROP TABLE t", &ddl).response, "DROPPED TABLE"));

    const std::string renamed = d1.Dispatch("ALTER TABLE u RENAME TO t").response;
    EXPECT_TRUE(StartsWith(renamed, "ERR")) << renamed;
    EXPECT_NE(renamed.find("being dropped"), std::string::npos) << renamed;

    ASSERT_TRUE(StartsWith(d0.Dispatch("ROLLBACK", &ddl).response, "ROLLBACK"));
    EXPECT_EQ(RelationsNamed(*rig, "t"), 1);
    EXPECT_EQ(RelationsNamed(*rig, "u"), 1);
}

TEST(CatalogNameRigTest, ANamespaceCreateOnOneCoreIsRefusedWhileAnotherCoresDropOfItIsOpen) {
    // `CreateNamespace` carried the comment that owed this check "the moment
    // `CREATE NAMESPACE` becomes a transactional statement two sessions can
    // run at once"; AF-T3 made it one. Red at `4d1e970`.
    auto rig = OpenRig();
    ASSERT_NE(rig, nullptr);
    CommandDispatcher& d0 = rig->core(0).dispatcher();
    CommandDispatcher& d1 = rig->core(1).dispatcher();
    ASSERT_TRUE(StartsWith(d0.Dispatch("CREATE NAMESPACE ledger").response, "CREATED"));

    Session ddl;
    ASSERT_TRUE(StartsWith(d0.Dispatch("BEGIN", &ddl).response, "BEGIN"));
    const std::string dropped = d0.Dispatch("DROP NAMESPACE ledger", &ddl).response;
    ASSERT_TRUE(StartsWith(dropped, "DROPPED NAMESPACE")) << dropped;

    const std::string second = d1.Dispatch("CREATE NAMESPACE ledger").response;
    EXPECT_TRUE(StartsWith(second, "ERR")) << second;
    EXPECT_NE(second.find("being dropped"), std::string::npos) << second;

    ASSERT_TRUE(StartsWith(d0.Dispatch("ROLLBACK", &ddl).response, "ROLLBACK"));
    EXPECT_EQ(NamespacesNamed(*rig, "ledger"), 1);
}

TEST(CatalogNameRigTest, AnIndexCreateOnOneCoreIsRefusedWhileAnotherCoresDropOfItIsOpen) {
    // The index flavour, found by AT-S17's survey: a `DROP INDEX` inside a
    // transaction delete-marks its row, and the unfiltered name check read
    // the mark by *its own core's* in-flight test (DT9), so core 1 saw core
    // 0's open drop as done and took the name on another relation. The
    // rollback cleared the mark: two indexes of one name.
    //
    // **Mutation**: `CheckIndexNameFree` settling a mark through `txn_`'s
    // `IsInFlight` rather than the check view - core 1 answers `CREATED`,
    // 3 runs in 3.
    auto rig = OpenRig();
    ASSERT_NE(rig, nullptr);
    CommandDispatcher& d0 = rig->core(0).dispatcher();
    CommandDispatcher& d1 = rig->core(1).dispatcher();
    ASSERT_TRUE(StartsWith(d0.Dispatch("CREATE TABLE p (id int64, v int64)").response, "CREATED"));
    ASSERT_TRUE(StartsWith(d0.Dispatch("CREATE TABLE q (id int64, v int64)").response, "CREATED"));
    ASSERT_TRUE(StartsWith(d0.Dispatch("CREATE INDEX ix ON p (v)").response, "CREATED INDEX"));

    Session ddl;
    ASSERT_TRUE(StartsWith(d0.Dispatch("BEGIN", &ddl).response, "BEGIN"));
    const std::string dropped = d0.Dispatch("DROP INDEX ix", &ddl).response;
    ASSERT_TRUE(StartsWith(dropped, "DROPPED INDEX")) << dropped;

    const std::string second = d1.Dispatch("CREATE INDEX ix ON q (v)").response;
    EXPECT_TRUE(StartsWith(second, "ERR")) << second;
    EXPECT_NE(second.find("being dropped"), std::string::npos) << second;

    ASSERT_TRUE(StartsWith(d0.Dispatch("ROLLBACK", &ddl).response, "ROLLBACK"));
    auto indexes = rig->core(0).catalog().ListIndexes();
    ASSERT_TRUE(indexes.ok()) << indexes.status().message();
    int named = 0;
    for (const catalog::SysIndexRow& row : indexes.value()) {
        named += catalog::NameView(row.name) == "ix" ? 1 : 0;
    }
    EXPECT_EQ(named, 1);
}

TEST(CatalogNameRigTest, ItsOwnOpenDropAdmitsAnIndexAndRefusesARenameAsNotRetryable) {
    // The two own-transaction cases, which a retry can never clear because
    // the only transaction they wait on is the asker's (AT-S17's review,
    // findings 1 and 2):
    //
    //   - recreating an index inside the transaction that drops it takes
    //     the name since BY-R8 (it was `ALREADY_EXISTS` from AT-S17), never
    //     `TXN_CONFLICT`, and the rollback leaves the dropped index alone;
    //   - renaming onto a name the transaction is dropping is refused
    //     `UNSUPPORTED`: the rename is not undone by the drop's rollback.
    //
    // `DROP TABLE t; CREATE TABLE t` in one transaction stays admitted
    // (`ATransactionMayDropAndRecreateOneNameItself`).
    //
    // **Mutations**: either check ignoring the asker's own id - each half
    // answers `TXN_CONFLICT retryable=1`, 3 runs in 3.
    auto rig = OpenRig();
    ASSERT_NE(rig, nullptr);
    CommandDispatcher& d0 = rig->core(0).dispatcher();
    ASSERT_TRUE(StartsWith(d0.Dispatch("CREATE TABLE t (id int64, v int64)").response, "CREATED"));
    ASSERT_TRUE(StartsWith(d0.Dispatch("CREATE TABLE u (id int64, v int64)").response, "CREATED"));
    ASSERT_TRUE(StartsWith(d0.Dispatch("CREATE INDEX ix ON t (v)").response, "CREATED INDEX"));

    Session ddl;
    ASSERT_TRUE(StartsWith(d0.Dispatch("BEGIN", &ddl).response, "BEGIN"));
    ASSERT_TRUE(StartsWith(d0.Dispatch("DROP INDEX ix", &ddl).response, "DROPPED INDEX"));
    const std::string again = d0.Dispatch("CREATE INDEX ix ON t (v)", &ddl).response;
    EXPECT_TRUE(StartsWith(again, "CREATED INDEX")) << again;
    ASSERT_TRUE(StartsWith(d0.Dispatch("ROLLBACK", &ddl).response, "ROLLBACK"));
    auto indexes = rig->core(0).catalog().ListIndexes();
    ASSERT_TRUE(indexes.ok()) << indexes.status().message();
    int named = 0;
    for (const catalog::SysIndexRow& row : indexes.value()) {
        named += catalog::NameView(row.name) == "ix" ? 1 : 0;
    }
    EXPECT_EQ(named, 1);

    ASSERT_TRUE(StartsWith(d0.Dispatch("BEGIN", &ddl).response, "BEGIN"));
    ASSERT_TRUE(StartsWith(d0.Dispatch("DROP TABLE t", &ddl).response, "DROPPED TABLE"));
    const std::string renamed = d0.Dispatch("ALTER TABLE u RENAME TO t", &ddl).response;
    EXPECT_TRUE(StartsWith(renamed, "ERR UNSUPPORTED retryable=0")) << renamed;
    ASSERT_TRUE(StartsWith(d0.Dispatch("ROLLBACK", &ddl).response, "ROLLBACK"));
    EXPECT_EQ(RelationsNamed(*rig, "t"), 1);
    EXPECT_EQ(RelationsNamed(*rig, "u"), 1);
}

TEST(CatalogNameRigTest, ANamespaceDropOnOneCoreIsRefusedWhileAnotherCoresDropOfItsLastRelationIsOpen) {
    // AT-S17b's other flavour. Core 0 drops `ledger.t` inside a transaction
    // and leaves it open; core 1 drops `ledger`. The RESTRICT check read
    // `sys.tables` unfiltered, where core 0's delete-mark was settled by
    // *core 1's* in-flight test (DT9, core-local until AX-S2) - so it saw
    // core 0's open drop as done, dropped the namespace, and core 0's
    // rollback put `t` back into it. It reads `sys.objects` since, through the instance check view:
    // the undecided retype counts, and the drop is refused retryable.
    //
    // **Mutation**: `CheckNamespaceEmpty` ignoring an undecided relation
    // tombstone - killed 3/3.
    auto rig = OpenRig();
    ASSERT_NE(rig, nullptr);
    CommandDispatcher& d0 = rig->core(0).dispatcher();
    CommandDispatcher& d1 = rig->core(1).dispatcher();
    ASSERT_TRUE(StartsWith(d0.Dispatch("CREATE NAMESPACE ledger").response, "CREATED"));
    ASSERT_TRUE(StartsWith(d0.Dispatch("CREATE TABLE ledger.t (id int64, v int64) BTREE").response,
                           "CREATED"));

    Session ddl;
    ASSERT_TRUE(StartsWith(d0.Dispatch("BEGIN", &ddl).response, "BEGIN"));
    const std::string dropped = d0.Dispatch("DROP TABLE ledger.t", &ddl).response;
    ASSERT_TRUE(StartsWith(dropped, "DROPPED")) << dropped;

    const std::string restrict = d1.Dispatch("DROP NAMESPACE ledger").response;
    EXPECT_TRUE(StartsWith(restrict, "ERR")) << restrict;
    EXPECT_NE(restrict.find("still in it"), std::string::npos) << restrict;

    ASSERT_TRUE(StartsWith(d0.Dispatch("ROLLBACK", &ddl).response, "ROLLBACK"));
    EXPECT_EQ(NamespacesNamed(*rig, "ledger"), 1) << "t came back into a dropped namespace";
    EXPECT_EQ(RelationsNamed(*rig, "t"), 1);
}

TEST(CatalogNameRigTest, ACreateOnOneCoreIsRefusedIntoAnotherCoresUncommittedNamespace) {
    // Core 0 creates `ledger` inside an open transaction; core 1, with no
    // DDL of its own open, resolves `ledger.t` unfiltered and is handed the
    // uncommitted namespace's oid. `CheckNamespaceLive` took any live row as
    // live, so the create landed, and core 0's rollback left `t` in a
    // namespace that never existed. Red before the undecided-create arm.
    //
    // Since the open-DDL count is the instance's, core 1 resolves under a
    // view and the uncommitted namespace is simply not there - the answer
    // a `SELECT` gives too. The undecided-create arm's `TXN_CONFLICT`
    // stays behind it as a second defence.
    auto rig = OpenRig();
    ASSERT_NE(rig, nullptr);
    CommandDispatcher& d0 = rig->core(0).dispatcher();
    CommandDispatcher& d1 = rig->core(1).dispatcher();

    Session ddl;
    ASSERT_TRUE(StartsWith(d0.Dispatch("BEGIN", &ddl).response, "BEGIN"));
    const std::string made = d0.Dispatch("CREATE NAMESPACE ledger", &ddl).response;
    ASSERT_TRUE(StartsWith(made, "CREATED")) << made;

    const std::string t = d1.Dispatch("CREATE TABLE ledger.t (id int64, v int64) BTREE").response;
    EXPECT_TRUE(StartsWith(t, "ERR no namespace named 'ledger'")) << t;

    ASSERT_TRUE(StartsWith(d0.Dispatch("ROLLBACK", &ddl).response, "ROLLBACK"));
    EXPECT_EQ(NamespacesNamed(*rig, "ledger"), 0);
    EXPECT_EQ(RelationsNamed(*rig, "t"), 0) << "t was left in a rolled-back namespace";
}

// **An uncommitted `CREATE TABLE` is invisible to another core**
// (`ddl-transactional.md` property B). Red before the open-DDL count was the
// instance's: core 1 saw no DDL open in its own set, resolved unfiltered,
// bound `t`, and an autocommit INSERT into it answered `INSERTED` - a
// committed row that core 0's rollback then took away with the relation.
TEST(CatalogNameRigTest, AnUncommittedCreateIsInvisibleToAnotherCoreUntilItCommits) {
    auto rig = OpenRig();
    ASSERT_NE(rig, nullptr);
    CommandDispatcher& d0 = rig->core(0).dispatcher();
    CommandDispatcher& d1 = rig->core(1).dispatcher();
    Session ddl;
    ASSERT_TRUE(StartsWith(d0.Dispatch("BEGIN", &ddl).response, "BEGIN"));
    ASSERT_TRUE(StartsWith(d0.Dispatch("CREATE TABLE t (id int64, v int64)", &ddl).response,
                           "CREATED"));

    EXPECT_EQ(d1.Dispatch("SELECT * FROM t").response, "ERR no relation named 't' (byte 14)");
    const std::string insert = d1.Dispatch("INSERT INTO t VALUES (5)").response;
    EXPECT_EQ(insert, "ERR no relation named 't' (byte 12)");
    Session reader;
    ASSERT_TRUE(StartsWith(d1.Dispatch("BEGIN", &reader).response, "BEGIN"));
    EXPECT_EQ(d1.Dispatch("SELECT * FROM t", &reader).response,
              "ERR no relation named 't' (byte 14)");
    ASSERT_TRUE(StartsWith(d1.Dispatch("ROLLBACK", &reader).response, "ROLLBACK"));
    // The creating core still sees its own relation.
    EXPECT_EQ(d0.Dispatch("SELECT * FROM t", &ddl).response, "id,v");

    ASSERT_TRUE(StartsWith(d0.Dispatch("COMMIT", &ddl).response, "COMMIT"));
    EXPECT_EQ(d1.Dispatch("SELECT * FROM t").response, "id,v");
}

TEST(CatalogNameRigTest, ACreateOpenedBetweenAnotherCoresCheckAndLookupIsNotBound) {
    // **The window the generation closes.** Core 1 reads no DDL open and
    // takes the unfiltered path; core 0's `CREATE TABLE t` opens and writes
    // its row before core 1's lookup runs. Without the re-check the lookup
    // finds `t` and the SELECT reads a relation the rollback below removes.
    // A SELECT because nothing else stands behind it: a write meets the
    // schema check at its first write instead.
    auto rig = OpenRig();
    ASSERT_NE(rig, nullptr);
    CommandDispatcher& d0 = rig->core(0).dispatcher();
    CommandDispatcher& d1 = rig->core(1).dispatcher();
    Session ddl;
    bool fired = false;
    d1.SetAfterViewForTest([&] {
        if (fired) return;
        fired = true;
        ASSERT_TRUE(StartsWith(d0.Dispatch("BEGIN", &ddl).response, "BEGIN"));
        ASSERT_TRUE(StartsWith(d0.Dispatch("CREATE TABLE t (id int64, v int64)", &ddl).response,
                               "CREATED"));
    });
    const std::string read = d1.Dispatch("SELECT * FROM t").response;
    d1.SetAfterViewForTest(nullptr);
    ASSERT_TRUE(fired);
    EXPECT_EQ(read, "ERR no relation named 't' (byte 14)");
    const std::string insert = d1.Dispatch("INSERT INTO t VALUES (5)").response;
    EXPECT_EQ(insert, "ERR no relation named 't' (byte 12)");

    ASSERT_TRUE(StartsWith(d0.Dispatch("ROLLBACK", &ddl).response, "ROLLBACK"));
    EXPECT_EQ(RelationsNamed(*rig, "t"), 0);
}

TEST(CatalogNameRigTest, AWritesSubqueryDoesNotBindAnotherCoresUncommittedRelation) {
    // A write's `WHERE` compiled its subqueries with no view, so `u` bound
    // while its create was open and the DELETE answered `DELETED 0`.
    auto rig = OpenRig();
    ASSERT_NE(rig, nullptr);
    CommandDispatcher& d0 = rig->core(0).dispatcher();
    CommandDispatcher& d1 = rig->core(1).dispatcher();
    ASSERT_TRUE(StartsWith(d0.Dispatch("CREATE TABLE t (id int64, v int64)").response, "CREATED"));
    Session ddl;
    ASSERT_TRUE(StartsWith(d0.Dispatch("BEGIN", &ddl).response, "BEGIN"));
    ASSERT_TRUE(StartsWith(d0.Dispatch("CREATE TABLE u (id int64, w int64)", &ddl).response,
                           "CREATED"));

    const std::string deleted =
        d1.Dispatch("DELETE FROM t WHERE EXISTS (SELECT id FROM u WHERE u.w = t.v)").response;
    EXPECT_EQ(deleted, "ERR no relation named 'u' (byte 43)") << deleted;
    const std::string updated =
        d1.Dispatch("UPDATE t SET v = 1 WHERE EXISTS (SELECT id FROM u WHERE u.w = t.v)").response;
    EXPECT_EQ(updated, "ERR no relation named 'u' (byte 48)") << updated;

    ASSERT_TRUE(StartsWith(d0.Dispatch("ROLLBACK", &ddl).response, "ROLLBACK"));
}

TEST(CatalogNameRigTest, ARolledBackCreateWasNeverVisibleToAnotherCore) {
    auto rig = OpenRig();
    ASSERT_NE(rig, nullptr);
    CommandDispatcher& d0 = rig->core(0).dispatcher();
    CommandDispatcher& d1 = rig->core(1).dispatcher();
    Session ddl;
    ASSERT_TRUE(StartsWith(d0.Dispatch("BEGIN", &ddl).response, "BEGIN"));
    ASSERT_TRUE(StartsWith(d0.Dispatch("CREATE TABLE t (id int64, v int64)", &ddl).response,
                           "CREATED"));
    const std::string insert = d1.Dispatch("INSERT INTO t VALUES (5)").response;
    EXPECT_EQ(insert, "ERR no relation named 't' (byte 12)");

    ASSERT_TRUE(StartsWith(d0.Dispatch("ROLLBACK", &ddl).response, "ROLLBACK"));
    EXPECT_EQ(d1.Dispatch("SELECT * FROM t").response, "ERR no relation named 't' (byte 14)");
    EXPECT_EQ(RelationsNamed(*rig, "t"), 0);
}

// ---- `names-resolved-with-no-view.md`'s routes ------------------------------

TEST(CatalogNameRigTest, ADropIndexDoesNotFindAnotherCoresUncommittedIndex) {
    // `IndexByName` read with no view, so core 1's drop found `ix` and
    // asked for `t`'s `X`. The open create holds it, so the drop waited out
    // the fault net and answered `TXN_CONFLICT` about an index it cannot see,
    // where the name does not resolve. Red so with the views removed.
    auto rig = OpenRig();
    ASSERT_NE(rig, nullptr);
    CommandDispatcher& d0 = rig->core(0).dispatcher();
    CommandDispatcher& d1 = rig->core(1).dispatcher();
    ASSERT_TRUE(StartsWith(d0.Dispatch("CREATE TABLE t (id int64, v int64)").response, "CREATED"));
    Session ddl;
    ASSERT_TRUE(StartsWith(d0.Dispatch("BEGIN", &ddl).response, "BEGIN"));
    ASSERT_TRUE(
        StartsWith(d0.Dispatch("CREATE INDEX ix ON t (v)", &ddl).response, "CREATED INDEX"));

    const std::string dropped = d1.Dispatch("DROP INDEX ix").response;
    EXPECT_NE(dropped.find("no index named 'ix'"), std::string::npos) << dropped;

    ASSERT_TRUE(StartsWith(d0.Dispatch("COMMIT", &ddl).response, "COMMIT"));
    EXPECT_TRUE(IndexByName(rig->core(0).catalog(), "ix").ok()) << "the drop took the index";
}

TEST(CatalogNameRigTest, ACabinIsNotCreatedOnAnotherCoresUncommittedRelation) {
    // `CREATE CABIN` resolved unfiltered with no transaction: its row named
    // `t`'s oid, and outlived the rollback that removed `t`.
    auto rig = OpenRig();
    ASSERT_NE(rig, nullptr);
    CommandDispatcher& d0 = rig->core(0).dispatcher();
    CommandDispatcher& d1 = rig->core(1).dispatcher();
    Session ddl;
    ASSERT_TRUE(StartsWith(d0.Dispatch("BEGIN", &ddl).response, "BEGIN"));
    ASSERT_TRUE(StartsWith(d0.Dispatch("CREATE TABLE t (id int64, v int64)", &ddl).response,
                           "CREATED"));

    const std::string made = d1.Dispatch("CREATE CABIN ON t(v)").response;
    EXPECT_NE(made.find("no relation named 't'"), std::string::npos) << made;
    // Committed now, so not even the creating session's own relation.
    const std::string own = d0.Dispatch("CREATE CABIN ON t(v)", &ddl).response;
    EXPECT_NE(own.find("no relation named 't'"), std::string::npos) << own;

    ASSERT_TRUE(StartsWith(d0.Dispatch("ROLLBACK", &ddl).response, "ROLLBACK"));
    auto cabins = rig->core(0).catalog().ListCabins();
    ASSERT_TRUE(cabins.ok()) << cabins.status().message();
    EXPECT_TRUE(cabins.value().empty()) << "a sys.cabins row names a rolled-back relation";
}

TEST(CatalogNameRigTest, ALoadBindDoesNotResolveAnotherCoresUncommittedRelation) {
    // `C_LOAD_BEGIN`'s bind (`KwpLoadServer::HandleLoadBegin`) resolved
    // unfiltered and answered READY for a relation the session cannot see.
    auto rig = OpenRig();
    ASSERT_NE(rig, nullptr);
    CommandDispatcher& d0 = rig->core(0).dispatcher();
    CommandDispatcher& d1 = rig->core(1).dispatcher();
    Session ddl;
    ASSERT_TRUE(StartsWith(d0.Dispatch("BEGIN", &ddl).response, "BEGIN"));
    ASSERT_TRUE(StartsWith(d0.Dispatch("CREATE TABLE t (id int64, v int64)", &ddl).response,
                           "CREATED"));

    Session loader;
    EXPECT_EQ(d1.ResolveRelationName(loader, "", "t").status().code(), StatusCode::kNotFound);
    EXPECT_TRUE(d0.ResolveRelationName(ddl, "", "t").ok()) << "the creator sees its own relation";

    ASSERT_TRUE(StartsWith(d0.Dispatch("COMMIT", &ddl).response, "COMMIT"));
    EXPECT_TRUE(d1.ResolveRelationName(loader, "", "t").ok());
}

TEST(CatalogNameRigTest, AStatementHeadThatRevalidatedBeforeARollbackDoesNotBindItsRelation) {
    // **The cache window.** Core 1 fills its cache with `t` while core 0's
    // create is open (the duplicate check reads unfiltered). Its next
    // statement head reads the schema word; core 0's rollback then moves the
    // word and uncounts. Read after the head, the count says no DDL is open,
    // and the fast path hit the cached oid the rollback removed.
    auto rig = OpenRig();
    ASSERT_NE(rig, nullptr);
    CommandDispatcher& d0 = rig->core(0).dispatcher();
    CommandDispatcher& d1 = rig->core(1).dispatcher();
    Session ddl;
    ASSERT_TRUE(StartsWith(d0.Dispatch("BEGIN", &ddl).response, "BEGIN"));
    ASSERT_TRUE(StartsWith(d0.Dispatch("CREATE TABLE t (id int64, v int64)", &ddl).response,
                           "CREATED"));
    ASSERT_TRUE(StartsWith(d1.Dispatch("CREATE TABLE t (id int64, w int64)").response, "EXISTS"));

    bool fired = false;
    d1.SetEpochSeamForTest(CommandDispatcher::EpochSeam::kAfterRead, [&] {
        if (fired) return;
        fired = true;
        ASSERT_TRUE(StartsWith(d0.Dispatch("ROLLBACK", &ddl).response, "ROLLBACK"));
    });
    const std::string read = d1.Dispatch("SELECT * FROM t").response;
    d1.SetEpochSeamForTest(CommandDispatcher::EpochSeam::kAfterRead, nullptr);
    ASSERT_TRUE(fired);
    EXPECT_EQ(read, "ERR no relation named 't' (byte 14)");
    EXPECT_EQ(RelationsNamed(*rig, "t"), 0);
}

// **A DDL that opens and closes after the head** (EX-S2, KG-072). Core 1
// holds `t` in its cache from an earlier statement. Its next statement
// passes its head - the schema word read, no DDL open - and core 0 then
// drops `t` and creates `t` again, both autocommit, so both of the head's
// readings and the later one say no DDL is open and the fast path serves
// the cached oid of the relation that is gone.
//
// **A read binds the relation as it stood at its head and reads it under a
// view minted after the drop**: the dropped relation through its own memo,
// its rows as of the drop (nothing writes a dropped oid), on pages the
// reclaim leaves alone while a statement that could have bound them runs
// (the statement epoch; read in `drop-table.md`, not driven here - no
// reclaim runs inside the seam). Over one relation that equals the answer
// of a statement that ran before the drop. **Over two it is the answer of
// no serial order**, and that cell is disabled with its bug file. **A write
// is refused**: its first intention asks
// whether the memo is still the instance's, and it is not, so nothing is
// written to the relation that is gone and the client's retry binds the
// one that has the name.
//
// The read cell pins what is; a `ViewFor` that asked
// `Catalog::MemoIsCurrent` would answer the new relation or a refusal
// instead, and it would move.
struct RecreatedUnderAStatement {
    std::string reply;       // the statement driven through the window
    std::string next_read;   // `SELECT v FROM t` by the same core afterwards
    std::string row_two;     // `SELECT v FROM t WHERE id = 2` afterwards
};
RecreatedUnderAStatement DriveThroughADropAndACreate(const std::string& statement) {
    RecreatedUnderAStatement out;
    auto rig = OpenRig();
    if (rig == nullptr) return out;
    CommandDispatcher& d0 = rig->core(0).dispatcher();
    CommandDispatcher& d1 = rig->core(1).dispatcher();
    EXPECT_TRUE(StartsWith(d0.Dispatch("CREATE TABLE t (id int64, v int64)").response, "CREATED"));
    EXPECT_TRUE(StartsWith(d0.Dispatch("INSERT INTO t VALUES (1, 10)").response, "INSERTED"));
    EXPECT_TRUE(StartsWith(d0.Dispatch("CREATE TABLE u (id int64, w int64)").response, "CREATED"));
    EXPECT_TRUE(StartsWith(d0.Dispatch("INSERT INTO u VALUES (1, 100)").response, "INSERTED"));
    EXPECT_EQ(d1.Dispatch("SELECT v FROM t WHERE id = 1").response, "v\\n10")
        << "core 1 never cached the name";
    EXPECT_EQ(d1.Dispatch("SELECT w FROM u WHERE id = 1").response, "w\\n100");

    bool fired = false;
    d1.SetEpochSeamForTest(CommandDispatcher::EpochSeam::kAfterRead, [&] {
        if (fired) return;
        fired = true;
        EXPECT_TRUE(StartsWith(d0.Dispatch("DROP TABLE t").response, "DROPPED"));
        EXPECT_TRUE(
            StartsWith(d0.Dispatch("CREATE TABLE t (id int64, v int64)").response, "CREATED"));
        EXPECT_TRUE(StartsWith(d0.Dispatch("INSERT INTO t VALUES (1, 20)").response, "INSERTED"));
        // A commit after the drop, to a relation the statement may also read.
        EXPECT_EQ(d0.Dispatch("UPDATE u SET w = 200 WHERE id = 1").response, "UPDATED 1");
    });
    out.reply = d1.Dispatch(statement).response;
    d1.SetEpochSeamForTest(CommandDispatcher::EpochSeam::kAfterRead, nullptr);
    EXPECT_TRUE(fired) << "the seam never ran; the cell tested nothing";
    out.next_read = d1.Dispatch("SELECT v FROM t WHERE id = 1").response;
    out.row_two = d1.Dispatch("SELECT v FROM t WHERE id = 2").response;
    return out;
}

TEST(CatalogNameRigTest, AReadWhoseNameWasDroppedAndCreatedAgainAfterItsHeadAnswersAsBeforeTheDrop) {
    const auto ran = DriveThroughADropAndACreate("SELECT v FROM t WHERE id = 1");
    EXPECT_EQ(ran.reply, "v\\n10") << "the relation as it stood at the statement's head";
    EXPECT_EQ(ran.next_read, "v\\n20") << "the next statement binds the relation that has the name";
}

// **Two relations**: the dropped name joined with a relation written after
// the drop. The statement's view is minted after its head (`SnapshotFor`),
// so after everything the seam committed: it reads `u` as of after the drop
// and `t` through the memo from before it. `10|200` is the answer of no
// serial order - `10,100` is before the drop, `20,200` after it.
//
// **Disabled: it is red.** On `wf-ex` over `ce82d7090` the statement answers
// `t.v,u.w\\n10,200` (`docs/inflight/bugs/a-join-over-a-name-dropped-after-its-head-reads-two-catalogs.md`).
// Run it with `--gtest_also_run_disabled_tests`; the cure enables it.
TEST(CatalogNameRigTest,
     DISABLED_AJoinOverADroppedNameAndARelationWrittenAfterTheDropAnswersNoMixedRow) {
    const auto ran =
        DriveThroughADropAndACreate("SELECT t.v, u.w FROM t JOIN u ON u.id = t.id WHERE t.id = 1");
    RecordProperty("answer", ran.reply);
    const bool before = ran.reply.find("10,100") != std::string::npos;
    const bool after = ran.reply.find("20,200") != std::string::npos;
    EXPECT_TRUE(before || after || StartsWith(ran.reply, "ERR "))
        << "old t beside new u, the answer of no serial order: " << ran.reply;
}

// **Mutation**: the first intention's `MemoIsCurrent` check removed - the
// row is acknowledged into the dropped relation. The reply is what catches
// it: `row_two` reads the relation that now has the name, which holds no
// such row either way.
TEST(CatalogNameRigTest, AWriteWhoseNameWasDroppedAndCreatedAgainAfterItsHeadIsRefusedAndWritesNothing) {
    const auto ran = DriveThroughADropAndACreate("INSERT INTO t VALUES (2, 30)");
    EXPECT_TRUE(StartsWith(ran.reply, "ERR TXN_CONFLICT retryable=1 relation oid")) << ran.reply;
    EXPECT_EQ(ran.next_read, "v\\n20");
    EXPECT_EQ(ran.row_two, "v") << "the refused row reached the relation the name now means";
}

}  // namespace
}  // namespace kds::server
