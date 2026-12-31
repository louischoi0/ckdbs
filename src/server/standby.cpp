#include "kds/server/standby.hpp"

#include <cerrno>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <sstream>
#include <utility>

#include <fcntl.h>
#include <poll.h>
#include <sys/file.h>
#include <unistd.h>

#include "kds/server/backup_manifest.hpp"
#include "kds/server/standby_replay.hpp"
#include "kds/server/wal_archive.hpp"
#include "kds/storage/file_page_device.hpp"
#include "kds/wal/file_log_device.hpp"

namespace kds::server {

namespace {

namespace fs = std::filesystem;

constexpr char kMarkerHeader[] = "ckdbs-standby 1";
constexpr char kLayingOut[] = "laying-out";
constexpr char kFollowing[] = "following";
// How often a segment that is not there yet is looked for.
constexpr int kArchivePollMs = 100;

Status Errno(const std::string& what) {
    return Status::IoError("standby: " + what + ": " + std::strerror(errno));
}

std::string DirectoryOf(const std::string& path) {
    const std::string parent = fs::path(path).parent_path().string();
    return parent.empty() ? "." : parent;
}

// Through a temporary name, so the marker is only ever read whole.
Status WriteMarker(const std::string& data_file, const StandbyMarker& marker) {
    const std::string path = StandbyMarkerPath(data_file);
    const std::string temporary = path + ".tmp";
    const std::string text = std::string(kMarkerHeader) + "\nstate " +
                             (marker.following ? kFollowing : kLayingOut) + "\nbackup " +
                             std::to_string(marker.backup_id) + "\nlineage " +
                             std::to_string(marker.lineage_id) + "\nend\n";
    const int fd = ::open(temporary.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
    if (fd < 0) return Errno("open " + temporary);
    Status s = PwriteAll(fd, reinterpret_cast<const std::byte*>(text.data()), text.size(), 0,
                         "standby: write " + temporary);
    if (s.ok() && ::fsync(fd) != 0) s = Errno("fsync " + temporary);
    ::close(fd);
    if (!s.ok()) return s;
    if (::rename(temporary.c_str(), path.c_str()) != 0) return Errno("name " + path);
    return SyncDirectory(DirectoryOf(path));
}

// The marker's `flock`, for the follower's life.
class FollowerLock {
public:
    static StatusOr<std::unique_ptr<FollowerLock>> Take(const std::string& path) {
        const int fd = ::open(path.c_str(), O_RDONLY | O_CLOEXEC);
        if (fd < 0) return Errno("open " + path);
        std::unique_ptr<FollowerLock> lock(new FollowerLock(fd));
        if (::flock(fd, LOCK_EX | LOCK_NB) == 0) return lock;
        if (errno != EWOULDBLOCK) return Errno("lock " + path);
        return Status::AlreadyExists("standby: another process follows with this volume (" + path +
                                     " is locked)");
    }
    ~FollowerLock() { ::close(fd_); }
    FollowerLock(const FollowerLock&) = delete;
    FollowerLock& operator=(const FollowerLock&) = delete;

private:
    explicit FollowerLock(int fd) noexcept : fd_(fd) {}
    int fd_;
};

Status CheckArchiveDir(const std::string& dir) {
    if (dir.empty()) return Status::InvalidArgument("standby: --standby-archive names no directory");
    std::error_code ec;
    const fs::file_status found = fs::status(dir, ec);
    if (found.type() == fs::file_type::not_found) {
        return Status::NotFound("standby: the WAL archive " + dir + " does not exist");
    }
    if (ec) return Status::IoError("standby: the WAL archive " + dir + ": " + ec.message());
    if (!fs::is_directory(found)) {
        return Status::InvalidArgument("standby: the WAL archive " + dir + " is not a directory");
    }
    return Status::OK();
}

// One look at the archive for a segment: true when it is there at its full
// size, false when it is to be waited for.
StatusOr<bool> SegmentArrived(const std::string& path, std::uint64_t segment_size) {
    std::error_code ec;
    const fs::file_status found = fs::status(path, ec);
    if (found.type() == fs::file_type::not_found) return false;
    if (ec) return Status::IoError("standby: archived segment " + path + ": " + ec.message());
    if (!fs::is_regular_file(found)) {
        return Status::InvalidArgument("standby: archived segment " + path + " is not a file");
    }
    const std::uint64_t size = fs::file_size(path, ec);
    if (ec) return Status::IoError("standby: archived segment " + path + ": " + ec.message());
    if (size > segment_size) {
        return Status::Corruption("standby: archived segment " + path + " holds " +
                                  std::to_string(size) + " bytes, and a segment is " +
                                  std::to_string(segment_size));
    }
    return size == segment_size;
}

// The wait between two looks; true once a stop was asked for.
StatusOr<bool> WaitOrStop(int stop_fd, int timeout_ms) {
    ::pollfd asked{stop_fd, POLLIN, 0};
    const int n = ::poll(&asked, 1, timeout_ms);
    if (n < 0 && errno != EINTR) return Errno("poll the stop signal");
    return n > 0;
}

Status RemoveSegmentsBelow(const std::string& wal_dir, std::uint64_t& lowest,
                           std::uint64_t first_needed) {
    for (; lowest < first_needed; ++lowest) {
        std::error_code ec;
        fs::remove(fs::path(wal_dir) / SegmentFileName(lowest), ec);
        if (ec) {
            return Status::IoError("standby: remove local segment " + std::to_string(lowest) +
                                   ": " + ec.message());
        }
    }
    return Status::OK();
}

}  // namespace

std::string StandbyMarkerPath(const std::string& data_file) {
    // Beside the file itself: a symlink to the volume must not name a place
    // that has no marker.
    std::error_code ec;
    const fs::path real = fs::weakly_canonical(data_file, ec);
    return (ec ? data_file : real.string()) + ".standby";
}

StatusOr<StandbyMarker> ReadStandbyMarker(const std::string& data_file) {
    const std::string path = StandbyMarkerPath(data_file);
    std::error_code ec;
    const fs::file_status found = fs::status(path, ec);
    if (found.type() == fs::file_type::not_found) {
        return Status::NotFound("standby: " + path + " does not exist");
    }
    std::ifstream in(path);
    std::stringstream text;
    text << in.rdbuf();
    if (ec || !in) return Status::IoError("standby: cannot read " + path);

    StandbyMarker marker;
    std::string header, state_key, state, backup_key, lineage_key, end, extra;
    std::getline(text, header);
    text >> state_key >> state >> backup_key >> marker.backup_id >> lineage_key >>
        marker.lineage_id >> end;
    const bool whole = !text.fail() && header == kMarkerHeader && state_key == "state" &&
                       (state == kLayingOut || state == kFollowing) && backup_key == "backup" &&
                       lineage_key == "lineage" && end == "end" && !(text >> extra);
    if (!whole) {
        return Status::Corruption("standby: " + path + " is not a marker this build reads");
    }
    marker.following = state == kFollowing;
    return marker;
}

Status RefuseStandbyVolume(const std::string& data_file) {
    auto marker = ReadStandbyMarker(data_file);
    if (!marker.ok() && marker.status().code() == StatusCode::kNotFound) return Status::OK();
    // One that cannot be read still says whose volume this is.
    return Status::InvalidArgument(
        data_file + " is a standby's volume (" + StandbyMarkerPath(data_file) +
        "): it holds writes of transactions not yet decided and a log that is the primary's, so "
        "it is not started as a server. Follow with --standby-archive <dir>");
}

Status LayOutStandby(const RestoreRequest& layout, const StandbyConfig& config,
                     RestoreLayout* out) {
    if (Status s = CheckArchiveDir(config.archive_dir); !s.ok()) return s;
    const std::string marker_path = StandbyMarkerPath(config.data_file);
    if (auto marker = ReadStandbyMarker(config.data_file);
        marker.ok() || marker.status().code() != StatusCode::kNotFound) {
        const bool unfinished = marker.ok() && !marker.value().following;
        return Status::AlreadyExists(
            "standby: " + marker_path + " exists, so " + config.data_file +
            (unfinished ? " is a layout that did not finish; remove it, " + config.wal_dir +
                              " and the marker, and lay the backup out again"
                        : " is a standby already; follow with --standby-archive alone"));
    }
    auto manifest = ReadManifest(layout.backup_dir);
    if (!manifest.ok()) return manifest.status();

    // The layout's own refusal of a target that holds something, asked before
    // the marker: a marker beside a server's volume would refuse its next start.
    std::error_code ec;
    if (fs::exists(config.data_file, ec) || ec) {
        return Status::AlreadyExists("standby: " + config.data_file +
                                     " exists; a standby is laid out onto nothing");
    }
    fs::create_directories(DirectoryOf(config.data_file), ec);
    if (ec) {
        return Status::IoError("standby: cannot create " + DirectoryOf(config.data_file) + ": " +
                               ec.message());
    }
    StandbyMarker marker{false, manifest.value().backup_id, manifest.value().lineage_id};
    if (Status s = WriteMarker(config.data_file, marker); !s.ok()) return s;

    RestoreRequest request = layout;
    request.data_file = config.data_file;
    request.wal_dir = config.wal_dir;
    if (Status s = LayOutRestore(request, out); !s.ok()) {
        fs::remove(marker_path, ec);  // the layout took back what it laid out
        return s;
    }
    marker.following = true;
    return WriteMarker(config.data_file, marker);
}

Status FollowArchive(const StandbyConfig& config, int stop_fd,
                     const std::function<void(const std::string&)>& say) {
    if (Status s = CheckArchiveDir(config.archive_dir); !s.ok()) return s;
    auto marker = ReadStandbyMarker(config.data_file);
    if (!marker.ok()) {
        if (marker.status().code() != StatusCode::kNotFound) return marker.status();
        return Status::InvalidArgument("standby: " + config.data_file +
                                       " is not a standby's volume; lay one out with "
                                       "--standby-from <backup_dir>");
    }
    if (!marker.value().following) {
        return Status::InvalidArgument(
            "standby: the layout of " + config.data_file + " did not finish; remove it, " +
            config.wal_dir + " and " + StandbyMarkerPath(config.data_file) +
            ", and lay the backup out again");
    }
    auto lock = FollowerLock::Take(StandbyMarkerPath(config.data_file));
    if (!lock.ok()) return lock.status();

    const std::uint64_t segment_size = wal::kDefaultSegmentSize;
    auto device = storage::FilePageDevice::Open(config.data_file);
    if (!device.ok()) return device.status();
    auto opened = StandbyReplay::Open(*device.value(),
                                      storage::FrameCapacity{config.buffer_pool_frames},
                                      segment_size);
    if (!opened.ok()) return opened.status();
    StandbyReplay& replay = *opened.value();
    const std::uint64_t volume = replay.superblock().volume_id();
    // A device lists its segments when it is opened, so each one that arrives
    // is met by an open of its own.
    const auto open_log = [&](const std::string& dir, std::uint64_t first) {
        return wal::FileLogDevice::OpenReadOnly(volume, dir, /*core_id=*/0, segment_size, first);
    };

    // Inside the log's directory, so the rename below never crosses a
    // filesystem; a log device passes over what is no segment file.
    const std::string incoming = (fs::path(config.wal_dir) / "incoming").string();
    std::error_code ec;
    fs::remove_all(incoming, ec);
    if (!ec) fs::create_directories(incoming, ec);
    if (ec) return Status::IoError("standby: cannot empty " + incoming + ": " + ec.message());

    // The lowest local segment a restart point has still to remove: one a
    // crash left below the point is met here too.
    std::uint64_t lowest = replay.first_needed_segment();
    while (lowest > 0 && fs::exists(fs::path(config.wal_dir) / SegmentFileName(lowest - 1), ec)) {
        --lowest;
    }
    if (ec) return Status::IoError("standby: read " + config.wal_dir + ": " + ec.message());

    const auto publish = [&]() -> Status {
        if (Status s = replay.PublishRestartPoint(); !s.ok()) return s;
        return RemoveSegmentsBelow(config.wal_dir, lowest, replay.first_needed_segment());
    };

    {
        auto log = open_log(config.wal_dir, replay.first_needed_segment());
        if (!log.ok()) return log.status();
        if (Status s = replay.Start(*log.value()); !s.ok()) return s;
    }
    // Past the backup's stop, or past an earlier point: either way the state
    // is one a restart may resume from.
    if (Status s = publish(); !s.ok()) return s;
    say("standby: following lineage " + std::to_string(marker.value().lineage_id) + " in " +
        config.archive_dir + " from lsn " + std::to_string(replay.progress().applied_lsn) +
        ", segment " + std::to_string(replay.next_segment()));

    std::uint64_t announced = ~std::uint64_t{0};
    for (;;) {
        const std::uint64_t segment = replay.next_segment();
        const std::string archived =
            (fs::path(config.archive_dir) / ArchiveName(marker.value().lineage_id, segment))
                .string();
        auto arrived = SegmentArrived(archived, segment_size);
        if (!arrived.ok()) return arrived.status();
        if (!arrived.value()) {
            if (stop_fd < 0) return publish();
            if (announced != segment) {
                announced = segment;
                say("standby: waiting for " + archived);
            }
        }
        if (stop_fd >= 0) {
            auto stop = WaitOrStop(stop_fd, arrived.value() ? 0 : kArchivePollMs);
            if (!stop.ok()) return stop.status();
            if (stop.value()) return publish();
        }
        if (!arrived.value()) continue;

        const std::string name = SegmentFileName(segment);
        const std::string copy = (fs::path(incoming) / name).string();
        const std::string local = (fs::path(config.wal_dir) / name).string();
        std::uint64_t size = 0;
        std::uint32_t crc = 0;
        if (Status s = CopyFileDurably(archived, copy, &size, &crc); !s.ok()) return s;
        {
            auto log = open_log(incoming, segment);
            if (!log.ok()) return log.status().WithMessage(archived + ": " + log.status().message());
            if (Status s = replay.Check(*log.value()); !s.ok()) {
                return s.WithMessage(archived + ": " + s.message());
            }
        }
        if (::rename(copy.c_str(), local.c_str()) != 0) return Errno("name " + local);
        if (Status s = SyncDirectory(config.wal_dir); !s.ok()) return s;

        auto log = open_log(config.wal_dir, segment);
        if (!log.ok()) return log.status();
        if (Status s = replay.Apply(*log.value()); !s.ok()) return s;
        if (replay.restart_point_due()) {
            if (Status s = publish(); !s.ok()) return s;
            say("standby: applied to lsn " + std::to_string(replay.progress().applied_lsn) +
                "; a restart begins at segment " + std::to_string(replay.first_needed_segment()));
        }
    }
}

}  // namespace kds::server
