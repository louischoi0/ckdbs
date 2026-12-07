// GC-S1 (`instructions/v3.6.0/workorder-gc-commit-wait-outside-the-sync.md`):
// a parked commit's wait, cut into its five spans (`stats/commit_span.hpp`).
//
// The span log's cells note events by hand and read them back. The manager's
// cells run one thread on a manual clock, with a device that advances the
// clock by a stated time in each write and each sync, so every span is an
// exact number: the park to the drain, the write, the wait for the sync, the
// sync, the resume - and the shapes that have fewer cuts (a record another
// flush wrote, one already written or durable at the park, an inline sync,
// a roll's sync, an event lost). One cell has two threads and a held device
// write, for the wait-out's tally. The served cells read the views and
// `SHOW META` on a one-core instance and on the two-core rig.

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <thread>
#include <vector>

#include <gtest/gtest.h>

#include "kds/base/contention.hpp"
#include "kds/base/current_core.hpp"
#include "kds/sched/clock.hpp"
#include "kds/sched/coro.hpp"
#include "kds/sched/task.hpp"
#include "kds/sched/wait_state.hpp"
#include "kds/sched/waker_table.hpp"
#include "kds/server/session.hpp"
#include "kds/stats/commit_span.hpp"
#include "kds/wal/commit_span_log.hpp"
#include "kds/wal/durability.hpp"
#include "kds/wal/manager.hpp"
#include "kds/wal/memory_log_device.hpp"
#include "kds/wal/record.hpp"
#include "kds/wal/stream.hpp"
#include "sim/instance.hpp"
#include "two_core_rig.hpp"
#include "view_text.hpp"

namespace kds::wal {
namespace {

using namespace std::chrono_literals;
using stats::CommitSpan;

constexpr std::uint64_t kUs = 1'000;  // nanoseconds
constexpr std::uint64_t kWriteNs = 30 * kUs;
constexpr std::uint64_t kSyncNs = 400 * kUs;

bool Eventually(const std::function<bool()>& pred) {
    const auto deadline = std::chrono::steady_clock::now() + 5s;
    while (!pred()) {
        if (std::chrono::steady_clock::now() > deadline) return false;
        std::this_thread::sleep_for(1ms);
    }
    return true;
}

std::uint64_t SlotTally(std::uint32_t core, Tally t) {
    return detail::g_contention[core % detail::kContentionSlots]
        .tallies[static_cast<std::size_t>(t)]
        .load(std::memory_order_relaxed);
}

// The calling thread's span totals: a test thread's are its own.
const sched::CommitSpanTotals& Booked() { return sched::WaitTotals().commit_spans; }
const sched::EventTotals& Span(CommitSpan s) {
    return Booked().spans[static_cast<std::size_t>(s)];
}
std::uint64_t SpanNs(CommitSpan s) { return Span(s).total_ns.get(); }
std::uint64_t SpanSumNs() {
    std::uint64_t sum = 0;
    for (const sched::EventTotals& e : Booked().spans) sum += e.total_ns.get();
    return sum;
}

// A log device that takes a stated time: each write and each sync advances
// the manual clock (where one is given) by `write_ns` and `sync_ns`. A write
// can be held, for the cell that needs one in flight.
class TimedDevice final : public LogDevice {
public:
    TimedDevice(LogDevice& inner, sched::ManualClock* clock) : inner_(inner), clock_(clock) {}

    std::uint64_t write_ns = 0;
    std::uint64_t sync_ns = 0;

    void HoldWrites() {
        std::lock_guard<std::mutex> g(mu_);
        held_ = true;
    }
    void ReleaseWrites() {
        {
            std::lock_guard<std::mutex> g(mu_);
            held_ = false;
        }
        cv_.notify_all();
    }
    int parked_writes() const { return parked_.load(); }

