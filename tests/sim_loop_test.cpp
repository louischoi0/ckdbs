#include "sim/loop.hpp"

#include <algorithm>
#include <cstring>
#include <fstream>
#include <set>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "sim/faults.hpp"
#include "sim/instance.hpp"
#include "sim/integrity.hpp"
#include "sim/minimize.hpp"
#include "sim/oracle.hpp"
#include "sim/reply.hpp"
#include "sim/rng.hpp"
#include "sim/workload.hpp"

#include "kds/catalog/catalog.hpp"
#include "kds/storage/heap/heap_page.hpp"
#include "kds/storage/tagged_cell.hpp"
#include "kds/storage/varheap.hpp"
#include "kds/wal/log_scanner.hpp"
#include "kds/wal/record.hpp"
#include "view_text.hpp"

// The simulation harness's own regression suite (bench/workplan-teststrategy
// SIM01-SIM04). The committed seed corpus in tests/testdata/sim_seeds.txt is
// regression-mandatory: a seed added there runs here forever, and removing
// one takes the same justification as deleting a test.

namespace kds::sim {
namespace {

std::vector<std::uint64_t> CommittedSeeds() {
    std::ifstream in(std::string(KDS_SOURCE_DIR) + "/tests/testdata/sim_seeds.txt");
    std::vector<std::uint64_t> seeds;
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty() || line[0] == '#') continue;
        seeds.push_back(std::stoull(line));
    }
    return seeds;
}

// ---- SIM01/SIM03: determinism ---------------------------------------------

std::vector<std::string> OpLog(std::uint64_t seed, std::size_t n) {
    Workload workload(Rng(seed).Fork("workload"), Profile::kUniform);
    std::vector<std::string> log;
    log.reserve(n);
    for (std::size_t i = 0; i < n; ++i) log.push_back(workload.Next().sql);
    return log;
}

TEST(SimWorkload, SameSeedYieldsTheByteIdenticalOperationLog) {
    EXPECT_EQ(OpLog(42, 2000), OpLog(42, 2000));
}

TEST(SimWorkload, DifferentSeedsYieldDifferentOperationLogs) {
    EXPECT_NE(OpLog(42, 2000), OpLog(43, 2000));
}

// ---- SIM03/SIM04: the loop over the committed corpus ----------------------

TEST(SimLoop, TenThousandOpCleanRunAgreesWithTheOracleOnEveryRead) {
    SimConfig config;
    config.seed = 1;
    config.ops = 10000;
    config.mode = SimMode::kClean;
    const SimVerdict verdict = RunSimulation(config);
    EXPECT_TRUE(verdict.ok) << verdict.Summary(config);
    EXPECT_GT(verdict.reads_checked, 1000u);
    EXPECT_EQ(verdict.gated_missing_rows, 0u);
}

TEST(SimLoop, CleanRunsHoldOnEveryCommittedSeed) {
    std::size_t retired = 0;
    for (const std::uint64_t seed : CommittedSeeds()) {
        SimConfig config;
        config.seed = seed;
        config.ops = 2000;
        config.mode = SimMode::kClean;
        const SimVerdict verdict = RunSimulation(config);
        EXPECT_TRUE(verdict.ok) << verdict.Summary(config);
        EXPECT_EQ(verdict.gated_missing_rows, 0u) << verdict.Summary(config);
        // CD: the column cycle reached a clean on every committed seed.
        EXPECT_GT(verdict.columns_cleaned, 0u) << verdict.Summary(config);
        retired += verdict.unasked_retired_rows;
    }
    // KEY-AA-001-S4: no statement retires a deleted row, so the corpus's
    // retires are the driver's on the harness tick. Every read above was
    // checked against the oracle with them under way.
    EXPECT_GT(retired, 0u) << "no committed seed's retire driver retired a row";
}

// `--heap`: every relation a heap, its slots released and reused, the shapes
// on, Waystone and the Cabin store drawn as `ckdbs-sim` draws them.
TEST(SimLoop, HeapRelationsAgreeWithTheOracleCleanAndCrashed) {
    std::size_t reused = 0, rebound = 0;
    for (std::uint64_t seed = 1; seed <= 6; ++seed) {
        for (const SimMode mode : {SimMode::kClean, SimMode::kCrash}) {
            SimConfig config;
            config.seed = seed;
            config.ops = 1500;
            config.mode = mode;
            config.profile = Profile::kColliding;
            config.power_cut = PowerCut::kLog;
            config.shapes = true;
            config.heap = true;
            const SimVerdict verdict = RunSimulation(config);
            EXPECT_TRUE(verdict.ok) << verdict.Summary(config);
            reused += verdict.slots_reused;
            rebound += verdict.named_rebound;
        }
    }
    EXPECT_GT(reused, 0u) << "no slot was released and taken again";
    EXPECT_GT(rebound, 0u) << "no deleted key was named again";
}

// BR-S8: every committed seed, in every mode, takes a base backup across a
// window of its ops - checkpoints, writebacks, recycling and reclaims
// running under the copy - and the backup restores to exactly the oracle at
// its stop. Waystone and the Cabin store on, since their pages are the
// unlogged ones a restore must not trust.
TEST(SimLoop, ABackupTakenAcrossTheRunRestoresToItsStopOnEveryCommittedSeed) {
    for (const SimMode mode : {SimMode::kClean, SimMode::kSyncCrash, SimMode::kCrash}) {
        for (const std::uint64_t seed : CommittedSeeds()) {
            SimConfig config;
            config.seed = seed;
            config.ops = 600;
            config.iterations = 2;
            config.mode = mode;
            config.backup = true;
            FeatureToggles on;
            on.waystone = on.cabins = on.access_statistics = true;
            config.toggles = on;
            const SimVerdict verdict = RunSimulation(config);
            EXPECT_TRUE(verdict.ok) << verdict.Summary(config);
            EXPECT_GT(verdict.backups_restored, 0u) << verdict.Summary(config);
        }
    }
}

// WAL-AB-001-S3, `gf-s2-proof.md` §6's C13 (lemma (f); no guard - it pins
// that no reader refuses an earlier segment's bytes): the same backups, with
// the log's body pool on, so the copied segments, the restore's mount and
// every crash of the run read new segments laid over retired ones. The
// backup here is the server copy's log range; a snapshot's differs in how
// the data file is copied, not in what the log's readers meet. Five times
// the other cell's ops, in one iteration: a body is taken only once a run
// has retired a segment and rolled again, which a crash mode's drawn cut
// often comes before - so the count that must not be zero is the clean
// mode's, and what it shows is that the runs met the pool, not that each
// backup's own range held a taken body (that reading is
// `wal_body_pool_test.cpp`'s copied-segment cell).
TEST(SimLoop, ABackupAcrossRecycledSegmentBodiesRestoresToItsStopOnEveryCommittedSeed) {
    std::size_t taken_clean = 0;
    std::uint64_t standby_segments = 0;
    for (const SimMode mode : {SimMode::kClean, SimMode::kSyncCrash, SimMode::kCrash}) {
        for (const std::uint64_t seed : CommittedSeeds()) {
            SimConfig config;
            config.seed = seed;
            config.ops = 3000;
            config.iterations = 1;
            config.mode = mode;
            config.backup = true;
            config.pool_bodies = true;
            config.power_cut = mode == SimMode::kCrash ? PowerCut::kLog : PowerCut::kNone;
            const SimVerdict verdict = RunSimulation(config);
            EXPECT_TRUE(verdict.ok) << verdict.Summary(config);
            EXPECT_GT(verdict.backups_restored, 0u) << verdict.Summary(config);
            if (mode == SimMode::kClean) taken_clean += verdict.bodies_taken;
            standby_segments += verdict.standby_segments;
        }
    }
    EXPECT_GT(standby_segments, 0u) << "no standby followed a segment past its backup";
    EXPECT_GT(taken_clean, 0u) << "no run laid a segment over another: the pool was not met";
}

TEST(SimLoop, SyncCrashKeepsEverySyncedRowOnEveryCommittedSeed) {
    std::size_t rebound = 0;
    for (const std::uint64_t seed : CommittedSeeds()) {
        SimConfig config;
        config.seed = seed;
        config.ops = 1500;
        config.mode = SimMode::kSyncCrash;
        config.iterations = 3;
        const SimVerdict verdict = RunSimulation(config);
        EXPECT_TRUE(verdict.ok) << verdict.Summary(config);
        rebound += verdict.named_rebound;
    }
    // KEY-AA-001-S2: the corpus names deleted keys again, so a row placed
    // over a tombstone is among what each crash is reconciled against.
    EXPECT_GT(rebound, 0u) << "no seed named a deleted key again: the rebind went uncrashed";
}

TEST(SimLoop, CrashAnywhereFabricatesNothingOnEveryCommittedSeed) {
    std::size_t rebound = 0;  // KEY-AA-001-S2, as the sync-crash cell's
    for (const std::uint64_t seed : CommittedSeeds()) {
        for (const Profile profile :
             {Profile::kUniform, Profile::kZipfian, Profile::kColliding}) {
            SimConfig config;
            config.seed = seed;
            config.ops = 1500;
            config.mode = SimMode::kCrash;
            config.profile = profile;
            config.iterations = 3;
            const SimVerdict verdict = RunSimulation(config);
            EXPECT_TRUE(verdict.ok) << verdict.Summary(config);
            rebound += verdict.named_rebound;
        }
    }
    EXPECT_GT(rebound, 0u) << "no seed named a deleted key again: the rebind went uncrashed";
}

// A run long enough to roll a WAL segment and to grow a var-heap chain, which
// **the corpus above never does**: at 1500 ops the stream stays inside its
// first 1 MiB segment and a spilled value rarely fills a var-heap page. Two
// recovery defects lived in exactly that gap and the suite was green over both
// of them (2026-08-12):
//
//   - a VARHEAP_APPEND naming a page no PAGE_INIT created, because var-heap
//     growth was unlogged: the mount **refused**;
//   - a segment sealed with no room for a PAD read as a torn tail, so every
//     record in every later segment was dropped: rows **missing** after the
//     restart.
//
// Seed 24 at 3500 ops is where the second one was caught. One seed and one
// iteration, kept cheap on purpose - what this guards is the two boundaries,
// and the breadth is the corpus's job.
TEST(SimLoop, ALongRunRollsASegmentAndStillRecoversEveryAcknowledgedRow) {
    SimConfig config;
    config.seed = 24;
    config.ops = 3500;
    config.mode = SimMode::kCrash;
    config.iterations = 1;
    const SimVerdict verdict = RunSimulation(config);
    EXPECT_TRUE(verdict.ok) << verdict.Summary(config);
    EXPECT_EQ(verdict.gated_missing_rows, 0u);
    EXPECT_GT(verdict.segments_recycled, 0u) << "the run never left its first segment";
}

// Names of several var-heap chunks (TYPE-AA-001-S5), crashed at a seed-drawn
// op and reconciled whole; the integrity walk follows every chain.
TEST(SimLoop, ValuesLongerThanAPageSurviveACrashWhole) {
    for (std::uint64_t seed = 1; seed <= 6; ++seed) {
        SimConfig config;
        config.seed = seed;
        config.ops = 600;
        config.mode = SimMode::kCrash;
        config.power_cut = PowerCut::kLog;
        config.iterations = 2;
        config.long_values = true;
        const SimVerdict verdict = RunSimulation(config);
        EXPECT_TRUE(verdict.ok) << verdict.Summary(config);
        EXPECT_EQ(verdict.gated_missing_rows, 0u);
    }
}

