#include "kds/server/restore.hpp"

#include <algorithm>
#include <array>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <unordered_set>
#include <vector>

#include <fcntl.h>
#include <unistd.h>

#include "kds/catalog/catalog.hpp"
#include "kds/stats/waystone_dir.hpp"
#include "kds/storage/device_page_store.hpp"
#include "kds/server/backup_chain.hpp"
#include "kds/server/backup_manifest.hpp"
#include "kds/server/standby.hpp"
#include "kds/server/wal_archive.hpp"
#include "kds/storage/file_page_device.hpp"
#include "kds/storage/free_map.hpp"
#include "kds/storage/page_header.hpp"
#include "kds/wal/file_log_device.hpp"
#include "kds/wal/log_device.hpp"
#include "kds/wal/log_scanner.hpp"
#include "kds/wal/payload.hpp"

namespace kds::server {

namespace {

// Refused before the device is read.
Status CheckWindow(const RestoreWindow& window) {
    if (window.start_lsn == 0 || window.start_lsn >= window.stop_lsn) {
        return Status::InvalidArgument("restore: start lsn " + std::to_string(window.start_lsn) +
                                       " is not a start below stop lsn " +
                                       std::to_string(window.stop_lsn));
    }
    if (window.backup_id == 0) {
        return Status::InvalidArgument("restore: backup id 0 names no backup");
    }
    return Status::OK();
}

}  // namespace

Status MarkRestoreOwedOn(storage::PageDevice& device, const RestoreWindow& window,
                         std::uint64_t* lineage) {
    if (Status s = CheckWindow(window); !s.ok()) return s;
    alignas(8) std::array<std::byte, kPageSize> page{};
    const std::span<std::byte, kPageSize> bytes(page);
    if (Status s = device.ReadPage(kSuperBlockPageId, bytes); !s.ok()) return s;
    if (Status s = storage::VerifyPageChecksum(bytes); !s.ok()) {
        return Status::Corruption("page 0 is not a whole superblock: " + s.message());
    }
    auto decoded = SuperBlock::Decode(bytes);
    if (!decoded.ok()) return decoded.status();
    SuperBlock superblock = decoded.value();
    const std::uint64_t fresh = DrawLineageId();
    superblock.SetRestoreBackupId(window.backup_id);
    superblock.SetLineageId(fresh);
    // **Slot 0 too** (census §3 item 3): every reader of the image's anchor -
    // the mount's, the checkpoint anchor's warm-up, a peer's copy - sees the
    // backup's start, never the copied one, and the slot's durable point
    // carries the stop into analysis's check whoever reads it.
    if (Status s = superblock.SetWalAnchor(
            0, {/*checkpoint_lsn=*/window.start_lsn, window.start_lsn, window.stop_lsn,
                window.start_lsn / wal::kDefaultSegmentSize});
        !s.ok()) {
        return s;
    }
    superblock.Encode(bytes);
    storage::StampPageChecksum(bytes);
    if (Status s = device.WritePage(kSuperBlockPageId, bytes); !s.ok()) return s;
    if (Status s = device.Sync(); !s.ok()) return s;
    if (lineage != nullptr) *lineage = fresh;
    return Status::OK();
}

namespace {

namespace fs = std::filesystem;

bool EmptyOrAbsent(const fs::path& p) {
    std::error_code ec;
    if (!fs::exists(p, ec)) return true;
    return fs::is_directory(p, ec) && fs::is_empty(p, ec);
}

// The data file's name until the restore is whole (`LayOutRestore`).
std::string PreparingName(const std::string& data_file) { return data_file + ".restoring"; }

// The file that says a log directory holds a restore's unfinished layout and
// nothing else, named for the lineage that restore drew into its data file:
// what lets the restore, run again, clear a directory it did not find empty,
// and only that one. No log device takes the name for a segment.
constexpr char kLayoutMark[] = "restoring-";
std::string LayoutMarkPath(const std::string& wal_dir, std::uint64_t lineage) {
    return (fs::path(wal_dir) / (kLayoutMark + std::to_string(lineage))).string();
}

// Removes what an unfinished layout holds: the log directory's files - the
// mark last, so a clearing cut short can be run again - and then the data
// file under its temporary names.
void ClearLayout(const std::string& preparing, const std::string& wal_dir) {
    std::error_code ec, ignored;
    std::vector<fs::path> files, marks;
    for (fs::directory_iterator it(wal_dir, ec); !ec && it != fs::directory_iterator();
         it.increment(ec)) {
        const bool mark = it->path().filename().string().starts_with(kLayoutMark);
        (mark ? marks : files).push_back(it->path());
    }
    for (const fs::path& file : files) fs::remove_all(file, ignored);
    for (const fs::path& mark : marks) fs::remove(mark, ignored);
    fs::remove(preparing + ".tmp", ignored);  // `CopyFileDurably`'s
    fs::remove(preparing, ignored);
}

// Cuts the log in `wal_dir` at `cut`: the segment holding it keeps its bytes
// below `cut` and zeros from it on, synced, and every later segment is
// removed. A scan of the result ends exactly at `cut` (a zeroed tail is the
// unsealed end of a stream, `log_scanner.hpp`).
Status CutLogAt(const std::string& wal_dir, wal::Lsn cut, std::uint64_t segment_size,
                std::uint64_t last_segment) {
    const std::uint64_t segment = cut / segment_size;
    const std::string path = (fs::path(wal_dir) / SegmentFileName(segment)).string();
    const int fd = ::open(path.c_str(), O_WRONLY | O_CLOEXEC);
    if (fd < 0) return Status::IoError("restore: open " + path + ": " + std::strerror(errno));
    std::vector<std::byte> zeros(1 << 20);
    Status status;
    for (std::uint64_t at = cut % segment_size; at < segment_size && status.ok();) {
        const std::size_t n = static_cast<std::size_t>(
            std::min<std::uint64_t>(zeros.size(), segment_size - at));
        status = PwriteAll(fd, zeros.data(), n, at, "restore: zero " + path);
        at += n;
    }
    if (status.ok() && ::fsync(fd) != 0) {
        status = Status::IoError("restore: fsync " + path + ": " + std::strerror(errno));
    }
    ::close(fd);
    if (!status.ok()) return status;
    for (std::uint64_t later = segment + 1; later <= last_segment; ++later) {
        std::error_code ec;
        fs::remove(fs::path(wal_dir) / SegmentFileName(later), ec);
        if (ec) return Status::IoError("restore: remove segment " + std::to_string(later) + ": " +
                                       ec.message());
    }
    return SyncDirectory(wal_dir);
}

}  // namespace

namespace {

using PageBytes = std::array<std::byte, kPageSize>;

bool AllZero(const PageBytes& p) {
    return std::all_of(p.begin(), p.end(), [](std::byte b) { return b == std::byte{0}; });
}

// One read of a copied data file, page by page, against its own maps (BR,
// `restore.hpp`): every page those maps call allocated - and every system
// page below the first user id - must carry the checksum it was written
// with, unless it is headerless (no checksum to carry) or all zeros (never
// written). With `forget`, every all-zero allocated user page is also given
// back; its map pages are rewritten only once the whole file has passed.
Status WalkDataFile(storage::PageDevice& device, bool forget, DataFileCheck* out,
                    const std::vector<PageId>* whole_in_log) {
    const std::uint32_t capacity = device.page_capacity();
    DataFileCheck check;
    std::vector<std::pair<PageId, PageBytes>> rewritten_maps;
    std::vector<PageId> failed;
    PageBytes map{}, headerless{}, page{};
    const auto verify = [&](PageId id) -> Status {
        if (Status s = device.ReadPage(id, page); !s.ok()) return s;
        if (AllZero(page)) return Status::OK();
        ++check.pages_checked;
        if (!storage::VerifyPageChecksum(page).ok()) {
            // ED-S2 (B9b): torn, but the backup's log lays it whole again.
            const bool healable = whole_in_log != nullptr &&
                                  std::binary_search(whole_in_log->begin(), whole_in_log->end(), id);
            (healable ? check.torn_pages : failed).push_back(id);
        } else if (const wal::Lsn lsn = storage::GetPageLsn(page);
                   lsn > check.newest_page_lsn &&
                   storage::IsLoggedPageType(storage::RawPageType(page))) {
            check.newest_page_lsn = lsn;
            check.newest_page = id;
        }
        return Status::OK();
    };
    for (std::uint32_t region = 0; storage::FreeMapRegionBase(region) < capacity; ++region) {
        const PageId base = storage::FreeMapRegionBase(region);
        const PageId map_id = storage::FreeMapPageIdFor(base);
        if (map_id >= capacity) break;
        if (Status s = device.ReadPage(map_id, map); !s.ok()) return s;
        if (AllZero(map)) continue;  // a region whose map was never written: nothing allocated
        ++check.pages_checked;
        if (Status s = storage::ValidateFreeMapPage(map); !s.ok()) {
            failed.push_back(map_id);
            continue;  // its bits cannot be trusted; the page is named below
        }
        const PageId headerless_id = storage::HeaderlessMapPageIdFor(base);
        headerless.fill(std::byte{0});
        if (headerless_id < capacity) {
            if (Status s = device.ReadPage(headerless_id, headerless); !s.ok()) return s;
        }
        const bool has_headerless = !AllZero(headerless);
        if (has_headerless) {
            ++check.pages_checked;
            if (!storage::ValidateFreeMapPage(headerless, PageType::kHeaderlessMap).ok()) {
                failed.push_back(headerless_id);
                continue;
            }
        }
        bool changed = false;
        for (std::uint32_t index = 0; index < storage::kFreeMapBitsPerPage; ++index) {
            const PageId id = base + index;
            if (storage::IsMapPageId(id)) continue;
            const bool system = id < server::kFirstUserPageId;
            if (!system && !storage::FreeMapIsAllocated(map, index)) continue;
            if (has_headerless && storage::FreeMapIsAllocated(headerless, index)) continue;
            // Past the copy's end, or zeros: never written into the copy.
            bool unwritten = id >= capacity;
            if (!unwritten) {
                if (Status s = verify(id); !s.ok()) return s;
                unwritten = AllZero(page);
            }
            if (!system && forget && unwritten) {
                storage::FreeMapRelease(map, index);
                changed = true;
            }
        }
        if (changed) {
            storage::StampPageChecksum(map);
            rewritten_maps.emplace_back(map_id, map);
        }
    }
    if (!failed.empty()) {
        std::string ids;
        for (std::size_t i = 0; i < failed.size() && i < 16; ++i) {
            ids += (i == 0 ? "" : ", ") + std::to_string(failed[i]);
        }
        if (failed.size() > 16) ids += ", ...";
        return Status::Corruption(
            "data file: " + std::to_string(failed.size()) + " of " +
            std::to_string(check.pages_checked) + " written page(s) fail their checksum (page " +
            ids + "); the copy is torn or damaged and is no backup");
    }
    for (const auto& [map_id, bytes] : rewritten_maps) {
        if (Status s = device.WritePage(map_id, bytes); !s.ok()) return s;
    }
    if (!rewritten_maps.empty()) {
        if (Status s = device.Sync(); !s.ok()) return s;
    }
    std::sort(check.torn_pages.begin(), check.torn_pages.end());
    if (out != nullptr) *out = std::move(check);
    return Status::OK();
}

// restore.hpp's first half of "what a restored volume cannot trust".
Status ForgetUnwrittenPages(storage::PageDevice& device, const std::vector<PageId>* whole_in_log,
                            DataFileCheck* pages) {
    return WalkDataFile(device, /*forget=*/true, pages, whole_in_log);
}

// A data file read and nothing else: `O_RDONLY`, so a backup on read-only
// media can be checked, and every write refused.
class ReadOnlyPageFile final : public storage::PageDevice {
public:
    static StatusOr<std::unique_ptr<ReadOnlyPageFile>> Open(const std::string& path) {
        const int fd = ::open(path.c_str(), O_RDONLY | O_CLOEXEC);
        if (fd < 0) return Status::IoError("open " + path + ": " + std::strerror(errno));
        const ::off_t size = ::lseek(fd, 0, SEEK_END);
        if (size < 0) {
            ::close(fd);
            return Status::IoError("size of " + path + ": " + std::strerror(errno));
        }
        return std::unique_ptr<ReadOnlyPageFile>(
            new ReadOnlyPageFile(fd, static_cast<std::uint32_t>(size / kPageSize)));
    }
    ~ReadOnlyPageFile() override { ::close(fd_); }
    std::uint32_t page_capacity() const noexcept override { return pages_; }
    Status ReadPage(PageId id, std::span<std::byte, kPageSize> out) override {
        if (id >= pages_) return Status::OutOfRange("page " + std::to_string(id));
        std::size_t done = 0;
        while (done < kPageSize) {
            const ::ssize_t n = ::pread(fd_, out.data() + done, kPageSize - done,
                                        static_cast<::off_t>(id) * kPageSize + done);
            if (n < 0 && errno == EINTR) continue;
            if (n <= 0) return Status::IoError("read page " + std::to_string(id));
            done += static_cast<std::size_t>(n);
        }
        return Status::OK();
    }
    Status WritePage(PageId, std::span<const std::byte, kPageSize>) override { return Refused(); }
    Status EnsureCapacity(std::uint32_t) override { return Refused(); }
    Status Sync() override { return Refused(); }

private:
    ReadOnlyPageFile(int fd, std::uint32_t pages) : fd_(fd), pages_(pages) {}
    static Status Refused() { return Status::Unsupported("a data file opened to read (byte 0)"); }
    int fd_;
    std::uint32_t pages_;
};

}  // namespace

Status VerifyDataFilePages(const std::string& data_file, DataFileCheck* out,
                           const std::vector<PageId>* whole_in_log) {
    auto device = ReadOnlyPageFile::Open(data_file);
    if (!device.ok()) return device.status();
    if (Status s = WalkDataFile(*device.value(), /*forget=*/false, out, whole_in_log); !s.ok()) {
        return s.WithMessage(data_file + ": " + s.message());
    }
    return Status::OK();
}

Status CheckTornPagesHealed(const std::string& data_file, const std::vector<PageId>& pages) {
    if (pages.empty()) return Status::OK();
    auto device = ReadOnlyPageFile::Open(data_file);
    if (!device.ok()) return device.status();
    PageBytes page{};
    for (const PageId id : pages) {
        if (Status s = device.value()->ReadPage(id, page); !s.ok()) return s;
        if (!storage::VerifyPageChecksum(page).ok()) {
            return Status::Corruption(
                "restore: page " + std::to_string(id) +
                " was laid out torn because the backup's log rebuilds it whole, and the "
                "restore's recovery did not; the restored volume is not served (ED-R2)");
        }
    }
    return Status::OK();
}

Status CheckBackupBuild(const BackupManifest& manifest) {
    if (manifest.superblock_version != kSuperBlockVersion || manifest.page_size != kPageSize ||
        manifest.segment_size != wal::kDefaultSegmentSize) {
        return Status::Unsupported(
            "backup " + std::to_string(manifest.backup_id) + " was written by " +
            manifest.engine + " (superblock " + std::to_string(manifest.superblock_version) +
            ", page " + std::to_string(manifest.page_size) + ", segment " +
            std::to_string(manifest.segment_size) + "); this build reads superblock " +
            std::to_string(kSuperBlockVersion) + " only");
    }
    return Status::OK();
}

Status VerifyBackupLog(const std::string& backup_dir, const BackupManifest& manifest,
                       std::vector<PageId>* whole_in_log) {
    // Every record of the window decodes - its CRC32C included - from the
    // start to the stop: a scan ends at the first record that does not.
    // Read-only: a backup on read-only media is scanned, never written.
    //
    // **Under the manifest's identity**: the backup's segments carry their
    // volume's, and there is no page 0 here to read it from.
    if (manifest.volume_id == 0) {
        return Status::Corruption("backup " + std::to_string(manifest.backup_id) +
                                  ": the manifest names no `volume`, so its log cannot be told "
                                  "from another volume's");
    }
    auto device = wal::FileLogDevice::OpenReadOnly(
        manifest.volume_id, (std::filesystem::path(backup_dir) / kBackupWalDirName).string(), 0,
        manifest.segment_size, manifest.start_segment);
    if (!device.ok()) return device.status();
    std::vector<PageId> whole;
    auto scanned = wal::ScanLog(
        *device.value(), 0, manifest.start_lsn, [&](const wal::DecodedRecord& r) -> Status {
            if (whole_in_log == nullptr || r.header.lsn >= manifest.stop_lsn) return Status::OK();
            switch (r.type()) {
                case wal::RecordType::kFullPageImage:
                case wal::RecordType::kPackedPageImage:
                case wal::RecordType::kPageInit:
                    whole.push_back(r.header.page_id);
                    break;
                default:
                    if (wal::IsPageListRecord(r.type())) {
                        std::vector<std::byte> unpacked;
                        auto images = wal::DecodeSplitPages(r.type(), r.payload, unpacked);
                        if (!images.ok()) return images.status();
                        for (const wal::BtreeSplitImage& image : images.value()) {
                            whole.push_back(image.page_id);
                        }
                    }
                    break;
            }
            return Status::OK();
        });
    if (!scanned.ok()) return scanned.status();
    if (scanned.value().end_lsn < manifest.stop_lsn) {
        const wal::Lsn end = scanned.value().end_lsn;
        return Status::Corruption(
            "backup " + std::to_string(manifest.backup_id) + ": its log decodes only to lsn " +
            std::to_string(end) + " (segment " + std::to_string(end / manifest.segment_size) +
            "), short of its stop lsn " + std::to_string(manifest.stop_lsn));
    }
    if (whole_in_log != nullptr) {
        std::sort(whole.begin(), whole.end());
        whole.erase(std::unique(whole.begin(), whole.end()), whole.end());
        *whole_in_log = std::move(whole);
    }
    return Status::OK();
}

namespace {

// **The data file a restore lays out is the volume its backup's log is**
// (backup.md B9): page 0 of `device` carries the manifest's `volume`. A
// snapshot named beside the backup (path D) is the operator's to name, and
// another volume's would be laid out whole and then refused at its first
// mount, by a message about the log's directory. Neither identity is
// printed.
//
// **And no older than the backup's start** `[quiet-wrong]`: a page changed
// between an older snapshot and the start keeps its old rows under a valid
// checksum, with no record in the backup's log to say so. The file's own redo
// start tells: START took the durable one, which never moves back, so a file
// with a lower one was written before it, and one with the same is whole
// under a recovery from there, whenever it was taken.
Status CheckPageZeroIsTheBackups(storage::PageDevice& device, const BackupManifest& manifest) {
    alignas(8) std::array<std::byte, kPageSize> page{};
    const std::span<std::byte, kPageSize> bytes(page);
    if (Status s = device.ReadPage(kSuperBlockPageId, bytes); !s.ok()) return s;
    auto decoded = SuperBlock::Decode(bytes);
    if (!decoded.ok()) return decoded.status();
    if (decoded.value().volume_id() != manifest.volume_id) {
        return Status::InvalidArgument(
            "the data file is another volume's: its superblock carries an identity that "
            "is not the `volume` backup " + std::to_string(manifest.backup_id) +
            "'s manifest names, so the backup's log is not this data file's");
    }
    const wal::Lsn redo_start = decoded.value().wal_anchor(0).redo_start_lsn;
    if (redo_start < manifest.start_lsn) {
        return Status::InvalidArgument(
            "the data file was taken before backup " + std::to_string(manifest.backup_id) +
            " started: its redo start is lsn " + std::to_string(redo_start) +
            ", below the backup's start lsn " + std::to_string(manifest.start_lsn) +
            ", and the backup's log does not hold the changes between them; name the snapshot "
            "taken between BACKUP START and BACKUP STOP");
    }
    return Status::OK();
}

// The other direction `[quiet-wrong]`: recovery undoes nothing that no record
// below `end` - where the log restored ends - describes, so a page stamped at
// or past it would carry changes from after the point restored to.
Status CheckNoPageIsPast(const DataFileCheck& pages, wal::Lsn end) {
    if (pages.newest_page_lsn < end) return Status::OK();
    return Status::InvalidArgument(
        "the data file was taken after the point restored to: page " +
        std::to_string(pages.newest_page) + " carries lsn " +
        std::to_string(pages.newest_page_lsn) + ", and the log restored ends at lsn " +
        std::to_string(end) +
        "; name the snapshot taken between BACKUP START and BACKUP STOP, or a target past that "
        "page's lsn");
}

}  // namespace

Status CheckDataFileIsTheBackups(const std::string& data_file, const BackupManifest& manifest,
                                 const DataFileCheck& pages) {
    auto device = ReadOnlyPageFile::Open(data_file);
    if (!device.ok()) return device.status();
    Status s = CheckPageZeroIsTheBackups(*device.value(), manifest);
    if (s.ok()) s = CheckNoPageIsPast(pages, manifest.stop_lsn);
    return s.WithMessage(data_file + ": " + s.message());
}

Status RefuseUnfinishedRestore(const std::string& data_file) {
    std::error_code ec;
    if (fs::exists(data_file, ec)) return Status::OK();
    const std::string preparing = PreparingName(data_file);
    for (const std::string& left : {preparing, preparing + ".tmp"}) {
        if (!fs::exists(left, ec)) continue;
        return Status::InvalidArgument(
            left + " is the data file of a restore that did not finish, and " + data_file +
            " does not exist: the instance does not open. Run the restore again - it clears what "
            "the first one left - or, for a new volume, remove " + left +
            " and what the log directory holds");
    }
    return Status::OK();
}

Status PrepareRestoredVolume(storage::PageDevice& device, const RestoreWindow& window,
                             std::uint64_t* lineage, const std::vector<PageId>* whole_in_log,
                             DataFileCheck* pages) {
    if (Status s = MarkRestoreOwedOn(device, window, lineage); !s.ok()) return s;
    return ForgetUnwrittenPages(device, whole_in_log, pages);
}

namespace {

// One stale directory's pages, by `AdvisoryDiscard`'s two checks: interior
// pages onto `interiors`, trail pages freed.
void HarvestStaleDirectory(storage::DevicePageStore& store, PageId root, int depth,
                           std::unordered_set<PageId>& seen, std::vector<PageId>& interiors,
                           AdvisoryDiscard& out) {
    std::vector<PageId> level{root};
    for (int at = 0; at < depth && !level.empty(); ++at) {
        std::vector<PageId> below;
        for (const PageId page : level) {
            if (!seen.insert(page).second || !store.IsHeaderless(page)) continue;
            auto bytes = store.GetForRead(page);
            if (!bytes.ok()) continue;
            interiors.push_back(page);
            for (std::size_t i = 0; i < stats::kDirFanout; ++i) {
                const PageId child = stats::LoadDirChild(bytes.value().bytes(), i);
                if (child != stats::kEmptyDirSlot) below.push_back(child);
            }
        }
        level = std::move(below);
    }
    for (const PageId page : level) {
        if (!seen.insert(page).second || !store.IsAllocated(page) || store.IsHeaderless(page)) {
            continue;
        }
        {
            auto bytes = store.GetForRead(page);
            if (!bytes.ok() || storage::RawPageType(bytes.value().bytes()) !=
                                   static_cast<std::uint8_t>(PageType::kWaystone)) {
                continue;
            }
        }
        auto freed = store.FreePage(page);
        if (freed.ok() && freed.value() == storage::PageStore::FreeOutcome::kFreed) {
            ++out.trail_pages_freed;
        }
    }
}

}  // namespace

Status DiscardAdvisoryState(catalog::Catalog& catalog, bool waystone_recording,
                            storage::DevicePageStore* store, AdvisoryDiscard* out) {
    // Every previous Waystone directory is unreachable from here on: its
    // pages are unlogged, so the copy holds them as of some instant of the
    // window and their children may be pages `ForgetUnwrittenPages` gave
    // back. An opted pattern gets a fresh, empty one, which names no stale
    // child (CF-S1b) - one of the stale directories' own pages where there
    // is one (DV-S2). Two walks of `sys.patterns`, whatever its length; the
    // second sets the instance's opted count (CF-S1c).
    // `sys.access_stats` is no longer on pages (DA): nothing here empties it.
    AdvisoryDiscard discard;
    std::vector<PageId> interiors;
    if (store != nullptr) {
        auto rows = catalog.ListPatterns();
        if (!rows.ok()) return rows.status();
        std::unordered_set<PageId> seen;
        for (const catalog::SysPatternRow& row : rows.value()) {
            if (!catalog::HasWaystoneDirectory(row)) continue;
            HarvestStaleDirectory(*store, row.waystone_root, row.dir_depth, seen, interiors,
                                  discard);
        }
    }
    const std::size_t pooled = interiors.size();
    auto opted = catalog.RenewPatternDirectories(waystone_recording, &interiors);
    if (!opted.ok()) return opted.status();
    discard.dir_pages_reused = pooled - interiors.size();
    discard.dir_pages_left = interiors.size();
    if (out != nullptr) *out = discard;
    return Status::OK();
}

namespace {

// Whether `wal_dir` holds the layout of the restore whose unfinished data file
// is `preparing`, and nothing else: its mark names that file's lineage.
bool HoldsUnfinishedLayout(const std::string& preparing, const std::string& wal_dir) {
    auto device = ReadOnlyPageFile::Open(preparing);
    if (!device.ok()) return false;
    PageBytes page{};
    if (!device.value()->ReadPage(kSuperBlockPageId, page).ok() ||
        !storage::VerifyPageChecksum(page).ok()) {
        return false;
    }
    auto superblock = SuperBlock::Decode(page);
    std::error_code ec;
    return superblock.ok() && superblock.value().restore_backup_id() != 0 &&
           fs::exists(LayoutMarkPath(wal_dir, superblock.value().lineage_id()), ec);
}

// ED-S1's resolution of a time to an LSN (B14a), fed every record of the
// laid-out log in order. A run's CHECKPOINT_END time was read after its
// CHECKPOINT_BEGIN was appended (checkpoint runs are one at a time for the
// instance), so every record below that begin was appended before a clock
// read of that time. `Take` answers false at the first mark later than the
// target: the scan stops there.
struct TimeMarks {
    wal::Lsn last_begin = 0;      // the latest CHECKPOINT_BEGIN seen, 0 before one
    wal::Lsn resolved = 0;        // the begin the target resolves to, 0: none yet
    std::uint64_t resolved_time_us = 0;
    bool later_found = false;

