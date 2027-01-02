#include "kds/wal/file_log_device.hpp"

#include <fcntl.h>
#include <linux/fiemap.h>
#include <linux/fs.h>
#include <stdio.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

#include <algorithm>
#include <array>
#include <cerrno>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#include "kds/base/contention.hpp"
#include "kds/base/kernel_random.hpp"
#include "kds/wal/stamp_audit.hpp"

namespace kds::wal {
namespace {

Status ErrnoStatus(const std::string& what, int err) {
    const std::string detail = what + ": " + std::strerror(err);
    switch (err) {
        case ENOSPC:
        case EDQUOT:
            return Status::OutOfSpace(detail);
        case EINVAL:
            return Status::InvalidArgument(detail);
        default:
            return Status::IoError(detail);
    }
}

// posix_fallocate reports failure by return value, not errno - the same
// trap FilePageDevice documents.
constexpr bool FallocateUnsupported(int err) {
    return err == EOPNOTSUPP || err == ENOSYS || err == EINVAL;
}

// Segment file names are `wal-<core_id>-<segment_no>.log` (file_log_device.hpp).
// The numbers are not zero-padded, so directory listings do not sort into
// stream order; every scan below parses the number instead of trusting the
// order readdir hands back.
constexpr const char* kNameSuffix = ".log";
// A segment under construction (`CreateSegment`): not a name `Open` adopts.
constexpr const char* kTempSuffix = ".tmp";

std::string NamePrefix(std::uint32_t core_id) {
    return "wal-" + std::to_string(core_id) + "-";
}

// A pooled body is `pool-<core_id>-<serial>.body` (`log_device.hpp`, the
// pool's paragraph): it fails `ParseSegmentNo` twice over, by its prefix and
// by its suffix, and is no segment's temporary name.
constexpr const char* kPoolSuffix = ".body";

std::string PoolPrefix(std::uint32_t core_id) {
    return "pool-" + std::to_string(core_id) + "-";
}

// P1's test: by the prefix and the suffix alone, so a pool file is removed
// whatever a previous build put between them.
bool IsPoolName(const std::string& name, const std::string& prefix) {
    const std::size_t suffix = std::strlen(kPoolSuffix);
    return name.size() > prefix.size() + suffix && name.compare(0, prefix.size(), prefix) == 0 &&
           name.compare(name.size() - suffix, suffix, kPoolSuffix) == 0;
}

// **P3's test of a file's extents**: 0 when `[0, size)` is mapped with no
// hole and no extent is shared, unwritten, not yet allocated or of a kind
// the file system does not describe; otherwise an errno - the question's
// own where the file system refused it, `ENOTSUP` where the answer fails
// the test. `FIEMAP` with no flag: the file was synced whole before it was
// retired, so nothing of it waits to be allocated.
int ExtentsWholeAndUnshared(int fd, std::uint64_t size) {
    // 32 extents a call: a prewritten 64 MiB body is a handful.
    constexpr std::uint32_t kExtents = 32;
    constexpr std::uint32_t kRefused = FIEMAP_EXTENT_UNKNOWN | FIEMAP_EXTENT_DELALLOC |
                                       FIEMAP_EXTENT_UNWRITTEN | FIEMAP_EXTENT_SHARED;
    // `fiemap` ends in a flexible array of extents; the storage is one
    // aligned buffer that holds the header and `kExtents` of them.
    alignas(struct ::fiemap)
        std::array<std::byte, sizeof(struct ::fiemap) + kExtents * sizeof(struct ::fiemap_extent)>
            storage;
    auto* map = reinterpret_cast<struct ::fiemap*>(storage.data());
    std::uint64_t next = 0;
    while (next < size) {
        std::memset(storage.data(), 0, storage.size());
        map->fm_start = next;
        map->fm_length = size - next;
        map->fm_extent_count = kExtents;
        if (::ioctl(fd, FS_IOC_FIEMAP, map) != 0) return errno != 0 ? errno : ENOTSUP;
        if (map->fm_mapped_extents == 0) return ENOTSUP;  // a hole to the end
        const std::uint64_t asked_from = next;
        for (std::uint32_t i = 0; i < map->fm_mapped_extents; ++i) {
            const struct ::fiemap_extent& extent = map->fm_extents[i];
            if (extent.fe_logical > next) return ENOTSUP;  // a hole before it
            if ((extent.fe_flags & kRefused) != 0) return ENOTSUP;
            next = std::max(next,
                            static_cast<std::uint64_t>(extent.fe_logical + extent.fe_length));
            if ((extent.fe_flags & FIEMAP_EXTENT_LAST) != 0 && next < size) return ENOTSUP;
        }
        // An answer that maps nothing past where it was asked from is not
        // one this loop can finish on: refused, never asked again.
        if (next == asked_from) return ENOTSUP;
    }
    return 0;
}

// Returns the segment number encoded in `name`, or nullopt if the name does
// not belong to this core's stream. Rejects anything with a non-digit,
// leading zeroes, or an empty number, so one segment never has two spellings.
std::optional<std::uint64_t> ParseSegmentNo(const std::string& name, const std::string& prefix) {
    if (name.size() <= prefix.size() + std::strlen(kNameSuffix)) {
        return std::nullopt;
    }
    if (name.compare(0, prefix.size(), prefix) != 0) {
        return std::nullopt;
    }
    if (name.compare(name.size() - std::strlen(kNameSuffix), std::strlen(kNameSuffix),
                     kNameSuffix) != 0) {
        return std::nullopt;
    }

    const std::string digits =
        name.substr(prefix.size(), name.size() - prefix.size() - std::strlen(kNameSuffix));
    if (digits.empty() || (digits.size() > 1 && digits[0] == '0')) {
        return std::nullopt;
    }
    std::uint64_t value = 0;
    for (const char c : digits) {
        if (c < '0' || c > '9') {
            return std::nullopt;
        }
        const auto digit = static_cast<std::uint64_t>(c - '0');
        // A number this long is not a segment this build can address; treat
        // it as a foreign file rather than wrapping.
        if (value > (UINT64_MAX - digit) / 10) {
            return std::nullopt;
        }
        value = value * 10 + digit;
    }
    return value;
}

// Full-size reservation, or a sized sparse file where the filesystem cannot
// preallocate - the prewrite that follows then allocates the blocks for real,
// which restores the no-ENOSPC-at-append promise by another route.
Status Reserve(int fd, std::uint64_t size, const std::string& path) {
    const int rc = ::posix_fallocate(fd, 0, static_cast<::off_t>(size));
    if (rc == 0) return Status::OK();
    if (!FallocateUnsupported(rc)) {
        return ErrnoStatus("FileLogDevice: posix_fallocate on " + path, rc);
    }
    if (::ftruncate(fd, static_cast<::off_t>(size)) != 0) {
        return ErrnoStatus("FileLogDevice: ftruncate on " + path, errno);
    }
    return Status::OK();
}

// A segment's header, written over its first block - zeroes in a built
// body, an earlier segment's header in a pooled one, which is why a pooling
// device takes the block whole (P6) - and made durable before the rename:
// `fdatasync`, since the file's size and extents reached the disk with the
// body's `fsync` (`Prewrite`), a pooled file's as the retired segment's.
Status WriteHeaderAndSync(int fd, std::span<const std::byte> header) {
    for (std::size_t done = 0; done < header.size();) {
        const ::ssize_t n =
            ::pwrite(fd, header.data() + done, header.size() - done, static_cast<::off_t>(done));
        if (n < 0) {
            if (errno == EINTR) continue;
            return ErrnoStatus("FileLogDevice: header write", errno);
        }
        done += static_cast<std::size_t>(n);
    }
    while (::fdatasync(fd) != 0) {
        if (errno == EINTR) continue;
        return ErrnoStatus("FileLogDevice: fdatasync after the header", errno);
    }
    return Status::OK();
}

// Zero-fills a freshly allocated segment so its extents are *written*, not
// merely reserved. posix_fallocate hands back unwritten extents, and the
// first write into each of those costs an extent-conversion journal
// transaction inside the very fsync a commit is waiting on (roughly
// doubling a flush on xfs). Paying it here, once per segment and off every
// commit path, is what PostgreSQL's wal_init_zero does.
Status Prewrite(int fd, std::uint64_t size) {
    // 1 MiB per write: large enough that a 64 MiB segment is 64 syscalls,
    // small enough not to be a resident buffer anyone notices.
    static constexpr std::size_t kChunk = std::size_t{1} << 20;
    const std::vector<std::byte> zeros(kChunk, std::byte{0});
    std::uint64_t at = 0;
    while (at < size) {
        const std::size_t want =
            static_cast<std::size_t>(std::min<std::uint64_t>(kChunk, size - at));
        const ::ssize_t n = ::pwrite(fd, zeros.data(), want, static_cast<::off_t>(at));
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            return ErrnoStatus("FileLogDevice: prewrite at offset " + std::to_string(at), errno);
        }
        at += static_cast<std::uint64_t>(n);
    }
    // fsync, not fdatasync: this is the one sync that must also persist the
    // file's metadata (its size, its now-written extents), so that every
    // later commit-path sync has only data to flush.
    while (::fsync(fd) != 0) {
        if (errno == EINTR) {
            continue;
        }
        return ErrnoStatus("FileLogDevice: fsync after prewrite", errno);
    }
    return Status::OK();
}

// `*open_errno`, where given, is a failed open's errno.
StatusOr<FileDescriptor> OpenSegmentFile(const std::string& path, bool create_exclusive,
                                         bool read_only = false, int* open_errno = nullptr) {
    const int flags = (read_only ? O_RDONLY : O_RDWR) | O_CLOEXEC |
                      (create_exclusive ? (O_CREAT | O_EXCL) : 0);
    int raw_fd = -1;
    do {
        raw_fd = ::open(path.c_str(), flags, 0600);
    } while (raw_fd < 0 && errno == EINTR);
    if (raw_fd < 0) {
        if (open_errno != nullptr) *open_errno = errno;
        if (create_exclusive && errno == EEXIST) {
            return Status::AlreadyExists("FileLogDevice: segment file " + path +
                                         " already exists but was not adopted at open");
        }
        return ErrnoStatus("FileLogDevice: open " + path, errno);
    }
    return FileDescriptor(raw_fd);
}

}  // namespace