// A vector column in each place (TYPE-AC-001-S2), its value written, superseded
// and carried over a crash and over a device failing under a statement.
TEST(SimLoop, AVectorInEitherPlaceIsReadWholeAfterACrash) {
    for (const FaultProfile faults : {FaultProfile::kNone, FaultProfile::kIo}) {
        for (std::uint64_t seed = 1; seed <= 8; ++seed) {
            SimConfig config;
            config.seed = seed;
            config.ops = 600;
            config.mode = SimMode::kCrash;
            config.power_cut = PowerCut::kLog;
            config.faults = faults;
            config.iterations = 2;
            config.heap = seed % 4 == 0;
            config.conversions = seed % 2 == 1;
            config.vectors = true;
            const SimVerdict verdict = RunSimulation(config);
            EXPECT_TRUE(verdict.ok) << verdict.Summary(config);
            EXPECT_EQ(verdict.gated_missing_rows, 0u);
        }
    }
}

// The type of a column changed back and forth (TYPE-AB-001-S3), its values read
// whole after each and reconciled after the crash. Fault-free, and with the
// devices failing under the statement among the others.
TEST(SimLoop, AColumnsTypeChangedLosesNoValueUnderACrash) {
    for (const FaultProfile faults : {FaultProfile::kNone, FaultProfile::kIo}) {
        std::size_t done = 0;
        for (std::uint64_t seed = 1; seed <= 8; ++seed) {
            SimConfig config;
            config.seed = seed;
            config.ops = 700;
            config.mode = SimMode::kCrash;
            config.power_cut = PowerCut::kLog;
            config.faults = faults;
            config.iterations = 2;
            config.conversions = true;
            const SimVerdict verdict = RunSimulation(config);
            EXPECT_TRUE(verdict.ok) << verdict.Summary(config);
            EXPECT_EQ(verdict.gated_missing_rows, 0u);
            done += verdict.conversions;
        }
        EXPECT_GT(done, 10u) << "the stream hardly converts under "
                             << FaultProfileName(faults);
    }
}

// A clean shutdown has to publish an anchor, or the next mount re-reads
// everything the last run wrote.
//
// RC08 bounded the mount after a *crash* by checkpointing at the end of
// recovery. A graceful stop had no equivalent: it synced and left the anchor
// wherever the last cadence tick put it, so the first mount afterwards rescanned
// every record since - measured as a cleanly stopped 2000-row instance re-reading
// all 10,883 of its own records (`bench/results-wal-recovery.md`). The harness
// runs no cadence checkpointer at all, which makes it the sharpest place to
// assert this: without the shutdown checkpoint the anchor here would still be the
// *mount's* one, and every row written after it would be rescanned.
TEST(SimInstanceTest, AMountAfterACleanStopDoesNotRereadTheRunsWholeLog) {
    auto instance = SimInstance::Create();
    ASSERT_TRUE(instance.ok()) << instance.status().message();
    SimInstance& db = *instance.value();

    ASSERT_EQ(db.Execute("CREATE TABLE t (id int64, v int64)").rfind("CREATED", 0), 0u);
    for (int i = 0; i < 200; ++i) {
        const std::string reply = db.Execute("INSERT INTO t VALUES (" + std::to_string(i) + ")");
        ASSERT_EQ(reply.rfind("INSERTED", 0), 0u) << reply;
    }

    ASSERT_TRUE(db.CleanShutdown().ok());
    ASSERT_TRUE(db.Reboot().ok());

    // The 200 inserts are below the shutdown checkpoint's anchor, so the mount
    // sees only what followed it: the checkpoint's own two records. The exact
    // number is not the property - "far fewer than were written" is - so this
    // asserts the bound rather than the constant.
    EXPECT_LT(db.recovery().records, 20u)
        << "the mount re-read " << db.recovery().records
        << " records after a clean stop, so the shutdown published no usable anchor";
    EXPECT_EQ(db.recovery().redo_applied, 0u)
        << "a cleanly stopped instance has nothing to redo";

    // And the rows are all there, which is what makes the cheap mount honest
    // rather than a mount that skipped work it owed.
    const std::string count = db.Execute("SELECT COUNT(*) FROM t");
    EXPECT_NE(count.find("200"), std::string::npos) << count;
}

// The durability assertion must be able to fire — a gate that cannot fail is
// not a gate (docs/workplan-wal-recovery.md RC10).
//
// **How this test had to change when recovery landed.** It used to run seed 4
// with the gate off, assert that the seed lost acknowledged rows, then arm the
// gate and watch the same run fail. That premise is gone: with recovery
// running at mount, seed 4 loses nothing, and the old test failed on its own
// `ASSERT_GT(gated_missing_rows, 0)` — "this seed no longer loses rows; pick
// one that does or the gate test is vacuous". Which was the harness correctly
// reporting that the engine had improved underneath it.
//
// So the violating image is hand-fed now, per RC10: `skip_recovery` boots the
// same crashed devices *without* the phase, which is exactly the engine as it
// stood before RV1 — and the armed assertion must fail on it, naming rows.
// The pair is what carries the proof: same seed, same crash, recovery the only
// difference.
TEST(SimLoop, TheDurabilityAssertionFiresOnARecoverylessBoot) {
    SimConfig armed;
    armed.seed = 4;
    armed.ops = 500;
    armed.mode = SimMode::kCrash;
    armed.iterations = 3;
    armed.assert_recovery = true;

    const SimVerdict recovered = RunSimulation(armed);
    EXPECT_TRUE(recovered.ok) << recovered.Summary(armed);
    EXPECT_EQ(recovered.gated_missing_rows, 0u);

    SimConfig without = armed;
    without.skip_recovery = true;
    const SimVerdict fired = RunSimulation(without);
    ASSERT_FALSE(fired.ok) << "the assertion cannot fail, so it proves nothing";
    // Skipping recovery leaves committed rows unredone (missing) or a
    // loser's rows un-undone (never accepted); which one the seed's stream
    // reaches first moves with the workload - BD-S4's named keys moved it,
    // and a row a SYNC covered is named as lost.
    EXPECT_TRUE(fired.detail.find("missing") != std::string::npos ||
                fired.detail.find("lost a SYNCed row") != std::string::npos ||
                fired.detail.find("never accepted") != std::string::npos)
        << fired.detail;
}

// ---- SIM02: each corruption is caught by exactly its category -------------

class SimIntegrityCorruption : public ::testing::Test {
protected:
    void SetUp() override {
        auto instance = SimInstance::Create();
        ASSERT_TRUE(instance.ok()) << instance.status().message();
        instance_ = std::move(instance.value());
    }

    // A short varchar stays inline; ~200 bytes spills. Two relations, a heap
    // (hidden tuple key, BZ-R1) and a btree with a declared one, each a
    // clustered tree the sweep walks the same way.
    void MakeTables() {
        ASSERT_EQ(instance_->Execute("CREATE TABLE h (v int64, name varchar) HEAP")
                      .substr(0, 7),
                  "CREATED");
        ASSERT_EQ(instance_->Execute("CREATE TABLE b (id int64, v int64, name varchar) BTREE")
                      .substr(0, 7),
                  "CREATED");
    }

    InsertedAt Insert(const std::string& table, std::int64_t v, const std::string& name) {
        const std::string reply = instance_->Execute("INSERT INTO " + table + " VALUES (" +
                                                     std::to_string(v) + ", '" + name + "')");
        auto at = ParseInserted(reply);
        EXPECT_TRUE(at.has_value()) << reply;
        return at.value_or(InsertedAt{});
    }

    // The tuple's stored bytes: header (20 B) then payload. Returned as a
    // mutable pointer into the resident frame.
    std::byte* TupleBase(const InsertedAt& at) {
        auto page = instance_->store().Get(at.page);
        EXPECT_TRUE(page.ok());
        heap::PageView view(page.value().bytes());
        auto tuple = view.ReadTuple(at.slot);
        EXPECT_TRUE(tuple.ok());
        const std::byte* payload = tuple.value().payload.data();
        return page.value().bytes().data() + (payload - page.value().bytes().data()) -
               heap::kTupleHeaderOnDiskSize;
    }

    IntegrityReport Check() {
        return CheckInstance(instance_->store(), instance_->catalog(),
                             instance_->superblock().next_trx_id());
    }

    // Exactly one category fires, and it is `kind`.
    void ExpectOnly(const IntegrityReport& report, CheckKind kind) {
        EXPECT_EQ(report.CountOf(kind), report.findings.size()) << report.Summary();
        EXPECT_GE(report.CountOf(kind), 1u) << report.Summary();
    }

    std::unique_ptr<SimInstance> instance_;
};

TEST_F(SimIntegrityCorruption, AValidInstancePassesWithCoverage) {
    MakeTables();
    for (int i = 0; i < 20; ++i) {
        Insert("h", i, "short");
        Insert("b", i, std::string(200, 'x'));
    }
    const IntegrityReport report = Check();
    EXPECT_TRUE(report.ok()) << report.Summary();
    EXPECT_EQ(report.relations_swept, 2u);
    EXPECT_GT(report.pages_swept, 0u);
    EXPECT_GE(report.tuples_swept, 40u);
}

TEST_F(SimIntegrityCorruption, NonzeroKeystoneReservedBitsAreAKeystoneFinding) {
    MakeTables();
    const InsertedAt at = Insert("h", 7, "short");
    // `reserved` is the word's top four bits (`id:52 | flags:8 | reserved:4`),
    // byte 7's high half little-endian; its low half is `flags`, which the
    // check does not judge.
    std::byte* keystone = TupleBase(at) + heap::kTupleHeaderOnDiskSize;
    keystone[7] = std::byte{0xA0};
    ExpectOnly(Check(), CheckKind::kKeystone);
}

TEST_F(SimIntegrityCorruption, ANeverIssuedTrxIdIsATrxIdFinding) {
    MakeTables();
    const InsertedAt at = Insert("h", 7, "short");
    const std::uint64_t huge = (1ull << 47);
    std::memcpy(TupleBase(at), &huge, sizeof huge);  // trx_id is header offset 0
    ExpectOnly(Check(), CheckKind::kTrxId);
}

TEST_F(SimIntegrityCorruption, AnImplausibleUndoPtrIsAnUndoPtrFinding) {
    MakeTables();
    const InsertedAt at = Insert("h", 7, "short");
    // Offset 5 is inside the undo page header — structurally impossible.
    const std::uint64_t bogus = (3ull << 16) | 5;
    std::memcpy(TupleBase(at) + 8, &bogus, sizeof bogus);  // undo_ptr is header offset 8
    ExpectOnly(Check(), CheckKind::kUndoPtr);
}

TEST_F(SimIntegrityCorruption, AnIdBelowItsPageMinKeyIsAChainOrderFinding) {
    MakeTables();
    InsertedAt first = Insert("b", 0, "pad");
    InsertedAt victim{};
    // Grow the tree until a tuple lands on a second leaf; an ascending key
    // opens a new rightmost leaf at its own id (BD-S2), so id 1 is below it
    // by construction. A heap page's `min_key` is 1, below every valid id.
    for (int i = 1; i < 300 && victim.page == 0; ++i) {
        const InsertedAt at = Insert("b", i, "pad");
        if (at.page != first.page) victim = at;
    }
    ASSERT_NE(victim.page, 0u) << "the tree never grew";
    const std::uint64_t low_id = 1;  // valid Keystone encoding, wrong page
    std::memcpy(TupleBase(victim) + heap::kTupleHeaderOnDiskSize, &low_id, sizeof low_id);
    ExpectOnly(Check(), CheckKind::kChainOrder);
}

