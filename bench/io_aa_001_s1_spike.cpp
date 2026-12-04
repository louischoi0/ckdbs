// IO-AA-001-S1: the spike (workorder-io-aa-001-completion-queue.md §6, H2).
// Do 8 KiB random reads complete faster through one io_uring than through
// four threads, at queue depths above 4, on the data file's device?
//
// Standalone, not in CMakeLists.txt and linked into nothing: raw system
// calls through <linux/io_uring.h>, no liburing (R6). Built by hand:
//
//   g++ -std=c++20 -O2 -pthread -o <dir>/s1_spike bench/io_aa_001_s1_spike.cpp
//
//   s1_spike fill <path> <GiB>
//       writes <GiB> of non-zero pseudo-random bytes with O_DIRECT, then
//       fdatasync - a file whose every block is on the device (a sparse or
//       fallocated file reads zeros without a device read).
//   s1_spike run <path> <threads|ring> <buffered|direct> <depth> <seconds> <seed> <dev>
//       one cell; prints one JSON line.
//
// The two backends, each driven by one "core" thread that keeps <depth>
// reads outstanding and records each one's latency from its submission to
// the core seeing its completion:
//
// - threads: the page reader's shape (include/kds/storage/page_reader.hpp,
//   kPageReadThreads = 4). The core pushes requests onto a mutex-guarded
//   queue; four threads pread() them and push completions back; the core is
//   woken by an eventfd write (the kick) and drains every completion.
// - ring: B-ring's shape (the order's §2, Q7 (a)): one io_uring, no SQPOLL,
//   no registered buffers or files. New requests are submitted with one
//   io_uring_enter(to_submit, 0, 0) (phase 5); when the completion queue is
//   empty the core poll()s the ring's descriptor (phase 1's readiness wait)
//   and then drains the completion queue.
//
// buffered: the file's page cache is dropped (POSIX_FADV_DONTNEED) before
// the cell, and POSIX_FADV_RANDOM is set so the kernel reads ahead nothing;
// the file is larger than memory and offsets are uniform, so a cell's reads
// meet the device (the cell's device read count is printed to show it).
// direct: O_DIRECT, 4 KiB-aligned buffers.
//
// CPU: getrusage(RUSAGE_SELF) user + system over the cell, every thread of
// the process (the four readers and the kernel's io-wq workers, which are
// threads of this process) - CPU a read, for H3's premise only.

#include <linux/io_uring.h>

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <fcntl.h>
#include <mutex>
#include <poll.h>
#include <string>
#include <sys/eventfd.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <thread>
#include <unistd.h>
#include <vector>

namespace {

constexpr unsigned kPage = 8192;             // one engine page
constexpr unsigned kAlign = 4096;            // O_DIRECT buffer alignment
constexpr unsigned kReaderThreads = 4;       // kPageReadThreads
constexpr unsigned kMaxDepth = 64;
constexpr unsigned kRingEntries = kMaxDepth; // depth never exceeds the ring
constexpr size_t kFillChunk = 1u << 20;      // 1 MiB a fill write

[[noreturn]] void Die(const char* what) {
    std::fprintf(stderr, "s1_spike: %s: %s\n", what, std::strerror(errno));
    std::exit(2);
}

uint64_t NowNs() {
    timespec ts{};
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return uint64_t(ts.tv_sec) * 1'000'000'000u + uint64_t(ts.tv_nsec);
}

uint64_t CpuUs() {
    rusage ru{};
    getrusage(RUSAGE_SELF, &ru);
    auto us = [](const timeval& t) { return uint64_t(t.tv_sec) * 1'000'000u + uint64_t(t.tv_usec); };
    return us(ru.ru_utime) + us(ru.ru_stime);
}

struct Rng {  // xorshift64*
    uint64_t s;
    uint64_t Next() {
        s ^= s >> 12;
        s ^= s << 25;
        s ^= s >> 27;
        return s * 2685821657736338717ull;
    }
};

// Completed reads and sectors read, from /proc/diskstats.
struct DiskReads {
    uint64_t reads = 0, sectors = 0;
};
DiskReads ReadDiskstats(const char* dev) {
    DiskReads d;
    FILE* f = std::fopen("/proc/diskstats", "r");
    if (!f) return d;
    char line[512];
    while (std::fgets(line, sizeof line, f)) {
        unsigned maj, min;
        char name[64];
        unsigned long long r, rm, rs;
        if (std::sscanf(line, "%u %u %63s %llu %llu %llu", &maj, &min, name, &r, &rm, &rs) == 6 &&
            std::strcmp(name, dev) == 0) {
            d.reads = r;
            d.sectors = rs;
        }
    }
    std::fclose(f);
    return d;
}

void* AlignedBuf(size_t n) {
    void* p = nullptr;
    if (posix_memalign(&p, kAlign, n) != 0) Die("posix_memalign");
    return p;
}

int Fill(const char* path, unsigned gib) {
    const int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC | O_DIRECT | O_CLOEXEC, 0644);
    if (fd < 0) Die("open for fill");
    auto* buf = static_cast<uint64_t*>(AlignedBuf(kFillChunk));
    Rng rng{0x9e3779b97f4a7c15ull};
    const uint64_t chunks = uint64_t(gib) * 1024;
    for (uint64_t c = 0; c < chunks; ++c) {
        for (size_t i = 0; i < kFillChunk / 8; ++i) buf[i] = rng.Next() | 1;
        if (pwrite(fd, buf, kFillChunk, off_t(c * kFillChunk)) != ssize_t(kFillChunk)) Die("pwrite");
    }
    if (fdatasync(fd) != 0) Die("fdatasync");
    close(fd);
    std::free(buf);
    std::printf("{\"fill\":\"%s\",\"gib\":%u}\n", path, gib);
    return 0;
}