FileLogDevice::FileLogDevice(std::uint64_t volume_id, std::string dir, std::uint32_t core_id,
                             std::uint64_t segment_size, FileDescriptor dir_fd) noexcept
    : volume_id_(volume_id),
      dir_(std::move(dir)),
      core_id_(core_id),
      segment_size_(segment_size),
      dir_fd_(std::move(dir_fd)) {}

std::string FileLogDevice::SegmentFileName(std::uint32_t core_id, std::uint64_t segment_no) {
    return NamePrefix(core_id) + std::to_string(segment_no) + kNameSuffix;
}

std::string FileLogDevice::PoolFileName(std::uint32_t core_id, std::uint64_t serial) {
    return PoolPrefix(core_id) + std::to_string(serial) + kPoolSuffix;
}

std::string FileLogDevice::SegmentPath(std::uint64_t segment_no) const {
    return dir_ + "/" + SegmentFileName(core_id_, segment_no);
}

StatusOr<std::unique_ptr<FileLogDevice>> FileLogDevice::Open(std::uint64_t volume_id,
                                                             const std::string& dir,
                                                             std::uint32_t core_id,
                                                             std::uint64_t segment_size,
                                                             std::uint64_t first_needed,
                                                             BodyPool pool) {
    return OpenImpl(volume_id, dir, core_id, segment_size, first_needed, /*read_only=*/false,
                    pool);
}

StatusOr<std::unique_ptr<FileLogDevice>> FileLogDevice::OpenReadOnly(
    std::uint64_t volume_id, const std::string& dir, std::uint32_t core_id,
    std::uint64_t segment_size, std::uint64_t first_needed) {
    return OpenImpl(volume_id, dir, core_id, segment_size, first_needed, /*read_only=*/true,
                    BodyPool::kOff);
}

StatusOr<RecordKey> FileLogDevice::DrawRecordKey() {
    // Whole or not at all (`KernelRandom`): a failure is never a shorter key.
    std::uint64_t words[2] = {0, 0};
    if (Status s = KernelRandom(std::as_writable_bytes(std::span(words)), "a segment's key");
        !s.ok()) {
        return s;
    }
    return RecordKey{words[0], words[1]};
}