TEST_F(SimIntegrityCorruption, ALowerKeyInALaterSlotIsASlotOrderFinding) {
    // BB-R6: a page's slot order is its key order. Two rows of one leaf
    // trade Keystone words, so the leaf holds 3, 2, 1 in slots 0, 1, 2 -
    // every id still inside the page's bounds, which is why kChainOrder
    // cannot see it.
    MakeTables();
    const InsertedAt first = Insert("b", 1, "short");
    Insert("b", 2, "short");
    const InsertedAt third = Insert("b", 3, "short");
    ASSERT_EQ(first.page, third.page);
    const std::uint64_t id_first = first.id;
    const std::uint64_t id_third = third.id;
    std::memcpy(TupleBase(first) + heap::kTupleHeaderOnDiskSize, &id_third, sizeof id_third);
    std::memcpy(TupleBase(third) + heap::kTupleHeaderOnDiskSize, &id_first, sizeof id_first);
    ExpectOnly(Check(), CheckKind::kSlotOrder);
}

TEST_F(SimIntegrityCorruption, ASpilledCellPointingOffChainIsAVarHeapFinding) {
    MakeTables();
    const InsertedAt at = Insert("h", 7, std::string(200, 'y'));  // spills

    // Named, not iterated straight off the call: `StatusOr::value()` returns
    // a reference, so binding a range-for to it leaves the temporary
    // StatusOr - and the vector inside it - dead before the first
    // iteration (ASan: stack-use-after-scope). C++23 extends the
    // temporary's life here; C++20 does not.
    auto tables = instance_->catalog().ListTables();
    ASSERT_TRUE(tables.ok());
    catalog::Oid h_oid = 0;
    for (const auto& row : tables.value()) {
        if (catalog::NameView(row.name) == "h") h_oid = row.oid;
    }
    ASSERT_NE(h_oid, 0u);
    auto access = instance_->catalog().InitTableAccess(h_oid);
    ASSERT_TRUE(access.ok());
    // The varchar column's cell offset from the layout — column 2.
    const std::uint32_t cell_offset = access.value()->layout.offsets[2];

    std::byte* cell = TupleBase(at) + heap::kTupleHeaderOnDiskSize + cell_offset;
    ASSERT_EQ(cell[0], std::byte{2}) << "expected a spilled cell";
    const std::uint64_t bogus_ptr = varheap::EncodePtr(varheap::VarHeapPtr{3, 0});
    std::memcpy(cell + storage::kCellSpilledPtrOffset, &bogus_ptr, sizeof bogus_ptr);
    ExpectOnly(Check(), CheckKind::kVarHeap);
}

// The sweep's category, proved on a **recoveryless** boot (RC10's fault
// injection): the flush runs in page-id order, so the torn write lands on
// a catalog page - and since RV3 logs catalog mutations, a *recovered*
// mount no longer serves that page at all (the test below pins that).
// Skipping recovery is what still boots the corrupt store the sweep needs.
TEST_F(SimIntegrityCorruption, ATornPageWriteSurfacesAsAPageHeaderFinding) {
    auto without = SimInstance::Create({.skip_recovery = true});
    ASSERT_TRUE(without.ok()) << without.status().message();
    instance_ = std::move(without.value());
    MakeTables();
    for (int i = 0; i < 20; ++i) Insert("h", i, "short");

    // The next page write reaches the platter half-done, then power is
    // lost. On the rebooted store the torn page fails its checksum on
    // first read — the device-backed sweep's category.
    //
    // Synced once untorn first, so the torn write is the insert's page: page
    // 0 is dirty from the bootstrap, and a torn page 0 refuses the boot.
    ASSERT_EQ(instance_->Execute("SYNC"), "OK synced");
    Insert("h", 20, "short");
    instance_->page_device().TearNextWrite(100);
    ASSERT_EQ(instance_->Execute("SYNC"), "OK synced");
    instance_->Crash();
    ASSERT_TRUE(instance_->Reboot().ok());

    // No recovery ran, so the ceiling is page 0's and below the rows' ids.
    const IntegrityReport report =
        CheckInstance(instance_->store(), instance_->page_device(), instance_->catalog(),
                      /*next_trx_id=*/0);
    EXPECT_GE(report.CountOf(CheckKind::kPageHeader), 1u) << report.Summary();
}

// RV3's stronger arm of the same scenario: with catalog mutations logged,
// redo *names* the torn catalog page. Until DB it found no image to heal it
// with and refused the mount; since DB the page's write fetch logged one
// after the page's last copy, so the mount heals the tear and serves what
// was committed (wal.md §10, DB-R1).
TEST_F(SimIntegrityCorruption, ATornCatalogPageIsHealedAtTheMount) {
    MakeTables();
    for (int i = 0; i < 20; ++i) Insert("h", i, "short");

    instance_->page_device().TearNextWrite(100);
    ASSERT_EQ(instance_->Execute("SYNC"), "OK synced");
    instance_->Crash();

    Status rebooted = instance_->Reboot();
    ASSERT_TRUE(rebooted.ok()) << rebooted.message();
    EXPECT_GE(instance_->recovery().pages_healed, 1u) << "the mount healed no page";
    EXPECT_NE(instance_->Execute("SELECT COUNT(*) FROM h").find("20"), std::string::npos)
        << instance_->Execute("SELECT COUNT(*) FROM h");
    const IntegrityReport report =
        CheckInstance(instance_->store(), instance_->page_device(), instance_->catalog(),
                      instance_->superblock().next_trx_id());
    EXPECT_TRUE(report.ok()) << report.Summary();
}

// DH-S2: a tear healed from a packed image, through the production path -
// the store's write fetch, the manager's packer, the mount's redo. The torn
// write is the second SYNC's first, which the trace names: a catalog page
// bootstrap created, copied by the first SYNC and written again by the
// inserts after it. The log from the first SYNC on holds, for that page, a
// PACKED_PAGE_IMAGE and neither a PAGE_INIT nor a verbatim image - so the
// packed image is the whole-page record the heal can only have come from.
TEST_F(SimIntegrityCorruption, ATornPageIsHealedFromAPackedImage) {
    MakeTables();
    for (int i = 0; i < 20; ++i) Insert("h", i, "short");
    ASSERT_EQ(instance_->Execute("SYNC"), "OK synced");  // every page copied: each owes an image
    const auto synced_at =
        testing_view::MetaField(instance_->Execute("SHOW META"), "wal_append_lsn");
    ASSERT_TRUE(synced_at.has_value());
    for (int i = 20; i < 40; ++i) Insert("h", i, "short");

    instance_->page_device().ClearTrace();
    instance_->page_device().TearNextWrite(100);
    ASSERT_EQ(instance_->Execute("SYNC"), "OK synced");
    PageId torn = kInvalidPageId;
    for (const auto& op : instance_->page_device().trace()) {
        if (op.kind == storage::MemoryPageDevice::OpKind::kWrite) {
            torn = op.first_page_id;  // the torn write's first page takes the 100 bytes
            break;
        }
    }
    ASSERT_NE(torn, kInvalidPageId) << "the SYNC wrote no page";

    // Every whole-page record the log holds for the torn page since the
    // first SYNC, and what the write fetch logged in all.
    std::size_t packed_for_torn = 0, other_whole_for_torn = 0, packed = 0, verbatim_fetch = 0;
    const auto scanned = wal::ScanLog(
        instance_->log_device(), 0, std::stoull(*synced_at), [&](const wal::DecodedRecord& r) {
            const bool for_torn = r.header.page_id == torn;
            switch (r.type()) {
                case wal::RecordType::kPackedPageImage:
                    ++packed;
                    packed_for_torn += for_torn;
                    break;
                case wal::RecordType::kFullPageImage:
                    // A write fetch's image is at `kNoTxnId`; a DDL's is not.
                    verbatim_fetch += r.header.txn_id == wal::kNoTxnId;
                    other_whole_for_torn += for_torn;
                    break;
                case wal::RecordType::kPageInit:
                    other_whole_for_torn += for_torn;
                    break;
                default:
                    break;
            }
            return Status::OK();
        });
    ASSERT_TRUE(scanned.ok()) << scanned.status().message();
    ASSERT_GE(packed_for_torn, 1u) << "page " << torn << " was not imaged packed";
    EXPECT_EQ(other_whole_for_torn, 0u) << "page " << torn << " has another whole-page record";
    EXPECT_GE(packed, 2u);
    EXPECT_EQ(verbatim_fetch, 0u) << "a page of these small tables did not pack";

    instance_->Crash();
    Status rebooted = instance_->Reboot();
    ASSERT_TRUE(rebooted.ok()) << rebooted.message();
    EXPECT_GE(instance_->recovery().pages_healed, 1u) << "the mount healed no page";
    EXPECT_NE(instance_->Execute("SELECT COUNT(*) FROM h").find("40"), std::string::npos)
        << instance_->Execute("SELECT COUNT(*) FROM h");
    const IntegrityReport report =
        CheckInstance(instance_->store(), instance_->page_device(), instance_->catalog(),
                      instance_->superblock().next_trx_id());
    EXPECT_TRUE(report.ok()) << report.Summary();
}

// DB's tests (workorder-db-torn-page-healing.md §5): recovery run twice is
// a no-op - the second mount, crashed into with nothing run between, finds
// the healed page whole and serves the same rows.
TEST_F(SimIntegrityCorruption, AHealedMountCrashedAndMountedAgainServesTheSameRows) {
    MakeTables();
    for (int i = 0; i < 20; ++i) Insert("h", i, "short");
    instance_->page_device().TearNextWrite(100);
    ASSERT_EQ(instance_->Execute("SYNC"), "OK synced");
    instance_->Crash();
    Status rebooted = instance_->Reboot();
    ASSERT_TRUE(rebooted.ok()) << rebooted.message();
    ASSERT_GE(instance_->recovery().pages_healed, 1u);

    instance_->Crash();
    rebooted = instance_->Reboot();
    ASSERT_TRUE(rebooted.ok()) << rebooted.message();
    EXPECT_EQ(instance_->recovery().pages_healed, 0u) << "the first mount left a page torn";
    EXPECT_NE(instance_->Execute("SELECT COUNT(*) FROM h").find("20"), std::string::npos)
        << instance_->Execute("SELECT COUNT(*) FROM h");
    const IntegrityReport report =
        CheckInstance(instance_->store(), instance_->page_device(), instance_->catalog(),
                      instance_->superblock().next_trx_id());
    EXPECT_TRUE(report.ok()) << report.Summary();
}

// DB-R2: the healing mount loses its power at its own first page write, so
// the torn page is still torn when the second mount replays the same range
// - which nothing the first mount did may have moved under it.
TEST_F(SimIntegrityCorruption, AHealingMountCutAtItsFirstWriteHealsAtTheNext) {
    MakeTables();
    for (int i = 0; i < 20; ++i) Insert("h", i, "short");
    instance_->page_device().TearNextWrite(100);
    ASSERT_EQ(instance_->Execute("SYNC"), "OK synced");
    instance_->Crash();
    instance_->page_device().LosePowerAtWrite(0, nullptr);
    (void)instance_->Reboot();  // a mount the power left is no mount
    ASSERT_TRUE(instance_->page_device().power_lost()) << "the mount wrote no page";
    instance_->Crash();
    const Status rebooted = instance_->Reboot();
    ASSERT_TRUE(rebooted.ok()) << rebooted.message();
    EXPECT_GE(instance_->recovery().pages_healed, 1u);
    EXPECT_NE(instance_->Execute("SELECT COUNT(*) FROM h").find("20"), std::string::npos)
        << instance_->Execute("SELECT COUNT(*) FROM h");
    const IntegrityReport report =
        CheckInstance(instance_->store(), instance_->page_device(), instance_->catalog(),
                      instance_->superblock().next_trx_id());
    EXPECT_TRUE(report.ok()) << report.Summary();
}

