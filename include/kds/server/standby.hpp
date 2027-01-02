#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "kds/base/status.hpp"
#include "kds/server/restore.hpp"

// A warm standby over files (HA-AA-001-S1): a backup laid out as a restore
// lays one out, and then the primary's WAL archive followed, one sealed
// segment after another, by one thread (`server/standby_replay.hpp`). What it
// answers a client is `server/standby_endpoint.hpp`'s, from what the follower
// says of itself in `StandbyControl`: no statement reads a page.
//
// ---- The marker ------------------------------------------------------------
//
// `<data_file>.standby` says that a volume is a standby's `[quiet-wrong]`: its
// pages hold undecided writes, and a server started on it would undo them,
// append to a log that is the primary's, and never follow again. So it is
// durable before the layout writes a byte, `Expeditor::Open` refuses a data
// file that has one, and following is refused without one. It holds its state
// - `laying-out`, then `following` - and the lineage followed: page 0 carries
// the fresh lineage the layout drew, so nothing this volume ever archives can
// take a name of the primary's. The follower holds the marker's `flock` while
// it runs; a second one is refused.
//
// ---- One segment ------------------------------------------------------------
//
// `<archive>/kds-<lineage>-<segment>.log` is copied under `<wal_dir>/incoming`,
// checked whole there, renamed into the log's directory, which is synced, and
// only then applied - so no page can carry a record the local log lacks, and a
// refused file never enters it. An absent or short file is waited for: an
// archive command may still be writing it. Anything else that is not the next
// segment whole halts the standby by name, and is asked for again. None is
// skipped.
namespace kds::server {

struct StandbyMarker {
    bool following = false;  // false: the layout did not finish
    std::uint64_t backup_id = 0;
    std::uint64_t lineage_id = 0;  // the primary's, whose archive is followed
};

std::string StandbyMarkerPath(const std::string& data_file);
// `NotFound` where there is none; `Corruption` where it does not parse.
StatusOr<StandbyMarker> ReadStandbyMarker(const std::string& data_file);
// OK where `data_file` has no marker; else the refusal an ordinary start gives.
Status RefuseStandbyVolume(const std::string& data_file);

struct StandbyConfig {
    std::string data_file;
    std::string wal_dir;
    std::string archive_dir;
    std::size_t buffer_pool_frames = 0;
};

// Lays `layout`'s backup out as `config`'s volume, marked. The target must
// hold nothing, a marker included; a layout that is refused leaves nothing.
Status LayOutStandby(const RestoreRequest& layout, const StandbyConfig& config,
                     RestoreLayout* out = nullptr);

// What a standby says of itself, copied out under `StandbyControl`'s latch.
struct StandbyStatus {
    enum class State : std::uint8_t {
        kLayingOut,  // the backup, or the replay of the local log before following
        kFollowing,
        kHalted,     // the archive holds the next segment and it is refused
        kPromoting,
    };
    State state = State::kLayingOut;
    std::uint64_t lineage_id = 0;  // the primary's
    std::uint64_t applied_lsn = 0;
    std::uint64_t mark_time_us = 0;  // the last CHECKPOINT_END applied; 0: none yet
    std::uint64_t restart_lsn = 0;
    std::uint64_t next_segment = 0;
    std::string problem;  // under `kHalted`: why
};
const char* StandbyStateName(StandbyStatus::State state) noexcept;

// How following ended without an error.
struct FollowEnd {
    bool promoted = false;  // else stopped, and it resumes from its restart point
    StandbyStatus at;       // `problem`: what ended a promotion's log short
    std::uint64_t lineage_id = 0;             // the promoted volume's
    std::vector<std::uint64_t> left;          // archived segments not applied
};

// The two threads' one meeting point: the follower's state for whoever asks,
// and the one thing asked of the follower. Latched whole; the follower takes
// it between segments and while it waits.
class StandbyControl {
public:
    enum class Ask : std::uint8_t { kNone, kPromote, kStop };

    // `stop_fd`: a descriptor that asks for a stop by being readable
    // (`stop_signal.hpp`), or -1.
    static StatusOr<std::unique_ptr<StandbyControl>> Create(int stop_fd = -1);
    ~StandbyControl();
    StandbyControl(const StandbyControl&) = delete;
    StandbyControl& operator=(const StandbyControl&) = delete;

    // ---- The asking side ------------------------------------------------
    StandbyStatus status() const;
    // False where a promotion or a stop is under way already.
    bool AskPromote();
    // False once a promotion passed `Commit`: the process is a server's then.
    bool AskStop();
    // The answer to the promotion asked for, once; null until there is one.
    std::optional<StatusOr<FollowEnd>> TakeAnswer();
    // Readable once `Answer` was called.
    int answer_fd() const noexcept { return answer_fd_; }

    // ---- The follower's side --------------------------------------------
    void Say(StandbyStatus status);
    // What is asked now, after waiting `timeout_ms` at most for something.
    StatusOr<Ask> Look(int timeout_ms);
    // Refuses the promotion asked for and goes on following.
    void RefusePromotion(Status why);
    // Before the marker goes: false where a stop came first.
    bool Commit();
    // The promotion's end, by whoever learns it: a server that listens, or
    // what kept one from it.
    void Answer(StatusOr<FollowEnd> answer);

private:
    StandbyControl(int stop_fd, int asked_fd, int answer_fd) noexcept
        : stop_fd_(stop_fd), asked_fd_(asked_fd), answer_fd_(answer_fd) {}

    const int stop_fd_;
    const int asked_fd_;
    const int answer_fd_;
    mutable std::mutex mu_;
    StandbyStatus status_;
    Ask ask_ = Ask::kNone;
    bool committed_ = false;
    std::optional<StatusOr<FollowEnd>> answer_;
};

// The archive's segments of `lineage` from `first` on, ascending, whole or
// not. `IoError` where the archive cannot be read, its absence included.
StatusOr<std::vector<std::uint64_t>> ArchivedSegments(const std::string& archive_dir,
                                                      std::uint64_t lineage, std::uint64_t first);
// `12-14,17`; empty for none.
std::string SegmentRanges(const std::vector<std::uint64_t>& segments);

// Follows until `control` asks for a stop, which publishes a restart point, or
// for a promotion, which leaves the volume an ordinary server's to mount.
// Returns an error only for what this process cannot go on from; a segment
// that is refused halts and is asked for again. `say` takes a line on each
// thing an operator would ask about. With no `control`: until the archive has
// no next segment, or refuses one.
StatusOr<FollowEnd> FollowArchive(const StandbyConfig& config, StandbyControl* control,
                                  const std::function<void(const std::string&)>& say);

}  // namespace kds::server
