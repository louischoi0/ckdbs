// The standby over files (HA-AA-001-S1, `server/standby.hpp`): the layout and
// its marker, the archive followed segment by segment, and every refusal that
// keeps a foreign, damaged or half-laid volume from being followed or served.

#include <gtest/gtest.h>

#include <unistd.h>

#include <array>
#include <chrono>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <memory>
#include <span>
#include <string>
#include <thread>
#include <vector>

#include "descriptor_shortage.hpp"
#include "kds/server/backup_manifest.hpp"
#include "kds/server/expeditor.hpp"
#include "kds/server/standby.hpp"
#include "kds/server/standby_endpoint.hpp"
#include "kds/server/superblock.hpp"
#include "kds/server/wal_archive.hpp"
#include "kds/storage/file_page_device.hpp"
#include "kds/wal/record.hpp"
#include "kwp_test_client.hpp"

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
    Status Follow() { return FollowArchive(config_, nullptr, [](const std::string&) {}).status(); }
    StatusOr<FollowEnd> Promote() {
        auto control = StandbyControl::Create();
        if (!control.ok()) return control.status();
        EXPECT_TRUE(control.value()->AskPromote());
        return FollowArchive(config_, control.value().get(), [](const std::string&) {});
    }
    // A follower on its own thread, until `end`.
    struct Running {
        std::unique_ptr<StandbyControl> control;
        StatusOr<FollowEnd> ended = Status::InvalidArgument("still running");
        std::thread thread;
        ~Running() {
            (void)control->AskStop();
            if (thread.joinable()) thread.join();
        }
        void Join() { thread.join(); }
        bool Reaches(StandbyStatus::State state) {
            for (int i = 0; i < 3000 && control->status().state != state; ++i) {
                std::this_thread::sleep_for(std::chrono::milliseconds(10));
            }
            return control->status().state == state;
        }
    };
    std::unique_ptr<Running> StartFollowing() {
        auto run = std::make_unique<Running>();
        run->control = std::move(StandbyControl::Create().value());
        run->thread = std::thread([this, raw = run.get()] {
            raw->ended = FollowArchive(config_, raw->control.get(), [](const std::string&) {});
        });
        return run;
    }
    void Damage(const fs::path& segment) {
        std::fstream f(segment, std::ios::binary | std::ios::in | std::ios::out);
        // Turned, not set: the byte is a tag's, of a key drawn at each run, so one
        // run in 256 would write what is there (KEY-AB-001-S5).
        f.seekg(wal::kSegmentHeaderSize + 100);
        const int was = f.get();
        ASSERT_TRUE(f.good());
        f.seekp(wal::kSegmentHeaderSize + 100);
        f.put(static_cast<char>(was ^ 0xFF));
    }
    std::uint64_t LineageOnPageZero() {
        auto device = storage::FilePageDevice::Open(config_.data_file);
        alignas(8) std::array<std::byte, kPageSize> page{};
        EXPECT_TRUE(device.value()->ReadPage(kSuperBlockPageId, page).ok());
        return SuperBlock::Decode(std::span<const std::byte, kPageSize>(page)).value().lineage_id();
    }
    std::string RowsWhenServed() {
        auto served = Mount(root_ / "standby");
        if (!served.ok()) return served.status().message();
        return served.value()->dispatcher().Dispatch("SELECT COUNT(*), MAX(v) FROM t").response;
    }

    fs::path root_;
    StandbyConfig config_;
    std::unique_ptr<Expeditor> primary_;
    std::uint64_t lineage_ = 0;
    std::uint64_t stop_segment_ = 0;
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
    ASSERT_TRUE(Promote().ok());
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
    Damage(segment);
    const Status stopped = Follow();
    EXPECT_EQ(stopped.code(), StatusCode::kCorruption) << stopped.message();
    EXPECT_NE(stopped.message().find(segment.filename().string()), std::string::npos)
        << stopped.message();
    EXPECT_FALSE(fs::exists(fs::path(config_.wal_dir) / SegmentFileName(stop_segment_ + 1)));

    fs::rename(root_ / "whole", segment);
    const Status s = Follow();
    ASSERT_TRUE(s.ok()) << s.message();
    ASSERT_TRUE(Promote().ok());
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

