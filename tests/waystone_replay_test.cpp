#include "kds/exec/trail_replay.hpp"

#include <gtest/gtest.h>

#include <cstdio>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "kds/bootstrap/bootstrap.hpp"
#include "kds/catalog/rows.hpp"
#include "kds/catalog/well_known.hpp"
#include "kds/exec/step_compiler.hpp"
#include "kds/exec/step_vm.hpp"
#include "kds/parser/fingerprint.hpp"
#include "kds/parser/parser.hpp"
#include "kds/server/command_dispatcher.hpp"
#include "kds/stats/trail_recorder.hpp"
#include "kds/stats/trail_store.hpp"
#include "kds/storage/heap/heap_page.hpp"
#include "kds/storage/in_memory_page_store.hpp"
#include "view_text.hpp"
#include "pattern_rows.hpp"

// Replay: serving a keyed step from a recorded location instead of
// descending for it (docs/inflight/in-progress/waystone-workplan.md P11/P13).
//
// The hit path is one test. The rest of this file is **misses**, because a
// trail is advisory and every way it can be wrong has to end in the same
// place - the authoritative path, with the right answer. Spec section 2
// rule 4 says a miss falls through *for that step alone*; these tests are
// what makes that a fact rather than an intention.

namespace kds::exec {
namespace {

class WaystoneReplayTest : public ::testing::Test {
protected:
    void SetUp() override {
        auto boot = bootstrap::BootstrapDatabase(store_, 1000);
        ASSERT_TRUE(boot.ok()) << boot.status().message();
        boot_.emplace(std::move(boot.value()));
        recorder_.emplace(boot_->catalog, store_);
        MakeDispatcher(/*record=*/true, /*replay=*/true);

        ASSERT_EQ(Run("CREATE TABLE t (id int64, v int64) BTREE").substr(0, 7), "CREATED");
        // A second relation, for the cells that tell two apart.
        ASSERT_EQ(Run("CREATE TABLE h (id int64, v int64) BTREE").substr(0, 7), "CREATED");
        for (int i = 1; i <= 5; ++i) {
            ASSERT_EQ(Run("INSERT INTO t VALUES (" + std::to_string(i * 10) + ")").substr(0, 8),
                      "INSERTED");
            ASSERT_EQ(Run("INSERT INTO h VALUES (" + std::to_string(i * 10) + ")").substr(0, 8),
                      "INSERTED");
        }
    }

    void MakeDispatcher(bool record, bool replay) {
        dispatcher_.emplace(boot_->superblock, boot_->catalog, store_, /*log=*/nullptr,
                            /*clock=*/nullptr, /*wal=*/nullptr, wal::DurabilityClass::kGroup,
                            Budget(), record ? &*recorder_ : nullptr, replay);
    }

    std::string Run(const std::string& sql) { return dispatcher_->Dispatch(sql).response; }

    // **Nothing records until a shape is opted in** (CF-S1b).
    void OptIn(const std::string& sql) {
        const std::string reply = Run("WAYSTONE ON " + sql);
        ASSERT_EQ(reply.rfind("OK WAYSTONE ON", 0), 0u) << sql << " -> " << reply;
    }

    // Opts `sql` in and runs it until its instance has a trail (n=2), then
    // returns the reply of one more run.
    std::string RunUntilRecorded(const std::string& sql) {
        OptIn(sql);
        Run(sql);
        Run(sql);
        return Run(sql);
    }

    static stats::InstanceKey KeyOf(const std::string& sql) {
        auto fp = parser::FingerprintOf(sql);
        EXPECT_TRUE(fp.has_value());
        return stats::InstanceKey{fp->fetch_id, fp->arg_hash};
    }

    // The pattern's directory pair, for tests that rewrite a trail by hand.
    std::pair<PageId, std::uint8_t> DirectoryOf(const std::string& sql) {
        auto pattern = kds::testing_patterns::OptedPatternOf(boot_->catalog, KeyOf(sql).fetch_id);
        EXPECT_TRUE(pattern.ok());
        return {pattern.value()->waystone_root, pattern.value()->dir_depth};
    }

    // Replaces `sql`'s trail with one entry pointing wherever we say.
    void PoisonTrail(const std::string& sql, const exec::TouchedTuple& entry) {
        auto [root, depth] = DirectoryOf(sql);
        std::vector<exec::TouchedTuple> one{entry};
        ASSERT_TRUE(stats::WriteTrail(store_, root, depth, KeyOf(sql), one, /*ts=*/1).ok());
    }

