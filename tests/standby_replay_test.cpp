// A standby's replay under crashes (HA-AA-001-S1, `server/standby_replay.hpp`):
// `sim/standby.hpp`'s check, its promotion included (S3), over a primary whose log holds what the restart
// point has to be held back for - a transaction open across checkpoints and
// segments, an assertion's snapshot runs, rollbacks, spilled values, indexes
// and splits.

#include <gtest/gtest.h>

#include <algorithm>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "kds/server/standby_replay.hpp"
#include "kds/storage/cabin_bound_page.hpp"
#include "kds/storage/free_map.hpp"
#include "kds/wal/log_scanner.hpp"
#include "sim/instance.hpp"
#include "sim/standby.hpp"

namespace kds::sim {
namespace {

using Archive = std::map<std::uint64_t, std::vector<std::byte>>;

const std::vector<std::string> kQueries = {
    "SELECT id, account, v, note FROM trades ORDER BY id",
    "SELECT id, v FROM trades WHERE v = 3 ORDER BY id",
    "SELECT id, w FROM plain ORDER BY id",
    "SELECT name, enforcing FROM sys.assertions",
    "INSERT INTO trades (account, v, note) VALUES (1, 1, 'past the bound')",
    "INSERT INTO trades (account, v, note) VALUES (5000, 1, 'a new group')",
    "INSERT INTO plain (w) VALUES (12)",
    "SELECT COUNT(*) FROM trades",
    "SELECT COUNT(*) FROM plain",
};

class StandbyReplayTest : public ::testing::Test {
protected:
    void SetUp() override { MakePrimary(/*asserted=*/true); }
    void MakePrimary(bool asserted) {
        rows_ = 0;
        options_.buffer_pool_frames = 512;
        auto made = SimInstance::Create(options_);
        ASSERT_TRUE(made.ok()) << made.status().message();
        primary_ = std::move(made.value());
        Ok("CREATE TABLE trades (id int64, account int64, v int64, note varchar(16)) BTREE");
        Ok("CREATE INDEX by_v ON trades (v)");
        Ok("CREATE TABLE plain (id int64, w int64)");
        if (asserted) {
            Ok("CREATE ASSERTION cap ON trades GROUP BY (account) CHECK COUNT(*) <= 40");
        }
        for (int i = 0; i < 40; ++i) Insert(1);
        Ok("SYNC");
        ASSERT_TRUE(primary_->RunLiveCheckpoint().ok());
        ASSERT_TRUE(primary_->BackupStart());
        for (int i = 0; i < 60; ++i) {
            Insert(2 + i % 7);
            ASSERT_TRUE(primary_->BackupCopy(4).ok());
        }
        auto image = primary_->BackupStop();
        ASSERT_TRUE(image.ok()) << image.status().message();
        image_ = std::move(image.value());
        primary_->StartArchive(image_.stop - 1);
    }

    void Ok(const std::string& sql) {
        const std::string reply = primary_->Execute(sql);
        ASSERT_NE(reply.substr(0, 3), "ERR") << sql << " -> " << reply;
    }
    void Insert(int account) {
        ++rows_;
        Ok("INSERT INTO trades (account, v, note) VALUES (" + std::to_string(account) + ", " +
           std::to_string(rows_ % 11) + ", '" + std::string(20 + rows_ % 900, 'a' + rows_ % 26) +
           "')");
    }
    // One stretch of work: committed, rolled back, updated and deleted rows.
    void Work(int n) {
        for (int i = 0; i < n; ++i) {
            Insert(100 + rows_ / 30);
            Ok("INSERT INTO plain (w) VALUES (" + std::to_string(rows_) + ")");
            if (i % 5 == 0) {
                Ok("UPDATE trades SET v = v + 1, note = 'short' WHERE id = " +
                   std::to_string(1 + rows_ / 2));
            }
            if (i % 9 == 0) Ok("DELETE FROM trades WHERE id = " + std::to_string(rows_ / 3 + 40));
            if (i % 13 == 0) {
                Ok("BEGIN");
                Insert(100 + rows_ / 30);
                Ok("UPDATE plain SET w = 0 WHERE id = " + std::to_string(1 + i));
                Ok("ROLLBACK");
            }
        }
    }
    void Checkpoint() {
        const Status s = primary_->RunLiveCheckpoint();
        ASSERT_TRUE(s.ok()) << s.message();
    }
    // Segments until the archive holds `more` past what it holds now. No
    // `SYNC`: it writes the pool back, and each page's next change then logs a
    // new image, which would stand in for what these cells ask for.
    void FillSegments(std::size_t more) {
        primary_->ArchiveSealed();
        const std::size_t want = primary_->archive().size() + more;
        for (int guard = 0; guard < 400 && primary_->archive().size() < want; ++guard) {
            Work(10);
            primary_->ArchiveSealed();
        }
        ASSERT_GE(primary_->archive().size(), want);
    }

