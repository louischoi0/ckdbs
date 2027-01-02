#include "file_rig_crash.hpp"

#include <algorithm>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "kds/base/current_core.hpp"
#include "kds/wal/payload.hpp"
#include "kds/wal/record.hpp"

// **A row write whose records are packed, cut at every record** (GA-S2,
// `instructions/v3.6.0/workorder-ga-fixed-length-row-in-the-log.md`): an
// insert, an update and a rollback each log their row records and undo
// appends packed (kinds 38 to 41, and an update's one record 43,
// `WalManager::AppendRow`), and a log cut
// after any one of them mounts through production's recovery with the row
// the statement's commit decides - never a half of it, never a refusal. Each
// cell asserts the packed kinds it is about are among the records it cuts,
// so a writer that stopped packing fails the cell instead of passing it on
// the row kinds.

namespace kds::server {
namespace {

using crash_rig::CutEverywhere;
using crash_rig::Ids;
using crash_rig::Ok;
using crash_rig::OpenFileRig;
using crash_rig::ReadSegment;
using crash_rig::Segment;
using crash_rig::TempDir;

// Long enough to spill out of a 16-byte inline cell.
const std::string kLong(100, 'x');

// The kinds of the records `after`'s log holds past `before`'s.
std::vector<wal::RecordType> KindsLogged(const std::filesystem::path& before,
                                         const std::filesystem::path& after) {
    const std::optional<Segment> head = ReadSegment(before / "wal");
    const std::optional<Segment> seg = ReadSegment(after / "wal");
    if (!head.has_value() || !seg.has_value()) return {};
    return std::vector<wal::RecordType>(
        seg->types.begin() + static_cast<std::ptrdiff_t>(head->starts.size()), seg->types.end());
}

std::size_t Count(const std::vector<wal::RecordType>& kinds, wal::RecordType kind) {
    return static_cast<std::size_t>(std::count(kinds.begin(), kinds.end(), kind));
}

// No row record and no undo append of the statement was logged as its row
// kind: every one packed.
void ExpectEveryRowRecordPacked(const std::vector<wal::RecordType>& kinds) {
    for (const wal::RecordType kind : kinds) {
        EXPECT_EQ(wal::PackedRowKindOf(kind), wal::RecordType::kInvalid)
            << wal::RecordTypeName(kind) << " was logged unpacked";
    }
}

// `t (id, s varchar(16) NULL, n)`, rows 5 (a short value) and 9 (a spilled
// one), on a btree or a heap.
void Load(CommandDispatcher& d, bool heap) {
    Ok(d, std::string("CREATE TABLE t (id int64, s varchar(16) NULL, n int64) ") +
              (heap ? "HEAP" : "BTREE"));
    Ok(d, "INSERT INTO t VALUES (5, 'five', 1)");
    Ok(d, "INSERT INTO t VALUES (9, '" + kLong + "', 1)");
}

std::string Row(Expeditor& db, std::uint64_t tuple_key) {
    return db.dispatcher()
        .Dispatch("SELECT s, n FROM t WHERE id = " + std::to_string(tuple_key))
        .response;
}

bool Holds(const std::string& reply, const std::string& text) {
    return reply.find(text) != std::string::npos;
}

class PackedRowCrashTest : public ::testing::TestWithParam<bool> {
protected:
    bool heap() const { return GetParam(); }
    wal::RecordType packed_insert() const {
        return heap() ? wal::RecordType::kPackedHeapInsert : wal::RecordType::kPackedBtreeInsert;
    }
};

TEST_P(PackedRowCrashTest, AnInsertCutAtEveryRecordMountsWithTheRowWholeOrWithoutIt) {
    // A short value, a NULL and a spilled one: three statements, each cut.
    const std::string values[] = {"(7, 'seven', 2)", "(7, NULL, 2)", "(7, '" + kLong + "', 2)"};
    const std::string expect[] = {"seven,2", "NULL,2", kLong + ",2"};
    for (std::size_t i = 0; i < std::size(values); ++i) {
        TempDir before;
        TempDir after;
        {
            auto rig = OpenFileRig();
            ASSERT_NE(rig, nullptr);
            CurrentCoreGuard as(0);
            CommandDispatcher& d = rig->core(0).dispatcher();
            Load(d, heap());
            ASSERT_TRUE(rig->Snapshot(before.path).ok());
            Ok(d, "INSERT INTO t VALUES " + values[i]);
            ASSERT_TRUE(rig->Snapshot(after.path).ok());
        }
        const std::vector<wal::RecordType> kinds = KindsLogged(before.path, after.path);
        EXPECT_EQ(Count(kinds, packed_insert()), 1u) << values[i];
        EXPECT_GE(Count(kinds, wal::RecordType::kPackedUndoWrite), 1u) << values[i];
        ExpectEveryRowRecordPacked(kinds);
        CutEverywhere(before.path, after.path,
                      [&](Expeditor& db, bool committed, const std::string& where) {
                          CurrentCoreGuard as(0);
                          const std::vector<std::uint64_t> ids =
                              Ids(db.dispatcher(), "SELECT id FROM t ORDER BY id");
                          EXPECT_EQ(ids, committed ? (std::vector<std::uint64_t>{5, 7, 9})
                                                   : (std::vector<std::uint64_t>{5, 9}))
                              << where;
                          if (committed) {
                              EXPECT_TRUE(Holds(Row(db, 7), expect[i])) << where << ": " << Row(db, 7);
                          }
                          EXPECT_TRUE(Holds(Row(db, 5), "five,1")) << where;
                          EXPECT_TRUE(Holds(Row(db, 9), kLong + ",1")) << where;
                          // A loser the mount did not take back would still
                          // hold key 7: the key is free, or the row is the
                          // committed one's to write.
                          Ok(db.dispatcher(), committed ? "UPDATE t SET n = 99 WHERE id = 7"
                                                        : "INSERT INTO t VALUES (7, 'z', 99)");
                          EXPECT_TRUE(Holds(Row(db, 7), ",99")) << where << ": " << Row(db, 7);
                      });
        if (HasFatalFailure()) return;
    }
}

TEST_P(PackedRowCrashTest, AnUpdateCutAtEveryRecordMountsWithTheOldRowOrTheNew) {
    // A counter alone, a value that spills, a spilled value brought inline,
    // and a value set NULL.
    struct Case {
        std::uint64_t id;
        std::string set;
        std::string old_row;
        std::string new_row;
    };
    const Case cases[] = {
        {5, "n = n + 1", "five,1", "five,2"},
        {5, "s = '" + kLong + "', n = 3", "five,1", kLong + ",3"},
        {9, "s = 'nine'", kLong + ",1", "nine,1"},
        {9, "s = NULL, n = 4", kLong + ",1", "NULL,4"},
    };
    for (const Case& c : cases) {
        TempDir before;
        TempDir after;
        {
            auto rig = OpenFileRig();
            ASSERT_NE(rig, nullptr);
            CurrentCoreGuard as(0);
            CommandDispatcher& d = rig->core(0).dispatcher();
            Load(d, heap());
            ASSERT_TRUE(rig->Snapshot(before.path).ok());
            Ok(d, "UPDATE t SET " + c.set + " WHERE id = " + std::to_string(c.id));
            ASSERT_TRUE(rig->Snapshot(after.path).ok());
        }
        const std::vector<wal::RecordType> kinds = KindsLogged(before.path, after.path);
        // One record for the update's undo append and its row (WAL-AE-001):
        // no HEAP_OVERWRITE, and an UNDO_WRITE only for a spilled value's
        // var-heap append.
        EXPECT_EQ(Count(kinds, wal::RecordType::kPackedUpdateRow), 1u) << c.set;
        EXPECT_EQ(Count(kinds, wal::RecordType::kPackedHeapOverwrite), 0u) << c.set;
        ExpectEveryRowRecordPacked(kinds);
        CutEverywhere(before.path, after.path,
                      [&](Expeditor& db, bool committed, const std::string& where) {
                          CurrentCoreGuard as(0);
                          const std::string row = Row(db, c.id);
                          EXPECT_TRUE(Holds(row, committed ? c.new_row : c.old_row))
                              << c.set << ", " << where << ": " << row;
                          if (committed) {
                              EXPECT_FALSE(Holds(row, c.old_row)) << c.set << ", " << where;
                          }
                          const std::uint64_t other = c.id == 5 ? 9 : 5;
                          EXPECT_TRUE(Holds(Row(db, other), other == 5 ? "five,1" : kLong + ",1"))
                              << where;
                          // The row is the live version's to write again: a
                          // loser left standing would hold it.
                          Ok(db.dispatcher(),
                             "UPDATE t SET n = 99 WHERE id = " + std::to_string(c.id));
                          EXPECT_TRUE(Holds(Row(db, c.id), ",99")) << where << ": " << Row(db, c.id);
                      });
        if (HasFatalFailure()) return;
    }
}

TEST_P(PackedRowCrashTest, ARollbackCutAtEveryRecordMountsWithTheRowsAsTheyWere) {
    TempDir before;
    TempDir after;
    {
        auto rig = OpenFileRig();
        ASSERT_NE(rig, nullptr);
        CurrentCoreGuard as(0);
        CommandDispatcher& d = rig->core(0).dispatcher();
        Load(d, heap());
        ASSERT_TRUE(rig->Snapshot(before.path).ok());
        Session s;
        Ok(d, "BEGIN", &s);
        Ok(d, "UPDATE t SET s = '" + kLong + "', n = 2 WHERE id = 5", &s);
        Ok(d, "UPDATE t SET n = 3 WHERE id = 5", &s);
        Ok(d, "UPDATE t SET s = 'short' WHERE id = 9", &s);
        Ok(d, "INSERT INTO t VALUES (7, 'seven', 2)", &s);
        Ok(d, "ROLLBACK", &s);
        ASSERT_TRUE(rig->Snapshot(after.path).ok());
    }
    const std::vector<wal::RecordType> kinds = KindsLogged(before.path, after.path);
    // Three forward updates, each one UPDATE_ROW (WAL-AE-001), and the three
    // compensations that take them back, each a row record of its own; a
    // heap's insert adds its relation's `sys.tables` row, overwritten for
    // the id mark.
    EXPECT_EQ(Count(kinds, wal::RecordType::kPackedUpdateRow), 3u);
    EXPECT_GE(Count(kinds, wal::RecordType::kPackedHeapOverwrite), 3u);
    EXPECT_EQ(Count(kinds, packed_insert()), 1u);
    EXPECT_EQ(Count(kinds, wal::RecordType::kTxnAbort), 1u);
    EXPECT_EQ(Count(kinds, wal::RecordType::kTxnCommit), 0u);
    ExpectEveryRowRecordPacked(kinds);
    CutEverywhere(before.path, after.path,
                  [&](Expeditor& db, bool committed, const std::string& where) {
                      CurrentCoreGuard as(0);
                      EXPECT_FALSE(committed);
                      EXPECT_EQ(Ids(db.dispatcher(), "SELECT id FROM t ORDER BY id"),
                                (std::vector<std::uint64_t>{5, 9}))
                          << where;
                      EXPECT_TRUE(Holds(Row(db, 5), "five,1")) << where << ": " << Row(db, 5);
                      EXPECT_TRUE(Holds(Row(db, 9), kLong + ",1")) << where;
                      // The rows are the live versions' to write again.
                      Ok(db.dispatcher(), "UPDATE t SET n = 8 WHERE id = 5");
                      EXPECT_TRUE(Holds(Row(db, 5), "five,8")) << where;
                  });
}

// A row the transaction inserted and then wrote again: the rollback's last
// record but the abort retires the row that the newer write's undo record
// names (AUDIT_001 18-1). Each history is its own transaction, so that its
// insert's retire is the record before the abort.
TEST_P(PackedRowCrashTest, ARollbackOfAnInsertedThenWrittenRowCutAtEveryRecordMounts) {
    const std::vector<std::string> histories[] = {
        {"INSERT INTO t VALUES (7, 'seven', 2)", "UPDATE t SET n = 3 WHERE id = 7"},
        {"INSERT INTO t VALUES (7, 'seven', 2)", "DELETE FROM t WHERE id = 7"},
    };
    for (const std::vector<std::string>& history : histories) {
        SCOPED_TRACE(history.back());
        TempDir before;
        TempDir after;
        {
            auto rig = OpenFileRig();
            ASSERT_NE(rig, nullptr);
            CurrentCoreGuard as(0);
            CommandDispatcher& d = rig->core(0).dispatcher();
            Load(d, heap());
            ASSERT_TRUE(rig->Snapshot(before.path).ok());
            Session s;
            Ok(d, "BEGIN", &s);
            for (const std::string& sql : history) Ok(d, sql, &s);
            Ok(d, "ROLLBACK", &s);
            ASSERT_TRUE(rig->Snapshot(after.path).ok());
        }
        const std::vector<wal::RecordType> kinds = KindsLogged(before.path, after.path);
        ASSERT_GE(kinds.size(), 2u);
        EXPECT_EQ(kinds[kinds.size() - 1], wal::RecordType::kTxnAbort);
        EXPECT_EQ(kinds[kinds.size() - 2], wal::RecordType::kSlotRetire);
        CutEverywhere(before.path, after.path,
                      [&](Expeditor& db, bool, const std::string& where) {
                          CurrentCoreGuard as(0);
                          EXPECT_EQ(Ids(db.dispatcher(), "SELECT id FROM t ORDER BY id"),
                                    (std::vector<std::uint64_t>{5, 9}))
                              << where;
                          // The key is free again.
                          Ok(db.dispatcher(), "INSERT INTO t VALUES (7, 'z', 99)");
                          EXPECT_TRUE(Holds(Row(db, 7), "z,99")) << where << ": " << Row(db, 7);
                      });
        if (HasFatalFailure()) return;
    }
}

INSTANTIATE_TEST_SUITE_P(BtreeAndHeap, PackedRowCrashTest, ::testing::Bool(),
                         [](const ::testing::TestParamInfo<bool>& info) {
                             return info.param ? "Heap" : "Btree";
                         });

}  // namespace
}  // namespace kds::server
