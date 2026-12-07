#include "kds/wal/record.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <vector>

#include <gtest/gtest.h>

#include "kds/base/siphash.hpp"
#include "kds/storage/crc32c.hpp"
#include "kds/wal/log_scanner.hpp"
#include "kds/wal/memory_log_device.hpp"
#include "kds/wal/stream.hpp"

// WAL-AB-001's format cells (`instructions/v3.6.0/wal-ab-001-s1-proof.md`
// §8): a record is accepted on a tag under its segment's key, a segment's
// header carries that key and its volume's identity, and the open's scrub
// leaves a marker where a torn record's header stood. Each cell names the
// lemma it pins and fails with that guard taken out.

namespace kds::wal {
namespace {

constexpr std::uint64_t kSegmentSize = kMinSegmentSize;

std::vector<std::byte> Pattern(std::size_t n, std::uint8_t seed) {
    std::vector<std::byte> bytes(n);
    for (std::size_t i = 0; i < n; ++i) bytes[i] = static_cast<std::byte>((i * 7u + seed) & 0xFF);
    return bytes;
}

RecordKey KeyNo(std::uint64_t n) {
    // Distinct, fixed keys: the cells are deterministic.
    return RecordKey{0x0123456789ABCDEFULL * (2 * n + 1), 0xF0E1D2C3B4A59687ULL ^ (n << 17)};
}

template <typename T>
void Put(std::span<std::byte> bytes, std::size_t offset, T value) {
    std::memcpy(bytes.data() + offset, &value, sizeof(T));
}

std::uint32_t CrcOfRecordBytes(std::span<const std::byte> record) {
    return storage::Crc32c(record.subspan(kRecordCrcCoverageOffset));
}

// Chooses the four bytes at `free_offset` so that the CRC32C of
// `bytes[kRecordCrcCoverageOffset, ...)` is `target`: the CRC is affine in
// its input, so 32 free bits reach every value (Gaussian elimination over
// GF(2)). This is the construction `known-gaps.md` KG-513 names.
void AimCrc(std::span<std::byte> bytes, std::size_t free_offset, std::uint32_t target) {
    std::memset(bytes.data() + free_offset, 0, 4);
    const std::uint32_t base = CrcOfRecordBytes(bytes);
    std::array<std::uint32_t, 32> column{};
    for (int bit = 0; bit < 32; ++bit) {
        bytes[free_offset + bit / 8] = static_cast<std::byte>(1u << (bit % 8));
        column[bit] = CrcOfRecordBytes(bytes) ^ base;
        bytes[free_offset + bit / 8] = std::byte{0};
    }
    // Reduce: `pivot[b]` is a combination of columns whose value has its
    // highest set bit at `b`, with the columns it combines in `uses`.
    std::array<std::uint32_t, 32> pivot{};
    std::array<std::uint32_t, 32> uses{};
    for (int bit = 0; bit < 32; ++bit) {
        std::uint32_t value = column[bit];
        std::uint32_t mask = 1u << bit;
        for (int b = 31; b >= 0 && value != 0; --b) {
            if ((value >> b & 1u) == 0) continue;
            if (pivot[b] == 0) {
                pivot[b] = value;
                uses[b] = mask;
                value = 0;
            } else {
                value ^= pivot[b];
                mask ^= uses[b];
            }
        }
    }
    std::uint32_t want = target ^ base;
    std::uint32_t chosen = 0;
    for (int b = 31; b >= 0; --b) {
        if ((want >> b & 1u) == 0) continue;
        ASSERT_NE(pivot[b], 0u) << "the four bytes do not span the CRC";
        want ^= pivot[b];
        chosen ^= uses[b];
    }
    Put<std::uint32_t>(bytes, free_offset, chosen);
    ASSERT_EQ(CrcOfRecordBytes(bytes), target);
}

RecordSpec HeapInsert(std::uint64_t txn_id) {
    return RecordSpec{RecordType::kHeapInsert, txn_id, 7, 0};
}

// ---- The tag (lemma F) ---------------------------------------------------

TEST(WalRecordTagTest, TheTagIsSipHashOfLsnCrcAndLength) {
    // Pinned against the function itself over the 16 bytes the spec names
    // (wal.md §4.2), so a change of the input's order or width is caught.
    const RecordKey key = KeyNo(1);
    const Lsn lsn = 0x0000123456789AB8ULL;
    const std::uint32_t crc = 0xDEADBEEF;
    const std::uint32_t len = 4096;
    unsigned char message[16];
    std::memcpy(message, &lsn, 8);
    std::memcpy(message + 8, &crc, 4);
    std::memcpy(message + 12, &len, 4);
    EXPECT_EQ(RecordTag(key, lsn, crc, len),
              static_cast<std::uint32_t>(SipHash24(key.k0, key.k1, message, sizeof(message))));
}

TEST(WalRecordTagTest, ARecordReadUnderAnotherKeyIsRefused) {
    // F1. The guard: the tag's comparison.
    const std::vector<std::byte> payload = Pattern(200, 1);
    std::vector<std::byte> buffer(EncodedRecordSize(payload.size()));
    const Lsn lsn = kSegmentHeaderSize;
    ASSERT_TRUE(EncodeRecord(KeyNo(1), buffer, HeapInsert(1), lsn, payload).ok());

    EXPECT_TRUE(DecodeRecord(KeyNo(1), buffer).ok());
    auto other = DecodeRecord(KeyNo(2), buffer);
    ASSERT_FALSE(other.ok());
    EXPECT_EQ(other.status().code(), StatusCode::kCorruption);

    RecordReader reader(KeyNo(2), buffer, lsn);
    EXPECT_FALSE(reader.Next().has_value());
    EXPECT_TRUE(reader.stopped_early());
    EXPECT_EQ(reader.end_lsn(), lsn);
}

TEST(WalRecordTagTest, TheLengthIsUnderTheTag) {
    // A record whose length field alone is changed to another legal length
    // is refused even where the bytes that length covers have the CRC the
    // tag was made over - the length is one of the tag's inputs.
    const std::vector<std::byte> payload = Pattern(64, 2);
    std::vector<std::byte> buffer(EncodedRecordSize(payload.size()) + 64);
    const std::size_t len = EncodedRecordSize(payload.size());
    ASSERT_TRUE(EncodeRecord(KeyNo(3), buffer, HeapInsert(1), 4096, payload).ok());
    const std::uint32_t crc = CrcOfRecordBytes(std::span(buffer).first(len));

    Put<std::uint32_t>(buffer, kRecordTotalLenOffset, static_cast<std::uint32_t>(len + 8));
    // The eight added bytes chosen so that the longer run has the old CRC.
    AimCrc(std::span(buffer).first(len + 8), len + 4, crc);
    EXPECT_FALSE(DecodeRecord(KeyNo(3), buffer).ok());
}

TEST(WalRecordTagTest, ARecordMovedToAnotherSegmentsSameOffsetIsRefusedTwice) {
    // F3 ((a1)). Encoded for segment 1 under its key; read at segment 2's
    // same offset under segment 2's key. The LSN test and the tag each
    // refuse it alone.
    const std::vector<std::byte> payload = Pattern(120, 3);
    std::vector<std::byte> buffer(EncodedRecordSize(payload.size()));
    const Lsn in_one = 1 * kSegmentSize + kSegmentHeaderSize;
    const Lsn in_two = 2 * kSegmentSize + kSegmentHeaderSize;
    ASSERT_TRUE(EncodeRecord(KeyNo(1), buffer, HeapInsert(1), in_one, payload).ok());

    // The tag alone: the right key for the bytes' own LSN, the wrong one.
    EXPECT_FALSE(DecodeRecord(KeyNo(2), buffer).ok());
    // The LSN alone: the record's own key, read where it does not sit.
    RecordReader by_lsn(KeyNo(1), buffer, in_two);
    EXPECT_FALSE(by_lsn.Next().has_value());
    EXPECT_TRUE(by_lsn.stopped_early());
}

// ---- The seed that was not built (proof §3) -------------------------------

// Six records of the lengths `seed_cancel.py` found, laid end to end at `e`,
// each "checksummed" by `sum(record)` into bytes 4 to 7; then the first 512
// bytes replaced by a planted sector whose header claims one record over
// all six, checksummed by `planted_sum` over the candidate as the planter
// sees it. Returns the candidate.
constexpr std::array<std::size_t, 6> kCancelLengths = {2544, 40, 5520, 3288, 2496, 1312};
constexpr std::size_t kCandidateLen = 15200;
constexpr std::size_t kSector = 512;

template <typename Sum>
std::vector<std::byte> SixRecords(Lsn e, Sum sum) {
    std::vector<std::byte> bytes(kCandidateLen);
    std::size_t at = 0;
    for (std::size_t i = 0; i < kCancelLengths.size(); ++i) {
        const std::span<std::byte> record = std::span(bytes).subspan(at, kCancelLengths[i]);
        for (std::size_t b = kRecordHeaderSize; b < record.size(); ++b) {
            record[b] = static_cast<std::byte>((b * 31u + i * 17u + 5u) & 0xFF);
        }
        Put<std::uint32_t>(record, kRecordTotalLenOffset,
                           static_cast<std::uint32_t>(kCancelLengths[i]));
        Put<Lsn>(record, kRecordLsnOffset, e + at);
        Put<std::uint8_t>(record, kRecordTypeOffset,
                          static_cast<std::uint8_t>(RecordType::kHeapInsert));
        Put<std::uint32_t>(record, kRecordTagOffset, sum(record, e + at));
        at += kCancelLengths[i];
    }
    EXPECT_EQ(at, kCandidateLen);
    return bytes;
}

std::array<std::byte, kSector> PlantedSector(Lsn e) {
    std::array<std::byte, kSector> sector{};
    for (std::size_t b = kRecordHeaderSize; b < kSector; ++b) sector[b] = std::byte{0x5A};
    Put<std::uint32_t>(sector, kRecordTotalLenOffset, static_cast<std::uint32_t>(kCandidateLen));
    Put<Lsn>(sector, kRecordLsnOffset, e);
    Put<std::uint8_t>(sector, kRecordTypeOffset,
                      static_cast<std::uint8_t>(RecordType::kHeapInsert));
    return sector;
}

TEST(WalRecordTagTest, ASeedInTheCrcCancelsOutOfAMixedCandidate) {
    // **The reason C1 is a tag and not a seeded CRC.** With a record's
    // checksum the CRC32C started from a per-segment seed, the planted
    // header's checksum - computed by a planter who takes the seed to be 0 -
    // is the right one under every seed: the six records' own checksum
    // fields lie inside what the candidate's checksum covers, and for these
    // lengths the seed's terms cancel.
    const Lsn e = kSegmentHeaderSize + 4096;
    const auto seeded = [](std::uint32_t seed) {
        return [seed](std::span<const std::byte> record, Lsn) {
            return storage::Crc32cExtend(seed, record.subspan(kRecordCrcCoverageOffset));
        };
    };
    const auto candidate = [&](std::uint32_t seed) {
        std::vector<std::byte> bytes = SixRecords(e, seeded(seed));
        const auto sector = PlantedSector(e);
        std::memcpy(bytes.data(), sector.data(), kSector);
        return bytes;
    };
    // What the planter computes, knowing every kept byte and no seed.
    const std::uint32_t planted = seeded(0)(candidate(0), e);
    for (std::uint32_t seed : {0x1u, 0x9E3779B9u, 0xFFFFFFFFu, 0x12345678u, 0xC0FFEE00u}) {
        EXPECT_EQ(seeded(seed)(candidate(seed), e), planted)
            << "the seed did not cancel, seed " << seed;
    }
    // The control: one length 8 bytes off and the seed shows.
    // (Not re-laid here; `bench/v3.6.4/archive/wal-ab-001/s1/` runs it.)
}

TEST(WalRecordTagTest, TheSameCandidateIsRefusedUnderEveryKey) {
    // F2 (lemma F). The same six records and the same planted sector on the
    // engine's codec: the planter's best tag - the true function, under a
    // key it guessed - is refused under every key it did not guess. The
    // guard: the tag in place of the seeded CRC above.
    const Lsn e = kSegmentHeaderSize + 4096;
    const auto tagged = [](const RecordKey& key) {
        return [key](std::span<const std::byte> record, Lsn lsn) {
            return RecordTag(key, lsn, CrcOfRecordBytes(record),
                             static_cast<std::uint32_t>(record.size()));
        };
    };
    const RecordKey guess{};
    for (std::uint64_t n = 1; n <= 64; ++n) {
        const RecordKey key = KeyNo(n);
        std::vector<std::byte> bytes = SixRecords(e, tagged(key));
        // The six are the stream's own and read back under its key.
        RecordReader genuine(key, bytes, e);
        std::size_t read = 0;
        while (genuine.Next().has_value()) ++read;
        ASSERT_EQ(read, kCancelLengths.size());

        auto sector = PlantedSector(e);
        std::memcpy(bytes.data(), sector.data(), kSector);
        Put<std::uint32_t>(bytes, kRecordTagOffset, tagged(guess)(bytes, e));
        EXPECT_TRUE(DecodeRecord(guess, bytes).ok());  // well-formed, to the planter
        EXPECT_FALSE(DecodeRecord(key, bytes).ok()) << "key " << n;
    }
}

// ---- The segment's header ---------------------------------------------------

SegmentHeaderFields HeaderOf(std::uint64_t segment_no) {
    SegmentHeaderFields f{};
    f.magic = kSegmentMagic;
    f.format_version = kSegmentFormatVersion;
    f.core_id = 0;
    f.segment_no = segment_no;
    f.start_lsn = segment_no * kSegmentSize;
    f.record_key = KeyNo(9);
    f.volume_id = 0x1122334455667788ULL;
    return f;
}

TEST(WalSegmentHeaderTest, TheKeyAndTheIdentityRoundTripAndAreUnderTheCrc) {
    // F4. One bit of the key or of the identity flipped: refused.
    std::vector<std::byte> block(kSegmentHeaderSize);
    ASSERT_TRUE(EncodeSegmentHeader(block, HeaderOf(3)).ok());
    auto decoded = DecodeSegmentHeader(block);
    ASSERT_TRUE(decoded.ok()) << decoded.status().message();
    EXPECT_EQ(decoded.value().record_key, KeyNo(9));
    EXPECT_EQ(decoded.value().volume_id, 0x1122334455667788ULL);

    for (std::size_t at : {kSegmentRecordKeyOffset, kSegmentRecordKeyOffset + 15,
                           kSegmentVolumeIdOffset, kSegmentVolumeIdOffset + 7,
                           kSegmentReservedOffset}) {
        std::vector<std::byte> damaged = block;
        damaged[at] ^= std::byte{0x10};
        EXPECT_FALSE(DecodeSegmentHeader(damaged).ok()) << "byte " << at;
    }
}

TEST(WalSegmentHeaderTest, TheEncoderLeavesNothingOfTheBlockItWasHanded) {
    // F5 ((a1) step 3): a recycled body's first block is the header's, and
    // no old byte of it survives the encoder.
    std::vector<std::byte> block(kSegmentHeaderSize, std::byte{0xFF});
    ASSERT_TRUE(EncodeSegmentHeader(block, HeaderOf(1)).ok());
    for (std::size_t b = kSegmentUsedSize; b < kSegmentHeaderSize; ++b) {
        ASSERT_EQ(block[b], std::byte{0}) << "byte " << b;
    }
}

TEST(WalSegmentHeaderTest, AVersionTwoHeaderIsRefusedByItsVersionNotAsDamage) {
    // F6. Version 2's header: 40 bytes, its CRC over bytes [0, 32). This
    // build's rule covers more, so the decoder must read the version first.
    std::vector<std::byte> block(kSegmentHeaderSize);
    Put<std::uint64_t>(block, kSegmentMagicOffset, kSegmentMagic);
    Put<std::uint32_t>(block, kSegmentFormatVersionOffset, 2);
    Put<std::uint64_t>(block, kSegmentNoOffset, 0);
    Put<std::uint32_t>(block, kSegmentCrcOffset,
                       storage::Crc32c(std::span(block).first(kSegmentCrcOffset)));
    auto decoded = DecodeSegmentHeader(block);
    ASSERT_FALSE(decoded.ok());
    EXPECT_NE(decoded.status().message().find("format_version 2"), std::string::npos)
        << decoded.status().message();
    EXPECT_EQ(decoded.status().message().find("crc"), std::string::npos)
        << decoded.status().message();
}

// ---- What the tag does not close (H8, KG-513) ---------------------------------

TEST(WalRecordTagTest, ATornRecordWhoseMixLiesInTheCrcsKernelIsStillAccepted) {
    // F12 (proof §6.1; `known-gaps.md` KG-513). **This cell pins a gap, not
    // a guard**: a record torn across sectors that keeps its first - so its
    // own length, tag and LSN - is accepted when the kept bytes and what
    // lies in the lost sectors carry the record's CRC. The tag is over the
    // CRC, and the CRC has no key, so the tag changes nothing here. The day
    // a guard for KG-513 lands this cell fails, and is rewritten with the
    // entry.
    constexpr std::size_t kKept = 512;  // the first sector
    const RecordKey key = KeyNo(4);
    const Lsn lsn = kSegmentHeaderSize;
    const std::size_t payload_size = 2000;  // 2,032 bytes with the header: no padding
    const std::size_t len = EncodedRecordSize(payload_size);
    ASSERT_EQ(len, kRecordHeaderSize + payload_size);
    const std::size_t free_at = len - 4;  // in the sectors the cut loses
    ASSERT_GT(free_at, kKept);

    // Over zeroes, by the record's own writer: its last four bytes aimed
    // so that the record's CRC is that of its first sector over zeroes.
    std::vector<std::byte> payload = Pattern(payload_size, 21);
    std::vector<std::byte> record(len);
    ASSERT_TRUE(EncodeRecord(key, record, HeapInsert(5), lsn, payload).ok());
    std::vector<std::byte> over_zeroes = record;
    std::memset(over_zeroes.data() + kKept, 0, len - kKept);
    AimCrc(record, free_at, CrcOfRecordBytes(over_zeroes));
    std::memcpy(payload.data() + payload_size - 4, record.data() + free_at, 4);
    ASSERT_TRUE(EncodeRecord(key, record, HeapInsert(5), lsn, payload).ok());
    std::memcpy(over_zeroes.data(), record.data(), kKept);
    ASSERT_NE(over_zeroes, record);
    auto zeroed = DecodeRecord(key, over_zeroes);
    ASSERT_TRUE(zeroed.ok()) << "a guard for KG-513 landed: " << zeroed.status().message();
    EXPECT_NE(std::vector<std::byte>(zeroed.value().payload.begin(), zeroed.value().payload.end()),
              payload)
        << "the record read is not the record written";

    // Over residue, by whoever laid the lost sectors' bytes and knew the
    // record's: any bytes, four of them aimed at the record's CRC.
    std::vector<std::byte> over_residue = record;
    const std::vector<std::byte> residue = Pattern(len - kKept, 77);
    std::memcpy(over_residue.data() + kKept, residue.data(), residue.size());
    AimCrc(over_residue, free_at, CrcOfRecordBytes(record));
    ASSERT_NE(over_residue, record);
    auto planted = DecodeRecord(key, over_residue);
    ASSERT_TRUE(planted.ok()) << "a guard for KG-513 landed: " << planted.status().message();
    EXPECT_NE(std::vector<std::byte>(planted.value().payload.begin(),
                                     planted.value().payload.end()),
              payload);

    // The same mixes under another key are refused: what is accepted is
    // the stream's own header, never a foreign one (lemma F).
    EXPECT_FALSE(DecodeRecord(KeyNo(5), over_zeroes).ok());
    EXPECT_FALSE(DecodeRecord(KeyNo(5), over_residue).ok());
}

// ---- The stream: a key a segment, an identity a volume ------------------------

class WalTaggedStreamTest : public ::testing::Test {
protected:
    void SetUp() override {
        auto created = MemoryLogDevice::Create(kSegmentSize);
        ASSERT_TRUE(created.ok()) << created.status().message();
        device_ = std::move(created.value());
    }

