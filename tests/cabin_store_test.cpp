#include <gtest/gtest.h>

#include <algorithm>
#include <string>
#include <vector>

#include "kds/catalog/rows.hpp"
#include "kds/stats/cabin_store.hpp"

// The Cabin runtime store in isolation (docs/cabin-workplan.md CB04): the
// n=2/n=1 policy, the append-only maintenance rule, and the two behaviours
// that are correctness rather than policy - a cap **refuses to observe**
// instead of truncating a set, and un-observing is always available.

namespace kds::stats {
namespace {

parser::AstValue Str(const char* text) {
    parser::AstValue value;
    value.type = parser::ValueType::kStr;
    value.str_val = text;
    return value;
}

parser::AstValue Int(std::int64_t v) {
    parser::AstValue value;
    value.type = parser::ValueType::kInt;
    value.int_val = v;
    return value;
}

CabinEntry EntryFor(std::uint64_t tuple_key, PageId page = 100, std::uint16_t slot = 0) {
    CabinEntry entry;
    entry.tuple_key = tuple_key;
    entry.page_id = page;
    entry.slot = slot;
    entry.flags = kCabinHintValid;
    return entry;
}

CabinKey KeyFor(std::uint64_t cabin_id, const parser::AstValue& value) {
    auto key = MakeCabinKey(cabin_id, value);
    EXPECT_TRUE(key.has_value());
    return *key;
}

TEST(CabinStoreTest, EntryIsTwentyFourBytes) {
    // C6 fixes it, and the whole of §8's full-coverage arithmetic rests on
    // the number.
    EXPECT_EQ(sizeof(CabinEntry), 24u);
}

TEST(CabinStoreTest, ValuesThatCanNeverBeObservedHaveNoKey) {
    parser::AstValue null_value;  // kNull by default
    EXPECT_FALSE(MakeCabinKey(1, null_value).has_value());

    parser::AstValue param;
    param.type = parser::ValueType::kParam;
    param.str_val = "x";
    EXPECT_FALSE(MakeCabinKey(1, param).has_value());

    // And a cabin_id of 0 is not a cabin.
    EXPECT_FALSE(MakeCabinKey(0, Str("aaa")).has_value());
}

TEST(CabinStoreTest, DistinctValuesNeverShareASet) {
    // The reason CabinKey holds the value rather than a hash of it: a
    // collision here would serve one value's rows for another's, where
    // Waystone's arg_hash can afford one because it costs only a replay.
    CabinStore store;
    const CabinKey a = KeyFor(1, Str("aaa"));
    const CabinKey b = KeyFor(1, Str("bbb"));
    const CabinKey same_text_other_cabin = KeyFor(2, Str("aaa"));
    const CabinKey int_one = KeyFor(1, Int(1));

    EXPECT_TRUE(store.Commit(a, {EntryFor(1)}, /*banked_lsn=*/0));
    EXPECT_TRUE(store.Find(a, stats::CabinStore::kAnySnapshot).valid());
    EXPECT_FALSE(store.Find(b, stats::CabinStore::kAnySnapshot).valid());
    EXPECT_FALSE(store.Find(same_text_other_cabin, stats::CabinStore::kAnySnapshot).valid());
    EXPECT_FALSE(store.Find(int_one, stats::CabinStore::kAnySnapshot).valid());
}

TEST(CabinStoreTest, AnObservedEmptySetIsNotTheSameAsUnobserved) {
    // The distinction the whole authority claim rests on: nullptr means
    // "scan, this Cabin knows nothing"; a non-null empty set means "no rows,
    // authoritatively".
    CabinStore store;
    const CabinKey key = KeyFor(1, Str("zzz"));
    EXPECT_FALSE(store.Find(key, stats::CabinStore::kAnySnapshot).valid());

    EXPECT_TRUE(store.Commit(key, {}, /*banked_lsn=*/0));
    const stats::CabinSet entries = store.Find(key, stats::CabinStore::kAnySnapshot);
    ASSERT_TRUE(entries.valid());
    EXPECT_TRUE(entries.empty());
}

TEST(CabinStoreTest, RecordsOnTheSecondSightingAndTheFirstWhenDeclared) {
    CabinStore store;
    const CabinKey key = KeyFor(1, Str("aaa"));

    const std::uint8_t first = store.Observe(key);
    EXPECT_EQ(first, 1);
    EXPECT_FALSE(store.WouldRecord(first, /*declared=*/false));
    // A declaration is the evidence n=2 waits for.
    EXPECT_TRUE(store.WouldRecord(first, /*declared=*/true));

    const std::uint8_t second = store.Observe(key);
    EXPECT_EQ(second, 2);
    EXPECT_TRUE(store.WouldRecord(second, /*declared=*/false));
}

TEST(CabinStoreTest, CommittingClearsTheSighting) {
    CabinStore store;
    const CabinKey key = KeyFor(1, Str("aaa"));
    store.Observe(key);
    store.Observe(key);
    ASSERT_TRUE(store.Commit(key, {EntryFor(1)}, /*banked_lsn=*/0));

    // The value is observed, so its sighting count has no further use - and
    // the table it sat in is bounded by burst width.
    store.Unobserve(key);
    EXPECT_EQ(store.Observe(key), 1) << "an un-observed value re-earns its way back";
}

TEST(CabinStoreTest, SightingOverflowRestartsCountingRatherThanFailing) {
    CabinStore store;
    for (std::size_t i = 0; i <= CabinStore::kMaxSightings; ++i) {
        store.Observe(KeyFor(1, Int(static_cast<std::int64_t>(i))));
    }
    EXPECT_GE(store.stats().sighting_clears, 1u);
    // Nothing failed; a value merely lost a sighting, which costs one more
    // execution before it records. A performance event.
    EXPECT_EQ(store.Observe(KeyFor(1, Int(0))), 1);
}

TEST(CabinStoreTest, TheWriteHookAppendsOnlyToObservedValues) {
    CabinStore store;
    const CabinKey observed = KeyFor(1, Str("aaa"));
    const CabinKey unobserved = KeyFor(1, Str("bbb"));
    ASSERT_TRUE(store.Commit(observed, {EntryFor(1)}, /*banked_lsn=*/0));

    store.NoteWrite(observed, EntryFor(2));
    store.NoteWrite(unobserved, EntryFor(3));

    ASSERT_TRUE(store.Find(observed, stats::CabinStore::kAnySnapshot).valid());
    EXPECT_EQ(store.Find(observed, stats::CabinStore::kAnySnapshot).size(), 2u);
    // The common case, and the whole reason the hook is affordable: nothing
    // to invalidate, so nothing recorded.
    EXPECT_FALSE(store.Find(unobserved, stats::CabinStore::kAnySnapshot).valid());
    EXPECT_EQ(store.stats().appends, 1u);
}

TEST(CabinStoreTest, AValueRoundTripDuplicatesATupleKeyAndThatIsExpected) {
    // v -> v' -> v under append-only maintenance. The duplicate is not
    // damage: nothing may remove an entry on the hot path, because an older
    // snapshot may still match through it. The *read* dedupes.
    CabinStore store;
    const CabinKey v = KeyFor(1, Str("aaa"));
    ASSERT_TRUE(store.Commit(v, {EntryFor(1)}, /*banked_lsn=*/0));

    store.NoteWrite(v, EntryFor(1));  // updated away and back
    ASSERT_TRUE(store.Find(v, stats::CabinStore::kAnySnapshot).valid());
    EXPECT_EQ(store.Find(v, stats::CabinStore::kAnySnapshot).size(), 2u);
    EXPECT_EQ(store.Find(v, stats::CabinStore::kAnySnapshot).At(0).tuple_key, store.Find(v, stats::CabinStore::kAnySnapshot).At(1).tuple_key);
}

TEST(CabinStoreTest, APerValueCapRefusesToObserveRatherThanTruncating) {
    // The rule that is correctness and not policy. A truncated set marked
    // observed is missing qualifying tuple keys, which is the one thing the
    // invariant forbids outright.
    CabinLimits limits;
    limits.max_entries_per_value = 3;
    CabinStore store(limits);

    const CabinKey key = KeyFor(1, Str("aaa"));
    std::vector<CabinEntry> four = {EntryFor(1), EntryFor(2), EntryFor(3), EntryFor(4)};
    EXPECT_FALSE(store.Commit(key, four, /*banked_lsn=*/0));
    EXPECT_FALSE(store.Find(key, stats::CabinStore::kAnySnapshot).valid()) << "the value must be unobserved, not partly observed";
    EXPECT_EQ(store.stats().cap_refusals, 1u);
}

TEST(CabinStoreTest, AnAppendPastTheCapUnobservesRatherThanDroppingTheAppend) {
    // The same rule from the other side. Dropping the append would leave a
    // set marked authoritative that is missing a row; un-observing costs a
    // scan, which is always legal.
    CabinLimits limits;
    limits.max_entries_per_value = 2;
    CabinStore store(limits);

    const CabinKey key = KeyFor(1, Str("aaa"));
    ASSERT_TRUE(store.Commit(key, {EntryFor(1), EntryFor(2)}, /*banked_lsn=*/0));
    store.NoteWrite(key, EntryFor(3));

    EXPECT_FALSE(store.Find(key, stats::CabinStore::kAnySnapshot).valid());
    EXPECT_EQ(store.stats().unobserved, 1u);
}

TEST(CabinStoreTest, APerCabinValueCapRefusesNewValuesAndKeepsTheOldOnes) {
    CabinLimits limits;
    limits.max_values = 2;
    CabinStore store(limits);

    const CabinKey a = KeyFor(1, Str("aaa"));
    const CabinKey b = KeyFor(1, Str("bbb"));
    const CabinKey c = KeyFor(1, Str("ccc"));
    ASSERT_TRUE(store.Commit(a, {EntryFor(1)}, /*banked_lsn=*/0));
    ASSERT_TRUE(store.Commit(b, {EntryFor(2)}, /*banked_lsn=*/0));
    EXPECT_FALSE(store.Commit(c, {EntryFor(3)}, /*banked_lsn=*/0));

    // Refusing a new value never evicts an existing one: eviction is a
    // policy decision §8 has not made, and this refusal is undone by the
    // next execution.
    EXPECT_TRUE(store.Find(a, stats::CabinStore::kAnySnapshot).valid());
    EXPECT_TRUE(store.Find(b, stats::CabinStore::kAnySnapshot).valid());
    EXPECT_FALSE(store.Find(c, stats::CabinStore::kAnySnapshot).valid());

    // A cap of zero observes nothing, which is the documented way to keep
    // the catalog objects and switch the behaviour off.
    CabinLimits none;
    none.max_values = 0;
    CabinStore off(none);
    EXPECT_FALSE(off.Commit(a, {EntryFor(1)}, /*banked_lsn=*/0));
}

TEST(CabinStoreTest, RecommittingAnObservedValueReplacesItsSet) {
    // A value re-recorded from a completed authoritative walk replaces its
    // set. Sound for the same reason the first recording is.
    CabinStore store;
    const CabinKey key = KeyFor(1, Str("aaa"));
    ASSERT_TRUE(store.Commit(key, {EntryFor(1), EntryFor(2)}, /*banked_lsn=*/0));
    ASSERT_TRUE(store.Commit(key, {EntryFor(3)}, /*banked_lsn=*/0));

    ASSERT_TRUE(store.Find(key, stats::CabinStore::kAnySnapshot).valid());
    ASSERT_EQ(store.Find(key, stats::CabinStore::kAnySnapshot).size(), 1u);
    EXPECT_EQ(store.Find(key, stats::CabinStore::kAnySnapshot).At(0).tuple_key, 3u);
    EXPECT_EQ(store.InfoFor(1).values, 1u) << "replacing a set must not double-count it";
}

TEST(CabinStoreTest, ForgetDropsOneCabinAndLeavesTheOthers) {
    CabinStore store;
    const CabinKey mine = KeyFor(1, Str("aaa"));
    const CabinKey theirs = KeyFor(2, Str("aaa"));
    ASSERT_TRUE(store.Commit(mine, {EntryFor(1)}, /*banked_lsn=*/0));
    ASSERT_TRUE(store.Commit(theirs, {EntryFor(1)}, /*banked_lsn=*/0));

    store.Forget(1);
    EXPECT_FALSE(store.Find(mine, stats::CabinStore::kAnySnapshot).valid());
    EXPECT_TRUE(store.Find(theirs, stats::CabinStore::kAnySnapshot).valid());
}

TEST(CabinStoreTest, DiscardDropsTheSetsAndKeepsTheAccounting) {
    // SB1: CC10's pre-grant discard. The Cabin still exists and will
    // re-observe, so its history is a series that continues - zeroing it
    // would zero the very counters that price the discard. `Forget` is
    // the other case, and it takes the history because the Cabin is gone.
    CabinStore store;
    const CabinKey aaa = KeyFor(1, Str("aaa"));
    const CabinKey bbb = KeyFor(1, Str("bbb"));
    const CabinKey theirs = KeyFor(2, Str("aaa"));
    ASSERT_TRUE(store.Commit(aaa, {EntryFor(1), EntryFor(2)}, /*banked_lsn=*/0));
    ASSERT_TRUE(store.Commit(bbb, {EntryFor(3)}, /*banked_lsn=*/0));
    ASSERT_TRUE(store.Commit(theirs, {EntryFor(4)}, /*banked_lsn=*/0));
    store.NoteHit(1);
    store.NoteMiss(1);

    EXPECT_EQ(store.Discard(1), 2u) << "the count is value sets, which is what re-observation rebuilds";
    EXPECT_FALSE(store.Find(aaa, stats::CabinStore::kAnySnapshot).valid());
    EXPECT_FALSE(store.Find(bbb, stats::CabinStore::kAnySnapshot).valid());
    EXPECT_TRUE(store.Find(theirs, stats::CabinStore::kAnySnapshot).valid()) << "another Cabin's sets are not this split's business";

    const CabinStore::CabinInfo info = store.InfoFor(1);
    EXPECT_EQ(info.values, 0u);
    EXPECT_EQ(info.entries, 0u);
    EXPECT_EQ(info.hits, 1u) << "the history is the series the counter reads";
    EXPECT_EQ(info.misses, 1u);

    // A second discard on an already-discarded Cabin drops nothing, which
    // is what keeps a per-grant call from inflating the counter.
    EXPECT_EQ(store.Discard(1), 0u);

    store.Forget(1);
    EXPECT_EQ(store.InfoFor(1).hits, 0u) << "a dropped Cabin's history goes with it";
}

TEST(CabinStoreTest, DiscardClearsTheEntryCapSoReObservationIsPossible) {
    // The cap is a fact about how many rows a value had, and a split is
    // exactly the event that changes it: the ranges this core keeps hold
    // fewer rows than the whole relation did. A capped key surviving the
    // discard would refuse to re-observe forever, on evidence the boundary
    // invalidated.
    CabinStore store;
    const CabinKey key = KeyFor(1, Str("aaa"));
    store.NoteEntryCapRefusal(key);  // the sticky mark a recording walk sets
    ASSERT_FALSE(store.MayObserve(key));

    store.Discard(1);
    EXPECT_TRUE(store.MayObserve(key));

    // And the other Cabin's mark is untouched - the discard is one
    // relation's, not the store's.
    const CabinKey theirs = KeyFor(2, Str("aaa"));
    store.NoteEntryCapRefusal(theirs);
    store.Discard(1);
    EXPECT_FALSE(store.MayObserve(theirs));
}

TEST(CabinStoreTest, InfoTracksValuesAndEntriesPerCabin) {
    CabinStore store;
    ASSERT_TRUE(store.Commit(KeyFor(1, Str("aaa")), {EntryFor(1), EntryFor(2)}, /*banked_lsn=*/0));
    ASSERT_TRUE(store.Commit(KeyFor(1, Str("bbb")), {EntryFor(3)}, /*banked_lsn=*/0));
    store.NoteWrite(KeyFor(1, Str("bbb")), EntryFor(4));
    store.NoteHit(1);
    store.NoteMiss(1);

    const CabinStore::CabinInfo info = store.InfoFor(1);
    EXPECT_EQ(info.values, 2u);
    EXPECT_EQ(info.entries, 4u);
    EXPECT_EQ(info.hits, 1u);
    EXPECT_EQ(info.misses, 1u);
    EXPECT_EQ(store.InfoFor(99).values, 0u) << "an unknown cabin reports zeros, not garbage";
}

// ---- The catalog row ------------------------------------------------------

TEST(CabinStoreTest, SysCabinRowRoundTrips) {
    catalog::SysCabinRow row{};
    row.cabin_id = 0x0102030405060708ULL;
    row.rel_oid = 4000;
    row.observed_ct = 12345;
    row.column_no = 7;
    row.origin = catalog::kCabinOriginUser;
    row.status = catalog::kCabinStatusActive;

    const auto encoded = row.Encode();
    auto decoded = catalog::SysCabinRow::Decode(encoded);
    ASSERT_TRUE(decoded.ok()) << decoded.status().message();
    EXPECT_EQ(decoded.value().cabin_id, row.cabin_id);
    EXPECT_EQ(decoded.value().rel_oid, row.rel_oid);
    EXPECT_EQ(decoded.value().observed_ct, row.observed_ct);
    EXPECT_EQ(decoded.value().column_no, row.column_no);
    EXPECT_EQ(decoded.value().origin, row.origin);
    EXPECT_EQ(decoded.value().status, row.status);

    // A short buffer is corruption, not a partial row - the size check is
    // the only corruption signal a pure decode owns.
    std::vector<std::byte> short_buffer(catalog::SysCabinRow::kOnDiskSize - 1);
    EXPECT_FALSE(catalog::SysCabinRow::Decode(short_buffer).ok());
}

TEST(CabinStoreTest, AZeroedCabinRowNamesNothingReal) {
    // 0 is reserved in both `origin` and `status` for the reason
    // StoredStatementClass and StoredAccessKind each had to learn: a zeroed
    // page must not read as an active user-declared Cabin.
    std::vector<std::byte> zeros(catalog::SysCabinRow::kOnDiskSize);
    auto decoded = catalog::SysCabinRow::Decode(zeros);
    ASSERT_TRUE(decoded.ok());
    EXPECT_EQ(decoded.value().origin, catalog::kCabinOriginUnset);
    EXPECT_EQ(decoded.value().status, catalog::kCabinStatusUnset);
    EXPECT_FALSE(catalog::IsCabinServing(decoded.value()));
}

TEST(CabinStoreTest, AnUnsetColumnPolicyReadsAsAuto) {
    // Stored distinctly - "nothing was said" is not "the engine may decide"
    // - but every reader treats them alike, through one function.
    EXPECT_EQ(catalog::EffectiveCabinPolicy(catalog::kCabinPolicyUnset),
              catalog::kCabinPolicyAuto);
    EXPECT_TRUE(catalog::CabinPolicyPermitsCreation(catalog::kCabinPolicyUnset));
    EXPECT_TRUE(catalog::CabinPolicyPermitsCreation(catalog::kCabinPolicyAuto));
    EXPECT_TRUE(catalog::CabinPolicyPermitsCreation(catalog::kCabinPolicyEnabled));
    EXPECT_FALSE(catalog::CabinPolicyPermitsCreation(catalog::kCabinPolicyDisabled));
}

// ---- The announced build (AT-S7, cabin.md §6 and §6a) --------------------
//
// One store for the instance means a write on another core can land while
// a walk is building a set. The announce is what makes that a *kept* write
// rather than a lost one, and these four cells are the whole mechanism:
// the set is unservable while it builds, the hook appends into it anyway,
// the commit merges rather than replaces, and anything that drops the set
// mid-build refuses the commit instead of banking a short one.

TEST(CabinStoreTest, AnAnnouncedSetIsNotServedWhileItBuilds) {
    CabinStore store;
    const CabinKey key = KeyFor(1, Str("aaa"));
    ASSERT_TRUE(store.BeginRecording(key));
    // Present in the table and still "scan, this Cabin knows nothing" -
    // serving it would serve a set holding none of the walk's matches,
    // which is the C1 break in its purest form.
    EXPECT_FALSE(store.Find(key, stats::CabinStore::kAnySnapshot).valid());
    store.CancelRecording(key);
    EXPECT_FALSE(store.Find(key, stats::CabinStore::kAnySnapshot).valid());
}

TEST(CabinStoreTest, AWriteDuringAnAnnouncedBuildIsInTheCommittedSet) {
    CabinStore store;
    const CabinKey key = KeyFor(1, Str("aaa"));
    ASSERT_TRUE(store.BeginRecording(key));
    // The write hook, on whichever core: an unobserved value takes no
    // append, and an announced one does - which is the whole point.
    store.NoteWrite(key, EntryFor(/*tuple_key=*/77, /*page=*/9, /*slot=*/3));
    // The walk's own matches, merged in rather than replacing.
    ASSERT_TRUE(store.Commit(key, {EntryFor(1), EntryFor(2)}, /*banked_lsn=*/0));

    const CabinSet set = store.Find(key, stats::CabinStore::kAnySnapshot);
    ASSERT_TRUE(set.valid());
    ASSERT_EQ(set.size(), 3u) << "the concurrent write was dropped, which is the C1 break";
    std::vector<std::uint64_t> tuple_keys;
    for (std::size_t i = 0; i < set.size(); ++i) tuple_keys.push_back(set.At(i).tuple_key);
    EXPECT_NE(std::find(tuple_keys.begin(), tuple_keys.end(), 77u), tuple_keys.end())
        << "the row written during the walk is missing from the banked set";
}

TEST(CabinStoreTest, ASecondBuildOfOneValueIsRefusedRatherThanMerged) {
    CabinStore store;
    const CabinKey key = KeyFor(1, Str("aaa"));
    ASSERT_TRUE(store.BeginRecording(key));
    // Two walks merging into one set would put each one's matches under
    // the other's completion license: one may finish and commit a set the
    // other is still filling.
    EXPECT_FALSE(store.BeginRecording(key));
    store.CancelRecording(key);
    EXPECT_TRUE(store.BeginRecording(key));
    store.CancelRecording(key);
}

TEST(CabinStoreTest, AnUnobserveDuringABuildRefusesTheCommit) {
    CabinStore store;
    const CabinKey key = KeyFor(1, Str("aaa"));
    ASSERT_TRUE(store.BeginRecording(key));
    store.NoteWrite(key, EntryFor(77));
    // The heal path's answer to any surprise, arriving mid-build: the set
    // it drops holds appends this walk cannot reproduce, so the commit
    // must not bank the walk's matches alone.
    store.Unobserve(key);
    EXPECT_FALSE(store.Commit(key, {EntryFor(1)}, /*banked_lsn=*/0));
    EXPECT_FALSE(store.Find(key, stats::CabinStore::kAnySnapshot).valid())
        << "a refused commit leaves the value unobserved, which is where it started";
}

TEST(CabinStoreTest, ADropDuringABuildRefusesTheCommitAndEndsItsMark) {
    CabinStore store;
    const CabinKey key = KeyFor(1, Str("aaa"));
    ASSERT_TRUE(store.BeginRecording(key));
    // A row the walk cannot see: appended to the announced set, which the
    // drop then takes with everything in it.
    store.NoteWrite(key, EntryFor(77));
    store.Forget(1);
    EXPECT_FALSE(store.Commit(key, {EntryFor(1)}, /*banked_lsn=*/0))
        << "a set without row 77 was banked, and a statement compiled before the drop reads it";
    EXPECT_FALSE(store.Find(key, stats::CabinStore::kAnySnapshot).valid());
    EXPECT_EQ(store.observed_value_count(), 0u);

    // The mark outlived the drop and not its walk: ended by the refused
    // commit here, and by a cancel below.
    ASSERT_TRUE(store.BeginRecording(key));
    store.Forget(1);
    EXPECT_FALSE(store.BeginRecording(key)) << "the first walk's mark still stands";
    store.CancelRecording(key);
    ASSERT_TRUE(store.BeginRecording(key));
    store.CancelRecording(key);
}

// ---- The batch heal's write-back (PHY04, and the same hazard) -----------

TEST(CabinStoreTest, AHealKeepsWhatTheWriteHookAppendedWhileItWalked) {
    CabinStore store;
    const CabinKey key = KeyFor(1, Str("aaa"));
    ASSERT_TRUE(store.Commit(key, {EntryFor(1), EntryFor(2)}, /*banked_lsn=*/0));

    // What HEAL does: take a handle, whose count is fixed here, walk it
    // and rebuild the entries it names. The handle itself is what goes
    // back, so the write-back knows which storage it is replacing.
    const CabinSet held = store.Find(key, stats::CabinStore::kAnySnapshot);
    ASSERT_TRUE(held.valid());

    // And what another core does meanwhile, which the handle cannot see.
    store.NoteWrite(key, EntryFor(/*tuple_key=*/77, /*page=*/9, /*slot=*/3));

    // The heal drops a dangling tuple key and repairs a hint. A wholesale replace
    // here would take tuple key 77 with it: the set would be authoritative and
    // missing a live row, which is the C1 break.
    store.Rebuild(key, held, {EntryFor(/*tuple_key=*/1, /*page=*/42, /*slot=*/7)});

    const CabinSet healed = store.Find(key, stats::CabinStore::kAnySnapshot);
    ASSERT_TRUE(healed.valid());
    ASSERT_EQ(healed.size(), 2u);
    EXPECT_EQ(healed.At(0).tuple_key, 1u);
    EXPECT_EQ(healed.At(0).page_id, 42u) << "the repaired hint was not written back";
    EXPECT_EQ(healed.At(1).tuple_key, 77u) << "the row written during the heal was dropped";
    EXPECT_EQ(store.InfoFor(1).values, 1u) << "a heal moves no value slot";
    EXPECT_EQ(store.InfoFor(1).entries, 2u);
}

TEST(CabinStoreTest, AHealDoesNotTouchAnAnnouncedBuild) {
    CabinStore store;
    const CabinKey key = KeyFor(1, Str("aaa"));
    ASSERT_TRUE(store.BeginRecording(key));
    store.NoteWrite(key, EntryFor(77));
    // An announce owns its set until its own commit merges into it, and it
    // is unservable meanwhile - so `Find` hands out no handle to heal by
    // and an invalid one heals nothing.
    store.Rebuild(key, store.Find(key, stats::CabinStore::kAnySnapshot), {EntryFor(1)});
    ASSERT_TRUE(store.Commit(key, {EntryFor(2)}, /*banked_lsn=*/0));

    const CabinSet set = store.Find(key, stats::CabinStore::kAnySnapshot);
    ASSERT_TRUE(set.valid());
    ASSERT_EQ(set.size(), 2u);
    EXPECT_EQ(set.At(0).tuple_key, 77u);
    EXPECT_EQ(set.At(1).tuple_key, 2u);
}

}  // namespace
}  // namespace kds::stats
