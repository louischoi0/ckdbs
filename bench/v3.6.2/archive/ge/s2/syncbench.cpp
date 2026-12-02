// syncbench <dir> <phase-seconds> <write-bytes> <write-gap-us>
//
// GE-S2's two microbenchmarks (instructions/v3.2.0/workorder-ge-commit-wait-two-syncs.md,
// H4 and H5), on a file made the way a log segment is: created at full size,
// prewritten, synced, then overwritten in place through the page cache with
// plain pwrite (no O_DIRECT, no O_DSYNC).
//
// H4, three phases of <phase-seconds> each, one appender thread writing
// <write-bytes> every <write-gap-us> and stamping each write's return:
//   one    one thread calling fdatasync in a loop
//   two    two threads calling fdatasync in a loop on the same descriptor
//   twofd  two threads, each on a descriptor of its own (two opens)
// For every sync: begin, end. Printed a phase: the syncs' count and length
// (median, mean, p99); for the syncs begun while another was in flight, the
// median of (its end - the other's end); and, for every write, the time from
// its return to the end of the first sync that began after it - what a
// record waits to be durable.
//
// H5, interleaved a round: pwrite + fdatasync against pwritev2(RWF_DSYNC) of
// the same bytes, nothing else writing; median, mean and p99 of each.
//
// Output is one JSON object a line. Times are microseconds.
#include <fcntl.h>
#include <sys/uio.h>
#include <unistd.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

namespace {

constexpr std::uint64_t kFileBytes = 256ull << 20;

std::uint64_t NowUs() {
    return static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::microseconds>(
                                          std::chrono::steady_clock::now().time_since_epoch())
                                          .count());
}

struct Span {
    std::uint64_t begin, end;
};

double Pct(std::vector<std::uint64_t> v, double p) {
    if (v.empty()) return 0;
    std::sort(v.begin(), v.end());
    return static_cast<double>(v[static_cast<std::size_t>(p * static_cast<double>(v.size() - 1))]);
}
double Mean(const std::vector<std::uint64_t>& v) {
    if (v.empty()) return 0;
    double s = 0;
    for (std::uint64_t x : v) s += static_cast<double>(x);
    return s / static_cast<double>(v.size());
}

void Die(const char* what) {
    std::perror(what);
    std::exit(1);
}

void Phase(const char* name, const std::string& path, int syncers, bool own_fd, int seconds,
           std::size_t write_bytes, int gap_us) {
    const int fd = ::open(path.c_str(), O_RDWR);
    if (fd < 0) Die("open");
    std::vector<int> fds;
    for (int i = 0; i < syncers; ++i) {
        fds.push_back(own_fd ? ::open(path.c_str(), O_RDWR) : fd);
        if (fds.back() < 0) Die("open");
    }
    std::atomic<bool> stop{false};
    std::vector<std::uint64_t> writes;
    std::vector<std::vector<Span>> syncs(static_cast<std::size_t>(syncers));
    std::thread appender([&] {
        std::vector<char> buf(write_bytes, 'x');
        std::uint64_t at = 0;
        while (!stop.load(std::memory_order_relaxed)) {
            if (::pwrite(fd, buf.data(), buf.size(), static_cast<off_t>(at)) < 0) Die("pwrite");
            writes.push_back(NowUs());
            at = (at + buf.size()) % (kFileBytes - buf.size());
            if (gap_us > 0) std::this_thread::sleep_for(std::chrono::microseconds(gap_us));
        }
    });
    std::vector<std::thread> threads;
    for (int i = 0; i < syncers; ++i) {
        threads.emplace_back([&, i] {
            while (!stop.load(std::memory_order_relaxed)) {
                const std::uint64_t b = NowUs();
                if (::fdatasync(fds[static_cast<std::size_t>(i)]) != 0) Die("fdatasync");
                syncs[static_cast<std::size_t>(i)].push_back({b, NowUs()});
            }
        });
    }
    std::this_thread::sleep_for(std::chrono::seconds(seconds));
    stop.store(true);
    appender.join();
    for (std::thread& t : threads) t.join();

    std::vector<Span> all;
    std::vector<std::uint64_t> lengths, overlap_after;
    for (const auto& v : syncs) all.insert(all.end(), v.begin(), v.end());
    for (const Span& s : all) lengths.push_back(s.end - s.begin);
    // A sync begun while the other thread's was in flight: how long after
    // that one's end it ended.
    if (syncers == 2) {
        for (int me = 0; me < 2; ++me) {
            const auto& other = syncs[static_cast<std::size_t>(1 - me)];
            std::size_t j = 0;
            for (const Span& s : syncs[static_cast<std::size_t>(me)]) {
                while (j < other.size() && other[j].end <= s.begin) ++j;
                if (j < other.size() && other[j].begin < s.begin && s.end >= other[j].end) {
                    overlap_after.push_back(s.end - other[j].end);
                }
            }
        }
    }
    // A write's wait: to the end of the first sync that began after it.
    std::sort(all.begin(), all.end(), [](const Span& a, const Span& b) { return a.begin < b.begin; });
    std::vector<std::uint64_t> suffix_min_end(all.size() + 1, UINT64_MAX);
    for (std::size_t i = all.size(); i-- > 0;) {
        suffix_min_end[i] = std::min(suffix_min_end[i + 1], all[i].end);
    }
    std::vector<std::uint64_t> waits;
    std::size_t k = 0;
    for (std::uint64_t w : writes) {
        while (k < all.size() && all[k].begin < w) ++k;
        if (k < all.size()) waits.push_back(suffix_min_end[k] - w);
    }
    std::printf("{\"phase\":\"%s\",\"write_bytes\":%zu,\"gap_us\":%d,\"seconds\":%d,\"writes\":%zu,"
                "\"syncs\":%zu,\"sync_p50\":%.0f,\"sync_mean\":%.0f,\"sync_p99\":%.0f,"
                "\"overlapped\":%zu,\"after_other_end_p50\":%.0f,\"after_other_end_mean\":%.0f,"
                "\"durable_wait_p50\":%.0f,\"durable_wait_mean\":%.0f,\"durable_wait_p99\":%.0f}\n",
                name, write_bytes, gap_us, seconds, writes.size(), all.size(), Pct(lengths, 0.5),
                Mean(lengths), Pct(lengths, 0.99), overlap_after.size(), Pct(overlap_after, 0.5),
                Mean(overlap_after), Pct(waits, 0.5), Mean(waits), Pct(waits, 0.99));
    std::fflush(stdout);
    for (int i = 0; i < syncers; ++i) {
        if (own_fd) ::close(fds[static_cast<std::size_t>(i)]);
    }
    ::close(fd);
}