StatusOr<std::unique_ptr<FileLogDevice>> FileLogDevice::OpenImpl(std::uint64_t volume_id,
                                                             const std::string& dir,
                                                             std::uint32_t core_id,
                                                             std::uint64_t segment_size,
                                                             std::uint64_t first_needed,
                                                                 bool read_only, BodyPool pool) {
    if (segment_size == 0) {
        return Status::InvalidArgument("FileLogDevice: segment_size must be non-zero");
    }

    std::error_code ec;
    if (!read_only) std::filesystem::create_directories(dir, ec);
    if (ec || (read_only && !std::filesystem::is_directory(dir, ec))) {
        // create_directories reports an error for a directory that already
        // existed on some implementations; only an actually-absent directory
        // is a failure.
        std::error_code exists_ec;
        if (!std::filesystem::is_directory(dir, exists_ec)) {
            return Status::IoError("FileLogDevice: cannot create directory " + dir + ": " +
                                   ec.message());
        }
        ec.clear();
    }

    // Collect this core's segments by number first: readdir order says
    // nothing, and the gap check below needs the whole set.
    // Every filesystem call here takes an error_code: the throwing overloads
    // are not usable in engine code (rules.md section 1), and a directory
    // that changes underneath the scan must come back as a Status.
    const std::string prefix = NamePrefix(core_id);
    const std::string pool_prefix = PoolPrefix(core_id);
    std::map<std::uint64_t, std::string> found;
    std::vector<std::string> pool_files;  // P1's, by name
    std::filesystem::directory_iterator it(dir, ec);
    if (ec) {
        return Status::IoError("FileLogDevice: cannot scan directory " + dir + ": " + ec.message());
    }
    const std::filesystem::directory_iterator end;
    // `ec` is tested after the loop: an `increment` that fails leaves the
    // iterator equal to `end`, so the body never sees its error, and a
    // directory read part-way would open as a shorter log.
    for (; it != end; it.increment(ec)) {
        if (!it->is_regular_file(ec)) {
            if (ec && ec != std::errc::no_such_file_or_directory) break;
            // A non-file, or something that vanished mid-scan: either way it
            // is not a segment this device owns.
            ec.clear();
            continue;
        }
        const std::string name = it->path().filename().string();
        const std::optional<std::uint64_t> segment_no = ParseSegmentNo(name, prefix);
        if (!segment_no.has_value()) {
            // A body a previous run pooled, or another core's stream, an
            // archive, anything else - not ours.
            if (IsPoolName(name, pool_prefix)) pool_files.push_back(name);
            continue;
        }
        found.emplace(*segment_no, it->path().string());
    }
    if (ec) {
        return Status::IoError("FileLogDevice: cannot scan directory " + dir + ": " + ec.message());
    }

    int raw_dir_fd = -1;
    do {
        raw_dir_fd = ::open(dir.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    } while (raw_dir_fd < 0 && errno == EINTR);
    if (raw_dir_fd < 0) {
        return ErrnoStatus("FileLogDevice: open directory " + dir, errno);
    }

    auto device = std::unique_ptr<FileLogDevice>(
        new FileLogDevice(volume_id, dir, core_id, segment_size, FileDescriptor(raw_dir_fd)));
    device->read_only_ = read_only;
    device->pool_on_ = !read_only && pool == BodyPool::kOn;
    device->first_.store(first_needed, std::memory_order_relaxed);

    // BC-R3: below the anchor's segment is a leftover, not opened and not
    // deleted here; at and above it, the live run, whole.
    if (first_needed > 0 && (found.empty() || found.rbegin()->first < first_needed)) {
        return Status::Corruption("FileLogDevice: the anchor needs segment " +
                                  std::to_string(first_needed) + ", and " + dir +
                                  " holds no segment at or above it");
    }
    std::uint64_t expected = first_needed;
    for (const auto& [segment_no, path] : found) {
        if (segment_no < first_needed) {
            device->detached_.push_back({segment_no, /*built_here=*/false});
            continue;
        }
        if (segment_no != expected) {
            return Status::Corruption("FileLogDevice: segment " + std::to_string(expected) +
                                      " is missing from " + dir + " (next present is " +
                                      std::to_string(segment_no) + ")");
        }

        auto fd = OpenSegmentFile(path, /*create_exclusive=*/false, read_only);
        if (!fd.ok()) {
            return fd.status();
        }

        struct ::stat st {};
        if (::fstat(fd.value().get(), &st) != 0) {
            return ErrnoStatus("FileLogDevice: fstat " + path, errno);
        }
        // A short segment means the file was truncated or the device was
        // opened with a different segment_size than it was written with -
        // either way the LSN arithmetic that maps offsets onto this file no
        // longer holds, so it is Corruption, not something to grow back.
        if (static_cast<std::uint64_t>(st.st_size) != segment_size) {
            return Status::Corruption("FileLogDevice: segment file " + path + " is " +
                                      std::to_string(st.st_size) + " bytes, expected " +
                                      std::to_string(segment_size));
        }

        // Open() runs before any writer thread exists, so this one needs
        // no lock - stated rather than left as an inconsistency.
        // Dirty (`kNeverSynced`): a previous run's page-cache bytes are
        // durable only after a sync of this segment, which the stream's open
        // then gives every adopted one (ET-S0, P7).
        // Found, not built (P2): never a later segment's body.
        device->segments_.push_back(std::make_shared<Segment>(
            std::move(fd.value()), Segment::kNeverSynced, /*built=*/false));
        ++expected;
    }

    // Every segment found carries its own name: a temporary one is never
    // adopted (wal.md §4.1), whatever a previous run flushed into it (DY).
    device->named_end_ = expected;

    // **The names it adopted are made durable too.** `Sync` makes segment
    // bytes durable, not segment names, and a process killed between a
    // creation's rename and its directory fsync leaves a segment whose name
    // may be only in the dentry cache: adopted here, appended to, and its
    // commits acknowledged, it could vanish with them at a power loss.
    //
    // **And no pool file is left** (P1): every one found is unlinked here,
    // on the path that returns a device and on no refusal's, so a refused
    // open leaves the directory as it found it (one refused here, by a
    // removal or by the sync, has removed pool files and nothing else).
    // Whatever `pool` says: a run
    // that does not pool removes what a run that did left. The one sync
    // below covers the removals with the names.
    if (!read_only) {
        for (const std::string& name : pool_files) {
            if (::unlinkat(device->dir_fd_.get(), name.c_str(), 0) != 0 && errno != ENOENT) {
                return ErrnoStatus("FileLogDevice: remove pooled body " + dir + "/" + name, errno);
            }
        }
        if (!device->segments_.empty() || !pool_files.empty()) {
            if (Status s = device->SyncDirectory(); !s.ok()) return s;
        }
        device->RefillReserve();
    }
    return device;
}

void FileLogDevice::PrepareSegment(std::uint64_t segment_no, std::span<const std::byte> header) {
    std::lock_guard<std::mutex> guard(request_mutex_);
    if (stopping_) return;
    requested_no_ = segment_no;
    requested_header_.assign(header.begin(), header.end());
    if (!preparer_.joinable()) {
        try {
            preparer_ = std::thread([this] { RunPreparer(); });
        } catch (const std::system_error&) {
            // No thread to be had: the caller is an append, and the roll
            // builds the body itself. A later ask tries again.
            requested_no_ = std::numeric_limits<std::uint64_t>::max();
            return;
        }
    }
    request_cv_.notify_one();
}

FileLogDevice::~FileLogDevice() {
    {
        std::lock_guard<std::mutex> guard(request_mutex_);
        stopping_ = true;
    }
    request_cv_.notify_one();
    if (preparer_.joinable()) preparer_.join();
}

void FileLogDevice::RunPreparer() {
    DeclareOffReactorThread();  // KG-534: this thread appends no record naming a page
    for (;;) {
        std::uint64_t want = 0;
        std::vector<std::byte> header;
        {
            std::unique_lock<std::mutex> guard(request_mutex_);
            request_cv_.wait(guard, [this] {
                return stopping_ || requested_no_ != std::numeric_limits<std::uint64_t>::max();
            });
            if (stopping_) return;
            want = std::exchange(requested_no_, std::numeric_limits<std::uint64_t>::max());
            header.swap(requested_header_);
        }
        BuildAhead(want, header);
    }
}

StatusOr<FileDescriptor> FileLogDevice::OpenBody(const std::string& path, bool create_exclusive) {
    int err = 0;
    auto fd = OpenSegmentFile(path, create_exclusive, /*read_only=*/false, &err);
    // Closed and opened are two calls, and another thread's socket can take
    // the number between them: each further turn gives up one more.
    while (!fd.ok() && (err == EMFILE || err == ENFILE)) {
        {
            std::lock_guard<std::mutex> guard(reserve_mutex_);
            if (reserve_.empty()) break;
            reserve_.pop_back();
        }
        fd = OpenSegmentFile(path, create_exclusive, /*read_only=*/false, &err);
    }
    return fd;
}

void FileLogDevice::RefillReserve() {
    std::lock_guard<std::mutex> guard(reserve_mutex_);
    while (reserve_.size() < kReservedDescriptors) {
        // An open of its own, not a `dup`: a duplicate shares the file table
        // entry an `ENFILE` is short of.
        const int fd = ::openat(dir_fd_.get(), ".", O_RDONLY | O_DIRECTORY | O_CLOEXEC);
        if (fd < 0) return;
        reserve_.emplace_back(fd);
    }
}

FileDescriptor FileLogDevice::TakePooled(const std::string& temp) {
    std::string name;
    {
        std::lock_guard<std::mutex> guard(segments_mutex_);
        if (pool_.empty()) return FileDescriptor();
        // **The newest** (P5, WAL-AB-002-Q3): the file pooled last, whose
        // pages a reclaim touched most recently. Popped before the rename
        // and never put back: whatever happens below, no later take names
        // this file.
        name = std::move(pool_.back());
        pool_.pop_back();
    }
    const std::string temp_name = std::filesystem::path(temp).filename().string();
    // Never over a file already there (P5): the leftover of this number was
    // unlinked by the caller, and a name that is there all the same is not
    // replaced. No hard-link fall-back - a second link is what P3 refuses.
    if (::renameat2(dir_fd_.get(), name.c_str(), dir_fd_.get(), temp_name.c_str(),
                    RENAME_NOREPLACE) != 0) {
        // Out of the pool for good; its blocks are given back now rather
        // than at the next open's P1.
        (void)::unlinkat(dir_fd_.get(), name.c_str(), 0);
        return FileDescriptor();
    }
    // By its temporary name (P7): the pool kept no descriptor to hand over.
    auto fd = OpenBody(temp, /*create_exclusive=*/false);
    if (!fd.ok()) {
        (void)::unlinkat(dir_fd_.get(), temp_name.c_str(), 0);
        return FileDescriptor();
    }
    std::lock_guard<std::mutex> guard(segments_mutex_);
    ++pool_counts_.taken;
    return std::move(fd.value());
}

StatusOr<FileDescriptor> FileLogDevice::BuildBody(const std::string& temp, bool* taken) {
    if (taken != nullptr) *taken = false;
    if (::unlink(temp.c_str()) != 0 && errno != ENOENT) {
        return ErrnoStatus("FileLogDevice: remove leftover " + temp, errno);
    }
    // **A retired segment's file, where the pool holds one** (P5) - after
    // the removal above and never before it, so a leftover temporary file
    // is never what a take meets, and never what a creation enters. A take
    // that fails at any step is the build below.
    if (FileDescriptor pooled = TakePooled(temp); pooled.valid()) {
        if (taken != nullptr) *taken = true;
        return pooled;
    }
    auto fd = OpenBody(temp, /*create_exclusive=*/true);
    if (!fd.ok()) return fd.status();
    const auto abandon = [&temp](Status s) {
        std::error_code remove_ec;
        std::filesystem::remove(temp, remove_ec);
        return s;
    };
    // Full-size reservation up front: an append issued after its record was
    // already accepted into the ring must not be able to fail for space
    // (file_log_device.hpp).
    if (Status s = Reserve(fd.value().get(), segment_size_, temp); !s.ok()) return abandon(s);
    if (Status s = Prewrite(fd.value().get(), segment_size_); !s.ok()) return abandon(s);
    {
        std::lock_guard<std::mutex> guard(segments_mutex_);
        ++pool_counts_.built;
    }
    return fd;
}

void FileLogDevice::BuildAhead(std::uint64_t segment_no, std::span<const std::byte> header) {
    std::lock_guard<std::mutex> guard(prepare_mutex_);
    std::uint64_t end = 0;
    {
        // Under the table's lock: this thread is outside the stream's
        // serialization, and a detach may change the table beside it. A
        // creation and an adoption cannot - each holds `prepare_mutex_`.
        // **This test is what keeps an adopted file's temporary name**: a
        // number already in the run is never built, so `BuildBody`'s removal
        // of a leftover never meets a segment the stream is writing.
        std::lock_guard<std::mutex> table(segments_mutex_);
        end = end_segment();
    }
    if (segment_no != end) return;
    if (prepared_no_ == segment_no) {
        // Built already. **A body built without a header takes the one a
        // later ask brings** (DY): otherwise the ask that came first - a
        // headerless one - would leave a body no adoption can enter, and
        // every roll of that number the creating one. A failed write drops
        // the body, as a failed build does.
        if (!prepared_header_.empty() || header.empty()) return;
        if (Status s = WriteHeaderAndSync(prepared_fd_.get(), header); !s.ok()) {
            prepared_fd_ = FileDescriptor();
            prepared_no_ = std::numeric_limits<std::uint64_t>::max();
            return;
        }
        prepared_header_.assign(header.begin(), header.end());
        return;
    }
    // A failed build is dropped: the creation then builds the body itself.
    const std::string temp = SegmentPath(segment_no) + kTempSuffix;
    bool taken = false;
    auto fd = BuildBody(temp, &taken);
    if (!fd.ok()) return;
    // **A taken body is read whole before it is offered** (WAL-AB-002, Q9):
    // its pages were last touched as a retired segment's and may have left
    // the page cache, and a log write into an uncached page waits on the
    // device's read (KG-514). A body built here was just written and is not
    // read. **The header with the body** (DY, P0.1): written and synced
    // here, off every append path, so the roll that enters this segment has
    // no I/O left to do for it and the descriptor's counts can start clean
    // (ET's P9: nothing in the file is unsynced). **A failed read or header
    // write drops the body** (Q10): the creation then takes or builds inline.
    Status s = taken ? ReadWhole(fd.value().get(), segment_no) : Status::OK();
    if (s.ok() && !header.empty()) s = WriteHeaderAndSync(fd.value().get(), header);
    if (!s.ok()) {
        std::error_code remove_ec;
        std::filesystem::remove(temp, remove_ec);
        return;
    }
    if (taken) {
        std::lock_guard<std::mutex> table(segments_mutex_);
        ++pool_counts_.read;
    }
    prepared_fd_ = std::move(fd.value());
    prepared_header_.assign(header.begin(), header.end());
    prepared_no_ = segment_no;
}

Status FileLogDevice::ReadWhole(int fd, std::uint64_t segment_no) {
    // 1 MiB a call: large enough that a 64 MiB body is 64 calls, small
    // enough that the buffer is no allocation worth pooling.
    constexpr std::size_t kReadChunk = std::size_t{1} << 20;
    const auto failed = [segment_no](int err) {
        return ErrnoStatus("FileLogDevice: read taken body " + std::to_string(segment_no), err);
    };
    if (read_seam_ != nullptr) {
        if (const int err = read_seam_(read_seam_context_, segment_no); err != 0) {
            return failed(err);
        }
    }
    std::vector<std::byte> chunk(kReadChunk);
    for (std::uint64_t at = 0; at < segment_size_;) {
        const std::size_t want =
            static_cast<std::size_t>(std::min<std::uint64_t>(kReadChunk, segment_size_ - at));
        const ::ssize_t got = ::pread(fd, chunk.data(), want, static_cast<::off_t>(at));
        if (got < 0) {
            if (errno == EINTR) continue;
            return failed(errno);
        }
        // A short file is P3's to refuse; met here, it is not a body.
        if (got == 0) {
            return Status::IoError("FileLogDevice: taken body " + std::to_string(segment_no) +
                                   " ends at byte " + std::to_string(at));
        }
        at += static_cast<std::uint64_t>(got);
    }
    return Status::OK();
}

Adoption FileLogDevice::AdoptPrepared(std::uint64_t segment_no,
                                      std::span<const std::byte> header) {
    // A pooling device enters no body whose first block the header does not
    // cover whole (P6; `CreateSegmentTimed` refuses the same).
    if (read_only_ || header.empty() || (pool_on_ && header.size() < kSegmentHeaderSize)) {
        return Adoption::kNotReady;
    }
    // Tried: a build in progress holds it across its I/O, and a body that is
    // not ready is the creating roll's to wait for, not this call's.
    const std::unique_lock<std::mutex> prepared(prepare_mutex_, std::try_to_lock);
    if (!prepared.owns_lock() || prepared_no_ != segment_no ||
        !std::ranges::equal(prepared_header_, header)) {
        return Adoption::kNotReady;
    }
    std::lock_guard<std::mutex> guard(segments_mutex_);
    if (segment_no != end_segment()) return Adoption::kNotReady;
    if (end_segment() - named_end_ >= kMaxUnnamedSegments) return Adoption::kAtBound;
    // Clean, as a created segment is: body and header were synced by the
    // preparer and nothing unsynced is in the file - a taken body's other
    // bytes were synced as the retired segment's, which lay wholly below
    // the durable redo start. `named_end_` stays: the
    // segment is in the run and under its temporary name until a sync that
    // copies the table after this push names it (`NameAdopted`).
    segments_.push_back(std::make_shared<Segment>(std::move(prepared_fd_), 0, /*built=*/true));
    prepared_no_ = std::numeric_limits<std::uint64_t>::max();
    prepared_header_.clear();
    return Adoption::kEntered;
}

Status FileLogDevice::CreateSegment(std::uint64_t segment_no, std::span<const std::byte> header) {
    if (read_only_) return Status::Unsupported("FileLogDevice: opened read-only (byte 0)");
    SegmentCreateTiming discarded;
    return CreateSegmentTimed(segment_no, header, discarded);
}

Status FileLogDevice::CreateSegmentTimed(std::uint64_t segment_no,
                                         std::span<const std::byte> header,
                                         SegmentCreateTiming& out) {
    if (segment_no != end_segment()) {
        return Status::InvalidArgument("FileLogDevice: segments are created in order (expected " +
                                       std::to_string(end_segment()) + ", got " +
                                       std::to_string(segment_no) + ")");
    }
    // **A pooled body's first block is an earlier segment's header** until
    // this creation's is written over it, whole (P6): a header shorter than
    // the block would leave the rest of that one under the new name.
    if (pool_on_ && header.size() < kSegmentHeaderSize) {
        return Status::InvalidArgument(
            "FileLogDevice: a device that pools bodies creates a segment only with its whole "
            "header block (" + std::to_string(kSegmentHeaderSize) + " bytes, got " +
            std::to_string(header.size()) + ")");
    }
    {
        // **Never a name above an unnamed segment** (DY, lemma C): a cut
        // would keep this one and leave a gap below it, which the mount
        // refuses. The creating roll syncs first, and that sync names.
        std::lock_guard<std::mutex> guard(segments_mutex_);
        if (named_end_ != end_segment()) {
            return Status::InvalidArgument(
                "FileLogDevice: segment " + std::to_string(named_end_) +
                " was adopted and is not named yet; a sync names it before segment " +
                std::to_string(segment_no) + " is created");
        }
    }
    // A build ahead in progress holds this mutex across its whole build
    // (`BuildAhead`), so a wait here is a body that was asked for and not
    // ready: BQ-S1's step d.
    std::unique_lock<std::mutex> prepared(prepare_mutex_, std::try_to_lock);
    if (!prepared.owns_lock()) {
        const auto wait_start = std::chrono::steady_clock::now();
        prepared.lock();
        out.body_wait_ns = NsSince(wait_start);
    }

    // **Built under a name `Open` never adopts, and renamed when whole.** A
    // power cut inside a creation - during the prewrite, before its fsync -
    // can still make the new file's name and size durable through any other
    // journal commit, and a full-size segment with a zeroed header under the
    // final name is one the mount refuses. Under the temporary name it is
    // nothing: `Open` adopts only `<prefix><n>.log`, and the next creation
    // of the same number removes the leftover first. The rename happens only
    // after the fsync that made the body and the header durable, and it
    // never replaces a file already there.
    const std::string path = SegmentPath(segment_no);
    const std::string temp = path + kTempSuffix;
    const auto abandon = [&temp](Status s) {
        std::error_code remove_ec;
        std::filesystem::remove(temp, remove_ec);
        return s;
    };
    // **The body built ahead or here, then the header** (BA-S12): either way
    // the body is whole and synced first - reserved, zeroed and synced, or a
    // pooled file taken (`BuildBody`) - and the header is
    // written over its first block and synced before the rename - so a
    // crash never leaves a full-size segment with a zeroed header under the
    // final name. Ahead (`PrepareSegment`) the body costs this call nothing.
    StatusOr<FileDescriptor> fd = FileDescriptor();
    // The body built ahead carries a header already (DY, P0.1) when it was
    // asked for with one: the same bytes are not written twice, and a body
    // built with any other header is not this creation's - it is dropped
    // and the body built here, so no byte of another header can stay.
    bool header_in_body = false;
    if (prepared_no_ == segment_no && !prepared_header_.empty()) {
        header_in_body = std::ranges::equal(prepared_header_, header);
        if (!header_in_body) {
            prepared_fd_ = FileDescriptor();
            prepared_no_ = std::numeric_limits<std::uint64_t>::max();
        }
        prepared_header_.clear();
    }
    if (prepared_no_ == segment_no) {
        fd = std::move(prepared_fd_);
        prepared_no_ = std::numeric_limits<std::uint64_t>::max();
        out.body = out.body_wait_ns > 0 ? BodyOutcome::kWaited : BodyOutcome::kHit;
    } else {
        const auto body_start = std::chrono::steady_clock::now();
        fd = BuildBody(temp);  // an inline take is not read (Q9)
        out.body_ns = NsSince(body_start);
        out.body = BodyOutcome::kInline;
        if (!fd.ok()) return fd.status();
    }
    if (!header_in_body) {
        const auto header_start = std::chrono::steady_clock::now();
        if (Status s = WriteHeaderAndSync(fd.value().get(), header); !s.ok()) return abandon(s);
        out.header_ns = NsSince(header_start);
    }
    const auto rename_start = std::chrono::steady_clock::now();

    if (Status s = MoveToOwnName(segment_no); !s.ok()) return abandon(s);

    out.rename_ns = NsSince(rename_start);

    // Directory metadata is synced here, not in Sync(): a crash right after
    // this call must not leave a segment whose name never reached the disk.
    const auto dir_start = std::chrono::steady_clock::now();
    if (Status s = SyncDirectory(); !s.ok()) {
        return s;
    }
    out.dir_sync_ns = NsSince(dir_start);

    {
        // The only mutation of the table, and the only reason the lock
        // exists: a vector growing under the writer thread's iteration is
        // the one race here that corrupts rather than delays.
        std::lock_guard<std::mutex> guard(segments_mutex_);
        // Clean: the body and the header were synced above, before the name
        // existed, and nothing else is in it (ET-S0, P9).
        segments_.push_back(std::make_shared<Segment>(std::move(fd.value()), 0, /*built=*/true));
        named_end_ = end_segment();
    }
    return Status::OK();
}

Status FileLogDevice::MoveToOwnName(std::uint64_t segment_no) {
    const std::string path = SegmentPath(segment_no);
    const std::string final_name = std::filesystem::path(path).filename().string();
    const std::string temp_name = final_name + kTempSuffix;
    // The final name, refused if a file already holds it: segments are
    // created once. A filesystem that refuses `RENAME_NOREPLACE` (`EINVAL`:
    // some NFS and FUSE mounts) gets the same no-replace move as a hard link
    // to the final name and the temporary name's removal.
    int moved = ::renameat2(dir_fd_.get(), temp_name.c_str(), dir_fd_.get(), final_name.c_str(),
                            RENAME_NOREPLACE);
    if (moved != 0 && errno == EINVAL) {
        moved = ::linkat(dir_fd_.get(), temp_name.c_str(), dir_fd_.get(), final_name.c_str(), 0);
        if (moved == 0) (void)::unlinkat(dir_fd_.get(), temp_name.c_str(), 0);
    }
    if (moved == 0) return Status::OK();
    const int err = errno;
    if (err == EEXIST) {
        return Status::AlreadyExists("FileLogDevice: segment file " + path +
                                     " already exists; a segment is named once");
    }
    return ErrnoStatus("FileLogDevice: rename " + path + kTempSuffix + " to " + path, err);
}

Status FileLogDevice::NameAdopted(std::uint64_t upto, DeviceSyncTiming& out) {
    std::lock_guard<std::mutex> naming(name_mutex_);
    for (;;) {
        std::uint64_t next = 0;
        {
            std::lock_guard<std::mutex> guard(segments_mutex_);
            next = named_end_;
        }
        if (next >= upto) return Status::OK();
        const auto start = std::chrono::steady_clock::now();
        if (const int err = name_seam_ != nullptr ? name_seam_(name_seam_context_, next) : 0;
            err != 0) {
            return ErrnoStatus("FileLogDevice: rename segment " + std::to_string(next), err);
        }
        if (Status s = MoveToOwnName(next); !s.ok()) return s;
        // **Before the next rename, not after the last** (DY, P0.3): two
        // renames under one directory sync are ordered by nothing but the
        // filesystem's journal, and a cut that kept the higher name alone
        // would leave a gap the mount refuses.
        if (Status s = SyncDirectory(); !s.ok()) return s;
        {
            std::lock_guard<std::mutex> guard(segments_mutex_);
            named_end_ = next + 1;
        }
        ++out.named;
        out.name_ns += NsSince(start);
    }
}

Status FileLogDevice::WriteAt(std::uint64_t segment_no, std::uint64_t offset,
                              std::span<const std::byte> in) {
    if (read_only_) return Status::Unsupported("FileLogDevice: opened read-only (byte 0)");
    if (Status s = CheckSegmentRange(segment_no, offset, in.size(), first_segment(), end_segment(),
                                     segment_size_);
        !s.ok()) {
        return s;
    }

    Segment& segment = *segments_[segment_no - first_segment()];
    const int fd = segment.fd.get();
    const std::byte* buffer = in.data();
    std::size_t remaining = in.size();
    std::uint64_t at = offset;
    while (remaining > 0) {
        const ::ssize_t n =
            ::pwrite(fd, buffer, remaining, static_cast<::off_t>(at));
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            return ErrnoStatus("FileLogDevice: pwrite segment " + std::to_string(segment_no) +
                                   " at offset " + std::to_string(at),
                               errno);
        }
        buffer += n;
        at += static_cast<std::uint64_t>(n);
        remaining -= static_cast<std::size_t>(n);
    }
    // After the write returned, so a sync that sees this bump starts its
    // `fdatasync` after the bytes are in (ET-S0's invariant). A failed write
    // bumps nothing: the stream stops before it claims a byte of it.
    segment.written.fetch_add(1, std::memory_order_release);
    return Status::OK();
}