    std::uint64_t segment_size() const noexcept override { return inner_.segment_size(); }
    std::uint64_t first_segment() const noexcept override { return inner_.first_segment(); }
    std::uint64_t end_segment() const noexcept override { return inner_.end_segment(); }
    Status CreateSegment(std::uint64_t n, std::span<const std::byte> h) override {
        return inner_.CreateSegment(n, h);
    }
    Status CreateSegmentTimed(std::uint64_t n, std::span<const std::byte> h,
                              SegmentCreateTiming& out) override {
        return inner_.CreateSegmentTimed(n, h, out);
    }
    void PrepareSegment(std::uint64_t n, std::span<const std::byte> header = {}) override {
        inner_.PrepareSegment(n, header);
    }
    Adoption AdoptPrepared(std::uint64_t n, std::span<const std::byte> header) override {
        return inner_.AdoptPrepared(n, header);
    }
    Status WriteAt(std::uint64_t n, std::uint64_t off, std::span<const std::byte> in) override {
        {
            std::unique_lock<std::mutex> g(mu_);
            if (held_) {
                parked_.fetch_add(1);
                cv_.wait(g, [this] { return !held_; });
            }
        }
        if (clock_ != nullptr) clock_->Advance(write_ns);
        return inner_.WriteAt(n, off, in);
    }
    Status ReadAt(std::uint64_t n, std::uint64_t off, std::span<std::byte> out) override {
        return inner_.ReadAt(n, off, out);
    }
    Status Sync() override {
        DeviceSyncTiming discarded;
        return SyncTimed(discarded);
    }
    Status SyncTimed(DeviceSyncTiming& out) override {
        if (clock_ != nullptr) clock_->Advance(sync_ns);
        return inner_.SyncTimed(out);
    }
    Status DetachBelow(std::uint64_t n) override { return inner_.DetachBelow(n); }
    Status ReclaimDetached() override { return inner_.ReclaimDetached(); }
    std::uint64_t segments_removed() const noexcept override { return inner_.segments_removed(); }

private:
    LogDevice& inner_;
    sched::ManualClock* clock_;
    std::mutex mu_;
    std::condition_variable cv_;
    bool held_ = false;
    std::atomic<int> parked_{0};
};

// A registry that kicks nobody: with one, an owning manager's drain hands
// its `group` sync to the writer, as every served core's does; without one
// it syncs on its own stack (`WalManager::DrainOnce`).
class NullWakers final : public sched::WakeRegistry {
public:
    void Register(std::uint32_t, std::atomic<std::uint8_t>*, const sched::Waker*) override {}
    void Kick(std::uint32_t) const noexcept override {}
    std::uint64_t kicks() const noexcept override { return 0; }
};

// One log on a manual clock: an owning manager, with a manual writer and an
// attached peer where asked. The device takes its stated times only once the
// log is open, so the open's own writes and syncs move no clock.
struct Log {
    NullWakers wakers;  // outlives the writer that reads it
    sched::ManualClock clock{1'000'000'000};
    std::unique_ptr<MemoryLogDevice> memory;
    std::optional<TimedDevice> device;
    std::unique_ptr<WalManager> owner;
    std::unique_ptr<WalManager> peer;

    void Open(bool writer, bool with_peer = false) {
        auto created = MemoryLogDevice::Create(kMinSegmentSize);
        ASSERT_TRUE(created.ok()) << created.status().message();
        memory = std::move(created.value());
        device.emplace(*memory, &clock);
        WalManagerConfig config;
        config.shared_stream = writer;
        auto opened = WalManager::Open(&*device, clock, /*core_id=*/0, config);
        ASSERT_TRUE(opened.ok()) << opened.status().message();
        owner = std::move(opened.value());
        owner->stream()->spans().SetClockForTest(&clock);
        if (writer) {
            owner->StartWriter(WalWriter::Threading::kManual);
            owner->SetWakeRegistry(&wakers);
        }
        if (with_peer) {
            auto attached =
                WalManager::Attach(owner->stream(), owner->writer(), clock, /*core_id=*/1);
            ASSERT_TRUE(attached.ok()) << attached.status().message();
            peer = std::move(attached.value());
        }
        device->write_ns = kWriteNs;
        device->sync_ns = kSyncNs;
        sched::ResetWaitContext();
    }
    void Advance(std::uint64_t us) { clock.Advance(us * kUs); }
};

TEST(CommitSpanLogTest, AReadFindsTheFirstEventAboveAnLsnFromANumberOn) {
    CommitSpanLog log;
    log.NoteWrite(10, 100, 130);
    log.NoteWrite(20, 200, 260);
    log.NoteWrite(30, 300, 390);
    EXPECT_EQ(log.writes(), 3u);
    EXPECT_EQ(log.syncs(), 0u);
    EXPECT_EQ(log.dropped(), 0u);

    CommitSpanLog::Event e;
    ASSERT_EQ(log.FirstWriteAbove(15, 0, &e), CommitSpanLog::Find::kFound);
    EXPECT_EQ(e.lsn, 20u);
    EXPECT_EQ(e.begin_ns, 200u);
    EXPECT_EQ(e.end_ns, 260u);
    // An event's LSN is the first one it does not cover.
    ASSERT_EQ(log.FirstWriteAbove(20, 0, &e), CommitSpanLog::Find::kFound);
    EXPECT_EQ(e.lsn, 30u);
    // From a number on: the events below it are not read.
    ASSERT_EQ(log.FirstWriteAbove(5, 2, &e), CommitSpanLog::Find::kFound);
    EXPECT_EQ(e.lsn, 30u);
    EXPECT_EQ(log.FirstWriteAbove(30, 0, &e), CommitSpanLog::Find::kNotYet);
    EXPECT_EQ(log.FirstWriteAbove(5, 3, &e), CommitSpanLog::Find::kNotYet);
    // The rings are apart.
    EXPECT_EQ(log.FirstSyncAbove(5, 0, &e), CommitSpanLog::Find::kNotYet);
    log.NoteSync(25, 400, 800);
    ASSERT_EQ(log.FirstSyncAbove(5, 0, &e), CommitSpanLog::Find::kFound);
    EXPECT_EQ(e.lsn, 25u);

    // Each noted event's length, once: 30 + 60 + 90 ns of writes.
    EXPECT_EQ(log.write_totals().count.get(), 3u);
    EXPECT_EQ(log.write_totals().total_ns.get(), 180u);
    EXPECT_EQ(log.write_totals().max_ns.get(), 90u);
    EXPECT_EQ(log.sync_totals().count.get(), 1u);
    EXPECT_EQ(log.sync_totals().total_ns.get(), 400u);
}

// GE-S1: a data-file sync is stamped on the log's clock, and a log sync is
// told whether one is in flight or ended within the window before it.
TEST(CommitSpanLogTest, ADataFileSyncIsNearWhileInFlightAndForTheWindowAfterItsEnd) {
    sched::ManualClock clock{1'000'000'000};
    CommitSpanLog log;
    log.SetClockForTest(&clock);
    EXPECT_FALSE(log.DataSyncNear(clock.Now())) << "none has run";

    const sched::MonoTimeNs begin = log.BeginDataSync();
    EXPECT_EQ(begin, 1'000'000'000u);
    clock.Advance(3'000'000);
    EXPECT_TRUE(log.DataSyncNear(clock.Now())) << "one is in flight";
    log.EndDataSync(begin);
    EXPECT_EQ(log.data_sync_totals().count.get(), 1u);
    EXPECT_EQ(log.data_sync_totals().total_ns.get(), 3'000'000u);
    // 3 ms is bucket 11: [2048, 4096) us.
    EXPECT_EQ(log.data_sync_totals().histogram[11].get(), 1u);

    EXPECT_TRUE(log.DataSyncNear(clock.Now())) << "it has just ended";
    clock.Advance(CommitSpanLog::kBesideDataSyncNs);
    EXPECT_TRUE(log.DataSyncNear(clock.Now())) << "the window's last instant";
    clock.Advance(1);
    EXPECT_FALSE(log.DataSyncNear(clock.Now())) << "one instant past the window";

    // A second one: in flight again, whatever the first one's end says.
    const sched::MonoTimeNs second = log.BeginDataSync();
    EXPECT_TRUE(log.DataSyncNear(clock.Now()));
    log.EndDataSync(second);
    EXPECT_EQ(log.data_sync_totals().count.get(), 2u);
}

// GE-S1: a log sync begun beside a data-file sync is totalled a second
// time, a part of `device_sync` and never beside it.
TEST(CommitSpanLogTest, ALogSyncBegunBesideADataFileSyncIsTotalledApart) {
    CommitSpanLog log;
    log.NoteSync(10, 100, 500, /*beside_data_sync=*/true);
    log.NoteSync(20, 600, 700, /*beside_data_sync=*/false);
    EXPECT_EQ(log.sync_totals().count.get(), 2u);
    EXPECT_EQ(log.sync_totals().total_ns.get(), 500u);
    EXPECT_EQ(log.sync_beside_data_totals().count.get(), 1u);
    EXPECT_EQ(log.sync_beside_data_totals().total_ns.get(), 400u);
    EXPECT_EQ(log.sync_beside_data_totals().max_ns.get(), 400u);
    // A write is never classified.
    log.NoteWrite(40, 900, 950);
    EXPECT_EQ(log.sync_beside_data_totals().count.get(), 1u);
}

// WAL-AF-001-S1: a sync's event carries whether its device call began beside
// a data-file sync, and its end is the end it was given.
TEST(CommitSpanLogTest, ASyncsEventCarriesWhetherItBeganBesideADataFileSync) {
    CommitSpanLog log;
    log.NoteSync(10, 100, 500, /*beside_data_sync=*/true);
    log.NoteSync(20, 600, 700, /*beside_data_sync=*/false);
    log.NoteWrite(40, 900, 950);

    CommitSpanLog::Event e;
    ASSERT_EQ(log.FirstSyncAbove(5, 0, &e), CommitSpanLog::Find::kFound);
    EXPECT_TRUE(e.beside_data);
    EXPECT_EQ(e.begin_ns, 100u);
    EXPECT_EQ(e.end_ns, 500u) << "the flag is not read as time";
    ASSERT_EQ(log.FirstSyncAbove(10, 0, &e), CommitSpanLog::Find::kFound);
    EXPECT_FALSE(e.beside_data);
    EXPECT_EQ(e.end_ns, 700u);
    ASSERT_EQ(log.FirstWriteAbove(0, 0, &e), CommitSpanLog::Find::kFound);
    EXPECT_FALSE(e.beside_data) << "a write is never classified";

    // By its number: the first is there, the third was never noted.
    ASSERT_TRUE(log.SyncNumbered(0, &e));
    EXPECT_EQ(e.lsn, 10u);
    EXPECT_TRUE(e.beside_data);
    EXPECT_FALSE(log.SyncNumbered(2, &e));
    // And one the ring has written over is not read as another's.
    for (std::uint64_t n = 0; n < CommitSpanLog::kEntries; ++n) log.NoteSync(100 + n, n, n + 1);
    EXPECT_FALSE(log.SyncNumbered(0, &e));
    ASSERT_TRUE(log.SyncNumbered(2, &e));
    EXPECT_EQ(e.lsn, 100u);
}

// WAL-AF-001-S1: a data-file sync carries the bytes it was given, in the
// bucket of its length.
TEST(CommitSpanLogTest, ADataFileSyncCarriesTheBytesWrittenBeforeIt) {
    sched::ManualClock clock{1'000'000'000};
    CommitSpanLog log;
    log.SetClockForTest(&clock);
    const sched::MonoTimeNs first = log.BeginDataSync();
    clock.Advance(3'000'000);  // bucket 11: [2048, 4096) us
    log.EndDataSync(first, 524'288);
    const sched::MonoTimeNs second = log.BeginDataSync();
    clock.Advance(3'000'000);
    log.EndDataSync(second);  // nothing written since
    EXPECT_EQ(log.data_sync_bytes()[11].get(), 524'288u);
    std::uint64_t all = 0;
    for (const sched::RelaxedU64& b : log.data_sync_bytes()) all += b.get();
    EXPECT_EQ(all, 524'288u);
}

// GE-S1: the bytes an event carried, by the bucket of its length.
TEST(CommitSpanLogTest, AnEventsBytesAreSummedByTheBucketOfItsLength) {
    CommitSpanLog log;
    // A ring's first event has nothing before it to stand above.
    log.NoteWrite(1'000'000, 0, 3'000);
    for (const sched::RelaxedU64& b : log.write_bytes()) EXPECT_EQ(b.get(), 0u);
    // 3 us long, bucket 1; then 5 ms long, bucket 12.
    log.NoteWrite(1'000'400, 10'000, 13'000);
    log.NoteWrite(1'001'200, 20'000, 5'020'000);
    EXPECT_EQ(log.write_bytes()[1].get(), 400u);
    EXPECT_EQ(log.write_bytes()[12].get(), 800u);

    // A sync covers what stands above the highest point a sync published
    // before it; one that publishes at or below it covers nothing new.
    log.NoteSync(1'000'400, 0, 3'000);
    log.NoteSync(1'001'200, 10'000, 13'000);
    log.NoteSync(1'000'900, 20'000, 23'000);
    log.NoteSync(1'001'200, 30'000, 33'000);
    log.NoteSync(1'001'500, 40'000, 5'040'000);
    EXPECT_EQ(log.sync_bytes()[1].get(), 800u);
    EXPECT_EQ(log.sync_bytes()[12].get(), 300u);
    // The rings are apart.
    EXPECT_EQ(log.write_bytes()[12].get(), 800u);
}

TEST(CommitSpanLogTest, AnEventWrittenOverIsLostAndNeverMisread) {
    CommitSpanLog log;
    for (std::uint64_t n = 0; n < CommitSpanLog::kEntries; ++n) log.NoteSync(n + 1, n, n + 1);
    CommitSpanLog::Event e;
    // A full ring still holds event 0.
    ASSERT_EQ(log.FirstSyncAbove(0, 0, &e), CommitSpanLog::Find::kFound);
    EXPECT_EQ(e.lsn, 1u);
    const Lsn newest = CommitSpanLog::kEntries + 1'000;
    log.NoteSync(newest, 5, 6);
    // Event 0's slot now holds event `kEntries`: a read from 0 says so
    // rather than answering with the newer event.
    EXPECT_EQ(log.FirstSyncAbove(0, 0, &e), CommitSpanLog::Find::kLost);
    ASSERT_EQ(log.FirstSyncAbove(0, 1, &e), CommitSpanLog::Find::kFound);
    EXPECT_EQ(e.lsn, 2u);
    EXPECT_EQ(e.number, 1u);
    ASSERT_EQ(log.FirstSyncAbove(newest - 1, 1, &e), CommitSpanLog::Find::kFound);
    EXPECT_EQ(e.lsn, newest);
    EXPECT_EQ(e.number, CommitSpanLog::kEntries);
}

// Two threads note on one ring at once - which the stream never does, and
// the ring does not rest on: a note that meets another in progress is
// dropped and counted, never waited for, so every note is either numbered or
// counted dropped. A reader beside them reads the oldest event the ring
// still holds, the slot the next note writes over, and never takes a torn
// event (each note's three fields agree).
TEST(CommitSpanLogTest, ConcurrentNotesAreNumberedOrCountedDropped) {
    CommitSpanLog log;
    constexpr std::uint64_t kNotes = 200'000;
    std::atomic<bool> stop{false};
    std::atomic<std::uint64_t> torn{0};
    std::thread reader([&] {
        CommitSpanLog::Event e;
        while (!stop.load(std::memory_order_acquire)) {
            const std::uint64_t head = log.syncs();
            const std::uint64_t oldest =
                head > CommitSpanLog::kEntries ? head - CommitSpanLog::kEntries + 1 : 0;
            if (log.FirstSyncAbove(0, oldest, &e) == CommitSpanLog::Find::kFound &&
                (e.begin_ns != e.lsn || e.end_ns != e.lsn + 1)) {
                torn.fetch_add(1, std::memory_order_relaxed);
            }
        }
    });
    const auto note = [&](std::uint64_t base) {
        for (std::uint64_t i = 1; i <= kNotes; ++i) log.NoteSync(base + i, base + i, base + i + 1);
    };
    std::thread a(note, std::uint64_t{0});
    std::thread b(note, std::uint64_t{1} << 40);
    a.join();
    b.join();
    stop.store(true, std::memory_order_release);
    reader.join();
    EXPECT_EQ(log.syncs() + log.dropped(), 2 * kNotes);
    EXPECT_EQ(log.sync_totals().count.get(), log.syncs());
    EXPECT_EQ(log.sync_totals().total_ns.get(), log.syncs()) << "every numbered note is 1 ns long";
    EXPECT_EQ(torn.load(), 0u);
}

// The whole wait, every cut made: 100 us to the drain, a 30 us write, 50 us
// until the writer's pass, a 400 us sync, 70 us to the resume.
TEST(CommitWaitSpansTest, AWaitIsCutAtItsDrainItsWriteAndItsSync) {
    Log log;
    log.Open(/*writer=*/true);
    CurrentCoreGuard core0(0);
    WalManager& m = *log.owner;
    const CommitSpanLog& events = m.stream()->spans();
    const std::uint64_t writes_before = events.write_totals().count.get();
    const std::uint64_t write_ns_before = events.write_totals().total_ns.get();
    const std::uint64_t syncs_before = events.sync_totals().count.get();
    const std::uint64_t sync_ns_before = events.sync_totals().total_ns.get();

    auto lsn = m.Commit(7, DurabilityClass::kGroup);
    ASSERT_TRUE(lsn.ok()) << lsn.status().message();
    const WalManager::CommitWaitStamp stamp = m.BeginCommitWait(lsn.value());
    EXPECT_FALSE(stamp.written);
    EXPECT_FALSE(stamp.durable);
    log.Advance(100);
    ASSERT_TRUE(m.DrainOnce().ok());
    EXPECT_FALSE(m.IsDurable(lsn.value())) << "the drain asks the writer; it does not sync";
    log.Advance(50);
    ASSERT_TRUE(m.writer()->StepManual());
    ASSERT_TRUE(m.IsDurable(lsn.value()));
    log.Advance(70);
    m.EndCommitWait(stamp);

    EXPECT_EQ(SpanNs(CommitSpan::kDrain), 100 * kUs);
    EXPECT_EQ(SpanNs(CommitSpan::kFlush), kWriteNs);
    EXPECT_EQ(SpanNs(CommitSpan::kSyncWait), 50 * kUs);
    EXPECT_EQ(SpanNs(CommitSpan::kSync), kSyncNs);
    EXPECT_EQ(SpanNs(CommitSpan::kResume), 70 * kUs);
    for (const sched::EventTotals& e : Booked().spans) EXPECT_EQ(e.count.get(), 1u);
    EXPECT_EQ(Span(CommitSpan::kSync).max_ns.get(), kSyncNs);
    // 400 us is bucket 8: [256, 512) us.
    EXPECT_EQ(Span(CommitSpan::kSync).histogram[8].get(), 1u);
    EXPECT_EQ(Booked().commits.get(), 1u);
    EXPECT_EQ(Booked().flush_write.count.get(), 1u);
    EXPECT_EQ(Booked().flush_write.total_ns.get(), kWriteNs);
    EXPECT_EQ(Booked().releasing_syncs.get(), 1u);
    EXPECT_EQ(Booked().written_before_drain.get(), 0u);
    EXPECT_EQ(Booked().unattributed.get(), 0u);
    EXPECT_EQ(Booked().roll_overlapped.get(), 0u);
    // The sync that covered it was the first to end after the park.
    EXPECT_EQ(Booked().syncs_waited[0].get(), 1u);
    EXPECT_EQ(Booked().syncs_waited[1].get(), 0u);

    // The device's own totals: one write and one sync more, each once.
    EXPECT_EQ(events.write_totals().count.get(), writes_before + 1);
    EXPECT_EQ(events.write_totals().total_ns.get(), write_ns_before + kWriteNs);
    EXPECT_EQ(events.sync_totals().count.get(), syncs_before + 1);
    EXPECT_EQ(events.sync_totals().total_ns.get(), sync_ns_before + kSyncNs);
    EXPECT_EQ(events.dropped(), 0u);
}

// GE-S1: the stream asks as its device call begins, so a sync that reaches
// the device while a data-file sync is in flight, or inside the window after
// one, is totalled beside it, and one past the window is not. No sync here
// waits at the gate, so the cell does not tell the device call's begin from
// the caller's call: that the question follows the gate is `SyncDevice`'s
// own comment, pinned by no cell.
TEST(CommitWaitSpansTest, TheStreamsSyncIsClassifiedAgainstTheDataFilesSyncs) {
    Log log;
    log.Open(/*writer=*/true);
    CurrentCoreGuard core0(0);
    WalManager& m = *log.owner;
    CommitSpanLog& events = m.stream()->spans();
    const auto sync_one = [&] {
        auto lsn = m.Commit(7, DurabilityClass::kGroup);
        ASSERT_TRUE(lsn.ok()) << lsn.status().message();
        ASSERT_TRUE(m.DrainOnce().ok());
        ASSERT_TRUE(m.writer()->StepManual());
        ASSERT_TRUE(m.IsDurable(lsn.value()));
    };
    const auto beside = [&] { return events.sync_beside_data_totals().count.get(); };
    const std::uint64_t syncs_before = events.sync_totals().count.get();
    ASSERT_EQ(beside(), 0u) << "no data-file sync has run";

    sync_one();
    EXPECT_EQ(beside(), 0u);

    const sched::MonoTimeNs data = events.BeginDataSync();
    sync_one();
    EXPECT_EQ(beside(), 1u) << "a data-file sync was in flight";
    EXPECT_EQ(events.sync_beside_data_totals().total_ns.get(), kSyncNs);
    events.EndDataSync(data);

    sync_one();
    EXPECT_EQ(beside(), 2u) << "one ended within the window";

    log.Advance(CommitSpanLog::kBesideDataSyncNs / kUs + 1);
    sync_one();
    EXPECT_EQ(beside(), 2u) << "the window has passed";
    EXPECT_EQ(events.sync_totals().count.get(), syncs_before + 4);
    // What the four syncs newly covered is booked in their bucket: 400 us
    // is bucket 8.
    EXPECT_GT(events.sync_bytes()[8].get(), 0u);
}

// A commit whose record is written after the writer took its target waits
// that pass's sync out and is covered by the next: two syncs end inside its
// wait, and the first one's time is its `w1_drain` (it ends before this
// commit's drain begins).
TEST(CommitWaitSpansTest, ACommitASyncEndsWithoutCoveringWaitsThroughTwo) {
    Log log;
    log.Open(/*writer=*/true);
    CurrentCoreGuard core0(0);
    WalManager& m = *log.owner;
    // An earlier commit is flushed and asked for; the writer has not run.
    auto earlier = m.Commit(6, DurabilityClass::kGroup);
    ASSERT_TRUE(earlier.ok());
    ASSERT_TRUE(m.DrainOnce().ok());
    auto lsn = m.Commit(7, DurabilityClass::kGroup);
    ASSERT_TRUE(lsn.ok());
    const WalManager::CommitWaitStamp stamp = m.BeginCommitWait(lsn.value());
    // The pass syncs up to what was asked: the earlier commit, not this one.
    ASSERT_TRUE(m.writer()->StepManual());
    ASSERT_TRUE(m.IsDurable(earlier.value()));
    ASSERT_FALSE(m.IsDurable(lsn.value()));
    ASSERT_TRUE(m.DrainOnce().ok());
    ASSERT_TRUE(m.writer()->StepManual());
    ASSERT_TRUE(m.IsDurable(lsn.value()));
    m.EndCommitWait(stamp);

    EXPECT_EQ(Booked().commits.get(), 1u);
    EXPECT_EQ(Booked().syncs_waited[0].get(), 0u);
    EXPECT_EQ(Booked().syncs_waited[1].get(), 1u);
    // The park, the first sync (400 us, before this commit's drain), the
    // drain's write (30 us), the covering sync (400 us).
    EXPECT_EQ(SpanNs(CommitSpan::kDrain), kSyncNs);
    EXPECT_EQ(SpanNs(CommitSpan::kFlush), kWriteNs);
    EXPECT_EQ(SpanNs(CommitSpan::kSyncWait), 0u);
    EXPECT_EQ(SpanNs(CommitSpan::kSync), kSyncNs);
}

// Two commits parked 10 us apart behind one drain: one write and one sync
// release both, and the sync is counted once.
TEST(CommitWaitSpansTest, TwoCommitsOneSyncReleasedAreTwoWaitsAndOneReleasingSync) {
    Log log;
    log.Open(/*writer=*/true);
    CurrentCoreGuard core0(0);
    WalManager& m = *log.owner;

    auto first = m.Commit(7, DurabilityClass::kGroup);
    ASSERT_TRUE(first.ok());
    const WalManager::CommitWaitStamp a = m.BeginCommitWait(first.value());
    log.Advance(10);
    auto second = m.Commit(8, DurabilityClass::kGroup);
    ASSERT_TRUE(second.ok());
    const WalManager::CommitWaitStamp b = m.BeginCommitWait(second.value());
    log.Advance(100);
    ASSERT_TRUE(m.DrainOnce().ok());
    log.Advance(50);
    ASSERT_TRUE(m.writer()->StepManual());
    log.Advance(70);
    m.EndCommitWait(a);
    m.EndCommitWait(b);

    EXPECT_EQ(Booked().commits.get(), 2u);
    EXPECT_EQ(Booked().releasing_syncs.get(), 1u);
    EXPECT_EQ(SpanNs(CommitSpan::kDrain), (110 + 100) * kUs);
    EXPECT_EQ(Span(CommitSpan::kDrain).max_ns.get(), 110 * kUs);
    EXPECT_EQ(SpanNs(CommitSpan::kFlush), 2 * kWriteNs);
    EXPECT_EQ(SpanNs(CommitSpan::kSyncWait), 2 * 50 * kUs);
    EXPECT_EQ(SpanNs(CommitSpan::kSync), 2 * kSyncNs);
    EXPECT_EQ(SpanNs(CommitSpan::kResume), 2 * 70 * kUs);
}

// Another core's flush takes the record before the parked commit's own core
// drains: the first span ends where that write began, and the time until
// this core asks the writer is the sync's wait.
TEST(CommitWaitSpansTest, ARecordAnotherFlushWroteEndsItsFirstSpanAtThatWrite) {
    Log log;
    log.Open(/*writer=*/true, /*with_peer=*/true);
    Lsn lsn = kNoLsn;
    WalManager::CommitWaitStamp stamp;
    {
        CurrentCoreGuard core1(1);
        auto staged = log.peer->Commit(11, DurabilityClass::kGroup);
        ASSERT_TRUE(staged.ok()) << staged.status().message();
        lsn = staged.value();
        stamp = log.peer->BeginCommitWait(lsn);
    }
    log.Advance(40);
    {
        CurrentCoreGuard core0(0);
        ASSERT_TRUE(log.owner->Flush().ok());
    }
    EXPECT_GT(log.owner->stream()->flushed_lsn(), lsn);
    log.Advance(25);
    {
        CurrentCoreGuard core1(1);
        ASSERT_TRUE(log.peer->DrainOnce().ok());
    }
    log.Advance(10);
    ASSERT_TRUE(log.owner->writer()->StepManual());
    log.Advance(5);
    {
        CurrentCoreGuard core1(1);
        log.peer->EndCommitWait(stamp);
    }

    EXPECT_EQ(SpanNs(CommitSpan::kDrain), 40 * kUs);
    EXPECT_EQ(SpanNs(CommitSpan::kFlush), kWriteNs);
    EXPECT_EQ(SpanNs(CommitSpan::kSyncWait), (25 + 10) * kUs);
    EXPECT_EQ(SpanNs(CommitSpan::kSync), kSyncNs);
    EXPECT_EQ(SpanNs(CommitSpan::kResume), 5 * kUs);
    EXPECT_EQ(Booked().written_before_drain.get(), 1u);
    EXPECT_EQ(Booked().flush_write.total_ns.get(), kWriteNs);
    EXPECT_EQ(Booked().commits.get(), 1u);
}

// A record already written when its commit parks has no drain and no write
// to wait for; one already durable has only its resume.
TEST(CommitWaitSpansTest, ARecordWrittenOrDurableAtThePark) {
    Log log;
    log.Open(/*writer=*/true, /*with_peer=*/true);
    CurrentCoreGuard core1(1);
    auto lsn = log.peer->Commit(11, DurabilityClass::kGroup);
    ASSERT_TRUE(lsn.ok());
    ASSERT_TRUE(log.owner->Flush().ok());
    const WalManager::CommitWaitStamp written = log.peer->BeginCommitWait(lsn.value());
    EXPECT_TRUE(written.written);
    EXPECT_FALSE(written.durable);
    log.Advance(20);
    ASSERT_TRUE(log.peer->DrainOnce().ok());
    log.Advance(10);
    ASSERT_TRUE(log.owner->writer()->StepManual());
    log.Advance(5);
    log.peer->EndCommitWait(written);

    EXPECT_EQ(SpanNs(CommitSpan::kDrain), 0u);
    EXPECT_EQ(SpanNs(CommitSpan::kFlush), 0u);
    EXPECT_EQ(SpanNs(CommitSpan::kSyncWait), 30 * kUs);
    EXPECT_EQ(SpanNs(CommitSpan::kSync), kSyncNs);
    EXPECT_EQ(SpanNs(CommitSpan::kResume), 5 * kUs);
    EXPECT_EQ(Booked().flush_write.count.get(), 0u) << "the write was before the wait";
    EXPECT_EQ(Booked().written_before_drain.get(), 0u);
    EXPECT_EQ(Booked().releasing_syncs.get(), 1u);
    EXPECT_EQ(Booked().commits.get(), 1u);

    // Durable already: the same record, parked on again.
    sched::ResetWaitContext();
    const WalManager::CommitWaitStamp durable = log.peer->BeginCommitWait(lsn.value());
    EXPECT_TRUE(durable.durable);
    log.Advance(9);
    log.peer->EndCommitWait(durable);
    EXPECT_EQ(SpanNs(CommitSpan::kResume), 9 * kUs);
    EXPECT_EQ(SpanSumNs(), 9 * kUs);
    EXPECT_EQ(Booked().releasing_syncs.get(), 0u);
    EXPECT_EQ(Booked().commits.get(), 1u);
}

// A manager with no writer syncs on its drain: the write and the sync are
// back to back, so nothing waits for the sync to begin.
TEST(CommitWaitSpansTest, AnInlineSyncHasNoWaitForItsStart) {
    Log log;
    log.Open(/*writer=*/false);
    CurrentCoreGuard core0(0);
    WalManager& m = *log.owner;
    auto lsn = m.Commit(7, DurabilityClass::kGroup);
    ASSERT_TRUE(lsn.ok());
    const WalManager::CommitWaitStamp stamp = m.BeginCommitWait(lsn.value());
    log.Advance(100);
    ASSERT_TRUE(m.DrainOnce().ok());
    ASSERT_TRUE(m.IsDurable(lsn.value()));
    log.Advance(70);
    m.EndCommitWait(stamp);

    EXPECT_EQ(SpanNs(CommitSpan::kDrain), 100 * kUs);
    EXPECT_EQ(SpanNs(CommitSpan::kFlush), kWriteNs);
    EXPECT_EQ(SpanNs(CommitSpan::kSyncWait), 0u);
    EXPECT_EQ(SpanNs(CommitSpan::kSync), kSyncNs);
    EXPECT_EQ(SpanNs(CommitSpan::kResume), 70 * kUs);
    EXPECT_EQ(Booked().commits.get(), 1u);
    EXPECT_EQ(Booked().written_before_drain.get(), 0u);
}

// A wait that ends with no covering event - the log stopped, or the events
// were written over - books no span and is counted with its whole time.
TEST(CommitWaitSpansTest, AWaitWhoseEventsAreMissingIsCountedUnattributed) {
    Log log;
    log.Open(/*writer=*/true);
    CurrentCoreGuard core0(0);
    WalManager& m = *log.owner;
    auto lsn = m.Commit(7, DurabilityClass::kGroup);
    ASSERT_TRUE(lsn.ok());

    // No write and no sync at all: what a wait ended by the log's stop reads.
    const WalManager::CommitWaitStamp stopped = m.BeginCommitWait(lsn.value());
    log.Advance(33);
    m.EndCommitWait(stopped);
    EXPECT_EQ(Booked().unattributed.get(), 1u);
    EXPECT_EQ(Booked().unattributed_ns.get(), 33 * kUs);
    EXPECT_EQ(Booked().commits.get(), 0u);
    EXPECT_EQ(SpanSumNs(), 0u);

    // More events than the log holds between the park and the resume: the
    // write that covered the record, a sync that did, and then the write ring
    // lapped by events that would each read as covering it.
    CommitSpanLog& events = m.stream()->spans();
    const WalManager::CommitWaitStamp lapped = m.BeginCommitWait(lsn.value());
    const sched::MonoTimeNs t = events.Now();
    events.NoteWrite(lsn.value() + 1, t, t + kUs);
    events.NoteSync(lsn.value() + 1, t + kUs, t + 2 * kUs);
    for (std::uint64_t i = 0; i < CommitSpanLog::kEntries + 8; ++i) {
        events.NoteWrite(lsn.value() + 2 + i, t + 2 * kUs, t + 3 * kUs);
    }
    log.Advance(4);
    m.EndCommitWait(lapped);
    EXPECT_EQ(Booked().unattributed.get(), 2u);
    EXPECT_EQ(Booked().unattributed_ns.get(), 37 * kUs);
    EXPECT_EQ(Booked().commits.get(), 0u);
    EXPECT_EQ(Booked().releasing_syncs.get(), 0u);
    EXPECT_EQ(SpanSumNs(), 0u);
}

// WAL-AF-001-S1: a commit's `w4_sync` is booked a second time where the sync
// that covered it began beside a data-file sync, and its `w3_sync_wait` where
// the sync noted just before that one did and was still running inside it.
TEST(CommitWaitSpansTest, ACommitsSyncSpansAreBookedAgainBesideADataFileSync) {
    Log log;
    log.Open(/*writer=*/true);
    CurrentCoreGuard core0(0);
    WalManager& m = *log.owner;
    CommitSpanLog& events = m.stream()->spans();
    const auto wait_one = [&] {
        auto lsn = m.Commit(7, DurabilityClass::kGroup);
        ASSERT_TRUE(lsn.ok()) << lsn.status().message();
        const WalManager::CommitWaitStamp stamp = m.BeginCommitWait(lsn.value());
        ASSERT_TRUE(m.DrainOnce().ok());
        log.Advance(50);
        ASSERT_TRUE(m.writer()->StepManual());
        m.EndCommitWait(stamp);
    };

    // The covering sync reaches the device while a data-file sync is in
    // flight: its `w4_sync` is booked again, and nothing of `w3`.
    const sched::MonoTimeNs data = events.BeginDataSync();
    wait_one();
    events.EndDataSync(data);
    EXPECT_EQ(Booked().sync_beside_data.count.get(), 1u);
    EXPECT_EQ(Booked().sync_beside_data.total_ns.get(), kSyncNs);
    EXPECT_EQ(Booked().sync_wait_beside_data.count.get(), 0u);

    // Past the window: the sync before this commit's was beside a data sync
    // and ended before this commit's wait for a sync began, so neither row
    // moves.
    log.Advance(CommitSpanLog::kBesideDataSyncNs / kUs + 1);
    wait_one();
    EXPECT_EQ(Booked().sync_beside_data.count.get(), 1u);
    EXPECT_EQ(Booked().sync_wait_beside_data.count.get(), 0u);
    EXPECT_EQ(Booked().commits.get(), 2u);

    // A sync beside a data sync that does not cover the record runs inside
    // the commit's wait, and the next one covers it: `w3_sync_wait` is
    // booked again, whole, and `w4_sync` is not.
    auto lsn = m.Commit(7, DurabilityClass::kGroup);
    ASSERT_TRUE(lsn.ok());
    const WalManager::CommitWaitStamp stamp = m.BeginCommitWait(lsn.value());
    const sched::MonoTimeNs t = events.Now();
    events.NoteWrite(lsn.value() + 1, t, t + kUs);
    events.NoteSync(lsn.value(), t, t + 10 * kUs, /*beside_data_sync=*/true);
    events.NoteSync(lsn.value() + 1, t + 10 * kUs, t + 20 * kUs);
    log.Advance(25);
    m.EndCommitWait(stamp);
    EXPECT_EQ(Booked().commits.get(), 3u);
    EXPECT_EQ(Booked().sync_wait_beside_data.count.get(), 1u);
    EXPECT_EQ(Booked().sync_wait_beside_data.total_ns.get(), 9 * kUs);
    EXPECT_EQ(Booked().sync_beside_data.count.get(), 1u) << "the covering sync was not beside one";

    // The same shape with the sync before away from any data sync: nothing
    // is booked again.
    auto plain = m.Commit(7, DurabilityClass::kGroup);
    ASSERT_TRUE(plain.ok());
    const WalManager::CommitWaitStamp plain_stamp = m.BeginCommitWait(plain.value());
    const sched::MonoTimeNs u = events.Now();
    events.NoteWrite(plain.value() + 1, u, u + kUs);
    events.NoteSync(plain.value(), u, u + 10 * kUs);
    events.NoteSync(plain.value() + 1, u + 10 * kUs, u + 20 * kUs);
    log.Advance(25);
    m.EndCommitWait(plain_stamp);
    EXPECT_EQ(Booked().commits.get(), 4u);
    EXPECT_EQ(Booked().sync_wait_beside_data.count.get(), 1u);

    // And a sync beside a data sync that was called after the covering one
    // and served ahead of it at the gate ran inside `w4_sync`, not `w3`.
    auto late = m.Commit(7, DurabilityClass::kGroup);
    ASSERT_TRUE(late.ok());
    const WalManager::CommitWaitStamp late_stamp = m.BeginCommitWait(late.value());
    const sched::MonoTimeNs v = events.Now();
    events.NoteWrite(late.value() + 1, v, v + kUs);
    events.NoteSync(late.value(), v + 3 * kUs, v + 10 * kUs, /*beside_data_sync=*/true);
    events.NoteSync(late.value() + 1, v + 2 * kUs, v + 20 * kUs);
    log.Advance(25);
    m.EndCommitWait(late_stamp);
    EXPECT_EQ(Booked().commits.get(), 5u);
    EXPECT_EQ(Booked().sync_wait_beside_data.count.get(), 1u);
}

// A commit its core drained more than `kDrainEpochs` times under has lost its
// drain's stamp: nothing of it is booked - no span and no releasing sync -
// while one drained exactly that many times still has it.
TEST(CommitWaitSpansTest, AWaitDrainedPastTheStampsHeldIsUnattributedWhole) {
    Log log;
    log.Open(/*writer=*/true);
    CurrentCoreGuard core0(0);
    WalManager& m = *log.owner;
    auto lsn = m.Commit(7, DurabilityClass::kGroup);
    ASSERT_TRUE(lsn.ok());
    const WalManager::CommitWaitStamp first = m.BeginCommitWait(lsn.value());
    log.Advance(10);
    ASSERT_TRUE(m.DrainOnce().ok());
    ASSERT_TRUE(m.writer()->StepManual());
    ASSERT_TRUE(m.IsDurable(lsn.value()));
    // Each later park opens one more drain epoch at the drain after it.
    const auto park_and_drain = [&] {
        (void)m.BeginCommitWait(lsn.value());
        ASSERT_TRUE(m.DrainOnce().ok());
    };
    // The drain above was the first after `first`'s park; 255 more.
    for (std::uint64_t i = 2; i <= 256; ++i) park_and_drain();

    m.EndCommitWait(first);
    EXPECT_EQ(Booked().commits.get(), 1u) << "256 drains: the stamp is still held";
    EXPECT_EQ(Booked().releasing_syncs.get(), 1u);
    EXPECT_EQ(SpanNs(CommitSpan::kDrain), 10 * kUs);

    sched::ResetWaitContext();
    park_and_drain();  // the 257th
    m.EndCommitWait(first);
    EXPECT_EQ(Booked().unattributed.get(), 1u);
    EXPECT_EQ(Booked().commits.get(), 0u);
    EXPECT_EQ(Booked().releasing_syncs.get(), 0u);
    EXPECT_EQ(SpanSumNs(), 0u);
}

// An event noted before the park whose watermark moves after it is numbered
// below the counts the park read, and is found all the same: the commit's
// whole wait is then its resume, and the write's time before the park is no
// part of the wait.
TEST(CommitWaitSpansTest, AnEventNotedBeforeTheParkAndPublishedAfterIsFound) {
    Log log;
    log.Open(/*writer=*/true);
    CurrentCoreGuard core0(0);
    WalManager& m = *log.owner;
    auto lsn = m.Commit(7, DurabilityClass::kGroup);
    ASSERT_TRUE(lsn.ok());
    CommitSpanLog& events = m.stream()->spans();
    const sched::MonoTimeNs t = events.Now();
    log.Advance(30);
    // Noted, their watermarks not yet moved: what a commit parking between
    // another thread's note and its publish reads.
    events.NoteWrite(lsn.value() + 1, t, t + 20 * kUs);
    events.NoteSync(lsn.value() + 1, t + 21 * kUs, t + 29 * kUs);
    const WalManager::CommitWaitStamp stamp = m.BeginCommitWait(lsn.value());
    EXPECT_FALSE(stamp.written);
    EXPECT_FALSE(stamp.durable);
    log.Advance(12);
    m.EndCommitWait(stamp);

    EXPECT_EQ(Booked().commits.get(), 1u);
    EXPECT_EQ(Booked().unattributed.get(), 0u);
    EXPECT_EQ(Booked().releasing_syncs.get(), 1u);
    EXPECT_EQ(Booked().written_before_drain.get(), 1u);
    // The one sync it waited through is the covering one, noted before the
    // park: a 1, the bucket's second case.
    EXPECT_EQ(Booked().syncs_waited[0].get(), 1u);
    EXPECT_EQ(SpanNs(CommitSpan::kDrain), 0u);
    EXPECT_EQ(SpanNs(CommitSpan::kFlush), 0u);
    EXPECT_EQ(SpanNs(CommitSpan::kSyncWait), 0u);
    EXPECT_EQ(SpanNs(CommitSpan::kSync), 0u);
    EXPECT_EQ(SpanNs(CommitSpan::kResume), 12 * kUs);
    EXPECT_EQ(Booked().flush_write.count.get(), 1u);
    EXPECT_EQ(Booked().flush_write.total_ns.get(), 0u);
}

// A segment roll inside the wait: the roll's seal writes the record and the
// roll's sync makes it durable, the commit is counted as overlapped with its
// whole wait, and the spans still sum to that wait.
TEST(CommitWaitSpansTest, ARollInsideTheWaitIsCountedAndItsSyncReleasesTheCommit) {
    Log log;
    log.Open(/*writer=*/false);
    CurrentCoreGuard core0(0);
    WalManager& m = *log.owner;
    WalStream& stream = *m.stream();
    // 512-byte records to within 4 KiB of the segment's end, then made
    // durable, so the roll's flush carries the commit record and little else.
    const std::vector<std::byte> fill(512, std::byte{0x5A});
    while (kMinSegmentSize - stream.append_lsn() % kMinSegmentSize > 4096) {
        ASSERT_TRUE(stream.Append({RecordType::kHeapInsert, 1, 7, 0}, fill).ok());
    }
    ASSERT_TRUE(m.SyncAll().ok());
    sched::ResetWaitContext();
    const std::uint64_t rolls_before = stream.roll_stat(RollStat::kRolls);

    auto lsn = m.Commit(7, DurabilityClass::kGroup);
    ASSERT_TRUE(lsn.ok());
    const WalManager::CommitWaitStamp stamp = m.BeginCommitWait(lsn.value());
    log.Advance(10);
    // A record that cannot fit what is left of the segment: the append rolls.
    const std::vector<std::byte> big(8192, std::byte{0x33});
    ASSERT_TRUE(stream.Append({RecordType::kHeapInsert, 1, 7, 0}, big).ok());
    ASSERT_EQ(stream.roll_stat(RollStat::kRolls), rolls_before + 1);
    ASSERT_TRUE(m.IsDurable(lsn.value())) << "a roll syncs the segment it leaves";
    log.Advance(5);
    m.EndCommitWait(stamp);

    EXPECT_EQ(Booked().roll_overlapped.get(), 1u);
    EXPECT_EQ(Booked().commits.get(), 1u);
    EXPECT_EQ(Booked().unattributed.get(), 0u);
    EXPECT_EQ(Booked().written_before_drain.get(), 1u) << "the roll's seal wrote it, not a drain";
    EXPECT_EQ(SpanNs(CommitSpan::kDrain), 10 * kUs);
    EXPECT_GE(SpanNs(CommitSpan::kSync), kSyncNs);
    EXPECT_EQ(SpanNs(CommitSpan::kResume), 5 * kUs);
    EXPECT_EQ(SpanSumNs(), Booked().roll_overlapped_ns.get());
}

// Two threads: core 0's flush is held inside its device write, and core 1's
// drain, with a commit pending, finds the claim taken and waits it out. The
// wait-out is tallied on core 1, the write on core 0, and the parked commit's
// flush span is the held write.
TEST(CommitWaitSpansTest, ADrainThatWaitsOutAnotherFlushIsTallied) {
    auto memory = MemoryLogDevice::Create(kMinSegmentSize);
    ASSERT_TRUE(memory.ok()) << memory.status().message();
    TimedDevice device{*memory.value(), nullptr};
    sched::SystemClock clock;
    WalManagerConfig config;
    config.shared_stream = true;
    auto owner = WalManager::Open(&device, clock, /*core_id=*/0, config);
    ASSERT_TRUE(owner.ok()) << owner.status().message();
    owner.value()->StartWriter(WalWriter::Threading::kManual);
    auto peer = WalManager::Attach(owner.value()->stream(), owner.value()->writer(), clock,
                                   /*core_id=*/1);
    ASSERT_TRUE(peer.ok()) << peer.status().message();
    sched::ResetWaitContext();

    std::thread flusher;
    std::thread drainer;
    struct Unwind {
        TimedDevice& device;
        std::thread& flusher;
        std::thread& drainer;
        ~Unwind() {
            device.ReleaseWrites();
            if (flusher.joinable()) flusher.join();
            if (drainer.joinable()) drainer.join();
        }
    } unwind{device, flusher, drainer};

    Lsn lsn = kNoLsn;
    WalManager::CommitWaitStamp stamp;
    {
        CurrentCoreGuard core1(1);
        auto staged = peer.value()->Commit(11, DurabilityClass::kGroup);
        ASSERT_TRUE(staged.ok()) << staged.status().message();
        lsn = staged.value();
        stamp = peer.value()->BeginCommitWait(lsn);
    }
    const std::uint64_t outs_before = SlotTally(1, Tally::kWalFlushWaitOuts);
    const std::uint64_t out_ns_before = SlotTally(1, Tally::kWalFlushWaitOutNs);

    device.HoldWrites();
    flusher = std::thread([&] {
        CurrentCoreGuard core0(0);
        EXPECT_TRUE(owner.value()->Flush().ok());
    });
    ASSERT_TRUE(Eventually([&] { return device.parked_writes() >= 1; }));
    std::atomic<bool> entered{false};
    drainer = std::thread([&] {
        CurrentCoreGuard core1(1);
        entered.store(true, std::memory_order_release);
        EXPECT_TRUE(peer.value()->DrainOnce().ok());
    });
    ASSERT_TRUE(Eventually([&] { return entered.load(std::memory_order_acquire); }));
    std::this_thread::sleep_for(60ms);
    device.ReleaseWrites();
    flusher.join();
    drainer.join();

    EXPECT_GE(SlotTally(1, Tally::kWalFlushWaitOuts) - outs_before, 1u);
    // How long the drainer took to reach the spin is the host's: the time is
    // only read as counted.
    EXPECT_GT(SlotTally(1, Tally::kWalFlushWaitOutNs) - out_ns_before, 0u);

    ASSERT_TRUE(owner.value()->writer()->StepManual());
    ASSERT_TRUE(peer.value()->IsDurable(lsn));
    {
        CurrentCoreGuard core1(1);
        peer.value()->EndCommitWait(stamp);
    }
    EXPECT_EQ(Booked().commits.get(), 1u);
    EXPECT_EQ(Booked().written_before_drain.get(), 1u);
    EXPECT_GE(SpanNs(CommitSpan::kFlush), 50'000'000u);
    EXPECT_GE(Booked().flush_write.total_ns.get(), 50'000'000u);
}

// ---- Served ----------------------------------------------------------------

std::int64_t Meta(const std::string& meta, const std::string& name) {
    const auto value = testing_view::MetaField(meta, name);
    return value.has_value() ? std::stoll(*value) : -1;
}

// `column` of the view's row for `core` ("NULL" for the total rows) and `span`.
std::int64_t SpanCell(const testing_view::ViewText& view, const std::string& core,
                      const std::string& span, const std::string& column) {
    const std::size_t c = view.Col("core");
    const std::size_t s = view.Col("span");
    const std::size_t v = view.Col(column);
    for (const auto& row : view.rows) {
        if (row[c] == core && row[s] == span) return std::stoll(row[v]);
    }
    return -1;
}

// A one-core instance whose statements run on a thread bound to no core -
// the simulator's - books to totals no view reads: `sys.meta` has no
// `commit_wait` field and the views no core's row, but the total rows, the
// instance's device rows and the log's own fields are there. A bound core's
// rows are the rig cell's.
TEST(CommitWaitSpansTest, AnInstanceServesTheViewsAndTheLogsFields) {
    auto created = sim::SimInstance::Create();
    ASSERT_TRUE(created.ok()) << created.status().message();
    sim::SimInstance& db = *created.value();
    ASSERT_EQ(db.Execute("CREATE TABLE t (id int64, v int64)").rfind("ERR", 0), std::string::npos);
    for (int i = 0; i < 20; ++i) {
        ASSERT_EQ(db.Execute("INSERT INTO t VALUES (" + std::to_string(i) + ")").rfind("ERR", 0),
                  std::string::npos);
    }

    const std::string meta = db.Execute("SHOW META");
    for (const char* name :
         {"wal_span_notes_dropped", "wal_sync_tail_us", "wal_sync_rest_us",
          "contention_wal_flush_wait_outs", "contention_wal_flush_wait_out_us"}) {
        EXPECT_GE(Meta(meta, name), 0) << name;
    }
    EXPECT_EQ(Meta(meta, "cwf_commits"), -1) << "the thread is bound to no core";

    const testing_view::ViewText spans =
        testing_view::ReadViewText(db.Execute("SELECT * FROM sys.commit_wait_spans"));
    EXPECT_EQ(spans.columns,
              (std::vector<std::string>{"core", "span", "count", "total_us", "max_us"}));
    for (const char* span : stats::kCommitSpanNames) {
        EXPECT_EQ(SpanCell(spans, "NULL", span, "count"), 0) << span;
    }
    for (const char* row : {"flush_write", "commits", "unattributed", "written_before_drain",
                            "roll_overlapped", "releasing_syncs", "syncs_waited_1",
                            "syncs_waited_5_or_more", "w3_beside_data", "w4_beside_data"}) {
        EXPECT_EQ(SpanCell(spans, "NULL", row, "count"), 0) << row;
    }
    // The device's own rows are the instance's: every write and sync of the
    // log, whoever waited.
    EXPECT_GE(SpanCell(spans, "NULL", "device_write", "count"), 20);
    EXPECT_GE(SpanCell(spans, "NULL", "device_sync", "count"), 20);
    // GE-S1's two rows are served; the simulator's data syncer stamps
    // nothing (only a served instance's is given the log), so both are 0.
    EXPECT_EQ(SpanCell(spans, "NULL", "data_sync", "count"), 0);
    EXPECT_EQ(SpanCell(spans, "NULL", "device_sync_beside_data", "count"), 0);

    const testing_view::ViewText histogram =
        testing_view::ReadViewText(db.Execute("SELECT * FROM sys.commit_wait_span_histogram"));
    EXPECT_EQ(histogram.columns,
              (std::vector<std::string>{"core", "span", "bucket", "lo_us", "count", "bytes"}));
    std::int64_t device_syncs = 0;
    std::int64_t written = 0;
    std::int64_t covered = 0;
    for (const auto& row : histogram.rows) {
        EXPECT_EQ(row[histogram.Col("core")], "NULL");
        const std::string& span = row[histogram.Col("span")];
        const std::string& bytes = row[histogram.Col("bytes")];
        if (span != "device_sync" && span != "device_write") {
            EXPECT_EQ(bytes, "NULL") << span << ": only the log's writes and syncs carry bytes";
            continue;
        }
        ASSERT_NE(bytes, "NULL") << span;
        if (span == "device_sync") {
            device_syncs += std::stoll(row[histogram.Col("count")]);
            covered += std::stoll(bytes);
        } else {
            written += std::stoll(bytes);
        }
    }
    EXPECT_EQ(device_syncs, SpanCell(spans, "NULL", "device_sync", "count"));
    // Twenty inserts' records, less each ring's first event: what the
    // writes wrote and what the syncs covered, both above zero, and no sync
    // covers a byte no write wrote.
    EXPECT_GT(written, 0);
    EXPECT_GT(covered, 0);
    EXPECT_LE(covered, written + static_cast<std::int64_t>(kMinSegmentSize));
}

}  // namespace
}  // namespace kds::wal

namespace kds::server {
namespace {

using namespace std::chrono_literals;

struct Script {
    Session* session = nullptr;
    std::vector<std::string> lines;
    std::vector<DispatchOutcome> outs;
    std::function<bool()> go_pred;
    std::atomic<bool> go{false};
    std::atomic<std::size_t> done{0};
};

sched::Coro RunScript(CommandDispatcher& d, Script& s) {
    s.go_pred = [&s] { return s.go.load(std::memory_order_acquire); };
    {
        // A test driver standing in for a client: the reactor runs strict (CJ WE04, I2).
        sched::WaitScope rig_idle(stats::WaitEvent::kIdleClient);
        co_await sched::WaitUntil{&s.go_pred};
    }
    s.outs.resize(s.lines.size());
    for (std::size_t i = 0; i < s.lines.size(); ++i) {
        co_await d.DispatchAsync(s.lines[i], s.session, &s.outs[i]);
        s.done.store(i + 1, std::memory_order_release);
    }
    co_return Status::OK();
}

std::int64_t Cell(const testing_view::ViewText& view, const std::string& key_col,
                  const std::string& key, const std::string& core, const std::string& column) {
    const std::size_t c = view.Col("core");
    const std::size_t k = view.Col(key_col);
    const std::size_t v = view.Col(column);
    for (const auto& row : view.rows) {
        if (row[c] == core && row[k] == key) return std::stoll(row[v]);
    }
    return -1;
}

// Five `group` commits park on core 1 of the two-core rig and are released by
// the writer's syncs. Read from core 1's own session afterwards: every commit
// is in the spans or counted unattributed, the five spans carry the time
// `commit.wal_flush` booked for the same waits, and `SHOW META` prints the
// core's row.
TEST(CommitWaitSpansRigTest, ParkedCommitsOnAPeerCoreAreBookedBySpan) {
    auto opened = TwoCoreRig::Open({});
    ASSERT_TRUE(opened.ok()) << opened.status().message();
    std::unique_ptr<TwoCoreRig> rig = std::move(opened.value());
    CommandDispatcher& d = rig->core(1).dispatcher();
    ASSERT_EQ(d.Dispatch("CREATE TABLE t (id int64, v int64)").response.rfind("CREATED", 0), 0u);

    Session session;
    session.set_durability(wal::DurabilityClass::kGroup);
    Script script;
    script.session = &session;
    constexpr int kRows = 5;
    for (int i = 0; i < kRows; ++i) {
        script.lines.push_back("INSERT INTO t VALUES (" + std::to_string(i) + ")");
    }
    script.lines.push_back("SELECT * FROM sys.commit_wait_spans");
    script.lines.push_back("SELECT * FROM sys.commit_wait_span_histogram");
    script.lines.push_back("SELECT core, event, count, total_us FROM sys.wait_stats");
    script.lines.push_back("SHOW META");
    rig->core(1).scheduler().Submit(
        sched::MakeCoroTask(sched::SchedulingGroup::kForeground, RunScript(d, script)));
    struct StopAtExit {
        TwoCoreRig& rig;
        ~StopAtExit() { rig.Stop(); }
    } stop_at_exit{*rig};

    script.go.store(true, std::memory_order_release);
    rig->Start();
    ASSERT_TRUE(Within(10'000ms, [&] { return script.done.load() == script.lines.size(); }));
    for (int i = 0; i < kRows; ++i) {
        EXPECT_EQ(script.outs[i].response.rfind("INSERTED", 0), 0u) << script.outs[i].response;
    }
    const testing_view::ViewText spans = testing_view::ReadViewText(script.outs[kRows].response);
    const testing_view::ViewText histogram =
        testing_view::ReadViewText(script.outs[kRows + 1].response);
    const testing_view::ViewText waits =
        testing_view::ReadViewText(script.outs[kRows + 2].response);
    const std::string& meta = script.outs[kRows + 3].response;

    // Every parked commit is accounted for, on the core it parked on.
    const std::int64_t commits = Cell(spans, "span", "commits", "1", "count");
    const std::int64_t unattributed = Cell(spans, "span", "unattributed", "1", "count");
    EXPECT_EQ(commits + unattributed, kRows) << script.outs[kRows].response;
    EXPECT_GE(commits, 1) << "a cell in which no commit was booked reads nothing below";
    EXPECT_EQ(Cell(spans, "span", "commits", "0", "count"), 0);
    EXPECT_EQ(Cell(spans, "span", "commits", "NULL", "count"), commits);
    EXPECT_EQ(Cell(spans, "span", "roll_overlapped", "1", "count"), 0);
    EXPECT_GE(Cell(spans, "span", "releasing_syncs", "1", "count"), 1);
    EXPECT_LE(Cell(spans, "span", "releasing_syncs", "1", "count"), commits);
    EXPECT_GE(Cell(spans, "span", "device_sync", "NULL", "count"), 1);
    EXPECT_GE(Cell(spans, "span", "device_write", "NULL", "count"), 1);

    // The five spans are the same waits `commit.wal_flush` timed: the stamps
    // are just outside its scope, so the sum is at least its total (less each
    // row's truncation to a microsecond) and near it.
    std::int64_t sum_us = 0;
    for (const char* span : stats::kCommitSpanNames) {
        EXPECT_EQ(Cell(spans, "span", span, "1", "count"), commits) << span;
        sum_us += Cell(spans, "span", span, "1", "total_us");
        std::int64_t bucketed = 0;
        for (const auto& row : histogram.rows) {
            if (row[histogram.Col("core")] == "1" && row[histogram.Col("span")] == span) {
                bucketed += std::stoll(row[histogram.Col("count")]);
            }
        }
        EXPECT_EQ(bucketed, commits) << span;
    }
    const std::int64_t waited_us = Cell(waits, "event", "commit.wal_flush", "1", "total_us");
    EXPECT_EQ(Cell(waits, "event", "commit.wal_flush", "1", "count"), kRows);
    if (unattributed == 0) {
        EXPECT_GE(sum_us + 6, waited_us);
        EXPECT_LE(sum_us, waited_us + 500'000) << "the stamps sit beside the wait's scope";
    }

    // `SHOW META` on core 1 prints that core's row.
    const auto field = [&](const std::string& name) {
        const auto value = testing_view::MetaField(meta, name);
        return value.has_value() ? std::stoll(*value) : std::int64_t{-1};
    };
    EXPECT_EQ(field("cwf_commits"), commits);
    EXPECT_EQ(field("cwf_w4_sync_n"), commits);
    EXPECT_EQ(field("cwf_w4_sync_us"), Cell(spans, "span", "w4_sync", "1", "total_us"));
    EXPECT_EQ(field("cwf_unattributed"), unattributed);
    EXPECT_EQ(field("wal_span_notes_dropped"), 0);
}

}  // namespace
}  // namespace kds::server
