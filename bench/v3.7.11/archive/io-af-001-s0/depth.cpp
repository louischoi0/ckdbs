// IO-AF-001-S0: how long N scattered cold 8 KiB pages of the rig's file take, read
// one by one by the asker, or handed to T threads over one queue as B-thread's is
// (a mutex, a deque, a condition variable). Buffered reads, the page cache emptied
// of the file before each batch. No engine code is linked.
//     g++ -O2 -std=c++20 -pthread depth.cpp -o depth && ./depth <file> [willneed]
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <deque>
#include <mutex>
#include <random>
#include <thread>
#include <vector>

int main(int argc, char** argv) {
    const int fd = open(argv[1], O_RDONLY);
    struct stat st {};
    if (fd < 0 || fstat(fd, &st) != 0) return 1;
    std::mt19937 rng(11);
    std::uniform_int_distribution<off_t> page(2048, st.st_size / 8192 * 4 / 5);  // past the head, before the tail
    posix_fadvise(fd, 0, 0, POSIX_FADV_RANDOM);
    using Clock = std::chrono::steady_clock;
    if (argc > 2) {  // `willneed`: the kernel asked for each page, then the asker reads them all
        for (int n : {8, 64, 512}) {
            std::vector<double> asks, whole;
            for (int b = 0; b < (n == 512 ? 40 : 300); ++b) {
                std::vector<off_t> pages(n);
                for (off_t& p : pages) p = page(rng);
                posix_fadvise(fd, 0, 0, POSIX_FADV_DONTNEED);
                alignas(4096) char buf[8192];
                const auto t0 = Clock::now();
                for (off_t p : pages) posix_fadvise(fd, p * 8192, 8192, POSIX_FADV_WILLNEED);
                const auto t1 = Clock::now();
                for (off_t p : pages) {
                    if (pread(fd, buf, sizeof buf, p * 8192) != sizeof buf) return 1;
                }
                asks.push_back(std::chrono::duration<double, std::micro>(t1 - t0).count());
                whole.push_back(std::chrono::duration<double, std::micro>(Clock::now() - t0).count());
            }
            std::sort(asks.begin(), asks.end());
            std::sort(whole.begin(), whole.end());
            printf("| willneed, %.2f us an ask | %d pages | %.0f us | %.0f us | %.0f reads/s |\n",
                   asks[asks.size() / 2] / n, n, whole[whole.size() / 2],
                   whole[whole.size() * 99 / 100], n / whole[whole.size() / 2] * 1e6);
        }
        return 0;
    }
    for (unsigned threads : {0u, 1u, 2u, 4u, 8u, 16u, 32u}) {
        std::mutex mu;
        std::condition_variable cv;
        std::deque<off_t> queue;
        bool stop = false;
        std::atomic<int> left{0};
        std::vector<std::thread> pool;
        for (unsigned t = 0; t < threads; ++t) {
            pool.emplace_back([&] {
                alignas(4096) static thread_local char buf[8192];
                for (;;) {
                    std::unique_lock lock(mu);
                    cv.wait(lock, [&] { return stop || !queue.empty(); });
                    if (stop) return;
                    const off_t p = queue.front();
                    queue.pop_front();
                    lock.unlock();
                    if (pread(fd, buf, sizeof buf, p * 8192) != sizeof buf) std::abort();
                    left.fetch_sub(1);
                }
            });
        }
        for (int n : {8, 64, 512}) {
            std::vector<double> us;
            const int batches = n == 512 ? 40 : 300;
            for (int b = 0; b < batches; ++b) {
                std::vector<off_t> pages(n);
                for (off_t& p : pages) p = page(rng);
                posix_fadvise(fd, 0, 0, POSIX_FADV_DONTNEED);
                alignas(4096) char buf[8192];
                const auto t0 = Clock::now();
                if (threads == 0) {
                    for (off_t p : pages) {
                        if (pread(fd, buf, sizeof buf, p * 8192) != sizeof buf) return 1;
                    }
                } else {
                    left = n;
                    for (off_t p : pages) {
                        { std::lock_guard lock(mu); queue.push_back(p); }
                        cv.notify_one();
                    }
                    while (left.load() != 0) {}
                }
                us.push_back(std::chrono::duration<double, std::micro>(Clock::now() - t0).count());
            }
            std::sort(us.begin(), us.end());
            printf("| %u threads | %d pages | %.0f us | %.0f us | %.0f reads/s |\n", threads, n,
                   us[us.size() / 2], us[us.size() * 99 / 100], n / us[us.size() / 2] * 1e6);
        }
        { std::lock_guard lock(mu); stop = true; }
        cv.notify_all();
        for (auto& t : pool) t.join();
    }
}