// ---- Promotion (HA-AA-001-S3) ---------------------------------------------------

TEST_F(StandbyFollowTest, PromotedItIsAnOrdinaryServerOfItsOwnHistory) {
    MakePrimary();
    ASSERT_TRUE(LayOut().ok());
    const std::uint64_t laid_out = LineageOnPageZero();
    auto end = Promote();
    ASSERT_TRUE(end.ok()) << end.status().message();
    ASSERT_TRUE(end.value().promoted);
    EXPECT_TRUE(end.value().left.empty());
    EXPECT_TRUE(end.value().at.problem.empty());
    EXPECT_EQ(end.value().at.next_segment, stop_segment_ + 3);
    // R4: its lineage is on page 0 before anything mounts, and is new.
    EXPECT_EQ(LineageOnPageZero(), end.value().lineage_id);
    EXPECT_NE(end.value().lineage_id, lineage_);
    EXPECT_NE(end.value().lineage_id, laid_out);
    EXPECT_FALSE(fs::exists(StandbyMarkerPath(config_.data_file)));
    EXPECT_FALSE(fs::exists(fs::path(config_.wal_dir) / "incoming"));
    // R4: whatever the archive holds, it is followed no more.
    EXPECT_NE(Follow().message().find("not a standby's volume"), std::string::npos);

    // It writes, archives under its own name and is still there after a crash.
    for (int start = 0; start < 2; ++start) {
        auto served = Mount(root_ / "standby", root_ / "archive");
        ASSERT_TRUE(served.ok()) << served.status().message();
        auto& db = served.value()->dispatcher();
        const std::string rows = db.Dispatch("SELECT COUNT(*), MAX(id) FROM t").response;
        EXPECT_NE(rows.find(std::to_string(60 + start)), std::string::npos) << rows;
        const std::string id = std::to_string(1000 + start);
        EXPECT_NE(db.Dispatch("INSERT INTO t VALUES (" + id + ", 1)").response.substr(0, 3), "ERR");
    }
    EXPECT_FALSE(
        ArchivedSegments(config_.archive_dir, end.value().lineage_id, 0).value().empty());
}

// Q6 (a): the log ends at a gap or at a segment that is not whole, and what the
// archive holds past it is named.
TEST_F(StandbyFollowTest, PromotedShortOfAGapItNamesWhatIsLeft) {
    MakePrimary();
    ASSERT_TRUE(LayOut().ok());
    fs::rename(Archived(stop_segment_ + 1), root_ / "held");
    auto end = Promote();
    ASSERT_TRUE(end.ok()) << end.status().message();
    EXPECT_EQ(end.value().left, std::vector<std::uint64_t>{stop_segment_ + 2});
    EXPECT_NE(end.value().at.problem.find("segment " + std::to_string(stop_segment_ + 1)),
              std::string::npos)
        << end.value().at.problem;
    const std::string rows = RowsWhenServed();
    EXPECT_NE(rows.find("20,40"), std::string::npos) << rows;
}

TEST_F(StandbyFollowTest, HaltedAtADamagedSegmentItIsPromotedShortOfIt) {
    MakePrimary();
    ASSERT_TRUE(LayOut().ok());
    const fs::path damaged = Archived(stop_segment_ + 2);
    Damage(damaged);
    auto run = StartFollowing();
    ASSERT_TRUE(run->Reaches(StandbyStatus::State::kHalted));
    EXPECT_NE(run->control->status().problem.find(damaged.filename().string()), std::string::npos)
        << run->control->status().problem;
    ASSERT_TRUE(run->control->AskPromote());
    run->Join();
    ASSERT_TRUE(run->ended.ok()) << run->ended.status().message();
    EXPECT_EQ(run->ended.value().left, std::vector<std::uint64_t>{stop_segment_ + 2});
    EXPECT_NE(run->ended.value().at.problem.find(damaged.filename().string()), std::string::npos);
    const std::string rows = RowsWhenServed();
    EXPECT_NE(rows.find("40,80"), std::string::npos) << rows;
}

