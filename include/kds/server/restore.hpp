#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "kds/base/status.hpp"
#include "kds/server/backup_manifest.hpp"
#include "kds/server/superblock.hpp"

namespace kds::storage {
class PageDevice;
}  // namespace kds::storage

// Restore, the offline half (BR, `instructions/v3.0.0/workorder-br-backup-restore.md`,
// `br-s0-census.md` §2). Everything here runs against a volume no instance
// has open: it lays a backup out and marks the restore owed, and the mount
// does the rest - restore is mount recovery (BR-R1), so there is no second
// redo here.
namespace kds::server {

// **Every page a backup carries is checked by its own CRC32C** (BR): the
// copied file is walked against its own maps, and every page they call
// allocated - and every system page - must carry the checksum it was
// written with, unless it is headerless (Waystone directory interiors carry
// none) or all zeros (allocated, never written). A failure names the pages:
// path B's copy is fenced against the engine's own writes, so a failing page
// there is damage on the source or the target; a snapshot (path D) that did
// not freeze its filesystem can hold a torn page, found here rather than by
// the restore's mount or the first read of it.
struct DataFileCheck {
    std::uint64_t pages_checked = 0;  // written pages whose checksum was verified
    // ED-S2 (B9b): pages that failed their checksum and were passed because
    // the backup's log rebuilds each whole, ascending.
    std::vector<PageId> torn_pages;
    // The highest `page_lsn` a whole page of a logged class carries, and that
    // page: what says a data file is newer than a log's end.
    std::uint64_t newest_page_lsn = 0;
    PageId newest_page = 0;
};
// Read-only: a backup on read-only media is checked, never written.
// `whole_in_log` (ED-S2, B9b): the page ids a whole-page record of the
// backup's own log rebuilds, ascending (`VerifyBackupLog`'s). A page that
// fails its checksum passes when named there and is listed in
// `torn_pages`; a map page never passes - the maps are unlogged.
Status VerifyDataFilePages(const std::string& data_file, DataFileCheck* out = nullptr,
                           const std::vector<PageId>* whole_in_log = nullptr);

// That `data_file`, whose walk gave `pages`, is one the backup's log recovers
// to its stop (backup.md B9c): the manifest's volume, no older than the
// backup's start, and with no page stamped at or past the stop.
// `--verify-backup`'s; the layout asks the same, with the target's end of the
// log for the stop.
Status CheckDataFileIsTheBackups(const std::string& data_file, const BackupManifest& manifest,
                                 const DataFileCheck& pages);

// ED-R2: after the restore's mount, every page the layout passed torn must
// read whole from `data_file`; one that does not is `Corruption`, naming it.
Status CheckTornPagesHealed(const std::string& data_file, const std::vector<PageId>& pages);

// **What a restored volume cannot trust, made unreachable** (BR-S8). The
// copy holds every page as of some instant of the window; redo brings the
// logged ones to the stop, and nothing brings the unlogged ones anywhere -
// Waystone pages (invariant 8 makes them advisory). Two halves:
//
// `ForgetUnwrittenPages` (restore.cpp, `PrepareRestoredVolume`'s second
// step) - offline, on the laid-out data file: the check above, and then
// every user page the copied maps call allocated whose bytes are all zero
// (or past the file's end) is given back - nothing is written unless every
// page passed. A logged one is recreated by its record, which re-sets the
// bit (`CreateAt`); an unlogged one was never written and would stay
// allocated and unreadable for good. Headerless pages are left:
// their zeros are an empty directory.
//
// `DiscardAdvisoryState` - at every mount, after recovery: every pattern's
// Waystone root is replaced - by a fresh empty directory for a pattern opted
// in while `waystone_recording` is on, by none otherwise
// (`Catalog::RenewPatternDirectories`, CF-S1b), so no unlogged directory can
// reach a page the first half gave back, nor - after a crash - a child whose
// allocation bit never reached the device. The renewal's walk sets the instance's opted count (CF-S1c), which
// the mount's log line reads.

}  // namespace kds::server