    std::unique_ptr<WalStream> OpenStream() {
        auto opened = WalStream::Open(device_.get(), 0, kMinRingCapacity);
        EXPECT_TRUE(opened.ok()) << opened.status().message();
        return opened.ok() ? std::move(opened.value()) : nullptr;
    }

    SegmentHeaderFields Header(std::uint64_t segment_no) {
        std::vector<std::byte> block(kSegmentHeaderSize);
        EXPECT_TRUE(device_->ReadAt(segment_no, 0, block).ok());
        auto decoded = DecodeSegmentHeader(block);
        EXPECT_TRUE(decoded.ok()) << decoded.status().message();
        return decoded.ok() ? decoded.value() : SegmentHeaderFields{};
    }

    std::vector<std::byte> Read(std::uint64_t offset, std::size_t n) {
        std::vector<std::byte> bytes(n);
        EXPECT_TRUE(device_->ReadAt(0, offset, bytes).ok());
        return bytes;
    }

    std::uint64_t Records() {
        auto scanned = ScanLogToEnd(*device_, 0, 0);
        EXPECT_TRUE(scanned.ok()) << scanned.status().message();
        return scanned.ok() ? scanned.value().records : ~std::uint64_t{0};
    }

    std::unique_ptr<MemoryLogDevice> device_;
};

TEST_F(WalTaggedStreamTest, EachSegmentHasItsOwnKeyAndTheVolumesIdentity) {
    auto stream = OpenStream();
    ASSERT_NE(stream, nullptr);
    const std::vector<std::byte> payload = Pattern(4000, 4);
    while (device_->end_segment() < 3) {
        ASSERT_TRUE(stream->Append(HeapInsert(1), payload).ok());
        ASSERT_TRUE(stream->Sync().ok());
    }
    const SegmentHeaderFields zero = Header(0);
    const SegmentHeaderFields one = Header(1);
    EXPECT_EQ(zero.format_version, 3u);
    EXPECT_EQ(zero.volume_id, device_->volume_id());
    EXPECT_EQ(one.volume_id, device_->volume_id());
    EXPECT_FALSE(zero.record_key == one.record_key);
    EXPECT_FALSE(zero.record_key == RecordKey{});

    // A record of segment 0 read under segment 1's key is not a record.
    const std::vector<std::byte> first = Read(kSegmentHeaderSize, 8192);
    EXPECT_TRUE(DecodeRecord(zero.record_key, first).ok());
    EXPECT_FALSE(DecodeRecord(one.record_key, first).ok());
}

TEST_F(WalTaggedStreamTest, AReopenedStreamGoesOnUnderItsSegmentsKey) {
    const std::vector<std::byte> payload = Pattern(300, 5);
    {
        auto stream = OpenStream();
        ASSERT_NE(stream, nullptr);
        ASSERT_TRUE(stream->Append(HeapInsert(1), payload).ok());
        ASSERT_TRUE(stream->Sync().ok());
    }
    const RecordKey key = Header(0).record_key;
    {
        auto stream = OpenStream();
        ASSERT_NE(stream, nullptr);
        ASSERT_TRUE(stream->Append(HeapInsert(2), payload).ok());
        ASSERT_TRUE(stream->Sync().ok());
    }
    EXPECT_EQ(Header(0).record_key, key);
    EXPECT_EQ(Records(), 2u);
}

TEST_F(WalTaggedStreamTest, ASegmentOfAnotherVolumeIsRefused) {
    // F7's codec half (KG-512): the header is whole and names the right
    // core and position; only the identity differs. The refusal prints
    // neither identity (F10).
    {
        auto stream = OpenStream();
        ASSERT_NE(stream, nullptr);
        ASSERT_TRUE(stream->Append(HeapInsert(1), Pattern(100, 6)).ok());
        ASSERT_TRUE(stream->Sync().ok());
    }
    SegmentHeaderFields other = Header(0);
    other.volume_id ^= 0x40;
    std::vector<std::byte> block(kSegmentHeaderSize);
    ASSERT_TRUE(EncodeSegmentHeader(block, other).ok());
    ASSERT_TRUE(device_->WriteAt(0, 0, block).ok());
    ASSERT_TRUE(device_->Sync().ok());

    auto reopened = WalStream::Open(device_.get(), 0, kMinRingCapacity);
    ASSERT_FALSE(reopened.ok());
    EXPECT_EQ(reopened.status().code(), StatusCode::kCorruption);
    const std::string message = reopened.status().message();
    EXPECT_NE(message.find("another volume"), std::string::npos) << message;
    EXPECT_EQ(message.find(std::to_string(other.volume_id)), std::string::npos) << message;
    EXPECT_EQ(message.find(std::to_string(device_->volume_id())), std::string::npos) << message;

    auto scanned = ScanLogToEnd(*device_, 0, 0);
    EXPECT_FALSE(scanned.ok());
}

// ---- A device that cannot draw a key (proof cell F11) ------------------------

// Forwards to a `MemoryLogDevice`, and can refuse to draw.
class KeylessDevice final : public LogDevice {
public:
    explicit KeylessDevice(MemoryLogDevice* inner) : inner_(inner) {}
    bool refuse = false;