// A page written back twice is healable after the second write: the first
// write's copy re-armed the debt, the next write fetch logged a second
// image, and the tear of the second write heals from it. The checkpoints
// are what make the second image the only one in range: the first puts
// the PAGE_INIT behind the redo start, and the second - with the page
// clean, so not copied - puts the first image behind it too.
TEST_F(SimIntegrityCorruption, APageWrittenBackTwiceIsHealedAfterTheSecondWrite) {
    MakeTables();
    for (int i = 0; i < 10; ++i) Insert("h", i, "short");
    ASSERT_TRUE(instance_->RunCheckpoint().ok());
    for (int i = 10; i < 15; ++i) Insert("h", i, "short");
    instance_->page_device().ClearTrace();
    ASSERT_EQ(instance_->Execute("SYNC"), "OK synced");  // the first write
    std::set<PageId> written;
    for (const auto& e : instance_->page_device().trace()) {
        if (e.kind != storage::MemoryPageDevice::OpKind::kWrite) continue;
        for (std::uint32_t i = 0; i < e.nr_pages; ++i) written.insert(e.first_page_id + i);
    }
    ASSERT_TRUE(instance_->RunCheckpoint().ok());
    for (int i = 15; i < 20; ++i) Insert("h", i, "short");
    instance_->page_device().ClearTrace();
    instance_->page_device().TearNextWrite(100);
    ASSERT_EQ(instance_->Execute("SYNC"), "OK synced");  // the second, torn
    const auto& trace = instance_->page_device().trace();
    const auto torn = std::find_if(trace.begin(), trace.end(), [](const auto& e) {
        return e.kind == storage::MemoryPageDevice::OpKind::kWrite;
    });
    ASSERT_NE(torn, trace.end());
    ASSERT_EQ(written.count(torn->first_page_id), 1u)
        << "the torn page " << torn->first_page_id << " was not written the first time";
    instance_->Crash();
    Status rebooted = instance_->Reboot();
    ASSERT_TRUE(rebooted.ok()) << rebooted.message();
    EXPECT_GE(instance_->recovery().pages_healed, 1u);
    EXPECT_NE(instance_->Execute("SELECT COUNT(*) FROM h").find("20"), std::string::npos)
        << instance_->Execute("SELECT COUNT(*) FROM h");
    const IntegrityReport report =
        CheckInstance(instance_->store(), instance_->page_device(), instance_->catalog(),
                      instance_->superblock().next_trx_id());
    EXPECT_TRUE(report.ok()) << report.Summary();
}

// A torn page with no image and no PAGE_INIT in the replay range - a page
// a pre-DB engine wrote, stood for by a run with the images off from its
// creation and a checkpoint past every PAGE_INIT - is still refused, never
// served.
TEST_F(SimIntegrityCorruption, ATornPageWithNoImageInRangeIsStillRefused) {
    instance_->store().EnableFetchImages(false);
    MakeTables();
    for (int i = 0; i < 20; ++i) Insert("h", i, "short");
    ASSERT_TRUE(instance_->RunCheckpoint().ok());
    for (int i = 20; i < 25; ++i) Insert("h", i, "short");
    instance_->page_device().TearNextWrite(100);
    ASSERT_EQ(instance_->Execute("SYNC"), "OK synced");
    instance_->Crash();
    const Status rebooted = instance_->Reboot();
    if (!rebooted.ok()) {
        EXPECT_EQ(rebooted.code(), StatusCode::kCorruption) << rebooted.message();
        return;
    }
    EXPECT_EQ(instance_->recovery().pages_healed, 0u);
    const IntegrityReport report =
        CheckInstance(instance_->store(), instance_->page_device(), instance_->catalog(),
                      instance_->superblock().next_trx_id());
    EXPECT_FALSE(report.ok()) << "a torn page with nothing to heal it was served";
}

// ---- RV3: DDL is durable (docs/workplan-rv3-catalog-recovery.md) ----------
//
// Four crash shapes, each the smallest statement of one guarantee. kStrict
// where the test needs "acknowledged means durable in the log"; pages are
// deliberately never flushed unless the test flushes them, because redo
// rebuilding catalog pages from the log alone is the feature.

class Rv3CrashTest : public ::testing::Test {
protected:
    void MakeStrict() {
        auto instance = SimInstance::Create({.durability = wal::DurabilityClass::kStrict});
        ASSERT_TRUE(instance.ok()) << instance.status().message();
        instance_ = std::move(instance.value());
    }
    std::string Run(std::string_view sql) { return instance_->Execute(sql); }

    std::unique_ptr<SimInstance> instance_;
};

TEST_F(Rv3CrashTest, ACommittedCreateTableSurvivesACrashItsPagesNeverReached) {
    MakeStrict();
    ASSERT_EQ(Run("CREATE TABLE t (id int64, v int64)").substr(0, 7), "CREATED");
    ASSERT_EQ(Run("INSERT INTO t VALUES (7)").substr(0, 8), "INSERTED");

    // No SYNC: every catalog page dies with the crash, and redo alone must
    // bring the relation back - which is RV3's entire promise, and exactly
    // what `ddl_durable=0` used to disclaim.
    instance_->Crash();
    Status rebooted = instance_->Reboot();
    ASSERT_TRUE(rebooted.ok()) << rebooted.message();
    EXPECT_EQ(Run("DESCRIBE t").rfind("ERR", 0), std::string::npos)
        << "a committed CREATE TABLE did not survive the crash";
    EXPECT_NE(Run("SELECT id, v FROM t WHERE id = 1").find("7"), std::string::npos);
}

TEST_F(Rv3CrashTest, AnUncommittedCreateAtCrashLeavesNoRelation) {
    MakeStrict();
    ASSERT_EQ(Run("BEGIN").substr(0, 5), "BEGIN");
    ASSERT_EQ(Run("CREATE TABLE ghost (id int64, v int64)").substr(0, 7), "CREATED");
    // The hostile flush: the uncommitted rows reach the platter, WAL and
    // pages both. Recovery's undo phase - walking the undo records the
    // catalog's hook appended - is the only thing that can remove them.
    ASSERT_EQ(Run("SYNC"), "OK synced");
    instance_->Crash();
    ASSERT_TRUE(instance_->Reboot().ok());
    EXPECT_EQ(Run("DESCRIBE ghost").rfind("ERR", 0), 0u)
        << "an uncommitted CREATE TABLE survived the crash";
    // And the name is free - the half-created relation left no debris a
    // re-create trips on.
    EXPECT_EQ(Run("CREATE TABLE ghost (id int64, v int64)").substr(0, 7), "CREATED");
}

// A `CABIN` column's Cabin is a row of the `CREATE TABLE` that declared it,
// so whatever takes the relation back takes the Cabin with it: a
// `ROLLBACK`, through the trail, and the mount's undo of a loser, through
// the undo record the catalog's hook appended - the second held before the
// row reached the trail and is pinned here as coverage.
TEST_F(Rv3CrashTest, ARolledBackCreateTableTakesItsCabinWithIt) {
    MakeStrict();
    ASSERT_EQ(Run("BEGIN").substr(0, 5), "BEGIN");
    ASSERT_EQ(Run("CREATE TABLE ghost (id int64, v int64 CABIN)").substr(0, 7), "CREATED");
    EXPECT_NE(Run("SHOW CABINS").find("active"), std::string::npos)
        << "the creating transaction does not see its own Cabin";
    ASSERT_EQ(Run("ROLLBACK").substr(0, 8), "ROLLBACK");
    EXPECT_EQ(Run("SHOW CABINS").find("active"), std::string::npos) << Run("SHOW CABINS");

    // The name and the column are free: a re-create gets its Cabin again.
    const std::string again = Run("CREATE TABLE ghost (id int64, v int64 CABIN)");
    ASSERT_EQ(again.substr(0, 7), "CREATED");
    ASSERT_EQ(again.find("WARN"), std::string::npos) << again;
    EXPECT_NE(Run("SHOW CABINS").find("active"), std::string::npos);
}

TEST_F(Rv3CrashTest, AnUncommittedCreateTableAtCrashLeavesNoCabin) {
    MakeStrict();
    ASSERT_EQ(Run("BEGIN").substr(0, 5), "BEGIN");
    ASSERT_EQ(Run("CREATE TABLE ghost (id int64, v int64 CABIN)").substr(0, 7), "CREATED");
    ASSERT_EQ(Run("SYNC"), "OK synced");
    instance_->Crash();
    ASSERT_TRUE(instance_->Reboot().ok());
    EXPECT_EQ(Run("SHOW CABINS").find("active"), std::string::npos) << Run("SHOW CABINS");
}

TEST_F(Rv3CrashTest, AnUncommittedDropAtCrashLeavesTheRelationWhole) {
    MakeStrict();
    ASSERT_EQ(Run("CREATE TABLE keep (id int64, v int64)").substr(0, 7), "CREATED");
    ASSERT_EQ(Run("INSERT INTO keep VALUES (9)").substr(0, 8), "INSERTED");

    ASSERT_EQ(Run("BEGIN").substr(0, 5), "BEGIN");
    ASSERT_EQ(Run("DROP TABLE keep").rfind("ERR", 0), std::string::npos);
    // Same hostile flush: the retype and the delete-marks are on the
    // platter. Rolling them back at mount is the kOverwrite undo record
    // (the prior image is its only surviving copy) and the kDeleteMark
    // ones, through the ordinary recovery-undo machinery.
    ASSERT_EQ(Run("SYNC"), "OK synced");
    instance_->Crash();
    ASSERT_TRUE(instance_->Reboot().ok());
    EXPECT_EQ(Run("DESCRIBE keep").rfind("ERR", 0), std::string::npos)
        << "an uncommitted DROP TABLE stayed dropped across the crash";
    EXPECT_NE(Run("SELECT id, v FROM keep WHERE id = 1").find("9"), std::string::npos);
}

TEST_F(Rv3CrashTest, ACommittedCreateIndexAnswersProbesAfterACrash) {
    MakeStrict();
    ASSERT_EQ(Run("CREATE TABLE t (id int64, owner int64) BTREE").substr(0, 7), "CREATED");
    ASSERT_EQ(Run("INSERT INTO t VALUES (10)").substr(0, 8), "INSERTED");
    ASSERT_EQ(Run("CREATE INDEX by_owner ON t (owner)").rfind("ERR", 0), std::string::npos);

    instance_->Crash();
    Status rebooted = instance_->Reboot();
    ASSERT_TRUE(rebooted.ok()) << rebooted.message();

    EXPECT_NE(Run("SHOW INDEXES").find("by_owner"), std::string::npos)
        << "a committed CREATE INDEX did not survive the crash";
    // The control index_contract_test.cpp calls for: the SELECT proves the
    // tree only while it actually probes it.
    EXPECT_NE(Run("ANALYZE SELECT id, owner FROM t WHERE owner = 10").find("IndexProbe"),
              std::string::npos);
    EXPECT_NE(Run("SELECT id, owner FROM t WHERE owner = 10").find("10"), std::string::npos)
        << "the recovered index lost the backfilled row";
}