Status AskedAndRefused(StandbyControl& control) {
    EXPECT_TRUE(control.AskPromote());
    for (int i = 0; i < 3000; ++i) {
        if (auto answer = control.TakeAnswer()) return answer->status();
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    return Status::OK();
}

// A segment that is there and cannot be read is no end of the log.
TEST_F(StandbyFollowTest, ASegmentThatCannotBeReadPromotesNothing) {
    MakePrimary();
    ASSERT_TRUE(LayOut().ok());
    const fs::path last = Archived(stop_segment_ + 2);
    fs::rename(last, root_ / "held");
    fs::create_symlink(last, last);  // a loop, which root cannot read either
    auto run = StartFollowing();
    ASSERT_TRUE(run->Reaches(StandbyStatus::State::kHalted));
    const Status s = AskedAndRefused(*run->control);
    EXPECT_EQ(s.code(), StatusCode::kIoError) << s.message();
    EXPECT_NE(s.message().find("not promoted"), std::string::npos) << s.message();
    EXPECT_TRUE(fs::exists(StandbyMarkerPath(config_.data_file)));
    fs::remove(last);
    fs::rename(root_ / "held", last);
    ASSERT_TRUE(run->control->AskPromote());
    run->Join();
    ASSERT_TRUE(run->ended.ok()) << run->ended.status().message();
    EXPECT_TRUE(run->ended.value().promoted);
    const std::string rows = RowsWhenServed();
    EXPECT_NE(rows.find("60,120"), std::string::npos) << rows;
}

// An archive nobody can read is not one with nothing left in it.
TEST_F(StandbyFollowTest, AnArchiveThatCannotBeReadPromotesNothing) {
    MakePrimary();
    ASSERT_TRUE(LayOut().ok());
    fs::rename(root_ / "archive", root_ / "away");
    fs::create_directories(root_ / "archive");
    auto run = StartFollowing();
    ASSERT_TRUE(run->Reaches(StandbyStatus::State::kFollowing));
    fs::remove(root_ / "archive");
    const Status s = AskedAndRefused(*run->control);
    EXPECT_EQ(s.code(), StatusCode::kIoError) << s.message();
    EXPECT_NE(s.message().find("not promoted"), std::string::npos) << s.message();
    EXPECT_TRUE(fs::exists(StandbyMarkerPath(config_.data_file)));
    // Back, it is asked again and takes all of it.
    fs::rename(root_ / "away", root_ / "archive");
    ASSERT_TRUE(run->control->AskPromote());
    run->Join();
    ASSERT_TRUE(run->ended.ok()) << run->ended.status().message();
    EXPECT_TRUE(run->ended.value().promoted);
    const std::string rows = RowsWhenServed();
    EXPECT_NE(rows.find("60,120"), std::string::npos) << rows;
}

// A mount that drops away between the asking and the reading leaves an empty
// directory, which is no end of the log.
TEST_F(StandbyFollowTest, AnArchiveEmptiedAfterTheAskPromotesNothing) {
    MakePrimary();
    ASSERT_TRUE(LayOut().ok());
    auto control = std::move(StandbyControl::Create().value());
    ASSERT_TRUE(control->AskPromote());
    Status refused;
    auto end = FollowArchive(config_, control.get(), [&](const std::string& line) {
        if (line.find("promotion asked for") != std::string::npos) {
            fs::rename(root_ / "archive", root_ / "away");
            fs::create_directories(root_ / "archive");
        }
        if (line.find("waiting for") != std::string::npos) {
            if (auto answer = control->TakeAnswer()) refused = answer->status();
            (void)control->AskStop();
        }
    });
    ASSERT_TRUE(end.ok()) << end.status().message();
    EXPECT_FALSE(end.value().promoted);
    EXPECT_EQ(refused.code(), StatusCode::kIoError) << refused.message();
    EXPECT_TRUE(fs::exists(StandbyMarkerPath(config_.data_file)));
}

// R5: the marker goes last. A promotion that fails before it leaves a standby.
TEST_F(StandbyFollowTest, APromotionThatFailsLeavesTheMarker) {
    MakePrimary();
    ASSERT_TRUE(LayOut().ok());
    auto run = StartFollowing();
    for (int i = 0; i < 3000 && run->control->status().next_segment < stop_segment_ + 3; ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    ASSERT_EQ(run->control->status().next_segment, stop_segment_ + 3);
    // `incoming` cannot be removed from a directory nobody may write in.
    fs::permissions(config_.wal_dir, fs::perms::owner_read | fs::perms::owner_exec);
    if (::access(config_.wal_dir.c_str(), W_OK) == 0) GTEST_SKIP() << "this user writes anywhere";
    ASSERT_TRUE(run->control->AskPromote());
    run->Join();
    fs::permissions(config_.wal_dir, fs::perms::owner_all);
    EXPECT_FALSE(run->ended.ok());
    EXPECT_TRUE(fs::exists(StandbyMarkerPath(config_.data_file)));
    ASSERT_TRUE(Promote().ok());
    const std::string rows = RowsWhenServed();
    EXPECT_NE(rows.find("60,120"), std::string::npos) << rows;
}

// R5: everything but the marker's removal done, the volume follows on.
TEST_F(StandbyFollowTest, CutBeforeTheMarkerGoesItIsAStandbyStill) {
    MakePrimary();
    fs::rename(Archived(stop_segment_ + 2), root_ / "held");
    ASSERT_TRUE(LayOut().ok());
    fs::copy_file(StandbyMarkerPath(config_.data_file), root_ / "marker");
    ASSERT_TRUE(Promote().ok());
    fs::copy_file(root_ / "marker", StandbyMarkerPath(config_.data_file));
    EXPECT_FALSE(Mount(root_ / "standby").ok());

    fs::rename(root_ / "held", Archived(stop_segment_ + 2));
    const Status s = Follow();
    ASSERT_TRUE(s.ok()) << s.message();
    ASSERT_TRUE(Promote().ok());
    const std::string rows = RowsWhenServed();
    EXPECT_NE(rows.find("60,120"), std::string::npos) << rows;
}

// A stop asked for before the marker goes wins over a promotion.
TEST_F(StandbyFollowTest, AStopComesBeforeAPromotion) {
    auto control = std::move(StandbyControl::Create().value());
    EXPECT_TRUE(control->AskPromote());
    EXPECT_FALSE(control->AskPromote());
    EXPECT_TRUE(control->AskStop());
    EXPECT_EQ(control->Look(0).value(), StandbyControl::Ask::kStop);
    EXPECT_FALSE(control->Commit());
    auto other = std::move(StandbyControl::Create().value());
    EXPECT_TRUE(other->AskPromote());
    EXPECT_TRUE(other->Commit());
    EXPECT_FALSE(other->AskStop());
}

// ---- What it answers (`standby_endpoint.hpp`) --------------------------------------

class StandbyEndpointTest : public ::testing::Test {
protected:
    void Open(StandbyEndpoint::Config config = {}) {
        control_ = std::move(StandbyControl::Create().value());
        config.listen_address = kLoopbackAddress;
        for (port_ = static_cast<std::uint16_t>(20000 + ::getpid() % 20000);; ++port_) {
            config.port = port_;
            auto opened = StandbyEndpoint::Open(config, *control_);
            if (opened.ok()) {
                endpoint_ = std::move(opened.value());
                return;
            }
            ASSERT_EQ(opened.status().code(), StatusCode::kIoError) << opened.status().message();
        }
    }
    struct Peer {
        int fd = -1;
        wire::FrameDecoder decoder;
        ~Peer() {
            if (fd >= 0) ::close(fd);
        }
    };
    std::unique_ptr<Peer> Connect() {
        auto peer = std::make_unique<Peer>();
        peer->fd = kwp_test::Connect(port_);
        EXPECT_TRUE(kwp_test::Handshake(peer->fd, peer->decoder));
        return peer;
    }
    static void Send(Peer& peer, const std::string& sql) {
        using wire::ClientFrameType;
        kwp_test::SendFrame(peer.fd, ClientFrameType::kParse, kwp_test::ParsePayload("", sql));
        kwp_test::SendFrame(peer.fd, ClientFrameType::kBind, kwp_test::BindPayload("p", ""));
        kwp_test::SendFrame(peer.fd, ClientFrameType::kExecute, kwp_test::ExecutePayload("p", 0));
        kwp_test::SendFrame(peer.fd, ClientFrameType::kClose, [] {
            wire::PayloadWriter w;
            w.U8(2);
            w.Str("p");
            return w.Take();
        }());
        kwp_test::SendFrame(peer.fd, ClientFrameType::kSync, {});
    }
    // Everything up to `S_READY`: each frame's text, bytes as they came.
    static std::string Read(Peer& peer) {
        std::string all;
        while (auto frame = kwp_test::ReadFrame(peer.fd, peer.decoder)) {
            all.append(reinterpret_cast<const char*>(frame->payload.data()),
                       frame->payload.size());
            all += frame->type == static_cast<std::uint8_t>(wire::ServerFrameType::kError) ? "!"
                                                                                          : "|";
            if (frame->type == static_cast<std::uint8_t>(wire::ServerFrameType::kReady)) {
                return all;
            }
        }
        return all + "<closed>";
    }
    static std::string Ask(Peer& peer, const std::string& sql) {
        Send(peer, sql);
        return Read(peer);
    }

    std::unique_ptr<StandbyControl> control_;
    std::unique_ptr<StandbyEndpoint> endpoint_;
    std::uint16_t port_ = 0;
};

TEST_F(StandbyEndpointTest, ItAnswersFourStatementsAndRefusesTheRestByName) {
    Open();
    StandbyStatus status;
    status.state = StandbyStatus::State::kHalted;
    status.lineage_id = 0xabc;
    status.applied_lsn = 77;
    status.problem = "segment 9 is damaged";
    control_->Say(status);
    auto peer = Connect();
    const std::string shown = Ask(*peer, "show  standby;");
    EXPECT_NE(shown.find("halted"), std::string::npos);
    EXPECT_NE(shown.find("0000000000000abc"), std::string::npos);
    EXPECT_NE(shown.find("segment 9 is damaged"), std::string::npos);
    EXPECT_NE(Ask(*peer, "PING").find("PONG"), std::string::npos);
    // R2: nothing that would read a page.
    for (const char* sql : {"SELECT * FROM sys.tables", "SHOW META", "BEGIN", "SYNC", "PROMOTE x",
                            "INSERT INTO t VALUES (1)", ""}) {
        const std::string refused = Ask(*peer, sql);
        EXPECT_NE(refused.find("this instance is a standby"), std::string::npos) << sql;
        EXPECT_NE(refused.find('!'), std::string::npos) << sql;
    }
    EXPECT_EQ(control_->Look(0).value(), StandbyControl::Ask::kNone);
    EXPECT_NE(Ask(*peer, "STOP").find("OK bye"), std::string::npos);
    EXPECT_EQ(control_->Look(0).value(), StandbyControl::Ask::kStop);
}

TEST_F(StandbyEndpointTest, PromoteWaitsForItsAnswer) {
    Open();
    auto asker = Connect();
    auto other = Connect();
    Send(*asker, "PROMOTE");
    while (control_->Look(10).value() != StandbyControl::Ask::kPromote) {
    }
    // The rest are answered meanwhile; a second is refused.
    EXPECT_NE(Ask(*other, "PING").find("PONG"), std::string::npos);
    EXPECT_NE(Ask(*other, "PROMOTE").find("under way"), std::string::npos);
    control_->RefusePromotion(Status::IoError("the archive is away"));
    EXPECT_NE(Read(*asker).find("the archive is away"), std::string::npos);

    // Asked again on the same session, and done.
    Send(*asker, "PROMOTE");
    while (control_->Look(10).value() != StandbyControl::Ask::kPromote) {
    }
    endpoint_->StopAccepting();
    // The port is another's to bind while the asker still waits on it.
    auto server = TcpServer::Listen(port_, /*reuse_port=*/true);
    EXPECT_TRUE(server.ok()) << server.status().message();
    FollowEnd end;
    end.promoted = true;
    end.lineage_id = 0xdef;
    end.at.applied_lsn = 5;
    end.left = {4, 5, 9};
    control_->Answer(end);
    endpoint_->Close();
    const std::string done = Read(*asker);
    EXPECT_NE(done.find("promoted"), std::string::npos);
    EXPECT_NE(done.find("0000000000000def"), std::string::npos);
    EXPECT_NE(done.find("4-5,9"), std::string::npos);
    EXPECT_EQ(done.find("<closed>"), std::string::npos) << "S_READY is owed before the close";
    EXPECT_NE(Read(*asker).find("<closed>"), std::string::npos);
}

TEST_F(StandbyEndpointTest, AStandbyThatStopsAnswersWhoAskedForAPromotion) {
    Open();
    auto asker = Connect();
    Send(*asker, "PROMOTE");
    while (control_->Look(10).value() != StandbyControl::Ask::kPromote) {
    }
    endpoint_->Close();
    EXPECT_NE(Read(*asker).find("stopped before it was promoted"), std::string::npos);
}

// AUDIT_001 07-1, the standby's half of `tcp_server_test.cpp`'s cell of the
// same name. Its thread polls for itself, so what a spin costs is read as the
// process's CPU time.
TEST_F(StandbyEndpointTest, AListenerOutOfDescriptorsBacksOffAndComesBack) {
    Open();
    auto seated = Connect();
    Peer waiting;
    waiting.fd = ::socket(AF_INET, SOCK_STREAM, 0);  // before the shortage
    ASSERT_GE(waiting.fd, 0);
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = htons(port_);
    const auto cpu_ms = [] {
        std::timespec now{};
        ::clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &now);
        return now.tv_sec * 1000 + now.tv_nsec / 1'000'000;
    };
    {
        testing_descriptors::Shortage shortage;
        EXPECT_EQ(::connect(waiting.fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)), 0);
        const auto before = cpu_ms();
        std::this_thread::sleep_for(std::chrono::milliseconds(500));
        EXPECT_LT(cpu_ms() - before, 100) << "the endpoint spun on its listener";
        EXPECT_NE(Ask(*seated, "PING").find("PONG"), std::string::npos);
    }
    EXPECT_TRUE(kwp_test::Handshake(waiting.fd, waiting.decoder)) << "the listener came back";
}

