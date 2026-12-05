#include "file_rig_crash.hpp"
#include "reclaim_census.hpp"
#include "tree_structure.hpp"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "kds/base/current_core.hpp"
#include "kds/catalog/catalog.hpp"
#include "kds/exec/tombstone_retire.hpp"
#include "kds/sched/unit_stamps.hpp"
#include "kds/server/session.hpp"
#include "kds/server/expeditor.hpp"
#include "kds/storage/btree/btree.hpp"
#include "kds/storage/btree/btree_page.hpp"
#include "kds/storage/heap/heap_page.hpp"
#include "kds/storage/keystone.hpp"
#include "kds/wal/record.hpp"

// **The unlink of an emptied leaf** (BTREE-AB-001-S3, F3; the proof is
// `instructions/v3.6.0/btree-ab-001-s2-proof.md`, its cells §8;
// `docs/spec/heap-and-tuple.md` §4.1e, §5).
//
// What each cell pins, and the mutation it kills:
//
//   - the retire's visit that leaves a leaf with no keyed slot unlinks it:
//     the parent's entry gone, the left sibling linked past it, the leaf
//     marked removed with its right link kept, one BTREE_UNLINK record, the
//     leaf pending; a parent's leftmost child (the head) stays; every reply
//     is the key-off twin's (the unlink dropped; the head unlinked);
//   - a descent routed to the removed leaf by a parent read before the
//     unlink starts over and never answers from it or places in it - the
//     read lookup is no `NotFound` for a row in the left sibling, the insert
//     lands in the left sibling (the restart turned into a move right, or
//     dropped);
//   - a walk that holds the removed leaf's id reads no row from it and
//     continues at its right link;
//   - an unlink abandoned at each of U3's checks writes nothing;
//   - `INSERT ... SELECT` over its own relation places rows into the left
//     sibling ahead of its walk and does not read them (the proof's L6
//     `[assumed]`);
//   - a crash at every record of the step mounts whole, the leaf linked
//     before the record and removed after it (R3's first two cases);
//
// and S4's grace and free (Q5 (a'), Q6 (a); the proof's §5, §6):
//
//   - the free waits for every core's unit word and transaction word to
//     pass the unlink's stamp, and for the durable redo start to pass the
//     leaf's `page_lsn`, then frees it and counts it (each gate dropped);
//   - a mount after the record frees the leaf after its completion
//     checkpoint, and a crash after that free, the id reused or not, mounts
//     with the id free or its new owner's whole (R3's last two cases);
//   - a dropped relation's reclaim frees its unlinked leaves (the claim
//     dropped: the page stays allocated).

namespace kds::server {
namespace {

using crash_rig::CutEverywhere;
using crash_rig::Mount;
using crash_rig::Ok;
using crash_rig::OpenFileRig;
using crash_rig::TempDir;

// A `varchar(1000)` cell: about seven rows a leaf, so 200 rows are some
// thirty leaves under one level-1 root.
constexpr int kRows = 200;

const catalog::TableAccess* AccessOf(catalog::Catalog& catalog) {
    catalog.Revalidate();
    auto oid = catalog.FindTableOidByName(catalog::kNamespacePublic, "t");
    EXPECT_TRUE(oid.ok()) << oid.status().message();
    if (!oid.ok()) return nullptr;
    auto access = catalog.InitTableAccess(oid.value());
    EXPECT_TRUE(access.ok()) << access.status().message();
    return access.ok() ? access.value() : nullptr;
}

struct LeafFacts {
    PageId page = kInvalidPageId;
    std::uint64_t min_key = 0;
    PageId next = kInvalidPageId;
    bool removed = false;
};

LeafFacts FactsOf(storage::PageStore& store, PageId page) {
    LeafFacts out;
    out.page = page;
    auto bytes = store.GetForRead(page);
    EXPECT_TRUE(bytes.ok()) << bytes.status().message();
    if (!bytes.ok()) return out;
    heap::PageView view(bytes.value().bytes());
    out.min_key = view.min_key();
    out.next = view.next_page_id();
    out.removed = view.removed();
    return out;
}

// The leaf chain from the head, in link order.
std::vector<LeafFacts> Chain(storage::PageStore& store, PageId root) {
    std::vector<LeafFacts> out;
    auto head = btree::BtreeLeftmostLeaf(store, root);
    EXPECT_TRUE(head.ok()) << head.status().message();
    for (PageId at = head.ok() ? head.value() : kInvalidPageId; at != kInvalidPageId;) {
        out.push_back(FactsOf(store, at));
        at = out.back().next;
        if (out.size() > 10000) break;
    }
    return out;
}

std::vector<std::uint64_t> Range(std::uint64_t lo, std::uint64_t hi_excl) {
    std::vector<std::uint64_t> out;
    for (std::uint64_t k = lo; k < hi_excl; ++k) out.push_back(k);
    return out;
}

// One instance's history: `kRows` rows, the head leaf's and the fifth leaf's
// rows deleted, and core 0's retire stepped until it holds no note.
class History {
public:
    explicit History(bool unlink) : rig_(OpenFileRig()) {
        if (rig_ == nullptr) return;
        CurrentCoreGuard as(0);
        Ok(d(), "CREATE TABLE t (id int64, s varchar(1000)) BTREE");
        for (int i = 1; i <= kRows;) {
            std::string sql = "INSERT INTO t VALUES ";
            for (int k = 0; k < 50 && i <= kRows; ++k, ++i) {
                if (k != 0) sql += ", ";
                sql += "(" + std::to_string(i) + ", 'r" + std::to_string(i) + "')";
            }
            Ok(d(), sql);
        }
        before_ = Chain(store(), access()->desc_page_id);
        d().SetUnlinkEmptiedLeaves(unlink);
    }
    bool ok() const { return rig_ != nullptr && before_.size() >= 8; }
    CommandDispatcher& d() { return rig_->core(0).dispatcher(); }
    storage::DevicePageStore& store() { return rig_->store(); }
    const catalog::TableAccess* access() { return AccessOf(rig_->core(0).catalog()); }
    TwoCoreRig& rig() { return *rig_; }
    // The chain as loaded: the head, the left sibling P, the leaf L and
    // its right neighbour R.
    const LeafFacts& head() const { return before_[0]; }
    const LeafFacts& p() const { return before_[3]; }
    const LeafFacts& l() const { return before_[4]; }
    const LeafFacts& r() const { return before_[5]; }

