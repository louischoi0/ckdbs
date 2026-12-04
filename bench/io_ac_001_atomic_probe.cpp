// IO-AC-001-S0: what the data file's stack reports for an atomic write, and
// which writes it takes (workorder-io-ac-001-page-written-whole.md §6 S0, H1).
//
// For a directory: makes `io_ac_001_probe.dat` (1 MiB written buffered and
// fsynced), reads statx(STATX_WRITE_ATOMIC | STATX_DIOALIGN), then issues
// pwritev2 with RWF_ATOMIC of the shapes the engine's write-out would need
// (8 KiB at an 8 KiB-aligned offset, as PageOffset() places a page) and of
// the shapes the kernel refuses, on a direct and on a buffered descriptor.
// Last it counts the file's extents (FIEMAP) before and after 64 atomic
// 8 KiB writes to adjacent pages - an out-of-place (copy-on-write) atomic
// write remaps the range it writes. It times nothing: an atomic write's
// price is S3's (H4).
//
// Standalone, not in CMakeLists.txt and linked into nothing. Built by hand:
//
//   g++ -std=c++20 -O2 -fno-exceptions -o <dir>/atomic_probe
//       bench/io_ac_001_atomic_probe.cpp
//
// Output: one `key=value` line each. A refusal is a result
// (`w_atomic_8k_at_4k=refused errno=EINVAL`); it exits non-zero only when
// the probe itself cannot run (no file, no buffer).

#include <linux/fiemap.h>
#include <linux/fs.h>

#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <string>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <sys/uio.h>
#include <unistd.h>

namespace {

constexpr std::size_t kPage = 8192;               // kPageSize
constexpr std::size_t kFileBytes = 1u << 20;      // 128 pages
constexpr std::size_t kAlign = 4096;              // buffer alignment for O_DIRECT

void Report(const char* key, ssize_t rc, std::size_t want) {
    if (rc < 0) {
        std::printf("%s=refused errno=%s\n", key, strerrorname_np(errno));
    } else if (static_cast<std::size_t>(rc) != want) {
        std::printf("%s=short wrote=%zd of=%zu\n", key, rc, want);
    } else {
        std::printf("%s=ok\n", key);
    }
}

ssize_t Write1(int fd, void* buf, std::size_t len, off_t off, int flags) {
    iovec iov{buf, len};
    return ::pwritev2(fd, &iov, 1, off, flags);
}

long Extents(int fd) {
    alignas(fiemap) unsigned char raw[sizeof(fiemap)] = {};
    auto* fm = reinterpret_cast<fiemap*>(raw);
    fm->fm_start = 0;
    fm->fm_length = FIEMAP_MAX_OFFSET;
    fm->fm_flags = FIEMAP_FLAG_SYNC;
    fm->fm_extent_count = 0;  // count only
    if (::ioctl(fd, FS_IOC_FIEMAP, fm) != 0) {
        return -errno;
    }
    return static_cast<long>(fm->fm_mapped_extents);
}

}  // namespace

