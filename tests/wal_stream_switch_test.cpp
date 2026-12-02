#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <span>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "kds/sched/clock.hpp"
#include "kds/wal/durability.hpp"
#include "kds/wal/log_device.hpp"
#include "kds/wal/manager.hpp"
#include "kds/wal/memory_log_device.hpp"
#include "kds/wal/record.hpp"
#include "kds/wal/stream.hpp"

// DY's stream half (`instructions/v3.2.0/workorder-dy-segment-roll-off-the-latch.md`
// §7, P0.2, P3, P4; DY-R1, DY-R7): a shared stream's roll seals and switches
// - it enters the body the device built ahead and does no sync and no
// creation under the latch - and the entered segment is named by the first
// device sync that began after the switch. Three groups:
//
//   - the roll: which rolls switch and which stay the creating roll (an
//     unshared stream, no body ready, the bound on unnamed segments), and
//     what a switch leaves on the device;
//   - the durable point: a sync names before it publishes, and a switch that
//     lands inside a sync is not that sync's to publish (lemma A);
//   - the durability classes at each cut point of P3's table: a `strict` or
//     `group` commit acknowledged before a kill or a power cut is there
//     after the mount (DY-R7), and a `relaxed` commit in a segment no sync
//     has named is not, at a kill as at a power cut (DY-Q6 (a)).
//
// The device's own half - the adoption, the naming's order, the file device
// - is `wal_segment_adopt_test.cpp`'s.