Status FileLogDevice::ReadAt(std::uint64_t segment_no, std::uint64_t offset,
                             std::span<std::byte> out) {
    if (Status s = CheckSegmentRange(segment_no, offset, out.size(), first_segment(), end_segment(),
                                     segment_size_);
        !s.ok()) {
        return s;
    }

    const int fd = segments_[segment_no - first_segment()]->fd.get();
    std::byte* buffer = out.data();
    std::size_t remaining = out.size();
    std::uint64_t at = offset;
    while (remaining > 0) {
        const ::ssize_t n =
            ::pread(fd, buffer, remaining, static_cast<::off_t>(at));
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            return ErrnoStatus("FileLogDevice: pread segment " + std::to_string(segment_no) +
                                   " at offset " + std::to_string(at),
                               errno);
        }
        if (n == 0) {
            // Inside the segment but the file ends here: it was created at
            // full size and never shrinks, so the file changed underneath us.
            return Status::Corruption("FileLogDevice: unexpected EOF in segment " +
                                      std::to_string(segment_no) + " at offset " +
                                      std::to_string(at));
        }
        buffer += n;
        at += static_cast<std::uint64_t>(n);
        remaining -= static_cast<std::size_t>(n);
    }
    return Status::OK();
}

Status FileLogDevice::Sync() {
    DeviceSyncTiming discarded;
    return SyncTimed(discarded);
}