// One cell's book: latency samples and the offset stream, shared by both
// backends so the same seed reads the same pages in the same order.
struct Cell {
    int fd;
    uint64_t pages;
    Rng rng;
    uint64_t end_ns;
    std::vector<uint32_t> lat_ns;  // one per completed read, capped at 4.29 s
    uint64_t short_reads = 0;
    off_t NextOffset() { return off_t((rng.Next() % pages) * kPage); }
    void Record(uint64_t t0, uint64_t t1, ssize_t res) {
        if (res != ssize_t(kPage)) ++short_reads;
        lat_ns.push_back(uint32_t(std::min<uint64_t>(t1 - t0, UINT32_MAX)));
    }
};

// ---- threads -------------------------------------------------------------

struct Req {
    unsigned slot;
    off_t off;
    ssize_t res;
};

void RunThreads(Cell& c, unsigned depth) {
    std::mutex mu;
    std::condition_variable cv;
    std::deque<Req> todo;
    std::vector<Req> done;
    bool stop = false;
    const int kick = eventfd(0, EFD_CLOEXEC);
    if (kick < 0) Die("eventfd");

    std::vector<std::thread> readers;
    for (unsigned t = 0; t < kReaderThreads; ++t) {
        readers.emplace_back([&] {
            void* buf = AlignedBuf(kPage);
            for (;;) {
                Req r;
                {
                    std::unique_lock lk(mu);
                    cv.wait(lk, [&] { return stop || !todo.empty(); });
                    if (todo.empty()) break;
                    r = todo.front();
                    todo.pop_front();
                }
                r.res = pread(c.fd, buf, kPage, r.off);
                {
                    std::lock_guard lk(mu);
                    done.push_back(r);
                }
                const uint64_t one = 1;
                if (write(kick, &one, sizeof one) != sizeof one) Die("kick");
            }
            std::free(buf);
        });
    }

    std::vector<uint64_t> t0(depth);
    std::vector<Req> got;
    unsigned outstanding = 0;
    auto submit = [&](unsigned slot) {
        t0[slot] = NowNs();
        {
            std::lock_guard lk(mu);
            todo.push_back(Req{slot, c.NextOffset(), 0});
        }
        cv.notify_one();
        ++outstanding;
    };
    for (unsigned s = 0; s < depth; ++s) submit(s);
    while (outstanding > 0) {
        uint64_t n;
        if (read(kick, &n, sizeof n) != sizeof n) Die("kick read");
        {
            std::lock_guard lk(mu);
            got.swap(done);
        }
        const uint64_t now = NowNs();
        for (const Req& r : got) {
            --outstanding;
            c.Record(t0[r.slot], now, r.res);
            if (now < c.end_ns) submit(r.slot);
        }
        got.clear();
    }
    {
        std::lock_guard lk(mu);
        stop = true;
    }
    cv.notify_all();
    for (auto& t : readers) t.join();
    close(kick);
}

// ---- ring ----------------------------------------------------------------

struct Ring {
    int fd = -1;
    io_uring_params p{};
    void* sq_ptr = nullptr;
    void* cq_ptr = nullptr;
    size_t sq_sz = 0, cq_sz = 0, sqes_sz = 0;
    io_uring_sqe* sqes = nullptr;
    uint32_t *sq_tail, *sq_mask, *sq_array, *cq_head, *cq_tail, *cq_mask;
    io_uring_cqe* cqes;