// RV3's loudest remainder, closed: the sys.assertions row is what RC07
// rebuilds the *enforcing* registry from at mount, and it used to be
// ChainInsert-unlogged - so an acknowledged CREATE ASSERTION followed by
// a crash silently lost a constraint the operator was told existed.
TEST_F(Rv3CrashTest, ACommittedCreateAssertionEnforcesAfterACrash) {
    MakeStrict();
    ASSERT_EQ(Run("CREATE TABLE trades (id int64, account int64)").substr(0, 7), "CREATED");
    ASSERT_EQ(Run("CREATE ASSERTION cap ON trades GROUP BY (account) CHECK COUNT(*) <= 2")
                  .substr(0, 7),
              "CREATED");
    ASSERT_EQ(Run("INSERT INTO trades VALUES (7)").substr(0, 8), "INSERTED");

    // No SYNC: the declaration's pages die with the crash, and the log
    // alone must bring back both the row and the registry built from it.
    instance_->Crash();
    Status rebooted = instance_->Reboot();
    ASSERT_TRUE(rebooted.ok()) << rebooted.message();

    const std::string shown = Run("SELECT name, enforcing FROM sys.assertions");
    const auto enforcing = testing_view::ReadViewText(shown).Find("name", "cap", "enforcing");
    ASSERT_TRUE(enforcing.has_value())
        << "an acknowledged CREATE ASSERTION vanished across the crash: " << shown;
    EXPECT_EQ(*enforcing, "1") << shown;

    // The constraint must not merely be listed - it must refuse. Two more
    // rows into the surviving group of one crosses the bound of 2.
    ASSERT_EQ(Run("INSERT INTO trades VALUES (7)").substr(0, 8), "INSERTED");
    const std::string refused = Run("INSERT INTO trades VALUES (7)");
    EXPECT_EQ(refused.substr(0, 23), "ERR ASSERTION_VIOLATION")
        << "the recovered assertion is listed but not enforcing: " << refused;
}

// `ACommittedCreatePatternSurvivesACrash` stood here - the pattern twin of
// the assertion case above, proving RV3 logged a declaration's catalog row.
// It went with declared patterns on 2026-08-31; the assertion case is the
// surviving cover for the same mechanism, which is the row log rather than
// the statement.

// The SLOT_RETIRE half of the same remainder: a dropped declaration must
// stay dropped, or a crash resurrects an assertion the operator removed -
// which for an enforcing constraint is a refusal nobody asked for.
TEST_F(Rv3CrashTest, ADroppedDeclarationStaysDroppedAcrossACrash) {
    MakeStrict();
    ASSERT_EQ(Run("CREATE TABLE trades (id int64, account int64)").substr(0, 7), "CREATED");
    ASSERT_EQ(Run("CREATE ASSERTION cap ON trades GROUP BY (account) CHECK COUNT(*) <= 1")
                  .substr(0, 7),
              "CREATED");
    ASSERT_EQ(Run("DROP ASSERTION cap").rfind("ERR", 0), std::string::npos);

    instance_->Crash();
    Status rebooted = instance_->Reboot();
    ASSERT_TRUE(rebooted.ok()) << rebooted.message();

    EXPECT_EQ(Run("SHOW ASSERTIONS").find("cap"), std::string::npos)
        << "a dropped assertion resurrected across the crash";
    // And the dropped assertion must not refuse: two rows into one group
    // crosses its old bound of 1, which only a resurrected cap would mind.
    ASSERT_EQ(Run("INSERT INTO trades VALUES (7)").substr(0, 8), "INSERTED");
    EXPECT_EQ(Run("INSERT INTO trades VALUES (7)").substr(0, 8), "INSERTED");
}

TEST_F(Rv3CrashTest, ACommittedDropStaysDroppedAcrossACrash) {
    MakeStrict();
    ASSERT_EQ(Run("CREATE TABLE gone (id int64, v int64)").substr(0, 7), "CREATED");
    ASSERT_EQ(Run("DROP TABLE gone").rfind("ERR", 0), std::string::npos);

    instance_->Crash();
    ASSERT_TRUE(instance_->Reboot().ok());
    EXPECT_EQ(Run("DESCRIBE gone").rfind("ERR", 0), 0u)
        << "a committed DROP TABLE resurrected across the crash";
    EXPECT_EQ(Run("CREATE TABLE gone (id int64, v int64)").substr(0, 7), "CREATED");
}



// ---- SIM05: the fault schedule -------------------------------------------

std::vector<std::string> ScheduleOf(std::uint64_t seed, std::size_t ops) {
    const FaultSchedule schedule(Rng(seed).Fork("faults"), ops, FaultProfile::kIo, 40);
    std::vector<std::string> out;
    for (const ScheduledFault& fault : schedule.all()) out.push_back(fault.Describe());
    return out;
}

TEST(SimFaults, TheScheduleIsAPureFunctionOfTheSeed) {
    EXPECT_EQ(ScheduleOf(7, 2000), ScheduleOf(7, 2000));
    EXPECT_NE(ScheduleOf(7, 2000), ScheduleOf(8, 2000));
    EXPECT_FALSE(ScheduleOf(7, 2000).empty());
    // kNone injects nothing, which is what makes it the free default.
    EXPECT_TRUE(FaultSchedule(Rng(7), 2000, FaultProfile::kNone, 40).empty());
    // And a run too short to round up to one fault still gets one: a
    // profile that silently injected nothing would be a fault run that
    // proved nothing.
    EXPECT_EQ(FaultSchedule(Rng(7), 10, FaultProfile::kIo, 40).size(), 1u);
    // `grow` draws growth refusals and nothing that stops the instance.
    const FaultSchedule grow(Rng(7), 2000, FaultProfile::kGrow, 40);
    ASSERT_FALSE(grow.empty());
    for (const ScheduledFault& fault : grow.all()) {
        EXPECT_EQ(fault.kind, FaultKind::kPageFailGrow) << fault.Describe();
    }
}

// The contract SIM05 exists to assert: under injected device errors every
// statement either succeeds or answers truthfully, the instance is healthy
// once the schedule runs out (the quiescence probe), and the restart still
// owes everything the engine acknowledged.
TEST(SimFaults, EveryModeSurvivesInjectedDeviceErrorsOnEveryCommittedSeed) {
    for (const std::uint64_t seed : CommittedSeeds()) {
        for (const SimMode mode : {SimMode::kClean, SimMode::kSyncCrash, SimMode::kCrash}) {
            SimConfig config;
            config.seed = seed;
            config.ops = 800;
            config.mode = mode;
            config.iterations = 2;
            config.faults = FaultProfile::kIo;
            config.fault_rate = 40;
            const SimVerdict verdict = RunSimulation(config);
            EXPECT_TRUE(verdict.ok) << verdict.Summary(config);
            EXPECT_GT(verdict.faults_armed, 0u) << verdict.Summary(config);
        }
    }
}

// DB-Q6: a power lost at a page write that tears a logged page is healed
// and reconciled. Every power-loss point of a seeded run outside the mount,
// the sweep's grid in small: a tear of a logged class refused there fails
// the run (DB-R1); one of page 0, a map or an unlogged class may be refused
// (§2.3), or never read at all, so it is counted in neither. Asked here:
// some tear was healed.
TEST(SimFaults, APowerLossThatTearsALoggedPageIsHealed) {
    std::uint64_t tears = 0;
    std::uint64_t refused = 0;
    std::uint64_t healed = 0;
    for (std::uint64_t n = 1; n <= 16; ++n) {
        SimConfig config;
        config.seed = 2;
        config.ops = 300;
        config.mode = SimMode::kClean;
        config.iterations = 1;
        config.nth_fault = ParseNthFault("power-loss-at-page-write:" + std::to_string(n));
        ASSERT_TRUE(config.nth_fault.has_value());
        const SimVerdict verdict = RunSimulation(config);
        ASSERT_TRUE(verdict.ok) << verdict.Summary(config);
        tears += verdict.tears;
        refused += verdict.tears_refused;
        healed += verdict.tears_healed;
    }
    EXPECT_GE(healed, 1u) << "no point of the grid healed a tear";
    EXPECT_LE(healed + refused, tears);
}

// A fault run whose injections never fired proves nothing, so the corpus
// has to be shown to really disturb the engine — and the disturbance has to
// reach the *statement*, not just the device.
TEST(SimFaults, TheCorpusReallyFiresInjectionsAndErrorsStatements) {
    SimConfig config;
    config.seed = 1;
    config.ops = 1500;
    config.mode = SimMode::kClean;
    config.iterations = 3;
    config.faults = FaultProfile::kIo;
    config.fault_rate = 40;
    const SimVerdict verdict = RunSimulation(config);
    ASSERT_TRUE(verdict.ok) << verdict.Summary(config);
    EXPECT_GT(verdict.faults_fired, 0u) << verdict.Summary(config);
    EXPECT_GT(verdict.errored_ops, 0u) << verdict.Summary(config);
}

// H9, and the reason it is spelled out rather than inherited from the
// corpus loop above: the defect needs the injection that lands at op 1418,
// and that loop runs 800 ops. An append-split whose separator promotion met
// an injected `page-fail-grow` used to leave the new leaf linked into the
// sibling chain and routed by nothing - so the *old* leaf kept taking the
// ids that leaf held, the next append spliced its own leaf in front of the
// unrouted one, and the chain descended. The sweep read it as `min_key 78
// does not exceed a predecessor page's max id 183`. Both profiles, because
// both failed identically when it was found.
//
// **Under `grow`, not `io`, since BC-S4**: a failed log write fail-stops the
// log, so under `io` this seed stopped at op 48 and never met a growth
// fault - green and proving nothing. `grow` arms growth refusals alone, on a
// one-page extent, so splits and appends meet them throughout and the run
// keeps serving; the cell asks that they reached statements.
TEST(SimFaults, AnErroredGrowLeavesTheLeafChainAscending) {
    for (const Profile profile : {Profile::kUniform, Profile::kZipfian}) {
        SimConfig config;
        config.seed = 20260826003;
        config.ops = 1500;
        config.mode = SimMode::kClean;
        config.iterations = 2;
        config.profile = profile;
        config.faults = FaultProfile::kGrow;
        config.fault_rate = 40;
        const SimVerdict verdict = RunSimulation(config);
        EXPECT_TRUE(verdict.ok) << verdict.Summary(config);
        EXPECT_GT(verdict.faults_fired, 0u) << verdict.Summary(config);
        EXPECT_GT(verdict.errored_ops, 0u) << verdict.Summary(config);
        EXPECT_EQ(verdict.fail_stops, 0u) << verdict.Summary(config);
    }
}

// The quiescence probe must be able to fail: an engine that survives a
// fault run by refusing everything afterwards would pass every other check
// in the loop. Hand-fed here by dropping a relation behind the oracle's
// back, which is the shape of "the instance stopped answering for something
// the client was promised".
TEST(SimFaults, TheQuiescenceProbeFiresOnAnInstanceThatStoppedAnswering) {
    auto made = SimInstance::Create();
    ASSERT_TRUE(made.ok()) << made.status().message();
    SimInstance& db = *made.value();

    Oracle oracle;
    ASSERT_EQ(db.Execute("CREATE TABLE t (id int64, v int64, name varchar)").substr(0, 7),
              "CREATED");
    oracle.CreateTable("t");
    for (int i = 0; i < 5; ++i) {
        const std::string reply =
            db.Execute("INSERT INTO t VALUES (" + std::to_string(i) + ", 'x')");
        const std::optional<std::uint64_t> id = ParseInsertedId(reply);
        ASSERT_TRUE(id.has_value()) << reply;
        oracle.ApplyInsert("t", *id, OracleRow{i, "x"});
    }

    std::string why;
    ASSERT_TRUE(ScanAgreesWithOracle(db, oracle, why)) << why;

    ASSERT_EQ(db.Execute("DROP TABLE t").rfind("ERR", 0), std::string::npos);
    EXPECT_FALSE(ScanAgreesWithOracle(db, oracle, why))
        << "the probe accepted an instance that cannot answer for a relation the client "
           "was promised";
    EXPECT_NE(why.find("'t'"), std::string::npos) << why;
}