    StatusOr<RecordKey> DrawRecordKey() override {
        if (refuse) return Status::IoError("no random bytes");
        return inner_->DrawRecordKey();
    }
    std::uint64_t segment_size() const noexcept override { return inner_->segment_size(); }
    std::uint64_t first_segment() const noexcept override { return inner_->first_segment(); }
    std::uint64_t end_segment() const noexcept override { return inner_->end_segment(); }
    Status CreateSegment(std::uint64_t n, std::span<const std::byte> header = {}) override {
        return inner_->CreateSegment(n, header);
    }
    Status WriteAt(std::uint64_t n, std::uint64_t at, std::span<const std::byte> in) override {
        return inner_->WriteAt(n, at, in);
    }
    Status ReadAt(std::uint64_t n, std::uint64_t at, std::span<std::byte> out) override {
        return inner_->ReadAt(n, at, out);
    }
    Status Sync() override { return inner_->Sync(); }
    Status DetachBelow(std::uint64_t n) override { return inner_->DetachBelow(n); }
    Status ReclaimDetached() override { return inner_->ReclaimDetached(); }
    std::uint64_t segments_removed() const noexcept override {
        return inner_->segments_removed();
    }

private:
    MemoryLogDevice* inner_;
};

TEST_F(WalTaggedStreamTest, ADeviceThatCannotDrawAKeyCreatesNoSegmentAndTheLogStops) {
    KeylessDevice device(device_.get());
    {
        device.refuse = true;
        auto opened = WalStream::Open(&device, 0, kMinRingCapacity);
        EXPECT_FALSE(opened.ok());
        EXPECT_EQ(device_->end_segment(), 0u) << "a segment was created under no key";
        device.refuse = false;
    }
    auto opened = WalStream::Open(&device, 0, kMinRingCapacity);
    ASSERT_TRUE(opened.ok()) << opened.status().message();
    auto& stream = *opened.value();
    const std::vector<std::byte> payload = Pattern(4000, 12);
    device.refuse = true;
    Status failed = Status::OK();
    // Appends until the roll: the roll draws, the draw is refused.
    for (int i = 0; i < 1000 && failed.ok(); ++i) {
        auto lsn = stream.Append(HeapInsert(1), payload);
        if (!lsn.ok()) {
            failed = lsn.status();
            break;
        }
        failed = stream.Sync();
    }
    ASSERT_FALSE(failed.ok());
    EXPECT_EQ(device_->end_segment(), 1u) << "a segment was created under no key";
    // Fail-stopped: the draw working again does not bring the stream back.
    device.refuse = false;
    EXPECT_FALSE(stream.Append(HeapInsert(1), payload).ok());
}

// ---- E2: the scrub leaves a marker, not a header (lemma S) --------------------

TEST_F(WalTaggedStreamTest, TheOpenReplacesATornRecordsHeaderWithTheMarker) {
    const std::vector<std::byte> payload = Pattern(1000, 7);
    Lsn torn = 0;
    {
        auto stream = OpenStream();
        ASSERT_NE(stream, nullptr);
        ASSERT_TRUE(stream->Append(HeapInsert(1), payload).ok());
        ASSERT_TRUE(stream->Sync().ok());
        auto lsn = stream->Append(HeapInsert(2), payload);
        ASSERT_TRUE(lsn.ok());
        torn = lsn.value();
        device_->TearNextWrite(EncodedRecordSize(payload.size()) / 2);
        ASSERT_TRUE(stream->Sync().ok());
    }
    {
        auto reopened = OpenStream();
        ASSERT_NE(reopened, nullptr);
        EXPECT_EQ(reopened->append_lsn(), torn);
    }
    // A length of 1 and 28 zero bytes, then zeroes.
    std::vector<std::byte> marker(kRecordHeaderSize);
    Put<std::uint32_t>(marker, kRecordTotalLenOffset, kTornMarkerTotalLen);
    EXPECT_EQ(Read(torn, kRecordHeaderSize), marker);
    EXPECT_EQ(Read(torn + kRecordHeaderSize, 2048), std::vector<std::byte>(2048));

    // Still a torn tail to every later scan, and the same end.
    auto scanned = ScanLogToEnd(*device_, 0, 0);
    ASSERT_TRUE(scanned.ok());
    EXPECT_TRUE(scanned.value().stopped_early);
    EXPECT_EQ(scanned.value().end_lsn, torn);
    EXPECT_EQ(scanned.value().records, 1u);
}

TEST_F(WalTaggedStreamTest, ATornRecordAimedAtItsHeaderOverZeroesIsNotReadAfterTheOpen) {
    // F13 (proof §6.2, 1). The record's writer chose its payload so that
    // the record's CRC is that of its header's tail over zeroes. Torn, the
    // open refuses it - and then zeroes its body. With the header kept, as
    // it was, the scans after the open read header-over-zeroes as the
    // record, tag and all; redo would replay what the stream writes over.
    // The guard: the marker.
    const std::size_t payload_size = 1000;
    const std::size_t len = EncodedRecordSize(payload_size);
    auto stream = OpenStream();
    ASSERT_NE(stream, nullptr);
    ASSERT_TRUE(stream->Append(HeapInsert(1), Pattern(payload_size, 8)).ok());
    ASSERT_TRUE(stream->Sync().ok());
    const Lsn e = stream->append_lsn();
    const RecordKey key = Header(0).record_key;

    // The record as the stream will encode it, its last four payload bytes
    // aimed. They lie in the half the tear loses.
    std::vector<std::byte> payload = Pattern(payload_size, 9);
    std::vector<std::byte> record(len);
    ASSERT_TRUE(EncodeRecord(key, record, HeapInsert(2), e, payload).ok());
    std::vector<std::byte> over_zeroes(len);
    std::memcpy(over_zeroes.data(), record.data(), kRecordHeaderSize);
    const std::size_t free_at = kRecordHeaderSize + payload_size - 4;
    AimCrc(record, free_at, CrcOfRecordBytes(over_zeroes));
    std::memcpy(payload.data() + payload_size - 4, record.data() + free_at, 4);

    ASSERT_TRUE(stream->Append(HeapInsert(2), payload).ok());
    device_->TearNextWrite(len / 2);
    ASSERT_TRUE(stream->Sync().ok());
    stream.reset();

    // The candidate the kept header would have made: accepted.
    std::memcpy(over_zeroes.data(), Read(e, kRecordHeaderSize).data(), kRecordHeaderSize);
    ASSERT_TRUE(DecodeRecord(key, over_zeroes).ok())
        << "the cell's premise: header-over-zeroes carries the record's own tag";

    auto reopened = OpenStream();
    ASSERT_NE(reopened, nullptr);
    EXPECT_EQ(reopened->append_lsn(), e);
    EXPECT_EQ(Records(), 1u) << "a scan after the open read the torn record";
}

TEST_F(WalTaggedStreamTest, ATornRecordsHeaderDoesNotComeBackUnderALaterRunsBytes) {
    // F14 (proof §6.2, 2). A torn record at `e`; an open; the next run
    // writes at `e` and beyond, unsynced; a second power cut loses `e`'s
    // sector - which returns to what the open made durable there - and
    // keeps a later sector, whose bytes were chosen so that the old
    // header, zeroes and those bytes carry the old record's CRC. With the
    // old header durable at `e`, that mount replays the old record over
    // the new run's bytes. The guard: the marker is what is durable there.
    const std::size_t payload_size = 3000;
    const std::size_t len = EncodedRecordSize(payload_size);
    Lsn e = 0;
    std::vector<std::byte> old_header;
    {
        auto stream = OpenStream();
        ASSERT_NE(stream, nullptr);
        ASSERT_TRUE(stream->Append(HeapInsert(1), Pattern(500, 10)).ok());
        ASSERT_TRUE(stream->Sync().ok());
        e = stream->append_lsn();
        ASSERT_TRUE(stream->Append(HeapInsert(2), Pattern(payload_size, 11)).ok());
        device_->TearNextWrite(kSector);  // the first sector kept, the rest lost
        ASSERT_TRUE(stream->Sync().ok());
        old_header = Read(e, kRecordHeaderSize);
    }
    const RecordKey key = Header(0).record_key;
    std::uint32_t old_crc = 0;
    {
        // The old record whole, as its writer knows it.
        std::vector<std::byte> whole(len);
        ASSERT_TRUE(EncodeRecord(key, whole, HeapInsert(2), e, Pattern(payload_size, 11)).ok());
        ASSERT_EQ(std::memcmp(whole.data(), old_header.data(), kRecordHeaderSize), 0);
        old_crc = CrcOfRecordBytes(whole);
    }
    {
        auto reopened = OpenStream();  // scrubs and syncs
        ASSERT_NE(reopened, nullptr);
        ASSERT_EQ(reopened->append_lsn(), e);
    }
    // The second cut's survivor: one sector of the next run's write, well
    // past `e`'s own, inside what the old record's length covers.
    const std::size_t kept_at = 4 * kSector - (e % kSector);
    ASSERT_LT(kept_at + kSector, len);
    std::vector<std::byte> candidate(len);  // old header, zeroes, the kept sector
    std::memcpy(candidate.data(), old_header.data(), kRecordHeaderSize);
    for (std::size_t b = 0; b < kSector; ++b) candidate[kept_at + b] = std::byte{0xA7};
    AimCrc(candidate, kept_at + 100, old_crc);
    ASSERT_TRUE(DecodeRecord(key, candidate).ok())
        << "the cell's premise: with the old header at e this is the old record";
    ASSERT_TRUE(device_
                    ->WriteAt(0, e + kept_at,
                              std::span(candidate).subspan(kept_at, kSector))
                    .ok());
    ASSERT_TRUE(device_->Sync().ok());

    auto third = OpenStream();
    ASSERT_NE(third, nullptr);
    EXPECT_EQ(third->append_lsn(), e) << "the mount read past the marker";
    EXPECT_EQ(Records(), 1u);
}

}  // namespace
}  // namespace kds::wal