Status FileLogDevice::SyncTimed(DeviceSyncTiming& out) {
    // **Every segment written since its last sync, and only those** (ET,
    // `instructions/v3.5.0/workorder-et-sync-only-what-was-written.md`;
    // its ET-S0 is the proof). A segment whose `written` equals its
    // `synced` has had every write among them covered by a completed
    // `fdatasync` (`Segment`), so this one skips it. Never narrow this to
    // the tail alone. Two reasons, and the second is a correctness
    // dependency another file rests on:
    //
    //   - a write into an earlier segment is pending until its own fd is
    //     synced (no caller writes one today - ET-S0's P8 - and the record
    //     makes any such write dirty its segment, so nothing rests on that);
    //   - **`WalStream::Sync` captures its flushed watermark, releases the
    //     stream latch, and only then calls this** (`wal/stream.hpp`), so
    //     another core can roll to a new segment in between. The previous
    //     segment then holds bytes below the watermark that are not synced:
    //     it reads dirty here and is synced, where a tail-only sync would
    //     publish a watermark over them. Do not "optimise" it to the tail.
    //
    // **What makes the skip safe** (ET-S0, P2): every byte below a
    // watermark a caller read was written by a `WriteAt` whose bump
    // happens-before the caller's read, through the stream's release
    // stores, so the `written` loaded below counts it.
    //
    // **The records are copied out under the lock and synced without it**
    // (see the header's justification). This runs on the WAL writer
    // thread while the reactor may be rolling to a new segment, and holding
    // the lock across an fsync would put the reactor behind the device -
    // which is the thing this whole design exists to stop. A segment created
    // after the copy is simply not covered by *this* sync, which is what the
    // writer's snapshot rule already assumes.
    //
    // **Copied as owners, not as numbers** (BC-R4): a segment detached after
    // the copy stays open until this sync lets go of it, so no `fdatasync`
    // below can land on a closed or reused descriptor.
    //
    // **Then the names** (DY, `workorder-dy-segment-roll-off-the-latch.md`
    // §7, P0.3 and lemmas C and D): a segment the copy lists as adopted and
    // unnamed gets its own name only after the whole pass below has
    // returned - so the seal of the segment before it, whose write returned
    // before the adoption and is therefore counted by this pass's load of
    // that segment's `written`, is durable first, synced here or found
    // clean. **The naming is after the loop and never behind its skip**: a
    // pass that finds every segment clean still names (FX-S3's condition).
    // Only what this copy listed is named, since a switch can land after
    // the copy; a caller that read its watermark before calling had every
    // segment below that watermark adopted before the copy, so OK from here
    // means each of them is named, durably.
    std::vector<std::shared_ptr<Segment>> held;
    std::uint64_t first = 0;
    std::uint64_t named_end = 0;
    {
        std::lock_guard<std::mutex> guard(segments_mutex_);
        held.assign(segments_.begin(), segments_.end());
        first = first_segment();
        named_end = named_end_;
    }

    // fdatasync, not fsync: a segment is prewritten at creation - or is a
    // pooled file, full size with every extent written and none shared
    // (P3) - so its
    // size and extents are already durable and the only thing a commit-path
    // sync has left to flush is data. fsync would add a timestamp-metadata
    // journal commit to every durability point for nothing a recovery could
    // ever read.
    out.segments = static_cast<std::uint32_t>(held.size());
    for (std::size_t i = 0; i < held.size(); ++i) {
        Segment& segment = *held[i];
        const std::uint64_t written = segment.written.load(std::memory_order_acquire);
        if (written == segment.synced.load(std::memory_order_acquire)) continue;
        const auto start = std::chrono::steady_clock::now();
        // The seam's errno stands in for the `fdatasync`'s, on the one error
        // path below (ET-R2's P6 cell).
        int err = sync_seam_ != nullptr ? sync_seam_(sync_seam_context_, first + i) : 0;
        while (err == 0 && ::fdatasync(segment.fd.get()) != 0) {
            if (errno != EINTR) err = errno;
        }
        if (err != 0) {
            // `synced` unmoved: a failed sync proves nothing (ET-S0, P6).
            return ErrnoStatus("FileLogDevice: fdatasync segment " + std::to_string(first + i),
                               err);
        }
        segment.synced.store(written, std::memory_order_release);
        ++out.synced;
        (i + 1 == held.size() ? out.tail_ns : out.rest_ns) += NsSince(start);
    }
    // A sync whose copy lists no unnamed segment makes no rename and no
    // directory sync: a commit's sync costs what it did.
    if (named_end < first + held.size()) return NameAdopted(first + held.size(), out);
    return Status::OK();
}