TEST_F(StandbyEndpointTest, WhereTheKeyIsOffItIsNeverPromoted) {
    StandbyEndpoint::Config config;
    config.promotable = false;
    Open(std::move(config));
    auto peer = Connect();
    EXPECT_NE(Ask(*peer, "PROMOTE").find("standby_promotable = off"), std::string::npos);
    EXPECT_EQ(control_->Look(0).value(), StandbyControl::Ask::kNone);
}

// A gate that passes a client at a rank: what a users file does with a password.
class RankGate final : public AuthGate {
public:
    explicit RankGate(Role role) : role_(role) {}
    Result OnLine(std::string_view) override {
        Result r;
        r.authenticated = true;
        r.username = "u";
        r.role = role_;
        return r;
    }

private:
    Role role_;
};

TEST_F(StandbyEndpointTest, OnlyAnAdminShowsStopsOrPromotes) {
    for (const Role role : {Role::kReadWrite, Role::kAdmin}) {
        StandbyEndpoint::Config config;
        config.security.gate = [role] { return std::make_unique<RankGate>(role); };
        Open(std::move(config));
        Peer peer;
        peer.fd = kwp_test::Connect(port_);
        wire::ClientHello hello;
        hello.client_name = "t";
        hello.auth_method = 1;
        kwp_test::SendFrame(peer.fd, wire::ClientFrameType::kHello,
                            wire::EncodeClientHello(hello));
        wire::PayloadWriter w;
        w.Text("x");
        kwp_test::SendFrame(peer.fd, wire::ClientFrameType::kAuth, w.Take());
        (void)Read(peer);
        const bool admitted = role == Role::kAdmin;
        for (const char* sql : {"SHOW STANDBY", "STOP"}) {
            EXPECT_EQ(Ask(peer, sql).find("needs admin") == std::string::npos, admitted) << sql;
        }
        EXPECT_NE(Ask(peer, "PING").find("PONG"), std::string::npos);
        EXPECT_EQ(control_->Look(0).value() == StandbyControl::Ask::kStop, admitted);
        endpoint_.reset();
    }
}

}  // namespace
}  // namespace kds::server