    SimInstanceOptions options_;
    std::unique_ptr<SimInstance> primary_;
    SimBackupImage image_;
    int rows_ = 0;
};

TEST_F(StandbyReplayTest, CrashedAnywhereItResumesToTheMountsPages) {
    // Several pages of rows, updated by a transaction the log never decides:
    // what a promotion's mount has to undo, and can tear.
    constexpr int kOpenRows = 300;
    Ok("CREATE TABLE held (id int64, w int64, note varchar(64)) BTREE");
    for (int i = 0; i < kOpenRows; ++i) Ok("INSERT INTO held (w, note) VALUES (1, 'held')");
    FillSegments(1);
    Checkpoint();
    FillSegments(1);
    Checkpoint();
    FillSegments(1);
    Checkpoint();
    server::Session open;
    const auto on_open = [&](const std::string& sql) {
        const std::string reply = primary_->dispatcher().Dispatch(sql, &open).response;
        ASSERT_NE(reply.substr(0, 3), "ERR") << sql << " -> " << reply;
    };
    on_open("BEGIN");
    on_open("UPDATE held SET w = 2");
    FillSegments(1);
    std::vector<std::string> queries = kQueries;
    queries.push_back("SELECT w, COUNT(*) FROM held GROUP BY w");
    auto checked = CheckStandby(options_, image_, primary_->archive(), queries, /*seed=*/1,
                                /*crashes=*/0);  // every operation
    ASSERT_TRUE(checked.ok()) << checked.status().message();
    EXPECT_GE(checked.value().segments, 3u);
    EXPECT_GE(checked.value().restart_points, 4u);
    EXPECT_EQ(checked.value().crashes, checked.value().operations);
    EXPECT_GT(checked.value().tears, 0u);
    EXPECT_EQ(checked.value().promotions_crashed, checked.value().promotion_operations);
    EXPECT_GT(checked.value().promotion_tears, checked.value().promotion_tears_refused);
    RecordProperty("promotion_operations",
                   static_cast<int>(checked.value().promotion_operations));
    on_open("ROLLBACK");
}

// A vector of the most dimensions is three chunks, each a record of its own
// (TYPE-AC-001): inserted, replaced and rolled back on the primary.
TEST_F(StandbyReplayTest, AVectorOfThreeChunksReachesTheStandbyWhole) {
    const auto vector_of = [](int from) {
        std::string out = "'[";
        for (int i = 0; i < 4096; ++i) out += (i == 0 ? "" : ",") + std::to_string(from + i) + ".5";
        return out + "]'";
    };
    Ok("CREATE TABLE vec (id int64, v vector(4096)) BTREE");
    for (int i = 1; i <= 6; ++i) Ok("INSERT INTO vec VALUES (" + std::to_string(i) + ", " + vector_of(i) + ")");
    FillSegments(1);
    Checkpoint();
    Ok("UPDATE vec SET v = " + vector_of(7000) + " WHERE id = 2");
    Ok("BEGIN");
    Ok("UPDATE vec SET v = " + vector_of(9000) + " WHERE id = 3");
    Ok("ROLLBACK");
    FillSegments(1);
    std::vector<std::string> queries = kQueries;
    queries.push_back("SELECT id, v FROM vec ORDER BY id");
    queries.push_back("SELECT id, l2_distance(v, " + vector_of(0) + ") AS d FROM vec ORDER BY d");
    auto checked = CheckStandby(options_, image_, primary_->archive(), queries, /*seed=*/4,
                                /*crashes=*/4);
    ASSERT_TRUE(checked.ok()) << checked.status().message();
}

// ---- The restart point's terms, each alone ------------------------------------
//
// At one core every run lists every transaction and snapshots every
// assertion, so its begin record covers for the other terms. A peer's run
// does neither (`SimInstance::RunPeerCheckpoint`): under it each term below is
// all that holds the point back.

// An idle transaction that no run of the last segments names.
TEST_F(StandbyReplayTest, ATransactionNoLaterRecordNamesIsUndone) {
    MakePrimary(/*asserted=*/false);
    Work(5);
    server::Session idle;
    const auto on_idle = [&](const std::string& sql) {
        const std::string reply = primary_->dispatcher().Dispatch(sql, &idle).response;
        ASSERT_NE(reply.substr(0, 3), "ERR") << sql << " -> " << reply;
    };
    on_idle("BEGIN");
    on_idle("INSERT INTO plain (id, w) VALUES (900000, 0 - 7)");
    for (int i = 0; i < 4; ++i) {
        FillSegments(1);
        ASSERT_TRUE(primary_->RunPeerCheckpoint().ok());
    }
    FillSegments(1);
    auto checked = CheckStandby(options_, image_, primary_->archive(), kQueries, /*seed=*/2,
                                /*crashes=*/4);
    ASSERT_TRUE(checked.ok()) << checked.status().message();
    on_idle("ROLLBACK");
}

// An assertion whose last snapshot run lies segments back.
TEST_F(StandbyReplayTest, AnAssertionSnapshottedLongAgoStillEnforces) {
    Checkpoint();
    for (int i = 0; i < 4; ++i) {
        FillSegments(1);
        ASSERT_TRUE(primary_->RunPeerCheckpoint().ok());
    }
    FillSegments(1);
    auto checked = CheckStandby(options_, image_, primary_->archive(), kQueries, /*seed=*/3,
                                /*crashes=*/4);
    ASSERT_TRUE(checked.ok()) << checked.status().message();
}

// An assertion nothing writes after its last snapshot run: no image after the
// point brings its entry pages, so what holds them is their own records,
// applied as they came.
TEST_F(StandbyReplayTest, AnAssertionsEntriesReachItsPagesWithTheReplay) {
    for (std::size_t i = 0; i < storage::cabin::kMaxEntriesPerPage; ++i) {
        Ok("INSERT INTO trades (account, v, note) VALUES (" + std::to_string(20000 + i / 30) +
           ", 1, 'x')");
    }
    Checkpoint();
    for (int segment = 0; segment < 3; ++segment) {
        primary_->ArchiveSealed();
        const std::size_t want = primary_->archive().size() + 1;
        while (primary_->archive().size() < want) {
            for (int i = 0; i < 100; ++i) Ok("INSERT INTO plain (w) VALUES (1)");
            primary_->ArchiveSealed();
        }
        ASSERT_TRUE(primary_->RunPeerCheckpoint().ok());
    }
    auto checked = CheckStandby(options_, image_, primary_->archive(), kQueries, /*seed=*/5,
                                /*crashes=*/4);
    ASSERT_TRUE(checked.ok()) << checked.status().message();
}

// A page the primary logged whole before the point and changed after it: only
// the heal term keeps the image a tear needs. No assertion and no open
// transaction holds the point back beside it, and the power goes at the writes
// after the last point, one a run.
TEST_F(StandbyReplayTest, APageTornAfterARestartPointHeals) {
    MakePrimary(/*asserted=*/false);
    FillSegments(1);
    Checkpoint();
    const auto touch = [&] {
        for (int id = 1; id <= 100; ++id) {
            Ok("UPDATE trades SET v = v + 1 WHERE id = " + std::to_string(id));
        }
    };
    touch();  // the images
    Checkpoint();
    touch();
    FillSegments(1);
    const Archive before = primary_->archive();
    for (int round = 0; round < 5; ++round) touch();
    FillSegments(1);

    auto clean = SimStandby::LayOut(options_, image_);
    ASSERT_TRUE(clean.ok());
    ASSERT_TRUE(clean.value()->Run(before).ok());
    clean.value()->device().ResetStats();
    ASSERT_TRUE(clean.value()->Follow(primary_->archive()).ok());
    const std::uint64_t writes = clean.value()->device().stats().writes;
    ASSERT_GT(writes, 0u);

    std::size_t healed = 0;
    for (std::uint64_t at = 0; at < writes; ++at) {
        auto standby = SimStandby::LayOut(options_, image_);
        ASSERT_TRUE(standby.ok());
        ASSERT_TRUE(standby.value()->Run(before).ok());
        standby.value()->device().LosePowerAtWrite(at, [] {});
        ASSERT_FALSE(standby.value()->Follow(primary_->archive()).ok());
        standby.value()->Drop();
        const auto cut = standby.value()->device().CrashPersisting(at, /*tear=*/true);
        standby.value()->device().ClearInjections();
        if (!cut.torn || *cut.torn == 0 || storage::IsMapPageId(*cut.torn)) continue;
        const Status s = standby.value()->Run(primary_->archive());
        ASSERT_TRUE(s.ok()) << "page " << *cut.torn << " torn at write " << at << ": "
                            << s.message();
        ++healed;
    }
    RecordProperty("healed", static_cast<int>(healed));
    EXPECT_GT(healed, 0u);
}

// The id ceiling, in the point's own image: a promotion's scan meets only the
// ids above the point.
TEST_F(StandbyReplayTest, TheIdCeilingIsPastEveryIdApplied) {
    const std::uint64_t at_backup = primary_->superblock().next_trx_id();
    while (primary_->superblock().next_trx_id() == at_backup) Work(10);
    FillSegments(1);
    Checkpoint();
    FillSegments(1);
    auto standby = SimStandby::LayOut(options_, image_);
    ASSERT_TRUE(standby.ok()) << standby.status().message();
    ASSERT_TRUE(standby.value()->Run(primary_->archive()).ok());
    std::uint64_t highest = 0;
    for (const auto& [segment, bytes] : primary_->archive()) {
        auto log = LogDeviceOf(options_.wal_segment_bytes, segment, {bytes});
        ASSERT_TRUE(log.ok());
        ASSERT_TRUE(wal::ScanLog(*log.value(), 0,
                                 segment * options_.wal_segment_bytes + wal::kSegmentHeaderSize,
                                 [&](const wal::DecodedRecord& r) {
                                     highest = std::max(highest, r.header.txn_id);
                                     return Status::OK();
                                 })
                        .ok());
    }
    EXPECT_GE(highest, at_backup);
    EXPECT_GT(standby.value()->replay().superblock().next_trx_id(), highest);
}

// The restart point does move: a standby that never let go of the backup's
// start would pass every check above.
TEST_F(StandbyReplayTest, TheRestartPointLeavesTheBackupBehind) {
    for (int i = 0; i < 4; ++i) {
        FillSegments(1);
        Checkpoint();
    }
    FillSegments(1);
    auto standby = SimStandby::LayOut(options_, image_);
    ASSERT_TRUE(standby.ok()) << standby.status().message();
    ASSERT_TRUE(standby.value()->Start().ok());
    ASSERT_TRUE(standby.value()->Follow(primary_->archive()).ok());
    const auto anchor = standby.value()->replay().superblock().wal_anchor(0);
    EXPECT_GE(anchor.segment_no, image_.first_segment + 3);
    EXPECT_EQ(anchor.redo_start_lsn / options_.wal_segment_bytes, anchor.segment_no);
    EXPECT_EQ(anchor.durable_lsn, standby.value()->replay().progress().applied_lsn);
    EXPECT_LT(standby.value()->local().size(), primary_->archive().size());

    // A restart from it applies less than the whole log again.
    const std::uint64_t whole = standby.value()->replay().progress().records;
    standby.value()->Drop();
    ASSERT_TRUE(standby.value()->Run(primary_->archive()).ok());
    EXPECT_LT(standby.value()->replay().progress().records, whole / 2);
}

// R1: a missing segment is waited for, a damaged one applies nothing.
TEST_F(StandbyReplayTest, AGapWaitsAndADamagedSegmentAppliesNothing) {
    FillSegments(3);
    Archive archive = primary_->archive();
    const std::uint64_t last = archive.rbegin()->first;

    Archive gap = archive;
    gap.erase(last - 1);
    auto standby = SimStandby::LayOut(options_, image_);
    ASSERT_TRUE(standby.ok());
    ASSERT_TRUE(standby.value()->Run(gap).ok());
    EXPECT_EQ(standby.value()->replay().next_segment(), last - 1);
    const wal::Lsn applied = standby.value()->replay().progress().applied_lsn;

    // One byte, late in the segment: every record before it still decodes.
    Archive damaged = archive;
    std::vector<std::byte>& bytes = damaged[last - 1];
    bytes[bytes.size() / 2] ^= std::byte{1};
    Status refused = standby.value()->Follow(damaged);
    EXPECT_EQ(refused.code(), StatusCode::kCorruption) << refused.message();
    EXPECT_NE(refused.message().find("segment " + std::to_string(last - 1)), std::string::npos)
        << refused.message();
    EXPECT_EQ(standby.value()->replay().progress().applied_lsn, applied);

    // The whole one, when it comes, goes on from there.
    ASSERT_TRUE(standby.value()->Follow(archive).ok());
    EXPECT_EQ(standby.value()->replay().next_segment(), last + 1);
}

// The stream's own unsealed tail is no archived segment, however it got there.
TEST_F(StandbyReplayTest, AnUnsealedSegmentIsRefused) {
    FillSegments(1);
    Ok("INSERT INTO plain (w) VALUES (1)");
    Ok("SYNC");
    Archive archive = primary_->archive();
    const std::uint64_t open = archive.rbegin()->first + 1;
    std::vector<std::byte> bytes(options_.wal_segment_bytes);
    ASSERT_TRUE(primary_->log_device().ReadAt(open, 0, bytes).ok());
    archive[open] = bytes;
    auto standby = SimStandby::LayOut(options_, image_);
    ASSERT_TRUE(standby.ok());
    const Status refused = standby.value()->Run(archive);
    EXPECT_EQ(refused.code(), StatusCode::kCorruption) << refused.message();
    EXPECT_NE(refused.message().find("never sealed"), std::string::npos) << refused.message();
}

// A log short of the backup's stop never becomes a standby.
TEST_F(StandbyReplayTest, ALocalLogShortOfTheStopIsRefused) {
    auto standby = SimStandby::LayOut(options_, image_);
    ASSERT_TRUE(standby.ok());
    std::vector<std::byte>& last = standby.value()->local().rbegin()->second;
    std::fill(last.begin() + static_cast<std::ptrdiff_t>((image_.stop - 1) %
                                                         options_.wal_segment_bytes / 8 * 8 - 256),
              last.end(), std::byte{0});
    const Status refused = standby.value()->Start();
    EXPECT_EQ(refused.code(), StatusCode::kCorruption) << refused.message();
}

}  // namespace
}  // namespace kds::sim