// ---- SIM06: mutations, transactions, and the advisory toggles -------------

TEST(SimWorkload, TheGeneratedStreamCoversEveryV2Shape) {
    Workload workload(Rng(11).Fork("workload"), Profile::kUniform);
    std::map<Op::Kind, int> seen;
    for (int i = 0; i < 4000; ++i) ++seen[workload.Next().kind];

    for (const Op::Kind kind :
         {Op::Kind::kInsert, Op::Kind::kUpdate, Op::Kind::kDelete, Op::Kind::kSelectTupleKey,
          Op::Kind::kSelectRange, Op::Kind::kFilterScan, Op::Kind::kSync, Op::Kind::kBegin,
          Op::Kind::kCommit, Op::Kind::kRollback, Op::Kind::kCreateCabin}) {
        EXPECT_GT(seen[kind], 0) << "the stream never generates " << OpKindName(kind);
    }

    // Both mutation shapes, since the engine's rules differ across the line
    // (sim/workload.hpp): a SET on the column a Cabin and an index are
    // keyed on, and one on the varchar that may spill.
    Workload again(Rng(11).Fork("workload"), Profile::kUniform);
    bool set_v = false, set_name = false, by_tuple_key = false, by_value = false;
    for (int i = 0; i < 4000; ++i) {
        const Op op = again.Next();
        if (op.kind != Op::Kind::kUpdate) continue;
        (op.set_name ? set_name : set_v) = true;
        (op.by_tuple_key ? by_tuple_key : by_value) = true;
    }
    EXPECT_TRUE(set_v);
    EXPECT_TRUE(set_name);
    EXPECT_TRUE(by_tuple_key);
    EXPECT_TRUE(by_value);
}

// CU: with the shapes a range read and a by-key write are sometimes spelled
// as a key list, which is what puts a key set's descents - a read's and a
// write's - under the sim's crashes; without them never, so the pinned
// corpus draws what it always drew.
TEST(SimWorkload, TheShapesSpellARangeReadAndAByKeyWriteAsAKeyList) {
    for (const bool shapes : {false, true}) {
        Workload workload(Rng(11).Fork("workload"), Profile::kUniform, shapes);
        std::map<Op::Kind, int> listed;
        // CU-S3b: a by-key write with a second conjunct, beside a list and
        // beside a single key.
        std::map<Op::Kind, int> list_beside;
        std::map<Op::Kind, int> key_beside;
        for (int i = 0; i < 4000; ++i) {
            const Op op = workload.Next();
            const bool list = op.sql.find(" WHERE id IN (") != std::string::npos;
            if (list) ++listed[op.kind];
            if (op.sql.find(" AND id != 0") == std::string::npos) continue;
            ++(list ? list_beside : key_beside)[op.kind];
        }
        for (const Op::Kind kind :
             {Op::Kind::kSelectRange, Op::Kind::kUpdate, Op::Kind::kDelete}) {
            EXPECT_EQ(listed[kind] > 0, shapes) << OpKindName(kind) << " shapes=" << shapes;
        }
        for (const Op::Kind kind : {Op::Kind::kUpdate, Op::Kind::kDelete}) {
            EXPECT_EQ(list_beside[kind] > 0, shapes) << OpKindName(kind) << " shapes=" << shapes;
            EXPECT_EQ(key_beside[kind] > 0, shapes) << OpKindName(kind) << " shapes=" << shapes;
        }
    }
}

// DC: with the shapes some reads inside a READ WRITE transaction are locking
// reads - by tuple key, by range (a key list included) and by `v` - and
// without them none is, so the pinned corpus draws what it always drew.
TEST(SimWorkload, TheShapesLockSomeReadsInsideAReadWriteTransaction) {
    for (const bool shapes : {false, true}) {
        Workload workload(Rng(11).Fork("workload"), Profile::kUniform, shapes);
        std::map<Op::Kind, int> locking;
        std::map<Op::Kind, int> plain;
        bool in_txn = false;
        bool read_only = false;
        for (int i = 0; i < 6000; ++i) {
            const Op op = workload.Next();
            if (op.kind == Op::Kind::kBegin) {
                in_txn = true;
                read_only = op.sql.find("READ ONLY") != std::string::npos;
            } else if (op.kind == Op::Kind::kCommit || op.kind == Op::Kind::kRollback) {
                in_txn = false;
            }
            if (!op.sql.ends_with(" FOR UPDATE")) {
                ++plain[op.kind];
                continue;
            }
            ++locking[op.kind];
            EXPECT_TRUE(in_txn && !read_only)
                << "a locking read drawn where the engine refuses one: " << op.sql;
        }
        for (const Op::Kind kind :
             {Op::Kind::kSelectTupleKey, Op::Kind::kSelectRange, Op::Kind::kFilterScan}) {
            EXPECT_EQ(locking.contains(kind), shapes) << OpKindName(kind) << " shapes=" << shapes;
            EXPECT_GT(plain[kind], 0) << OpKindName(kind) << " shapes=" << shapes;
        }
        EXPECT_EQ(locking.size(), shapes ? 3u : 0u) << "a locking clause on another op kind";
    }
}

// And they reach the engine: a clean run with the shapes sends locking
// reads, and every one answers the rows the oracle expects of the plain read
// - through the write's row walk, with the claims given back at each decide.
TEST(SimLoop, ACleanRunWithTheShapesReconcilesItsLockingReads) {
    SimConfig config;
    config.seed = 7;
    config.ops = 3000;
    config.mode = SimMode::kClean;
    config.shapes = true;
    const SimVerdict verdict = RunSimulation(config);
    EXPECT_TRUE(verdict.ok) << verdict.Summary(config);
    EXPECT_GT(verdict.locking_reads, 10u) << verdict.Summary(config);
    EXPECT_GT(verdict.read_only_transactions, 0u) << verdict.Summary(config);
}

// DR-S2 (DR-R8): with the shapes the stream writes and reads a relation whose
// primary key is not its Keystone, every statement naming the whole key;
// without them never, so the pinned corpus draws what it always drew.
TEST(SimWorkload, TheShapesWriteARelationByItsPrimaryKey) {
    // The relation is a heap or a btree by the seed: both are drawn.
    std::set<std::string> storages;
    for (std::uint64_t seed = 1; seed <= 16; ++seed) {
        Workload workload(Rng(seed).Fork("workload"), Profile::kUniform, /*shapes=*/true);
        for (int i = 0; i < 40; ++i) {
            const Op op = workload.Next();
            if (op.table != kKeyed || op.kind != Op::Kind::kCreateTable) continue;
            const std::string key = "PRIMARY KEY (g, id";
            const auto at = op.sql.find(key);
            ASSERT_NE(at, std::string::npos) << op.sql;
            storages.insert(op.sql.substr(at + key.size()));
        }
    }
    EXPECT_EQ(storages, (std::set<std::string>{" BITS 20)) BTREE", ")) HEAP"}));

    for (const bool shapes : {false, true}) {
        Workload workload(Rng(11).Fork("workload"), Profile::kUniform, shapes);
        std::map<Op::Kind, int> keyed;
        bool created = false;
        for (int i = 0; i < 4000; ++i) {
            const Op op = workload.Next();
            if (op.table != kKeyed) continue;
            if (op.kind == Op::Kind::kCreateTable) {
                created = true;
                continue;
            }
            ++keyed[op.kind];
            // A write by value walks; every other statement names the key.
            if (op.kind == Op::Kind::kUpdate && !op.by_tuple_key) continue;
            EXPECT_NE(op.sql.find("g"), std::string::npos) << op.sql;
        }
        EXPECT_EQ(created, shapes);
        for (const Op::Kind kind :
             {Op::Kind::kInsertKeyed, Op::Kind::kMoveKey, Op::Kind::kUpdate, Op::Kind::kDelete,
              Op::Kind::kSelectTupleKey, Op::Kind::kSelectRange}) {
            EXPECT_EQ(keyed[kind] > 0, shapes) << OpKindName(kind) << " shapes=" << shapes;
        }
    }
}

// And the engine answers them as the oracle says: keys placed, keys refused
// because a live row holds them, and keys moved, each counted only where
// the oracle owed exactly that answer - in a clean run, and across a crash
// and its recovery, which reconciles the relation by its `id`.
TEST(SimLoop, ARunWithTheShapesReconcilesTheKeyedRelation) {
    // Two seeds and, in the crash mode, six iterations of each: the
    // relation is a heap in some and a btree in others.
    for (const std::uint64_t seed : {std::uint64_t{7}, std::uint64_t{8}}) {
    for (const SimMode mode : {SimMode::kClean, SimMode::kCrash}) {
        SimConfig config;
        config.seed = seed;
        config.ops = 3000;
        config.mode = mode;
        // A crash ends an iteration at a seed-drawn op, so several are run.
        config.iterations = mode == SimMode::kClean ? 1 : 6;
        config.shapes = true;
        const SimVerdict verdict = RunSimulation(config);
        EXPECT_TRUE(verdict.ok) << verdict.Summary(config);
        EXPECT_GT(verdict.keyed_placed, 10u) << verdict.Summary(config);
        EXPECT_GT(verdict.keyed_held, 0u) << verdict.Summary(config);
        EXPECT_GT(verdict.keys_moved, 0u) << verdict.Summary(config);
    }
    }
}

// The count a mutation reports is compared against the oracle's own count
// of the rows the predicate matches — the sharpest single assertion the
// harness makes. This pins that the corpus actually reaches it.
TEST(SimLoop, MutationCountsAndTransactionsAreCheckedOnEveryCommittedSeed) {
    for (const std::uint64_t seed : CommittedSeeds()) {
        SimConfig config;
        config.seed = seed;
        config.ops = 1500;
        config.mode = SimMode::kClean;
        const SimVerdict verdict = RunSimulation(config);
        EXPECT_TRUE(verdict.ok) << verdict.Summary(config);
        EXPECT_GT(verdict.writes_checked, 0u) << verdict.Summary(config);
        EXPECT_GT(verdict.transactions, 0u) << verdict.Summary(config);
    }
}

// Invariant 8's promise, generalized to all three advisory switches and to
// a generated workload: two instances differing only in them answer the
// same op stream identically.
TEST(SimLoop, TheAdvisoryFeaturesChangeNoAnswerOnEveryCommittedSeed) {
    for (const std::uint64_t seed : CommittedSeeds()) {
        SimConfig config;
        config.seed = seed;
        config.ops = 1200;
        const SimVerdict verdict = RunTogglePairing(config);
        EXPECT_TRUE(verdict.ok) << verdict.Summary(config);
        EXPECT_GT(verdict.ops_run, 0u);
    }
}

