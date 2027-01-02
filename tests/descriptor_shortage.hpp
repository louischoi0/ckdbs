#pragma once

// A process out of file descriptors, for the cells that ask what a listener
// and the log do then (`tcp_server_test.cpp`, `kwp_load_server_test.cpp`,
// `file_log_device_test.cpp`).

#include <sys/resource.h>
#include <unistd.h>

#include <atomic>
#include <cerrno>
#include <cstdint>
#include <vector>

#include <gtest/gtest.h>

#include "kds/sched/io_backend.hpp"

namespace kds::testing_descriptors {

// Lowers the soft limit to the lowest free descriptor number, so every call
// that needs a new one fails `EMFILE` until `End` or the destructor.
class Shortage {
public:
    Shortage() {
        EXPECT_EQ(::getrlimit(RLIMIT_NOFILE, &saved_), 0);
        const int lowest_free = ::dup(0);
        EXPECT_GE(lowest_free, 0);
        ::close(lowest_free);
        struct ::rlimit low = saved_;
        low.rlim_cur = static_cast<rlim_t>(lowest_free);
        EXPECT_EQ(::setrlimit(RLIMIT_NOFILE, &low), 0);
        errno = 0;
        EXPECT_EQ(::dup(0), -1);
        EXPECT_EQ(errno, EMFILE);
    }
    ~Shortage() { End(); }
    Shortage(const Shortage&) = delete;
    Shortage& operator=(const Shortage&) = delete;
    void End() { (void)::setrlimit(RLIMIT_NOFILE, &saved_); }

private:
    struct ::rlimit saved_ {};
};

// Counts a reactor's turns: one `PollReady` each.
class CountingIoBackend final : public sched::IoBackend {
public:
    explicit CountingIoBackend(sched::IoBackend& inner) : inner_(inner) {}
    Status Register(sched::IoHandle h, sched::IoInterest i) override {
        return inner_.Register(h, i);
    }
    Status Modify(sched::IoHandle h, sched::IoInterest i) override { return inner_.Modify(h, i); }
    Status Unregister(sched::IoHandle h) override { return inner_.Unregister(h); }
    Status PollReady(int timeout_ms, std::vector<sched::IoEvent>& out) override {
        polls_.fetch_add(1);
        return inner_.PollReady(timeout_ms, out);
    }
    std::uint64_t polls() const { return polls_.load(); }

private:
    sched::IoBackend& inner_;
    std::atomic<std::uint64_t> polls_{0};
};

}  // namespace kds::testing_descriptors
