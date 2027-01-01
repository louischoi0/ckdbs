#include "kds/wal/payload.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "kds/storage/btree/btree_page.hpp"
#include "kds/storage/heap/heap_page.hpp"
#include "kds/storage/index/index_page.hpp"
#include "kds/storage/keystone.hpp"
#include "kds/wal/byte_code.hpp"
#include "kds/wal/record.hpp"
#include "kds/txn/undo_page.hpp"

// Per-type payload codecs. Two things every case here is really about:
// a round-trip that loses nothing, and a decoder that refuses bytes it
// cannot replay rather than replaying them wrong.

namespace kds::wal {
namespace {

std::vector<std::byte> Pattern(std::size_t n, std::uint8_t seed) {
    std::vector<std::byte> bytes(n);
    for (std::size_t i = 0; i < n; ++i) {
        bytes[i] = static_cast<std::byte>((i + seed * 11u) & 0xFF);
    }
    return bytes;
}

// Encodes `payload` into a full record and decodes it back, so the payload
// codecs are exercised through the envelope they actually travel in -
// including the up-to-7 padding bytes DecodeRecord hands back with them.
template <typename EncodeFn>
std::vector<std::byte> ThroughEnvelope(RecordType type, EncodeFn encode) {
    std::array<std::byte, kPageSize + 512> payload_buffer{};
    auto payload_size = encode(std::span<std::byte>(payload_buffer));
    EXPECT_TRUE(payload_size.ok()) << payload_size.status().message();
    if (!payload_size.ok()) {
        return {};
    }

    std::vector<std::byte> record(EncodedRecordSize(payload_size.value()));
    const RecordSpec spec{type, 42, 7, 0};
    auto written = EncodeRecord(kds::wal::RecordKey{}, record, spec, kSegmentHeaderSize,
                                std::span(payload_buffer).first(payload_size.value()));
    EXPECT_TRUE(written.ok()) << written.status().message();
    return record;
}

std::span<const std::byte> PayloadOf(const std::vector<std::byte>& record) {
    auto decoded = DecodeRecord(kds::wal::RecordKey{}, record);
    EXPECT_TRUE(decoded.ok()) << decoded.status().message();
    return decoded.ok() ? decoded.value().payload : std::span<const std::byte>{};
}

// ---- PAGE_INIT -----------------------------------------------------------

TEST(WalPayloadTest, PageInitRoundTripsThroughTheEnvelope) {
    PageInitPayload fields{};
    fields.min_key = 1234567;
    fields.page_type = static_cast<std::uint8_t>(PageType::kHeap);

    const auto record = ThroughEnvelope(RecordType::kPageInit, [&](std::span<std::byte> out) {
        return EncodePageInit(out, fields);
    });
    auto decoded = DecodePageInit(PayloadOf(record));
    ASSERT_TRUE(decoded.ok()) << decoded.status().message();
    EXPECT_EQ(decoded.value().min_key, fields.min_key);
    EXPECT_EQ(decoded.value().page_type, fields.page_type);
}

TEST(WalPayloadTest, PageInitRejectsAnIdBeyondTheIdSpace) {
    PageInitPayload fields{};
    fields.min_key = kMaxKeystoneId + 1;
    fields.page_type = static_cast<std::uint8_t>(PageType::kHeap);

    std::array<std::byte, 32> out{};
    EXPECT_EQ(EncodePageInit(out, fields).status().code(), StatusCode::kInvalidArgument);
}

TEST(WalPayloadTest, PageInitRejectsAnUnknownPageType) {
    PageInitPayload fields{};
    fields.page_type = static_cast<std::uint8_t>(PageType::kHeap);
    std::array<std::byte, 32> out{};
    ASSERT_TRUE(EncodePageInit(out, fields).ok());

    // Written by a newer build, or garbage: replaying it would format the
    // page as something this build does not understand. Sliced to the
    // payload's exact size so the *type* check is what fires, not the
    // length discrimination below.
    const auto payload = std::span<const std::byte>(out).first(kPageInitPayloadSize);
    out[kPageInitPageTypeOffset] = static_cast<std::byte>(kMaxAssignedPageType + 1);
    EXPECT_EQ(DecodePageInit(payload).status().code(), StatusCode::kCorruption);

    out[kPageInitPageTypeOffset] = static_cast<std::byte>(PageType::kInvalid);
    EXPECT_EQ(DecodePageInit(payload).status().code(), StatusCode::kCorruption);
}

TEST(WalPayloadTest, PageInitCarriesTheOwnerOid) {
    PageInitPayload fields{};
    fields.min_key = 99;
    fields.page_type = static_cast<std::uint8_t>(PageType::kHeap);
    fields.owner_oid = 4001;

    const auto record = ThroughEnvelope(RecordType::kPageInit, [&](std::span<std::byte> out) {
        return EncodePageInit(out, fields);
    });
    auto decoded = DecodePageInit(PayloadOf(record));
    ASSERT_TRUE(decoded.ok()) << decoded.status().message();
    EXPECT_EQ(decoded.value().owner_oid, 4001u);
}

TEST(WalPayloadTest, PageInitLegacyTwelveByteFormDecodesAsUnattributed) {
    // A record written before page.md section 2a: min_key, page_type, three
    // reserved bytes, nothing else. It must decode, and its owner is 0.
    std::array<std::byte, kPageInitPayloadSizeLegacy> legacy{};
    const std::uint64_t min_key = 77;
    std::memcpy(legacy.data() + kPageInitMinKeyOffset, &min_key, sizeof(min_key));
    legacy[kPageInitPageTypeOffset] = static_cast<std::byte>(PageType::kVarHeap);

    auto decoded = DecodePageInit(legacy);
    ASSERT_TRUE(decoded.ok()) << decoded.status().message();
    EXPECT_EQ(decoded.value().min_key, 77u);
    EXPECT_EQ(decoded.value().owner_oid, 0u);
}

TEST(WalPayloadTest, PageInitLegacyFormSurvivesTheEnvelopesPadding) {
    // The case the both-lengths decode exists for, and the one an equality
    // test silently refuses: DecodeRecord returns the record's 8-byte-aligned
    // tail rather than the exact payload, so a pre-section-2a 12-byte payload
    // arrives here as 16 bytes - twelve written and four of the encoder's
    // zeroed padding. A replayed pre-owner WAL comes through this path.
    const auto record =
        ThroughEnvelope(RecordType::kPageInit,
                        [](std::span<std::byte> out) -> StatusOr<std::size_t> {
                            const std::uint64_t min_key = 77;
                            std::memcpy(out.data() + kPageInitMinKeyOffset, &min_key,
                                        sizeof(min_key));
                            out[kPageInitPageTypeOffset] =
                                static_cast<std::byte>(PageType::kVarHeap);
                            return kPageInitPayloadSizeLegacy;
                        });
    const auto payload = PayloadOf(record);
    ASSERT_EQ(payload.size(), 16u);  // never 12: the alignment is the point

    auto decoded = DecodePageInit(payload);
    ASSERT_TRUE(decoded.ok()) << decoded.status().message();
    EXPECT_EQ(decoded.value().min_key, 77u);
    EXPECT_EQ(decoded.value().owner_oid, 0u);
}

TEST(WalPayloadTest, PageInitRejectsAPayloadShorterThanTheLegacyForm) {
    // Below the pre-section-2a floor there is no min_key to read at all:
    // CRC-vouched bytes that are intact and wrong.
    std::array<std::byte, 8> stub{};
    EXPECT_EQ(DecodePageInit(stub).status().code(), StatusCode::kCorruption);
}

// ---- HEAP_INSERT / HEAP_OVERWRITE ---------------------------------------

TEST(WalPayloadTest, HeapWriteRoundTripsTupleBytesExactly) {
    HeapWritePayload fields{};
    fields.trx_id = 0xFFFFFFFFFFFFull;  // the widest legal 48-bit writer
    fields.undo_ptr = 0x1122334455667788ull;
    fields.slot = 9;
    const std::vector<std::byte> tuple = Pattern(37, 3);  // deliberately not 8-aligned

    const auto record = ThroughEnvelope(RecordType::kHeapInsert, [&](std::span<std::byte> out) {
        return EncodeHeapWrite(out, fields, tuple);
    });
    auto decoded = DecodeHeapWrite(PayloadOf(record));
    ASSERT_TRUE(decoded.ok()) << decoded.status().message();
    EXPECT_EQ(decoded.value().fields.trx_id, fields.trx_id);
    EXPECT_EQ(decoded.value().fields.undo_ptr, fields.undo_ptr);
    EXPECT_EQ(decoded.value().fields.slot, fields.slot);
    // The whole point of the explicit length: the envelope's padding must
    // not come back as part of the tuple.
    ASSERT_EQ(decoded.value().tuple.size(), tuple.size());
    EXPECT_TRUE(std::equal(tuple.begin(), tuple.end(), decoded.value().tuple.begin()));
}

TEST(WalPayloadTest, HeapWriteRoundTripsAZeroLengthTuple) {
    HeapWritePayload fields{};
    fields.slot = 0;
    const auto record = ThroughEnvelope(RecordType::kHeapOverwrite, [&](std::span<std::byte> out) {
        return EncodeHeapWrite(out, fields, {});
    });
    auto decoded = DecodeHeapWrite(PayloadOf(record));
    ASSERT_TRUE(decoded.ok()) << decoded.status().message();
    EXPECT_TRUE(decoded.value().tuple.empty());
}

TEST(WalPayloadTest, HeapWriteLengthComesFromTheBytesNotTheField) {
    HeapWritePayload fields{};
    fields.tuple_len = 999;  // a lie the encoder must ignore
    const std::vector<std::byte> tuple = Pattern(8, 1);

    std::array<std::byte, 64> out{};
    auto size = EncodeHeapWrite(out, fields, tuple);
    ASSERT_TRUE(size.ok()) << size.status().message();

    auto decoded = DecodeHeapWrite(std::span(out).first(size.value()));
    ASSERT_TRUE(decoded.ok()) << decoded.status().message();
    EXPECT_EQ(decoded.value().fields.tuple_len, tuple.size());
}

TEST(WalPayloadTest, HeapWriteRejectsALengthPastThePayload) {
    HeapWritePayload fields{};
    const std::vector<std::byte> tuple = Pattern(8, 1);
    std::array<std::byte, 64> out{};
    auto size = EncodeHeapWrite(out, fields, tuple);
    ASSERT_TRUE(size.ok());

    // Intact bytes that say something impossible: a hard error, not a torn
    // tail (the envelope's CRC already vouched for them).
    out[kHeapWriteTupleLenOffset] = std::byte{0xFF};
    out[kHeapWriteTupleLenOffset + 1] = std::byte{0x00};
    EXPECT_EQ(DecodeHeapWrite(std::span(out).first(size.value())).status().code(),
              StatusCode::kCorruption);
}

TEST(WalPayloadTest, HeapWriteRejectsATrxIdBeyondFortyEightBits) {
    HeapWritePayload fields{};
    fields.trx_id = kMaxTxnId + 1;
    std::array<std::byte, 64> out{};
    EXPECT_EQ(EncodeHeapWrite(out, fields, {}).status().code(), StatusCode::kInvalidArgument);

    // And on the way back in, since the upper 16 bits are an invariant of
    // the format, not just of this build's writers.
    fields.trx_id = kMaxTxnId;
    auto size = EncodeHeapWrite(out, fields, {});
    ASSERT_TRUE(size.ok());
    out[kHeapWriteTrxIdOffset + 6] = std::byte{0x01};
    EXPECT_EQ(DecodeHeapWrite(std::span(out).first(size.value())).status().code(),
              StatusCode::kCorruption);
}

TEST(WalPayloadTest, HeapWriteRejectsATooSmallBuffer) {
    HeapWritePayload fields{};
    std::array<std::byte, kHeapWriteFixedSize - 1> out{};
    EXPECT_EQ(EncodeHeapWrite(out, fields, {}).status().code(), StatusCode::kInvalidArgument);
    EXPECT_EQ(DecodeHeapWrite(out).status().code(), StatusCode::kCorruption);
}

// ---- HEAP_DELETE_MARK / SLOT_RETIRE --------------------------------------

TEST(WalPayloadTest, DeleteMarkRoundTrips) {
    HeapDeleteMarkPayload fields{};
    fields.trx_id = 0x0000FFFFFFFFFFFFull;
    fields.slot = 300;

    const auto record = ThroughEnvelope(RecordType::kHeapDeleteMark, [&](std::span<std::byte> out) {
        return EncodeHeapDeleteMark(out, fields);
    });
    auto decoded = DecodeHeapDeleteMark(PayloadOf(record));
    ASSERT_TRUE(decoded.ok()) << decoded.status().message();
    EXPECT_EQ(decoded.value().trx_id, fields.trx_id);
    EXPECT_EQ(decoded.value().slot, fields.slot);
}

TEST(WalPayloadTest, DeleteMarkRejectsATrxIdBeyondFortyEightBits) {
    HeapDeleteMarkPayload fields{};
    fields.trx_id = kMaxTxnId + 1;
    std::array<std::byte, 32> out{};
    EXPECT_EQ(EncodeHeapDeleteMark(out, fields).status().code(), StatusCode::kInvalidArgument);
}

TEST(WalPayloadTest, SlotRetireRoundTrips) {
    // Retirement belongs to a purge pass, not a transaction, so it travels
    // in an envelope with no txn_id - the payload is just the slot.
    SlotRetirePayload fields{};
    fields.slot = 65535;

    std::array<std::byte, 16> out{};
    auto size = EncodeSlotRetire(out, fields);
    ASSERT_TRUE(size.ok()) << size.status().message();
    EXPECT_EQ(size.value(), kSlotRetirePayloadSize);

    auto decoded = DecodeSlotRetire(std::span(out).first(size.value()));
    ASSERT_TRUE(decoded.ok()) << decoded.status().message();
    EXPECT_EQ(decoded.value().slot, fields.slot);
}

// ---- UNDO_WRITE ----------------------------------------------------------

TEST(WalPayloadTest, UndoWriteRoundTripsTheChainLinkAndTheRecordTail) {
    // The payload carries the two chain links as fields and the undo
    // record's *tail* as bytes (docs/spec/txn.md section 3.5) - so the fields
    // naming which tuple the image belongs to survive the round trip,
    // which is what redo needs and what the pre-2026-08-10 writer dropped.
    UndoWritePayload fields{};
    fields.prior_trx_id = 0x00007FFFFFFFFFFFull;
    fields.prior_undo_ptr = 0xDEADBEEFull;
    fields.offset = 1024;

    const std::vector<std::byte> image = Pattern(200, 5);
    txn::UndoRecordFields rec{};
    rec.target_page_id = 4242;
    rec.target_slot = 7;
    rec.type = static_cast<std::uint8_t>(txn::UndoRecordType::kOverwrite);
    std::vector<std::byte> tail(txn::UndoRecordTailSize(image.size()));
    ASSERT_TRUE(txn::EncodeUndoRecordTail(tail, rec, image).ok());

    const auto record = ThroughEnvelope(RecordType::kUndoWrite, [&](std::span<std::byte> out) {
        return EncodeUndoWrite(out, fields, tail);
    });
    auto decoded = DecodeUndoWrite(PayloadOf(record));
    ASSERT_TRUE(decoded.ok()) << decoded.status().message();
    // Prior writer + prior undo_ptr are the link that reconstructs validity
    // intervals with no xmax anywhere (wal.md section 5.1).
    EXPECT_EQ(decoded.value().fields.prior_trx_id, fields.prior_trx_id);
    EXPECT_EQ(decoded.value().fields.prior_undo_ptr, fields.prior_undo_ptr);
    EXPECT_EQ(decoded.value().fields.offset, fields.offset);

    auto back = txn::DecodeUndoRecordTail(decoded.value().tail);
    ASSERT_TRUE(back.ok()) << back.status().message();
    EXPECT_EQ(back.value().fields.target_page_id, rec.target_page_id);
    EXPECT_EQ(back.value().fields.target_slot, rec.target_slot);
    EXPECT_EQ(back.value().fields.type, rec.type);
    ASSERT_EQ(back.value().image.size(), image.size());
    EXPECT_TRUE(std::equal(image.begin(), image.end(), back.value().image.begin()));
}

TEST(WalPayloadTest, UndoWriteRejectsATailRunningPastThePage) {
    UndoWritePayload fields{};
    fields.offset = static_cast<std::uint16_t>(kPageSize - 4);
    const std::vector<std::byte> image = Pattern(8, 2);

    std::vector<std::byte> out(64);
    EXPECT_EQ(EncodeUndoWrite(out, fields, image).status().code(), StatusCode::kInvalidArgument);

    // Same check on the way back: replaying it would write outside the page.
    fields.offset = 0;
    auto size = EncodeUndoWrite(out, fields, image);
    ASSERT_TRUE(size.ok());
    const auto bad_offset = static_cast<std::uint16_t>(kPageSize - 4);
    std::memcpy(out.data() + kUndoOffsetOffset, &bad_offset, sizeof(bad_offset));
    EXPECT_EQ(DecodeUndoWrite(std::span(out).first(size.value())).status().code(),
              StatusCode::kCorruption);
}

TEST(WalPayloadTest, UndoWriteChainTerminatesOnAZeroPointer) {
    UndoWritePayload fields{};
    fields.prior_trx_id = 5;
    fields.prior_undo_ptr = 0;  // no predecessor: the chain ends here

    std::vector<std::byte> out(64);
    auto size = EncodeUndoWrite(out, fields, {});
    ASSERT_TRUE(size.ok()) << size.status().message();
    auto decoded = DecodeUndoWrite(std::span(out).first(size.value()));
    ASSERT_TRUE(decoded.ok()) << decoded.status().message();
    EXPECT_EQ(decoded.value().fields.prior_undo_ptr, 0u);
    EXPECT_TRUE(decoded.value().tail.empty());
}

// ---- FULL_PAGE_IMAGE -----------------------------------------------------

TEST(WalPayloadTest, FullPageImageRoundTripsAWholePage) {
    std::array<std::byte, kPageSize> page{};
    for (std::size_t i = 0; i < kPageSize; ++i) {
        page[i] = static_cast<std::byte>((i * 31u) & 0xFF);
    }

    const auto record = ThroughEnvelope(RecordType::kFullPageImage, [&](std::span<std::byte> out) {
        return EncodeFullPageImage(out, std::span<const std::byte, kPageSize>(page));
    });
    // kPageSize is a multiple of the record alignment, so an FPI record
    // carries no padding at all.
    EXPECT_EQ(record.size(), kRecordHeaderSize + kPageSize);

    auto decoded = DecodeFullPageImage(PayloadOf(record));
    ASSERT_TRUE(decoded.ok()) << decoded.status().message();
    ASSERT_EQ(decoded.value().size(), kPageSize);
    EXPECT_TRUE(std::equal(page.begin(), page.end(), decoded.value().begin()));
}

TEST(WalPayloadTest, FullPageImageRejectsAShortPayload) {
    std::vector<std::byte> short_payload(kPageSize - 1);
    EXPECT_EQ(DecodeFullPageImage(short_payload).status().code(), StatusCode::kCorruption);
}

// ---- PACKED_PAGE_IMAGE (DH) ----------------------------------------------

using Page = std::array<std::byte, kPageSize>;

// The payload `EncodePackedPageImage` makes of `page`, empty if it does not
// pack.
std::vector<std::byte> Packed(const Page& page) {
    std::vector<std::byte> out(kPackedImageMaxPayload);
    out.resize(EncodePackedPageImage(std::span<const std::byte, kPageSize>(page), out));
    return out;
}

// A page of fixed-length rows of small integers: what the engine images most.
Page RowsOfSmallIntegers() {
    Page page{};
    for (std::size_t at = 48; at + 64 <= kPageSize; at += 64) {
        page[at] = static_cast<std::byte>(at / 64);          // a 48-bit id, low byte
        page[at + 1] = static_cast<std::byte>(at / 64 >> 8);
        page[at + 8] = std::byte{0x2A};                      // a trx id
        page[at + 20] = static_cast<std::byte>(at & 0xFF);   // three int64 cells
        page[at + 28] = std::byte{0x07};
        page[at + 37] = std::byte{0x01};
    }
    return page;
}

TEST(WalPayloadTest, PackedPageImageRoundTripsThroughTheEnvelope) {
    Page one_byte_first{};
    one_byte_first[0] = std::byte{0x01};
    Page one_byte_last{};
    one_byte_last[kPageSize - 1] = std::byte{0xFF};
    for (const Page& page : {Page{}, one_byte_first, one_byte_last, RowsOfSmallIntegers()}) {
        // Through the envelope, so the decoder meets the padding a record
        // carries: a packed payload is rarely a multiple of the alignment.
        const auto record = ThroughEnvelope(RecordType::kPackedPageImage,
                                            [&](std::span<std::byte> out) -> StatusOr<std::size_t> {
            const std::size_t n =
                EncodePackedPageImage(std::span<const std::byte, kPageSize>(page), out);
            EXPECT_NE(n, 0u);
            return n;
        });
        EXPECT_LT(record.size(), kRecordHeaderSize + kPageSize) << "a packed record is shorter";
        Page back;
        back.fill(std::byte{0xEE});  // every byte is the decoder's to write
        const Status s = DecodePackedPageImage(PayloadOf(record), back);
        ASSERT_TRUE(s.ok()) << s.message();
        EXPECT_TRUE(back == page);
    }
}

TEST(WalPayloadTest, PackedPageImageOfAnEmptyPageIsItsBitmap) {
    EXPECT_EQ(Packed(Page{}).size(), kPackedImagePrefixSize + kPackedImageBitmapSize);
    // A row page packs to a fraction of itself.
    EXPECT_LT(Packed(RowsOfSmallIntegers()).size(), kPageSize / 4);
}

TEST(WalPayloadTest, APageThatDoesNotShrinkIsNotPacked) {
    Page dense;
    dense.fill(std::byte{0xFF});
    EXPECT_TRUE(Packed(dense).empty()) << "nine bytes a word is more than the page";

    // The boundary: `full` words of eight nonzero bytes cost nine bytes each
    // on top of the prefix and the bitmap.
    const auto with_full_words = [](std::size_t full) {
        Page page{};
        for (std::size_t i = 0; i < full * kPackedImageWordSize; ++i) page[i] = std::byte{0x11};
        return page;
    };
    const std::size_t fixed = kPackedImagePrefixSize + kPackedImageBitmapSize;
    const std::size_t fit = (kPackedImageMaxPayload - fixed) / (1 + kPackedImageWordSize);
    const auto last = Packed(with_full_words(fit));
    ASSERT_EQ(last.size(), fixed + fit * (1 + kPackedImageWordSize));
    EXPECT_LE(last.size(), kPackedImageMaxPayload);
    Page back{};
    ASSERT_TRUE(DecodePackedPageImage(last, back).ok());
    EXPECT_TRUE(back == with_full_words(fit));
    EXPECT_TRUE(Packed(with_full_words(fit + 1)).empty());

    // The fit is asked for a whole word (`payload.hpp`): one more word of a
    // single byte would pack to exactly the limit, and is answered 0 all the
    // same. Either answer is a correct image; this pins which one it is.
    Page nearly = with_full_words(fit);
    nearly[fit * kPackedImageWordSize] = std::byte{0x11};
    ASSERT_EQ(last.size() + 2, kPackedImageMaxPayload);
    EXPECT_TRUE(Packed(nearly).empty());
}

TEST(WalPayloadTest, PackedPageImageRoundTripsRandomPagesOfEveryDensity) {
    // A fixed seed: 2,000 pages from nearly empty to nearly full, with zero
    // runs of every length. Every page that packs must come back itself.
    std::uint64_t state = 0x9E3779B97F4A7C15ULL;
    const auto next = [&state] {
        state ^= state << 13;
        state ^= state >> 7;
        state ^= state << 17;
        return state;
    };
    std::size_t packed_pages = 0;
    for (int round = 0; round < 2000; ++round) {
        Page page{};
        const std::uint64_t density = next() % 100;  // percent of bytes nonzero
        for (std::size_t i = 0; i < kPageSize; ++i) {
            if (next() % 100 < density) page[i] = static_cast<std::byte>(1 + next() % 255);
        }
        const auto payload = Packed(page);
        if (payload.empty()) continue;
        ++packed_pages;
        // Padded as `DecodeRecord` would hand it back.
        std::vector<std::byte> padded = payload;
        padded.resize((payload.size() + kRecordAlignment - 1) / kRecordAlignment * kRecordAlignment);
        Page back;
        back.fill(std::byte{0xEE});
        const Status s = DecodePackedPageImage(padded, back);
        ASSERT_TRUE(s.ok()) << "round " << round << ": " << s.message();
        ASSERT_TRUE(back == page) << "round " << round;
    }
    EXPECT_GT(packed_pages, 1000u);
}

// ---- Format 2: the words under a byte code ---------------------------------

std::vector<std::byte> Shortest(const Page& page) {
    std::vector<std::byte> out(kPackedImageMaxPayload);
    out.resize(EncodeShortestPageImage(std::span<const std::byte, kPageSize>(page), out));
    return out;
}

std::uint8_t FormatOf(const std::vector<std::byte>& payload) {
    return static_cast<std::uint8_t>(payload.at(kPackedImageFormatOffset));
}

std::uint64_t NextOf(std::uint64_t& state) {
    state ^= state << 13;
    state ^= state >> 7;
    state ^= state << 17;
    return state;
}

// A leaf of `length`-byte rows whose cells repeat from row to row but for
// `random` bytes of each, as `PageView::InsertTuple` lays one.
Page LeafOfRows(std::size_t length, std::size_t random, std::uint64_t seed) {
    Page page{};
    auto leaf = heap::PageView::CreateEmptyAs(std::span<std::byte, kPageSize>(page), /*min_key=*/1,
                                              PageType::kBtreeLeaf, /*owner_oid=*/4083);
    EXPECT_TRUE(leaf.ok()) << leaf.status().message();
    std::uint64_t state = seed;
    for (std::uint64_t id = 1;; ++id) {
        std::vector<std::byte> row(length, std::byte{0x41});
        std::memcpy(row.data(), &id, 6);
        for (std::size_t i = 0; i < random; ++i) {
            row[8 + i] = static_cast<std::byte>(0x61 + NextOf(state) % 26);
        }
        if (!leaf.value().InsertTuple(row, /*trx_id=*/id, /*undo_ptr=*/0).ok()) return page;
    }
}

TEST(WalPayloadTest, AnImageIsLoggedInTheShorterFormatAndComesBackItself) {
    Page dense;
    std::uint64_t state = 0xD1B54A32D192ED03ULL;
    for (std::byte& b : dense) b = static_cast<std::byte>(NextOf(state) >> 32);
    Page text;  // no zero byte, so format 1 refuses it, and few values
    for (std::byte& b : text) b = static_cast<std::byte>(0x61 + (NextOf(state) >> 32) % 26);
    struct Case {
        const char* what;
        Page page;
        std::uint8_t format;  // 0 for a page logged verbatim
    };
    const Case cases[] = {
        {"empty", Page{}, kPackedImageCoded},
        {"random bytes", dense, 0},
        {"text", text, kPackedImageCoded},
        {"small integers", RowsOfSmallIntegers(), kPackedImageCoded},
        {"rows alike", LeafOfRows(300, 24, 7), kPackedImageCoded},
        {"rows of random text", LeafOfRows(300, 280, 7), kPackedImageCoded},
        {"one row", LeafOfRows(5000, 100, 7), kPackedImageCoded},
    };
    for (const Case& c : cases) {
        SCOPED_TRACE(c.what);
        const auto payload = Shortest(c.page);
        if (c.format == 0) {
            EXPECT_TRUE(payload.empty());
            continue;
        }
        ASSERT_FALSE(payload.empty());
        EXPECT_EQ(FormatOf(payload), c.format);
        const auto words = Packed(c.page);
        if (!words.empty()) { EXPECT_LT(payload.size(), words.size()); }
        const auto record = ThroughEnvelope(RecordType::kPackedPageImage,
                                            [&](std::span<std::byte> out) -> StatusOr<std::size_t> {
            return EncodeShortestPageImage(std::span<const std::byte, kPageSize>(c.page), out);
        });
        Page back;
        back.fill(std::byte{0xEE});
        const Status s = DecodePackedPageImage(PayloadOf(record), back);
        ASSERT_TRUE(s.ok()) << s.message();
        EXPECT_TRUE(back == c.page);
    }
    // A relation's rows are XORed with the row above, another page is not.
    std::uint16_t stride = 0;
    std::memcpy(&stride, Shortest(LeafOfRows(300, 24, 7)).data() + kPackedImageStrideOffset, 2);
    EXPECT_EQ(stride, heap::kTupleHeaderOnDiskSize + 300);
    Page other = LeafOfRows(300, 24, 7);
    other[storage::kPageTypeOffset] = static_cast<std::byte>(PageType::kVarHeap);
    std::memcpy(&stride, Shortest(other).data() + kPackedImageStrideOffset, 2);
    EXPECT_EQ(stride, 0u);
}

// A tree's other pages hold one array of one width, so an entry is XORed with
// the one before it: the image names that width, is shorter for it, and still
// comes back byte for byte.
TEST(WalPayloadTest, ATreePagesImageIsPackedAtItsEntryWidth) {
    const index::IndexLayout layout{.key_width = 9, .covered_width = 16};
    struct Case {
        const char* what;
        Page page{};
        std::size_t stride = 0;
    };
    Case cases[3] = {{.what = "clustered internal"}, {.what = "index leaf"}, {.what = "index internal"}};
    std::uint64_t state = 0x2545F4914F6CDD1DULL;
    const auto entry = [&](std::uint64_t key) {
        std::vector<std::byte> bytes(layout.leaf_entry_width());
        for (std::size_t i = 0; i < 8; ++i) bytes[8 - i] = static_cast<std::byte>(key >> (8 * i));
        index::PutIndexTupleKey(std::span(bytes).subspan(layout.key_width), NextOf(state) % 100000);
        return bytes;
    };

    auto clustered = btree::InternalView::CreateEmpty(cases[0].page, 1, 700, 4083);
    ASSERT_TRUE(clustered.ok());
    cases[0].stride = btree::kInternalEntrySize;
    for (std::uint64_t i = 1; i <= 400; ++i) {
        ASSERT_TRUE(clustered.value().InsertEntry(i * 0x3041, static_cast<PageId>(700 + i)).ok());
    }
    auto leaf = index::IndexLeafView::CreateEmpty(cases[1].page, layout, 4083);
    ASSERT_TRUE(leaf.ok());
    cases[1].stride = layout.leaf_entry_width();
    for (std::uint64_t i = 1; !leaf.value().IsFull(); ++i) {
        ASSERT_TRUE(leaf.value().InsertEntry(entry(i * 77)).ok());
    }
    auto internal = index::IndexInternalView::CreateEmpty(cases[2].page, layout, 1, 700, 4083);
    ASSERT_TRUE(internal.ok());
    cases[2].stride = layout.internal_entry_width();
    for (std::uint64_t i = 1; i <= 100; ++i) {
        ASSERT_TRUE(internal.value().InsertEntry(layout, entry(i * 77), static_cast<PageId>(700 + i)).ok());
    }

    for (Case& c : cases) {
        SCOPED_TRACE(c.what);
        const auto payload = Shortest(c.page);
        ASSERT_FALSE(payload.empty());
        ASSERT_EQ(FormatOf(payload), kPackedImageCoded);
        std::uint16_t stride = 0;
        std::memcpy(&stride, payload.data() + kPackedImageStrideOffset, 2);
        EXPECT_EQ(stride, c.stride);
        Page back;
        back.fill(std::byte{0xEE});
        ASSERT_TRUE(DecodePackedPageImage(payload, back).ok());
        EXPECT_TRUE(back == c.page);
        // The same bytes under a type that names no width.
        Page plain = c.page;
        plain[storage::kPageTypeOffset] = static_cast<std::byte>(PageType::kVarHeap);
        EXPECT_LT(payload.size(), Shortest(plain).size());
    }
}

// A width no page of the engine's has is answered as none: the header's bytes
// are read before anything has checked them.
TEST(WalPayloadTest, AnIndexPageOfNoRealWidthIsPackedWithoutOne) {
    for (const std::uint16_t width : {std::uint16_t{0}, std::uint16_t{4096}, std::uint16_t{0xFFFF}}) {
        SCOPED_TRACE(width);
        Page page = RowsOfSmallIntegers();
        page[storage::kPageTypeOffset] = static_cast<std::byte>(PageType::kIndexLeaf);
        std::memcpy(page.data() + index::kIndexHeaderOffset + index::kIndexLeafEntryWidthOffset,
                    &width, sizeof(width));
        const auto payload = Shortest(page);
        ASSERT_FALSE(payload.empty());
        std::uint16_t stride = 0;
        std::memcpy(&stride, payload.data() + kPackedImageStrideOffset, 2);
        EXPECT_EQ(stride, 0u);
        Page back;
        ASSERT_TRUE(DecodePackedPageImage(payload, back).ok());
        EXPECT_TRUE(back == page);
    }
}

TEST(WalPayloadTest, AShortestImageRoundTripsRandomPagesOfEveryDensityAndStride) {
    std::uint64_t state = 0x9E3779B97F4A7C15ULL;
    std::size_t coded = 0;
    std::size_t strode = 0;
    for (int round = 0; round < 3000; ++round) {
        Page page{};
        const std::uint64_t density = NextOf(state) % 101;
        const std::uint64_t values = 1 + NextOf(state) % 255;
        if (round % 3 == 0) {
            page = LeafOfRows(16 + NextOf(state) % 2000, 0, state);
        }
        for (std::size_t i = round % 3 == 0 ? 64 : 0; i < kPageSize; ++i) {
            if (NextOf(state) % 100 < (round % 3 == 0 ? density / 4 : density)) {
                page[i] = static_cast<std::byte>(1 + NextOf(state) % values);
            }
        }
        // A type and a slot of noise: what the encoder reads its stride from.
        if (round % 3 == 1) {
            page[storage::kPageTypeOffset] = static_cast<std::byte>(PageType::kBtreeLeaf);
        }
        const auto payload = Shortest(page);
        if (payload.empty()) continue;
        coded += FormatOf(payload) == kPackedImageCoded;
        std::uint16_t stride = 0;
        std::memcpy(&stride, payload.data() + kPackedImageStrideOffset, 2);
        strode += FormatOf(payload) == kPackedImageCoded && stride != 0;
        std::vector<std::byte> padded = payload;
        padded.resize(AlignToRecord(payload.size()));
        Page back;
        back.fill(std::byte{0xEE});
        const Status s = DecodePackedPageImage(padded, back);
        ASSERT_TRUE(s.ok()) << "round " << round << ": " << s.message();
        ASSERT_TRUE(back == page) << "round " << round;
    }
    EXPECT_GT(coded, 2000u);
    EXPECT_GT(strode, 500u);
}

TEST(WalPayloadTest, ACodedImageRefusesWhatIsNotOneEncoding) {
    const std::vector<std::byte> good = Shortest(LeafOfRows(300, 24, 7));
    ASSERT_EQ(FormatOf(good), kPackedImageCoded);
    Page back{};
    ASSERT_TRUE(DecodePackedPageImage(good, back).ok());
    const auto refused = [](const std::vector<std::byte>& payload, const char* what) {
        Page out{};
        const Status s = DecodePackedPageImage(payload, out);
        EXPECT_EQ(s.code(), StatusCode::kCorruption) << what;
        EXPECT_NE(s.message().find("PACKED_PAGE_IMAGE"), std::string::npos) << what;
    };
    const auto with_u16 = [&](std::size_t at, std::size_t value) {
        std::vector<std::byte> payload = good;
        payload[at] = static_cast<std::byte>(value & 0xFF);
        payload[at + 1] = static_cast<std::byte>(value >> 8);
        return payload;
    };
    std::uint16_t body_len = 0;
    std::memcpy(&body_len, good.data() + kPackedImageBodyLenOffset, 2);
    const std::size_t coded_len = good.size() - kPackedImagePrefixSize;
    refused(with_u16(kPackedImageBodyLenOffset, body_len - 1u), "a body one byte short");
    refused(with_u16(kPackedImageBodyLenOffset, body_len + 40u), "a body past the stream");
    refused(with_u16(kPackedImageBodyLenOffset, 0xFFFF), "a body no page has");
    refused(with_u16(kPackedImageBodyLenOffset, 0), "no body");
    refused(with_u16(kPackedImageStrideOffset, kPageSize), "a stride of a page");
    refused(with_u16(kPackedImageLenOffset, coded_len - 1), "a stream one byte short");
    refused(with_u16(kPackedImageLenOffset, coded_len + 1), "a stream longer than the payload");
    {
        auto padded = good;
        padded.resize((good.size() / kRecordAlignment + 1) * kRecordAlignment);
        padded.back() = std::byte{0x01};
        refused(padded, "nonzero padding");
    }
    {
        auto as_words = good;
        as_words[kPackedImageFormatOffset] = std::byte{kPackedImageZeroWords};
        refused(as_words, "a coded body read as format 1's");
    }
}

// **The bytes, not only the round trip**: a log holds what an earlier build's
// encoders wrote, and two equal-cost Huffman trees decode alike. The digest is
// of the encoders' output over seeded streams; it moves only with the format.
TEST(WalByteCodeTest, TheEncodersWriteThePinnedBytes) {
    std::uint64_t state = 0x9E3779B97F4A7C15ULL;
    std::uint64_t digest = 0xCBF29CE484222325ULL;  // FNV-1a
    const auto add = [&](std::span<const std::byte> bytes) {
        for (const std::byte b : bytes) {
            digest = (digest ^ static_cast<std::uint64_t>(b)) * 0x100000001B3ULL;
        }
    };
    std::vector<std::byte> out(20000);
    for (int round = 0; round < 400; ++round) {
        std::vector<std::byte> in(1 + NextOf(state) % 8000);
        const std::uint64_t values = 1 + NextOf(state) % 256;
        for (std::byte& b : in) {
            // Skewed on odd rounds; every fourth round's zeros come in runs.
            const std::uint64_t v = NextOf(state) % values;
            b = static_cast<std::byte>(round % 2 != 0 ? v * v / values : v);
        }
        if (round % 4 == 0) {
            for (std::size_t at = 0; at < in.size(); at += 64) {
                const std::size_t n = std::min<std::size_t>(NextOf(state) % 64, in.size() - at);
                std::fill_n(in.begin() + static_cast<std::ptrdiff_t>(at), n, std::byte{0});
            }
        }
        add(std::span(out).first(EncodeByteCode(in, out)));
        add(std::span(out).first(EncodePackedRowPayload(in, out)));
    }
    EXPECT_EQ(digest, 0x738E441F568FEDB0ULL);
}

TEST(WalByteCodeTest, StreamsOfEveryShapeRoundTrip) {
    std::uint64_t state = 0xA0761D6478BD642FULL;
    const auto round_trip = [](const std::vector<std::byte>& in) {
        std::vector<std::byte> out(in.size() * 2 + 512);
        out.resize(EncodeByteCode(in, out));
        ASSERT_FALSE(out.empty());
        std::vector<std::byte> back(in.size());
        ASSERT_TRUE(DecodeByteCode(out, back));
        ASSERT_EQ(back, in);
        // Room for exactly the stream is enough, a byte less is refused, and
        // nothing past the room given is written.
        std::vector<std::byte> tight(out.size() + 8, std::byte{0xC3});
        ASSERT_EQ(EncodeByteCode(in, std::span(tight).first(out.size())), out.size());
        ASSERT_TRUE(std::equal(out.begin(), out.end(), tight.begin()));
        ASSERT_EQ(std::count(tight.end() - 8, tight.end(), std::byte{0xC3}), 8);
        ASSERT_EQ(EncodeByteCode(in, std::span(tight).first(out.size() - 1)), 0u);
        // One stream: neither a byte more nor a byte less of it, nor of what
        // it holds.
        std::vector<std::byte> longer = out;
        longer.push_back(std::byte{0});
        EXPECT_FALSE(DecodeByteCode(longer, back));
        EXPECT_FALSE(DecodeByteCode(std::span<const std::byte>(out).first(out.size() - 1), back));
    };
    round_trip({std::byte{0}});
    round_trip(std::vector<std::byte>(5000, std::byte{0xAB}));
    for (int round = 0; round < 500; ++round) {
        std::vector<std::byte> in(1 + NextOf(state) % 9344);
        const std::uint64_t values = 1 + NextOf(state) % 256;
        for (std::byte& b : in) b = static_cast<std::byte>(NextOf(state) % values);
        round_trip(in);
    }
    // Fibonacci's counts make the deepest tree: past the limit unflattened.
    std::vector<std::byte> steep;
    std::size_t a = 1;
    std::size_t b = 1;
    for (unsigned v = 0; v < 20; ++v) {
        steep.insert(steep.end(), a, static_cast<std::byte>(v));
        b += a;
        a = b - a;
    }
    round_trip(steep);
}

TEST(WalByteCodeTest, ABrokenCodeIsRefusedAndNoiseNeverReadsPastItsEnds) {
    const std::vector<std::byte> in = {std::byte{1}, std::byte{1}, std::byte{2}, std::byte{3}};
    std::vector<std::byte> good(256);
    good.resize(EncodeByteCode(in, good));
    std::vector<std::byte> back(in.size());
    ASSERT_TRUE(DecodeByteCode(good, back));
    auto over = good;
    over[kByteCodeMapSize] = std::byte{0x11};  // three one-bit codes
    EXPECT_FALSE(DecodeByteCode(over, back));
    auto under = good;
    under[kByteCodeMapSize] = std::byte{0x33};  // a code with room to spare
    EXPECT_FALSE(DecodeByteCode(under, back));
    auto partner = good;
    partner[kByteCodeMapSize + 1] |= std::byte{0x10};  // the odd nibble's partner
    EXPECT_FALSE(DecodeByteCode(partner, back));
    EXPECT_FALSE(DecodeByteCode(std::vector<std::byte>(kByteCodeMapSize), back)) << "no value";
    std::uint64_t state = 0xE7037ED1A0B428DBULL;
    for (int round = 0; round < 20000; ++round) {  // ASan's, in a build that has it
        std::vector<std::byte> noise = good;
        noise[NextOf(state) % noise.size()] = static_cast<std::byte>(NextOf(state));
        noise.resize(1 + NextOf(state) % noise.size());
        std::vector<std::byte> out(1 + NextOf(state) % 64);
        (void)DecodeByteCode(noise, out);
    }
}

// DH-R2: an image that is not exactly one encoding of one page is refused,
// by name, and never guessed at.
TEST(WalPayloadTest, PackedPageImageRefusesEverythingThatIsNotOneEncoding) {
    const std::vector<std::byte> good = Packed(RowsOfSmallIntegers());
    ASSERT_FALSE(good.empty());
    Page back{};
    ASSERT_TRUE(DecodePackedPageImage(good, back).ok());

    const auto refused = [&](std::vector<std::byte> payload, const char* what) {
        Page out{};
        const Status s = DecodePackedPageImage(payload, out);
        EXPECT_EQ(s.code(), StatusCode::kCorruption) << what;
        EXPECT_NE(s.message().find("PACKED_PAGE_IMAGE"), std::string::npos) << what;
    };
    const auto with = [&](std::size_t at, std::uint8_t value) {
        std::vector<std::byte> payload = good;
        payload[at] = static_cast<std::byte>(value);
        return payload;
    };
    const auto with_len = [&](std::size_t len) {
        std::vector<std::byte> payload = good;
        payload[kPackedImageLenOffset] = static_cast<std::byte>(len & 0xFF);
        payload[kPackedImageLenOffset + 1] = static_cast<std::byte>(len >> 8);
        return payload;
    };
    const std::size_t body = good.size() - kPackedImagePrefixSize;

    refused(std::vector<std::byte>(kPackedImagePrefixSize + kPackedImageBitmapSize - 1),
            "shorter than a prefix and a bitmap");
    refused(with(kPackedImageFormatOffset, 3), "another format");
    refused(with(kPackedImageFormatOffset, kPackedImageCoded), "words read as a coded body");
    refused(with(kPackedImageFormatOffset, 0), "format 0");
    refused(with(kPackedImageReserved8Offset, 1), "reserved byte");
    refused(with(kPackedImageReserved32Offset + 3, 1), "reserved word");
    refused(with_len(body + 1), "a body longer than the payload");
    refused(with_len(kPackedImageBitmapSize - 1), "a body shorter than its bitmap");
    refused(with_len(body - 1), "a body one byte short");
    {
        std::vector<std::byte> longer = good;
        longer.resize(good.size() + kRecordAlignment);  // a whole alignment unit of tail
        refused(longer, "more tail than padding");
    }
    {
        std::vector<std::byte> padded = good;
        padded.resize((good.size() / kRecordAlignment + 1) * kRecordAlignment);
        ASSERT_GT(padded.size(), good.size());
        padded.back() = std::byte{0x01};
        refused(padded, "nonzero padding");
    }
    {
        // Name one more word in the bitmap than the body has bytes for.
        std::vector<std::byte> extra_word = good;
        extra_word[kPackedImagePrefixSize + kPackedImageBitmapSize - 1] |= std::byte{0x80};
        refused(extra_word, "a named word with no bytes");
    }
    {
        // Clear a named word's bit: its mask and bytes are left over.
        std::vector<std::byte> leftover = good;
        std::size_t at = kPackedImagePrefixSize;
        while (leftover[at] == std::byte{0}) ++at;
        leftover[at] &= static_cast<std::byte>(static_cast<std::uint8_t>(leftover[at]) - 1);
        refused(leftover, "bytes past the last word");
    }
    {
        // A body longer than any the encoder writes, in a payload that holds
        // it: refused for its length before a byte of it is read.
        std::vector<std::byte> oversized(kPageSize + kRecordAlignment);
        const std::size_t len = kPackedImageMaxPayload - kPackedImagePrefixSize + 1;
        oversized[kPackedImageLenOffset] = static_cast<std::byte>(len & 0xFF);
        oversized[kPackedImageLenOffset + 1] = static_cast<std::byte>(len >> 8);
        oversized[kPackedImageFormatOffset] = static_cast<std::byte>(kPackedImageZeroWords);
        oversized.resize(kPackedImagePrefixSize + len);
        refused(oversized, "a body past the largest packed payload");
    }
    // The first named word's mask byte, and its first stored byte.
    const std::size_t first_mask = kPackedImagePrefixSize + kPackedImageBitmapSize;
    refused(with(first_mask, 0), "a mask of zero");
    refused(with(first_mask + 1, 0), "a stored zero byte");
}

// ---- The packed row records (GA) -----------------------------------------

// The packed payload of `raw`, or empty where the encoder declines.
std::vector<std::byte> PackedRow(std::span<const std::byte> raw) {
    std::vector<std::byte> out(AlignToRecord(raw.size()) + kRecordAlignment);
    const std::size_t n = EncodePackedRowPayload(raw, out);
    out.resize(n);
    return out;
}

// As `DecodeRecord` hands a payload back: padded to the alignment, zeros.
std::vector<std::byte> Padded(std::vector<std::byte> payload) {
    payload.resize(AlignToRecord(payload.size()));
    return payload;
}

// A row kind's payload over a row of small integers: the fixed fields, then
// a tuple of an id, three int64 cells and a short text in a 32-byte cell.
std::vector<std::byte> SmallIntegerRowPayload() {
    std::vector<std::byte> tuple(8 + 3 * 8 + 32);
    tuple[0] = std::byte{0x39};
    tuple[1] = std::byte{0x30};  // id 12345
    tuple[8] = std::byte{0x07};
    tuple[16] = std::byte{0x01};
    tuple[17] = std::byte{0x02};
    tuple[32] = std::byte{0x01};  // a tag
    tuple[33] = std::byte{0x03};  // a length
    tuple[36] = std::byte{'a'};
    tuple[37] = std::byte{'b'};
    tuple[38] = std::byte{'c'};
    std::vector<std::byte> payload(kHeapWriteFixedSize + tuple.size());
    const HeapWritePayload fields{0x2A, 0x0000'0123'0000'0040ull, 5,
                                  static_cast<std::uint16_t>(tuple.size())};
    EXPECT_TRUE(EncodeHeapWrite(payload, fields, tuple).ok());
    return payload;
}

TEST(WalPayloadTest, APackedRowKindStandsBesideEachRowKindAndNoOther) {
    const std::array<std::pair<RecordType, RecordType>, 5> pairs{{
        {RecordType::kHeapInsert, RecordType::kPackedHeapInsert},
        {RecordType::kHeapOverwrite, RecordType::kPackedHeapOverwrite},
        {RecordType::kBtreeInsert, RecordType::kPackedBtreeInsert},
        {RecordType::kUndoWrite, RecordType::kPackedUndoWrite},
        {RecordType::kUpdateRow, RecordType::kPackedUpdateRow},
    }};
    std::size_t packed_kinds = 0;
    std::size_t row_kinds = 0;
    for (std::uint8_t raw = 0; raw <= kMaxAssignedRecordType + 1; ++raw) {
        const auto type = static_cast<RecordType>(raw);
        RecordType want_packed = RecordType::kInvalid;
        RecordType want_row = RecordType::kInvalid;
        for (const auto& [row, packed] : pairs) {
            if (type == row) want_packed = packed;
            if (type == packed) want_row = row;
        }
        EXPECT_EQ(PackedRowKindOf(type), want_packed) << static_cast<int>(raw);
        EXPECT_EQ(RowKindOfPacked(type), want_row) << static_cast<int>(raw);
        EXPECT_EQ(IsPackedRowRecord(type), want_row != RecordType::kInvalid)
            << static_cast<int>(raw);
        packed_kinds += IsPackedRowRecord(type);
        row_kinds += want_packed != RecordType::kInvalid;
    }
    EXPECT_EQ(packed_kinds, 5u);
    EXPECT_EQ(row_kinds, 5u);
}

// GA-R3: the payload rebuilt is the row kind's payload, every byte, and the
// row kind's own decoder reads it as it reads a verbatim one.
TEST(WalPayloadTest, PackedRowPayloadRoundTripsThroughTheEnvelope) {
    const std::vector<std::byte> raw = SmallIntegerRowPayload();
    for (const RecordType packed_kind :
         {RecordType::kPackedHeapInsert, RecordType::kPackedHeapOverwrite,
          RecordType::kPackedBtreeInsert}) {
        const auto record =
            ThroughEnvelope(packed_kind, [&](std::span<std::byte> out) -> StatusOr<std::size_t> {
                const std::size_t n = EncodePackedRowPayload(raw, out);
                EXPECT_NE(n, 0u);
                return n;
            });
        EXPECT_LT(record.size(), EncodedRecordSize(raw.size())) << "a packed record is shorter";
        std::vector<std::byte> back(3, std::byte{0xEE});  // every byte is the decoder's to write
        const Status s = DecodePackedRowPayload(PayloadOf(record), back);
        ASSERT_TRUE(s.ok()) << s.message();
        ASSERT_EQ(back, raw);
        auto decoded = DecodeHeapWrite(back);
        ASSERT_TRUE(decoded.ok()) << decoded.status().message();
        EXPECT_EQ(decoded.value().fields.trx_id, 0x2Au);
        EXPECT_EQ(decoded.value().fields.undo_ptr, 0x0000'0123'0000'0040ull);
        EXPECT_EQ(decoded.value().fields.slot, 5u);
        EXPECT_EQ(decoded.value().tuple.size(), raw.size() - kHeapWriteFixedSize);
    }

    // An undo append: the chain link, the record's tail header and an image.
    std::vector<std::byte> tail(txn::UndoRecordTailSize(64));
    tail[0] = std::byte{0x21};  // a target page id's low byte
    tail[9] = std::byte{0x02};
    tail[tail.size() - 64] = std::byte{0x39};
    tail[tail.size() - 40] = std::byte{0x05};
    std::vector<std::byte> undo(kUndoWriteFixedSize + tail.size());
    const UndoWritePayload link{0x29, 0x0000'0122'0000'0100ull, 0x0140,
                                static_cast<std::uint16_t>(tail.size())};
    ASSERT_TRUE(EncodeUndoWrite(undo, link, tail).ok());
    const auto record = ThroughEnvelope(RecordType::kPackedUndoWrite,
                                        [&](std::span<std::byte> out) -> StatusOr<std::size_t> {
        const std::size_t n = EncodePackedRowPayload(undo, out);
        EXPECT_NE(n, 0u);
        return n;
    });
    EXPECT_LT(record.size(), EncodedRecordSize(undo.size()));
    std::vector<std::byte> back;
    const Status s = DecodePackedRowPayload(PayloadOf(record), back);
    ASSERT_TRUE(s.ok()) << s.message();
    ASSERT_EQ(back, undo);
    auto decoded = DecodeUndoWrite(back);
    ASSERT_TRUE(decoded.ok()) << decoded.status().message();
    EXPECT_EQ(decoded.value().fields.offset, 0x0140u);
    EXPECT_EQ(decoded.value().fields.prior_undo_ptr, 0x0000'0122'0000'0100ull);
    ASSERT_EQ(decoded.value().tail.size(), tail.size());
    EXPECT_EQ(std::memcmp(decoded.value().tail.data(), tail.data(), tail.size()), 0);
}

TEST(WalPayloadTest, APackedRowPayloadOfZerosIsItsPrefixAndBitmap) {
    // 16 bytes is the shortest payload a packed record is shorter for: two
    // words, a one-byte bitmap.
    const std::vector<std::byte> zeros16(16);
    EXPECT_EQ(PackedRow(zeros16).size(), kPackedRowPrefixSize + 1);
    // 65 words: nine bitmap bytes, the last word a single byte.
    const std::vector<std::byte> zeros513(513);
    const auto packed = PackedRow(zeros513);
    ASSERT_EQ(packed.size(), kPackedRowPrefixSize + 9);
    std::vector<std::byte> back;
    ASSERT_TRUE(DecodePackedRowPayload(Padded(packed), back).ok());
    EXPECT_EQ(back, zeros513);
}

TEST(WalPayloadTest, ARowPayloadThatDoesNotShrinkIsNotPacked) {
    EXPECT_TRUE(PackedRow({}).empty()) << "no payload";
    for (std::size_t len = 1; len <= kRecordAlignment; ++len) {
        EXPECT_TRUE(PackedRow(std::vector<std::byte>(len)).empty())
            << len << " bytes: the verbatim record is one alignment unit already";
    }
    EXPECT_TRUE(PackedRow(std::vector<std::byte>(200, std::byte{0xFF})).empty())
        << "nine bytes a word is more than the payload";
    EXPECT_TRUE(PackedRow(std::vector<std::byte>(kMaxPackedRowRawLen + 1)).empty())
        << "a length the prefix cannot carry";
    {
        const std::vector<std::byte> raw = SmallIntegerRowPayload();
        std::vector<std::byte> small(AlignToRecord(raw.size()) - 1);
        EXPECT_EQ(EncodePackedRowPayload(raw, small), 0u) << "a buffer under the verbatim size";
    }

    // The boundary: `full` words of eight nonzero bytes cost nine bytes each
    // on top of the prefix and the bitmap. 816 bytes leave eight bytes under
    // the limit once the last whole word is in, which the last cell needs.
    constexpr std::size_t kLen = 816;
    const auto with_full_words = [](std::size_t full) {
        std::vector<std::byte> raw(kLen);
        for (std::size_t i = 0; i < full * kPackedRowWordSize; ++i) raw[i] = std::byte{0x11};
        return raw;
    };
    const std::size_t fixed = kPackedRowPrefixSize + (kLen / kPackedRowWordSize + 7) / 8;
    const std::size_t limit = kLen - kRecordAlignment;  // the largest shorter record's payload
    const std::size_t fit = (limit - fixed) / (1 + kPackedRowWordSize);
    const auto last = PackedRow(with_full_words(fit));
    ASSERT_EQ(last.size(), fixed + fit * (1 + kPackedRowWordSize));
    EXPECT_LE(last.size(), limit);
    std::vector<std::byte> back;
    ASSERT_TRUE(DecodePackedRowPayload(Padded(last), back).ok());
    EXPECT_EQ(back, with_full_words(fit));
    EXPECT_TRUE(PackedRow(with_full_words(fit + 1)).empty());

    // The fit is asked for a whole word (`payload.hpp`): one more word of a
    // single byte would fit under the limit, and is answered 0 all the same.
    // Either answer is a correct record; this pins which one it is.
    std::vector<std::byte> nearly = with_full_words(fit);
    nearly[fit * kPackedRowWordSize] = std::byte{0x11};
    ASSERT_LE(last.size() + 2, limit);
    ASSERT_LT(limit - last.size(), 1 + kPackedRowWordSize);
    EXPECT_TRUE(PackedRow(nearly).empty());
}

// A caller's bound on the packed size changes no answer it could use: at or
// under the bound the payload is the unbounded one, byte for byte, and past
// it there is none. Every bound around the size, over sparse and dense
// payloads - the dense ones end near the whole-word fit check.
TEST(WalPayloadTest, ABoundedPackingIsTheUnboundedOneOrNothing) {
    std::uint64_t state = 0x2545F4914F6CDD1DULL;
    const auto next = [&state] {
        state ^= state << 13;
        state ^= state >> 7;
        state ^= state << 17;
        return state;
    };
    std::size_t packed = 0;
    for (int round = 0; round < 400; ++round) {
        std::vector<std::byte> raw(16 + next() % 500);
        const std::uint64_t nonzero_of_16 = next() % 16;
        for (std::byte& b : raw) {
            if (next() % 16 < nonzero_of_16) b = static_cast<std::byte>(1 + next() % 255);
        }
        const std::vector<std::byte> whole = PackedRow(raw);
        packed += !whole.empty();
        std::vector<std::byte> out(AlignToRecord(raw.size()));
        for (std::size_t bound = 0; bound <= whole.size() + 24; ++bound) {
            const std::size_t n = EncodePackedRowPayload(raw, out, bound);
            if (whole.empty() || bound < whole.size()) {
                ASSERT_EQ(n, 0u) << raw.size() << " bytes, bound " << bound;
                continue;
            }
            ASSERT_EQ(n, whole.size()) << raw.size() << " bytes, bound " << bound;
            ASSERT_TRUE(std::equal(whole.begin(), whole.end(), out.begin()));
        }
    }
    EXPECT_GT(packed, 200u);
}

TEST(WalPayloadTest, PackedRowPayloadRoundTripsEveryLengthAndDensity) {
    // A fixed seed: payloads of every length to 600 bytes and some to a
    // page, from all zeros to nearly full. Every payload that packs must be
    // a shorter record and come back itself.
    std::uint64_t state = 0x9E3779B97F4A7C15ULL;
    const auto next = [&state] {
        state ^= state << 13;
        state ^= state >> 7;
        state ^= state << 17;
        return state;
    };
    std::size_t packed_payloads = 0;
    for (int round = 0; round < 6000; ++round) {
        const std::size_t len =
            round < 4800 ? 1 + static_cast<std::size_t>(round) % 600 : 1 + next() % kPageSize;
        std::vector<std::byte> raw(len);
        const std::uint64_t density = next() % 100;  // percent of bytes nonzero
        for (std::size_t i = 0; i < len; ++i) {
            if (next() % 100 < density) raw[i] = static_cast<std::byte>(1 + next() % 255);
        }
        const auto packed = PackedRow(raw);
        if (packed.empty()) continue;
        ++packed_payloads;
        ASSERT_LT(EncodedRecordSize(packed.size()), EncodedRecordSize(len))
            << "round " << round << ": a packed record is shorter, or it is not written";
        std::vector<std::byte> back(7, std::byte{0xEE});
        const Status s = DecodePackedRowPayload(Padded(packed), back);
        ASSERT_TRUE(s.ok()) << "round " << round << ": " << s.message();
        ASSERT_EQ(back, raw) << "round " << round;
    }
    EXPECT_GT(packed_payloads, 3000u);
}

// GA-R5: a packed row record that is not exactly one encoding of one payload
// is refused, by name, and never guessed at. One cell a refusal.
TEST(WalPayloadTest, PackedRowPayloadRefusesEverythingThatIsNotOneEncoding) {
    // 84 bytes, eleven words (the last of four bytes), a two-byte bitmap.
    const std::vector<std::byte> raw = SmallIntegerRowPayload();
    ASSERT_EQ(raw.size(), 84u);
    const std::vector<std::byte> bare = PackedRow(raw);
    ASSERT_FALSE(bare.empty());
    const std::vector<std::byte> good = Padded(bare);
    ASSERT_GT(good.size(), bare.size()) << "the cells below need a byte of padding";
    std::vector<std::byte> back;
    ASSERT_TRUE(DecodePackedRowPayload(good, back).ok());
    ASSERT_EQ(back, raw);

    // Each cell names the refusal it must reach, so a cell an earlier check
    // refuses for another reason fails.
    const auto refused = [&](std::vector<std::byte> payload, const char* why) {
        std::vector<std::byte> out;
        const Status s = DecodePackedRowPayload(payload, out);
        EXPECT_EQ(s.code(), StatusCode::kCorruption) << why;
        EXPECT_NE(s.message().find("packed row record"), std::string::npos) << s.message();
        EXPECT_NE(s.message().find(why), std::string::npos) << s.message();
    };
    const auto with = [&](std::size_t at, std::uint8_t value) {
        std::vector<std::byte> payload = good;
        payload[at] = static_cast<std::byte>(value);
        return payload;
    };
    const auto with_raw_len = [&](std::size_t len) {
        std::vector<std::byte> payload = good;
        payload[kPackedRowRawLenOffset] = static_cast<std::byte>(len & 0xFF);
        payload[kPackedRowRawLenOffset + 1] = static_cast<std::byte>(len >> 8);
        return payload;
    };
    const std::size_t bitmap = kPackedRowPrefixSize;
    const std::size_t first_mask = bitmap + 2;

    refused(std::vector<std::byte>(kPackedRowPrefixSize - 1), "payload is 3 bytes, needs 4");
    refused(with(kPackedRowFormatOffset, 2), "is of format 2");
    refused(with(kPackedRowFormatOffset, 0), "is of format 0");
    refused(with(kPackedRowReservedOffset, 1), "has a nonzero reserved byte");
    refused(with_raw_len(0), "names an empty payload");
    // A payload the packed record is not shorter than: the encoder declines
    // it, so no log holds this.
    refused(with_raw_len(good.size()), "is not shorter than");
    refused(with_raw_len(good.size() - 7), "is not shorter than");
    {
        // Two nonzero words of 16 bytes: nine bytes, an aligned record of
        // 16, as long as the verbatim one. Unpadded, it is judged as its
        // record all the same.
        const std::vector<std::byte> unpadded{
            std::byte{16}, std::byte{0}, std::byte{kPackedRowZeroWords}, std::byte{0},
            std::byte{0x03}, std::byte{0x01}, std::byte{0x11}, std::byte{0x01}, std::byte{0x22}};
        refused(unpadded, "is not shorter than");
    }
    {
        // 800 bytes name a 13-byte bitmap; the body holds 4.
        std::vector<std::byte> short_bitmap(kPackedRowPrefixSize + 4);
        short_bitmap[kPackedRowRawLenOffset] = std::byte{0x20};
        short_bitmap[kPackedRowRawLenOffset + 1] = std::byte{0x03};
        short_bitmap[kPackedRowFormatOffset] = static_cast<std::byte>(kPackedRowZeroWords);
        refused(short_bitmap, "ends inside its bitmap");
    }
    refused(with(bitmap + 1, static_cast<std::uint8_t>(good[bitmap + 1]) | 0x08),
            "names word 11 of a payload of 11");
    {
        // Name one more word than the body has bytes for: the last word,
        // which the row leaves zero.
        ASSERT_EQ(static_cast<std::uint8_t>(good[bitmap + 1]) & 0x04, 0);
        std::vector<std::byte> extra_word = bare;  // no padding to read as its mask
        extra_word[bitmap + 1] |= std::byte{0x04};
        refused(extra_word, "ends inside word 10");
    }
    {
        std::vector<std::byte> cut = bare;
        cut.pop_back();  // the last named word's last byte
        refused(cut, "ends inside word 7");
    }
    refused(with(first_mask, 0), "gives it no byte");
    refused(with(first_mask + 1, 0), "stores a zero byte");
    {
        // The last word is four bytes: give it a mask naming its fifth, and
        // the byte for it.
        std::vector<std::byte> past = bare;
        past[bitmap + 1] |= std::byte{0x04};
        past.push_back(std::byte{0x10});
        past.push_back(std::byte{0x01});
        refused(past, "a byte past the payload's end");
    }
    {
        // Clear word 0's bit: every mask after it is read one word late, and
        // the last word's mask and three bytes are left over as padding.
        std::vector<std::byte> leftover = good;
        ASSERT_NE(leftover[bitmap], std::byte{0});
        leftover[bitmap] &= static_cast<std::byte>(static_cast<std::uint8_t>(leftover[bitmap]) - 1);
        refused(leftover, "has nonzero padding");
    }
    {
        std::vector<std::byte> longer = good;
        longer.resize(good.size() + kRecordAlignment);  // a whole alignment unit of tail
        refused(longer, "bytes past its last word");
    }
    {
        std::vector<std::byte> padded = good;
        padded.back() = std::byte{0x01};
        refused(padded, "has nonzero padding");
    }
}

// ---- BTREE_SPLIT ---------------------------------------------------------

// The stream's floors hold a split of kMaxBtreeSplitPages and no more, so the
// codec is the door: one page past it is refused at encode and is Corruption
// at decode, whose length otherwise agrees with the count.
TEST(WalPayloadTest, BtreeSplitPastItsPageBoundIsRefusedBothWays) {
    const std::vector<std::byte> page(kPageSize, std::byte{0x5A});
    std::vector<BtreeSplitImage> images(kMaxBtreeSplitPages, BtreeSplitImage{1, page});
    std::vector<std::byte> payload(BtreeSplitSize(kMaxBtreeSplitPages + 1));
    ASSERT_TRUE(EncodeBtreeSplit(payload, images).ok());

    images.push_back({2, page});
    EXPECT_EQ(EncodeBtreeSplit(payload, images).status().code(), StatusCode::kInvalidArgument);

    const std::uint32_t over = kMaxBtreeSplitPages + 1;
    std::memcpy(payload.data(), &over, sizeof(over));
    EXPECT_EQ(DecodeBtreeSplit(payload).status().code(), StatusCode::kCorruption);
}

// ---- PACKED_BTREE_SPLIT (FY) ---------------------------------------------

// A page of `type` as a split leaves it: a header, then rows of small
// integers over `fill` of the page and zeros after (an append split's new
// leaf is nearly empty, the leaf it left full).
Page SplitPage(PageType type, double fill, std::uint8_t salt) {
    Page page = RowsOfSmallIntegers();
    const auto end = static_cast<std::size_t>(fill * kPageSize);
    std::fill(page.begin() + static_cast<std::ptrdiff_t>(std::max<std::size_t>(end, 48)),
              page.end(), std::byte{0});
    page[0] = static_cast<std::byte>(type);
    page[1] = std::byte{1};
    page[8] = static_cast<std::byte>(salt);  // a page_lsn
    page[24] = std::byte{0x81};              // an owner oid
    return page;
}

// A page with no zero byte: what a row of random wide text leaves.
Page DensePage(std::uint8_t salt) {
    Page page;
    for (std::size_t i = 0; i < kPageSize; ++i) {
        page[i] = static_cast<std::byte>(1 + (i * 131 + salt) % 255);
    }
    return page;
}

struct SplitOut {
    std::vector<std::byte> payload;
    std::size_t packed_pages = 0;  // counted by decoding the forms back
};

SplitOut EncodeSplit(const std::vector<Page>& pages) {
    std::vector<BtreeSplitImage> images;
    for (std::size_t k = 0; k < pages.size(); ++k) {
        images.push_back({static_cast<PageId>(100 + k), pages[k]});
    }
    SplitOut out;
    out.payload.assign(BtreeSplitSize(images.size()), std::byte{0xCC});
    auto enc = EncodePackedBtreeSplit(out.payload, images);
    EXPECT_TRUE(enc.ok()) << enc.status().message();
    if (!enc.ok()) return out;
    out.payload.resize(enc.value());
    for (std::size_t at = kPackedSplitFixedSize, k = 0; k < pages.size(); ++k) {
        const bool packed = out.payload[at + 4] == static_cast<std::byte>(kSplitPagePacked);
        out.packed_pages += packed;
        const std::size_t len =
            packed ? AlignToRecord(kPackedImagePrefixSize +
                                   (static_cast<std::size_t>(out.payload[at + 8]) |
                                    static_cast<std::size_t>(out.payload[at + 9]) << 8))
                   : kPageSize;
        at += kPackedSplitEntryHeaderSize + len;
    }
    return out;
}

// BTREE-AB-001 F3: BTREE_UNLINK's one form is the packed page list, and a
// list none of whose pages packs - kind 30's bytes - decodes as kind 44,
// where kind 37 refuses it ("packs no page").
TEST(WalPayloadTest, AnUnlinkWhosePagesDoNotPackDecodesAsKind44) {
    const std::vector<Page> pages = {DensePage(1), DensePage(2), DensePage(3)};
    const SplitOut out = EncodeSplit(pages);
    ASSERT_EQ(out.packed_pages, 0u);
    ASSERT_EQ(out.payload.size(), BtreeSplitSize(pages.size()));
    std::vector<std::byte> storage;
    auto images = DecodeSplitPages(RecordType::kBtreeUnlink, out.payload, storage);
    ASSERT_TRUE(images.ok()) << images.status().message();
    ASSERT_EQ(images.value().size(), pages.size());
    for (std::size_t k = 0; k < pages.size(); ++k) {
        EXPECT_EQ(images.value()[k].page_id, static_cast<PageId>(100 + k));
        EXPECT_TRUE(std::equal(pages[k].begin(), pages[k].end(), images.value()[k].image.begin()));
    }
    EXPECT_EQ(DecodeSplitPages(RecordType::kPackedBtreeSplit, out.payload, storage).status().code(),
              StatusCode::kCorruption);
    EXPECT_TRUE(IsPageListRecord(RecordType::kBtreeUnlink));
    EXPECT_FALSE(IsBtreeSplitRecord(RecordType::kBtreeUnlink));
}

// FY-R1: every page comes back byte for byte, for every page type a split
// writes - the clustered tree's two, the index's two, the anchor - through
// the record envelope, with page ids and order kept.
TEST(WalPayloadTest, PackedBtreeSplitRoundTripsEveryPageTypeASplitWrites) {
    const std::vector<Page> pages = {
        SplitPage(PageType::kBtreeLeaf, 0.98, 1),     SplitPage(PageType::kBtreeLeaf, 0.02, 2),
        SplitPage(PageType::kBtreeInternal, 0.3, 3),  SplitPage(PageType::kIndexLeaf, 0.6, 4),
        SplitPage(PageType::kIndexInternal, 0.1, 5),  SplitPage(PageType::kAnchor, 0.05, 6)};
    const SplitOut out = EncodeSplit(pages);
    EXPECT_EQ(out.packed_pages, pages.size());
    EXPECT_LT(out.payload.size(), BtreeSplitSize(pages.size()));
    EXPECT_EQ(out.payload.size() % kRecordAlignment, 0u);

    std::vector<std::byte> record(EncodedRecordSize(out.payload.size()));
    ASSERT_TRUE(EncodeRecord(kds::wal::RecordKey{}, record, RecordSpec{RecordType::kPackedBtreeSplit, 42, 100, 0},
                             kSegmentHeaderSize, out.payload)
                    .ok());
    std::vector<std::byte> storage;
    auto images = DecodeSplitPages(RecordType::kPackedBtreeSplit, PayloadOf(record), storage);
    ASSERT_TRUE(images.ok()) << images.status().message();
    ASSERT_EQ(images.value().size(), pages.size());
    for (std::size_t k = 0; k < pages.size(); ++k) {
        EXPECT_EQ(images.value()[k].page_id, 100 + k);
        ASSERT_EQ(images.value()[k].image.size(), kPageSize);
        EXPECT_TRUE(std::equal(pages[k].begin(), pages[k].end(), images.value()[k].image.begin()))
            << "page " << k;
    }
}

// A page that does not pack rides verbatim beside packed ones, and the
// record of a split with no page that packs is kind 30's to write.
TEST(WalPayloadTest, PackedBtreeSplitCarriesPagesThatDoNotPackVerbatim) {
    const std::vector<Page> mixed = {DensePage(1), SplitPage(PageType::kBtreeLeaf, 0.5, 2),
                                     DensePage(3)};
    const SplitOut out = EncodeSplit(mixed);
    EXPECT_EQ(out.packed_pages, 1u);
    std::vector<std::byte> storage;
    auto images = DecodePackedBtreeSplit(out.payload, storage);
    ASSERT_TRUE(images.ok()) << images.status().message();
    for (std::size_t k = 0; k < mixed.size(); ++k) {
        EXPECT_TRUE(std::equal(mixed[k].begin(), mixed[k].end(), images.value()[k].image.begin()));
    }
    // A split no page of which packs is kind 30's payload byte for byte, so
    // the writer logs it as kind 30 with no second encoding.
    const std::vector<Page> dense = {DensePage(4), DensePage(5)};
    const SplitOut none = EncodeSplit(dense);
    EXPECT_EQ(none.packed_pages, 0u);
    const BtreeSplitImage dense_images[] = {{100, dense[0]}, {101, dense[1]}};
    std::vector<std::byte> verbatim(BtreeSplitSize(2));
    ASSERT_TRUE(EncodeBtreeSplit(verbatim, dense_images).ok());
    EXPECT_TRUE(none.payload == verbatim);
}

// The deepest split, and the random pages of every density: each page back
// whole, and the record never longer than kind 30's (FY-R6).
TEST(WalPayloadTest, PackedBtreeSplitOfThirtyFourPagesOfEveryDensityRoundTrips) {
    std::uint64_t state = 0x2545F4914F6CDD1DULL;
    const auto next = [&state] {
        state ^= state << 13;
        state ^= state >> 7;
        state ^= state << 17;
        return state;
    };
    for (int round = 0; round < 20; ++round) {
        std::vector<Page> pages(kMaxBtreeSplitPages);
        for (Page& page : pages) {
            page.fill(std::byte{0});
            const std::uint64_t density = next() % 101;
            for (std::size_t i = 0; i < kPageSize; ++i) {
                if (next() % 100 < density) page[i] = static_cast<std::byte>(1 + next() % 255);
            }
        }
        pages[0] = SplitPage(PageType::kBtreeLeaf, 0.4, 9);  // at least one page packs
        const SplitOut out = EncodeSplit(pages);
        ASSERT_LE(out.payload.size(), BtreeSplitSize(pages.size()));
        std::vector<std::byte> storage;
        auto images = DecodePackedBtreeSplit(out.payload, storage);
        ASSERT_TRUE(images.ok()) << "round " << round << ": " << images.status().message();
        for (std::size_t k = 0; k < pages.size(); ++k) {
            ASSERT_TRUE(std::equal(pages[k].begin(), pages[k].end(), images.value()[k].image.begin()))
                << "round " << round << " page " << k;
        }
    }
    std::vector<Page> over(kMaxBtreeSplitPages + 1, SplitPage(PageType::kBtreeLeaf, 0.5, 1));
    std::vector<BtreeSplitImage> images;
    for (const Page& p : over) images.push_back({1, p});
    std::vector<std::byte> payload(BtreeSplitSize(images.size()));
    EXPECT_EQ(EncodePackedBtreeSplit(payload, images).status().code(), StatusCode::kInvalidArgument);
}

// FY-R2: a record that is not exactly one encoding of its pages is refused
// by name, and no image is answered, so a caller lays no page.
TEST(WalPayloadTest, PackedBtreeSplitRefusesEverythingThatIsNotOneEncoding) {
    const SplitOut out = EncodeSplit({SplitPage(PageType::kBtreeLeaf, 0.9, 1), DensePage(2),
                                      SplitPage(PageType::kBtreeInternal, 0.1, 3)});
    const std::vector<std::byte>& good = out.payload;
    {
        std::vector<std::byte> storage;
        ASSERT_TRUE(DecodePackedBtreeSplit(good, storage).ok());
    }
    const auto refused = [](std::vector<std::byte> payload, const char* what) {
        std::vector<std::byte> storage;
        auto r = DecodePackedBtreeSplit(payload, storage);
        ASSERT_FALSE(r.ok()) << what;
        EXPECT_EQ(r.status().code(), StatusCode::kCorruption) << what;
        EXPECT_NE(r.status().message().find("PACKED_BTREE_SPLIT"), std::string::npos) << what;
    };
    const auto with = [&](std::size_t at, std::uint8_t value) {
        std::vector<std::byte> payload = good;
        payload[at] = static_cast<std::byte>(value);
        return payload;
    };
    const auto with_count = [&](std::uint32_t count) {
        std::vector<std::byte> payload = good;
        std::memcpy(payload.data(), &count, sizeof(count));
        return payload;
    };
    // The first entry is packed: its header at 8, its packed prefix at 16.
    const std::size_t e0 = kPackedSplitFixedSize;
    ASSERT_EQ(good[e0 + 4], static_cast<std::byte>(kSplitPagePacked));

    refused(std::vector<std::byte>(kPackedSplitFixedSize - 1), "shorter than its count");
    refused(with_count(0), "a count of 0");
    refused(with_count(kMaxBtreeSplitPages + 1), "a count past the bound");
    refused(with_count(4), "a count above its entries");
    refused(with_count(2), "a count below its entries");
    refused(with(4, 1), "the record's reserved word");
    refused(with(e0 + 5, 1), "an entry's reserved byte");
    refused(with(e0 + 7, 1), "an entry's reserved u16");
    refused(with(e0 + 4, 2), "an unknown form");
    {
        // Read as verbatim, the page runs into the next entry's header,
        // which lands inside the dense page and fails its reserved bytes.
        std::vector<std::byte> storage;
        auto r = DecodePackedBtreeSplit(with(e0 + 4, kSplitPageVerbatim), storage);
        ASSERT_FALSE(r.ok());
        EXPECT_NE(r.status().message().find("entry 1 has a nonzero reserved field"), std::string::npos)
            << r.status().message();
    }
    {
        // A packed entry's padding is the record's and must be zero: found
        // through DecodePackedPageImage's own check, which sees it only if
        // it is handed the entry whole.
        const std::size_t len0 = static_cast<std::size_t>(good[e0 + 8]) |
                                 static_cast<std::size_t>(good[e0 + 9]) << 8;
        const std::size_t raw = kPackedImagePrefixSize + len0;
        if (raw % kRecordAlignment != 0) {
            refused(with(e0 + kPackedSplitEntryHeaderSize + raw, 1), "nonzero padding in a packed entry");
        } else {
            ADD_FAILURE() << "the first entry has no padding to set; change the page";
        }
    }
    {
        // A record cut inside a packed entry's prefix.
        std::vector<std::byte> cut(good.begin(),
                                   good.begin() + static_cast<std::ptrdiff_t>(e0 + kPackedSplitEntryHeaderSize + 4));
        refused(cut, "a packed prefix cut short");
    }
    refused(with(e0 + kPackedSplitEntryHeaderSize + kPackedImageFormatOffset, 3),
            "a packed page DH-R2 refuses");
    {
        std::vector<std::byte> longer = good;
        longer.resize(good.size() + kRecordAlignment);
        refused(longer, "bytes past the last entry");
    }
    {
        std::vector<std::byte> shorter = good;
        shorter.resize(good.size() - kRecordAlignment);
        refused(shorter, "an entry that runs past its payload");
    }
    {
        // Every page verbatim: the writer logs that split as kind 30.
        const Page dense = DensePage(7);
        std::vector<std::byte> all_verbatim(kPackedSplitFixedSize + kPackedSplitEntryHeaderSize + kPageSize);
        const std::uint32_t one = 1;
        std::memcpy(all_verbatim.data(), &one, sizeof(one));
        std::memcpy(all_verbatim.data() + kPackedSplitFixedSize + kPackedSplitEntryHeaderSize,
                    dense.data(), kPageSize);
        refused(all_verbatim, "a record that packs no page");
    }
}

// ---- CHECKPOINT ----------------------------------------------------------

TEST(WalPayloadTest, CheckpointBeginRoundTripsBothTables) {
    // Each carries its undo-chain head (RV10). The third is kNoUndoPtr,
    // which is legal and means the transaction had written nothing yet.
    const std::vector<CheckpointActiveTxn> txns = {
        {7, 0x00010020ull}, {9, 0x00020038ull}, {0x0000FFFFFFFFFFFFull, 0}};
    const std::vector<CheckpointDirtyPage> dirty = {
        {1, 4096}, {2, 8192}, {kInvalidPageId - 1, 0x1234567890ull}};

    const auto record =
        ThroughEnvelope(RecordType::kCheckpointBegin, [&](std::span<std::byte> out) {
            return EncodeCheckpointBegin(out, txns, dirty);
        });
    auto decoded = DecodeCheckpointBegin(PayloadOf(record));
    ASSERT_TRUE(decoded.ok()) << decoded.status().message();
    ASSERT_EQ(decoded.value().active_txns.size(), txns.size());
    for (std::size_t i = 0; i < txns.size(); ++i) {
        EXPECT_EQ(decoded.value().active_txns[i].txn_id, txns[i].txn_id) << "txn " << i;
        EXPECT_EQ(decoded.value().active_txns[i].last_undo_ptr, txns[i].last_undo_ptr)
            << "txn " << i;
    }
    ASSERT_EQ(decoded.value().dirty_pages.size(), dirty.size());
    for (std::size_t i = 0; i < dirty.size(); ++i) {
        EXPECT_EQ(decoded.value().dirty_pages[i].page_id, dirty[i].page_id) << "entry " << i;
        EXPECT_EQ(decoded.value().dirty_pages[i].rec_lsn, dirty[i].rec_lsn) << "entry " << i;
    }
}

TEST(WalPayloadTest, CheckpointBeginRoundTripsEmptyTables) {
    // A quiet core still checkpoints; nothing live and nothing dirty is the
    // normal steady state, not an edge case.
    const auto record =
        ThroughEnvelope(RecordType::kCheckpointBegin,
                        [&](std::span<std::byte> out) { return EncodeCheckpointBegin(out, {}, {}); });
    auto decoded = DecodeCheckpointBegin(PayloadOf(record));
    ASSERT_TRUE(decoded.ok()) << decoded.status().message();
    EXPECT_TRUE(decoded.value().active_txns.empty());
    EXPECT_TRUE(decoded.value().dirty_pages.empty());
}

// BTREE-AB-001 Q6 (a): the pending leaves ride after both tables, and a
// list that is empty writes no section, so the record is byte for byte what
// a build before the section wrote; a decoder before it reads the tables and
// stops, and a count past the bytes is refused.
TEST(WalPayloadTest, CheckpointBeginCarriesThePendingLeavesAfterBothTables) {
    const std::vector<CheckpointActiveTxn> txns = {{7, 0x00010020ull}};
    const std::vector<CheckpointDirtyPage> dirty = {{2, 8192}};
    const std::vector<CheckpointPendingLeaf> pending = {{40, 0x1000}, {41, 0x2000}};
    std::vector<std::byte> out(CheckpointBeginSize(txns.size(), dirty.size(), pending.size()));
    auto size = EncodeCheckpointBegin(out, txns, dirty, pending);
    ASSERT_TRUE(size.ok()) << size.status().message();
    EXPECT_EQ(size.value(), CheckpointBeginSize(1, 1) + kPendingLeafCountSize +
                                2 * kPendingLeafEntrySize);
    auto decoded = DecodeCheckpointBegin(out);
    ASSERT_TRUE(decoded.ok()) << decoded.status().message();
    ASSERT_EQ(decoded.value().dirty_pages.size(), 1u);
    ASSERT_EQ(decoded.value().pending_leaves.size(), 2u);
    EXPECT_EQ(decoded.value().pending_leaves[1].page_id, 41u);
    EXPECT_EQ(decoded.value().pending_leaves[1].unlink_lsn, 0x2000u);

    std::vector<std::byte> none(CheckpointBeginSize(1, 1, 0));
    ASSERT_EQ(EncodeCheckpointBegin(none, txns, dirty, {}).value(), CheckpointBeginSize(1, 1));
    std::vector<std::byte> before(CheckpointBeginSize(1, 1));
    ASSERT_TRUE(EncodeCheckpointBegin(before, txns, dirty).ok());
    EXPECT_EQ(none, before) << "an empty list moved the record's bytes";
    auto plain = DecodeCheckpointBegin(before);
    ASSERT_TRUE(plain.ok());
    EXPECT_TRUE(plain.value().pending_leaves.empty());

    const std::uint32_t huge = 0xFFFFFFFFu;
    std::memcpy(out.data() + CheckpointBeginSize(1, 1), &huge, sizeof(huge));
    EXPECT_EQ(DecodeCheckpointBegin(out).status().code(), StatusCode::kCorruption);
}

TEST(WalPayloadTest, CheckpointBeginRejectsCountsTheRecordDoesNotBack) {
    const std::vector<CheckpointActiveTxn> txns = {{1, 0}};
    const std::vector<CheckpointDirtyPage> dirty = {{5, 64}};
    std::vector<std::byte> out(CheckpointBeginSize(txns.size(), dirty.size()));
    auto size = EncodeCheckpointBegin(out, txns, dirty);
    ASSERT_TRUE(size.ok()) << size.status().message();

    // A count that would have the decoder read - and reserve - far past the
    // bytes the record actually carries.
    const std::uint32_t huge = 0xFFFFFFFFu;
    std::memcpy(out.data() + kCheckpointDirtyCountOffset, &huge, sizeof(huge));
    EXPECT_EQ(DecodeCheckpointBegin(std::span(out).first(size.value())).status().code(),
              StatusCode::kCorruption);
}

TEST(WalPayloadTest, CheckpointBeginRejectsAnInvalidPageIdInTheDirtyTable) {
    const std::vector<CheckpointDirtyPage> dirty = {{kInvalidPageId, 64}};
    std::vector<std::byte> out(CheckpointBeginSize(0, dirty.size()));
    auto size = EncodeCheckpointBegin(out, {}, dirty);
    ASSERT_TRUE(size.ok());
    EXPECT_EQ(DecodeCheckpointBegin(std::span(out).first(size.value())).status().code(),
              StatusCode::kCorruption);
}

TEST(WalPayloadTest, CheckpointBeginRejectsAZeroTxnIdInTheActiveTable) {
    // 0 means "non-transactional" in the envelope, so it can never name a
    // live transaction.
    const std::vector<CheckpointActiveTxn> txns = {{0, 0}};
    std::vector<std::byte> out(CheckpointBeginSize(txns.size(), 0));
    EXPECT_EQ(EncodeCheckpointBegin(out, txns, {}).status().code(), StatusCode::kInvalidArgument);
}

TEST(WalPayloadTest, CheckpointEndRoundTrips) {
    CheckpointEndPayload fields{};
    fields.redo_start_lsn = 0x0102030405060708ull;

    const auto record = ThroughEnvelope(RecordType::kCheckpointEnd, [&](std::span<std::byte> out) {
        return EncodeCheckpointEnd(out, fields);
    });
    auto decoded = DecodeCheckpointEnd(PayloadOf(record));
    ASSERT_TRUE(decoded.ok()) << decoded.status().message();
    EXPECT_EQ(decoded.value().redo_start_lsn, fields.redo_start_lsn);
    EXPECT_EQ(decoded.value().wall_time_us, 0u);
}

// ED-S1: the wall-clock mark rides after the redo start, and an 8-byte end
// - every build's before ED (ED-R7) - decodes with no mark.
TEST(WalPayloadTest, CheckpointEndCarriesAWallTimeAndReadsAPreEdEndAsNone) {
    const CheckpointEndPayload fields{0x11, 1796083912000001ull};
    std::array<std::byte, kCheckpointEndPayloadSize> out{};
    ASSERT_EQ(EncodeCheckpointEnd(out, fields).value(), kCheckpointEndPayloadSize);
    auto decoded = DecodeCheckpointEnd(out);
    ASSERT_TRUE(decoded.ok());
    EXPECT_EQ(decoded.value().redo_start_lsn, 0x11u);
    EXPECT_EQ(decoded.value().wall_time_us, fields.wall_time_us);
    auto old = DecodeCheckpointEnd(std::span<const std::byte>(out).first(kCheckpointEndBaseSize));
    ASSERT_TRUE(old.ok());
    EXPECT_EQ(old.value().redo_start_lsn, 0x11u);
    EXPECT_EQ(old.value().wall_time_us, 0u);
    EXPECT_FALSE(DecodeCheckpointEnd(std::span<const std::byte>(out).first(7)).ok());
}

// ---- Record type registry ------------------------------------------------

TEST(WalPayloadTest, AppendedTypesAreAssignedAndNamed) {
    // The enum is frozen and append-only, so every number here is a
    // compatibility fact and this test is meant to be *extended* when one is
    // appended - never edited. UNDO_WRITE and FREE went after PAD, so PAD is
    // still 13; VARHEAP_APPEND after both; INDEX_INSERT after all of them.
    EXPECT_EQ(static_cast<std::uint8_t>(RecordType::kPad), 13);
    EXPECT_EQ(static_cast<std::uint8_t>(RecordType::kUndoWrite), 14);
    EXPECT_EQ(static_cast<std::uint8_t>(RecordType::kFree), 15);
    EXPECT_EQ(static_cast<std::uint8_t>(RecordType::kVarHeapAppend), 16);
    EXPECT_EQ(static_cast<std::uint8_t>(RecordType::kIndexInsert), 17);
    EXPECT_EQ(static_cast<std::uint8_t>(RecordType::kAssertReserve), 18);
    EXPECT_EQ(static_cast<std::uint8_t>(RecordType::kAssertCommit), 19);
    EXPECT_EQ(static_cast<std::uint8_t>(RecordType::kAssertRollback), 20);
    EXPECT_EQ(static_cast<std::uint8_t>(RecordType::kAssertBuild), 21);
    EXPECT_EQ(static_cast<std::uint8_t>(RecordType::kAssertDrop), 22);
    EXPECT_EQ(static_cast<std::uint8_t>(RecordType::kHeapDeleteUnmark), 23);
    EXPECT_EQ(static_cast<std::uint8_t>(RecordType::kAssertSnapshot), 24);
    EXPECT_EQ(static_cast<std::uint8_t>(RecordType::kPageHandoff), 25);
    EXPECT_EQ(static_cast<std::uint8_t>(RecordType::kAnchorUpdate), 26);
    EXPECT_EQ(static_cast<std::uint8_t>(RecordType::kTxnPrepare), 27);
    EXPECT_EQ(static_cast<std::uint8_t>(RecordType::kVarHeapRelease), 28);
    EXPECT_EQ(static_cast<std::uint8_t>(RecordType::kBtreeInsert), 29);
    EXPECT_EQ(static_cast<std::uint8_t>(RecordType::kBtreeSplit), 30);
    EXPECT_EQ(static_cast<std::uint8_t>(RecordType::kBackupBegin), 31);
    EXPECT_EQ(static_cast<std::uint8_t>(RecordType::kBackupEnd), 32);
    EXPECT_EQ(static_cast<std::uint8_t>(RecordType::kAnchorSlotRemove), 33);
    EXPECT_EQ(static_cast<std::uint8_t>(RecordType::kAssertPending), 34);
    // Derived from the enum now, not typed here: pinning it as a literal is
    // what let type 23 ship unwritable (record.hpp).
    EXPECT_EQ(static_cast<std::uint8_t>(RecordType::kPackedPageImage), 35);
    EXPECT_EQ(static_cast<std::uint8_t>(RecordType::kSlotFree), 36);
    EXPECT_EQ(static_cast<std::uint8_t>(RecordType::kPackedBtreeSplit), 37);
    EXPECT_EQ(static_cast<std::uint8_t>(RecordType::kPackedHeapInsert), 38);
    EXPECT_EQ(static_cast<std::uint8_t>(RecordType::kPackedHeapOverwrite), 39);
    EXPECT_EQ(static_cast<std::uint8_t>(RecordType::kPackedBtreeInsert), 40);
    EXPECT_EQ(static_cast<std::uint8_t>(RecordType::kPackedUndoWrite), 41);
    EXPECT_EQ(static_cast<std::uint8_t>(RecordType::kUpdateRow), 42);
    EXPECT_EQ(static_cast<std::uint8_t>(RecordType::kPackedUpdateRow), 43);
    EXPECT_EQ(static_cast<std::uint8_t>(RecordType::kBtreeUnlink), 44);
    EXPECT_EQ(static_cast<std::uint8_t>(RecordType::kDeltaUpdateRow), 45);
    EXPECT_EQ(static_cast<std::uint8_t>(RecordType::kVarHeapRefill), 46);
    EXPECT_EQ(static_cast<std::uint8_t>(RecordType::kVarHeapReplace), 47);
    EXPECT_EQ(kMaxAssignedRecordType, 47);
    EXPECT_STREQ(RecordTypeName(RecordType::kVarHeapReplace), "VARHEAP_REPLACE");
    EXPECT_STREQ(RecordTypeName(RecordType::kVarHeapRefill), "VARHEAP_REFILL");
    EXPECT_STREQ(RecordTypeName(RecordType::kDeltaUpdateRow), "DELTA_UPDATE_ROW");
    EXPECT_STREQ(RecordTypeName(RecordType::kBtreeUnlink), "BTREE_UNLINK");
    EXPECT_STREQ(RecordTypeName(RecordType::kUpdateRow), "UPDATE_ROW");
    EXPECT_STREQ(RecordTypeName(RecordType::kPackedUpdateRow), "PACKED_UPDATE_ROW");
    EXPECT_STREQ(RecordTypeName(RecordType::kPackedHeapInsert), "PACKED_HEAP_INSERT");
    EXPECT_STREQ(RecordTypeName(RecordType::kPackedHeapOverwrite), "PACKED_HEAP_OVERWRITE");
    EXPECT_STREQ(RecordTypeName(RecordType::kPackedBtreeInsert), "PACKED_BTREE_INSERT");
    EXPECT_STREQ(RecordTypeName(RecordType::kPackedUndoWrite), "PACKED_UNDO_WRITE");
    EXPECT_TRUE(IsAssignedRecordType(static_cast<std::uint8_t>(RecordType::kPackedBtreeSplit)));
    EXPECT_STREQ(RecordTypeName(RecordType::kPackedBtreeSplit), "PACKED_BTREE_SPLIT");
    EXPECT_TRUE(IsAssignedRecordType(static_cast<std::uint8_t>(RecordType::kSlotFree)));
    EXPECT_STREQ(RecordTypeName(RecordType::kSlotFree), "SLOT_FREE");
    EXPECT_TRUE(IsAssignedRecordType(static_cast<std::uint8_t>(RecordType::kPackedPageImage)));
    EXPECT_STREQ(RecordTypeName(RecordType::kPackedPageImage), "PACKED_PAGE_IMAGE");
    EXPECT_TRUE(IsAssignedRecordType(static_cast<std::uint8_t>(RecordType::kAssertPending)));
    EXPECT_STREQ(RecordTypeName(RecordType::kAssertPending), "ASSERT_PENDING");
    EXPECT_TRUE(IsAssignedRecordType(static_cast<std::uint8_t>(RecordType::kAnchorSlotRemove)));
    EXPECT_STREQ(RecordTypeName(RecordType::kAnchorSlotRemove), "ANCHOR_SLOT_REMOVE");
    EXPECT_TRUE(IsAssignedRecordType(static_cast<std::uint8_t>(RecordType::kBackupBegin)));
    EXPECT_TRUE(IsAssignedRecordType(static_cast<std::uint8_t>(RecordType::kBackupEnd)));

    EXPECT_TRUE(IsAssignedRecordType(static_cast<std::uint8_t>(RecordType::kUndoWrite)));
    EXPECT_TRUE(IsAssignedRecordType(static_cast<std::uint8_t>(RecordType::kFree)));
    EXPECT_TRUE(IsAssignedRecordType(static_cast<std::uint8_t>(RecordType::kVarHeapAppend)));
    EXPECT_TRUE(IsAssignedRecordType(static_cast<std::uint8_t>(RecordType::kIndexInsert)));
    EXPECT_TRUE(IsAssignedRecordType(static_cast<std::uint8_t>(RecordType::kPageHandoff)));
    EXPECT_TRUE(IsAssignedRecordType(static_cast<std::uint8_t>(RecordType::kAnchorUpdate)));
    EXPECT_TRUE(IsAssignedRecordType(static_cast<std::uint8_t>(RecordType::kTxnPrepare)));
    EXPECT_TRUE(IsAssignedRecordType(static_cast<std::uint8_t>(RecordType::kVarHeapRelease)));
    EXPECT_TRUE(IsAssignedRecordType(static_cast<std::uint8_t>(RecordType::kBtreeInsert)));
    EXPECT_TRUE(IsAssignedRecordType(static_cast<std::uint8_t>(RecordType::kBtreeSplit)));
    EXPECT_FALSE(IsAssignedRecordType(kMaxAssignedRecordType + 1));
    EXPECT_STREQ(RecordTypeName(RecordType::kUndoWrite), "UNDO_WRITE");
    EXPECT_STREQ(RecordTypeName(RecordType::kFree), "FREE");
    EXPECT_STREQ(RecordTypeName(RecordType::kVarHeapAppend), "VARHEAP_APPEND");
    EXPECT_STREQ(RecordTypeName(RecordType::kIndexInsert), "INDEX_INSERT");
    EXPECT_STREQ(RecordTypeName(RecordType::kPageHandoff), "PAGE_HANDOFF");
    EXPECT_STREQ(RecordTypeName(RecordType::kAnchorUpdate), "ANCHOR_UPDATE");
    EXPECT_STREQ(RecordTypeName(RecordType::kBtreeInsert), "BTREE_INSERT");
    EXPECT_STREQ(RecordTypeName(RecordType::kBtreeSplit), "BTREE_SPLIT");
    EXPECT_STREQ(RecordTypeName(RecordType::kTxnPrepare), "TXN_PREPARE");
    EXPECT_STREQ(RecordTypeName(RecordType::kVarHeapRelease), "VARHEAP_RELEASE");
}

// ---- VARHEAP_RELEASE (VC-B1) ---------------------------------------------

TEST(WalPayloadTest, VarHeapReleaseRoundTripsThroughTheEnvelope) {
    // **Through the envelope, not only through the payload codec.** That is
    // the whole point of this shape here: `EncodeRecord` refuses any type
    // above `kMaxAssignedRecordType`, and a payload-only test would pass
    // for a type nothing can actually write - which is exactly how
    // HEAP_DELETE_UNMARK shipped unwritable (record.hpp).
    const VarHeapReleasePayload fields{4242};

    const auto record = ThroughEnvelope(RecordType::kVarHeapRelease, [&](std::span<std::byte> out) {
        return EncodeVarHeapRelease(out, fields);
    });
    auto decoded = DecodeVarHeapRelease(PayloadOf(record));
    ASSERT_TRUE(decoded.ok()) << decoded.status().message();
    EXPECT_EQ(decoded.value().slot, fields.slot);
}

TEST(WalPayloadTest, VarHeapReleaseRefusesAShortBuffer) {
    std::array<std::byte, kVarHeapReleasePayloadSize - 1> tight{};
    EXPECT_FALSE(EncodeVarHeapRelease(tight, VarHeapReleasePayload{1}).ok());
    EXPECT_FALSE(DecodeVarHeapRelease(tight).ok());
}

TEST(WalPayloadTest, AnchorUpdateRoundTripsThroughTheEnvelope) {
    const auto record = ThroughEnvelope(RecordType::kAnchorUpdate,
                                        [](std::span<std::byte> out) {
                                            return EncodeAnchorUpdate(
                                                out, AnchorUpdatePayload{9001, 310});
                                        });
    auto decoded = DecodeAnchorUpdate(PayloadOf(record));
    ASSERT_TRUE(decoded.ok()) << decoded.status().message();
    EXPECT_EQ(decoded.value().index_oid, 9001u);
    EXPECT_EQ(decoded.value().root, 310u);
}

TEST(WalPayloadTest, AnchorSlotRemoveRoundTripsThroughTheEnvelopeAndRefusesOidZero) {
    // BY-R5: written through the envelope, so a kind `EncodeRecord` could not
    // write would fail here.
    const auto record = ThroughEnvelope(RecordType::kAnchorSlotRemove,
                                        [](std::span<std::byte> out) {
                                            return EncodeAnchorSlotRemove(out, 9001);
                                        });
    auto decoded = DecodeAnchorSlotRemove(PayloadOf(record));
    ASSERT_TRUE(decoded.ok()) << decoded.status().message();
    EXPECT_EQ(decoded.value(), 9001u);

    std::array<std::byte, kAnchorSlotRemovePayloadSize> zero{};
    EXPECT_EQ(DecodeAnchorSlotRemove(zero).status().code(), StatusCode::kCorruption)
        << "oid 0 is the clustered root, which is never removed";
    std::array<std::byte, kAnchorSlotRemovePayloadSize - 1> tight{};
    EXPECT_FALSE(EncodeAnchorSlotRemove(tight, 1).ok());
    EXPECT_FALSE(DecodeAnchorSlotRemove(tight).ok());
}

// ---- INDEX_INSERT --------------------------------------------------------

TEST(WalPayloadTest, IndexInsertRoundTrips) {
    const std::vector<std::byte> entry(37, std::byte{0xC3});
    std::vector<std::byte> buf(kIndexInsertFixedSize + entry.size());
    const IndexInsertPayload fields{1234, /*entry_len=*/0};  // set from the span
    auto n = EncodeIndexInsert(buf, fields, entry);
    ASSERT_TRUE(n.ok()) << n.status().message();
    EXPECT_EQ(n.value(), buf.size());

    auto decoded = DecodeIndexInsert(buf);
    ASSERT_TRUE(decoded.ok()) << decoded.status().message();
    EXPECT_EQ(decoded.value().fields.slot, 1234);
    EXPECT_EQ(decoded.value().fields.entry_len, entry.size());
    ASSERT_EQ(decoded.value().entry.size(), entry.size());
    EXPECT_EQ(std::memcmp(decoded.value().entry.data(), entry.data(), entry.size()), 0);
}

TEST(WalPayloadTest, IndexInsertRefusesAnEmptyEntryAndALyingLength) {
    // An entry is never empty - a key is at least one byte plus the tuple key - and
    // a length claiming more than was written must not size a read.
    std::vector<std::byte> buf(kIndexInsertFixedSize + 4);
    EXPECT_FALSE(EncodeIndexInsert(buf, IndexInsertPayload{0, 0}, {}).ok());

    const std::vector<std::byte> entry(4, std::byte{1});
    ASSERT_TRUE(EncodeIndexInsert(buf, IndexInsertPayload{0, 0}, entry).ok());
    // Truncate the payload behind the length's back.
    buf.resize(kIndexInsertFixedSize + 2);
    auto decoded = DecodeIndexInsert(buf);
    EXPECT_FALSE(decoded.ok());
    EXPECT_EQ(decoded.status().code(), StatusCode::kCorruption);
}

// ---- VARHEAP_APPEND ------------------------------------------------------

TEST(WalPayloadTest, VarHeapAppendRoundTrips) {
    const std::string text(4000, 'v');
    auto value = std::as_bytes(std::span<const char>(text));

    std::vector<std::byte> buf(kVarHeapAppendFixedSize + value.size());
    const VarHeapAppendPayload fields{/*slot=*/7, /*reserved=*/0, /*value_len=*/0};
    auto n = EncodeVarHeapAppend(buf, fields, value);
    ASSERT_TRUE(n.ok()) << n.status().message();
    EXPECT_EQ(n.value(), buf.size());

    auto decoded = DecodeVarHeapAppend(buf);
    ASSERT_TRUE(decoded.ok()) << decoded.status().message();
    EXPECT_EQ(decoded.value().fields.slot, 7);
    EXPECT_EQ(decoded.value().fields.value_len, value.size());
    EXPECT_TRUE(std::equal(decoded.value().value.begin(), decoded.value().value.end(),
                           value.begin()));
}

TEST(WalPayloadTest, VarHeapAppendLengthComesFromTheSpanNotTheField) {
    // The two records of one fact cannot be allowed to disagree on disk, so
    // the caller's value_len is ignored rather than trusted.
    const std::string text("abc");
    auto value = std::as_bytes(std::span<const char>(text));

    std::vector<std::byte> buf(kVarHeapAppendFixedSize + value.size());
    const VarHeapAppendPayload lying{/*slot=*/0, /*reserved=*/0, /*value_len=*/999};
    ASSERT_TRUE(EncodeVarHeapAppend(buf, lying, value).ok());

    auto decoded = DecodeVarHeapAppend(buf);
    ASSERT_TRUE(decoded.ok());
    EXPECT_EQ(decoded.value().fields.value_len, 3u);
}

TEST(WalPayloadTest, VarHeapAppendLengthPastThePayloadIsCorruption) {
    std::vector<std::byte> buf(kVarHeapAppendFixedSize + 4);
    const std::string text("abcd");
    ASSERT_TRUE(
        EncodeVarHeapAppend(buf, VarHeapAppendPayload{}, std::as_bytes(std::span<const char>(text)))
            .ok());
    // Claim more bytes than the record carries - intact bytes that are
    // wrong, which is a hard recovery error and never something to skip.
    buf[kVarHeapAppendValueLenOffset] = std::byte{0xFF};

    auto decoded = DecodeVarHeapAppend(buf);
    ASSERT_FALSE(decoded.ok());
    EXPECT_EQ(decoded.status().code(), StatusCode::kCorruption);
}

// AY-Q6 (C): every snapshot this build writes says how many chunks its run
// has, at least one, so a count of zero is the word a pre-AY writer left - on
// a volume the superblock version already refuses - or bytes that are wrong.
// Neither is read as a snapshot. Built by hand so the cell does not depend on
// what the encoder writes into the word.
TEST(WalPayloadTest, AssertSnapshotWithAZeroChunkCountIsCorruption) {
    std::array<std::byte, kAssertSnapshotFixedSize> buf{};
    const std::uint64_t assertion_id = 77;
    std::memcpy(buf.data() + kAssertSnapshotAssertionIdOffset, &assertion_id,
                sizeof(assertion_id));  // group count 0, the last word 0

    auto decoded = DecodeAssertSnapshot(buf);
    ASSERT_FALSE(decoded.ok()) << "a snapshot with no chunk count decoded";
    EXPECT_EQ(decoded.status().code(), StatusCode::kCorruption);
}

TEST(WalPayloadTest, AssertSnapshotCarriesItsPlaceInTheRun) {
    std::array<std::byte, kAssertSnapshotFixedSize> buf{};
    AssertSnapshotPayload fields{};
    fields.assertion_id = 77;
    fields.chunk_index = 2;
    fields.chunk_count = 3;
    auto used = EncodeAssertSnapshot(buf, fields, {});
    ASSERT_TRUE(used.ok()) << used.status().message();

    auto decoded = DecodeAssertSnapshot(std::span(buf).first(used.value()));
    ASSERT_TRUE(decoded.ok()) << decoded.status().message();
    EXPECT_EQ(decoded.value().fields.assertion_id, 77u);
    EXPECT_EQ(decoded.value().fields.chunk_index, 2u);
    EXPECT_EQ(decoded.value().fields.chunk_count, 3u);

    // An index past the count is no place in any run, on either side.
    fields.chunk_index = 3;
    EXPECT_EQ(EncodeAssertSnapshot(buf, fields, {}).status().code(),
              StatusCode::kInvalidArgument);
    const std::uint16_t past = 3;
    std::memcpy(buf.data() + kAssertSnapshotChunkIndexOffset, &past, sizeof(past));
    EXPECT_EQ(DecodeAssertSnapshot(buf).status().code(), StatusCode::kCorruption);
}

}  // namespace
}  // namespace kds::wal
