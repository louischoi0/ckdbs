// HostSource: the running host behind FactSource (fact_source.hpp). This is
// the platform layer (rules.md §4): the one place a fact is asked of the
// kernel. Every operation reads; the io_uring setup makes a ring and closes
// it at once (TOOL-AA-001 Q3).
//
// Concurrency: none; one reader on one thread, no state kept.

#include <dirent.h>
#include <fcntl.h>
#include <sched.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/sysmacros.h>
#include <sys/utsname.h>
#include <unistd.h>

#include <algorithm>
#include <array>
#include <cerrno>
#include <climits>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>

#include "kds/base/file_descriptor.hpp"
#include "kds/platform/inspect/fact_source.hpp"

namespace kds::platform::inspect {

namespace {

// statx(2)'s result is read as bytes at its documented offsets (struct
// statx, include/uapi/linux/stat.h): the C library's struct may predate the
// fields, and no kernel header is included (rules.md §6).
constexpr std::size_t kStatxSize = 256;
constexpr std::size_t kStatxMaskOffset = 0;               // __u32 stx_mask
constexpr std::size_t kStatxDioMemAlignOffset = 152;      // __u32 stx_dio_mem_align
constexpr std::size_t kStatxDioOffsetAlignOffset = 156;   // __u32 stx_dio_offset_align
constexpr std::size_t kStatxAtomicMinOffset = 168;        // __u32 stx_atomic_write_unit_min
constexpr std::size_t kStatxAtomicMaxOffset = 172;        // __u32 stx_atomic_write_unit_max
constexpr unsigned kStatxRequest = 0x7ffU    // STATX_BASIC_STATS
                                   | 0x2000U   // STATX_DIOALIGN
                                   | 0x10000U; // STATX_WRITE_ATOMIC

// io_uring_setup(2)'s struct io_uring_params is 120 bytes; zeroed, it asks
// for a default ring.
constexpr std::size_t kIoUringParamsSize = 120;
constexpr unsigned kIoUringEntries = 8;

constexpr std::size_t kMaxReadBytes = 4U << 20;  // /proc/cpuinfo on 8192 CPUs fits

SourceRead Errno() { return {errno != 0 ? errno : EIO, {}}; }

SourceRead StatxField(const std::string& path, std::size_t offset, bool hex) {
    alignas(8) std::array<unsigned char, kStatxSize> buf{};
    if (::syscall(__NR_statx, AT_FDCWD, path.c_str(), 0, kStatxRequest, buf.data()) != 0) {
        return Errno();
    }
    std::uint32_t v = 0;
    std::memcpy(&v, buf.data() + offset, sizeof v);
    char text[16];
    std::snprintf(text, sizeof text, hex ? "0x%x" : "%u", v);
    return {0, text};
}

SourceRead Sysconf(int name) {
    errno = 0;
    const long v = ::sysconf(name);
    // Census F5: 0 (and -1 without errno) means the C library does not know.
    if (v <= 0) return {errno != 0 && errno != EINVAL ? errno : ENOENT, {}};
    return {0, std::to_string(v)};
}

class HostSource final : public FactSource {
public:
    SourceRead ReadFile(const std::string& path) override {
        FileDescriptor fd(::open(path.c_str(), O_RDONLY | O_CLOEXEC));
        if (!fd.valid()) return Errno();
        std::string text;
        std::array<char, 8192> buf;
        for (;;) {
            const ::ssize_t n = ::read(fd.get(), buf.data(), buf.size());
            if (n < 0 && errno == EINTR) continue;
            if (n < 0) return Errno();
            if (n == 0) break;
            text.append(buf.data(), static_cast<std::size_t>(n));
            if (text.size() >= kMaxReadBytes) return {EFBIG, {}};
        }
        return {0, std::move(text)};
    }

    SourceListing ListDir(const std::string& path) override { return ListDirectory(path); }

