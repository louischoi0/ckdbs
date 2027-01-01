#include "file_rig_crash.hpp"
#include "lock_family_fixture.hpp"
#include "two_core_rig.hpp"
#include "view_text.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "kds/base/current_core.hpp"
#include "kds/exec/cabin_optimizer_exec.hpp"
#include "kds/exec/catalog_spills.hpp"
#include "kds/sched/unit_stamps.hpp"
#include "kds/stats/cabin_optimizer.hpp"
#include "kds/stats/cabin_store.hpp"
#include "kds/stats/optimizer_signals.hpp"
#include "kds/storage/btree/btree.hpp"
#include "kds/storage/heap/heap_page.hpp"
#include "kds/storage/varheap.hpp"
#include "kds/storage/varheap_reuse.hpp"
#include "kds/txn/owed_values.hpp"
#include "kds/txn/varheap_release.hpp"

// **An emptied var-heap page set back and used again** (VHEAP-AA-001-S3;
// `docs/spec/heap-and-tuple.md` §3.4b), and a released slot filled again (-S5,
// §3.4c; the cells Z2 to Z8 of `vheap-aa-001-s5-proof.md` §6). The cells Y8 to Y16 of
// `instructions/v3.7.0/vheap-aa-001-s1-proof.md` §8, each named by the rule
// whose removal fails it; Y11 pins SB4's image, and the two-core cell SB6's
// hold over an append's records.

namespace kds::server {
namespace {

using namespace std::chrono_literals;

bool Starts(const std::string& s, const char* prefix) { return s.rfind(prefix, 0) == 0; }

// Two of these leave a page no room for a third.
const std::string kOld(3000, 'o');
const std::string kNew(3000, 'n');
const std::string kOther(2990, 'x');  // no released slot of `kOld`'s takes it
const std::string kLong(12000, 'l');  // a chain of two chunks

std::string Insert(const std::string& table, int id, const std::string& value) {
    return "INSERT INTO " + table + " VALUES (" + std::to_string(id) + ", '" + value + "', 1)";
}

const catalog::TableAccess* AccessIn(catalog::Catalog& catalog, const std::string& table) {
    auto oid = catalog.FindTableOidByName(catalog::kNamespacePublic, table);
    EXPECT_TRUE(oid.ok()) << oid.status().message();
    if (!oid.ok()) return nullptr;
    auto access = catalog.InitTableAccess(oid.value());
    EXPECT_TRUE(access.ok()) << access.status().message();
    return access.ok() ? access.value() : nullptr;
}

// Where the one spilled value of row `key` lies.
varheap::VarHeapPtr SlotOf(storage::PageStore& store, catalog::Catalog& catalog, const std::string& table,
              std::uint64_t key) {
    const catalog::TableAccess* access = AccessIn(catalog, table);
    if (access == nullptr) return {};
    auto at = btree::BtreeLookup(store, access->desc_page_id, key);
    EXPECT_TRUE(at.ok()) << at.status().message();
    if (!at.ok()) return {};
    auto tuple = heap::PageView(at.value().leaf.bytes()).ReadTuple(at.value().slot);
    EXPECT_TRUE(tuple.ok()) << tuple.status().message();
    std::vector<exec::SpillRef> out;
    if (tuple.ok()) {
        EXPECT_TRUE(exec::RowSpills(*access, tuple.value().payload, out).ok());
    }
    EXPECT_EQ(out.size(), 1u);
    return out.size() == 1 ? varheap::VarHeapPtr{out.front().page_id, out.front().slot}
                           : varheap::VarHeapPtr{};
}

std::uint32_t Length(storage::PageStore& store, PageId root) {
    auto pages = varheap::ChainLength(store, root);
    EXPECT_TRUE(pages.ok()) << pages.status().message();
    return pages.ok() ? pages.value() : 0;
}

// ---- One dispatcher, its stamps published by hand --------------------------

class VarHeapReuseTest : public LockFamilyTest {
protected:
    void SetUp() override {
        LockFamilyTest::SetUp();
        txns_->SetUnitStamps(&stamps_);
        txns_->SetOwedValues(&owed_);
        dispatcher_->SetUnitStamps(&stamps_);
        store_.SetVarHeapReuse(&reuse_);
        Ok("CREATE TABLE k (id int64, s varchar(16), v int64) BTREE");
        // Three pages: rows 1 and 2, rows 3 and 4, row 5 in the tail.
        for (int id = 1; id <= 5; ++id) Ok(Insert("k", id, kOld));
        root_ = AccessIn(boot_->catalog, "k")->varheap_page_id;
        ASSERT_EQ(Length(store_, root_), 3u);
    }
    void TearDown() override {
        store_.SetVarHeapReuse(nullptr);
        dispatcher_->SetUnitStamps(nullptr);
        txns_->SetOwedValues(nullptr);
        txns_->SetUnitStamps(nullptr);
    }
    std::string On(Session& s, const std::string& sql) {
        return dispatcher_->Dispatch(sql, &s).response;
    }
    void Ok(const std::string& sql, Session* s = nullptr) {
        const std::string reply = s != nullptr ? On(*s, sql) : Local(sql);
        ASSERT_FALSE(Starts(reply, "ERR")) << sql.substr(0, 80) << " -> " << reply;
    }
    // `ticks` of core 0 between statements; `quiet` false leaves its word, as
    // a unit that runs across them would.
    void Step(int ticks = 10, bool quiet = true) {
        for (int i = 0; i < ticks; ++i) {
            if (quiet) stamps_.PublishUnits(0, stamps_.Now());
            auto stepped = dispatcher_->StepOwedRelease(64);
            ASSERT_TRUE(stepped.ok()) << stepped.status().message();
        }
    }
    // Steps until the values `n` releases in all are out, and no further: the
    // pages they emptied are noted and not yet looked at.
    void StepUntilReleased(std::uint64_t n) {
        for (int i = 0; i < 20 && owed_.counters().released.values < n; ++i) Step(1);
        ASSERT_EQ(owed_.counters().released.values, n);
    }
    std::uint64_t Oid() { return AccessIn(boot_->catalog, "k")->oid; }
    // Steps, an append of 3,000 bytes asked for before each, until `n` superseded
    // slots are handed over and none is taken.
    void StepUntilHanded(std::size_t n) {
        for (int i = 0; i < 20 && reuse_.HandedOwners().empty(); ++i) {
            for (std::size_t k = 0; k < n; ++k) {
                ASSERT_FALSE(reuse_.TakeHanded(Oid(), 3000).has_value());
            }
            Step(1);
        }
        ASSERT_EQ(reuse_.HandedOwners().size(), 1u) << "nothing was handed over";
    }
    varheap::VarHeapPtr At(std::uint64_t key) { return SlotOf(store_, boot_->catalog, "k", key); }
    PageId Of(std::uint64_t key) { return At(key).page_id; }
    varheap::PageReuse::Counters Pages() { return reuse_.counters(); }