int main(int argc, char** argv) {
    if (argc != 2) {
        std::fprintf(stderr, "usage: %s <directory>\n", argv[0]);
        return 2;
    }
    const std::string path = std::string(argv[1]) + "/io_ac_001_probe.dat";

    void* buf = nullptr;
    if (::posix_memalign(&buf, kAlign, 4 * kPage) != 0) {
        return 1;
    }
    std::memset(buf, 0xA5, 4 * kPage);

    {
        const int fd = ::open(path.c_str(), O_RDWR | O_CREAT | O_TRUNC, 0600);
        if (fd < 0) {
            std::printf("open=refused errno=%s\n", strerrorname_np(errno));
            return 1;
        }
        for (std::size_t off = 0; off < kFileBytes; off += kPage) {
            if (::pwrite(fd, buf, kPage, static_cast<off_t>(off)) != static_cast<ssize_t>(kPage)) {
                return 1;
            }
        }
        ::fsync(fd);
        ::close(fd);
    }

    struct statx sx{};
    if (::statx(AT_FDCWD, path.c_str(), 0, STATX_WRITE_ATOMIC | STATX_DIOALIGN, &sx) != 0) {
        std::printf("statx=refused errno=%s\n", strerrorname_np(errno));
    } else {
        std::printf("statx_mask_write_atomic=%d\n", (sx.stx_mask & STATX_WRITE_ATOMIC) ? 1 : 0);
        std::printf("statx_attr_write_atomic=%d\n",
                    (sx.stx_attributes & STATX_ATTR_WRITE_ATOMIC) ? 1 : 0);
        std::printf("atomic_write_unit_min=%u\n", sx.stx_atomic_write_unit_min);
        std::printf("atomic_write_unit_max=%u\n", sx.stx_atomic_write_unit_max);
        std::printf("atomic_write_unit_max_opt=%u\n", sx.stx_atomic_write_unit_max_opt);
        std::printf("atomic_write_segments_max=%u\n", sx.stx_atomic_write_segments_max);
        std::printf("dio_mem_align=%u\n", sx.stx_dio_mem_align);
        std::printf("dio_offset_align=%u\n", sx.stx_dio_offset_align);
    }

    const int dfd = ::open(path.c_str(), O_RDWR | O_DIRECT);
    if (dfd < 0) {
        std::printf("open_direct=refused errno=%s\n", strerrorname_np(errno));
    } else {
        auto* b = static_cast<unsigned char*>(buf);
        Report("w_direct_plain_8k_at_8k", Write1(dfd, b, kPage, 8 * 1024, 0), kPage);
        Report("w_atomic_8k_at_8k", Write1(dfd, b, kPage, 8 * 1024, RWF_ATOMIC), kPage);
        Report("w_atomic_4k_at_4k", Write1(dfd, b, 4096, 4096, RWF_ATOMIC), 4096);
        Report("w_atomic_16k_at_16k", Write1(dfd, b, 2 * kPage, 16 * 1024, RWF_ATOMIC), 2 * kPage);
        Report("w_atomic_32k_at_32k", Write1(dfd, b, 4 * kPage, 32 * 1024, RWF_ATOMIC), 4 * kPage);
        Report("w_atomic_8k_at_4k", Write1(dfd, b, kPage, 4096, RWF_ATOMIC), kPage);
        Report("w_atomic_24k_at_48k", Write1(dfd, b, 3 * kPage, 48 * 1024, RWF_ATOMIC), 3 * kPage);
        {
            iovec two[2] = {{b, 4096}, {b + 4096, 4096}};
            Report("w_atomic_8k_two_iovecs", ::pwritev2(dfd, two, 2, 8 * 1024, RWF_ATOMIC), kPage);
        }
        Report("w_atomic_8k_past_eof",
               Write1(dfd, b, kPage, static_cast<off_t>(kFileBytes + 64 * kPage), RWF_ATOMIC), kPage);
        ::fdatasync(dfd);

        const long before = Extents(dfd);
        int failed = 0;
        for (std::size_t i = 0; i < 64; ++i) {
            const off_t off = static_cast<off_t>((32 + i) * kPage);
            if (Write1(dfd, b, kPage, off, RWF_ATOMIC) != static_cast<ssize_t>(kPage)) {
                ++failed;
            }
        }
        ::fdatasync(dfd);
        const long after = Extents(dfd);
        std::printf("extents_before_64_atomic_8k=%ld\n", before);
        std::printf("extents_after_64_atomic_8k=%ld\n", after);
        std::printf("atomic_8k_refused_of_64=%d\n", failed);
        ::close(dfd);
    }

    const int bfd = ::open(path.c_str(), O_RDWR);
    if (bfd >= 0) {
        Report("w_buffered_atomic_8k_at_8k", Write1(bfd, buf, kPage, 8 * 1024, RWF_ATOMIC), kPage);
        ::close(bfd);
    }

    ::unlink(path.c_str());
    std::free(buf);
    return 0;
}