// IO-AE-001 H5 and H6: a `WARM` between any two statements - of keys there and
// not, relations dropped, inside transactions, its reads completed in a drawn
// order or never - changes no answer, and no turn of its task reads a page in
// place (`WarmTraffic`).
TEST(SimLoop, AWarmBetweenStatementsChangesNoAnswerOnEveryCommittedSeed) {
    std::size_t read = 0, used = 0;
    for (const std::uint64_t seed : CommittedSeeds()) {
        SimConfig config;
        config.seed = seed;
        config.ops = 1200;
        config.warm = true;
        const SimVerdict verdict = RunTogglePairing(config);
        EXPECT_TRUE(verdict.ok) << verdict.Summary(config);
        EXPECT_GT(verdict.warms, 0u) << verdict.Summary(config);
        read += verdict.warm_keys_read;
        used += verdict.warm_pages_used;
    }
    EXPECT_GT(read, 0u) << "no warm brought a page in: the pairing met none";
    EXPECT_GT(used, 0u) << "no statement met a page a warm had brought in";
}

// The same traffic under every ending, reconciled against the oracle: a
// crash meets warms parked, and on the seeds that unlink a leaf its free
// waits for them.
TEST(SimLoop, AWarmUnderACrashAndTheTicksReclaimLosesAndInventsNothing) {
    std::size_t read = 0, freed = 0;
    // Beside the corpus one seed that unlinks leaves, which none of it does.
    std::vector<std::uint64_t> seeds = CommittedSeeds();
    seeds.push_back(59);
    for (const SimMode mode : {SimMode::kClean, SimMode::kSyncCrash, SimMode::kCrash}) {
        for (const std::uint64_t seed : seeds) {
            SimConfig config;
            config.seed = seed;
            config.ops = 1500;
            config.mode = mode;
            config.shapes = true;
            config.warm = true;
            const SimVerdict verdict = RunSimulation(config);
            EXPECT_TRUE(verdict.ok) << verdict.Summary(config);
            read += verdict.warm_keys_read;
            freed += verdict.leaves_freed;
        }
    }
    EXPECT_GT(read, 0u);
    EXPECT_GT(freed, 0u) << "no unlinked leaf was freed beside a warm";
}

// The pairing's comparison has three tiers and its exceptions are where the
// risk is, so they are pinned directly rather than only through runs that
// happen to pass.
TEST(SimLoop, ThePairingComparatorDiscriminates) {
    Op read;
    read.kind = Op::Kind::kSelectTupleKey;
    EXPECT_TRUE(SameOutcome(read, "id,v,name\\n1,2,a", "id,v,name\\n1,2,a"));
    EXPECT_FALSE(SameOutcome(read, "id,v,name\\n1,2,a", "id,v,name\\n1,3,a"))
        << "a differing row passed as the same answer";

    Op insert;
    insert.kind = Op::Kind::kInsert;
    EXPECT_TRUE(SameOutcome(insert, "INSERTED oid=4000 id=7 page=134 slot=0",
                            "INSERTED oid=4000 id=7 page=137 slot=2"))
        << "placement is not an answer";
    EXPECT_FALSE(SameOutcome(insert, "INSERTED oid=4000 id=7 page=134 slot=0",
                             "INSERTED oid=4000 id=8 page=134 slot=0"))
        << "a differing id passed as the same answer";

    // An advisory declaration is compared on acceptance alone: the reply
    // reports advisory state on purpose, so only ERR-ness may differ.
    Op cabin;
    cabin.kind = Op::Kind::kCreateCabin;
    EXPECT_TRUE(SameOutcome(cabin, "CREATED CABIN on=t(v) cabin_id=1",
                            "CREATED CABIN on=t(v) cabin_id=1\\nWARN no observed filter"));
    EXPECT_FALSE(SameOutcome(cabin, "CREATED CABIN on=t(v) cabin_id=1", "ERR nope"));
}

// ---- SIM07: the plan, the case file, the minimizer ------------------------

TEST(SimPlanTest, APlanIsAPureFunctionOfTheSeedAndTheIteration) {
    SimConfig config;
    config.seed = 5;
    config.ops = 500;
    config.mode = SimMode::kCrash;
    config.faults = FaultProfile::kIo;

    const SimPlan a = BuildPlan(config, 0);
    const SimPlan b = BuildPlan(config, 0);
    ASSERT_EQ(a.entries.size(), b.entries.size());
    for (std::size_t i = 0; i < a.entries.size(); ++i) {
        EXPECT_EQ(a.entries[i].op.sql, b.entries[i].op.sql);
        EXPECT_EQ(a.entries[i].faults, b.entries[i].faults);
    }

    // The crash point is inside the plan, not applied to it: a crash-mode
    // plan is at most the op budget, a clean one is exactly it.
    EXPECT_LE(a.entries.size(), config.ops);
    SimConfig clean = config;
    clean.mode = SimMode::kClean;
    EXPECT_EQ(BuildPlan(clean, 0).entries.size(), clean.ops);
}

// A verdict signature is multi-line whenever the failure was a *finding* -
// the integrity sweep prints one line per finding - and the writer used to
// emit only the first line as a comment, so the reader met the second as a
// tag and refused the file the minimizer had just written. That broke the
// shrink workflow scripts/sim.sh advertises, on exactly the runs worth
// shrinking. Found while minimizing H9 (seed 20260826003).
TEST(SimCase, ACaseFileWithAMultiLineSignatureStillReads) {
    SimConfig config;
    config.seed = 3;
    config.ops = 40;
    config.mode = SimMode::kClean;

    const SimPlan plan = BuildPlan(config, 0);
    const std::string path = std::string(KDS_BINARY_DIR) + "/multiline.sim";
    ASSERT_TRUE(WriteCase(path, config, plan,
                          "seed=# iteration=#: integrity: # finding(s)\n"
                          "   page #: relation : min_key # does not exceed a predecessor page")
                    .ok());

    auto loaded = ReadCase(path);
    ASSERT_TRUE(loaded.ok()) << loaded.status().message();
    EXPECT_EQ(loaded.value().plan.entries.size(), plan.entries.size());
}

TEST(SimCase, ACaseFileRoundTripsAndReplays) {
    SimConfig config;
    config.seed = 2;
    config.ops = 300;
    config.mode = SimMode::kCrash;
    config.profile = Profile::kColliding;
    config.faults = FaultProfile::kIo;
    config.checkpoint_every = 31;  // not the default, so the round trip shows

    const SimPlan plan = BuildPlan(config, 0);
    const std::string path = std::string(KDS_BINARY_DIR) + "/roundtrip.sim";
    ASSERT_TRUE(WriteCase(path, config, plan, "a signature").ok());

    auto loaded = ReadCase(path);
    ASSERT_TRUE(loaded.ok()) << loaded.status().message();
    ASSERT_EQ(loaded.value().plan.entries.size(), plan.entries.size());
    for (std::size_t i = 0; i < plan.entries.size(); ++i) {
        const SimPlan::Entry& want = plan.entries[i];
        const SimPlan::Entry& got = loaded.value().plan.entries[i];
        ASSERT_EQ(got.op.sql, want.op.sql) << "op " << i;
        EXPECT_EQ(got.op.kind, want.op.kind);
        EXPECT_EQ(got.op.table, want.op.table);
        EXPECT_EQ(got.op.name, want.op.name);
        EXPECT_EQ(got.op.key, want.op.key);
        EXPECT_EQ(got.op.v, want.op.v);
        EXPECT_EQ(got.op.pred_v, want.op.pred_v);
        EXPECT_EQ(got.op.by_tuple_key, want.op.by_tuple_key);
        EXPECT_EQ(got.op.set_name, want.op.set_name);
        EXPECT_EQ(got.faults, want.faults);
    }
    EXPECT_EQ(loaded.value().config.seed, config.seed);
    EXPECT_EQ(loaded.value().config.checkpoint_every, config.checkpoint_every);
    EXPECT_EQ(loaded.value().plan.toggles.Describe(), plan.toggles.Describe());

    // And the reloaded case runs, which is the property that makes it a
    // case rather than a log.
    const SimVerdict replayed = RunPlan(loaded.value().config, loaded.value().plan);
    EXPECT_TRUE(replayed.ok) << replayed.Summary(loaded.value().config);
    // Not the whole plan: this case's injections fail a log write, the log
    // fail-stops, and the iteration ends its ops there and restarts
    // (`wal/stream.hpp`). Pinned, because the case is deterministic: 31
    // since BI-S4, where a failed data-file sync stops the instance as a
    // failed log write does (BI-Q3 (a)) - the first checkpoint, after op 31,
    // meets this case's injected sync fault and stops it there, where the
    // step used to fail, be retried, and run on to the log's failure at 115.
    EXPECT_EQ(replayed.fail_stops, 1u);
    EXPECT_EQ(replayed.ops_run, 31u);
}

TEST(SimCase, AMalformedCaseFileIsRefusedRatherThanGuessedAt) {
    const std::string path = std::string(KDS_BINARY_DIR) + "/broken.sim";
    {
        std::ofstream out(path);
        out << "config\tseed=1\tmode=clean\tprofile=uniform\tfaults=none\ttoggles=000\n";
        out << "op\tno-such-kind\tt0\t0\t0\t0\t0\t0\t0\t0\t0\t\tSELECT 1\n";
    }
    EXPECT_FALSE(ReadCase(path).ok());
}

TEST(SimMinimizeTest, TheSignatureKeepsTheShapeAndDropsTheRun) {
    SimVerdict a;
    a.ok = false;
    a.detail = "seed=2 iteration=0: op 41 [SELECT * FROM t0] returned a row the oracle "
               "never accepted: '17,3,abc' [faults: armed op 3 page-fail-read]";
    SimVerdict b;
    b.ok = false;
    b.detail = "seed=9 iteration=2: op 8003 [SELECT * FROM t1] returned a row the oracle "
               "never accepted: '4,9,zz' [faults: armed op 900 log-fail-sync]";
    EXPECT_EQ(FailureSignature(a), FailureSignature(b));

    SimVerdict other;
    other.ok = false;
    other.detail = "seed=2 iteration=0: reboot failed: recovery of core 0";
    EXPECT_NE(FailureSignature(a), FailureSignature(other));

    SimVerdict clean;
    EXPECT_EQ(FailureSignature(clean), "");
}

// The minimizer, on a failure the harness can produce on demand: booting
// the crashed devices *without* recovery loses acknowledged rows (RC10's
// injection), and the shrunk case must still fail the same way. What this
// pins is that shrinking preserves the failure rather than wandering to
// another one — the property that makes a minimized case worth reading.
TEST(SimMinimizeTest, AFailureShrinksAndTheShrunkCaseStillFailsTheSameWay) {
    SimConfig config;
    config.seed = 4;
    config.ops = 400;
    config.mode = SimMode::kCrash;
    config.iterations = 1;
    config.skip_recovery = true;

    const MinimizeOutcome outcome = MinimizeFailure(config, /*max_replays=*/200);
    ASSERT_TRUE(outcome.found_failure) << outcome.Summary();
    EXPECT_LT(outcome.ops_after, outcome.ops_before) << outcome.Summary();
    EXPECT_GT(outcome.replays, 0u);

    const SimVerdict replayed = RunPlan(config, outcome.plan, outcome.iteration);
    ASSERT_FALSE(replayed.ok) << "the shrunk case no longer fails: " << outcome.Summary();
    EXPECT_EQ(FailureSignature(replayed), outcome.signature) << replayed.detail;

    // And through the file, which is the artifact anyone else gets. The
    // run-level gates (`skip_recovery` here) have to travel with it: a case
    // file that says it fails and replays green is worse than no file.
    const std::string path = std::string(KDS_BINARY_DIR) + "/minimized.sim";
    ASSERT_TRUE(WriteCase(path, config, outcome.plan, outcome.signature).ok());
    auto loaded = ReadCase(path);
    ASSERT_TRUE(loaded.ok()) << loaded.status().message();
    const SimVerdict from_file = RunPlan(loaded.value().config, loaded.value().plan);
    EXPECT_FALSE(from_file.ok) << "the case file replays green: " << path;
    EXPECT_EQ(FailureSignature(from_file), outcome.signature) << from_file.detail;
}