namespace kds::wal {
namespace {

constexpr std::uint64_t kSegment = kMinSegmentSize;
constexpr Lsn kFirstOf1 = kSegment + kSegmentHeaderSize;

std::unique_ptr<MemoryLogDevice> Memory() {
    auto device = MemoryLogDevice::Create(kSegment);
    EXPECT_TRUE(device.ok());
    return std::move(device.value());
}

std::unique_ptr<WalStream> OpenStream(LogDevice& device, bool shared = true) {
    auto stream = WalStream::Open(&device, /*core_id=*/0, kDefaultRingCapacity, shared);
    EXPECT_TRUE(stream.ok()) << stream.status().message();
    return stream.ok() ? std::move(stream.value()) : nullptr;
}

const RecordSpec kFiller{RecordType::kHeapInsert, 1, 7, 0};

// Appends 512-byte records until the stream sits `slack` bytes or fewer
// from the end of segment `segment_no` - past half of it, so the next
// body was asked for.
void FillSegment(WalStream& stream, std::uint64_t segment_no, std::uint64_t slack = 4096) {
    const std::vector<std::byte> payload(512, std::byte{0x5A});
    while (stream.append_lsn() / kSegment < segment_no ||
           kSegment - stream.append_lsn() % kSegment > slack) {
        ASSERT_TRUE(stream.Append(kFiller, payload).ok());
    }
    ASSERT_EQ(stream.append_lsn() / kSegment, segment_no);
}

// A record that cannot fit the slack `FillSegment` left: the append rolls.
StatusOr<Lsn> AppendRolling(WalStream& stream, RollRecord* roll) {
    const std::vector<std::byte> payload(8192, std::byte{0x33});
    return stream.Append(kFiller, payload, roll);
}

std::ptrdiff_t LastIndexOf(const MemoryLogDevice& device, MemoryLogDevice::OpKind kind,
                           std::uint64_t segment_no) {
    const auto& trace = device.trace();
    for (std::ptrdiff_t i = static_cast<std::ptrdiff_t>(trace.size()) - 1; i >= 0; --i) {
        if (trace[static_cast<std::size_t>(i)].kind == kind &&
            trace[static_cast<std::size_t>(i)].segment_no == segment_no) {
            return i;
        }
    }
    return -1;
}

// ---- The roll ---------------------------------------------------------------

TEST(WalStreamSwitchTest, ASharedStreamsRollEntersTheBodyBuiltAheadWithNoSyncAndNoCreation) {
    auto device = Memory();
    auto stream = OpenStream(*device);
    ASSERT_NE(stream, nullptr);
    FillSegment(*stream, 0);
    const std::uint64_t syncs = device->stats().syncs;
    const Lsn durable = stream->durable_lsn();

    RollRecord roll;
    auto lsn = AppendRolling(*stream, &roll);
    ASSERT_TRUE(lsn.ok()) << lsn.status().message();
    EXPECT_EQ(lsn.value(), kFirstOf1);
    EXPECT_EQ(roll.segment_no, 1u);
    EXPECT_EQ(roll.create.body, BodyOutcome::kAdopted);
    EXPECT_FALSE(roll.at_bound);
    EXPECT_EQ(roll.sync_gate_ns, 0u);
    EXPECT_EQ(roll.sync_ns, 0u);
    EXPECT_EQ(roll.create_ns, 0u);
    EXPECT_EQ(roll.create.header_ns + roll.create.rename_ns + roll.create.dir_sync_ns, 0u);
    EXPECT_EQ(stream->roll_stat(RollStat::kRolls), 1u);
    EXPECT_EQ(stream->roll_stat(RollStat::kBodyAdopted), 1u);
    EXPECT_EQ(stream->roll_stat(RollStat::kAtBound), 0u);

    EXPECT_EQ(device->stats().syncs, syncs) << "no device sync under the roll";
    EXPECT_EQ(device->stats().segments_created, 1u) << "segment 0's alone";
    EXPECT_EQ(device->stats().segments_adopted, 1u);
    EXPECT_EQ(device->end_segment(), 2u);
    EXPECT_EQ(device->named_end(), 1u) << "the entered segment waits for a sync to name it";
    EXPECT_EQ(stream->durable_lsn(), durable) << "a switch publishes nothing";
    EXPECT_EQ(stream->flushed_lsn(), kFirstOf1);
    // P0.2's order: the seal's write returned before the adoption, so the
    // sync that names segment 1 counts it.
    const auto seal = LastIndexOf(*device, MemoryLogDevice::OpKind::kWrite, 0);
    const auto adopt = LastIndexOf(*device, MemoryLogDevice::OpKind::kAdopt, 1);
    ASSERT_GE(seal, 0);
    ASSERT_GE(adopt, 0);
    EXPECT_LT(seal, adopt);
    // The entered segment is written like any other.
    ASSERT_TRUE(stream->Flush().ok());
    std::vector<std::byte> header(kSegmentHeaderSize);
    ASSERT_TRUE(device->ReadAt(1, 0, header).ok());
    EXPECT_NE(header, std::vector<std::byte>(kSegmentHeaderSize)) << "its header is in it";
}

// P0.5: one thread, no latch - the roll is the creating one, whole.
TEST(WalStreamSwitchTest, AnUnsharedStreamKeepsTheCreatingRoll) {
    auto device = Memory();
    auto stream = OpenStream(*device, /*shared=*/false);
    ASSERT_NE(stream, nullptr);
    FillSegment(*stream, 0);
    const std::uint64_t syncs = device->stats().syncs;
    const Lsn durable = stream->durable_lsn();

    RollRecord roll;
    ASSERT_TRUE(AppendRolling(*stream, &roll).ok());
    EXPECT_NE(roll.create.body, BodyOutcome::kAdopted);
    EXPECT_EQ(device->stats().segments_adopted, 0u);
    EXPECT_EQ(device->stats().segments_created, 2u);
    EXPECT_EQ(device->stats().syncs, syncs + 1) << "the creating roll syncs what it leaves";
    EXPECT_EQ(device->named_end(), 2u);
    EXPECT_GT(stream->durable_lsn(), durable) << "and publishes it";
    EXPECT_EQ(stream->roll_stat(RollStat::kBodyAdopted), 0u);
}

TEST(WalStreamSwitchTest, ARollThatFindsNoBodyReadyIsTheCreatingRoll) {
    auto device = Memory();
    device->SetPrepareAhead(false);
    auto stream = OpenStream(*device);
    ASSERT_NE(stream, nullptr);
    FillSegment(*stream, 0);
    const std::uint64_t syncs = device->stats().syncs;

    RollRecord roll;
    ASSERT_TRUE(AppendRolling(*stream, &roll).ok());
    EXPECT_NE(roll.create.body, BodyOutcome::kAdopted);
    EXPECT_FALSE(roll.at_bound) << "not the bound: nothing was ready";
    EXPECT_EQ(device->stats().segments_adopted, 0u);
    EXPECT_EQ(device->stats().syncs, syncs + 1);
    EXPECT_EQ(device->named_end(), 2u);
}

// DY-Q7 (a): two segments may wait for a name. The roll that would make a
// third is the creating roll - its sync names the two - and the one after
// it switches again.
TEST(WalStreamSwitchTest, ARollAtTheBoundIsTheCreatingRollAndItsSyncNamesWhatWaited) {
    auto device = Memory();
    auto stream = OpenStream(*device);
    ASSERT_NE(stream, nullptr);
    RollRecord roll;
    for (std::uint64_t s = 0; s < kMaxUnnamedSegments; ++s) {
        FillSegment(*stream, s);
        roll = RollRecord{};
        ASSERT_TRUE(AppendRolling(*stream, &roll).ok());
        ASSERT_EQ(roll.create.body, BodyOutcome::kAdopted) << s;
    }
    EXPECT_EQ(device->named_end(), 1u);
    EXPECT_EQ(device->end_segment(), kMaxUnnamedSegments + 1);
    const Lsn durable = stream->durable_lsn();

    FillSegment(*stream, kMaxUnnamedSegments);
    roll = RollRecord{};
    ASSERT_TRUE(AppendRolling(*stream, &roll).ok());
    EXPECT_TRUE(roll.at_bound);
    EXPECT_NE(roll.create.body, BodyOutcome::kAdopted);
    EXPECT_EQ(stream->roll_stat(RollStat::kAtBound), 1u);
    EXPECT_EQ(stream->roll_stat(RollStat::kBodyAdopted), kMaxUnnamedSegments);
    EXPECT_EQ(device->named_end(), device->end_segment()) << "its sync named every one";
    EXPECT_EQ(device->stats().segments_named, kMaxUnnamedSegments);
    EXPECT_GT(stream->durable_lsn(), durable) << "and it published what it left";

    FillSegment(*stream, kMaxUnnamedSegments + 1);
    roll = RollRecord{};
    ASSERT_TRUE(AppendRolling(*stream, &roll).ok());
    EXPECT_EQ(roll.create.body, BodyOutcome::kAdopted);
    EXPECT_FALSE(roll.at_bound);
}

// The lead (DY-S2's premise run): before its first roll a stream asks for
// the next body half way through a segment, so a log that never fills one
// builds no second; once it has rolled it asks at each segment's first
// record, so the body has the whole segment's fill to be built in.
TEST(WalStreamSwitchTest, AStreamThatHasRolledAsksForTheNextBodyAtTheSegmentsFirstRecord) {
    const std::vector<std::byte> small(64, std::byte{0x11});
    {
        // Sealed short of half, before any roll: no body was asked for.
        auto device = Memory();
        auto stream = OpenStream(*device);
        ASSERT_NE(stream, nullptr);
        ASSERT_TRUE(stream->Append(kFiller, small).ok());
        ASSERT_TRUE(stream->Seal().ok());
        RollRecord roll;
        ASSERT_TRUE(stream->Append(kFiller, small, &roll).ok());
        EXPECT_NE(roll.create.body, BodyOutcome::kAdopted);
        EXPECT_EQ(device->stats().segments_adopted, 0u);
    }
    auto device = Memory();
    auto stream = OpenStream(*device);
    ASSERT_NE(stream, nullptr);
    FillSegment(*stream, 0);
    RollRecord roll;
    ASSERT_TRUE(AppendRolling(*stream, &roll).ok());
    ASSERT_EQ(roll.create.body, BodyOutcome::kAdopted);
    // Segment 1 holds one record and is sealed there, far short of half.
    ASSERT_TRUE(stream->Seal().ok());
    roll = RollRecord{};
    ASSERT_TRUE(stream->Append(kFiller, small, &roll).ok());
    EXPECT_EQ(roll.segment_no, 2u);
    EXPECT_EQ(roll.create.body, BodyOutcome::kAdopted) << "segment 2 was asked for at the roll";
}

// ---- The durable point ------------------------------------------------------

TEST(WalStreamSwitchTest, TheFirstSyncAfterASwitchNamesTheSegmentBeforeItPublishes) {
    auto device = Memory();
    auto stream = OpenStream(*device);
    ASSERT_NE(stream, nullptr);
    FillSegment(*stream, 0);
    RollRecord roll;
    ASSERT_TRUE(AppendRolling(*stream, &roll).ok());
    ASSERT_EQ(roll.create.body, BodyOutcome::kAdopted);

    ASSERT_TRUE(stream->Sync().ok());
    const Lsn durable = stream->durable_lsn();
    EXPECT_EQ(durable, stream->flushed_lsn());
    EXPECT_GT(durable, kFirstOf1);
    EXPECT_EQ(device->named_end(), 2u);
    EXPECT_EQ(device->stats().segments_named, 1u);

    // What was published is there after a power cut.
    device->Crash();
    stream.reset();
    auto again = OpenStream(*device);
    ASSERT_NE(again, nullptr);
    EXPECT_EQ(again->append_lsn(), durable);
}

// A log device that runs a callback after one successful sync, on the
// syncing thread and before the sync returns to its caller: where a roll on
// another core lands for a syncer that has already captured its watermark.
class SyncThenDevice final : public LogDevice {
public:
    explicit SyncThenDevice(MemoryLogDevice& inner) : inner_(inner) {}
    void After(std::function<void()> then) { then_ = std::move(then); }