    sched::UnitStamps stamps_{1};
    txn::OwedValues owed_{1};
    varheap::PageReuse reuse_{1};
    PageId root_ = kInvalidPageId;
};

TEST_F(VarHeapReuseTest, AnEmptiedPageIsSetBackAndTakesTheNextAppendsAheadOfTheTail) {
    const PageId first = Of(1);
    const PageId tail = Of(5);
    Ok("UPDATE k SET s = 'in' WHERE id <= 2");
    Step();
    EXPECT_EQ(Pages().set_back, 1u);
    EXPECT_EQ(Pages().listed, 1u);
    EXPECT_EQ(Pages().pending, 0u);
    EXPECT_EQ(Length(store_, root_), 3u) << "the set-back lost the chain's link";
    Ok(Insert("k", 6, kNew));
    Ok(Insert("k", 7, kNew));
    EXPECT_EQ(Of(6), first);
    EXPECT_EQ(Of(7), first);
    EXPECT_EQ(store_.VarHeapTailHint(root_), tail) << "the tail's hint moved off the tail (SB7)";
    Ok(Insert("k", 8, kNew));
    EXPECT_EQ(Of(8), tail) << "a full page was not left for the tail";
    EXPECT_EQ(Pages().listed, 0u);
    EXPECT_EQ(Length(store_, root_), 3u);
    for (int id : {3, 5}) {
        EXPECT_NE(Local("SELECT s FROM k WHERE id = " + std::to_string(id)).find(kOld),
                  std::string::npos);
    }
    for (int id : {6, 7, 8}) {
        EXPECT_NE(Local("SELECT s FROM k WHERE id = " + std::to_string(id)).find(kNew),
                  std::string::npos);
    }
    const std::string meta = Local("SHOW META");
    EXPECT_EQ(testing_view::MetaField(meta, "varheap_pages_set_back"), "1");
    EXPECT_EQ(testing_view::MetaField(meta, "varheap_pages_listed"), "0");
}

// H3, in small: a relation rewritten whole keeps to two copies of its values,
// and the page or two a pass leaves part filled.
TEST_F(VarHeapReuseTest, ARelationRewrittenWholeStopsGrowing) {
    std::string lengths;
    std::uint32_t tenth = 0;
    std::uint32_t last = 0;
    for (int pass = 1; pass <= 40; ++pass) {
        Ok("UPDATE k SET s = '" + std::string(3000, static_cast<char>('a' + pass % 26)) +
           "' WHERE id >= 1");
        Step();
        last = Length(store_, root_);
        lengths += " " + std::to_string(last);
        if (pass == 10) tenth = last;
    }
    EXPECT_LE(tenth, 7u) << lengths;
    EXPECT_EQ(last, tenth) << lengths;
}

// Y13 (R4): the tail is never set back; the append that leaves it behind
// notes it.
TEST_F(VarHeapReuseTest, Y13AnEmptiedTailIsSetBackOnlyOnceTheChainHasGrownPastIt) {
    const PageId tail = Of(5);
    Ok(Insert("k", 6, kOld));
    ASSERT_EQ(Of(6), tail);
    Ok("UPDATE k SET s = 'in' WHERE id >= 5");
    Step();
    EXPECT_EQ(Pages().noted, 0u);
    EXPECT_EQ(Pages().set_back, 0u) << "the tail was set back";
    Ok(Insert("k", 7, kOther));  // the tail has no room: the chain grows
    EXPECT_EQ(Length(store_, root_), 4u);
    Step();
    EXPECT_EQ(Pages().set_back, 1u) << "a tail emptied before the growth was noted by no one";
    Ok(Insert("k", 8, kNew));
    EXPECT_EQ(Of(8), tail);
}

TEST_F(VarHeapReuseTest, AnAppendThatLandsBeforeTheLookKeepsItsPage) {
    Ok("UPDATE k SET s = 'in' WHERE id <= 2");
    Step();
    Ok(Insert("k", 6, kOld));
    const PageId page = Of(6);
    Ok("UPDATE k SET s = 'in' WHERE id = 6");
    StepUntilReleased(3);
    ASSERT_EQ(Pages().pending, 1u) << "listed and noted at once";
    ASSERT_EQ(Pages().listed, 1u);
    Ok(Insert("k", 7, kNew));
    ASSERT_EQ(Of(7), page);
    Step();
    EXPECT_EQ(Pages().set_back, 1u) << "a page with a live value was set back";
    EXPECT_EQ(Pages().pending, 0u);
    EXPECT_NE(Local("SELECT s FROM k WHERE id = 7").find(kNew), std::string::npos);
}

// A listed page that does not read is offered no more, and fails no write.
TEST_F(VarHeapReuseTest, AListedPageThatDoesNotReadIsPassedOver) {
    const std::uint64_t oid = AccessIn(boot_->catalog, "k")->oid;
    constexpr PageId kAbsent = 900'000;
    reuse_.Note(oid, kAbsent);
    ASSERT_EQ(reuse_.TakeNoted(oid), kAbsent);
    reuse_.Settle(oid, kAbsent, /*empty=*/true);
    ASSERT_EQ(reuse_.TakeAwaiting(oid), kAbsent);
    reuse_.List(oid, kAbsent);
    Ok(Insert("k", 6, kNew));
    EXPECT_EQ(Pages().listed, 0u);
    EXPECT_NE(Local("SELECT s FROM k WHERE id = 6").find(kNew), std::string::npos);
}

// A mount remembers no tail, so the next append walks the chain from its root.
// The pages emptied before are noted by that walk; one tracked already, one
// with a live value and an emptied tail are not. One set back before the
// mount is offered again with nothing logged.
TEST_F(VarHeapReuseTest, TheWalkToAForgottenTailNotesTheEmptiedPagesOfItsChain) {
    const PageId first = Of(1);
    store_.SetVarHeapReuse(nullptr);  // as releases no one notes
    Ok("UPDATE k SET s = 'in' WHERE id <= 2");
    Step();
    store_.SetVarHeapReuse(&reuse_);
    Ok(Insert("k", 6, kOld));  // the tail is remembered, and now full
    ASSERT_EQ(Pages().noted, 0u);
    store_.SetVarHeapTailHint(root_, kInvalidPageId);
    Ok(Insert("k", 7, kOld));
    EXPECT_EQ(Pages().noted, 1u);
    const auto oid = AccessIn(boot_->catalog, "k")->oid;
    const auto walk = [&] {
        store_.SetVarHeapTailHint(root_, kInvalidPageId);
        ASSERT_TRUE(varheap::FindTail(store_, root_, oid).ok());
    };
    walk();
    EXPECT_EQ(Pages().noted, 1u) << "a page noted was noted again";
    Step();
    EXPECT_EQ(Pages().set_back, 1u);
    ASSERT_EQ(Pages().listed, 1u);
    Ok("UPDATE k SET s = 'in' WHERE id = 7");  // the tail's one value
    Step();
    walk();
    EXPECT_EQ(Pages().noted, 1u) << "the tail, or a page offered to appends, was noted";
    reuse_.Forget(oid);
    walk();
    EXPECT_EQ(Pages().noted, 2u);
    const wal::Lsn logged = wal_->appended_lsn();
    Step();
    EXPECT_EQ(Pages().listed, 1u);
    EXPECT_EQ(wal_->appended_lsn(), logged) << "a page already empty was logged";
    Ok(Insert("k", 8, kNew));
    EXPECT_EQ(Of(8), first);
    EXPECT_EQ(Length(store_, root_), 4u);
}

// OW1: a declaration relation's writers hold no stamp, so its pages are never
// set back.
TEST_F(VarHeapReuseTest, ADeclarationRelationsPageIsForgotten) {
    reuse_.Note(*std::ranges::begin(exec::kVarHeapCatalogRelations), 900'000);
    ASSERT_EQ(Pages().pending, 1u);
    Step(1);
    EXPECT_EQ(Pages().pending, 0u);
    EXPECT_EQ(Pages().lost, 0u) << "the page was looked at";
}

// Y10 (SB6's second ask): the driver looks between an append's candidate and
// its hold. Landed there, the append's value would be one no look saw.
TEST_F(VarHeapReuseTest, Y10AnAppendWhoseCandidateWasLookedAtMeanwhileGoesElsewhere) {
    Ok("UPDATE k SET s = 'in' WHERE id <= 2");
    Step();
    Ok(Insert("k", 6, kOld));
    const PageId page = Of(6);
    Ok("UPDATE k SET s = 'in' WHERE id = 6");
    StepUntilReleased(3);
    ASSERT_EQ(Pages().listed, 1u);
    bool fired = false;
    reuse_.SetCandidateSeamForTest([&] {
        if (std::exchange(fired, true)) return;
        Step(1);
        EXPECT_EQ(Pages().listed, 0u) << "the look left the page on the list (SB2)";
    });
    Ok(Insert("k", 7, kNew));
    reuse_.SetCandidateSeamForTest(nullptr);
    ASSERT_TRUE(fired);
    EXPECT_NE(Of(7), page) << "an append landed between the look and the set-back";
    Step();
    EXPECT_EQ(Pages().set_back, 2u);
    EXPECT_EQ(Pages().lost, 0u);
    EXPECT_NE(Local("SELECT s FROM k WHERE id = 7").find(kNew), std::string::npos);
}

// Y12 (SB4's order): a refused image leaves the page as it was.
TEST_F(VarHeapReuseTest, Y12ASetBackWhoseImageIsRefusedChangesNoByte) {
    const PageId first = Of(1);
    Ok("UPDATE k SET s = 'in' WHERE id <= 2");
    StepUntilReleased(2);
    const auto bytes = [&] {
        auto page = store_.GetForRead(first);
        EXPECT_TRUE(page.ok());
        return std::vector<std::byte>(page.value().bytes().begin(), page.value().bytes().end());
    };
    const std::vector<std::byte> before = bytes();
    (void)wal_->stream()->FailStop(Status::IoError("the cell's"));
    const auto oid = AccessIn(boot_->catalog, "k")->oid;
    EXPECT_FALSE(txn::SetBackVarHeapPage(store_, wal_.get(), oid, first).ok());
    EXPECT_TRUE(bytes() == before);
}

// Y14 (RL2 at the set-back), the oid: the relation is gone.
TEST_F(VarHeapReuseTest, Y14ADroppedRelationsPagesAreNotSetBack) {
    Ok("UPDATE k SET s = 'in' WHERE id <= 2");
    StepUntilReleased(2);
    Step(1);  // looked at, and awaiting
    ASSERT_EQ(Pages().pending, 1u);
    Ok("DROP TABLE k");
    Step();
    EXPECT_EQ(Pages().set_back, 0u) << "an image of a dropped relation's page was logged";
    EXPECT_EQ(Pages().pending, 0u) << "a dropped relation's pages are still tracked";
}

// The same, the `IX`: a drop under way holds its `X` and can be rolled back.
TEST_F(VarHeapReuseTest, Y14AnAwaitingPageWaitsForTheDropThatHoldsItsRelation) {
    Ok("UPDATE k SET s = 'in' WHERE id <= 2");
    StepUntilReleased(2);
    Step(1);
    Session ddl;
    Ok("BEGIN", &ddl);
    // The drop began after the page's stamp, so its `X` alone holds it back.
    Ok("DROP TABLE k", &ddl);
    Step();
    EXPECT_EQ(Pages().set_back, 0u) << "set back under a drop's X";
    EXPECT_EQ(Pages().pending, 1u);
    Ok("ROLLBACK", &ddl);
    Step();
    EXPECT_EQ(Pages().set_back, 1u);
}

TEST(VarHeapPageReuseTest, AFullTableDropsANoteAndCountsIt) {
    varheap::PageReuse reuse(1);
    for (std::size_t i = 0; i <= varheap::PageReuse::kMaxPages; ++i) {
        reuse.Note(7, static_cast<PageId>(100 + i));
    }
    EXPECT_EQ(reuse.counters().noted, varheap::PageReuse::kMaxPages);
    EXPECT_EQ(reuse.counters().dropped, 1u);
    reuse.Note(7, 100);  // tracked already
    EXPECT_EQ(reuse.counters().dropped, 1u);
    reuse.Forget(7);
    EXPECT_EQ(reuse.counters().pending, 0u);
    reuse.Note(7, 100);
    EXPECT_EQ(reuse.counters().pending, 1u);
}

// ---- A released slot filled again -------------------------------------------

// Z2: a value of the slot's length goes where the old one lay, beside the one
// still there, ahead of the tail; one of another length does not.
TEST_F(VarHeapReuseTest, AReleasedSlotBesideALiveValueTakesTheNextValueOfItsLength) {
    const varheap::VarHeapPtr first = At(1);
    const varheap::VarHeapPtr second = At(4);
    const PageId tail = Of(5);
    Ok("UPDATE k SET s = 'in' WHERE id = 1 OR id = 4");
    Step();
    EXPECT_EQ(Pages().slots_offered, 2u);
    EXPECT_EQ(Pages().slots_pending, 0u);
    EXPECT_EQ(Pages().set_back, 0u);
    Ok(Insert("k", 6, kOther));
    EXPECT_EQ(Of(6), tail) << "a slot took a value of another length";
    Ok(Insert("k", 7, kNew));
    Ok(Insert("k", 8, kNew));
    EXPECT_EQ(At(7), first);
    EXPECT_EQ(At(8), second);
    EXPECT_EQ(store_.VarHeapTailHint(root_), tail) << "the tail's hint moved off the tail";
    EXPECT_EQ(Length(store_, root_), 3u);
    for (int id : {2, 3, 5}) {
        EXPECT_NE(Local("SELECT s FROM k WHERE id = " + std::to_string(id)).find(kOld),
                  std::string::npos)
            << "a neighbour changed: " << id;
    }
    for (int id : {7, 8}) {
        EXPECT_NE(Local("SELECT s FROM k WHERE id = " + std::to_string(id)).find(kNew),
                  std::string::npos);
    }
    const std::string meta = Local("SHOW META");
    EXPECT_EQ(testing_view::MetaField(meta, "varheap_slots_noted"), "2");
    EXPECT_EQ(testing_view::MetaField(meta, "varheap_slots_filled"), "2");
    EXPECT_EQ(testing_view::MetaField(meta, "varheap_slots_offered"), "0");
    EXPECT_EQ(testing_view::MetaField(meta, "varheap_slots_refused"), "0");
}

// H4's answer, in small: rows updated one at a time out of order leave pages
// half dead, and the chain keeps to them.
TEST_F(VarHeapReuseTest, ARelationUpdatedOutOfOrderStopsGrowing) {
    std::uint32_t tenth = 0;
    for (int i = 1; i <= 60; ++i) {
        Ok("UPDATE k SET s = '" + std::string(3000, static_cast<char>('a' + i % 26)) +
           "' WHERE id = " + std::to_string(1 + (i * 3) % 5));
        Step();
        if (i == 10) tenth = Length(store_, root_);
    }
    EXPECT_EQ(Length(store_, root_), tenth);
    EXPECT_LE(tenth, 4u);
    EXPECT_EQ(Pages().slots_refused, 0u);
}

// Z5 (SF5), a slot offered: its page is emptied, set back and filled, and the
// value now under the slot's number is released. That release has had no grace.
TEST_F(VarHeapReuseTest, Z5ASlotOfferedBeforeItsPageWasSetBackIsOfferedNoMore) {
    const varheap::VarHeapPtr slot = At(1);
    ASSERT_EQ(slot.slot, 0u);
    Ok("UPDATE k SET s = 'in' WHERE id = 1");
    Step();
    ASSERT_EQ(Pages().slots_offered, 1u);
    Ok("UPDATE k SET s = 'in' WHERE id = 2");
    Step();
    ASSERT_EQ(Pages().set_back, 1u);
    EXPECT_EQ(Pages().slots_offered, 0u);
    Ok(Insert("k", 6, kOld));
    Ok(Insert("k", 7, kOld));
    ASSERT_EQ(At(6), slot);
    ASSERT_EQ(Of(7), slot.page_id);
    Ok("UPDATE k SET s = 'in' WHERE id = 6");
    StepUntilReleased(3);
    Ok(Insert("k", 8, kNew));
    EXPECT_NE(At(8), slot) << "filled through an offer its page's set-back ended";
    Step();
    Ok(Insert("k", 9, kNew));
    EXPECT_EQ(At(9), slot);
}

// The same, a slot claimed: the look comes between the claim and the page's
// hold. The set-back itself waits for the append, whose transaction is a unit.
TEST_F(VarHeapReuseTest, Z5AClaimItsPagesLookTookBackFillsNothing) {
    const PageId page = Of(5);
    Ok("UPDATE k SET s = 'in' WHERE id = 5");
    Step();
    ASSERT_EQ(Pages().slots_offered, 1u);
    Session t;
    Ok("BEGIN", &t);
    Ok(Insert("k", 6, kOther), &t);
    Ok(Insert("k", 7, kOther));  // the chain grows past the page
    ASSERT_NE(Of(7), page);
    bool fired = false;
    reuse_.SetCandidateSeamForTest([&] {
        if (std::exchange(fired, true)) return;
        EXPECT_EQ(Pages().slots_offered, 0u) << "a claimed slot is still offered";
        Ok("ROLLBACK", &t);
        ASSERT_EQ(Pages().pending, 1u) << "the rollback did not empty the page";
        Step(1);
    });
    Ok(Insert("k", 8, kNew));
    reuse_.SetCandidateSeamForTest(nullptr);
    ASSERT_TRUE(fired);
    EXPECT_EQ(Pages().slots_filled, 0u) << "filled between the look and the set-back";
    EXPECT_NE(Of(8), page);
    Step();
    EXPECT_EQ(Pages().set_back, 1u);
    EXPECT_EQ(Pages().lost, 0u);
    EXPECT_NE(Local("SELECT s FROM k WHERE id = 8").find(kNew), std::string::npos);
}

// SF4: an append outside a transaction (`ALTER COLUMN ... TYPE`'s) takes the
// tail, its records not going in under the hold.
TEST_F(VarHeapReuseTest, AnAppendThatMayNotReuseLeavesAnOfferedSlotAlone) {
    Ok("UPDATE k SET s = 'in' WHERE id = 1");
    Step();
    ASSERT_EQ(Pages().slots_offered, 1u);
    const std::vector<std::byte> value(3000, std::byte{'n'});
    auto appended =
        varheap::ChainAppend(store_, root_, value, AccessIn(boot_->catalog, "k")->oid);
    ASSERT_TRUE(appended.ok()) << appended.status().message();
    EXPECT_EQ(appended.value().ptr.page_id, Of(5));
    EXPECT_EQ(Pages().slots_offered, 1u);
}

// A declaration relation's slot is offered to no one.
TEST_F(VarHeapReuseTest, ADeclarationRelationsSlotIsForgotten) {
    reuse_.NoteSlot(*std::ranges::begin(exec::kVarHeapCatalogRelations), 3000, {900'000, 0});
    Step();
    EXPECT_EQ(Pages().slots_offered + Pages().slots_pending, 0u);
}

// SF1: a slot released again was noted when its value went, and once it is
// filled a second note would offer a live value's slot.
TEST_F(VarHeapReuseTest, ASlotReleasedAgainIsNotNotedAgain) {
    const varheap::VarHeapPtr slot = At(1);
    for (int i = 0; i < 2; ++i) {
        ASSERT_TRUE(txn::ReleaseVarHeapSlot(store_, wal_.get(), wal::kNoTxnId, slot.page_id,
                                            slot.slot)
                        .ok());
        Step();
    }
    EXPECT_EQ(Pages().slots_noted, 1u);
}

// An offered slot whose page does not read is given up, and fails no write.
TEST_F(VarHeapReuseTest, AnOfferedSlotWhosePageDoesNotReadIsPassedOver) {
    const std::uint64_t oid = AccessIn(boot_->catalog, "k")->oid;
    reuse_.NoteSlot(oid, 3000, {900'000, 0});
    Step();
    ASSERT_EQ(Pages().slots_offered, 1u);
    Ok(Insert("k", 6, kNew));
    EXPECT_EQ(Pages().slots_offered, 0u);
    EXPECT_NE(Local("SELECT s FROM k WHERE id = 6").find(kNew), std::string::npos);
}

// A dropped relation's slots go with its pages.
TEST_F(VarHeapReuseTest, ADroppedRelationsSlotsAreForgotten) {
    const auto oid = AccessIn(boot_->catalog, "k")->oid;
    reuse_.NoteSlot(oid + 1, 3000, {900'000, 0});
    Ok("UPDATE k SET s = 'in' WHERE id = 1");
    Step();
    ASSERT_EQ(Pages().slots_offered, 2u);
    reuse_.Forget(oid);
    EXPECT_FALSE(reuse_.ClaimSlot(oid, 3000).has_value());
    EXPECT_TRUE(reuse_.ClaimSlot(oid + 1, 3000).has_value()) << "another relation's went too";
}

// ---- A superseded value's slot handed over (VHEAP-AA-001-S6, HD1 to HD6) -------

// The values superseded are ready and appends of their length are coming: the
// next takes one's slot unreleased, and the one none takes is released.
TEST_F(VarHeapReuseTest, ASupersededValuesSlotIsHandedToTheNextAppendOfItsLength) {
    const varheap::VarHeapPtr first = At(1);
    const varheap::VarHeapPtr second = At(4);
    Ok("UPDATE k SET s = 'in' WHERE id = 1 OR id = 4");
    StepUntilHanded(2);
    EXPECT_EQ(owed_.counters().released.values, 0u);
    EXPECT_EQ(owed_.counters().pending.values, 2u);
    Ok(Insert("k", 6, kNew));
    EXPECT_TRUE(At(6) == first || At(6) == second);
    EXPECT_EQ(Pages().slots_handed, 1u);
    EXPECT_EQ(Pages().slots_filled, 1u);
    EXPECT_EQ(Pages().slots_noted, 0u) << "the slot was released on its way";
    for (int id : {2, 3, 5}) {
        EXPECT_NE(Local("SELECT s FROM k WHERE id = " + std::to_string(id)).find(kOld),
                  std::string::npos)
            << "a neighbour changed: " << id;
    }
    EXPECT_NE(Local("SELECT s FROM k WHERE id = 6").find(kNew), std::string::npos);
    Step(1);  // taken back, and released
    EXPECT_EQ(Pages().slots_noted, 1u);
    EXPECT_EQ(owed_.counters().released.values, 2u);
    EXPECT_EQ(owed_.counters().pending.values, 0u);
    EXPECT_EQ(Length(store_, root_), 3u);
}

// HD1: an older reader names the value still, whatever appends ask for.
TEST_F(VarHeapReuseTest, AValueAnOlderReaderStillNeedsIsNotHandedOver) {
    Session reader;
    Ok("BEGIN ISOLATION LEVEL REPEATABLE READ READ ONLY", &reader);
    EXPECT_NE(On(reader, "SELECT s FROM k WHERE id = 1").find(kOld), std::string::npos);
    Ok("UPDATE k SET s = 'in' WHERE id = 1");
    for (int i = 0; i < 12; ++i) {
        ASSERT_FALSE(reuse_.TakeHanded(Oid(), 3000).has_value()) << "under the reader";
        Step(1);
    }
    EXPECT_NE(On(reader, "SELECT s FROM k WHERE id = 1").find(kOld), std::string::npos);
    Ok("COMMIT", &reader);
    StepUntilHanded(1);
}

// HD1's second sentence: the filler rolls back. The slot is released as any append's is, and its
// own grace comes before it is offered again.
TEST_F(VarHeapReuseTest, AHandedSlotWhoseFillRollsBackIsReleasedAndWaitsItsGrace) {
    const varheap::VarHeapPtr first = At(1);
    Ok("UPDATE k SET s = 'in' WHERE id = 1");
    StepUntilHanded(1);
    Session t;
    Ok("BEGIN", &t);
    Ok(Insert("k", 6, kNew), &t);
    ASSERT_EQ(Pages().slots_handed, 1u);
    Ok("ROLLBACK", &t);
    EXPECT_EQ(Pages().slots_noted, 1u);
    Ok(Insert("k", 7, kNew));
    EXPECT_NE(At(7), first) << "filled before the rollback's grace";
    Step();
    Ok(Insert("k", 8, kNew));
    EXPECT_EQ(At(8), first);
}

// HD5: the relation dropped, its handed slots go with it and are no longer owed.
TEST_F(VarHeapReuseTest, ADroppedRelationsHandedSlotsAreForgotten) {
    const std::uint64_t oid = Oid();
    Ok("UPDATE k SET s = 'in' WHERE id = 1");
    StepUntilHanded(1);
    Ok("DROP TABLE k");
    Step(2);
    EXPECT_FALSE(reuse_.TakeHanded(oid, 3000).has_value());
    EXPECT_EQ(owed_.counters().forgotten.values, 1u);
    EXPECT_EQ(owed_.counters().pending.values, 0u);
}

// HD6: taken back before any relation's ready values are served, which would
// otherwise take every step while they last.
TEST_F(VarHeapReuseTest, AHandedSlotNotTakenIsTakenBackAheadOfABusierRelation) {
    Ok("CREATE TABLE u (id int64, s varchar(16), v int64) BTREE");
    for (int i = 1; i <= 8; ++i) Ok(Insert("u", i, kOld));
    Ok("UPDATE k SET s = 'in' WHERE id = 1");
    StepUntilHanded(1);
    Ok("UPDATE u SET s = 'in' WHERE id >= 1");
    for (int i = 0; i < 4; ++i) {  // every stage, and no release
        stamps_.PublishUnits(0, stamps_.Now());
        ASSERT_TRUE(dispatcher_->StepOwedRelease(0).ok());
    }
    ASSERT_EQ(owed_.ReadyRelations().size(), 1u);
    ASSERT_EQ(reuse_.HandedOwners().size(), 1u);
    ASSERT_TRUE(dispatcher_->StepOwedRelease(1).ok());
    EXPECT_TRUE(reuse_.HandedOwners().empty());
    EXPECT_EQ(owed_.counters().released.values, 1u);
}

// A chain of chunks is released a chunk at a time, as before.
TEST_F(VarHeapReuseTest, ALongValueIsNeverHandedOver) {
    Ok(Insert("k", 6, std::string(20000, 'q')));
    Ok("UPDATE k SET s = 'in' WHERE id = 6");
    for (int i = 0; i < 12; ++i) {
        ASSERT_FALSE(reuse_.TakeHanded(Oid(), static_cast<std::uint16_t>(20000)).has_value());
        Step(1);
    }
    EXPECT_EQ(owed_.counters().released.values, 1u);
}

TEST(VarHeapPageReuseTest, AClaimIsOneAppendsAndEndsOnce) {
    varheap::PageReuse reuse(1);
    for (std::uint16_t slot : {3, 1}) reuse.NoteSlot(7, 100, {50, slot});
    reuse.NoteSlot(7, 101, {40, 0});
    EXPECT_FALSE(reuse.ClaimSlot(7, 100).has_value()) << "offered before its grace";
    reuse.CloseSlotBatch([] { return std::uint64_t{9}; });
    reuse.NoteSlot(7, 100, {50, 2});
    reuse.CloseSlotBatch([] { return std::uint64_t{10}; });
    EXPECT_EQ(reuse.SlotStamp(), 9u) << "a second batch closed over the first";
    EXPECT_FALSE(reuse.OfferSlots());
    EXPECT_FALSE(reuse.SlotStamp().has_value());
    const auto one = reuse.ClaimSlot(7, 100);
    const auto two = reuse.ClaimSlot(7, 100);
    ASSERT_TRUE(one.has_value() && two.has_value());
    EXPECT_EQ(*one, (varheap::VarHeapPtr{50, 1}));
    EXPECT_EQ(*two, (varheap::VarHeapPtr{50, 3}));
    EXPECT_FALSE(reuse.ClaimSlot(7, 100).has_value());
    EXPECT_TRUE(reuse.EndClaim(7, 100, *one));
    EXPECT_FALSE(reuse.EndClaim(7, 100, *one));
    EXPECT_EQ(reuse.counters().slots_filled, 1u);
}

TEST(VarHeapPageReuseTest, AFullTableDropsASlotAndCountsIt) {
    varheap::PageReuse reuse(1);
    for (std::size_t i = 0; i <= varheap::PageReuse::kMaxSlots; ++i) {
        reuse.NoteSlot(7, 100, {static_cast<PageId>(100 + i), 0});
    }
    EXPECT_EQ(reuse.counters().slots_noted, varheap::PageReuse::kMaxSlots);
    EXPECT_EQ(reuse.counters().slots_dropped, 1u);
    // Offered and asked for by no append, they give way to another relation's.
    reuse.CloseSlotBatch([] { return std::uint64_t{1}; });
    while (reuse.OfferSlots()) {
    }
    for (std::uint16_t slot : {0, 1}) reuse.NoteSlot(8, 50, {10, slot});
    EXPECT_EQ(reuse.counters().slots_dropped, 3u);
    EXPECT_EQ(reuse.counters().slots_pending, 2u);
    EXPECT_EQ(reuse.counters().slots_offered, varheap::PageReuse::kMaxSlots - 2);
    reuse.Forget(7);
    EXPECT_EQ(reuse.counters().slots_offered, 0u);
    EXPECT_EQ(reuse.counters().slots_pending, 2u);
}

// ---- Y8: the Cabin optimizer's build, the one walk with no lock and no view -

class VarHeapReuseBuildTest : public VarHeapReuseTest {
protected:
    stats::CabinStore* Cabins() override { return &cabins_; }
    // Runs `under` while a build holds a copy of row 1 it has not decoded, and
    // expects the build to end with that value not read.
    void BuildAcross(const std::function<void()>& under);
    sched::ManualClock manual_{1};
    stats::OptimizerSignals signals_{&manual_, 600'000'000'000ULL};
    stats::CabinStore cabins_;
};

// SB3's stamp (R2): the build copied row 1 and is held before its decode; the
// row is deleted and retired, which takes no grace, and its page emptied.
TEST_F(VarHeapReuseBuildTest, Y8APageABuildHoldsAPointerIntoIsNotSetBackUnderIt) {
    BuildAcross([&] {
        Ok("DELETE FROM k WHERE id <= 2");
        // Each names a deleted key: its tombstone is retired, values and all.
        Ok(Insert("k", 1, "in"));
        Ok(Insert("k", 2, "in"));
        ASSERT_EQ(Pages().pending, 1u) << "the page was not emptied";
        Step(10, /*quiet=*/false);
        EXPECT_EQ(Pages().set_back, 0u) << "set back under a unit that holds a pointer into it";
        Ok(Insert("k", 9, kNew));
    });
    Step();
    EXPECT_EQ(Pages().set_back, 1u);
}

// Z3 (SF2, R2): the same with row 2 alive, so that the slot alone is free.
TEST_F(VarHeapReuseBuildTest, Z3ASlotABuildHoldsAPointerToIsNotFilledUnderIt) {
    const varheap::VarHeapPtr slot = At(1);
    BuildAcross([&] {
        Ok("DELETE FROM k WHERE id = 1");
        Ok(Insert("k", 1, "in"));
        ASSERT_EQ(Pages().slots_noted, 1u) << "the slot was not released";
        Step(10, /*quiet=*/false);
        EXPECT_EQ(Pages().slots_offered, 0u) << "offered under a unit that holds its pointer";
        Ok(Insert("k", 9, kNew));
    });
    EXPECT_NE(At(9), slot);
    Step();
    Ok(Insert("k", 10, kNew));
    EXPECT_EQ(At(10), slot);
}

void VarHeapReuseBuildTest::BuildAcross(const std::function<void()>& under) {
    cabins_.set_signals(&signals_);
    dispatcher_->set_optimizer_signals(&signals_);
    dispatcher_->set_cabin_optimizer_enabled(true);
    const auto oid = AccessIn(boot_->catalog, "k")->oid;
    auto cabin = boot_->catalog.CreateCabin(oid, /*col_pos=*/1, catalog::kCabinOriginAuto);
    ASSERT_TRUE(cabin.ok()) << cabin.status().message();
    Ok("CREATE PLAN serve FOR SELECT * FROM k WHERE s = 'any' VARIANT v ELSE ORDER (k) "
       "ACCESS k CABIN (s)");
    Ok("SELECT * FROM k WHERE s = 'aaa'");
    ASSERT_EQ(cabins_.SightedUnobservedOf(cabin.value()).size(), 1u);

    stats::CabinOptimizer controller;
    exec::CabinOptimizerExecutor executor(boot_->catalog, store_, cabins_, controller, &*txns_);
    bool fired = false;
    executor.SetStagedSeamForTest([&] {
        if (!std::exchange(fired, true)) under();
    });
    stats::ActionItem action;
    action.action = stats::CabinAction::kExtend;
    action.reason = stats::ActionReason::kCoverageExpansion;
    action.cabin_id = cabin.value();
    action.rel_oid = oid;
    action.col_pos = 1;
    stamps_.PublishUnits(0, stamps_.Now());  // the build's unit begins
    (void)executor.Apply({action}, [] { return true; });
    ASSERT_TRUE(fired);
    // Row 1's value was released under the build, so it read nothing there; the
    // slot given to row 9, it would have answered row 9's.
    EXPECT_EQ(executor.counters().build_failures + executor.counters().builds_deferred, 1u)
        << "the build read a value through a pointer whose row was gone";
}

// ---- The crash cells ---------------------------------------------------------

class VarHeapReuseCrashTest : public ::testing::Test {
protected:
    void SetUp() override {
        TwoCoreRig::Options options;
        options.file_backed = true;
        options.unit_stamps = true;
        auto opened = TwoCoreRig::Open(options);
        ASSERT_TRUE(opened.ok()) << opened.status().message();
        rig_ = std::move(opened.value());
    }
    CommandDispatcher& d() { return rig_->core(0).dispatcher(); }
    void Step(int ticks) {
        for (int i = 0; i < ticks; ++i) {
            rig_->unit_stamps()->PublishUnits(0, rig_->unit_stamps()->Now());
            rig_->unit_stamps()->PublishUnits(1, rig_->unit_stamps()->Now());
            auto stepped = d().StepOwedRelease(256);
            ASSERT_TRUE(stepped.ok()) << stepped.status().message();
        }
    }
    varheap::PageReuse::Counters Pages() { return rig_->varheap_reuse()->counters(); }
    std::unique_ptr<TwoCoreRig> rig_;
};

// SB3's stamp (R3): a rollback released its page and has not appended its
// `TXN_ABORT`. A mount takes it for a loser and releases its slots again.
TEST_F(VarHeapReuseCrashTest, Y9APageARollbackEmptiedIsNotSetBackBeforeItsAbortRecord) {
    CurrentCoreGuard as(0);
    crash_rig::Ok(d(), "CREATE TABLE t (id int64, s varchar(16), v int64) BTREE");
    Session t;
    crash_rig::Ok(d(), "BEGIN", &t);
    for (int id : {1, 2, 3}) crash_rig::Ok(d(), Insert("t", id, kOld), &t);
    crash_rig::TempDir crash;
    bool fired = false;
    rig_->core(0).transactions().SetBeforeAbortRecordSeamForTest([&] {
        if (std::exchange(fired, true)) return;
        ASSERT_EQ(Pages().pending, 1u) << "the rollback emptied no page";
        Step(10);
        EXPECT_EQ(Pages().set_back, 0u) << "set back before the rollback's TXN_ABORT";
        crash_rig::Ok(d(), Insert("t", 50, kNew));
        crash_rig::Ok(d(), Insert("t", 51, kNew));
        ASSERT_TRUE(rig_->Snapshot(crash.path).ok());
    });
    crash_rig::Ok(d(), "ROLLBACK", &t);
    rig_->core(0).transactions().SetBeforeAbortRecordSeamForTest(nullptr);
    ASSERT_TRUE(fired);
    Step(10);
    EXPECT_EQ(Pages().set_back, 1u) << "the page was not set back after the rollback ended";

    auto mounted = crash_rig::Mount(crash.path);
    ASSERT_TRUE(mounted.ok()) << mounted.status().message();
    EXPECT_EQ(crash_rig::Ids(mounted.value()->dispatcher(), "SELECT id FROM t"),
              (std::vector<std::uint64_t>{50, 51}));
    for (const char* id : {"50", "51"}) {
        EXPECT_EQ(mounted.value()->dispatcher().Dispatch("SELECT s FROM t WHERE id = " +
                                                         std::string(id)).response,
                  "s\\n" + kNew);
    }
}

// Z4 (SF2, R3): the same with a committed value beside the rollback's, so that
// its slot alone is free. Filled now, the mount would release the value in it.
TEST_F(VarHeapReuseCrashTest, Z4ASlotARollbackReleasedIsNotFilledBeforeItsAbortRecord) {
    CurrentCoreGuard as(0);
    crash_rig::Ok(d(), "CREATE TABLE t (id int64, s varchar(16), v int64) BTREE");
    crash_rig::Ok(d(), Insert("t", 1, kOld));
    Session t;
    crash_rig::Ok(d(), "BEGIN", &t);
    crash_rig::Ok(d(), Insert("t", 2, kOld), &t);
    crash_rig::TempDir crash;
    bool fired = false;
    rig_->core(0).transactions().SetBeforeAbortRecordSeamForTest([&] {
        if (std::exchange(fired, true)) return;
        ASSERT_EQ(Pages().slots_noted, 1u) << "the rollback released no slot";
        Step(10);
        EXPECT_EQ(Pages().slots_offered, 0u) << "offered before the rollback's TXN_ABORT";
        crash_rig::Ok(d(), Insert("t", 50, kNew));
        ASSERT_TRUE(rig_->Snapshot(crash.path).ok());
    });
    crash_rig::Ok(d(), "ROLLBACK", &t);
    rig_->core(0).transactions().SetBeforeAbortRecordSeamForTest(nullptr);
    ASSERT_TRUE(fired);
    Step(10);
    EXPECT_EQ(Pages().slots_offered, 1u) << "not offered after the rollback ended";

    auto mounted = crash_rig::Mount(crash.path);
    ASSERT_TRUE(mounted.ok()) << mounted.status().message();
    for (const auto& [id, value] : {std::pair{"1", kOld}, {"50", kNew}}) {
        EXPECT_EQ(mounted.value()->dispatcher().Dispatch("SELECT s FROM t WHERE id = " +
                                                         std::string(id)).response,
                  "s\\n" + value);
    }
}

// Z6 (SF6, the record): a slot released, filled, its fill rolled back, and
// filled by a committed row, cut at every record.
TEST_F(VarHeapReuseCrashTest, Z6EveryCutAcrossASlotsFillsKeepsWhatIsCommitted) {
    crash_rig::TempDir before;
    crash_rig::TempDir after;
    {
        CurrentCoreGuard as(0);
        crash_rig::Ok(d(), "CREATE TABLE t (id int64, s varchar(16), v int64) BTREE");
        for (int id : {1, 2, 3}) crash_rig::Ok(d(), Insert("t", id, kOld));
        ASSERT_TRUE(rig_->Snapshot(before.path).ok());
        const varheap::VarHeapPtr slot = SlotOf(rig_->store(), rig_->core(0).catalog(), "t", 1);
        crash_rig::Ok(d(), "UPDATE t SET s = 'in' WHERE id = 1");
        Step(12);
        ASSERT_EQ(Pages().slots_offered, 1u);
        Session t;
        crash_rig::Ok(d(), "BEGIN", &t);
        crash_rig::Ok(d(), Insert("t", 10, kOld), &t);
        ASSERT_EQ(Pages().slots_filled, 1u);
        crash_rig::Ok(d(), "ROLLBACK", &t);
        Step(12);
        crash_rig::Ok(d(), Insert("t", 11, kNew));
        ASSERT_EQ(Pages().slots_filled, 2u);
        ASSERT_EQ(SlotOf(rig_->store(), rig_->core(0).catalog(), "t", 11), slot);
        // And once more, by an `UPDATE`, whose row record follows the fill's.
        crash_rig::Ok(d(), "UPDATE t SET s = 'in' WHERE id = 11");
        Step(12);
        crash_rig::Ok(d(), "UPDATE t SET s = '" + kNew + "' WHERE id = 3");
        ASSERT_EQ(Pages().slots_filled, 3u);
        ASSERT_TRUE(rig_->Snapshot(after.path).ok());
        rig_.reset();
    }
    std::size_t whole_eleven = 0;
    std::size_t last = 0;
    crash_rig::CutEverywhere(before.path, after.path, [&](Expeditor& db, bool,
                                                          const std::string& where) {
        CurrentCoreGuard as(0);
        SCOPED_TRACE(where);
        const auto read = [&](std::uint64_t id) {
            return db.dispatcher()
                .Dispatch("SELECT s FROM t WHERE id = " + std::to_string(id))
                .response;
        };
        const std::vector<std::uint64_t> ids =
            crash_rig::Ids(db.dispatcher(), "SELECT id FROM t ORDER BY id");
        const bool eleven = ids.size() == 4;
        ASSERT_TRUE(ids == (std::vector<std::uint64_t>{1, 2, 3}) ||
                    ids == (std::vector<std::uint64_t>{1, 2, 3, 11}));
        const std::string one = read(1);
        EXPECT_TRUE(one == "s\\nin" || (!eleven && one == "s\\n" + kOld)) << one.substr(0, 200);
        EXPECT_EQ(read(2), "s\\n" + kOld) << "the value beside the slot";
        const std::string three = read(3);
        EXPECT_TRUE(three == "s\\n" + kOld || (eleven && three == "s\\n" + kNew))
            << three.substr(0, 200);
        if (eleven) {
            const std::string value = read(11);
            const bool filled = value == "s\\n" + kNew;
            EXPECT_TRUE(filled || value == "s\\nin") << value.substr(0, 200);
            whole_eleven += filled ? 1 : 0;
        }
        last += three == "s\\n" + kNew ? 1 : 0;
        crash_rig::Ok(db.dispatcher(), Insert("t", 20, kNew));
        EXPECT_EQ(read(20), "s\\n" + kNew);
    });
    EXPECT_GE(whole_eleven, 1u) << "no cut lies after the committed fill";
    EXPECT_GE(last, 1u);
}

// HD3: a superseded value replaced by a loser, by a rollback and by a commit, the
// log cut at every record: the reader of each prefix finds what it committed.
TEST_F(VarHeapReuseCrashTest, EveryCutAcrossAHandedSlotsFillsKeepsWhatIsCommitted) {
    crash_rig::TempDir before;
    crash_rig::TempDir after;
    {
        CurrentCoreGuard as(0);
        crash_rig::Ok(d(), "CREATE TABLE t (id int64, s varchar(16), v int64) BTREE");
        for (int id : {1, 2, 3}) crash_rig::Ok(d(), Insert("t", id, kOld));
        ASSERT_TRUE(rig_->Snapshot(before.path).ok());
        const std::uint64_t oid = AccessIn(rig_->core(0).catalog(), "t")->oid;
        const auto hand = [&] {
            for (int i = 0; i < 20 && rig_->varheap_reuse()->HandedOwners().empty(); ++i) {
                ASSERT_FALSE(rig_->varheap_reuse()->TakeHanded(oid, 3000).has_value());
                Step(1);
            }
            ASSERT_EQ(rig_->varheap_reuse()->HandedOwners().size(), 1u);
        };
        crash_rig::Ok(d(), "UPDATE t SET s = 'in' WHERE id = 1");
        hand();
        Session t;
        crash_rig::Ok(d(), "BEGIN", &t);
        crash_rig::Ok(d(), Insert("t", 10, kNew), &t);
        ASSERT_EQ(Pages().slots_handed, 1u);
        crash_rig::Ok(d(), "ROLLBACK", &t);
        crash_rig::Ok(d(), "UPDATE t SET s = 'in' WHERE id = 2");
        hand();
        crash_rig::Ok(d(), "UPDATE t SET s = '" + kNew + "' WHERE id = 3");
        ASSERT_EQ(Pages().slots_handed, 2u);
        ASSERT_TRUE(rig_->Snapshot(after.path).ok());
        rig_.reset();
    }
    std::size_t last = 0;
    crash_rig::CutEverywhere(before.path, after.path, [&](Expeditor& db, bool,
                                                          const std::string& where) {
        CurrentCoreGuard as(0);
        SCOPED_TRACE(where);
        const auto read = [&](std::uint64_t id) {
            return db.dispatcher()
                .Dispatch("SELECT s FROM t WHERE id = " + std::to_string(id))
                .response;
        };
        ASSERT_EQ(crash_rig::Ids(db.dispatcher(), "SELECT id FROM t ORDER BY id"),
                  (std::vector<std::uint64_t>{1, 2, 3}));
        const std::string one = read(1);
        const std::string two = read(2);
        const std::string three = read(3);
        EXPECT_TRUE(one == "s\\nin" || one == "s\\n" + kOld) << one.substr(0, 200);
        EXPECT_TRUE(two == "s\\nin" || two == "s\\n" + kOld) << two.substr(0, 200);
        EXPECT_TRUE(three == "s\\n" + kOld || (two == "s\\nin" && three == "s\\n" + kNew))
            << three.substr(0, 200);
        last += three == "s\\n" + kNew ? 1 : 0;
        crash_rig::Ok(db.dispatcher(), Insert("t", 20, kNew));
        EXPECT_EQ(read(20), "s\\n" + kNew);
    });
    EXPECT_GE(last, 1u) << "no cut lies after the committed fill";
}

// SB4's image: a rollback, the releases, the set-back and the appends after
// it, cut at every record.
TEST_F(VarHeapReuseCrashTest, Y11EveryCutAcrossASetBackAndItsReuseKeepsWhatIsCommitted) {
    crash_rig::TempDir before;
    crash_rig::TempDir after;
    {
        CurrentCoreGuard as(0);
        crash_rig::Ok(d(), "CREATE TABLE t (id int64, s varchar(16), v int64) BTREE");
        crash_rig::Ok(d(), Insert("t", 1, kOld));
        ASSERT_TRUE(rig_->Snapshot(before.path).ok());
        // Row 1's page takes the rolled-back row 2 as well, so its last live
        // value goes with row 1's update.
        Session t;
        crash_rig::Ok(d(), "BEGIN", &t);
        crash_rig::Ok(d(), Insert("t", 2, kOld), &t);
        crash_rig::Ok(d(), "ROLLBACK", &t);
        for (int id : {3, 4}) crash_rig::Ok(d(), Insert("t", id, kOld));
        crash_rig::Ok(d(), "UPDATE t SET s = 'in' WHERE id = 1");
        Step(12);
        ASSERT_EQ(Pages().set_back, 1u);
        crash_rig::Ok(d(), Insert("t", 10, kNew));
        crash_rig::Ok(d(), "BEGIN", &t);
        crash_rig::Ok(d(), Insert("t", 11, kOld), &t);
        crash_rig::Ok(d(), "ROLLBACK", &t);
        crash_rig::Ok(d(), "UPDATE t SET s = 'in' WHERE id = 10");
        Step(12);
        ASSERT_EQ(Pages().set_back, 2u) << "the page a rollback and a release emptied";
        crash_rig::Ok(d(), Insert("t", 12, kLong));  // chunks, the first page set back among theirs
        ASSERT_LT(Pages().listed, 1u);
        ASSERT_TRUE(rig_->Snapshot(after.path).ok());
        rig_.reset();
    }
    std::size_t with_ten = 0;
    std::size_t with_twelve = 0;
    crash_rig::CutEverywhere(before.path, after.path, [&](Expeditor& db, bool,
                                                          const std::string& where) {
        CurrentCoreGuard as(0);
        SCOPED_TRACE(where);
        const auto read = [&](std::uint64_t id) {
            return db.dispatcher()
                .Dispatch("SELECT s FROM t WHERE id = " + std::to_string(id))
                .response;
        };
        // Committed in this order, so a cut keeps a prefix; 2 and 11 never.
        const std::vector<std::uint64_t> all{1, 3, 4, 10, 12};
        const std::vector<std::uint64_t> ids =
            crash_rig::Ids(db.dispatcher(), "SELECT id FROM t ORDER BY id");
        ASSERT_GE(ids.size(), 1u);
        ASSERT_LE(ids.size(), all.size());
        EXPECT_TRUE(std::equal(ids.begin(), ids.end(), all.begin()));
        for (const std::uint64_t id : ids) {
            const std::string value = read(id);
            // Row 1's update committed before row 10 came, row 10's before 12.
            const bool must = (id == 1 && ids.size() >= 4) || (id == 10 && ids.size() == 5);
            const bool whole =
                !must && value == "s\\n" + (id == 10 ? kNew : id == 12 ? kLong : kOld);
            const bool updated = (id == 1 || id == 10) && value == "s\\nin";
            EXPECT_TRUE(whole || updated) << "row " << id << ": " << value.substr(0, 200);
        }
        with_ten += ids.size() >= 4 ? 1 : 0;
        with_twelve += ids.size() == 5 ? 1 : 0;
        crash_rig::Ok(db.dispatcher(), Insert("t", 20, kNew));
        EXPECT_EQ(read(20), "s\\n" + kNew);
    });
    EXPECT_GT(with_ten, 3u) << "no cut lies after the append into the page set back";
    EXPECT_GE(with_twelve, 1u);
}

// The walk after a mount: one page emptied and one already set back at the
// stop, both found by the first append, set back and filled, and the log cut
// at every record of it.
TEST_F(VarHeapReuseCrashTest, Y16EveryCutAcrossAMountsWalkAndItsReuseKeepsWhatIsCommitted) {
    crash_rig::TempDir stopped;
    {
        CurrentCoreGuard as(0);
        crash_rig::Ok(d(), "CREATE TABLE t (id int64, s varchar(16), v int64) BTREE");
        for (int id = 1; id <= 5; ++id) crash_rig::Ok(d(), Insert("t", id, kOld));
        crash_rig::Ok(d(), "UPDATE t SET s = 'in' WHERE id <= 2");
        Step(12);
        ASSERT_EQ(Pages().set_back, 1u);
        crash_rig::Ok(d(), "UPDATE t SET s = 'in' WHERE id = 3 OR id = 4");
        for (int i = 0; i < 20 && Pages().pending == 0; ++i) Step(1);
        ASSERT_EQ(Pages().pending, 1u);
        ASSERT_TRUE(rig_->Snapshot(stopped.path).ok());
        rig_.reset();
    }
    const auto meta = [](Expeditor& db, const char* field) {
        return testing_view::MetaField(db.dispatcher().Dispatch("SHOW META").response, field);
    };
    const auto step = [](Expeditor& db) {
        for (int i = 0; i < 12; ++i) {
            for (std::uint32_t core : {0u, 1u}) {
                db.unit_stamps().PublishUnits(core, db.unit_stamps().Now());
            }
            auto stepped = db.dispatcher().StepOwedRelease(256);
            ASSERT_TRUE(stepped.ok()) << stepped.status().message();
        }
    };
    // What a crash leaves of a mounted server: its files, as they are.
    const auto copy = [&](const crash_rig::TempDir& to) {
        std::filesystem::copy(stopped.path, to.path,
                              std::filesystem::copy_options::recursive |
                                  std::filesystem::copy_options::overwrite_existing);
    };
    crash_rig::TempDir before;
    crash_rig::TempDir after;
    {
        CurrentCoreGuard as(0);
        auto mounted = crash_rig::Mount(stopped.path);
        ASSERT_TRUE(mounted.ok()) << mounted.status().message();
        Expeditor& db = *mounted.value();
        copy(before);
        ASSERT_EQ(meta(db, "varheap_pages_noted"), "0");
        crash_rig::Ok(db.dispatcher(), Insert("t", 10, kNew));
        EXPECT_EQ(meta(db, "varheap_pages_noted"), "2");
        step(db);
        ASSERT_EQ(meta(db, "varheap_pages_set_back"), "2");
        for (int id : {11, 12}) crash_rig::Ok(db.dispatcher(), Insert("t", id, kNew));
        Session t;
        crash_rig::Ok(db.dispatcher(), "BEGIN", &t);
        crash_rig::Ok(db.dispatcher(), Insert("t", 13, kOld), &t);
        crash_rig::Ok(db.dispatcher(), "ROLLBACK", &t);
        crash_rig::Ok(db.dispatcher(), Insert("t", 14, kNew));
        ASSERT_EQ(Length(db.store(), AccessIn(db.catalog(), "t")->varheap_page_id), 3u)
            << "the pages found were not used again";
        copy(after);
    }
    std::size_t most = 0;
    crash_rig::CutEverywhere(before.path, after.path, [&](Expeditor& db, bool,
                                                          const std::string& where) {
        CurrentCoreGuard as(0);
        SCOPED_TRACE(where);
        const std::vector<std::uint64_t> all{1, 2, 3, 4, 5, 10, 11, 12, 14};
        const auto check = [&](const std::vector<std::uint64_t>& ids) {
            ASSERT_GE(ids.size(), 5u);
            ASSERT_LE(ids.size(), all.size());
            EXPECT_TRUE(std::equal(ids.begin(), ids.end(), all.begin()));
            for (const std::uint64_t id : ids) {
                EXPECT_EQ(db.dispatcher()
                              .Dispatch("SELECT s FROM t WHERE id = " + std::to_string(id))
                              .response,
                          "s\\n" + (id <= 4 ? "in" : id == 5 ? kOld : kNew));
            }
        };
        const std::vector<std::uint64_t> ids =
            crash_rig::Ids(db.dispatcher(), "SELECT id FROM t ORDER BY id");
        check(ids);
        most = std::max(most, ids.size());
        // The next mount walks again, over whatever the cut left.
        crash_rig::Ok(db.dispatcher(), Insert("t", 20, kNew));
        if (ids.size() <= 6) {
            EXPECT_EQ(meta(db, "varheap_pages_noted"), "2");
        }
        step(db);
        if (ids.size() <= 6) {
            EXPECT_EQ(meta(db, "varheap_pages_set_back"), "2");
        }
        for (int id = 21; id <= 24; ++id) crash_rig::Ok(db.dispatcher(), Insert("t", id, kNew));
        check(ids);
        EXPECT_EQ(meta(db, "varheap_pages_lost"), "0");
        for (int id = 20; id <= 24; ++id) {
            EXPECT_EQ(db.dispatcher()
                          .Dispatch("SELECT s FROM t WHERE id = " + std::to_string(id))
                          .response,
                      "s\\n" + kNew);
        }
    });
    EXPECT_EQ(most, 9u);
}

struct Script {
    Session session;
    std::vector<std::string> lines;
    std::vector<std::string> replies;
    std::atomic<bool> done{false};
};

sched::Coro RunScript(CommandDispatcher& d, Script& s) {
    for (const std::string& line : s.lines) {
        DispatchOutcome out;
        co_await d.DispatchAsync(line, &s.session, &out);
        s.replies.push_back(out.response);
    }
    s.done.store(true, std::memory_order_release);
    co_return Status::OK();
}

// Y15: both cores append into the same listed pages. The undo record and the
// append go in under the page's hold, or the log orders two slots of a page
// the wrong way round and the mount refuses.
TEST_F(VarHeapReuseCrashTest, Y15TwoCoresFillingOneListedPageAreReplayedWhole) {
    constexpr int kRows = 400;
    const std::string small(200, 's');
    {
        CurrentCoreGuard as(0);
        crash_rig::Ok(d(), "CREATE TABLE t (id int64, s varchar(16), v int64) BTREE");
        for (int id = 1; id <= kRows; ++id) crash_rig::Ok(d(), Insert("t", id, small));
        crash_rig::Ok(d(), "UPDATE t SET s = 'in' WHERE id >= 1");
        Step(20);
        ASSERT_GE(Pages().listed, 8u);
    }
    const auto set_back = Pages().set_back;
    std::array<Script, 2> scripts;
    for (int core = 0; core < 2; ++core) {
        for (int i = 0; i < kRows / 2; ++i) {
            scripts[core].lines.push_back(Insert("t", 1001 + 2 * i + core, small));
        }
    }
    rig_->Start();
    for (std::uint32_t core = 0; core < 2; ++core) {
        rig_->Post(core, sched::MakeCoroTask(sched::SchedulingGroup::kForeground,
                                             RunScript(rig_->core(core).dispatcher(),
                                                       scripts[core])));
    }
    ASSERT_TRUE(KickUntil(*rig_, 0, [&] { return scripts[0].done.load(); }, 60000ms));
    ASSERT_TRUE(KickUntil(*rig_, 1, [&] { return scripts[1].done.load(); }, 60000ms));
    rig_->Stop();
    for (const Script& script : scripts) {
        for (const std::string& reply : script.replies) {
            ASSERT_TRUE(Starts(reply, "INSERTED")) << reply;
        }
    }
    EXPECT_LT(Pages().listed, set_back) << "no listed page was filled";
    crash_rig::TempDir crash;
    ASSERT_TRUE(rig_->Snapshot(crash.path).ok());
    auto mounted = crash_rig::Mount(crash.path);
    ASSERT_TRUE(mounted.ok()) << mounted.status().message();
    EXPECT_EQ(crash_rig::Ids(mounted.value()->dispatcher(),
                             "SELECT id FROM t WHERE s = '" + small + "'").size(),
              static_cast<std::size_t>(kRows));
}

// Z8: both cores fill slots of the same pages, each beside a live value.
TEST_F(VarHeapReuseCrashTest, Z8TwoCoresFillingSlotsOfTheSamePagesAreReplayedWhole) {
    constexpr int kRows = 400;
    const std::string small(200, 's');
    const std::string again(200, 'a');
    std::uint32_t pages = 0;
    const auto length = [&] {
        return Length(rig_->store(), AccessIn(rig_->core(0).catalog(), "t")->varheap_page_id);
    };
    {
        CurrentCoreGuard as(0);
        crash_rig::Ok(d(), "CREATE TABLE t (id int64, s varchar(16), v int64) BTREE");
        for (int id = 1; id <= kRows; ++id) crash_rig::Ok(d(), Insert("t", id, small));
        for (int id = 1; id <= kRows; id += 2) {
            crash_rig::Ok(d(), "UPDATE t SET s = 'in' WHERE id = " + std::to_string(id));
        }
        Step(20);
        ASSERT_EQ(Pages().slots_offered, static_cast<std::uint64_t>(kRows / 2));
        pages = length();
    }
    std::array<Script, 2> scripts;
    for (int core = 0; core < 2; ++core) {
        for (int i = 0; i < kRows / 4; ++i) {
            scripts[core].lines.push_back(Insert("t", 1001 + 2 * i + core, again));
        }
    }
    rig_->Start();
    for (std::uint32_t core = 0; core < 2; ++core) {
        rig_->Post(core, sched::MakeCoroTask(sched::SchedulingGroup::kForeground,
                                             RunScript(rig_->core(core).dispatcher(),
                                                       scripts[core])));
    }
    ASSERT_TRUE(KickUntil(*rig_, 0, [&] { return scripts[0].done.load(); }, 60000ms));
    ASSERT_TRUE(KickUntil(*rig_, 1, [&] { return scripts[1].done.load(); }, 60000ms));
    rig_->Stop();
    for (const Script& script : scripts) {
        for (const std::string& reply : script.replies) {
            ASSERT_TRUE(Starts(reply, "INSERTED")) << reply;
        }
    }
    EXPECT_EQ(Pages().slots_filled, static_cast<std::uint64_t>(kRows / 2));
    EXPECT_EQ(Pages().slots_refused, 0u);
    {
        CurrentCoreGuard as(0);
        EXPECT_EQ(length(), pages);
    }
    crash_rig::TempDir crash;
    ASSERT_TRUE(rig_->Snapshot(crash.path).ok());
    auto mounted = crash_rig::Mount(crash.path);
    ASSERT_TRUE(mounted.ok()) << mounted.status().message();
    for (const std::string& value : {small, again}) {
        EXPECT_EQ(crash_rig::Ids(mounted.value()->dispatcher(),
                                 "SELECT id FROM t WHERE s = '" + value + "'").size(),
                  static_cast<std::size_t>(kRows / 2));
    }
}

}  // namespace
}  // namespace kds::server