// Every enum that crosses a command line or a case file goes both ways in
// one place. The direction that was open-coded twice is the one that
// drifts, so it is the one pinned.
// A queue delete's range end (BTREE-AB-001, the seeds that unlink) travels
// with the case, so a replay deletes the range and not its first key.
TEST(SimCase, AQueueDeletesRangeEndRoundTrips) {
    SimConfig config;
    config.seed = 20261205003;  // 3 mod 8
    config.ops = 3000;
    const SimPlan plan = BuildPlan(config, 0);
    std::size_t ranges = 0;
    for (const SimPlan::Entry& entry : plan.entries) ranges += entry.op.key_hi != 0 ? 1 : 0;
    ASSERT_GT(ranges, 0u) << "the seed drew no queue delete";
    const std::string path = std::string(KDS_BINARY_DIR) + "/queue_roundtrip.sim";
    ASSERT_TRUE(WriteCase(path, config, plan, "a signature").ok());
    auto loaded = ReadCase(path);
    ASSERT_TRUE(loaded.ok()) << loaded.status().message();
    ASSERT_EQ(loaded.value().plan.entries.size(), plan.entries.size());
    for (std::size_t i = 0; i < plan.entries.size(); ++i) {
        EXPECT_EQ(loaded.value().plan.entries[i].op.key_hi, plan.entries[i].op.key_hi) << "op " << i;
    }
}

TEST(SimCase, EveryNamedEnumRoundTrips) {
    for (const SimMode mode : {SimMode::kClean, SimMode::kSyncCrash, SimMode::kCrash}) {
        EXPECT_EQ(ParseSimMode(SimModeName(mode)), mode);
    }
    for (const Profile profile : {Profile::kUniform, Profile::kZipfian, Profile::kColliding}) {
        EXPECT_EQ(ParseProfile(ProfileName(profile)), profile);
    }
    for (const FaultProfile faults :
         {FaultProfile::kNone, FaultProfile::kIo, FaultProfile::kGrow}) {
        EXPECT_EQ(ParseFaultProfile(FaultProfileName(faults)), faults);
    }
    for (const FaultKind kind :
         {FaultKind::kPageFailRead, FaultKind::kPageFailWrite, FaultKind::kPageFailSync,
          FaultKind::kPageFailGrow, FaultKind::kLogFailWrite, FaultKind::kLogFailSync}) {
        EXPECT_EQ(ParseFaultKind(FaultKindName(kind)), kind);
    }
    EXPECT_FALSE(ParseSimMode("no-such-mode").has_value());
    EXPECT_FALSE(ParseProfile("").has_value());
    EXPECT_FALSE(ParseFaultProfile("torn").has_value());
}

// The count assertion is the sharpest one the harness makes, and an
// unknown must cost it as little as it truthfully has to: a predicate on
// the tuple key names one row, so it stays checkable while *that* row is known.
TEST(SimOracleTest, AnUnknownRowCostsOnlyTheCountsItCouldChange) {
    Oracle oracle;
    oracle.CreateTable("t");
    oracle.ApplyInsert("t", 1, OracleRow{10, "a"});
    oracle.ApplyInsert("t", 2, OracleRow{10, "b"});

    const Oracle::Predicate by_tuple_key_known{true, 1, 0};
    const Oracle::Predicate by_tuple_key_unknown{true, 2, 0};
    const Oracle::Predicate by_value{false, 0, 10};
    EXPECT_TRUE(oracle.CountCheckable("t", by_tuple_key_known));
    EXPECT_TRUE(oracle.CountCheckable("t", by_value));

    // An errored UPDATE on id 2: its own count is gone, id 1's is not, and
    // a value predicate that might match id 2 is.
    oracle.NoteUnchecked("t", 2);
    EXPECT_TRUE(oracle.CountCheckable("t", by_tuple_key_known));
    EXPECT_FALSE(oracle.CountCheckable("t", by_tuple_key_unknown));
    EXPECT_FALSE(oracle.CountCheckable("t", by_value));

    // An errored INSERT: the relation may hold rows it never named, so a
    // value predicate is gone — but a tuple key the engine *did* name is still
    // the oracle's to assert on.
    Oracle second;
    second.CreateTable("t");
    second.ApplyInsert("t", 1, OracleRow{10, "a"});
    second.NoteIndeterminate("t");
    EXPECT_TRUE(second.CountCheckable("t", Oracle::Predicate{true, 1, 0}));
    EXPECT_FALSE(second.CountCheckable("t", Oracle::Predicate{true, 99, 0}));
    EXPECT_FALSE(second.CountCheckable("t", by_value));
}



// ---- What this harness found: the Cabin's rolled-back set ----------------
//
// **[GATED: cabin rollback]**, `docs/inflight/known-gaps.md`. Found by SIM06's first
// fault-free sweep (seed 2, profile colliding, mode clean) and shrunk to
// these six statements by SIM07's minimizer, 1200 ops -> 9 in 933 replays.
//
// `cabin_store.hpp` states the authority rule: "Observed => complete,
// superset form, per snapshot ... Missing a qualifying tuple key violates
// authority." The header then argues the build-by-observation hazard is
// structurally dead because statements run to completion on the owning
// core - which answers a *concurrent* writer and not this:
//
//   the recording walk runs under **the recording transaction's snapshot**,
//   so a row that transaction has delete-marked is invisible to it and
//   never enters the set; the set is memory-resident, cross-transaction and
//   authoritative; and a ROLLBACK restores the row but not the entry.
//
// From then on every probe of that value answers from a set that is missing
// a live row - a wrong answer, not a slower one. The same shape reaches
// across sessions: any in-flight transaction's uncommitted delete can be
// baked into another session's banked set.
//
// **Fixed** by declining to record from a view that can still be
// contradicted (`docs/spec/cabin.md` §6a): a recording walk banks nothing
// while any transaction is in flight, its own included. Written gated, it
// ran SKIPPED for as long as the gap stood and is an ordinary regression
// test now.
TEST(SimFindings, ACabinSetBankedInsideARolledBackTransactionServesEveryLiveRow) {
    SimInstance::Options options;
    options.cabins = true;
    auto made = SimInstance::Create(options);
    ASSERT_TRUE(made.ok());
    SimInstance& db = *made.value();

    ASSERT_EQ(db.Execute("CREATE TABLE t (id int64, v int64, name varchar)").substr(0, 7),
              "CREATED");
    ASSERT_EQ(db.Execute("CREATE CABIN ON t(v)").substr(0, 7), "CREATED");
    ASSERT_EQ(db.Execute("INSERT INTO t VALUES (0, 'a')").substr(0, 8), "INSERTED");

    ASSERT_EQ(db.Execute("BEGIN").rfind("BEGIN ", 0), 0u);
    ASSERT_EQ(db.Execute("DELETE FROM t WHERE v = 0"), "DELETED 1");
    // The probe that banks the value's entry set — from inside the
    // transaction, where the deleted row is invisible.
    ASSERT_EQ(SplitEscapedLines(db.Execute("SELECT * FROM t WHERE v = 0")).size(), 1u);
    ASSERT_EQ(db.Execute("ROLLBACK").rfind("ROLLBACK ", 0), 0u);

    ASSERT_EQ(db.Execute("INSERT INTO t VALUES (0, 'b')").substr(0, 8), "INSERTED");
    const std::string after = db.Execute("SELECT * FROM t WHERE v = 0");
    EXPECT_EQ(SplitEscapedLines(after).size(), 3u)
        << "the rolled-back row is missing from an authoritative set: " << after;
}

// The control, and it passes today: the same shape with the DELETE
// committed banks a set that is right, so what the case above isolates is
// the *rollback*, not deletion or recording.
TEST(SimFindings, ACabinSetBankedAfterACommittedDeleteIsCorrect) {
    SimInstance::Options options;
    options.cabins = true;
    auto made = SimInstance::Create(options);
    ASSERT_TRUE(made.ok());
    SimInstance& db = *made.value();

    ASSERT_EQ(db.Execute("CREATE TABLE t (id int64, v int64, name varchar)").substr(0, 7),
              "CREATED");
    ASSERT_EQ(db.Execute("CREATE CABIN ON t(v)").substr(0, 7), "CREATED");
    ASSERT_EQ(db.Execute("INSERT INTO t VALUES (0, 'a')").substr(0, 8), "INSERTED");
    ASSERT_EQ(db.Execute("DELETE FROM t WHERE v = 0"), "DELETED 1");
    db.Execute("SELECT * FROM t WHERE v = 0");
    ASSERT_EQ(db.Execute("INSERT INTO t VALUES (0, 'b')").substr(0, 8), "INSERTED");
    const std::string after = db.Execute("SELECT * FROM t WHERE v = 0");
    EXPECT_EQ(SplitEscapedLines(after).size(), 2u) << after;  // header + the live row
}


// The **other half of the same bug**, and the reason declining to record
// is the fix rather than un-observing on rollback: a set banked while
// another session's transaction is in flight misses the rows that
// transaction is about to *commit*. Nothing rolls back, so there is no
// event an unobserve-on-rollback rule could hang from — the set is simply
// wrong from the moment the other transaction commits.
//
// Two sessions over one dispatcher, which is what `Dispatch(sql, &session)`
// is for and what SIM08's driver will want wholesale.
TEST(SimFindings, ACabinSetIsNotBankedWhileAnotherTransactionIsInFlight) {
    SimInstance::Options options;
    options.cabins = true;
    auto made = SimInstance::Create(options);
    ASSERT_TRUE(made.ok());
    SimInstance& db = *made.value();
    server::Session other;
    const auto on_other = [&](const std::string& sql) {
        return db.dispatcher().Dispatch(sql, &other).response;
    };

    ASSERT_EQ(db.Execute("CREATE TABLE t (id int64, v int64, name varchar)").substr(0, 7),
              "CREATED");
    ASSERT_EQ(db.Execute("CREATE CABIN ON t(v)").substr(0, 7), "CREATED");
    ASSERT_EQ(db.Execute("INSERT INTO t VALUES (0, 'a')").substr(0, 8), "INSERTED");

    // The other session writes a second row for the value and holds it.
    ASSERT_EQ(on_other("BEGIN").rfind("BEGIN ", 0), 0u);
    ASSERT_EQ(on_other("INSERT INTO t VALUES (0, 'b')").substr(0, 8), "INSERTED");

    // This session probes and banks the set — from a view the uncommitted
    // row is not in.
    ASSERT_EQ(SplitEscapedLines(db.Execute("SELECT * FROM t WHERE v = 0")).size(), 2u);

    ASSERT_EQ(on_other("COMMIT").rfind("COMMIT ", 0), 0u);

    const std::string after = db.Execute("SELECT * FROM t WHERE v = 0");
    EXPECT_EQ(SplitEscapedLines(after).size(), 3u) << after;  // header + both rows

    // And for the stated reason: the guard fired rather than the answer
    // happening to be right for some other cause.
    const std::string meta = db.Execute("SHOW META");
    const auto unbankable = testing_view::MetaField(meta, "cabins_unbankable_views");
    ASSERT_TRUE(unbankable.has_value()) << meta;
    EXPECT_NE(*unbankable, "0") << meta;
}


}  // namespace
}  // namespace kds::sim