    std::uint64_t segment_size() const noexcept override { return inner_.segment_size(); }
    std::uint64_t first_segment() const noexcept override { return inner_.first_segment(); }
    std::uint64_t end_segment() const noexcept override { return inner_.end_segment(); }
    Status CreateSegment(std::uint64_t n, std::span<const std::byte> header) override {
        return inner_.CreateSegment(n, header);
    }
    void PrepareSegment(std::uint64_t n, std::span<const std::byte> header = {}) override {
        inner_.PrepareSegment(n, header);
    }
    Adoption AdoptPrepared(std::uint64_t n, std::span<const std::byte> header) override {
        return inner_.AdoptPrepared(n, header);
    }
    Status WriteAt(std::uint64_t n, std::uint64_t off, std::span<const std::byte> in) override {
        return inner_.WriteAt(n, off, in);
    }
    Status ReadAt(std::uint64_t n, std::uint64_t off, std::span<std::byte> out) override {
        return inner_.ReadAt(n, off, out);
    }
    Status Sync() override {
        Status s = inner_.Sync();
        if (s.ok() && then_) {
            auto then = std::move(then_);
            then_ = nullptr;
            then();
        }
        return s;
    }
    Status DetachBelow(std::uint64_t n) override { return inner_.DetachBelow(n); }
    Status ReclaimDetached() override { return inner_.ReclaimDetached(); }
    std::uint64_t segments_removed() const noexcept override { return inner_.segments_removed(); }

private:
    MemoryLogDevice& inner_;
    std::function<void()> then_;
};

// Lemma A, at the snapshot rule: a syncer publishes the watermark it read
// before its device sync began. A switch that lands after that sync's pass
// moved `flushed_lsn` into a segment the sync neither made durable nor
// named; publishing the moved value would acknowledge what a power cut
// takes back.
TEST(WalStreamSwitchTest, ASwitchThatLandsInsideASyncIsNotThatSyncsToPublish) {
    auto memory = Memory();
    SyncThenDevice device(*memory);
    auto stream = OpenStream(device);
    ASSERT_NE(stream, nullptr);
    FillSegment(*stream, 0);

    RollRecord roll;
    device.After([&] {
        // Another core's work, while this sync is returning: the roll, and a
        // flush into the entered segment.
        ASSERT_TRUE(AppendRolling(*stream, &roll).ok());
        ASSERT_TRUE(stream->Flush().ok());
    });
    ASSERT_TRUE(stream->Sync().ok());
    ASSERT_EQ(roll.create.body, BodyOutcome::kAdopted);
    ASSERT_GT(stream->flushed_lsn(), kFirstOf1);
    const Lsn durable = stream->durable_lsn();
    EXPECT_LT(durable, kSegment) << "the watermark read before the sync, in segment 0";
    EXPECT_EQ(memory->named_end(), 1u) << "segment 1 was entered after the sync's pass";

    memory->Crash();
    stream.reset();
    auto again = OpenStream(*memory);
    ASSERT_NE(again, nullptr);
    EXPECT_GE(again->append_lsn(), durable) << "nothing published was taken back";
    EXPECT_EQ(memory->end_segment(), 1u);
}

// ---- The durability classes, at each cut point ------------------------------

enum class Cut { kPower, kKill };

struct Rig {
    std::unique_ptr<MemoryLogDevice> device = Memory();
    sched::ManualClock clock;
    std::unique_ptr<WalManager> wal;