Status FileLogDevice::DetachBelow(std::uint64_t segment_no) {
    std::lock_guard<std::mutex> guard(segments_mutex_);
    if (Status s = CheckDetachBound(segment_no, first_segment(), end_segment()); !s.ok()) {
        return s;
    }
    // A detached segment is unlinked by its own name (`ReclaimDetached`),
    // and one below a durable redo start has it (DY, lemma D).
    if (segment_no > named_end_) {
        return Status::InvalidArgument("FileLogDevice: cannot detach below segment " +
                                       std::to_string(segment_no) + "; segment " +
                                       std::to_string(named_end_) + " is not named yet");
    }
    // The table lets go of its reference; a `Sync` still holding one keeps
    // the file open until it returns (BC-R4). No I/O here.
    for (std::uint64_t s = first_segment(); s < segment_no; ++s) {
        detached_.push_back({s, segments_.front()->built_here});
        segments_.pop_front();
    }
    first_.store(segment_no, std::memory_order_release);
    return Status::OK();
}

std::uint64_t FileLogDevice::lowest_segment() const {
    std::lock_guard<std::mutex> guard(segments_mutex_);
    std::uint64_t lowest = first_segment();
    for (const Detached& d : detached_) lowest = std::min(lowest, d.segment_no);
    return lowest;
}