    template <class T> T* At(void* base, uint32_t off) {
        return reinterpret_cast<T*>(static_cast<char*>(base) + off);
    }
    void Open() {
        const long r = syscall(__NR_io_uring_setup, kRingEntries, &p);
        if (r < 0) Die("io_uring_setup");
        fd = int(r);
        sq_sz = p.sq_off.array + p.sq_entries * sizeof(uint32_t);
        cq_sz = p.cq_off.cqes + p.cq_entries * sizeof(io_uring_cqe);
        const bool single = (p.features & IORING_FEAT_SINGLE_MMAP) != 0;
        if (single && cq_sz > sq_sz) sq_sz = cq_sz;
        sq_ptr = mmap(nullptr, sq_sz, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_POPULATE, fd,
                      IORING_OFF_SQ_RING);
        if (sq_ptr == MAP_FAILED) Die("mmap sq");
        cq_ptr = sq_ptr;
        if (!single) {
            cq_ptr = mmap(nullptr, cq_sz, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_POPULATE, fd,
                          IORING_OFF_CQ_RING);
            if (cq_ptr == MAP_FAILED) Die("mmap cq");
        }
        sqes_sz = p.sq_entries * sizeof(io_uring_sqe);
        sqes = static_cast<io_uring_sqe*>(mmap(nullptr, sqes_sz, PROT_READ | PROT_WRITE,
                                               MAP_SHARED | MAP_POPULATE, fd, IORING_OFF_SQES));
        if (sqes == MAP_FAILED) Die("mmap sqes");
        sq_tail = At<uint32_t>(sq_ptr, p.sq_off.tail);
        sq_mask = At<uint32_t>(sq_ptr, p.sq_off.ring_mask);
        sq_array = At<uint32_t>(sq_ptr, p.sq_off.array);
        cq_head = At<uint32_t>(cq_ptr, p.cq_off.head);
        cq_tail = At<uint32_t>(cq_ptr, p.cq_off.tail);
        cq_mask = At<uint32_t>(cq_ptr, p.cq_off.ring_mask);
        cqes = At<io_uring_cqe>(cq_ptr, p.cq_off.cqes);
    }
    ~Ring() {
        if (sqes && sqes != MAP_FAILED) munmap(sqes, sqes_sz);
        if (cq_ptr && cq_ptr != sq_ptr && cq_ptr != MAP_FAILED) munmap(cq_ptr, cq_sz);
        if (sq_ptr && sq_ptr != MAP_FAILED) munmap(sq_ptr, sq_sz);
        if (fd >= 0) close(fd);
    }
};

void RunRing(Cell& c, unsigned depth) {
    Ring r;
    r.Open();
    std::vector<void*> bufs(depth);
    for (auto& b : bufs) b = AlignedBuf(kPage);
    std::vector<uint64_t> t0(depth);
    unsigned outstanding = 0, queued = 0;
    auto prep = [&](unsigned slot) {
        const uint32_t tail = *r.sq_tail;  // the core is the only producer
        const uint32_t idx = tail & *r.sq_mask;
        io_uring_sqe* sqe = &r.sqes[idx];
        std::memset(sqe, 0, sizeof *sqe);
        sqe->opcode = IORING_OP_READ;
        sqe->fd = c.fd;
        sqe->addr = reinterpret_cast<uint64_t>(bufs[slot]);
        sqe->len = kPage;
        sqe->off = uint64_t(c.NextOffset());
        sqe->user_data = slot;
        r.sq_array[idx] = idx;
        __atomic_store_n(r.sq_tail, tail + 1, __ATOMIC_RELEASE);
        t0[slot] = NowNs();
        ++queued;
    };
    for (unsigned s = 0; s < depth; ++s) prep(s);
    while (queued > 0 || outstanding > 0) {
        if (queued > 0) {  // phase 5: submit what the core queued
            const long n = syscall(__NR_io_uring_enter, r.fd, queued, 0u, 0u, nullptr, 0);
            if (n < 0) Die("io_uring_enter");
            outstanding += unsigned(n);
            queued -= unsigned(n);
        }
        uint32_t head = *r.cq_head;
        if (head == __atomic_load_n(r.cq_tail, __ATOMIC_ACQUIRE)) {  // phase 1: wait
            pollfd pfd{r.fd, POLLIN, 0};
            if (poll(&pfd, 1, -1) < 0 && errno != EINTR) Die("poll");
        }
        const uint32_t tail = __atomic_load_n(r.cq_tail, __ATOMIC_ACQUIRE);
        const uint64_t now = NowNs();
        for (; head != tail; ++head) {
            const io_uring_cqe& cqe = r.cqes[head & *r.cq_mask];
            const auto slot = unsigned(cqe.user_data);
            --outstanding;
            c.Record(t0[slot], now, cqe.res);
            if (now < c.end_ns) prep(slot);
        }
        __atomic_store_n(r.cq_head, head, __ATOMIC_RELEASE);
    }
    for (auto b : bufs) std::free(b);
}

