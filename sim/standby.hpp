#pragma once

// sim/standby.hpp — a warm standby over crashable devices (HA-AA-001-S1).
//
// `server::StandbyReplay` driven as `server/standby.cpp` drives it, with the
// archive and the standby's log directory held as bytes and its data file a
// `MemoryPageDevice`: laid out from a backup of a `SimInstance`, fed the
// sealed segments that instance archived, crashed at chosen device
// operations and opened again.
//
// The verdict is the order's R5 and H1: whatever crashed it, the standby's
// pages are the ones a mount's own analysis and redo make of the same backup
// and the same log, and a server booted on them answers what a crash mount
// of that log answers.

#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "kds/base/status.hpp"
#include "kds/server/standby_replay.hpp"
#include "sim/instance.hpp"

namespace kds::sim {

class SimStandby {
public:
    static StatusOr<std::unique_ptr<SimStandby>> LayOut(const SimInstanceOptions& options,
                                                        const SimBackupImage& image);

    // Opens, replays the local log and publishes: a start of the process.
    Status Start();
    // Follows `archive` to the first segment it lacks.
    Status Follow(const std::map<std::uint64_t, std::vector<std::byte>>& archive);
    Status Run(const std::map<std::uint64_t, std::vector<std::byte>>& archive) {
        if (Status s = Start(); !s.ok()) return s;
        return Follow(archive);
    }
    // Drops the process: what it held in memory is gone, the devices stay.
    void Drop() { replay_.reset(); }

    // A second standby over copies of what the devices hold, not started.
    StatusOr<std::unique_ptr<SimStandby>> Copy() const;

    // A promotion as `FollowArchive` ends one: the last restart point, under
    // `kPromotedLineage`, and the process dropped. The marker's removal is the
    // caller's going on to `Unbooted`.
    static constexpr std::uint64_t kPromotedLineage = 0x5eed;
    Status EndFollowing();
    // The server's half: an instance over copies of the volume and its log,
    // which its own `Reboot` mounts.
    StatusOr<std::unique_ptr<SimInstance>> Unbooted() const;

    server::StandbyReplay& replay() { return *replay_; }
    storage::MemoryPageDevice& device() { return *device_; }
    std::map<std::uint64_t, std::vector<std::byte>>& local() { return local_; }

private:
    SimStandby() = default;
    Status Publish();

    SimInstanceOptions options_;
    std::unique_ptr<storage::MemoryPageDevice> device_;
    std::map<std::uint64_t, std::vector<std::byte>> local_;  // the log directory
    std::unique_ptr<server::StandbyReplay> replay_;
};

struct StandbyVerdict {
    std::uint64_t segments = 0;        // followed past the backup
    std::uint64_t restart_points = 0;  // of the uncrashed run
    std::uint64_t operations = 0;      // page writes and syncs of that run
    std::uint64_t crashes = 0;
    std::uint64_t tears = 0;           // of them, that left a page torn
    std::uint64_t tears_refused = 0;   // of those, page 0's or a map page's
    std::uint64_t promotion_operations = 0;  // both devices', to a mounted server
    std::uint64_t promotions_crashed = 0;
    std::uint64_t promotion_tears = 0;
    std::uint64_t promotion_tears_refused = 0;  // of a page no record rebuilds
};

// The whole check, over `archive`'s segments: an uncrashed standby, then one
// crashed at each of `crashes` operations drawn from `seed` (0: at every one),
// each compared page by page with the mount's redo; then the uncrashed one
// promoted beside a crash mount, `queries` answered alike by both; then the
// promotion crashed, at as many of its operations or at every one, and gone on
// with - the standby before its last point is durable, the server's start after
// it - to those same answers (S3, R3 and R5). An error is the finding.
StatusOr<StandbyVerdict> CheckStandby(
    const SimInstanceOptions& options, const SimBackupImage& image,
    const std::map<std::uint64_t, std::vector<std::byte>>& archive,
    const std::vector<std::string>& queries, std::uint64_t seed, std::uint64_t crashes);

}  // namespace kds::sim