void H5(const std::string& path, std::size_t bytes, int rounds) {
    const int fd = ::open(path.c_str(), O_RDWR);
    if (fd < 0) Die("open");
    std::vector<char> buf(bytes, 'y');
    std::vector<std::uint64_t> plain, dsync;
    std::uint64_t at = 0;
    for (int i = 0; i < rounds; ++i) {
        std::uint64_t b = NowUs();
        if (::pwrite(fd, buf.data(), buf.size(), static_cast<off_t>(at)) < 0) Die("pwrite");
        if (::fdatasync(fd) != 0) Die("fdatasync");
        plain.push_back(NowUs() - b);
        at = (at + buf.size()) % (kFileBytes - buf.size());
        struct iovec iov = {buf.data(), buf.size()};
        b = NowUs();
        if (::pwritev2(fd, &iov, 1, static_cast<off_t>(at), RWF_DSYNC) < 0) Die("pwritev2");
        dsync.push_back(NowUs() - b);
        at = (at + buf.size()) % (kFileBytes - buf.size());
    }
    std::printf("{\"phase\":\"h5\",\"write_bytes\":%zu,\"rounds\":%d,\"write_fdatasync_p50\":%.0f,"
                "\"write_fdatasync_mean\":%.0f,\"write_fdatasync_p99\":%.0f,\"rwf_dsync_p50\":%.0f,"
                "\"rwf_dsync_mean\":%.0f,\"rwf_dsync_p99\":%.0f}\n",
                bytes, rounds, Pct(plain, 0.5), Mean(plain), Pct(plain, 0.99), Pct(dsync, 0.5),
                Mean(dsync), Pct(dsync, 0.99));
    std::fflush(stdout);
    ::close(fd);
}

}  // namespace

int main(int argc, char** argv) {
    if (argc != 5) {
        std::fprintf(stderr, "usage: syncbench <dir> <phase-seconds> <write-bytes> <write-gap-us>\n");
        return 2;
    }
    const std::string path = std::string(argv[1]) + "/syncbench.seg";
    const int seconds = std::atoi(argv[2]);
    const std::size_t bytes = static_cast<std::size_t>(std::atoll(argv[3]));
    const int gap = std::atoi(argv[4]);
    {
        const int fd = ::open(path.c_str(), O_RDWR | O_CREAT | O_TRUNC, 0600);
        if (fd < 0) Die("create");
        std::vector<char> zero(1 << 20, 0);
        for (std::uint64_t at = 0; at < kFileBytes; at += zero.size()) {
            if (::pwrite(fd, zero.data(), zero.size(), static_cast<off_t>(at)) < 0) Die("prewrite");
        }
        if (::fsync(fd) != 0) Die("fsync");
        ::close(fd);
    }
    Phase("one", path, 1, false, seconds, bytes, gap);
    Phase("two", path, 2, false, seconds, bytes, gap);
    Phase("twofd", path, 2, true, seconds, bytes, gap);
    Phase("one", path, 1, false, seconds, bytes, gap);  // again: the device's drift across the run
    for (std::size_t b : {std::size_t{4096}, std::size_t{16384}, std::size_t{65536}}) H5(path, b, 1500);
    ::unlink(path.c_str());
    return 0;
}
