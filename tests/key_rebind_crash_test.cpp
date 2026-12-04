#include "file_rig_crash.hpp"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "kds/base/current_core.hpp"
#include "kds/catalog/catalog.hpp"
#include "kds/exec/catalog_spills.hpp"
#include "kds/server/expeditor.hpp"
#include "kds/storage/btree/btree.hpp"
#include "kds/storage/heap/heap_page.hpp"
#include "kds/storage/varheap.hpp"
#include "kds/wal/record.hpp"

// **A deleted key named again, crashed** (KEY-AA-001-S2; cell X5 of
// `instructions/v3.6.0/key-aa-001-s1-proof.md` §9, rules IO-6 and IO-8).
//
// An `INSERT` placed over a tombstone on a btree writes the slot twice - the
// delete flag cleared, then the new bytes - and its rollback writes it twice
// back - the tombstone's bytes, then the flag and the deleter. The file-backed
// rig cuts the log after every record of each and mounts through production:
// a cut the insert's commit did not survive leaves the slot the tombstone it
// was - flag, deleter, link and bytes - and its spilled value still live.
//
// What these cells pin, and the mutation each kills:
//
//   - the forward records are the unmark and then the overwrite, both under
//     the inserter's id and both carrying the insert-over record's pointer
//     (the overwrite first: a cut between them leaves the new bytes under a
//     delete flag, which redo then reads as the tombstone's);
//   - the rollback's records are the overwrite, still under the loser, and
//     then the delete mark (the deleter stamped in the first record: a cut
//     between them leaves the deleted row live under a committed writer, or
//     the loser's bytes delete-marked, and nothing names the loser to undo -
//     N-2);
//   - a loser that deleted a key and named it again leaves the first row;
//   - a placement taken back leaves an insert-over record with no write
//     behind it, which recovery's undo meets and counts done.
//
// IO-7's arm - an insert-over record whose key is in no leaf - is the last
// cell here: the driver retires the tombstone a take-back restored while
// its inserter is still in flight (X12).