    void DeleteHeadAndL() {
        CurrentCoreGuard as(0);
        Ok(d(), "DELETE FROM t WHERE id < " + std::to_string(before_[1].min_key));
        Ok(d(), "DELETE FROM t WHERE id >= " + std::to_string(l().min_key) + " AND id < " +
                    std::to_string(r().min_key));
    }
    void Retire() {
        CurrentCoreGuard as(0);
        for (int step = 0; step < 16; ++step) {
            auto owed = d().StepTombstoneRetire(64);
            ASSERT_TRUE(owed.ok()) << owed.status().message();
            if (!owed.value()) return;
        }
        ADD_FAILURE() << "the retire still held notes after 16 steps";
    }
    std::vector<std::uint64_t> Survivors() const {
        std::vector<std::uint64_t> out;
        for (std::uint64_t k = before_[1].min_key; k <= kRows; ++k) {
            if (k < l().min_key || k >= r().min_key) out.push_back(k);
        }
        return out;
    }

private:
    std::unique_ptr<TwoCoreRig> rig_;
    std::vector<LeafFacts> before_;
};

TEST(EmptiedLeafUnlinkTest, AnEmptiedLeafIsUnlinkedAndAParentsLeftmostChildStays) {
    History on(/*unlink=*/true);
    History off(/*unlink=*/false);
    ASSERT_TRUE(on.ok() && off.ok());
    ASSERT_EQ(on.l().min_key, off.l().min_key) << "the twins loaded differently";
    on.DeleteHeadAndL();
    off.DeleteHeadAndL();
    on.Retire();
    off.Retire();
    CurrentCoreGuard as(0);

    const exec::RetireQueue::Counters c = on.d().retire_queue().counters();
    EXPECT_EQ(c.pending_leaves, 1u) << "the head is a parent's leftmost child and stays";
    const std::vector<exec::RetireQueue::PendingLeaf> pending = on.d().retire_queue().PendingLeaves();
    ASSERT_EQ(pending.size(), 1u);
    EXPECT_EQ(pending[0].page, on.l().page);
    EXPECT_NE(pending[0].unlink_lsn, 0u);
    EXPECT_EQ(off.d().retire_queue().counters().pending_leaves, 0u) << "the key off unlinked";

    // U4: the leaf removed with its right link kept, its left sibling linked
    // past it, and neither the chain nor the router reaching it.
    const LeafFacts l = FactsOf(on.store(), on.l().page);
    EXPECT_TRUE(l.removed);
    EXPECT_EQ(l.next, on.r().page) << "the removed leaf's right link was not kept";
    EXPECT_EQ(FactsOf(on.store(), on.p().page).next, on.r().page);
    const PageId root = on.access()->desc_page_id;
    const std::vector<LeafFacts> chain = Chain(on.store(), root);
    for (const LeafFacts& leaf : chain) {
        EXPECT_NE(leaf.page, on.l().page) << "the chain still reaches the removed leaf";
    }
    EXPECT_EQ(chain.front().page, on.head().page) << "the emptied head left the chain";
    EXPECT_EQ(chain.size() + 1, Chain(off.store(), off.access()->desc_page_id).size());
    testing_race::ExpectBtreeSeparatorsBoundTheirSubtrees(on.store(), root);

    // Every reply the key-off twin's.
    for (const std::string& sql : std::vector<std::string>{
             "SELECT id FROM t", "SELECT id FROM t ORDER BY id DESC LIMIT 1000",
          "SELECT COUNT(*) FROM t", "SELECT id FROM t WHERE id >= 20 AND id < 60",
          "SELECT s FROM t WHERE id = " + std::to_string(on.l().min_key),
          "SELECT s FROM t WHERE id = " + std::to_string(on.p().min_key)}) {
        EXPECT_EQ(on.d().Dispatch(sql).response, off.d().Dispatch(sql).response) << sql;
    }
    EXPECT_EQ(crash_rig::Ids(on.d(), "SELECT id FROM t"), on.Survivors());

    // A key of the removed leaf's interval is placed in its left sibling.
    const std::uint64_t k = on.l().min_key + 1;
    Ok(on.d(), "INSERT INTO t VALUES (" + std::to_string(k) + ", 'again')");
    auto at = btree::BtreeLookup(on.store(), root, k);
    ASSERT_TRUE(at.ok()) << at.status().message();
    // P, or the page a split of a full P spliced in before R; never L.
    EXPECT_NE(at.value().page_id, on.l().page) << "placed in the removed leaf";
    EXPECT_FALSE(FactsOf(on.store(), at.value().page_id).removed);
    EXPECT_NE(on.d().Dispatch("SELECT s FROM t WHERE id = " + std::to_string(k)).response.find(
                  "again"),
              std::string::npos);
}

// The proof's §8 stale-descent cell: a descent that read the parent before
// the unlink lands on the removed leaf. Modelled by a root that is the
// parent's image as it was before the unlink, marked grown over so a
// restart reads the anchor (FX-S1): that root routes the removed leaf's
// keys to it on every attempt from it. The row the insert below places lands
// in the left sibling P, or in a page a split of a full P spliced in before
// R: a key of the removed leaf's interval is P's now.
TEST(EmptiedLeafUnlinkTest, ADescentRoutedToTheRemovedLeafStartsOverAndNeverAnswersFromIt) {
    History on(/*unlink=*/true);
    ASSERT_TRUE(on.ok());
    CurrentCoreGuard as(0);
    const catalog::TableAccess* access = on.access();
    ASSERT_NE(access, nullptr);
    const PageId root = access->desc_page_id;
    const PageId anchor = access->anchor_page_id;
    const std::uint64_t owner = access->oid;
    {
        auto bytes = on.store().GetForRead(root);
        ASSERT_TRUE(bytes.ok());
        ASSERT_EQ(storage::RawPageType(bytes.value().bytes()),
                  static_cast<std::uint8_t>(PageType::kBtreeInternal));
        ASSERT_EQ(btree::InternalView(bytes.value().bytes()).level(), 1)
            << "the cell's tree is two levels; its root is the leaf's parent";
    }
    std::vector<std::byte> parent_before(kPageSize);
    {
        auto bytes = on.store().GetForRead(root);
        ASSERT_TRUE(bytes.ok());
        std::memcpy(parent_before.data(), bytes.value().bytes().data(), kPageSize);
    }
    on.DeleteHeadAndL();
    on.Retire();
    ASSERT_EQ(on.d().retire_queue().counters().pending_leaves, 1u);
    // A row of the removed leaf's interval, placed in its left sibling.
    const std::uint64_t k = on.l().min_key + 2;
    Ok(on.d(), "INSERT INTO t VALUES (" + std::to_string(k) + ", 'placed')");

    PageId stale = kInvalidPageId;
    {
        auto made = on.store().CreateNew();
        ASSERT_TRUE(made.ok()) << made.status().message();
        stale = made.value().first;
        std::memcpy(made.value().second.bytes().data(), parent_before.data(), kPageSize);
        btree::InternalView(made.value().second.bytes()).MarkGrownOver();
    }
    {
        auto bytes = on.store().GetForRead(stale);
        ASSERT_TRUE(bytes.ok());
        ASSERT_EQ(btree::InternalView(bytes.value().bytes()).ChildFor(k), on.l().page);
    }

    // A read lookup restarts from the same stale root every attempt and is
    // refused retryable - never `NotFound` for the row the left sibling holds.
    auto looked = btree::BtreeLookup(on.store(), stale, k);
    ASSERT_FALSE(looked.ok()) << "answered from the leaf at page " << looked.value().page_id;
    EXPECT_EQ(looked.status().code(), StatusCode::kTxnConflict) << looked.status().message();
    auto seek = btree::BtreeSeekLeaf(on.store(), stale, k);
    EXPECT_EQ(seek.status().code(), StatusCode::kTxnConflict);
    auto below = btree::BtreeFetchLeafAtOrBelow(on.store(), stale, k, storage::PageAccess::kRead);
    EXPECT_EQ(below.status().code(), StatusCode::kTxnConflict);

    // A write descent that may re-read the anchor restarts onto the live
    // root and places in the left sibling, never in the removed leaf.
    std::vector<std::byte> payload;
    {
        auto at = btree::BtreeLookup(on.store(), root, k);
        ASSERT_TRUE(at.ok()) << at.status().message();
        auto tuple = heap::PageView(at.value().leaf.bytes()).ReadTuple(at.value().slot);
        ASSERT_TRUE(tuple.ok());
        payload.assign(tuple.value().payload.begin(), tuple.value().payload.end());
    }
    const std::uint64_t k2 = k + 1;
    auto word = Keystone::Encode(k2, 0, 0);
    ASSERT_TRUE(word.ok());
    for (int b = 0; b < 8; ++b) {
        payload[b] = static_cast<std::byte>((word.value() >> (8 * b)) & 0xFF);
    }
    {
        auto placed = btree::BtreeInsert(on.store(), stale, k2, payload, /*trx_id=*/1, owner, anchor);
        ASSERT_TRUE(placed.ok()) << placed.status().message();
        EXPECT_NE(placed.value().page_id, on.l().page) << "placed in the removed leaf";
        EXPECT_FALSE(FactsOf(on.store(), placed.value().page_id).removed);
    }
    EXPECT_TRUE(FactsOf(on.store(), on.l().page).removed);

    // **A hop that read its link before the unlink** (L4's second case): the
    // left sibling's link set back to the removed leaf, as a hop that read
    // it before U4 still holds it. A miss in the left sibling moves right,
    // lands on the removed leaf and starts over; never `NotFound` answered
    // from the removed leaf. The step right of the reverse walk's fetch the
    // same. Restored after.
    // The leaf that covers the key below R now (P, or a page a split of P
    // spliced in before R) gets its link set back to the removed leaf.
    const std::uint64_t absent = on.r().min_key - 1;
    auto routed = btree::BtreeSeekLeaf(on.store(), root, absent);
    ASSERT_TRUE(routed.ok()) << routed.status().message();
    const PageId x = routed.value();
    ASSERT_EQ(FactsOf(on.store(), x).next, on.r().page);
    ASSERT_EQ(btree::BtreeLookup(on.store(), root, absent).status().code(), StatusCode::kNotFound);
    const auto link = [&](PageId to) {
        auto page = on.store().Get(x);
        ASSERT_TRUE(page.ok());
        heap::PageView(page.value().bytes()).set_next_page_id(to);
    };
    link(on.l().page);
    auto hop = btree::BtreeLookup(on.store(), root, absent);
    EXPECT_EQ(hop.status().code(), StatusCode::kTxnConflict)
        << "a read hop answered from the removed leaf: " << hop.status().message();
    auto step = btree::BtreeFetchLeafAtOrBelow(on.store(), root, absent, storage::PageAccess::kRead);
    EXPECT_EQ(step.status().code(), StatusCode::kTxnConflict)
        << "the reverse walk's step returned the removed leaf";
    link(on.r().page);
    auto lp = on.store().GetForRead(on.l().page);
    ASSERT_TRUE(lp.ok());
    heap::PageView removed(lp.value().bytes());
    EXPECT_TRUE(removed.AllSlotsRetired(removed.slot_count())) << "a row entered a removed leaf";
}

// A walk that holds the removed leaf's id - a parked walk's `cur` - reads
// no row from it and continues at its kept right link.
TEST(EmptiedLeafUnlinkTest, AWalkHoldingTheRemovedLeafsIdPassesToItsRightLink) {
    History on(/*unlink=*/true);
    ASSERT_TRUE(on.ok());
    on.DeleteHeadAndL();
    on.Retire();
    CurrentCoreGuard as(0);
    ASSERT_EQ(on.d().retire_queue().counters().pending_leaves, 1u);
    int rows = 0;
    auto next = btree::BtreeVisitLeafPage(
        on.store(), on.l().page, storage::PageAccess::kRead,
        [&](PageId, heap::PageView& page, std::uint16_t slot) -> StatusOr<storage::VisitControl> {
            if (page.ReadTuple(slot).ok()) ++rows;
            return storage::VisitControl::kContinue;
        });
    ASSERT_TRUE(next.ok()) << next.status().message();
    EXPECT_EQ(rows, 0);
    EXPECT_EQ(next.value(), on.r().page);
}

// U1 and U3: each check that fails leaves the chain as it was - (a), U1's
// leftmost child, (d) and a root leaf are driven here. U3 (c), a parent
// whose entry moved under the holds, needs a divide of the parent between
// U1 and U2 and is not driven by a cell; its check is the same `entry_of`
// U1 asks. "Nothing written" is read off the chain and the marks.
TEST(EmptiedLeafUnlinkTest, AnUnlinkAbandonedAtEachCheckWritesNothing) {
    History on(/*unlink=*/false);
    ASSERT_TRUE(on.ok());
    on.DeleteHeadAndL();
    on.Retire();  // the key off: the leaves stay, emptied
    CurrentCoreGuard as(0);
    const catalog::TableAccess* access = on.access();
    ASSERT_NE(access, nullptr);
    const PageId root = access->desc_page_id;
    const PageId anchor = access->anchor_page_id;
    const auto chain_before = Chain(on.store(), root);
    const auto unlink = [&](PageId leaf) {
        auto u = btree::BtreeUnlinkLeaf(on.store(), root, anchor, leaf);
        EXPECT_TRUE(u.ok()) << u.status().message();
        return u.ok() && u.value().has_value();
    };
    // (a) a leaf that holds a keyed slot.
    EXPECT_FALSE(unlink(on.p().page));
    // U1: a parent's leftmost child, emptied - the relation's head.
    EXPECT_FALSE(unlink(on.head().page));
    // (d) the left sibling does not link to the leaf (a split spliced a page
    // in between): modelled by its link set past the leaf, then restored.
    {
        auto p = on.store().Get(on.p().page);
        ASSERT_TRUE(p.ok());
        heap::PageView(p.value().bytes()).set_next_page_id(on.r().page);
    }
    EXPECT_FALSE(unlink(on.l().page));
    {
        auto p = on.store().Get(on.p().page);
        ASSERT_TRUE(p.ok());
        heap::PageView(p.value().bytes()).set_next_page_id(on.l().page);
    }
    const auto chain_after = Chain(on.store(), root);
    ASSERT_EQ(chain_after.size(), chain_before.size());
    for (std::size_t i = 0; i < chain_after.size(); ++i) {
        EXPECT_EQ(chain_after[i].page, chain_before[i].page);
        EXPECT_FALSE(chain_after[i].removed);
    }
    // Then it goes, once; a second ask finds it removed (U1).
    EXPECT_TRUE(unlink(on.l().page));
    EXPECT_FALSE(unlink(on.l().page));
    // A root leaf has no parent.
    Ok(on.d(), "CREATE TABLE one (id int64, v int64) BTREE");
    Ok(on.d(), "INSERT INTO one VALUES (1, 1)");
    Ok(on.d(), "DELETE FROM one WHERE id = 1");
    on.d().SetUnlinkEmptiedLeaves(true);
    on.Retire();
    EXPECT_EQ(on.d().retire_queue().counters().pending_leaves, 0u) << "a root leaf was unlinked";
    EXPECT_EQ(crash_rig::Ids(on.d(), "SELECT id FROM one"), std::vector<std::uint64_t>{});
}

// The proof's L6 `[assumed]`: a statement's walk does not return a row the
// same statement placed. `INSERT ... SELECT` reads its source whole before
// it places a row (BU-S8, `CommandDispatcher::InsertSelectRows`), so the
// premise holds by construction there; this cell pins the answer against the
// key off where the rows it places land in the removed leaf's interval, in
// the left sibling, with a value the source's predicate admits.
TEST(EmptiedLeafUnlinkTest, AnInsertSelectDoesNotReadTheRowsItPlacesInTheLeftSibling) {
    History on(/*unlink=*/true);
    History off(/*unlink=*/false);
    ASSERT_TRUE(on.ok() && off.ok());
    on.DeleteHeadAndL();
    off.DeleteHeadAndL();
    on.Retire();
    off.Retire();
    CurrentCoreGuard as(0);
    ASSERT_EQ(on.d().retire_queue().counters().pending_leaves, 1u);
    // The rows just below the removed leaf's interval, marked, then copied
    // by `shift` into it: at most as many as it held, so no key collides,
    // and every copy carries the mark the walk's predicate admits.
    const std::uint64_t width = on.r().min_key - on.l().min_key;
    const std::uint64_t lo = std::max(on.l().min_key - width, on.p().min_key);
    const std::uint64_t shift = on.l().min_key - lo;
    const std::string mark = "UPDATE t SET s = 'mark' WHERE id >= " + std::to_string(lo) +
                             " AND id < " + std::to_string(on.l().min_key);
    ASSERT_FALSE(crash_rig::StartsWith(on.d().Dispatch(mark).response, "ERR"));
    ASSERT_FALSE(crash_rig::StartsWith(off.d().Dispatch(mark).response, "ERR"));
    const std::string sql = "INSERT INTO t SELECT id + " + std::to_string(shift) +
                            ", s FROM t WHERE s = 'mark'";
    const std::string a = on.d().Dispatch(sql).response;
    const std::string b = off.d().Dispatch(sql).response;
    ASSERT_FALSE(crash_rig::StartsWith(a, "ERR")) << a;
    EXPECT_EQ(a, b);
    EXPECT_EQ(on.d().Dispatch("SELECT id, s FROM t").response,
              off.d().Dispatch("SELECT id, s FROM t").response);
}

// R3's first two crash cases: the step's records cut after each, and the
// mount reads the leaf linked and emptied before the BTREE_UNLINK and
// removed after it, the answers the same either way.
TEST(EmptiedLeafUnlinkTest, ACrashAtEveryRecordOfTheStepMountsWhole) {
    TempDir before;
    TempDir after;
    std::vector<std::uint64_t> survivors;
    LeafFacts l;
    LeafFacts p;
    LeafFacts r;
    {
        History on(/*unlink=*/true);
        ASSERT_TRUE(on.ok());
        CurrentCoreGuard as(0);
        Ok(on.d(), "DELETE FROM t WHERE id >= " + std::to_string(on.l().min_key) + " AND id < " +
                       std::to_string(on.r().min_key));
        ASSERT_TRUE(on.rig().Snapshot(before.path).ok());
        on.Retire();
        ASSERT_EQ(on.d().retire_queue().counters().pending_leaves, 1u);
        ASSERT_TRUE(on.rig().Snapshot(after.path).ok());
        survivors = Range(1, on.l().min_key);
        for (std::uint64_t k = on.r().min_key; k <= kRows; ++k) survivors.push_back(k);
        l = on.l();
        p = on.p();
        r = on.r();
    }
    {
        const auto seg = crash_rig::ReadSegment(after.path / "wal");
        ASSERT_TRUE(seg.has_value());
        ASSERT_EQ(seg->types.back(), wal::RecordType::kBtreeUnlink)
            << "the step's last record is the unlink";
    }
    CutEverywhere(before.path, after.path, [&](Expeditor& db, bool, const std::string& where) {
        CurrentCoreGuard as(0);
        const catalog::TableAccess* access = AccessOf(db.catalog());
        ASSERT_NE(access, nullptr) << where;
        const PageId root = access->desc_page_id;
        EXPECT_EQ(crash_rig::Ids(db.dispatcher(), "SELECT id FROM t"), survivors) << where;
        testing_race::ExpectBtreeSeparatorsBoundTheirSubtrees(db.store(), root);
        const LeafFacts now = FactsOf(db.store(), l.page);
        const PageId p_next = FactsOf(db.store(), p.page).next;
        if (now.removed) {
            EXPECT_EQ(p_next, r.page) << where;
            EXPECT_EQ(now.next, r.page) << where;
        } else {
            EXPECT_EQ(p_next, l.page) << where << ": the left sibling's link without the record";
        }
        const std::uint64_t k = l.min_key + 1;
        Ok(db.dispatcher(), "INSERT INTO t VALUES (" + std::to_string(k) + ", 'after')");
        auto at = btree::BtreeLookup(db.store(), root, k);
        ASSERT_TRUE(at.ok()) << where << ": " << at.status().message();
        if (now.removed) {
            EXPECT_NE(at.value().page_id, l.page) << where << ": placed in the removed leaf";
        } else {
            EXPECT_EQ(at.value().page_id, l.page) << where;
        }
    });
}


// ---- S4: the grace and the free -------------------------------------------

std::vector<std::uint64_t> SurvivorsOfL(const LeafFacts& l, const LeafFacts& r) {
    std::vector<std::uint64_t> out = Range(1, l.min_key);
    for (std::uint64_t k = r.min_key; k <= kRows; ++k) out.push_back(k);
    return out;
}

// A volume of `History`'s rows written to `dir`, L's rows deleted and the
// leaf unlinked where `retire` asks; otherwise nothing deleted, since the
// retire's notes are memory only and a mount starts with none.
struct EmptiedVolume {
    LeafFacts l;
    LeafFacts r;
    std::uint64_t oid = 0;
};
EmptiedVolume WriteEmptiedVolume(const std::filesystem::path& dir, bool retire) {
    EmptiedVolume out;
    History on(/*unlink=*/true);
    EXPECT_TRUE(on.ok());
    if (!on.ok()) return out;
    CurrentCoreGuard as(0);
    if (retire) {
        Ok(on.d(), "DELETE FROM t WHERE id >= " + std::to_string(on.l().min_key) + " AND id < " +
                       std::to_string(on.r().min_key));
        on.Retire();
        EXPECT_EQ(on.d().retire_queue().counters().pending_leaves, 1u);
    }
    EXPECT_TRUE(on.rig().Snapshot(dir).ok());
    out.l = on.l();
    out.r = on.r();
    out.oid = on.access()->oid;
    return out;
}

void DeleteL(Expeditor& db, const EmptiedVolume& v) {
    CurrentCoreGuard as(0);
    Ok(db.dispatcher(), "DELETE FROM t WHERE id >= " + std::to_string(v.l.min_key) +
                            " AND id < " + std::to_string(v.r.min_key));
}

// The retire stepped on a mounted instance with the unlink on.
void RetireOn(Expeditor& db) {
    CurrentCoreGuard as(0);
    db.dispatcher().SetUnlinkEmptiedLeaves(true);
    for (int step = 0; step < 16; ++step) {
        auto owed = db.dispatcher().StepTombstoneRetire(64);
        ASSERT_TRUE(owed.ok()) << owed.status().message();
        if (!owed.value()) return;
    }
    ADD_FAILURE() << "the retire still held notes after 16 steps";
}

std::uint64_t FreeStep(Expeditor& db) {
    CurrentCoreGuard as(0);
    auto freed = db.FreeUnlinkedLeavesStep();
    EXPECT_TRUE(freed.ok()) << freed.status().message();
    return freed.ok() ? freed.value().freed : 0;
}

TEST(EmptiedLeafFreeTest, TheFreeWaitsForEveryGateThenFreesTheLeaf) {
    TempDir dir;
    const EmptiedVolume v = WriteEmptiedVolume(dir.path, /*retire=*/false);
    ASSERT_NE(v.l.page, kInvalidPageId);
    auto opened = reclaim_census::Mount(dir.path, /*cores=*/1);
    ASSERT_TRUE(opened.ok()) << opened.status().message();
    Expeditor& db = *opened.value();
    CurrentCoreGuard as(0);
    sched::UnitStamps& stamps = db.unit_stamps();
    DeleteL(db, v);
    // A transaction begun before the unlink, on a row far from L.
    Session holder;
    Ok(db.dispatcher(), "BEGIN", &holder);
    Ok(db.dispatcher(), "INSERT INTO t VALUES (100000, 'held')", &holder);
    RetireOn(db);
    const auto pending = db.dispatcher().retire_queue().PendingLeaves();
    ASSERT_EQ(pending.size(), 1u);
    ASSERT_EQ(pending[0].page, v.l.page);
    const std::uint64_t s_l = pending[0].stamp;
    ASSERT_GE(s_l, 2u) << "the unlink read no stamp";
    // No reactor runs here: core 0's word as an iteration after the unlink
    // would publish it.
    stamps.PublishUnits(0, stamps.Now());
    reclaim_census::CleanShutdownCheckpoint(db);
    reclaim_census::CleanShutdownCheckpoint(db);

    // Gate 2: the transaction begun before the unlink.
    EXPECT_EQ(FreeStep(db), 0u);
    EXPECT_TRUE(db.store().IsAllocated(v.l.page)) << "freed under an earlier transaction";
    Ok(db.dispatcher(), "COMMIT", &holder);
    // Gate 1: a unit begun before the unlink, on core 0.
    stamps.PublishUnits(0, s_l - 1);
    EXPECT_EQ(FreeStep(db), 0u);
    EXPECT_TRUE(db.store().IsAllocated(v.l.page)) << "freed under an earlier unit";
    stamps.PublishUnits(0, stamps.Now());
    // Gate 3: the commit dirtied pages; L itself is clean, so its `page_lsn`
    // is below the redo start once a checkpoint passes it.
    reclaim_census::CleanShutdownCheckpoint(db);
    EXPECT_EQ(FreeStep(db), 1u);
    EXPECT_FALSE(db.store().IsAllocated(v.l.page));
    const exec::RetireQueue::Counters c = db.dispatcher().retire_queue().counters();
    EXPECT_EQ(c.leaves_unlinked, 1u);
    EXPECT_EQ(c.pending_leaves, 0u);
    EXPECT_EQ(c.leaves_freed, 1u);
    EXPECT_EQ(c.oldest_pending_age_ms, 0u);
    EXPECT_EQ(FreeStep(db), 0u) << "a free is asked once";
    std::vector<std::uint64_t> want = SurvivorsOfL(v.l, v.r);
    want.push_back(100000);
    EXPECT_EQ(crash_rig::Ids(db.dispatcher(), "SELECT id FROM t"), want);
    const std::string meta = db.dispatcher().Dispatch("SHOW META").response;
    EXPECT_EQ(testing_view::MetaField(meta, "retire_leaves_freed"), "1");
    EXPECT_EQ(testing_view::MetaField(meta, "retire_leaves_pending"), "0");
    EXPECT_EQ(testing_view::MetaField(meta, "retire_leaves_unlinked"), "1");
    EXPECT_EQ(testing_view::MetaField(meta, "retire_leaves_oldest_pending_ms"), "0");
}

TEST(EmptiedLeafFreeTest, TheRedoStartGateHoldsUntilACheckpointPassesTheLeaf) {
    TempDir dir;
    const EmptiedVolume v = WriteEmptiedVolume(dir.path, /*retire=*/false);
    ASSERT_NE(v.l.page, kInvalidPageId);
    auto opened = reclaim_census::Mount(dir.path, /*cores=*/1);
    ASSERT_TRUE(opened.ok()) << opened.status().message();
    Expeditor& db = *opened.value();
    CurrentCoreGuard as(0);
    DeleteL(db, v);
    RetireOn(db);
    db.unit_stamps().PublishUnits(0, db.unit_stamps().Now());
    EXPECT_EQ(FreeStep(db), 0u) << "freed with its unlink record above the redo start";
    EXPECT_TRUE(db.store().IsAllocated(v.l.page));
    EXPECT_EQ(db.dispatcher().retire_queue().counters().pending_leaves, 1u);
    reclaim_census::CleanShutdownCheckpoint(db);
    EXPECT_EQ(FreeStep(db), 1u);
    EXPECT_FALSE(db.store().IsAllocated(v.l.page));
}

// R3's second case at a mount that can free (one core: its completion
// checkpoint moves the redo start past the scan), then the two after a free.
TEST(EmptiedLeafFreeTest, AMountFreesAPendingLeafAndACrashAfterTheFreeMountsWhole) {
    TempDir dir;
    const EmptiedVolume v = WriteEmptiedVolume(dir.path, /*retire=*/true);
    ASSERT_NE(v.l.page, kInvalidPageId);
    const std::vector<std::uint64_t> survivors = SurvivorsOfL(v.l, v.r);
    TempDir freed_img;
    TempDir reused_img;
    {
        auto opened = reclaim_census::Mount(dir.path, /*cores=*/1);
        ASSERT_TRUE(opened.ok()) << opened.status().message();
        Expeditor& db = *opened.value();
        CurrentCoreGuard as(0);
        EXPECT_FALSE(db.store().IsAllocated(v.l.page)) << "the mount left the leaf allocated";
        EXPECT_EQ(db.dispatcher().retire_queue().counters().pending_leaves, 0u);
        EXPECT_EQ(db.dispatcher().retire_queue().counters().leaves_freed, 1u);
        EXPECT_EQ(crash_rig::Ids(db.dispatcher(), "SELECT id FROM t"), survivors);
        // A crash after the free, the id not reused: the map as it stands.
        reclaim_census::CrashImage(dir.path, freed_img.path);
        // Then the id reused by another relation, and a crash.
        Ok(db.dispatcher(), "CREATE TABLE u (id int64, s varchar(1000)) BTREE");
        int rows = 0;
        // Rows whatever took the id - the create's own page may.
        while ((rows < 50 || !db.store().IsAllocated(v.l.page)) && rows < 2000) {
            std::string sql = "INSERT INTO u VALUES ";
            for (int k = 0; k < 10; ++k, ++rows) {
                if (k != 0) sql += ", ";
                sql += "(" + std::to_string(rows + 1) + ", 'u')";
            }
            Ok(db.dispatcher(), sql);
        }
        ASSERT_TRUE(db.store().IsAllocated(v.l.page)) << "the freed id was never reused";
        // The commits drained and the pages written: the reuse is durable,
        // and the map's bit for L is set on the device.
        ASSERT_TRUE(db.Sync().ok());
        reclaim_census::CrashImage(dir.path, reused_img.path);
    }
    {
        auto opened = reclaim_census::Mount(freed_img.path, /*cores=*/1);
        ASSERT_TRUE(opened.ok()) << opened.status().message();
        Expeditor& db = *opened.value();
        CurrentCoreGuard as(0);
        EXPECT_FALSE(db.store().IsAllocated(v.l.page)) << "after the free, not reused";
        EXPECT_EQ(db.dispatcher().retire_queue().counters().pending_leaves, 0u);
        EXPECT_EQ(crash_rig::Ids(db.dispatcher(), "SELECT id FROM t"), survivors);
    }
    {
        auto opened = reclaim_census::Mount(reused_img.path, /*cores=*/1);
        ASSERT_TRUE(opened.ok()) << opened.status().message();
        Expeditor& db = *opened.value();
        CurrentCoreGuard as(0);
        ASSERT_TRUE(db.store().IsAllocated(v.l.page)) << "the new owner's page was freed";
        auto bytes = db.store().GetForRead(v.l.page);
        ASSERT_TRUE(bytes.ok());
        EXPECT_FALSE(heap::PageView(bytes.value().bytes()).removed());
        EXPECT_NE(storage::GetOwnerOid(bytes.value().bytes()), v.oid);
        EXPECT_EQ(db.dispatcher().retire_queue().counters().pending_leaves, 0u);
        EXPECT_EQ(crash_rig::Ids(db.dispatcher(), "SELECT id FROM t"), survivors);
        const std::vector<std::uint64_t> u = crash_rig::Ids(db.dispatcher(), "SELECT id FROM u");
        EXPECT_FALSE(u.empty());
        EXPECT_EQ(u, Range(1, u.size() + 1));
    }
}

TEST(EmptiedLeafFreeTest, ADroppedRelationsReclaimFreesItsUnlinkedLeaves) {
    TempDir dir;
    const EmptiedVolume v = WriteEmptiedVolume(dir.path, /*retire=*/false);
    ASSERT_NE(v.l.page, kInvalidPageId);
    auto opened = reclaim_census::Mount(dir.path, /*cores=*/1);
    ASSERT_TRUE(opened.ok()) << opened.status().message();
    Expeditor& db = *opened.value();
    CurrentCoreGuard as(0);
    DeleteL(db, v);
    RetireOn(db);
    // Core 0's unit word unpublished: gate 1 holds the list's free.
    ASSERT_EQ(db.dispatcher().retire_queue().counters().pending_leaves, 1u);
    Ok(db.dispatcher(), "DROP TABLE t");
    reclaim_census::CleanShutdownCheckpoint(db);
    reclaim_census::Settle(db);
    EXPECT_EQ(db.reclaim_counters().refused.load(), 0u);
    EXPECT_FALSE(db.store().IsAllocated(v.l.page)) << "the drop left the unlinked leaf";
    EXPECT_TRUE(reclaim_census::PagesOf(db.store(), v.oid).empty());
    EXPECT_EQ(FreeStep(db), 0u);
    EXPECT_EQ(db.dispatcher().retire_queue().counters().pending_leaves, 0u)
        << "the entry outlived its page";
}

}  // namespace
}  // namespace kds::server