    bool Take(const wal::DecodedRecord& r, std::uint64_t target_us) {
        if (r.type() == wal::RecordType::kCheckpointBegin) {
            last_begin = r.header.lsn;
            return true;
        }
        if (r.type() != wal::RecordType::kCheckpointEnd) return true;
        auto end = wal::DecodeCheckpointEnd(r.payload);
        // A pre-ED end (no time) is no mark; a damaged payload was refused by
        // the record's CRC already.
        if (!end.ok() || end.value().wall_time_us == 0) return true;
        // Any later time stops the scan, paired or not: a clock stepped back
        // must not carry the cut past it.
        if (end.value().wall_time_us > target_us) {
            later_found = true;
            return false;
        }
        // An end with no begin of its own since the last mark - its run's
        // begin precedes the scan, or a resumed run's second end - resolves
        // nothing.
        if (last_begin == 0) return true;
        resolved = last_begin;
        resolved_time_us = end.value().wall_time_us;
        last_begin = 0;  // one run, one mark
        return true;
    }
};

}  // namespace

Status LayOutRestore(const RestoreRequest& request, RestoreLayout* out) {
    auto read = ReadManifest(request.backup_dir);
    if (!read.ok()) return read.status();
    // ED-S3 (B16): a chain is its full backup and the incrementals after it,
    // checked whole (ED-R1) before a byte is read; the window, the log and
    // the identity are the last member's, the data the base's with every
    // member's pages laid over it.
    const ChainMember base{request.backup_dir, read.value()};
    std::vector<ChainMember> members;
    for (const std::string& dir : request.incremental_dirs) {
        auto member = ReadManifest(dir);
        if (!member.ok()) return member.status();
        members.push_back({dir, std::move(member.value())});
    }
    // A backup another build wrote is refused, not read (BR-R7): every link
    // of the chain, before a file of any is (B9).
    Status build = CheckBackupBuild(base.manifest);
    for (std::size_t i = 0; build.ok() && i < members.size(); ++i) {
        build = CheckBackupBuild(members[i].manifest);
    }
    if (!build.ok()) return build.WithMessage("restore: " + build.message());
    if (Status s = CheckChain(base, members); !s.ok()) return s;
    for (const ChainMember& m : members) {
        if (Status s = VerifyBackupFiles(m.dir, m.manifest); !s.ok()) return s;
    }
    const std::string& log_dir = members.empty() ? request.backup_dir : members.back().dir;
    const BackupManifest& manifest = members.empty() ? base.manifest : members.back().manifest;
    if (Status s = VerifyBackupFiles(request.backup_dir, base.manifest); !s.ok()) return s;
    std::vector<PageId> whole_in_log;  // ED-S2: what the log rebuilds whole
    if (Status s = VerifyBackupLog(log_dir, manifest, &whole_in_log); !s.ok()) {
        return s;
    }
    DataFileCheck pages;

    // The data file: the backup's own (B), or the snapshot's (D).
    const bool has_data = std::any_of(base.manifest.files.begin(), base.manifest.files.end(),
                                      [](const BackupFile& f) {
                                          return f.name == kBackupDataFileName;
                                      });
    std::string data_from = request.data_file_from;
    if (data_from.empty()) {
        if (!has_data) {
            return Status::InvalidArgument(
                "restore: backup " + std::to_string(manifest.backup_id) +
                " is a snapshot backup (path D) with no data file of its own; name the "
                "snapshot's data file");
        }
        data_from = (fs::path(request.backup_dir) / kBackupDataFileName).string();
    }

    // A restore lays out onto nothing (BR-S8 case 7), or onto what one cut
    // short left under its own names, which is cleared below.
    std::error_code ec;
    const std::string preparing = PreparingName(request.data_file);
    if (fs::exists(request.data_file, ec) ||
        (!EmptyOrAbsent(request.wal_dir) && !HoldsUnfinishedLayout(preparing, request.wal_dir))) {
        return Status::AlreadyExists("restore: " + request.data_file + " or " + request.wal_dir +
                                     " already holds data; a restore never writes over a volume");
    }

    // PITR (BR-S7, BR-Q5 (b)): an LSN at or past the stop, never below it.
    const bool to_time = request.target_time_us != 0;
    const bool to_target = request.target_lsn != 0 || request.target_latest || to_time;
    if (int{request.target_lsn != 0} + int{request.target_latest} + int{to_time} > 1) {
        return Status::InvalidArgument(
            "restore: name one target - an lsn, latest, or a time - not more");
    }
    if (request.target_lsn != 0 && request.target_lsn < manifest.stop_lsn) {
        return Status::InvalidArgument("restore: target lsn " +
                                       std::to_string(request.target_lsn) +
                                       " is below backup " + std::to_string(manifest.backup_id) +
                                       "'s stop lsn " + std::to_string(manifest.stop_lsn) +
                                       "; a backup restores to its stop or past it");
    }
    if (to_target && request.archive_dir.empty()) {
        return Status::InvalidArgument("restore: a target past the stop reads the WAL archive; "
                                       "name it");
    }
    // **An archive that is not there is not an empty archive** (the audit's
    // G41). The copy below ends at the first segment the archive does not
    // hold, which is right for an archive read to its end and wrong for a
    // directory that is mistyped or not mounted: under `latest` nothing
    // else refuses it, and the instance would come up at the backup's stop
    // answered as "restored to latest", every commit after the stop
    // dropped. Asked before anything is laid out. An existing directory
    // holding no later segment still restores to the stop - that is what
    // an archive with nothing newer means. Absent, unreadable and not a
    // directory are three answers, the segment loop's own three.
    if (to_target) {
        const std::string named = "restore: the WAL archive " + request.archive_dir;
        std::error_code archive_ec;
        const fs::file_status archive = fs::status(request.archive_dir, archive_ec);
        if (archive.type() == fs::file_type::not_found) {
            return Status::NotFound(named + " does not exist; a target past the stop reads it");
        }
        if (archive_ec) {
            return Status::IoError(named + " cannot be read: " + archive_ec.message());
        }
        if (!fs::is_directory(archive)) {
            return Status::InvalidArgument(named + " is not a directory");
        }
    }
    // **A segment missing below one the archive holds is a hole, not the
    // archive's end** `[quiet-wrong]`: what follows it is history the copy
    // below cannot reach. Listed before the copy: an archive grows in order,
    // so a segment listed here had every earlier one beside it already.
    std::uint64_t hole = 0;  // the first segment missing so, 0: none
    std::string past_hole;
    if (to_target) {
        auto held =
            ArchivedSegments(request.archive_dir, manifest.lineage_id, manifest.stop_segment + 1);
        if (!held.ok()) return held.status().WithContext("restore");
        std::uint64_t next = manifest.stop_segment + 1;
        auto at = held.value().begin();
        while (at != held.value().end() && *at == next) {
            ++at;
            ++next;
        }
        if (at != held.value().end()) {
            hole = next;
            past_hole = SegmentRanges({at, held.value().end()});
        }
    }
    const auto refuse_hole = [&] {
        const std::string missing = std::to_string(hole);
        return Status::NotFound(
            "restore: segment " + missing + " is missing from " + request.archive_dir +
            ", which holds segment(s) " + past_hole + " after it, so the history that can be read "
            "ends at a hole and not at the archive's end; find segment " + missing +
            ", or restore to a target lsn at or below " +
            std::to_string(hole * manifest.segment_size));
    };
    if (request.target_latest && hole != 0) return refuse_hole();

    ClearLayout(preparing, request.wal_dir);
    if (!EmptyOrAbsent(request.wal_dir)) {
        return Status::IoError("restore: what an unfinished restore left in " + request.wal_dir +
                               " cannot be removed");
    }

    // From here on the layout writes, and a failure takes back what it laid
    // out - the target held nothing - so a retry meets an empty target again.
    struct TakeBack {
        const RestoreRequest& request;
        const std::string& preparing;
        bool keep = false;
        ~TakeBack() {
            if (keep) return;
            std::error_code ignored;
            ClearLayout(preparing, request.wal_dir);
            fs::remove(request.data_file, ignored);
            fs::remove_all(request.wal_dir, ignored);
        }
    } take_back{request, preparing};

    for (const fs::path& dir : {fs::path(request.data_file).parent_path(), fs::path(request.wal_dir)}) {
        if (dir.empty()) continue;
        fs::create_directories(dir, ec);
        if (ec) return Status::IoError("restore: cannot create " + dir.string() + ": " + ec.message());
    }
    // Each copy is checked against the manifest as it is made: a file that
    // changed after `VerifyBackupFiles` read it is refused, not laid out.
    const auto copy_checked = [&](const std::string& from, const std::string& to,
                                  const std::string& name,
                                  const BackupManifest& described) -> Status {
        std::uint64_t size = 0;
        std::uint32_t crc = 0;
        if (Status s = CopyFileDurably(from, to, &size, &crc); !s.ok()) return s;
        for (const BackupFile& f : described.files) {
            if (f.name == name && (f.size != size || f.crc32c != crc)) {
                return Status::Corruption("restore: " + name + " changed while it was copied");
            }
        }
        return Status::OK();
    };
    // **Under a temporary name until the log is laid out and cut**
    // `[quiet-wrong]`: no start opens that name (`RefuseUnfinishedRestore`),
    // so a crash anywhere in the layout leaves no volume that mounts - from
    // the copied anchor (BR-R4), or over a log that ends short of the target
    // or runs past it.
    if (Status s = copy_checked(data_from, preparing,
                                request.data_file_from.empty() ? kBackupDataFileName : "",
                                base.manifest);
        !s.ok()) {
        return s;
    }
    if (Status s = AssembleChain(members, preparing); !s.ok()) return s;
    std::uint64_t lineage = 0;
    {
        auto device = storage::FilePageDevice::Open(preparing);
        if (!device.ok()) return device.status();
        Status s = CheckPageZeroIsTheBackups(*device.value(), manifest);
        if (s.ok()) {
            s = PrepareRestoredVolume(
                *device.value(), {manifest.start_lsn, manifest.stop_lsn, manifest.backup_id},
                &lineage, &whole_in_log, &pages);
        }
        if (!s.ok()) {
            // Named for the file the operator gave, not the temporary one.
            return s.WithMessage("restore: " + data_from + ": " + s.message());
        }
    }
    // The directory's mark, durable before its first segment.
    const std::string layout_mark = LayoutMarkPath(request.wal_dir, lineage);
    const int mark_fd = ::open(layout_mark.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
    if (mark_fd < 0) {
        return Status::IoError("restore: create " + layout_mark + ": " + std::strerror(errno));
    }
    ::close(mark_fd);
    if (Status s = SyncDirectory(request.wal_dir); !s.ok()) return s;
    for (std::uint64_t seg = manifest.start_segment; seg <= manifest.stop_segment; ++seg) {
        const std::string name = std::string(kBackupWalDirName) + "/" + SegmentFileName(seg);
        if (Status s = copy_checked((fs::path(log_dir) / name).string(),
                                    (fs::path(request.wal_dir) / SegmentFileName(seg)).string(),
                                    name, manifest);
            !s.ok()) {
            return s;
        }
    }

    std::uint64_t last_segment = manifest.stop_segment;
    wal::Lsn cut = 0;
    wal::Lsn log_end = manifest.stop_lsn;
    std::uint64_t mark_time_us = 0;
    std::string time_notice;
    if (to_target) {
        // The archive's segments past the stop, in order, under the backup's
        // lineage; the first one missing ends what can be read (BR-R8).
        for (std::uint64_t seg = manifest.stop_segment + 1;; ++seg) {
            const fs::path archived =
                fs::path(request.archive_dir) / ArchiveName(manifest.lineage_id, seg);
            if (request.target_lsn != 0 && seg * manifest.segment_size >= request.target_lsn) {
                break;  // starts at or past the target: nothing in it is kept
            }
            // Missing ends the archive; any other answer is a segment that
            // may be there and could not be asked about, which is a failed
            // restore and not a shorter history.
            std::error_code status_ec;
            const fs::file_status found = fs::status(archived, status_ec);
            if (found.type() == fs::file_type::not_found) break;
            if (status_ec) {
                return Status::IoError("restore: archived segment " + archived.string() +
                                       " cannot be read: " + status_ec.message());
            }
            const std::string to = (fs::path(request.wal_dir) / SegmentFileName(seg)).string();
            std::uint64_t size = 0;
            std::uint32_t crc = 0;
            if (Status s = CopyFileDurably(archived.string(), to, &size, &crc); !s.ok()) return s;
            last_segment = seg;
        }
        // The first record at or past the target is where the log is cut.
        auto device = wal::FileLogDevice::Open(manifest.volume_id, request.wal_dir, 0,
                                               manifest.segment_size, manifest.start_segment);
        if (!device.ok()) return device.status();
        wal::Lsn first_past = 0;
        TimeMarks marks;
        auto scanned = wal::ScanLog(*device.value(), 0, manifest.start_lsn,
                                    [&](const wal::DecodedRecord& r) -> Status {
                                        if (request.target_lsn != 0 &&
                                            r.header.lsn >= request.target_lsn) {
                                            first_past = r.header.lsn;
                                            return Status::Cancelled("cut");
                                        }
                                        if (to_time && !marks.Take(r, request.target_time_us)) {
                                            return Status::Cancelled("past the time");
                                        }
                                        return Status::OK();
                                    });
        device.value().reset();
        const bool stopped_by_mark = marks.later_found;
        if (!scanned.ok() && first_past == 0 && !stopped_by_mark) {
            return scanned.status().WithContext("restore");
        }
        // **A damaged archived segment is refused, never a short history.**
        // A scan stops at a record that does not decode as at a log's end
        // (`log_scanner.hpp`), so without this a corrupt segment in the middle
        // would end the replay there and leave the segments after it in
        // place, read by no mount. Every archived segment is sealed, so an
        // archive read whole ends at the last one's seal - its PAD, or a tail
        // too short for one. Damage that reads as zeroes has no other sign.
        const auto read_whole = [&](const wal::ScanOutcome& scan) {
            if (scan.stopped_early || scan.last_segment != last_segment) return false;
            return last_segment == manifest.stop_segment || scan.sealed ||
                   (last_segment + 1) * manifest.segment_size - scan.end_lsn <
                       wal::kRecordHeaderSize;
        };
        if (!stopped_by_mark && first_past == 0 && !read_whole(scanned.value())) {
            const wal::Lsn end = scanned.value().end_lsn;
            return Status::Corruption(
                "restore: the log laid out from backup " + std::to_string(manifest.backup_id) +
                " and the archive does not decode past lsn " + std::to_string(end) +
                " (segment " + std::to_string(end / manifest.segment_size) +
                "); an archived segment is damaged");
        }
        if (to_time) {
            // ED-S1 (B14a): the begin of the last run whose end time is at or
            // before the target, scanned in log order up to the first later
            // mark, so a clock stepped back cannot carry the cut past it.
            if (!marks.later_found && hole != 0) return refuse_hole();
            if (marks.resolved == 0) {
                return Status::NotFound(
                    "restore: no checkpoint mark at or before time " +
                    std::to_string(request.target_time_us) + " us in the log of backup " +
                    std::to_string(manifest.backup_id) +
                    " and its archive; a time resolves only to a mark the log carries");
            }
            if (marks.resolved < manifest.stop_lsn) {
                return Status::InvalidArgument(
                    "restore: time " + std::to_string(request.target_time_us) +
                    " us resolves to lsn " + std::to_string(marks.resolved) +
                    " (the checkpoint mark of " + std::to_string(marks.resolved_time_us) +
                    " us), below backup " + std::to_string(manifest.backup_id) +
                    "'s stop lsn " + std::to_string(manifest.stop_lsn) +
                    "; a backup restores to its stop or past it");
            }
            first_past = marks.resolved;
            mark_time_us = marks.resolved_time_us;
            if (!marks.later_found) {
                // Said and not refused: an instance idle up to the time
                // asked reads the same. The cadence does not bound this gap.
                time_notice =
                    "the archive ends before the time asked: " +
                    FormatTargetTime(request.target_time_us) + " was asked, and the log, which "
                    "ends at lsn " + std::to_string(scanned.value().end_lsn) + " after segment " +
                    std::to_string(last_segment) + ", holds no checkpoint mark later than it. "
                    "The point reached is the mark of " + FormatTargetTime(mark_time_us) +
                    " (lsn " + std::to_string(first_past) + "), " +
                    std::to_string((request.target_time_us - mark_time_us) / 1'000'000) +
                    " s before the time asked; nothing committed after that lsn is restored";
            }
        }
        if (request.target_lsn != 0 && first_past == 0) {
            // The segment's end and not the scan's: the last one is sealed, so
            // nothing lies between, but a seal by a tail too short for a PAD
            // reads as the last record's end, below a target that names the
            // boundary - the one `refuse_hole` offers.
            const wal::Lsn end = (last_segment + 1) * manifest.segment_size;
            if (end < request.target_lsn) {
                return Status::NotFound(
                    "restore: the archive's history for lineage " +
                    std::to_string(manifest.lineage_id) + " ends at lsn " + std::to_string(end) +
                    " (segment " + std::to_string(last_segment) + "), below target lsn " +
                    std::to_string(request.target_lsn) + "; segment " +
                    std::to_string(last_segment + 1) + " is missing from " + request.archive_dir);
            }
        }
        log_end = first_past != 0 ? first_past : scanned.value().end_lsn;
        if (first_past != 0) {
            cut = first_past;
            if (Status s = CutLogAt(request.wal_dir, cut, manifest.segment_size, last_segment);
                !s.ok()) {
                return s;
            }
        }
    }

    if (Status s = CheckNoPageIsPast(pages, log_end); !s.ok()) {
        return s.WithMessage("restore: " + data_from + ": " + s.message());
    }

    // The last step: from here on there is a volume.
    if (::rename(preparing.c_str(), request.data_file.c_str()) != 0) {
        return Status::IoError("restore: name " + request.data_file + ": " + std::strerror(errno));
    }
    if (Status s = SyncDirectory(fs::path(request.data_file).parent_path().string()); !s.ok()) {
        return s;
    }
    take_back.keep = true;
    // A mark a crash leaves here lets nothing be cleared: no unfinished data
    // file is left that carries its lineage.
    fs::remove(layout_mark, ec);
    if (out != nullptr) {
        out->backup_id = manifest.backup_id;
        out->start_lsn = manifest.start_lsn;
        out->stop_lsn = manifest.stop_lsn;
        out->cut_lsn = cut;
        out->mark_time_us = mark_time_us;
        out->time_notice = std::move(time_notice);
        out->torn_pages = std::move(pages.torn_pages);
        out->last_segment = last_segment;
        out->lineage_id = lineage;
    }
    return Status::OK();
}

std::string FormatTargetTime(std::uint64_t us) {
    const std::time_t seconds = static_cast<std::time_t>(us / 1'000'000);
    std::tm tm{};
    ::gmtime_r(&seconds, &tm);
    char text[64];
    std::snprintf(text, sizeof(text), "%04d-%02d-%02dT%02d:%02d:%02d.%06uZ", tm.tm_year + 1900,
                  tm.tm_mon + 1, tm.tm_mday, tm.tm_hour, tm.tm_min, tm.tm_sec,
                  static_cast<unsigned>(us % 1'000'000));
    return text;
}

StatusOr<std::uint64_t> ParseTargetTime(std::string_view text) {
    const auto refuse = [&] {
        return Status::InvalidArgument("a time is YYYY-MM-DDTHH:MM:SS[.ffffff]Z (UTC) or Unix "
                                       "seconds, got '" + std::string(text) + "'");
    };
    const auto digits = [](std::string_view s) {
        return !s.empty() && std::all_of(s.begin(), s.end(), [](char c) {
            return c >= '0' && c <= '9';
        });
    };
    constexpr std::uint64_t kUsPerSecond = 1'000'000;
    // 0 is `RestoreRequest`'s "no time target": the epoch itself is refused,
    // never read as a restore to the stop.
    if (digits(text)) {
        if (text.size() > 12) return refuse();  // past year 33658: a typo, not a time
        const std::uint64_t seconds = std::stoull(std::string(text));
        if (seconds == 0) return refuse();
        return seconds * kUsPerSecond;
    }
    // 2026-12-01T10:00:00Z is 20 bytes; a fraction sits between the
    // seconds and the Z.
    if (text.size() < 20 || text.back() != 'Z' || text[4] != '-' || text[7] != '-' ||
        text[10] != 'T' || text[13] != ':' || text[16] != ':') {
        return refuse();
    }
    const std::string_view fields[] = {text.substr(0, 4), text.substr(5, 2), text.substr(8, 2),
                                       text.substr(11, 2), text.substr(14, 2), text.substr(17, 2)};
    for (std::string_view f : fields) {
        if (!digits(f)) return refuse();
    }
    std::string_view fraction = text.substr(19, text.size() - 20);
    std::uint64_t micros = 0;
    if (!fraction.empty()) {
        if (fraction[0] != '.' || fraction.size() > 7 || !digits(fraction.substr(1))) {
            return refuse();
        }
        std::string padded(fraction.substr(1));
        padded.resize(6, '0');
        micros = std::stoull(padded);
    }
    std::tm tm{};
    tm.tm_year = std::stoi(std::string(fields[0])) - 1900;
    tm.tm_mon = std::stoi(std::string(fields[1])) - 1;
    tm.tm_mday = std::stoi(std::string(fields[2]));
    tm.tm_hour = std::stoi(std::string(fields[3]));
    tm.tm_min = std::stoi(std::string(fields[4]));
    tm.tm_sec = std::stoi(std::string(fields[5]));
    const std::tm asked = tm;
    const std::time_t seconds = ::timegm(&tm);
    // timegm normalizes 2026-02-30 to March: a field out of range is refused.
    if (seconds < 0 || tm.tm_mday != asked.tm_mday || tm.tm_mon != asked.tm_mon ||
        tm.tm_hour != asked.tm_hour || tm.tm_min != asked.tm_min || tm.tm_sec != asked.tm_sec) {
        return refuse();
    }
    const std::uint64_t us = static_cast<std::uint64_t>(seconds) * kUsPerSecond + micros;
    if (us == 0) return refuse();
    return us;
}

}  // namespace kds::server