namespace kds::server {
namespace {

namespace fs = std::filesystem;

using crash_rig::CutEverywhere;
using crash_rig::Mount;
using crash_rig::Ok;
using crash_rig::OpenFileRig;
using crash_rig::ReadSegment;
using crash_rig::Segment;
using crash_rig::TempDir;

// Long enough to spill out of a 16-byte inline cell.
const std::string kOld(100, 'o');
const std::string kNew(100, 'n');

// The slot's whole version state, and the var-heap slots its bytes name.
struct SlotState {
    std::uint64_t trx_id = 0;
    std::uint64_t undo_ptr = 0;
    bool deleted = false;
    std::vector<std::byte> bytes;
    std::vector<exec::SpillRef> spills;
    bool operator==(const SlotState& o) const {
        return trx_id == o.trx_id && undo_ptr == o.undo_ptr && deleted == o.deleted &&
               bytes == o.bytes;
    }
};

const catalog::TableAccess* AccessOf(catalog::Catalog& catalog) {
    auto oid = catalog.FindTableOidByName(::kds::catalog::kNamespacePublic, "t");
    EXPECT_TRUE(oid.ok()) << oid.status().message();
    if (!oid.ok()) return nullptr;
    auto access = catalog.InitTableAccess(oid.value());
    EXPECT_TRUE(access.ok()) << access.status().message();
    return access.ok() ? access.value() : nullptr;
}

std::optional<SlotState> StateOf(storage::PageStore& store, catalog::Catalog& catalog,
                                 std::uint64_t tuple_key) {
    const catalog::TableAccess* access = AccessOf(catalog);
    if (access == nullptr) return std::nullopt;
    auto at = btree::BtreeLookup(store, access->desc_page_id, tuple_key);
    EXPECT_TRUE(at.ok()) << tuple_key << ": " << at.status().message();
    if (!at.ok()) return std::nullopt;
    auto tuple = heap::PageView(at.value().leaf.bytes()).ReadTuple(at.value().slot);
    EXPECT_TRUE(tuple.ok()) << tuple.status().message();
    if (!tuple.ok()) return std::nullopt;
    SlotState out;
    out.trx_id = tuple.value().trx_id;
    out.undo_ptr = tuple.value().undo_ptr;
    out.deleted = tuple.value().deleted;
    out.bytes.assign(tuple.value().payload.begin(), tuple.value().payload.end());
    EXPECT_TRUE(exec::RowSpills(*access, tuple.value().payload, out.spills).ok());
    return out;
}

// Whether every var-heap slot `state`'s bytes name still holds a value.
bool SpillsRead(storage::PageStore& store, const SlotState& state) {
    for (const exec::SpillRef& ref : state.spills) {
        auto page = store.GetForRead(ref.first);
        EXPECT_TRUE(page.ok()) << page.status().message();
        if (!page.ok()) return false;
        if (!varheap::PageRead(page.value().bytes(), ref.second).ok()) return false;
    }
    return true;
}

// `t (id, s varchar(16))` with rows 5 and 9, each with a spilled `s`, and 5
// deleted and committed: the tombstone an `INSERT` of 5 is placed over.
//
// Both cores' `INSERT`s are held to the insert-over path (`SetRetireOnInsert`):
// with no reader behind the delete an `INSERT` would retire the tombstone
// first and place a plain row (S3), and these cells pin the path a reader
// behind the delete forces.
SlotState Load(TwoCoreRig& rig) {
    rig.core(0).dispatcher().SetRetireOnInsert(false);
    rig.core(1).dispatcher().SetRetireOnInsert(false);
    CommandDispatcher& d0 = rig.core(0).dispatcher();
    Ok(d0, "CREATE TABLE t (id int64, s varchar(16)) BTREE");
    Ok(d0, "INSERT INTO t VALUES (5, '" + kOld + "')");
    Ok(d0, "INSERT INTO t VALUES (9, '" + kOld + "')");
    Ok(d0, "DELETE FROM t WHERE id = 5");
    const std::optional<SlotState> tomb = StateOf(rig.store(), rig.core(0).catalog(), 5);
    EXPECT_TRUE(tomb.has_value() && tomb->deleted);
    EXPECT_EQ(tomb.has_value() ? tomb->spills.size() : 0u, 1u)
        << "the row did not spill, so the tombstone's value is untested";
    return tomb.value_or(SlotState{});
}

// The mounted image holds the tombstone of key 5 exactly as `tomb`.
//
// `link` is false where no record of the inserter reached the slot: a
// `DELETE` writes its link unlogged (`wal/redo.cpp`, `CheckUpdateRowPages`'s
// note), so a tombstone redo rebuilt from the delete's records alone carries
// whatever link the row had before, and no reader survives a mount to follow
// it. Once the inserter wrote the slot the link is the insert-over record's
// to put back, and it is compared.
void ExpectTheTombstone(Expeditor& db, const SlotState& tomb, const std::string& where,
                        bool link = true) {
    EXPECT_EQ(crash_rig::Ids(db.dispatcher(), "SELECT id FROM t"),
              std::vector<std::uint64_t>{9})
        << where;
    const std::optional<SlotState> now = StateOf(db.store(), db.catalog(), 5);
    ASSERT_TRUE(now.has_value()) << where;
    EXPECT_TRUE(now->deleted) << where << ": the slot is live";
    EXPECT_EQ(now->trx_id, tomb.trx_id) << where << ": not the deleter's stamp";
    if (link) EXPECT_EQ(now->undo_ptr, tomb.undo_ptr) << where << ": not the tombstone's link";
    EXPECT_TRUE(now->bytes == tomb.bytes) << where << ": not the tombstone's bytes";
    EXPECT_TRUE(SpillsRead(db.store(), tomb)) << where << ": the tombstone's value is gone";
}

// The records `after` adds over `before`, by type.
std::vector<wal::RecordType> Added(const fs::path& before, const fs::path& after,
                                   std::vector<std::uint64_t>* txn_ids = nullptr) {
    const std::optional<Segment> head = ReadSegment(before / "wal");
    const std::optional<Segment> seg = ReadSegment(after / "wal");
    EXPECT_TRUE(head.has_value() && seg.has_value());
    if (!head.has_value() || !seg.has_value()) return {};
    if (txn_ids != nullptr) {
        txn_ids->assign(seg->txn_ids.begin() + static_cast<std::ptrdiff_t>(head->starts.size()),
                        seg->txn_ids.end());
    }
    return {seg->types.begin() + static_cast<std::ptrdiff_t>(head->starts.size()),
            seg->types.end()};
}

// The positions of the slot's two writes among `types`: an overwrite, packed
// or plain, and `flag`.
struct TwoWrites {
    std::ptrdiff_t overwrite = -1;
    std::ptrdiff_t flag = -1;
};
TwoWrites Find(const std::vector<wal::RecordType>& types, wal::RecordType flag) {
    TwoWrites at;
    for (std::size_t k = 0; k < types.size(); ++k) {
        const auto i = static_cast<std::ptrdiff_t>(k);
        if (types[k] == wal::RecordType::kHeapOverwrite ||
            types[k] == wal::RecordType::kPackedHeapOverwrite) {
            if (at.overwrite < 0) at.overwrite = i;
        } else if (types[k] == flag) {
            if (at.flag < 0) at.flag = i;
        }
    }
    return at;
}

TEST(KeyRebindCrashTest, X5ACrashAtEveryRecordOfAnInsertOverATombstoneLeavesTheTombstoneOrTheRow) {
    TempDir before;
    TempDir after;
    SlotState tomb;
    {
        auto rig = OpenFileRig();
        ASSERT_NE(rig, nullptr);
        CurrentCoreGuard as(0);
        tomb = Load(*rig);
        ASSERT_TRUE(rig->Snapshot(before.path).ok());
        Ok(rig->core(0).dispatcher(), "INSERT INTO t VALUES (5, '" + kNew + "')");
        ASSERT_TRUE(rig->Snapshot(after.path).ok());
    }
    // IO-6, forward: the flag is cleared before the bytes are written, both
    // under the inserter.
    std::vector<std::uint64_t> txn_ids;
    const std::vector<wal::RecordType> added = Added(before.path, after.path, &txn_ids);
    const TwoWrites at = Find(added, wal::RecordType::kHeapDeleteUnmark);
    ASSERT_GE(at.flag, 0) << "no HEAP_DELETE_UNMARK: the row was not placed over the tombstone";
    ASSERT_GE(at.overwrite, 0) << "no HEAP_OVERWRITE";
    EXPECT_LT(at.flag, at.overwrite) << "the bytes were written under the delete flag";
    EXPECT_EQ(txn_ids[static_cast<std::size_t>(at.flag)],
              txn_ids[static_cast<std::size_t>(at.overwrite)]);
    EXPECT_NE(txn_ids[static_cast<std::size_t>(at.flag)], wal::kNoTxnId);

    int losers = 0;
    int linked = 0;       // loser cuts that kept a write of the slot
    std::ptrdiff_t kept = 0;  // records of the statement the cut keeps
    CutEverywhere(before.path, after.path, [&](Expeditor& db, bool committed,
                                                const std::string& where) {
        CurrentCoreGuard as(0);
        ++kept;
        if (committed) {
            EXPECT_EQ(crash_rig::Ids(db.dispatcher(), "SELECT id FROM t"),
                      (std::vector<std::uint64_t>{5, 9}))
                << where;
            EXPECT_NE(db.dispatcher().Dispatch("SELECT * FROM t WHERE id = 5").response.find(
                          "5," + kNew),
                      std::string::npos)
                << where;
            return;
        }
        ++losers;
        const bool slot_written = kept > at.flag;
        linked += slot_written ? 1 : 0;
        ExpectTheTombstone(db, tomb, where, /*link=*/slot_written);
        // And it is a tombstone a later insert is placed over.
        Ok(db.dispatcher(), "INSERT INTO t VALUES (5, 'again')");
        EXPECT_NE(db.dispatcher().Dispatch("SELECT * FROM t WHERE id = 5").response.find(
                      "5,again"),
                  std::string::npos)
            << where;
    });
    EXPECT_GE(losers, 2);
    EXPECT_GE(linked, 2) << "no cut fell between the slot's two writes and after them";
}

TEST(KeyRebindCrashTest, X5ACrashAtEveryRecordOfItsRollbackLeavesTheTombstoneWhole) {
    TempDir before;
    TempDir after;
    SlotState tomb;
    {
        auto rig = OpenFileRig();
        ASSERT_NE(rig, nullptr);
        CurrentCoreGuard as(0);
        tomb = Load(*rig);
        CommandDispatcher& d0 = rig->core(0).dispatcher();
        Session s;
        Ok(d0, "BEGIN", &s);
        Ok(d0, "INSERT INTO t VALUES (5, '" + kNew + "')", &s);
        ASSERT_TRUE(rig->Snapshot(before.path).ok());
        Ok(d0, "ROLLBACK", &s);
        ASSERT_TRUE(rig->Snapshot(after.path).ok());
        const std::optional<SlotState> back = StateOf(rig->store(), rig->core(0).catalog(), 5);
        ASSERT_TRUE(back.has_value());
        EXPECT_TRUE(*back == tomb) << "the rollback itself did not restore the tombstone";
    }
    // IO-6, backward: the bytes first, still under the loser's id, and the
    // deleter's stamp last - the record in which the loser leaves the slot.
    const std::vector<wal::RecordType> added = Added(before.path, after.path);
    const TwoWrites at = Find(added, wal::RecordType::kHeapDeleteMark);
    ASSERT_GE(at.overwrite, 0) << "no HEAP_OVERWRITE in the rollback";
    ASSERT_GE(at.flag, 0) << "no HEAP_DELETE_MARK in the rollback";
    EXPECT_LT(at.overwrite, at.flag)
        << "the deleter was stamped before the tombstone's bytes were back: a cut between the "
           "two leaves the loser's bytes under a stamp no undo answers for";

    CutEverywhere(before.path, after.path, [&](Expeditor& db, bool, const std::string& where) {
        CurrentCoreGuard as(0);
        ExpectTheTombstone(db, tomb, where);
    });

    // No rollback record at all: the loser is undone at mount, the same.
    TempDir whole;
    fs::copy(before.path, whole.path, fs::copy_options::recursive);
    auto mounted = Mount(whole.path);
    ASSERT_TRUE(mounted.ok()) << mounted.status().message();
    CurrentCoreGuard as(0);
    ExpectTheTombstone(*mounted.value(), tomb, "no rollback record");
}

TEST(KeyRebindCrashTest, APlacementTakenBackLeavesARecordRecoveryCountsDone) {
    // The insert-over record is appended before the slot is written, so a
    // statement that fails between the placement and its log records leaves
    // the record on its transaction's chain, naming a slot that is the
    // tombstone again. The failed statement leaves its transaction open and
    // aborted, so it is a loser at the crash, with a real write beside the
    // orphan.
    TempDir image;
    SlotState tomb;
    {
        auto rig = OpenFileRig();
        ASSERT_NE(rig, nullptr);
        CurrentCoreGuard as(0);
        tomb = Load(*rig);
        CommandDispatcher& d0 = rig->core(0).dispatcher();
        Session s;
        Ok(d0, "BEGIN", &s);
        Ok(d0, "INSERT INTO t VALUES (7, 'seven')", &s);
        d0.SetAfterPlacementForTest([] { return Status::IoError("index maintenance failed"); });
        const std::string failed =
            d0.Dispatch("INSERT INTO t VALUES (5, '" + kNew + "')", &s).response;
        d0.SetAfterPlacementForTest(nullptr);
        ASSERT_TRUE(crash_rig::StartsWith(failed, "ERR")) << failed;
        ASSERT_TRUE(rig->Snapshot(image.path).ok());
        (void)d0.Dispatch("ROLLBACK", &s);
    }
    auto mounted = Mount(image.path);
    ASSERT_TRUE(mounted.ok()) << "the mount refused an insert-over record with no write behind "
                                 "it: "
                              << mounted.status().message();
    CurrentCoreGuard as(0);
    // The slot's writes were never logged, so its link is redo's (see
    // `ExpectTheTombstone`).
    ExpectTheTombstone(*mounted.value(), tomb, "an orphan insert-over record", /*link=*/false);
}

TEST(KeyRebindCrashTest, ALoserThatDeletedAKeyAndNamedItAgainLeavesTheFirstRowAtMount) {
    TempDir image;
    std::optional<SlotState> first;
    {
        auto rig = OpenFileRig();
        ASSERT_NE(rig, nullptr);
        CurrentCoreGuard as(0);
        Load(*rig);
        CommandDispatcher& d0 = rig->core(0).dispatcher();
        first = StateOf(rig->store(), rig->core(0).catalog(), 9);
        ASSERT_TRUE(first.has_value());
        Session s;
        Ok(d0, "BEGIN", &s);
        Ok(d0, "DELETE FROM t WHERE id = 9", &s);
        Ok(d0, "INSERT INTO t VALUES (9, '" + kNew + "')", &s);
        Ok(d0, "UPDATE t SET s = 'short' WHERE id = 9", &s);
        ASSERT_TRUE(rig->Snapshot(image.path).ok());
        Ok(d0, "ROLLBACK", &s);
    }
    auto mounted = Mount(image.path);
    ASSERT_TRUE(mounted.ok()) << mounted.status().message();
    CurrentCoreGuard as(0);
    Expeditor& db = *mounted.value();
    EXPECT_EQ(crash_rig::Ids(db.dispatcher(), "SELECT id FROM t"), std::vector<std::uint64_t>{9});
    const std::optional<SlotState> now = StateOf(db.store(), db.catalog(), 9);
    ASSERT_TRUE(now.has_value());
    EXPECT_TRUE(*now == *first) << "the loser's delete and insert were not both undone";
    EXPECT_NE(db.dispatcher().Dispatch("SELECT * FROM t WHERE id = 9").response.find("9," + kOld),
              std::string::npos);
}

// Whether key `tuple_key` has a keyed slot, with no failure where it has none.
bool Keyed(storage::PageStore& store, catalog::Catalog& catalog, std::uint64_t tuple_key) {
    const catalog::TableAccess* access = AccessOf(catalog);
    return access != nullptr && btree::BtreeLookup(store, access->desc_page_id, tuple_key).ok();
}

// RT3 (PU6, cell X18): the driver's retire is in the log before the release
// of the value its tombstone named, so no cut leaves a tombstone standing
// over a released value - the state whose re-run would release the slot a
// second time, by then possibly another row's.
TEST(KeyRebindCrashTest, TheDriversRetireIsLoggedBeforeItsReleaseAndEveryCutMounts) {
    TempDir before;
    TempDir after;
    SlotState tomb;
    {
        auto rig = OpenFileRig();
        ASSERT_NE(rig, nullptr);
        CurrentCoreGuard as(0);
        tomb = Load(*rig);
        ASSERT_TRUE(rig->Snapshot(before.path).ok());
        auto stepped = rig->core(0).dispatcher().StepTombstoneRetire(64);
        ASSERT_TRUE(stepped.ok()) << stepped.status().message();
        ASSERT_FALSE(Keyed(rig->store(), rig->core(0).catalog(), 5)) << "the driver retired nothing";
        ASSERT_TRUE(rig->Snapshot(after.path).ok());
    }
    std::vector<std::uint64_t> txn_ids;
    const std::vector<wal::RecordType> added = Added(before.path, after.path, &txn_ids);
    std::ptrdiff_t retire = -1;
    std::ptrdiff_t release = -1;
    for (std::size_t k = 0; k < added.size(); ++k) {
        const auto i = static_cast<std::ptrdiff_t>(k);
        if (added[k] == wal::RecordType::kSlotRetire && retire < 0) retire = i;
        if (added[k] == wal::RecordType::kVarHeapRelease && release < 0) release = i;
    }
    ASSERT_GE(retire, 0) << "no SLOT_RETIRE";
    ASSERT_GE(release, 0) << "no VARHEAP_RELEASE: the tombstone's value was not released";
    EXPECT_LT(retire, release) << "the value was released before its tombstone was retired";
    EXPECT_EQ(txn_ids[static_cast<std::size_t>(retire)], wal::kNoTxnId);
    EXPECT_EQ(txn_ids[static_cast<std::size_t>(release)], wal::kNoTxnId);

    CutEverywhere(before.path, after.path, [&](Expeditor& db, bool, const std::string& where) {
        CurrentCoreGuard as(0);
        if (Keyed(db.store(), db.catalog(), 5)) {
            // No retire record survived: the delete's link is redo's.
            ExpectTheTombstone(db, tomb, where, /*link=*/false);
        }
        // Retired or not, the key is free and its neighbour whole.
        Ok(db.dispatcher(), "INSERT INTO t VALUES (5, '" + kNew + "')");
        EXPECT_EQ(crash_rig::Ids(db.dispatcher(), "SELECT id FROM t"),
                  (std::vector<std::uint64_t>{5, 9}))
            << where;
        EXPECT_NE(db.dispatcher().Dispatch("SELECT * FROM t WHERE id = 5").response.find(kNew),
                  std::string::npos)
            << where;
    });
}

// X12, IO-7 end to end: an insert over a tombstone was taken back, leaving
// its insert-over record on a transaction still in flight; the driver then
// retires the tombstone - its deleter long resolved - and the crash makes
// the inserter a loser whose record names a key in no leaf. The mount
// counts that record done.
TEST(KeyRebindCrashTest, X12ATombstoneRetiredUnderALosersInsertOverRecordMounts) {
    TempDir image;
    {
        auto rig = OpenFileRig();
        ASSERT_NE(rig, nullptr);
        CurrentCoreGuard as(0);
        Load(*rig);
        CommandDispatcher& d0 = rig->core(0).dispatcher();
        Session s;
        Ok(d0, "BEGIN", &s);
        Ok(d0, "INSERT INTO t VALUES (7, 'seven')", &s);
        d0.SetAfterPlacementForTest([] { return Status::IoError("index maintenance failed"); });
        const std::string failed =
            d0.Dispatch("INSERT INTO t VALUES (5, '" + kNew + "')", &s).response;
        d0.SetAfterPlacementForTest(nullptr);
        ASSERT_TRUE(crash_rig::StartsWith(failed, "ERR")) << failed;
        ASSERT_TRUE(Keyed(rig->store(), rig->core(0).catalog(), 5));
        auto stepped = d0.StepTombstoneRetire(64);
        ASSERT_TRUE(stepped.ok()) << stepped.status().message();
        ASSERT_FALSE(Keyed(rig->store(), rig->core(0).catalog(), 5))
            << "the driver did not retire the restored tombstone, so the cell tests nothing";
        ASSERT_TRUE(rig->Snapshot(image.path).ok());
        (void)d0.Dispatch("ROLLBACK", &s);
    }
    auto mounted = Mount(image.path);
    ASSERT_TRUE(mounted.ok()) << "the mount refused an insert-over record whose key a retire "
                                 "took: "
                              << mounted.status().message();
    CurrentCoreGuard as(0);
    Expeditor& db = *mounted.value();
    EXPECT_EQ(crash_rig::Ids(db.dispatcher(), "SELECT id FROM t"), std::vector<std::uint64_t>{9});
    EXPECT_FALSE(Keyed(db.store(), db.catalog(), 5));
    Ok(db.dispatcher(), "INSERT INTO t VALUES (5, '" + kNew + "')");
    EXPECT_EQ(crash_rig::Ids(db.dispatcher(), "SELECT id FROM t"),
              (std::vector<std::uint64_t>{5, 9}));
}

// X23 (KEY-AA-001-S5; KU-4, H7): a key `UPDATE` of a row with a spilled
// value is the old key's delete-mark and the new key's insert under one
// commit record, so every cut leaves the row whole at one key - the old one
// until the commit is in the log, the new one after - and its value reads.
// Then the old key's tombstone is retired and its value released: the row
// at the new key names a value of its own, which a mount after that reads.
TEST(KeyRebindCrashTest, AKeyUpdateIsWholeAtOneKeyAtEveryCutAndItsValueOutlivesTheRetire) {
    TempDir before;
    TempDir after;
    TempDir retired;
    {
        auto rig = OpenFileRig();
        ASSERT_NE(rig, nullptr);
        CurrentCoreGuard as(0);
        Load(*rig);
        CommandDispatcher& d0 = rig->core(0).dispatcher();
        ASSERT_TRUE(rig->Snapshot(before.path).ok());
        Ok(d0, "UPDATE t SET id = 12 WHERE id = 9");
        ASSERT_TRUE(rig->Snapshot(after.path).ok());
        auto stepped = d0.StepTombstoneRetire(64);
        ASSERT_TRUE(stepped.ok()) << stepped.status().message();
        ASSERT_FALSE(Keyed(rig->store(), rig->core(0).catalog(), 9))
            << "the driver did not retire the old key's tombstone";
        ASSERT_TRUE(rig->Snapshot(retired.path).ok());
    }
    const auto holds = [](Expeditor& db, std::uint64_t key, const std::string& where) {
        CurrentCoreGuard as(0);
        EXPECT_EQ(crash_rig::Ids(db.dispatcher(), "SELECT id FROM t"),
                  std::vector<std::uint64_t>{key})
            << where;
        EXPECT_NE(db.dispatcher()
                      .Dispatch("SELECT * FROM t WHERE id = " + std::to_string(key))
                      .response.find(std::to_string(key) + "," + kOld),
                  std::string::npos)
            << where << ": the row's spilled value does not read";
    };
    CutEverywhere(before.path, after.path,
                  [&](Expeditor& db, bool committed, const std::string& where) {
                      holds(db, committed ? 12 : 9, where);
                  });
    auto mounted = Mount(retired.path);
    ASSERT_TRUE(mounted.ok()) << mounted.status().message();
    holds(*mounted.value(), 12, "after the old key's retire");
    CurrentCoreGuard as(0);
    EXPECT_FALSE(Keyed(mounted.value()->store(), mounted.value()->catalog(), 9));
}

}  // namespace
}  // namespace kds::server
