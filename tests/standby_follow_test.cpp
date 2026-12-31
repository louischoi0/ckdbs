// The standby over files (HA-AA-001-S1, `server/standby.hpp`): the layout and
// its marker, the archive followed segment by segment, and every refusal that
// keeps a foreign, damaged or half-laid volume from being followed or served.

#include <gtest/gtest.h>

#include <unistd.h>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include "kds/server/backup_manifest.hpp"
#include "kds/server/expeditor.hpp"
#include "kds/server/standby.hpp"
#include "kds/server/wal_archive.hpp"
#include "kds/wal/record.hpp"

namespace kds::server {
namespace {

namespace fs = std::filesystem;

class StandbyFollowTest : public ::testing::Test {
protected:
    void SetUp() override {
        root_ = fs::temp_directory_path() / ("kds_sby_" + std::to_string(::getpid()));
        fs::remove_all(root_);
        for (const char* d : {"primary", "archive", "backups", "standby"}) {
            fs::create_directories(root_ / d);
        }
        config_.data_file = (root_ / "standby/kds.db").string();
        config_.wal_dir = (root_ / "standby/wal").string();
        config_.archive_dir = (root_ / "archive").string();
        config_.buffer_pool_frames = 1024;
    }
    void TearDown() override {
        primary_.reset();
        fs::remove_all(root_);
    }

