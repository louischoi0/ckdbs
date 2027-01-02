// IO-AA-001-S3: B-ring, the disk seam's backend of one kernel completion
// queue a core (`storage/ring_disk_queue.hpp`,
// `instructions/v3.6.0/workorder-io-aa-001-completion-queue.md` §6's S3 row):
//
// - a request queued at the ask, handed to the kernel at phase 5 and found
//   done at phase 1, through a real scheduler whose readiness set holds the
//   queue's descriptor;
// - R3: a cancelled asker's buffer outlives its request - the slot stays in
//   flight until the completion is drained, and `Stop` waits for it;
// - a full queue makes the read where it is asked;
// - a queue the kernel refuses is a status naming the refusal (the server's
//   fall to B-thread is `expeditor_test.cpp`'s cell).
//
// Where the kernel refuses every queue (a container's default policy, S0),
// the cells that need one skip and say so; the refusal cell still runs.

#include <fcntl.h>
#include <poll.h>
#include <unistd.h>

#include <array>
#include <chrono>
#include <filesystem>
#include <memory>
#include <string>
#include <thread>

#include <gtest/gtest.h>

#include "kds/sched/clock.hpp"
#include "kds/sched/epoll_io_backend.hpp"
#include "kds/sched/scheduler.hpp"
#include "kds/storage/file_page_device.hpp"
#include "kds/storage/memory_page_device.hpp"
#include "kds/storage/ring_disk_queue.hpp"

namespace kds::storage {
namespace {

class RingDiskQueueTest : public ::testing::Test {
protected:
    void SetUp() override {
        dir_ = std::filesystem::temp_directory_path() /
               ("io-ring-" + std::to_string(::getpid()) + "-" +
                ::testing::UnitTest::GetInstance()->current_test_info()->name());
        std::filesystem::remove_all(dir_);
        std::filesystem::create_directories(dir_);
        auto opened = FilePageDevice::Open((dir_ / "data.db").string(), /*extent_pages=*/16);
        ASSERT_TRUE(opened.ok()) << opened.status().message();
        device_ = std::move(opened.value());
        ASSERT_TRUE(device_->EnsureCapacity(16).ok());
        std::array<std::byte, kPageSize> page{};
        for (PageId id = 0; id < 16; ++id) {
            page[0] = static_cast<std::byte>(id);
            ASSERT_TRUE(device_->WritePage(id, page).ok());
        }
    }
    void TearDown() override {
        queue_.reset();  // before the device: the queue stops first
        device_.reset();
        std::error_code ec;
        std::filesystem::remove_all(dir_, ec);
    }

    // A queue of `depth` slots for `cores` cores, or a skip naming the
    // kernel's refusal.
    bool Make(unsigned cores, unsigned depth) {
        auto made = RingDiskQueue::Create(*device_, cores, depth);
        if (!made.ok()) {
            refusal_ = made.status().message();
            return false;
        }
        queue_ = std::move(made.value());
        return true;
    }