uint32_t Pct(const std::vector<uint32_t>& v, double q) {
    if (v.empty()) return 0;
    const size_t i = std::min(v.size() - 1, size_t(q * double(v.size() - 1) + 0.5));
    return v[i];
}

int Run(char** a) {
    const char* path = a[0];
    const std::string backend = a[1], mode = a[2];
    const unsigned depth = unsigned(std::atoi(a[3]));
    const double secs = std::atof(a[4]);
    const uint64_t seed = std::strtoull(a[5], nullptr, 10);
    const char* dev = a[6];
    if ((backend != "threads" && backend != "ring") || (mode != "buffered" && mode != "direct") ||
        depth == 0 || depth > kMaxDepth || secs <= 0) {
        std::fprintf(stderr, "s1_spike: bad arguments\n");
        return 2;
    }
    const bool direct = mode == "direct";
    const int fd = open(path, O_RDONLY | O_CLOEXEC | (direct ? O_DIRECT : 0));
    if (fd < 0) Die("open");
    struct stat st{};
    if (fstat(fd, &st) != 0) Die("fstat");
    // Cold: drop the file's cached pages, and read ahead nothing.
    if (posix_fadvise(fd, 0, 0, POSIX_FADV_DONTNEED) != 0) Die("fadvise dontneed");
    if (posix_fadvise(fd, 0, 0, POSIX_FADV_RANDOM) != 0) Die("fadvise random");

    Cell c{fd, uint64_t(st.st_size) / kPage, Rng{seed | 1}, 0, {}, 0};
    c.lat_ns.reserve(4'000'000);
    const DiskReads d0 = ReadDiskstats(dev);
    const uint64_t cpu0 = CpuUs();
    const uint64_t w0 = NowNs();
    c.end_ns = w0 + uint64_t(secs * 1e9);
    if (backend == "threads") {
        RunThreads(c, depth);
    } else {
        RunRing(c, depth);
    }
    const uint64_t w1 = NowNs();
    const uint64_t cpu1 = CpuUs();
    const DiskReads d1 = ReadDiskstats(dev);
    close(fd);

    auto& v = c.lat_ns;
    std::sort(v.begin(), v.end());
    const double wall_s = double(w1 - w0) / 1e9;
    const size_t n = v.size();
    auto us = [](uint32_t ns) { return double(ns) / 1000.0; };
    std::printf(
        "{\"backend\":\"%s\",\"mode\":\"%s\",\"depth\":%u,\"seed\":%llu,\"reads\":%zu,"
        "\"short\":%llu,\"wall_s\":%.3f,\"rate\":%.0f,\"p0_us\":%.1f,\"p25_us\":%.1f,"
        "\"p50_us\":%.1f,\"p90_us\":%.1f,\"p99_us\":%.1f,\"p999_us\":%.1f,\"max_us\":%.1f,"
        "\"cpu_us_per_read\":%.2f,\"dev_reads\":%llu,\"dev_kib\":%llu,\"file_gib\":%.1f}\n",
        backend.c_str(), mode.c_str(), depth, (unsigned long long)seed, n,
        (unsigned long long)c.short_reads, wall_s, double(n) / wall_s, us(Pct(v, 0)),
        us(Pct(v, 0.25)), us(Pct(v, 0.5)), us(Pct(v, 0.9)), us(Pct(v, 0.99)), us(Pct(v, 0.999)),
        us(n ? v.back() : 0), n ? double(cpu1 - cpu0) / double(n) : 0.0,
        (unsigned long long)(d1.reads - d0.reads), (unsigned long long)((d1.sectors - d0.sectors) / 2),
        double(st.st_size) / double(1ull << 30));
    return 0;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc == 4 && std::strcmp(argv[1], "fill") == 0) {
        return Fill(argv[2], unsigned(std::atoi(argv[3])));
    }
    if (argc == 9 && std::strcmp(argv[1], "run") == 0) return Run(argv + 2);
    std::fprintf(stderr,
                 "usage: s1_spike fill <path> <GiB>\n"
                 "       s1_spike run <path> <threads|ring> <buffered|direct> <depth> <seconds> "
                 "<seed> <dev>\n");
    return 2;
}