    static StatusOr<std::unique_ptr<Expeditor>> Mount(const fs::path& dir,
                                                      const fs::path& archive = {}) {
        Expeditor::Config config;
        config.buffer_pool_frames = 1024;
        config.data_file = (dir / "kds.db").string();
        config.wal_dir = (dir / "wal").string();
        config.log_file = {};
        config.debug_text_port = 0;
        config.checkpoint_interval_ns = 0;
        config.archive.archive_dir = archive.string();
        return Expeditor::Open(config, /*now_unix_seconds=*/1000);
    }
    std::string Reply(const std::string& sql) {
        return primary_->dispatcher().Dispatch(sql).response;
    }
    void Ok(const std::string& sql) {
        const std::string reply = Reply(sql);
        ASSERT_NE(reply.substr(0, 3), "ERR") << sql << " -> " << reply;
    }
    void Insert(int first, int last) {
        for (int id = first; id <= last; ++id) {
            Ok("INSERT INTO t VALUES (" + std::to_string(id) + ", " + std::to_string(id * 2) + ")");
        }
    }
    // A backup named `name`; its stop seals the segment, which the archiver
    // then takes.
    void Backup(const std::string& name) {
        const std::string to = " TO '" + (root_ / "backups" / name).string() + "'";
        Ok("BACKUP START '" + name + "'");
        Ok("BACKUP COPY" + to);
        for (int i = 0; i < 3000 && Reply("BACKUP STATUS").find(" copying=0") == std::string::npos;
             ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        Ok("BACKUP STOP" + to);
        primary_->backup().WaitIdle();
    }
    // A primary with a base backup and two sealed segments past it. The rows
    // of the second lie in the archive alone.
    void MakePrimary() {
        auto opened = Mount(root_ / "primary", root_ / "archive");
        ASSERT_TRUE(opened.ok()) << opened.status().message();
        primary_ = std::move(opened.value());
        Ok("CREATE TABLE t (id int64, v int64)");
        Insert(1, 20);
        ASSERT_TRUE(primary_->store().Sync().ok());
        ASSERT_TRUE(primary_->Checkpoint().ok());
        Backup("base");
        Insert(21, 40);
        Backup("seal1");
        Insert(41, 60);
        Backup("seal2");
        Insert(61, 61);  // the archiver takes a segment once a later one is durable
        ASSERT_TRUE(primary_->Sync().ok());
        primary_->archiver()->Kick();
        auto manifest = ReadManifest((root_ / "backups/base").string());
        ASSERT_TRUE(manifest.ok()) << manifest.status().message();
        lineage_ = manifest.value().lineage_id;
        stop_segment_ = manifest.value().stop_segment;
        for (int i = 0; i < 3000 && !fs::exists(Archived(stop_segment_ + 2)); ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        ASSERT_TRUE(fs::exists(Archived(stop_segment_ + 2)));
        primary_.reset();
    }
    fs::path Archived(std::uint64_t segment) const {
        return root_ / "archive" / ArchiveName(lineage_, segment);
    }
    Status LayOut() {
        RestoreRequest request;
        request.backup_dir = (root_ / "backups/base").string();
        return LayOutStandby(request, config_);
    }
    Status Follow() {
        said_.clear();
        return FollowArchive(config_, /*stop_fd=*/-1,
                             [this](const std::string& line) { said_ += line + "\n"; });
    }
    // What a promotion will do in its own stage: the marker gone, a mount.
    std::string RowsWhenServed() {
        fs::remove(StandbyMarkerPath(config_.data_file));
        auto served = Mount(root_ / "standby");
        if (!served.ok()) return served.status().message();
        return served.value()->dispatcher().Dispatch("SELECT COUNT(*), MAX(v) FROM t").response;
    }

    fs::path root_;
    StandbyConfig config_;
    std::unique_ptr<Expeditor> primary_;
    std::uint64_t lineage_ = 0;
    std::uint64_t stop_segment_ = 0;
    std::string said_;
};

TEST_F(StandbyFollowTest, FollowsRestartsAndServesWhatTheArchiveHolds) {
    MakePrimary();
    const fs::path later = Archived(stop_segment_ + 2);
    fs::rename(later, root_ / "held");
    ASSERT_TRUE(LayOut().ok());
    // R1: the absent segment ends the drive, and is not passed.
    Status s = Follow();
    ASSERT_TRUE(s.ok()) << s.message();

    // A copy still being written is waited for as an absent one is.
    std::ofstream(later, std::ios::binary) << "the first bytes of it";
    s = Follow();
    ASSERT_TRUE(s.ok()) << s.message();

    fs::rename(root_ / "held", later);
    s = Follow();
    ASSERT_TRUE(s.ok()) << s.message();
    // Only what the restart point needs is kept.
    EXPECT_FALSE(fs::exists(fs::path(config_.wal_dir) / SegmentFileName(stop_segment_ - 1)));
    const std::string rows = RowsWhenServed();
    EXPECT_NE(rows.find("60"), std::string::npos) << rows;
    EXPECT_NE(rows.find("120"), std::string::npos) << rows;
}

TEST_F(StandbyFollowTest, AMarkedVolumeIsNotServedAndNotLaidOutTwice) {
    MakePrimary();
    ASSERT_TRUE(LayOut().ok());
    auto served = Mount(root_ / "standby");
    ASSERT_FALSE(served.ok());
    EXPECT_NE(served.status().message().find("is a standby's volume"), std::string::npos)
        << served.status().message();
    EXPECT_EQ(LayOut().code(), StatusCode::kAlreadyExists);
    // By another name of the same file too.
    fs::create_directories(root_ / "alias");
    fs::create_symlink(config_.data_file, root_ / "alias/kds.db");
    EXPECT_NE(Mount(root_ / "alias").status().message().find("is a standby's volume"),
              std::string::npos);

    // A marker nothing can read still refuses the server.
    std::ofstream(StandbyMarkerPath(config_.data_file)) << "?";
    EXPECT_FALSE(Mount(root_ / "standby").ok());
    EXPECT_EQ(Follow().code(), StatusCode::kCorruption);

    // A layout a crash cut: neither served nor followed, and named.
    std::ofstream(StandbyMarkerPath(config_.data_file))
        << "ckdbs-standby 1\nstate laying-out\nbackup 1\nlineage 2\nend\n";
    EXPECT_FALSE(Mount(root_ / "standby").ok());
    EXPECT_NE(Follow().message().find("did not finish"), std::string::npos);

    // An ordinary server's volume is not followed, nor marked by a layout.
    fs::remove(StandbyMarkerPath(config_.data_file));
    EXPECT_NE(Follow().message().find("not a standby's volume"), std::string::npos);
    EXPECT_EQ(LayOut().code(), StatusCode::kAlreadyExists);
    EXPECT_FALSE(fs::exists(StandbyMarkerPath(config_.data_file)));
}

TEST_F(StandbyFollowTest, ALayoutThatIsRefusedLeavesNothing) {
    MakePrimary();
    std::ofstream(root_ / "backups/base/wal" / SegmentFileName(stop_segment_),
                  std::ios::binary | std::ios::trunc)
        << "gone";
    EXPECT_FALSE(LayOut().ok());
    EXPECT_FALSE(fs::exists(StandbyMarkerPath(config_.data_file)));
    EXPECT_FALSE(fs::exists(config_.data_file));
}

TEST_F(StandbyFollowTest, ADamagedSegmentStopsItByNameAndTheWholeOneResumesIt) {
    MakePrimary();
    ASSERT_TRUE(LayOut().ok());
    const fs::path segment = Archived(stop_segment_ + 1);
    fs::copy_file(segment, root_ / "whole");
    {
        std::fstream f(segment, std::ios::binary | std::ios::in | std::ios::out);
        f.seekp(wal::kSegmentHeaderSize + 100);
        f.put('\x5a');
    }
    const Status stopped = Follow();
    EXPECT_EQ(stopped.code(), StatusCode::kCorruption) << stopped.message();
    EXPECT_NE(stopped.message().find(segment.filename().string()), std::string::npos)
        << stopped.message();
    EXPECT_FALSE(fs::exists(fs::path(config_.wal_dir) / SegmentFileName(stop_segment_ + 1)));

    fs::rename(root_ / "whole", segment);
    const Status s = Follow();
    ASSERT_TRUE(s.ok()) << s.message();
    const std::string rows = RowsWhenServed();
    EXPECT_NE(rows.find("120"), std::string::npos) << rows;
}

// Another volume's log under this lineage's name, and a file no segment is.
TEST_F(StandbyFollowTest, AForeignSegmentStopsItByName) {
    MakePrimary();
    ASSERT_TRUE(LayOut().ok());
    fs::create_directories(root_ / "other");
    {
        auto other = Mount(root_ / "other");
        ASSERT_TRUE(other.ok()) << other.status().message();
    }
    const fs::path segment = Archived(stop_segment_ + 1);
    fs::remove(segment);
    fs::copy_file(root_ / "other/wal" / SegmentFileName(0), segment);
    const Status foreign = Follow();
    EXPECT_EQ(foreign.code(), StatusCode::kCorruption) << foreign.message();
    EXPECT_NE(foreign.message().find("another volume's"), std::string::npos) << foreign.message();

    fs::resize_file(segment, fs::file_size(segment) + 1);
    EXPECT_EQ(Follow().code(), StatusCode::kCorruption);
}

TEST_F(StandbyFollowTest, AnArchiveThatIsNotThereIsRefused) {
    MakePrimary();
    config_.archive_dir = (root_ / "nowhere").string();
    EXPECT_EQ(LayOut().code(), StatusCode::kNotFound);
    EXPECT_FALSE(fs::exists(StandbyMarkerPath(config_.data_file)));
}

}  // namespace
}  // namespace kds::server