bool FileLogDevice::WholeAndUnshared(std::uint64_t segment_no, const std::string& path) {
    // Opened by its name for the tests and closed with them (P7).
    auto fd = OpenSegmentFile(path, /*create_exclusive=*/false, /*read_only=*/true);
    if (!fd.ok()) return false;
    struct ::stat st {};
    if (::fstat(fd.value().get(), &st) != 0) return false;
    // Full size, and one name: a second link is a copy somebody else holds
    // (an `archive_command` that links), which the next segment's bytes
    // would be written through.
    if (!S_ISREG(st.st_mode) || static_cast<std::uint64_t>(st.st_size) != segment_size_ ||
        st.st_nlink != 1) {
        return false;
    }
    // Every extent written and none shared: a copy by reference leaves one
    // link and shares the blocks, and a write into a shared or an unwritten
    // extent allocates inside the sync a commit waits on. The seam stands in
    // for the file system's answer (`SetExtentSeamForTest`).
    const int err = extent_seam_ != nullptr ? extent_seam_(extent_seam_context_, segment_no)
                                            : ExtentsWholeAndUnshared(fd.value().get(), segment_size_);
    return err == 0;
}

Status FileLogDevice::ReclaimDetached() {
    std::lock_guard<std::mutex> reclaiming(reclaim_mutex_);
    // First: a detached segment's descriptor was closed a moment ago, and a
    // socket waiting to be accepted would have it.
    RefillReserve();
    std::vector<Detached> pending;
    std::vector<Detached> held;
    std::size_t room = 0;
    std::uint64_t serial = 0;
    {
        std::lock_guard<std::mutex> guard(segments_mutex_);
        pending.swap(detached_);
        // Not yet archived: kept, queued, for a later reclaim (BR-S4) -
        // and so not pooled either (P8).
        const std::uint64_t hold = hold_from_.load(std::memory_order_acquire);
        for (auto it = pending.begin(); it != pending.end();) {
            if (it->segment_no >= hold) {
                held.push_back(*it);
                it = pending.erase(it);
            } else {
                ++it;
            }
        }
        detached_.insert(detached_.end(), held.begin(), held.end());
        // P3's bound, for this batch: only a reclaim adds to the pool and
        // this is the one reclaim, so a take beside it only makes room.
        if (pool_on_ && pool_.size() < max_pooled_) room = max_pooled_ - pool_.size();
        serial = pool_serial_;
    }
    if (pending.empty()) {
        return Status::OK();
    }

    Status first_failure = Status::OK();
    std::vector<Detached> gone;       // own names unlinked or renamed, not yet durably
    std::vector<std::string> pooled;  // the pool names this batch's renames gave
    std::uint64_t tried = 0;          // the pool names it spent, given or refused
    std::vector<Detached> requeue;
    std::uint64_t refused = 0;
    std::uint64_t overflow = 0;
    for (const Detached& detached : pending) {
        const std::string path = SegmentPath(detached.segment_no);
        if (pool_on_ && detached.built_here) {
            if (pooled.size() >= room) {
                ++overflow;
            } else if (WholeAndUnshared(detached.segment_no, path)) {
                // P4: its own name to a pool name, never over a file there,
                // and with no hard-link fall-back - a file system that
                // refuses the flag pools nothing.
                const std::string own = SegmentFileName(core_id_, detached.segment_no);
                const std::string name = PoolFileName(core_id_, serial + tried++);
                if (::renameat2(dir_fd_.get(), own.c_str(), dir_fd_.get(), name.c_str(),
                                RENAME_NOREPLACE) == 0) {
                    pooled.push_back(name);
                    gone.push_back(detached);
                    continue;
                }
                ++refused;
            } else {
                ++refused;
            }
        }
        if (::unlink(path.c_str()) != 0 && errno != ENOENT) {
            const int err = errno;
            if (first_failure.ok()) {
                first_failure = ErrnoStatus("FileLogDevice: unlink " + path, err);
            }
            requeue.push_back(detached);
            continue;
        }
        gone.push_back(detached);
    }
    // One directory sync for the batch: until it returns, a crash may bring
    // back any of these names, which the next `Open` skips (BC-R3), and may
    // keep any of the pool's, which the next `Open` removes (P1). **A file
    // counts as pooled only after it** (P4): a body taken before its old
    // name is durably gone could carry a new header under that name after a
    // crash, which the archiver, restarting from the lowest file on disk,
    // would read.
    if (Status s = SyncDirectory(); !s.ok()) {
        if (first_failure.ok()) first_failure = s;
        // Requeued as never to pool: a renamed one's own name is gone from
        // this run's view, so the next reclaim finds nothing under it, and
        // its file stays under a pool name no take is given.
        for (const Detached& detached : gone) {
            requeue.push_back({detached.segment_no, /*built_here=*/false});
        }
        gone.clear();
        pooled.clear();
    }

    std::lock_guard<std::mutex> guard(segments_mutex_);
    detached_.insert(detached_.end(), requeue.begin(), requeue.end());
    removed_ += gone.size();
    // The serial moves past every name this batch spent, pooled or not: one
    // a refused rename met, or a failed sync left on disk, is never tried
    // twice.
    pool_serial_ = serial + tried;
    pool_.insert(pool_.end(), pooled.begin(), pooled.end());
    pool_counts_.pooled += pooled.size();
    pool_counts_.refused += refused;
    pool_counts_.overflow += overflow;
    return first_failure;
}