    // Blocks on the core's descriptor until a completion is posted.
    bool CompletionPosted(std::uint32_t core) const {
        pollfd p{queue_->descriptor(core), POLLIN, 0};
        return ::poll(&p, 1, 10'000) == 1 && (p.revents & POLLIN) != 0;
    }

    std::filesystem::path dir_;
    std::unique_ptr<FilePageDevice> device_;
    std::unique_ptr<RingDiskQueue> queue_;
    std::string refusal_;
};

#define MAKE_OR_SKIP(cores, depth)                                              \
    do {                                                                        \
        if (!Make((cores), (depth))) GTEST_SKIP() << "no queue here: " << refusal_; \
    } while (0)

TEST_F(RingDiskQueueTest, ARequestLeavesAtSubmitAndIsDoneOnlyOnceItsCompletionIsDrained) {
    MAKE_OR_SKIP(2, 4);
    EXPECT_TRUE(queue_->completes_later());
    EXPECT_STREQ(queue_->backend(), "ring");
    EXPECT_FALSE(queue_->SubmitPending(1)) << "R8: nothing queued is no call and no work";

    const sched::DiskQueue::Ticket ticket = queue_->SubmitWarm(5, /*core=*/1);
    EXPECT_FALSE(ticket.done()) << "the read was made at the ask";
    EXPECT_EQ(queue_->in_flight(1), 1u);
    EXPECT_EQ(queue_->in_flight(0), 0u) << "another core's queue took the request (R2)";
    EXPECT_FALSE(queue_->SubmitPending(1)) << "the kernel took less than was queued";
    ASSERT_TRUE(CompletionPosted(1)) << "the core's descriptor never read ready";
    EXPECT_FALSE(queue_->Drain(0));
    EXPECT_FALSE(ticket.done()) << "done before the asker's core drained it";
    EXPECT_TRUE(queue_->Drain(1));
    EXPECT_TRUE(ticket.done());
    EXPECT_EQ(queue_->in_flight(1), 0u);
    EXPECT_EQ(queue_->submitted(), 1u);
    EXPECT_EQ(queue_->completed(), 1u);
    EXPECT_EQ(queue_->full(), 0u);
}

TEST_F(RingDiskQueueTest, ARefusedSubmissionIsSaidOnceAndCountedEachTime) {
    MAKE_OR_SKIP(1, 4);
    MemoryLogSink sink;
    const SystemWallClock wall;
    Logger logger(&sink, wall, LogLevel::kWarn);
    queue_->SetLogger(&logger);

    // Another file under the queue's descriptor: `io_uring_enter` refuses it.
    const int fd = queue_->descriptor(0);
    const int kept = ::dup(fd);
    ASSERT_GE(kept, 0);
    const int null = ::open("/dev/null", O_RDONLY | O_CLOEXEC);
    ASSERT_GE(null, 0);
    ASSERT_GE(::dup2(null, fd), 0);
    const sched::DiskQueue::Ticket first = queue_->SubmitWarm(1, 0);
    EXPECT_FALSE(queue_->SubmitPending(0));
    const sched::DiskQueue::Ticket second = queue_->SubmitWarm(2, 0);
    EXPECT_FALSE(queue_->SubmitPending(0));
    ASSERT_GE(::dup2(kept, fd), 0);
    ::close(kept);
    ::close(null);

    EXPECT_TRUE(first.done() && second.done()) << "the reactor made the reads";
    const sched::DiskQueue& seam = *queue_;
    EXPECT_EQ(seam.submit_failures(), 2u);
    EXPECT_EQ(sink.lines.size(), 1u);
    queue_->SetLogger(nullptr);
}

TEST_F(RingDiskQueueTest, PhaseFiveSubmitsAndPhaseOneDrainsOnARealReactor) {
    MAKE_OR_SKIP(1, 4);
    auto backend = sched::EpollIoBackend::Create();
    ASSERT_TRUE(backend.ok()) << backend.status().message();
    sched::SystemClock clock;
    sched::Scheduler scheduler(clock, backend.value());
    RingDiskQueue* ring = queue_.get();
    int drains = 0;
    ASSERT_TRUE(scheduler
                    .RegisterIoHandler(ring->descriptor(0), sched::IoInterest::kReadable,
                                       [&](const sched::IoEvent&) { drains += ring->Drain(0); })
                    .ok());
    scheduler.SetSubmitHook([ring] { return ring->SubmitPending(0); });

    const sched::DiskQueue::Ticket ticket = ring->SubmitWarm(9, /*core=*/0);
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (!ticket.done() && std::chrono::steady_clock::now() < deadline) scheduler.RunOnce();
    EXPECT_TRUE(ticket.done()) << "the reactor never submitted or never drained";
    EXPECT_EQ(drains, 1);
    EXPECT_EQ(ring->completed(), 1u);
    // The page is where a read that does not wait finds it.
    std::array<std::byte, kPageSize> out{};
    bool would_wait = true;
    ASSERT_TRUE(device_->ReadPageNoWait(9, out, &would_wait).ok());
    EXPECT_FALSE(would_wait);
    EXPECT_EQ(out[0], std::byte{9});
    ASSERT_TRUE(scheduler.UnregisterIoHandler(ring->descriptor(0)).ok());
}

TEST_F(RingDiskQueueTest, ACancelledAskersBufferOutlivesItsRequest) {
    // R3: the asker drops its ticket (a cancel, a deadline); the slot - and
    // the buffer the kernel writes - stays in flight until its completion is
    // drained, and only then is free.
    MAKE_OR_SKIP(1, 2);
    { (void)queue_->SubmitWarm(3, /*core=*/0); }
    EXPECT_EQ(queue_->in_flight(0), 1u);
    (void)queue_->SubmitPending(0);
    ASSERT_TRUE(CompletionPosted(0));
    EXPECT_EQ(queue_->in_flight(0), 1u) << "the slot was freed before its completion was drained";
    EXPECT_TRUE(queue_->Drain(0));
    EXPECT_EQ(queue_->in_flight(0), 0u);

    // `Stop` with requests in flight - one handed to the kernel, one still
    // queued, both dropped - waits for both before the buffers go.
    { (void)queue_->SubmitWarm(4, /*core=*/0); }
    (void)queue_->SubmitPending(0);
    { (void)queue_->SubmitWarm(6, /*core=*/0); }
    EXPECT_EQ(queue_->in_flight(0), 2u);
    queue_->Stop();
    EXPECT_EQ(queue_->in_flight(0), 0u);
    EXPECT_EQ(queue_->completed(), queue_->submitted());
    EXPECT_EQ(queue_->submitted(), 3u);
    EXPECT_FALSE(queue_->completes_later());
    // Stopped, a request is made where it is asked.
    EXPECT_TRUE(queue_->SubmitWarm(7, /*core=*/0).done());
}

TEST_F(RingDiskQueueTest, StopWaitsForAReadWhoseSubmittingThreadHasExited) {
    // The server's shape at a stop: a core's reactor submitted, then its
    // thread was joined; `Stop` runs on another thread and must still find
    // the completion before the buffers go (R3).
    MAKE_OR_SKIP(2, 4);
    std::thread core1([&] {
        (void)queue_->SubmitWarm(8, /*core=*/1);
        (void)queue_->SubmitWarm(10, /*core=*/1);
        (void)queue_->SubmitPending(1);
        (void)queue_->SubmitWarm(11, /*core=*/1);  // queued, never submitted
    });
    core1.join();
    EXPECT_EQ(queue_->in_flight(1), 3u);
    queue_->Stop();
    EXPECT_EQ(queue_->in_flight(1), 0u);
    EXPECT_EQ(queue_->completed(), queue_->submitted());
    EXPECT_EQ(queue_->submitted(), 3u);
}

TEST_F(RingDiskQueueTest, AFullQueueMakesTheReadWhereItIsAsked) {
    MAKE_OR_SKIP(1, 2);
    const sched::DiskQueue::Ticket a = queue_->SubmitWarm(1, /*core=*/0);
    const sched::DiskQueue::Ticket b = queue_->SubmitWarm(2, /*core=*/0);
    const sched::DiskQueue::Ticket c = queue_->SubmitWarm(3, /*core=*/0);
    EXPECT_FALSE(a.done());
    EXPECT_FALSE(b.done());
    EXPECT_TRUE(c.done()) << "the third request waited for a slot";
    EXPECT_EQ(queue_->full(), 1u);
    EXPECT_EQ(queue_->submitted(), 2u);
    EXPECT_EQ(queue_->in_flight(0), 2u);
    (void)queue_->SubmitPending(0);
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (!(a.done() && b.done()) && std::chrono::steady_clock::now() < deadline) {
        if (CompletionPosted(0)) (void)queue_->Drain(0);
    }
    EXPECT_TRUE(a.done() && b.done());
    // A slot freed is taken again.
    EXPECT_FALSE(queue_->SubmitWarm(4, /*core=*/0).done());
    EXPECT_EQ(queue_->full(), 1u);
}

TEST_F(RingDiskQueueTest, APageTheDeviceNamesNoDescriptorForIsReadAtTheAsk) {
    MAKE_OR_SKIP(1, 2);
    // Past the capacity: `WarmTarget` says no, and nothing is queued.
    EXPECT_TRUE(queue_->SubmitWarm(1000, /*core=*/0).done());
    // A core the queue has no ring for, likewise.
    EXPECT_TRUE(queue_->SubmitWarm(2, /*core=*/5).done());
    EXPECT_EQ(queue_->submitted(), 0u);
    EXPECT_EQ(queue_->in_flight(0), 0u);
}

TEST(RingDiskQueueRefusalTest, AQueueTheKernelRefusesIsAStatusNamingTheRefusal) {
    auto made = MemoryPageDevice::Create(/*extent_pages=*/8, /*initial_pages=*/8);
    ASSERT_TRUE(made.ok());
    // Past `IORING_MAX_ENTRIES` (32768): every kernel that has the queue
    // refuses the setup (`EINVAL`), and one without it refuses it anyway.
    auto ring = RingDiskQueue::Create(*made.value(), /*cores=*/1, /*depth=*/1U << 20);
    ASSERT_FALSE(ring.ok());
    EXPECT_EQ(ring.status().code(), StatusCode::kUnsupported);
    EXPECT_NE(ring.status().message().find("io_uring: setup refused"), std::string::npos)
        << ring.status().message();
    EXPECT_FALSE(RingDiskQueue::Create(*made.value(), /*cores=*/0).ok());
}

}  // namespace
}  // namespace kds::storage