    SourceRead Resolve(const std::string& path) override {
        char out[PATH_MAX];
        if (::realpath(path.c_str(), out) == nullptr) return Errno();
        return {0, out};
    }

    SourceRead Call(std::string_view name, const std::string& arg) override {
        if (name == call::kStatDev) {
            struct ::stat st {};
            if (::stat(arg.c_str(), &st) != 0) return Errno();
            return {0, std::to_string(major(st.st_dev)) + ":" + std::to_string(minor(st.st_dev))};
        }
        if (name == call::kStatxMask) return StatxField(arg, kStatxMaskOffset, true);
        if (name == call::kStatxDioMemAlign) return StatxField(arg, kStatxDioMemAlignOffset, false);
        if (name == call::kStatxDioOffsetAlign) return StatxField(arg, kStatxDioOffsetAlignOffset, false);
        if (name == call::kStatxAtomicMin) return StatxField(arg, kStatxAtomicMinOffset, false);
        if (name == call::kStatxAtomicMax) return StatxField(arg, kStatxAtomicMaxOffset, false);
        if (name == call::kUnameRelease) {
            struct ::utsname u {};
            if (::uname(&u) != 0) return Errno();
            return {0, u.release};
        }
        if (name == call::kIoUringSetup) {
            alignas(8) std::array<unsigned char, kIoUringParamsSize> params{};
            const long fd = ::syscall(__NR_io_uring_setup, kIoUringEntries, params.data());
            if (fd < 0) return Errno();
            FileDescriptor ring(static_cast<int>(fd));  // closed here, at once
            return {0, "ok"};
        }
        if (name == call::kSchedGetaffinity) {
            ::cpu_set_t set;
            CPU_ZERO(&set);
            if (::sched_getaffinity(0, sizeof set, &set) != 0) return Errno();
            std::string list;
            for (int c = 0; c < CPU_SETSIZE; ++c) {
                if (!CPU_ISSET(c, &set)) continue;
                if (!list.empty()) list += ',';
                list += std::to_string(c);
            }
            return {0, list};
        }
        if (name == call::kPageSize) return Sysconf(_SC_PAGESIZE);
#if defined(_SC_LEVEL1_DCACHE_SIZE)
        if (name == call::kL1dSize) return Sysconf(_SC_LEVEL1_DCACHE_SIZE);
        if (name == call::kL1dLine) return Sysconf(_SC_LEVEL1_DCACHE_LINESIZE);
        if (name == call::kL2Size) return Sysconf(_SC_LEVEL2_CACHE_SIZE);
        if (name == call::kL3Size) return Sysconf(_SC_LEVEL3_CACHE_SIZE);
#endif
        if (name == call::kRlimitMemlock) {
            struct ::rlimit r {};
            if (::getrlimit(RLIMIT_MEMLOCK, &r) != 0) return Errno();
            auto text = [](::rlim_t v) {
                return v == RLIM_INFINITY ? std::string("unlimited") : std::to_string(v);
            };
            return {0, text(r.rlim_cur) + " " + text(r.rlim_max)};
        }
        // A call this C library has no name for (a sysconf cache name on a
        // libc without it): the value is not reported.
        return {ENOENT, {}};
    }
};

}  // namespace

SourceListing ListDirectory(const std::string& path) {
    const std::unique_ptr<::DIR, int (*)(::DIR*)> dir(::opendir(path.c_str()), &::closedir);
    if (dir == nullptr) return {errno != 0 ? errno : EIO, {}};
    SourceListing listing;
    errno = 0;
    while (const ::dirent* entry = ::readdir(dir.get())) {
        const std::string_view name = entry->d_name;
        if (name != "." && name != "..") listing.entries.emplace_back(name);
    }
    if (errno != 0) return {errno, {}};
    std::sort(listing.entries.begin(), listing.entries.end());
    return listing;
}

std::unique_ptr<FactSource> MakeHostSource() { return std::make_unique<HostSource>(); }

}  // namespace kds::platform::inspect