namespace kds::catalog {
class Catalog;
}  // namespace kds::catalog
namespace kds::storage {
class DevicePageStore;
}  // namespace kds::storage

namespace kds::server {

// **The stale directories' pages, taken back** (DV-S2, DV-Q4 (a),
// `instructions/v3.5.0/workorder-dv-unreachable-page-reclaim.md`). Before the
// renewal, every directory a pattern row names is walked; at that point no
// live root names any Waystone page - every directory is about to be
// replaced and nothing has recorded since the mount began - so:
//
// - a **trail page** is freed if it is allocated and still reads
//   `kWaystone`: a logged page is never of that class, so an id a crash gave
//   to a logged page is passed by, and an id that is free is passed by;
// - an **interior page** is taken for a fresh root if it is allocated and
//   headerless - no other class is headerless - and is walked through only
//   then; one no row needs is left allocated and counted (`dir_pages_left`):
//   a headerless id is never freed (`DevicePageStore::FreePage`).
//
// A link that passes neither check is not followed. Each page is taken
// once, however many rows name it. `store` null takes nothing back: the
// renewal alone, for a store that is not a device's (the catalog-level
// cells).
struct AdvisoryDiscard {
    std::uint64_t trail_pages_freed = 0;
    std::uint64_t dir_pages_reused = 0;
    std::uint64_t dir_pages_left = 0;  // taken and not needed, or not formatted
};

Status DiscardAdvisoryState(catalog::Catalog& catalog, bool waystone_recording,
                            storage::DevicePageStore* store = nullptr,
                            AdvisoryDiscard* out = nullptr);

// A backup's window: where its replay starts and the stop it must reach.
// **A backup another build wrote is refused, not read** (BR-R7, backup.md
// B9): `Unsupported`, naming the build and the superblock, page and segment
// sizes the manifest carries and the superblock this build reads. Asked
// before anything of the backup is opened, by the restore's layout and by a
// backup's check alike - so a backup of an older superblock is refused as
// that, and never for a key its manifest could not have carried.
Status CheckBackupBuild(const BackupManifest& manifest);

struct RestoreWindow {
    std::uint64_t start_lsn = 0;
    std::uint64_t stop_lsn = 0;
    std::uint64_t backup_id = 0;
};

// Marks the restore of `window` owed in page 0 of `device` - a data file no
// store has open - with a fresh lineage id (BR-R10), and syncs it: anchor
// slot 0 becomes `{start, start, stop, segment(start)}`, so the next mount
// starts at the backup's start, never at the copied anchor (BR-R4), and does
// not open short of the stop (BR-R2). Refuses a window whose start is not
// below its stop and backup id 0, before the device is read, and a page 0
// that is not a whole superblock of this build's version. Returns the new
// lineage id through `lineage` when non-null.
Status MarkRestoreOwedOn(storage::PageDevice& device, const RestoreWindow& window,
                         std::uint64_t* lineage = nullptr);
// A copied data file made a restore's volume: the restore marked owed
// **first** (`MarkRestoreOwedOn`), so a crash at any later point of the
// layout leaves a volume that refuses to open short of the stop rather than
// one that mounts from the copied anchor (BR-R4); then
// `ForgetUnwrittenPages`. `LayOutRestore`'s and the simulation's one path.
Status PrepareRestoredVolume(storage::PageDevice& device, const RestoreWindow& window,
                             std::uint64_t* lineage = nullptr,
                             const std::vector<PageId>* whole_in_log = nullptr,
                             DataFileCheck* pages = nullptr);

// The backup's log, checked record by record: its segments decode - every
// record's CRC32C - from its start LSN to at least its stop LSN (BR-R8).
// With `whole_in_log`, also the ids of every page a whole-page record in
// `[start, stop)` rebuilds - FULL_PAGE_IMAGE, PACKED_PAGE_IMAGE, each page of
// a BTREE_SPLIT, PAGE_INIT: redo's heals (`wal/redo.cpp`) - ascending.
Status VerifyBackupLog(const std::string& backup_dir, const BackupManifest& manifest,
                       std::vector<PageId>* whole_in_log = nullptr);

// What to restore, and onto what.
struct RestoreRequest {
    std::string backup_dir;      // a directory with a manifest
    std::string data_file;       // the new volume's data file (must not exist)
    std::string wal_dir;         // its log directory (absent or empty)
    // Path D: the snapshot's data file, since the backup carries none. Empty
    // for path B, whose data file is the backup's own.
    std::string data_file_from;
    // PITR (BR-S7, BR-Q5 (b)): replay past the stop through the WAL archive
    // to the first record at or past `target_lsn` (refused below the stop),
    // or through every archived segment (`target_latest`), refused where one
    // is missing below another the archive holds. Neither: the backup's own
    // stop.
    std::string archive_dir;
    std::uint64_t target_lsn = 0;
    bool target_latest = false;
    // Recovery to a time (ED-S1, `backup.md` B14a): Unix microseconds. The
    // restore reads every archived segment, then cuts at the
    // `CHECKPOINT_BEGIN` of the last checkpoint run whose `CHECKPOINT_END`
    // carries a time at or before this one, scanning in log order and
    // stopping at the first later mark. Refused where that begin is below
    // the stop, or where no mark resolves it. At most one of the three
    // targets is named.
    std::uint64_t target_time_us = 0;
    // ED-S3 (B16): the incrementals laid over `backup_dir`'s full backup,
    // oldest first, every member of the chain named; empty for one backup.
    std::vector<std::string> incremental_dirs;
};

struct RestoreLayout {
    std::uint64_t backup_id = 0;
    std::uint64_t start_lsn = 0;
    std::uint64_t stop_lsn = 0;
    std::uint64_t cut_lsn = 0;       // 0 when the log was not cut
    std::uint64_t mark_time_us = 0;  // a time target's resolving mark, else 0
    // A time target with no mark later than it in the log: nothing shows that
    // the log reached the time asked. The sentence the caller prints and logs
    // - the time, the point reached, the gap; empty otherwise.
    std::string time_notice;
    // ED-S2: pages laid out torn because the backup's log rebuilds them; the
    // caller checks them whole after the mount (`CheckTornPagesHealed`).
    std::vector<PageId> torn_pages;
    std::uint64_t last_segment = 0;  // the last segment laid out
    std::uint64_t lineage_id = 0;    // the restored volume's fresh lineage
};

// Lays a backup out as a new volume and marks its restore owed (BR-S6): the
// manifest is checked (an unknown format or another build's superblock is
// refused, BR-R7) and every file verified against it (a missing, short or
// corrupt one is refused by name, BR-R8); the target must hold nothing but
// what a restore cut short left there, which is cleared; the data file is
// copied, durably, as `<data_file>.restoring`, and `PrepareRestoredVolume`
// run on the copy; then the segments `[start, stop]` are copied, durably;
// for a target past the stop the archive's segments under the backup's
// lineage follow, and the log is cut at the first record at or past the
// target. **The data file takes its name last**, so a layout cut short
// leaves no volume that mounts. The next mount recovers, refuses to open short of the
// stop, and takes the fresh lineage (BR-R10). Nothing here replays.
Status LayOutRestore(const RestoreRequest& request, RestoreLayout* out = nullptr);

// A start's question before it opens `data_file`, or makes a fresh volume
// where there is none: refused, naming it, where that file does not exist
// and one of `LayOutRestore`'s temporary names for it does `[quiet-wrong]`.
Status RefuseUnfinishedRestore(const std::string& data_file);

// `--restore-target-time`'s spelling, to Unix microseconds: a UTC
// `YYYY-MM-DDTHH:MM:SS[.f..f]Z` (up to six fraction digits) or a whole
// number of Unix seconds. Anything else is InvalidArgument.
StatusOr<std::uint64_t> ParseTargetTime(std::string_view text);
// The same spelling back, to the microsecond.
std::string FormatTargetTime(std::uint64_t us);

}  // namespace kds::server