std::uint64_t FileLogDevice::segments_removed() const noexcept {
    std::lock_guard<std::mutex> guard(segments_mutex_);
    return removed_;
}

void FileLogDevice::SetMaxPooledBodies(std::size_t bodies) noexcept {
    std::lock_guard<std::mutex> guard(segments_mutex_);
    max_pooled_ = std::min(bodies, kMaxPooledBodiesLimit);
}

std::size_t FileLogDevice::max_pooled_bodies() const noexcept {
    std::lock_guard<std::mutex> guard(segments_mutex_);
    return max_pooled_;
}

BodyPoolCounts FileLogDevice::body_pool() const noexcept {
    std::lock_guard<std::mutex> guard(segments_mutex_);
    BodyPoolCounts counts = pool_counts_;
    counts.held = pool_.size();
    return counts;
}

Status FileLogDevice::SyncDirectory() {
    std::lock_guard<std::mutex> guard(dir_sync_mutex_);
    if (dir_sync_failed_) {
        return Status::IoError("FileLogDevice: an earlier fsync of directory " + dir_ +
                               " failed; no later one is trusted");
    }
    // The seam's errno stands in for the `fsync`'s, on its one error path.
    int err = dir_sync_seam_ != nullptr ? dir_sync_seam_(dir_sync_seam_context_, 0) : 0;
    while (err == 0 && ::fsync(dir_fd_.get()) != 0) {
        if (errno != EINTR) err = errno;
    }
    if (err != 0) {
        dir_sync_failed_ = true;
        return ErrnoStatus("FileLogDevice: fsync directory " + dir_, err);
    }
    return Status::OK();
}

}  // namespace kds::wal
