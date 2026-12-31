#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>

#include "kds/base/status.hpp"
#include "kds/server/restore.hpp"

// A warm standby over files (HA-AA-001-S1): a backup laid out as a restore
// lays one out, and then the primary's WAL archive followed, one sealed
// segment after another, by one thread (`server/standby_replay.hpp`). It
// opens no listener and answers nothing.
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
// segment whole stops the standby by name. None is skipped.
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

// Follows until `stop_fd` is readable, then publishes a restart point and
// returns OK; or returns what stopped it. `say` takes a line on each thing an
// operator would ask about. `stop_fd` -1: until the archive has no next
// segment, for a caller that drives it.
Status FollowArchive(const StandbyConfig& config, int stop_fd,
                     const std::function<void(const std::string&)>& say);

}  // namespace kds::server
