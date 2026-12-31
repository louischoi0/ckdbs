#include "kds/server/standby.hpp"

#include <algorithm>
#include <cerrno>
#include <charconv>
#include <chrono>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <sstream>
#include <utility>

#include <fcntl.h>
#include <poll.h>
#include <sys/eventfd.h>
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
// How often one that was refused is asked for again: each time is a copy of
// the whole file.
constexpr auto kRefusedRetryMs = std::chrono::milliseconds(10'000);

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
        return Status::Corruption("standby: archived segment " + path + " is not a file");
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

void Kick(int fd) {
    const std::uint64_t one = 1;
    (void)!::write(fd, &one, sizeof(one));  // an eventfd that is full is readable already
}

void Drain(int fd) {
    std::uint64_t n = 0;
    (void)!::read(fd, &n, sizeof(n));
}

// The step that promotes. Should its directory not sync, the marker is put
// back: a start that saw none would append to a volume whose marker a power
// loss can still bring back.
Status EndStandby(const std::string& data_file, const StandbyMarker& marker) {
    const std::string path = StandbyMarkerPath(data_file);
    if (::unlink(path.c_str()) != 0) return Errno("remove " + path);
    Status s = SyncDirectory(DirectoryOf(path));
    if (!s.ok()) (void)WriteMarker(data_file, marker);
    return s;
}

Status NotPromoted(const Status& why) {
    return why.WithMessage(why.message() +
                           "; not promoted, and following still: what the archive holds is not "
                           "known, and a promotion cannot be taken back. Ask again once it can be "
                           "read, or start the standby again with a --standby-archive that can");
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

const char* StandbyStateName(StandbyStatus::State state) noexcept {
    switch (state) {
        case StandbyStatus::State::kLayingOut: return "laying-out";
        case StandbyStatus::State::kFollowing: return "following";
        case StandbyStatus::State::kHalted: return "halted";
        case StandbyStatus::State::kPromoting: return "promoting";
    }
    return "?";
}

// ---- StandbyControl ---------------------------------------------------------

StatusOr<std::unique_ptr<StandbyControl>> StandbyControl::Create(int stop_fd) {
    const int asked = ::eventfd(0, EFD_CLOEXEC | EFD_NONBLOCK);
    if (asked < 0) return Errno("eventfd");
    const int answer = ::eventfd(0, EFD_CLOEXEC | EFD_NONBLOCK);
    if (answer < 0) {
        Status s = Errno("eventfd");
        ::close(asked);
        return s;
    }
    return std::unique_ptr<StandbyControl>(new StandbyControl(stop_fd, asked, answer));
}

StandbyControl::~StandbyControl() {
    ::close(asked_fd_);
    ::close(answer_fd_);
}

StandbyStatus StandbyControl::status() const {
    std::lock_guard<std::mutex> hold(mu_);
    return status_;
}

bool StandbyControl::AskPromote() {
    std::lock_guard<std::mutex> hold(mu_);
    if (ask_ != Ask::kNone) return false;
    ask_ = Ask::kPromote;
    Kick(asked_fd_);
    return true;
}

bool StandbyControl::AskStop() {
    std::lock_guard<std::mutex> hold(mu_);
    if (committed_) return false;
    ask_ = Ask::kStop;
    Kick(asked_fd_);
    return true;
}

std::optional<StatusOr<FollowEnd>> StandbyControl::TakeAnswer() {
    std::lock_guard<std::mutex> hold(mu_);
    Drain(answer_fd_);
    return std::exchange(answer_, std::nullopt);
}

void StandbyControl::Say(StandbyStatus status) {
    std::lock_guard<std::mutex> hold(mu_);
    status_ = std::move(status);
}

StatusOr<StandbyControl::Ask> StandbyControl::Look(int timeout_ms) {
    ::pollfd fds[] = {{asked_fd_, POLLIN, 0}, {stop_fd_, POLLIN, 0}};
    if (::poll(fds, 2, timeout_ms) < 0 && errno != EINTR) return Errno("poll what is asked");
    if ((fds[1].revents & POLLIN) != 0) (void)AskStop();
    std::lock_guard<std::mutex> hold(mu_);
    Drain(asked_fd_);
    return ask_;
}

void StandbyControl::RefusePromotion(Status why) {
    std::lock_guard<std::mutex> hold(mu_);
    if (ask_ == Ask::kPromote) ask_ = Ask::kNone;
    answer_ = std::move(why);
    Kick(answer_fd_);
}

bool StandbyControl::Commit() {
    std::lock_guard<std::mutex> hold(mu_);
    committed_ = ask_ == Ask::kPromote;
    return committed_;
}

void StandbyControl::Answer(StatusOr<FollowEnd> answer) {
    std::lock_guard<std::mutex> hold(mu_);
    answer_ = std::move(answer);
    Kick(answer_fd_);
}

// ---- The archive --------------------------------------------------------------

StatusOr<std::vector<std::uint64_t>> ArchivedSegments(const std::string& archive_dir,
                                                      std::uint64_t lineage, std::uint64_t first) {
    // `ArchiveName` split at its number, so its form is written once.
    const std::string zero = ArchiveName(lineage, 0);
    const std::string suffix = zero.substr(zero.rfind('0') + 1);
    const std::string prefix = zero.substr(0, zero.size() - suffix.size() - 1);
    std::vector<std::uint64_t> out;
    std::error_code ec;
    fs::directory_iterator it(archive_dir, ec);
    for (; !ec && it != fs::directory_iterator(); it.increment(ec)) {
        const std::string name = it->path().filename().string();
        if (name.size() <= prefix.size() + suffix.size() || !name.starts_with(prefix) ||
            !name.ends_with(suffix)) {
            continue;
        }
        const char* begin = name.data() + prefix.size();
        const char* end = name.data() + name.size() - suffix.size();
        std::uint64_t segment = 0;
        const auto parsed = std::from_chars(begin, end, segment);
        if (parsed.ec == std::errc() && parsed.ptr == end && segment >= first) {
            out.push_back(segment);
        }
    }
    if (ec) {
        return Status::IoError("standby: cannot list the WAL archive " + archive_dir + ": " +
                               ec.message());
    }
    std::sort(out.begin(), out.end());
    return out;
}

std::string SegmentRanges(const std::vector<std::uint64_t>& segments) {
    std::string out;
    for (std::size_t i = 0; i < segments.size();) {
        std::size_t last = i;
        while (last + 1 < segments.size() && segments[last + 1] == segments[last] + 1) ++last;
        if (!out.empty()) out += ',';
        out += std::to_string(segments[i]);
        if (last != i) out += '-' + std::to_string(segments[last]);
        i = last + 1;
    }
    return out;
}

// ---- The marker ----------------------------------------------------------------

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

StatusOr<FollowEnd> FollowArchive(const StandbyConfig& config, StandbyControl* control,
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
    // Read again under the lock: another process may have promoted the volume
    // since, and what is locked is then no marker of it.
    if (auto held = ReadStandbyMarker(config.data_file); !held.ok()) return held.status();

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
    say("standby: following lineage " + LineageText(marker.value().lineage_id) + " in " +
        config.archive_dir + " from lsn " + std::to_string(replay.progress().applied_lsn) +
        ", segment " + std::to_string(replay.next_segment()));

    const std::uint64_t followed = marker.value().lineage_id;
    const auto status = [&](StandbyStatus::State state, const std::string& problem) {
        return StandbyStatus{state,
                             followed,
                             replay.progress().applied_lsn,
                             replay.progress().mark_time_us,
                             replay.superblock().wal_anchor(0).redo_start_lsn,
                             replay.next_segment(),
                             problem};
    };

    // The next segment copied under `incoming` and checked whole: true where
    // it is, false where it is to be waited for. Nothing of it is applied and
    // the log's directory is untouched, so a refusal can be asked again.
    const auto fetch = [&](std::uint64_t segment, const std::string& copy) -> StatusOr<bool> {
        const std::string archived =
            (fs::path(config.archive_dir) / ArchiveName(followed, segment)).string();
        auto arrived = SegmentArrived(archived, segment_size);
        if (!arrived.ok() || !arrived.value()) return arrived;
        // One an earlier look copied and refused.
        std::error_code gone;
        fs::remove(copy, gone);
        std::uint64_t size = 0;
        std::uint32_t crc = 0;
        if (Status s = CopyFileDurably(archived, copy, &size, &crc); !s.ok()) return s;
        auto log = open_log(incoming, segment);
        if (!log.ok()) return log.status().WithMessage(archived + ": " + log.status().message());
        if (Status s = replay.Check(*log.value()); !s.ok()) {
            return s.WithMessage(archived + ": " + s.message());
        }
        return true;
    };

    std::uint64_t announced = ~std::uint64_t{0};
    std::string problem;  // why the next segment is refused
    std::chrono::steady_clock::time_point retry_at{};
    // While promoting: what the archive held when it was asked, and the last of
    // it, so a primary that still archives cannot hold the promotion off.
    std::vector<std::uint64_t> asked_with;
    std::optional<std::uint64_t> last;
    for (;;) {
        const std::uint64_t segment = replay.next_segment();
        if (control != nullptr) {
            control->Say(status(last.has_value()   ? StandbyStatus::State::kPromoting
                                : problem.empty() ? StandbyStatus::State::kFollowing
                                                  : StandbyStatus::State::kHalted,
                                problem));
            auto ask = control->Look(0);
            if (!ask.ok()) return ask.status();
            if (ask.value() == StandbyControl::Ask::kStop) {
                if (Status s = publish(); !s.ok()) return s;
                return FollowEnd{false, status(StandbyStatus::State::kFollowing, problem), 0, {}};
            }
            if (ask.value() == StandbyControl::Ask::kPromote && !last.has_value()) {
                auto held = ArchivedSegments(config.archive_dir, followed, segment);
                if (!held.ok()) {
                    control->RefusePromotion(NotPromoted(held.status()));
                    continue;
                }
                asked_with = std::move(held.value());
                last = asked_with.empty() ? 0 : asked_with.back();
                say("standby: promotion asked for; the archive holds segments " +
                    (asked_with.empty() ? "none" : SegmentRanges(asked_with)) +
                    " not yet applied");
                continue;
            }
        }

        const std::string name = SegmentFileName(segment);
        const std::string copy = (fs::path(incoming) / name).string();
        const bool look = last.has_value() ? segment <= *last
                                           : std::chrono::steady_clock::now() >= retry_at;
        StatusOr<bool> ready = false;
        if (look) {
            ready = fetch(segment, copy);
            if (ready.ok()) {
                problem.clear();
            } else if (control == nullptr) {
                return ready.status();
            } else {
                if (problem != ready.status().message()) {
                    problem = ready.status().message();
                    say("standby: segment " + std::to_string(segment) +
                        " is refused and asked for again: " + problem);
                }
                retry_at = std::chrono::steady_clock::now() + kRefusedRetryMs;
            }
        }
        if (ready.ok() && ready.value()) {
            const std::string local = (fs::path(config.wal_dir) / name).string();
            if (::rename(copy.c_str(), local.c_str()) != 0) return Errno("name " + local);
            if (Status s = SyncDirectory(config.wal_dir); !s.ok()) return s;
            auto log = open_log(config.wal_dir, segment);
            if (!log.ok()) return log.status();
            if (Status s = replay.Apply(*log.value()); !s.ok()) return s;
            if (replay.restart_point_due()) {
                if (Status s = publish(); !s.ok()) return s;
                say("standby: applied to lsn " + std::to_string(replay.progress().applied_lsn) +
                    "; a restart begins at segment " +
                    std::to_string(replay.first_needed_segment()));
            }
            continue;
        }
        if (!last.has_value()) {
            if (control == nullptr) {
                if (Status s = publish(); !s.ok()) return s;
                return FollowEnd{false, status(StandbyStatus::State::kFollowing, {}), 0, {}};
            }
            if (problem.empty() && announced != segment) {
                announced = segment;
                say("standby: waiting for " + ArchiveName(followed, segment));
            }
            if (auto asked = control->Look(kArchivePollMs); !asked.ok()) return asked.status();
            continue;
        }

        // ---- The promotion -------------------------------------------------
        //
        // The log ends here: nothing further when it was asked, a gap, or a
        // segment that is damaged or foreign. **An archive that could not be
        // read is none of these**: what it holds is not known, and a
        // promotion cannot be taken back.
        if (!ready.ok() && ready.status().code() != StatusCode::kCorruption) {
            last.reset();
            control->RefusePromotion(NotPromoted(ready.status()));
            continue;
        }
        auto left = ArchivedSegments(config.archive_dir, followed, segment);
        // One that was there when asked and is gone: a mount that dropped away
        // leaves an empty directory, which lists as well as any.
        std::erase_if(asked_with, [&](std::uint64_t held) { return held < segment; });
        if (left.ok() && !std::includes(left.value().begin(), left.value().end(),
                                        asked_with.begin(), asked_with.end())) {
            left = Status::IoError("standby: segments " + SegmentRanges(asked_with) +
                                   " were in the WAL archive " + config.archive_dir +
                                   " when the promotion was asked for, and not all are now");
        }
        if (!left.ok()) {
            last.reset();
            control->RefusePromotion(NotPromoted(left.status()));
            continue;
        }
        if (problem.empty() && !left.value().empty()) {
            problem = "segment " + std::to_string(segment) + " is not in the archive whole";
        }
        FollowEnd end{true, status(StandbyStatus::State::kPromoting, problem), DrawLineageId(),
                      std::move(left.value())};
        if (Status s = replay.PublishPromotionPoint(end.lineage_id); !s.ok()) return s;
        if (Status s = RemoveSegmentsBelow(config.wal_dir, lowest, replay.first_needed_segment());
            !s.ok()) {
            return s;
        }
        end.at.restart_lsn = replay.superblock().wal_anchor(0).redo_start_lsn;
        fs::remove_all(incoming, ec);
        if (ec) return Status::IoError("standby: cannot remove " + incoming + ": " + ec.message());
        if (!control->Commit()) {
            end.promoted = false;  // a stop came first: a standby still
            return end;
        }
        if (Status s = EndStandby(config.data_file, marker.value()); !s.ok()) return s;
        say("standby: promoted at lsn " + std::to_string(end.at.applied_lsn) + ", lineage " +
            LineageText(end.lineage_id) + "; archived segments left: " +
            (end.left.empty() ? "none" : SegmentRanges(end.left)));
        return end;
    }
}

}  // namespace kds::server