    exec::TouchedTuple EntryOf(const std::string& sql) {
        auto [root, depth] = DirectoryOf(sql);
        auto read = stats::ReadTrail(store_, root, depth, KeyOf(sql));
        EXPECT_TRUE(read.ok());
        EXPECT_FALSE(read.value().empty());
        exec::TouchedTuple t;
        if (!read.value().empty()) {
            t.rel_oid = read.value()[0].rel_oid;
            t.tuple_key = read.value()[0].tuple_key;
            t.page_id = read.value()[0].page_id;
            t.slot = read.value()[0].slot;
            t.step_id = read.value()[0].step_id;
            t.page_epoch = read.value()[0].page_epoch;
        }
        return t;
    }

    storage::InMemoryPageStore store_{server::kFirstUserPageId};
    std::optional<bootstrap::BootstrapResult> boot_;
    std::optional<stats::TrailRecorder> recorder_;
    std::optional<server::CommandDispatcher> dispatcher_;
};

// ---- The hit path --------------------------------------------------------

TEST_F(WaystoneReplayTest, AReplayedStepReturnsExactlyWhatTheDescentReturned) {
    const std::string sql = "SELECT * FROM t WHERE id = 3";
    OptIn(sql);

    const std::string first = Run(sql);   // descends; counts only
    const std::string second = Run(sql);  // descends; records
    const std::string third = Run(sql);   // replays

    EXPECT_EQ(first, second);
    EXPECT_EQ(second, third) << "a replayed row must be the row the descent found";

    // **And the replay actually happened.** Without this the three
    // comparisons above would pass just as happily if replay never fired,
    // which is the way a test like this rots into proving nothing. ANALYZE
    // runs the identical path, so its counters describe the real execution.
    const std::string analyzed = Run("ANALYZE " + sql);
    EXPECT_NE(analyzed.find("replays=1"), std::string::npos)
        << "expected the step to be served from the trail; got: " << analyzed;
}

// ---- The miss causes, one test each --------------------------------------

TEST_F(WaystoneReplayTest, AnInstanceWithNoTrailDescendsAndIsStillRight) {
    // The ordinary cold case. Nothing recorded, so nothing to consult.
    MakeDispatcher(/*record=*/false, /*replay=*/true);
    const std::string sql = "SELECT * FROM t WHERE id = 2";
    const std::string with_replay_on = Run(sql);

    MakeDispatcher(/*record=*/false, /*replay=*/false);
    EXPECT_EQ(with_replay_on, Run(sql));
}

TEST_F(WaystoneReplayTest, AWrongKeystoneAtTheTargetIsAMissNotAWrongRow) {
    // **The load-bearing miss.** The entry names a real, live tuple - just
    // not the one it claims. Without spec section 2 rule 1's identity check
    // this returns row 5 for a query asking for row 3; with it, the entry
    // misses and the descent answers.
    const std::string sql = "SELECT * FROM t WHERE id = 3";
    const std::string correct = RunUntilRecorded(sql);

    exec::TouchedTuple entry = EntryOf(sql);
    const std::uint16_t original_slot = entry.slot;
    entry.slot = static_cast<std::uint16_t>(original_slot + 2);  // row 5's slot
    ASSERT_NE(entry.slot, original_slot);
    PoisonTrail(sql, entry);

    EXPECT_EQ(Run(sql), correct) << "a trail pointing at the wrong tuple must miss";
}

TEST_F(WaystoneReplayTest, APageThatWentAwayIsAMiss) {
    const std::string sql = "SELECT * FROM t WHERE id = 3";
    const std::string correct = RunUntilRecorded(sql);

    exec::TouchedTuple entry = EntryOf(sql);
    entry.page_id = 999999;  // never allocated
    PoisonTrail(sql, entry);

    EXPECT_EQ(Run(sql), correct);
}

TEST_F(WaystoneReplayTest, ASlotPastTheEndOfThePageIsAMiss) {
    const std::string sql = "SELECT * FROM t WHERE id = 3";
    const std::string correct = RunUntilRecorded(sql);

    exec::TouchedTuple entry = EntryOf(sql);
    entry.slot = 30000;
    PoisonTrail(sql, entry);

    EXPECT_EQ(Run(sql), correct);
}

TEST_F(WaystoneReplayTest, AnEntryRecordedAgainstAnotherRelationIsDroppedAtBuild) {
    // Spec section 2 rule 1's relation half. An entry whose rel_oid is not
    // its step's would, if consulted, decode one relation's page with
    // another's schema - the same class of bug the probe memo had.
    const std::string sql = "SELECT * FROM t WHERE id = 3";
    const std::string correct = RunUntilRecorded(sql);

    exec::TouchedTuple entry = EntryOf(sql);
    auto other = boot_->catalog.FindTableOidByName(::kds::catalog::kNamespacePublic, "h");
    ASSERT_TRUE(other.ok());
    entry.rel_oid = other.value();
    PoisonTrail(sql, entry);

    EXPECT_EQ(Run(sql), correct);
}

// ---- Rule 0, the one storage cannot supply --------------------------------

TEST_F(WaystoneReplayTest, AnEntryForADifferentKeyIsNeverConsulted) {
    // Rule 0 is the lookup key here: the index is keyed on (step_id, tuple key) and
    // the caller looks up by the key its step just derived. An entry
    // recorded for another key is not "checked and rejected", it is not
    // found - which is the point, since a check can be forgotten and a key
    // cannot.
    const std::string sql = "SELECT * FROM t WHERE id = 3";
    const std::string correct = RunUntilRecorded(sql);

    exec::TouchedTuple entry = EntryOf(sql);
    entry.tuple_key = 5;  // a real row, but not this statement's
    PoisonTrail(sql, entry);

    EXPECT_EQ(Run(sql), correct);
}

// Rule 0 at the **driving** step (waystone-concpets.md §2 rule 0, AP-S3).
// The cell above leaves its entry at row 3's slot; this one plants, under
// row 3's instance key, an entry for row 5 *at row 5's real location* and
// epoch, so every storage rule would pass it. Short of an `arg_hash`
// collision no SQL reaches this today; a row-volatile function would.
//
// It pins rule 0's first mechanism, the index key: the entry must not even
// be found (`trail_misses=` counts entries found and then turned away).
// The second, the verifier's check against the derived key, is pinned by
// AWrongKeystoneAtTheTargetIsAMissNotAWrongRow.
TEST_F(WaystoneReplayTest, ADrivingEntryForAnotherKeyIsNeverFoundEvenWhereItIsValid) {
    const std::string sql = "SELECT * FROM t WHERE id = 3";
    const std::string other = "SELECT * FROM t WHERE id = 5";
    const std::string correct = RunUntilRecorded(sql);
    RunUntilRecorded(other);

    const exec::TouchedTuple entry = EntryOf(other);  // row 5, where row 5 is
    ASSERT_EQ(entry.tuple_key, 5u);
    ASSERT_EQ(entry.step_id, EntryOf(sql).step_id) << "both are the driving step";
    PoisonTrail(sql, entry);

    const std::string analyzed = Run("ANALYZE " + sql);
    EXPECT_NE(analyzed.find("rows=1"), std::string::npos) << analyzed;
    EXPECT_EQ(analyzed.find("replays="), std::string::npos)
        << "the planted entry was served under a key the step did not derive: " << analyzed;
    EXPECT_EQ(analyzed.find("trail_misses="), std::string::npos)
        << "the planted entry was found under a key the step did not derive: " << analyzed;

    // Every execution re-records the trail, so it is planted again.

    PoisonTrail(sql, entry);
    EXPECT_EQ(Run(sql), correct);
}

// ---- Cross-relation replay (P13) -----------------------------------------

TEST_F(WaystoneReplayTest, AJoinReplaysEveryKeyedStepAndReturnsTheSameRows) {
    ASSERT_EQ(Run("CREATE TABLE u (id int64, w int64) BTREE").substr(0, 7), "CREATED");
    for (int i = 1; i <= 5; ++i) {
        ASSERT_EQ(Run("INSERT INTO u VALUES (" + std::to_string(i * 100) + ")").substr(0, 8),
                  "INSERTED");
    }

    // Lookup on t, then a tuple key probe into u: both steps keyed, so both are
    // replayable and the trail spans two relations.
    const std::string sql =
        "SELECT a.v, b.w FROM t AS a JOIN u AS b ON a.id = b.id WHERE a.id = 3";
    OptIn(sql);

    const std::string descended = Run(sql);
    Run(sql);
    const std::string replayed = Run(sql);
    EXPECT_EQ(descended, replayed);

    auto [root, depth] = DirectoryOf(sql);
    auto trail = stats::ReadTrail(store_, root, depth, KeyOf(sql));
    ASSERT_TRUE(trail.ok());
    ASSERT_EQ(trail.value().size(), 2u);
    EXPECT_EQ(trail.value()[0].step_id, 0u);
    EXPECT_EQ(trail.value()[1].step_id, 1u);
}

// ---- One fetch, one trail (AP-S2) ----------------------------------------
//
// instructions/v3.0.0/workorder-ap-function-catalog-fetch-id.md AP-R2: a
// trail is keyed by `{fetch_id, arg_hash}`, so statements differing only in
// their select list share it. Each cell records under one select list and
// asks ANALYZE whether another one replayed. Before AP-S2 every one of them
// answered `replays=0`, which the mutation of the lookup back to pattern_id
// reproduces.

std::string Hex(std::uint64_t v) {
    char buf[17];
    std::snprintf(buf, sizeof(buf), "%llx", static_cast<unsigned long long>(v));
    return buf;
}

TEST_F(WaystoneReplayTest, AnotherSelectListOverTheSameFetchReplaysTheTrail) {
    for (const char* rel : {"t", "h"}) {
        const std::string recorded = std::string("SELECT id FROM ") + rel + " WHERE id = 3";
        const std::string other = std::string("SELECT v, id FROM ") + rel + " WHERE id = 3";
        OptIn(recorded);  // the fetch's opt-in, whichever select list names it
        Run(recorded);
        Run(recorded);  // the second sighting records

        const std::string analyzed = Run("ANALYZE " + other);
        EXPECT_NE(analyzed.find("replays=1"), std::string::npos)
            << rel << ": the other select list did not replay the trail: " << analyzed;
    }
}

// Aggregated and plain over one fetch, in both orders: the fold changes the
// plan and not the chain (AG1), so either one's trail serves the other.
TEST_F(WaystoneReplayTest, AnAggregatedAndAPlainStatementShareATrailInBothOrders) {
    const std::pair<const char*, const char*> orders[] = {
        {"SELECT COUNT(*) FROM t WHERE id = 2", "SELECT * FROM t WHERE id = 2"},
        {"SELECT * FROM t WHERE id = 4", "SELECT MAX(v) FROM t WHERE id = 4"},
    };
    for (const auto& [first, second] : orders) {
        const std::string expected = Run(second);  // before any trail of this fetch
        OptIn(first);
        Run(first);
        Run(first);
        const std::string analyzed = Run(std::string("ANALYZE ") + second);
        EXPECT_NE(analyzed.find("replays=1"), std::string::npos)
            << second << " did not replay " << first << "'s trail: " << analyzed;
        EXPECT_EQ(Run(second), expected) << "a shared trail changed " << second << "'s reply";
    }
}

TEST_F(WaystoneReplayTest, AnalyzePrintsThePatternIdAndTheFetchIdItsTrailIsKeyedBy) {
    const std::string sql = "SELECT v FROM t WHERE id = 3";
    auto fp = parser::FingerprintOf(sql);
    ASSERT_TRUE(fp.has_value());
    ASSERT_NE(fp->pattern_id, fp->fetch_id);

    const std::string analyzed = Run("ANALYZE " + sql);
    EXPECT_NE(analyzed.find(" pattern_id=0x" + Hex(fp->pattern_id)), std::string::npos)
        << analyzed;
    EXPECT_NE(analyzed.find(" fetch_id=0x" + Hex(fp->fetch_id)), std::string::npos) << analyzed;
}

// A row a pre-AP-S2 build wrote is a version-1 row keyed by a pattern_id.
// Planted here under the statement's own fetch_id - the worst case, a v1
// key equal to a v2 one - it must still never be found: the version filter
// hides it, `WAYSTONE ON` inserts a row of its own, and SHOW PATTERNS lists
// the old one as stale.
TEST_F(WaystoneReplayTest, AVersionOneRowIsNeverFoundAndTheStatementRecordsAgain) {
    const std::string sql = "SELECT * FROM t WHERE id = 5";
    const std::uint64_t fetch_id = KeyOf(sql).fetch_id;
    {
        auto bytes = store_.Get(catalog::kCatalogPagePatterns);
        ASSERT_TRUE(bytes.ok());
        heap::PageView page(bytes.value().bytes());
        catalog::SysPatternRow row{};
        row.oid = 999'999;
        row.fetch_id = fetch_id;
        row.fingerprint_version = 1;
        row.waystone_root = kInvalidPageId;
        auto encoded = row.Encode();
        ASSERT_TRUE(page.InsertTuple(encoded, catalog::kBootstrapXid).ok());
    }
    EXPECT_FALSE(kds::testing_patterns::PatternRowOf(boot_->catalog, fetch_id).ok());

    OptIn(sql);
    const std::string first = Run(sql);
    Run(sql);  // records under the current-version row
    auto found = kds::testing_patterns::OptedPatternOf(boot_->catalog, fetch_id);
    ASSERT_TRUE(found.ok());
    EXPECT_NE(found.value()->oid, 999'999u) << "the version-1 row was taken as current";
    EXPECT_EQ(found.value()->fingerprint_version, parser::kFingerprintVersion);

    const std::string analyzed = Run("ANALYZE " + sql);
    EXPECT_NE(analyzed.find("replays=1"), std::string::npos) << analyzed;
    EXPECT_EQ(Run(sql), first);

    // Listed, with the version that says what its key is: under version 1
    // the `fetch_id` column holds a pattern_id (`sys.patterns`' rule).
    const std::string shown = Run("SHOW PATTERNS");
    const auto view = testing_view::ReadViewText(shown);
    EXPECT_EQ(view.Find("oid", "999999", "fingerprint_version"), "1") << shown;
    EXPECT_EQ(view.Find("oid", "999999", "fetch_id"), std::to_string(fetch_id)) << shown;
}

// **The planted collision, opted** (CF-S1b, §8.5): a lapsed opted row under
// the statement's own `fetch_id`, the state a fingerprint bump leaves when
// the shape's hash did not move, then a re-issued ON beside it. `OFF
// <fetch_id>` clears both - a first-match OFF would clear the lapsed row,
// answer OK, and leave the current one recording - the view reads false for
// both, and the opted count is back where it was.
TEST_F(WaystoneReplayTest, OffByNumberClearsALapsedRowAndTheReissuedOneSharingItsFetchId) {
    const std::string sql = "SELECT * FROM t WHERE id = 4";
    const std::uint64_t fetch_id = KeyOf(sql).fetch_id;
    const std::uint64_t opted_before = boot_->catalog.opted_patterns();
    {
        auto bytes = store_.Get(catalog::kCatalogPagePatterns);
        ASSERT_TRUE(bytes.ok());
        heap::PageView page(bytes.value().bytes());
        catalog::SysPatternRow row{};
        row.oid = 888'888;
        row.fetch_id = fetch_id;
        row.fingerprint_version = 1;
        row.waystone_root = kInvalidPageId;
        row.flags = catalog::kPatternWaystone;
        auto encoded = row.Encode();
        ASSERT_TRUE(page.InsertTuple(encoded, catalog::kBootstrapXid).ok());
    }
    OptIn(sql);
    EXPECT_EQ(boot_->catalog.opted_patterns(), opted_before + 1);
    Run(sql);
    Run(sql);
    ASSERT_NE(Run("ANALYZE " + sql).find("replays=1"), std::string::npos);

    const std::string off = Run("WAYSTONE OFF " + std::to_string(fetch_id));
    EXPECT_EQ(off, "OK WAYSTONE OFF fetch_id=" + std::to_string(fetch_id)) << off;
    auto rows = boot_->catalog.ListPatterns();
    ASSERT_TRUE(rows.ok());
    int seen = 0;
    for (const catalog::SysPatternRow& row : rows.value()) {
        if (row.fetch_id != fetch_id) continue;
        ++seen;
        EXPECT_EQ(row.flags & catalog::kPatternWaystone, 0) << "version " << row.fingerprint_version;
        EXPECT_FALSE(catalog::HasWaystoneDirectory(row)) << "version " << row.fingerprint_version;
    }
    EXPECT_EQ(seen, 2);
    const auto view = testing_view::ReadViewText(Run("SHOW PATTERNS"));
    EXPECT_EQ(view.Find("oid", "888888", "waystone"), "0");
    EXPECT_EQ(view.Find("fetch_id", std::to_string(fetch_id), "waystone"), "0");
    EXPECT_EQ(boot_->catalog.opted_patterns(), opted_before);
    EXPECT_EQ(Run("WAYSTONE OFF " + std::to_string(fetch_id)),
              "OK WAYSTONE OFF fetch_id=" + std::to_string(fetch_id) + " unchanged");

    // And nothing records or replays for it any more.
    Run(sql);
    Run(sql);
    EXPECT_EQ(Run("ANALYZE " + sql).find("replays="), std::string::npos);
}

// ---- What must never be replayed -----------------------------------------

TEST_F(WaystoneReplayTest, AScanStepIsNeverServedFromATrail) {
    // Invariant 9: a trail may replace a lookup, never a search. A non-tuple-key
    // predicate is a search however often it repeats, and this is the
    // instrumented half of spec section 11-4 - the *work not done* is the
    // only evidence, since a wrongly skipped search returns plausible rows.
    const std::string sql = "SELECT * FROM t WHERE v = 30";
    Run(sql);
    Run(sql);

    auto parsed = parser::Parse(sql);
    ASSERT_TRUE(parsed.ok());
    auto chain = Compile(boot_->catalog, std::get<parser::SelectStmt>(parsed.value()));
    ASSERT_TRUE(chain.ok());

    // Nothing was recorded for it, so there is nothing to replay from...
    auto pattern = kds::testing_patterns::PatternRowOf(boot_->catalog, KeyOf(sql).fetch_id);
    EXPECT_FALSE(pattern.ok()) << "a scan-only statement registers no pattern at all";

    // ...and even handed a fabricated trail naming its step, the executor
    // must not use one: TrailReplay::Build drops entries for steps that are
    // not trail-replayable.
    stats::WaystoneEntry fake{};
    fake.tuple_key = 3;
    fake.rel_oid = chain.value().steps[0].rel_oid;
    fake.page_id = 129;
    fake.slot = 0;
    fake.step_id = 0;
    fake.flags = stats::kWaystoneEntryValid;
    TrailReplay replay;
    replay.Build(chain.value(), {&fake, 1});
    EXPECT_TRUE(replay.empty()) << "a Scan step's entry must never be indexed";
}

// ---- The packed key keeps the tuple key's upper bits ------------------------
//
// `TrailReplay` packs `(step_id, tuple key)` into one uint64 (BK-R3; 12 and
// 52 bits since KEY-AB-001-Q8). The ways of getting the packing wrong are each
// silent - a miss, bounded by the verifier, never a wrong row - which is why
// each has a cell rather than a refusal.

// The chain `sql` compiles to, for a cell that builds a trail by hand.
StatusOr<StepChain> ChainOf(catalog::Catalog& catalog, const std::string& sql) {
    auto parsed = parser::Parse(sql);
    if (!parsed.ok()) return parsed.status();
    return Compile(catalog, std::get<parser::SelectStmt>(parsed.value()));
}

// A valid entry for `tuple_key` at `step`, recorded at `(page, slot)`.
stats::WaystoneEntry ValidEntry(std::uint64_t rel_oid, std::uint16_t step, std::uint64_t tuple_key,
                                PageId page, std::uint16_t slot) {
    stats::WaystoneEntry e{};
    e.tuple_key = tuple_key;
    e.rel_oid = rel_oid;
    e.page_id = page;
    e.slot = slot;
    e.step_id = step;
    e.flags = stats::kWaystoneEntryValid;
    return e;
}

TEST_F(WaystoneReplayTest, ATrailEntryKeepsTheUpperBitsOfItsTupleKey) {
    // Two tuple keys that differ only in bits 48-51 are two rows, each found at its
    // own location. A mask left at 48 bits folds them into one key, and the
    // second entry built overwrites the first.
    auto chain = ChainOf(boot_->catalog, "SELECT * FROM t WHERE id = 10");
    ASSERT_TRUE(chain.ok()) << chain.status().message();
    const std::uint64_t rel = chain.value().steps[0].rel_oid;
    const std::uint64_t low_tuple_key = 10;
    const std::uint64_t high_tuple_key = low_tuple_key + (std::uint64_t{1} << 48);
    const stats::WaystoneEntry entries[] = {ValidEntry(rel, 0, low_tuple_key, 129, 1),
                                            ValidEntry(rel, 0, high_tuple_key, 130, 2)};

    TrailReplay replay;
    replay.Build(chain.value(), entries);
    ASSERT_EQ(replay.size(), 2u) << "two tuple keys are two keys";
    const TrailLocation* at_low = replay.Find(0, low_tuple_key);
    const TrailLocation* at_high = replay.Find(0, high_tuple_key);
    ASSERT_NE(at_low, nullptr);
    ASSERT_NE(at_high, nullptr);
    EXPECT_EQ(at_low->page_id, 129u);
    EXPECT_EQ(at_low->slot, 1u);
    EXPECT_EQ(at_high->page_id, 130u);
    EXPECT_EQ(at_high->slot, 2u);

    // A step id past the twelve bits the id leaves is a miss: packed, step
    // 4,096 is step 0 and would answer with step 0's entry.
    EXPECT_EQ(kMaxTrailStepId, 4095u);
    EXPECT_EQ(replay.Find(kMaxTrailStepId + 1, low_tuple_key), nullptr);
    EXPECT_EQ(replay.Find(0x10000, low_tuple_key), nullptr);
}

TEST_F(WaystoneReplayTest, AStepIdAndATupleKeysUpperBitsNeverShareAKey) {
    // The half move - the mask widened to 52 bits with the shift left at 48
    // - packs `(1, k)` and `(0, k + 2^48)` to one key; the cell above lets
    // that mutant live.
    ASSERT_EQ(Run("CREATE TABLE u (id int64, w int64) BTREE").substr(0, 7), "CREATED");
    auto chain = ChainOf(boot_->catalog,
                         "SELECT a.v, b.w FROM t AS a JOIN u AS b ON a.id = b.id WHERE a.id = 3");
    ASSERT_TRUE(chain.ok()) << chain.status().message();
    ASSERT_GE(chain.value().steps.size(), 2u);

    const std::uint64_t k = 3;
    const std::uint64_t k_high = k + (std::uint64_t{1} << 48);
    const stats::WaystoneEntry entries[] = {
        ValidEntry(chain.value().steps[1].rel_oid, 1, k, 131, 3),
        ValidEntry(chain.value().steps[0].rel_oid, 0, k_high, 132, 4)};

    TrailReplay replay;
    replay.Build(chain.value(), entries);
    ASSERT_EQ(replay.size(), 2u) << "a step id and a tuple key's upper bits are two keys";
    const TrailLocation* one = replay.Find(1, k);
    const TrailLocation* zero = replay.Find(0, k_high);
    ASSERT_NE(one, nullptr);
    ASSERT_NE(zero, nullptr);
    EXPECT_EQ(one->page_id, 131u);
    EXPECT_EQ(zero->page_id, 132u);
}

// A chain can hold a step past `kMaxTrailStepId`. A row found there makes the
// whole trail unrecordable - a partial one cannot be told from a complete one
// - and an entry naming such a step is passed over at the build.
TEST_F(WaystoneReplayTest, AStepPastTheTrailsBitsRecordsNothingAndIsNotReplayed) {
    TrailCollector trail(4);
    TouchedTuple touched;
    touched.tuple_key = 3;
    touched.step_id = kMaxTrailStepId;
    trail.Add(touched);
    EXPECT_FALSE(trail.overflowed());
    EXPECT_EQ(trail.entries().size(), 1u);
    touched.step_id = kMaxTrailStepId + 1;
    trail.Add(touched);
    EXPECT_TRUE(trail.overflowed());
    EXPECT_EQ(trail.entries().size(), 1u);

    auto chain = ChainOf(boot_->catalog, "SELECT * FROM t WHERE id = 3");
    ASSERT_TRUE(chain.ok()) << chain.status().message();
    // The one step renumbered to 4,096, which its pack would fold onto 0.
    chain.value().steps[0].step_id = kMaxTrailStepId + 1;
    const stats::WaystoneEntry past = ValidEntry(chain.value().steps[0].rel_oid,
                                                 kMaxTrailStepId + 1, 3, 131, 3);
    TrailReplay replay;
    replay.Build(chain.value(), {&past, 1});
    EXPECT_TRUE(replay.empty());
}

}  // namespace
}  // namespace kds::exec