    Rig() {
        WalManagerConfig config;
        config.shared_stream = true;
        auto opened = WalManager::Open(device.get(), clock, /*core_id=*/0, config);
        EXPECT_TRUE(opened.ok()) << opened.status().message();
        if (opened.ok()) wal = std::move(opened.value());
    }
    WalStream& stream() { return *wal->stream(); }
    // Fills segment `segment_no` and rolls out of it by a switch.
    void SwitchOutOf(std::uint64_t segment_no) {
        FillSegment(stream(), segment_no);
        RollRecord roll;
        ASSERT_TRUE(AppendRolling(stream(), &roll).ok());
        ASSERT_EQ(roll.create.body, BodyOutcome::kAdopted);
    }
    // The crash, and the mount's log: where its scan ends.
    Lsn MountAfter(Cut cut) {
        if (cut == Cut::kPower) {
            device->Crash();
        } else {
            device->Crash(MemoryLogDevice::kKeepEverything);
        }
        wal.reset();
        auto mounted = OpenStream(*device);
        return mounted != nullptr ? mounted->append_lsn() : 0;
    }
};

// DY-R7: `strict` is not affected. The commit's own sync began after the
// switch, so it named the segment before the commit was acknowledged.
TEST(WalStreamSwitchTest, AStrictCommitInAnEnteredSegmentIsThereAfterAKillAndAfterAPowerCut) {
    for (const Cut cut : {Cut::kPower, Cut::kKill}) {
        Rig rig;
        ASSERT_NE(rig.wal, nullptr);
        rig.SwitchOutOf(0);
        ASSERT_EQ(rig.device->named_end(), 1u);
        auto commit = rig.wal->Commit(11, DurabilityClass::kStrict);
        ASSERT_TRUE(commit.ok()) << commit.status().message();
        const Lsn end = rig.stream().append_lsn();  // the commit record's end
        ASSERT_GT(end, kFirstOf1);
        EXPECT_GE(rig.wal->durable_lsn(), end);
        EXPECT_EQ(rig.device->named_end(), 2u);
        EXPECT_GE(rig.MountAfter(cut), end) << static_cast<int>(cut);
    }
}

// DY-R7: nor is `group`. Its acknowledgement is the durable point passing
// the commit, which no sync that began before the switch can publish.
TEST(WalStreamSwitchTest, AGroupCommitMadeDurableInAnEnteredSegmentIsThereAfterAKillAndAPowerCut) {
    for (const Cut cut : {Cut::kPower, Cut::kKill}) {
        Rig rig;
        ASSERT_NE(rig.wal, nullptr);
        rig.SwitchOutOf(0);
        auto commit = rig.wal->Commit(12, DurabilityClass::kGroup);
        ASSERT_TRUE(commit.ok()) << commit.status().message();
        const Lsn end = rig.stream().append_lsn();
        EXPECT_FALSE(rig.wal->IsDurable(commit.value())) << "not acknowledged yet";
        EXPECT_EQ(rig.device->named_end(), 1u);
        ASSERT_TRUE(rig.wal->EnsureDurable(commit.value()).ok());
        EXPECT_TRUE(rig.wal->IsDurable(commit.value()));
        EXPECT_GE(rig.wal->durable_lsn(), end);
        EXPECT_EQ(rig.device->named_end(), 2u);
        EXPECT_GE(rig.MountAfter(cut), end) << static_cast<int>(cut);
    }
}

// DY-Q6 (a), stated: a `relaxed` commit is acknowledged at its append, and
// one flushed into a segment no sync has named is gone after a process kill
// - as after a power cut - because the mount reads no unnamed segment. Its
// window is the sync interval at either. In a named segment a flushed
// record survives the kill as it did, and after the window's sync it
// survives both.
TEST(WalStreamSwitchTest, ARelaxedCommitInAnUnnamedSegmentIsLostAtAKillUntilASyncNamesIt) {
    {
        Rig rig;
        ASSERT_NE(rig.wal, nullptr);
        rig.SwitchOutOf(0);
        auto commit = rig.wal->Commit(13, DurabilityClass::kRelaxed);
        ASSERT_TRUE(commit.ok());
        ASSERT_TRUE(rig.stream().Flush().ok());  // handed to the device, unsynced
        EXPECT_EQ(rig.MountAfter(Cut::kKill), kSegment) << "the run ends at segment 0's seal";
    }
    {
        // The same commit in a named segment: the kill keeps it.
        Rig rig;
        ASSERT_NE(rig.wal, nullptr);
        auto commit = rig.wal->Commit(13, DurabilityClass::kRelaxed);
        ASSERT_TRUE(commit.ok());
        const Lsn end = rig.stream().append_lsn();
        ASSERT_TRUE(rig.stream().Flush().ok());
        EXPECT_GE(rig.MountAfter(Cut::kKill), end);
    }
    for (const Cut cut : {Cut::kPower, Cut::kKill}) {
        // After the window's sync: there, whatever the crash.
        Rig rig;
        ASSERT_NE(rig.wal, nullptr);
        rig.SwitchOutOf(0);
        auto commit = rig.wal->Commit(13, DurabilityClass::kRelaxed);
        ASSERT_TRUE(commit.ok());
        const Lsn end = rig.stream().append_lsn();
        ASSERT_TRUE(rig.wal->SyncAll().ok());
        EXPECT_GE(rig.MountAfter(cut), end) << static_cast<int>(cut);
    }
}

// P3's second row: the power is cut inside the sync that would have named
// the entered segment, after its `fdatasync`s and before the rename. The
// commit waiting on that sync was never acknowledged - the log stopped -
// and every commit acknowledged before it is there.
TEST(WalStreamSwitchTest, ACommitWhoseSyncIsCutBeforeTheNameIsRefusedAndEveryEarlierOneIsThere) {
    Rig rig;
    ASSERT_NE(rig.wal, nullptr);
    auto earlier = rig.wal->Commit(21, DurabilityClass::kStrict);
    ASSERT_TRUE(earlier.ok());
    rig.SwitchOutOf(0);

    rig.device->CutNextNamingSync(0);
    auto cut = rig.wal->Commit(22, DurabilityClass::kStrict);
    EXPECT_FALSE(cut.ok()) << "its sync failed: not acknowledged";
    EXPECT_TRUE(rig.stream().stopped()) << "DY-R2: a failed naming stops the log";
    EXPECT_LT(rig.wal->durable_lsn(), kSegment) << "nothing in the entered segment was published";

    const Lsn end = rig.MountAfter(Cut::kPower);
    EXPECT_GT(end, earlier.value());
    EXPECT_EQ(end, kSegment) << "segment 0 whole and sealed; segment 1 never had a name";
    EXPECT_EQ(rig.device->end_segment(), 1u);
}

// P3's third row: the cut falls between two names. The lower segment is
// named and whole - its `fdatasync` returned before any name - and the
// higher one is gone; no run with a gap is left for the mount.
TEST(WalStreamSwitchTest, ACutBetweenTwoNamesLeavesTheLowerSegmentWholeAndNoGap) {
    Rig rig;
    ASSERT_NE(rig.wal, nullptr);
    auto earlier = rig.wal->Commit(31, DurabilityClass::kStrict);
    ASSERT_TRUE(earlier.ok());
    rig.SwitchOutOf(0);
    auto relaxed = rig.wal->Commit(32, DurabilityClass::kRelaxed);
    ASSERT_TRUE(relaxed.ok());
    rig.SwitchOutOf(1);
    ASSERT_EQ(rig.device->named_end(), 1u);
    ASSERT_EQ(rig.device->end_segment(), 3u);

    rig.device->CutNextNamingSync(1);
    EXPECT_FALSE(rig.wal->Commit(33, DurabilityClass::kStrict).ok());
    EXPECT_TRUE(rig.stream().stopped());

    const Lsn end = rig.MountAfter(Cut::kPower);
    EXPECT_EQ(rig.device->end_segment(), 2u);
    EXPECT_EQ(end, 2 * kSegment) << "segment 1 whole and sealed";
    EXPECT_GT(end, relaxed.value()) << "what its fdatasync covered is there";
    EXPECT_GT(end, earlier.value());
}

// DY-R2 through the stream: a naming that fails is the sync's failure, and
// the sync's failure stops the log - no later sync publishes over it.
TEST(WalStreamSwitchTest, AFailedNamingSyncStopsTheLog) {
    auto device = Memory();
    auto stream = OpenStream(*device);
    ASSERT_NE(stream, nullptr);
    FillSegment(*stream, 0);
    RollRecord roll;
    ASSERT_TRUE(AppendRolling(*stream, &roll).ok());
    ASSERT_EQ(roll.create.body, BodyOutcome::kAdopted);
    const Lsn durable = stream->durable_lsn();

    device->CutNextNamingSync(0);
    EXPECT_FALSE(stream->Sync().ok());
    EXPECT_TRUE(stream->stopped());
    EXPECT_EQ(stream->durable_lsn(), durable);
    EXPECT_FALSE(stream->Sync().ok());
    EXPECT_FALSE(stream->Append(kFiller, std::vector<std::byte>(64)).ok());
}

}  // namespace
}  // namespace kds::wal
