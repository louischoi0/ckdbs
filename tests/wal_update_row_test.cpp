#include <algorithm>
#include <array>
#include <cstddef>
#include <cstring>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "kds/server/superblock.hpp"
#include "kds/storage/heap/heap_page.hpp"
#include "kds/storage/in_memory_page_store.hpp"
#include "kds/storage/keystone.hpp"
#include "kds/storage/page_header.hpp"
#include "kds/txn/undo_page.hpp"
#include "kds/wal/analysis.hpp"
#include "kds/wal/memory_log_device.hpp"
#include "kds/wal/payload.hpp"
#include "kds/wal/redo.hpp"
#include "kds/wal/stream.hpp"

// **An update's undo append and row record as one record** (WAL-AE-001-S2,
// `instructions/v3.6.0/wal-ae-001-s1-proof.md`). UPDATE_ROW (42) and its
// packed kind (43) are redone, page for page, as today's UNDO_WRITE and
// HEAP_OVERWRITE adjacent at its place (`E0'`, proof §2) - every byte but the
// page LSN - and analysis reads the same undo head from it. Its payload
// checks (R5) and Q3's slot check refuse the record before either page is
// laid; a page the gates do not admit is neither read nor laid, so each
// one-page-after writeback order of proof §6 redoes the other page alone.

namespace kds::wal {
namespace {

constexpr std::uint64_t kSegmentSize = kMinSegmentSize;
constexpr PageId kData = server::kFirstUserPageId;
constexpr PageId kUndo = server::kFirstUserPageId + 1;
// A page that is neither: what an undo part naming the wrong page meets.
constexpr PageId kOther = server::kFirstUserPageId + 2;
constexpr std::uint64_t kPriorTxn = 5;
constexpr std::uint64_t kTxn = 9;
constexpr std::uint64_t kKey = 42;
constexpr std::uint16_t kSlot = 1;
const std::uint16_t kOffset = static_cast<std::uint16_t>(txn::kUndoRecordsOffset);

// A row of a 72-byte schema, mostly zeros, as a fixed-length row is.
std::vector<std::byte> Row(std::uint64_t key, unsigned char mark) {
    std::vector<std::byte> out(72, std::byte{0});
    auto word = Keystone::Encode(key, 0, 0);
    EXPECT_TRUE(word.ok());
    const std::uint64_t w = word.ok() ? word.value() : 0;
    std::memcpy(out.data(), &w, sizeof(w));
    out[8] = static_cast<std::byte>(mark);
    out[40] = static_cast<std::byte>(mark + 1);
    out[71] = static_cast<std::byte>(mark);
    return out;
}

// What the update writes: the undo record's fields as `ReserveUndo` answers
// them, the before-image and the new tuple.
struct Update {
    std::uint64_t tuple_key = kKey;
    std::uint64_t prior_trx_id = kPriorTxn;
    std::uint8_t undo_type = static_cast<std::uint8_t>(txn::UndoRecordType::kOverwrite);
    PageId undo_page = kUndo;
    std::uint16_t offset = kOffset;
    std::vector<std::byte> before = Row(kKey, 0xA1);
    std::vector<std::byte> after = Row(kKey, 0xB2);
};

txn::UndoRecordFields UndoFields(const Update& u) {
    txn::UndoRecordFields f{};
    f.prior_trx_id = u.prior_trx_id;
    f.prior_undo_ptr = 0;
    f.target_page_id = kData;
    f.target_slot = kSlot;
    f.type = u.undo_type;
    f.txn_prev_undo_ptr = 0;
    f.tuple_key = u.tuple_key;
    return f;
}

// Today's two payloads, built as `UndoLog::LogUndoWrite` and the update
// walk built them before WAL-AE-001.
std::vector<std::byte> TodaysUndoWrite(const Update& u) {
    const txn::UndoRecordFields f = UndoFields(u);
    std::vector<std::byte> tail(txn::UndoRecordTailSize(u.before.size()));
    EXPECT_TRUE(txn::EncodeUndoRecordTail(tail, f, u.before).ok());
    std::vector<std::byte> buf(kUndoWriteFixedSize + tail.size());
    const UndoWritePayload p{f.prior_trx_id, f.prior_undo_ptr, u.offset,
                             static_cast<std::uint16_t>(tail.size())};
    EXPECT_TRUE(EncodeUndoWrite(buf, p, tail).ok());
    return buf;
}
std::vector<std::byte> TodaysHeapOverwrite(const Update& u) {
    std::vector<std::byte> buf(kHeapWriteFixedSize + u.after.size());
    const HeapWritePayload p{kTxn, txn::EncodeUndoPtr(u.undo_page, u.offset), kSlot,
                             static_cast<std::uint16_t>(u.after.size())};
    EXPECT_TRUE(EncodeHeapWrite(buf, p, u.after).ok());
    return buf;
}
// The one record, as the update walk encodes it.
std::vector<std::byte> UpdateRowOf(const Update& u) {
    const txn::UndoRecordFields f = UndoFields(u);
    const UpdateRowFields fields{u.undo_page, u.offset, kSlot, 0, f.type, f.flags, f.reserved,
                                 f.prior_trx_id, f.prior_undo_ptr, f.txn_prev_undo_ptr,
                                 f.tuple_key};
    std::vector<std::byte> buf(UpdateRowSize(u.after.size()));
    auto n = EncodeUpdateRow(buf, fields, u.before, u.after);
    EXPECT_TRUE(n.ok()) << n.status().message();
    return buf;
}

DecodedRecord RecordOf(RecordType kind, PageId page, std::uint64_t txn_id,
                       std::span<const std::byte> payload, Lsn lsn = 100) {
    DecodedRecord r{};
    r.header.type = static_cast<std::uint8_t>(kind);
    r.header.page_id = page;
    r.header.txn_id = txn_id;
    r.header.lsn = lsn;
    r.payload = payload;
    return r;
}

enum class Form { kPrefix, kToday, kOne, kOnePacked, kOneDelta };

// The log: both pages created, the prior row inserted at `kSlot` behind a
// filler at slot 0, then the update as `form` logs it.
void WriteLog(LogDevice& device, Form form, const Update& u = Update{}) {
    auto s = WalStream::Open(&device, 0);
    ASSERT_TRUE(s.ok()) << s.status().message();
    WalStream& w = *s.value();
    for (const auto& [page, type] : {std::pair{kData, PageType::kHeapData},
                                     std::pair{kUndo, PageType::kUndo},
                                     std::pair{kOther, PageType::kHeapData}}) {
        std::vector<std::byte> init(kPageInitPayloadSize, std::byte{0});
        const PageInitPayload f{/*min_key=*/1, static_cast<std::uint8_t>(type), {0, 0, 0}, 0, 0};
        ASSERT_TRUE(EncodePageInit(init, f).ok());
        ASSERT_TRUE(w.Append({RecordType::kPageInit, 1, page}, init).ok());
    }
    for (const std::uint16_t slot : {std::uint16_t{0}, kSlot}) {
        const auto row = slot == kSlot ? Row(kKey, 0xA1) : Row(7, 0x11);
        std::vector<std::byte> buf(kHeapWriteFixedSize + row.size());
        ASSERT_TRUE(EncodeHeapWrite(buf, HeapWritePayload{kPriorTxn, 0, slot, 0}, row).ok());
        ASSERT_TRUE(w.Append({RecordType::kHeapInsert, kPriorTxn, kData}, buf).ok());
    }
    ASSERT_TRUE(w.Append({RecordType::kTxnCommit, kPriorTxn, kInvalidPageId}, {}).ok());
    switch (form) {
        case Form::kPrefix: break;
        case Form::kToday:
            ASSERT_TRUE(w.Append({RecordType::kUndoWrite, kTxn, u.undo_page}, TodaysUndoWrite(u))
                            .ok());
            ASSERT_TRUE(
                w.Append({RecordType::kHeapOverwrite, kTxn, kData}, TodaysHeapOverwrite(u)).ok());
            break;
        case Form::kOne:
            ASSERT_TRUE(w.Append({RecordType::kUpdateRow, kTxn, kData}, UpdateRowOf(u)).ok());
            break;
        case Form::kOnePacked: {
            const auto raw = UpdateRowOf(u);
            std::vector<std::byte> packed(AlignToRecord(raw.size()));
            const std::size_t n = EncodePackedRowPayload(raw, packed);
            ASSERT_NE(n, 0u) << "an UPDATE_ROW of a sparse row did not pack";
            ASSERT_TRUE(w.Append({RecordType::kPackedUpdateRow, kTxn, kData},
                                 std::span<const std::byte>(packed).first(n))
                            .ok());
            break;
        }
        case Form::kOneDelta: {
            const auto raw = UpdateRowOf(u);
            std::vector<std::byte> scratch(raw.size());
            std::vector<std::byte> delta(AlignToRecord(raw.size()));
            const std::size_t n = EncodeDeltaUpdateRowPayload(raw, scratch, delta);
            ASSERT_NE(n, 0u) << "an UPDATE_ROW's delta did not pack";
            ASSERT_TRUE(w.Append({RecordType::kDeltaUpdateRow, kTxn, kData},
                                 std::span<const std::byte>(delta).first(n))
                            .ok());
            break;
        }
    }
    ASSERT_TRUE(w.Sync().ok());
}

std::vector<std::byte> PageOf(storage::PageStore& store, PageId id, bool keep_lsn = false) {
    auto p = store.Get(id);
    EXPECT_TRUE(p.ok()) << p.status().message();
    if (!p.ok()) return {};
    std::vector<std::byte> bytes(p.value().bytes().begin(), p.value().bytes().end());
    if (!keep_lsn) std::memset(bytes.data() + storage::kPageLsnOffset, 0, sizeof(std::uint64_t));
    return bytes;
}

struct Recovered {
    AnalysisResult analysis;
    std::vector<std::byte> data;
    std::vector<std::byte> undo;
};

Recovered RedoLog(Form form, const Update& u = Update{}) {
    auto log = std::move(MemoryLogDevice::Create(kSegmentSize).value());
    WriteLog(*log, form, u);
    storage::InMemoryPageStore store{server::kFirstUserPageId};
    auto analysis = Analyze(*log, 0, AnalysisStart{});
    EXPECT_TRUE(analysis.ok()) << analysis.status().message();
    if (!analysis.ok()) return {};
    auto redone = Redo(*log, 0, store, analysis.value());
    EXPECT_TRUE(redone.ok()) << redone.status().message();
    return {analysis.value(), PageOf(store, kData), PageOf(store, kUndo)};
}

// ---- The codec -----------------------------------------------------------

TEST(UpdateRowCodec, SplitRebuildsTodaysTwoPayloadsByteForByte) {
    const Update u;
    const auto one = UpdateRowOf(u);
    EXPECT_EQ(one.size(), kUpdateRowFixedSize + 2 * u.after.size());
    std::vector<std::byte> undo_buf;
    std::vector<std::byte> row_buf;
    auto pair = SplitUpdateRow(RecordOf(RecordType::kUpdateRow, kData, kTxn, one), undo_buf,
                               row_buf);
    ASSERT_TRUE(pair.ok()) << pair.status().message();
    EXPECT_EQ(pair.value().undo.type(), RecordType::kUndoWrite);
    EXPECT_EQ(pair.value().undo.header.page_id, kUndo);
    EXPECT_EQ(pair.value().undo.header.lsn, 100u);
    EXPECT_EQ(pair.value().row.type(), RecordType::kHeapOverwrite);
    EXPECT_EQ(pair.value().row.header.page_id, kData);
    const auto undo = TodaysUndoWrite(u);
    const auto row = TodaysHeapOverwrite(u);
    EXPECT_TRUE(std::vector<std::byte>(pair.value().undo.payload.begin(),
                                       pair.value().undo.payload.end()) == undo);
    EXPECT_TRUE(std::vector<std::byte>(pair.value().row.payload.begin(),
                                       pair.value().row.payload.end()) == row);
    EXPECT_EQ(pair.value().tuple_key, kKey);
    EXPECT_EQ(pair.value().prior_trx_id, kPriorTxn);
    // One envelope and the shared fields fewer than the two it stands for.
    EXPECT_LT(EncodedRecordSize(one.size()),
              EncodedRecordSize(undo.size()) + EncodedRecordSize(row.size()));

    // Packed and rebuilt, it is the same payload.
    std::vector<std::byte> packed(AlignToRecord(one.size()));
    const std::size_t n = EncodePackedRowPayload(one, packed);
    ASSERT_NE(n, 0u);
    std::vector<std::byte> raw;
    auto as_row = AsRowRecord(RecordOf(RecordType::kPackedUpdateRow, kData, kTxn,
                                       std::span<const std::byte>(packed).first(n)),
                              raw);
    ASSERT_TRUE(as_row.ok()) << as_row.status().message();
    EXPECT_EQ(as_row.value().type(), RecordType::kUpdateRow);
    EXPECT_TRUE(raw == one);
}

// DELTA_UPDATE_ROW (kind 45): the new tuple XORed with the before-image the
// record carries, then packed. Rebuilt, it is the UPDATE_ROW payload byte for
// byte, whatever the two images hold; and it is shorter than the packed
// record by the bytes the update left alone.
TEST(UpdateRowCodec, TheDeltaFormRebuildsThePayloadByteForByteAndLeavesOutUnchangedBytes) {
    std::uint32_t seed = 0x9E3779B9u;
    const auto next = [&seed] {
        seed = seed * 1664525u + 1013904223u;
        return seed >> 8;
    };
    for (const std::size_t len : {std::size_t{8}, std::size_t{20}, std::size_t{64}, std::size_t{333},
                                  std::size_t{1024}, std::size_t{3000}}) {
        for (int shape = 0; shape < 6; ++shape) {
            Update u;
            u.before.assign(len, std::byte{0});
            for (auto& b : u.before) b = static_cast<std::byte>(shape == 0 ? 0 : 1 + next() % 255);
            u.after = u.before;
            switch (shape) {
                case 1: break;                                           // nothing changed
                case 2: u.after[len / 2] ^= std::byte{0x5A}; break;      // one byte
                case 3:                                                  // a few cells
                    for (int k = 0; k < 6; ++k) u.after[next() % len] = static_cast<std::byte>(next());
                    break;
                case 4: u.after.assign(len, std::byte{0}); break;        // all zeroed
                case 5:                                                  // all different
                    for (auto& b : u.after) b = static_cast<std::byte>(next());
                    break;
                default: u.after[0] = std::byte{7}; break;               // from zeroes
            }
            const auto one = UpdateRowOf(u);
            std::vector<std::byte> scratch(one.size());
            std::vector<std::byte> delta(AlignToRecord(one.size()));
            const std::size_t n = EncodeDeltaUpdateRowPayload(one, scratch, delta);
            if (n == 0) continue;  // not shorter than verbatim: the writer logs another form
            std::vector<std::byte> raw;
            auto as_row = AsRowRecord(RecordOf(RecordType::kDeltaUpdateRow, kData, kTxn,
                                               std::span<const std::byte>(delta).first(n)),
                                      raw);
            ASSERT_TRUE(as_row.ok()) << as_row.status().message() << " len " << len << " shape "
                                     << shape;
            EXPECT_EQ(as_row.value().type(), RecordType::kUpdateRow);
            EXPECT_TRUE(raw == one) << "len " << len << " shape " << shape;
            auto decoded = DecodeUpdateRow(as_row.value().payload, /*rebuilt=*/true);
            ASSERT_TRUE(decoded.ok()) << decoded.status().message();
            EXPECT_TRUE(std::equal(decoded.value().tuple.begin(), decoded.value().tuple.end(),
                                   u.after.begin(), u.after.end()));
            if (shape == 1 || shape == 2 || shape == 3) {
                std::vector<std::byte> packed(AlignToRecord(one.size()));
                const std::size_t p = EncodePackedRowPayload(one, packed);
                if (p != 0 && len >= 64) {
                    EXPECT_LT(n, p) << "len " << len << " shape " << shape;
                }
            }
        }
    }
    // A sparse row - the fixture's, which packs - with one cell changed:
    // both forms pack, and the delta's record is the shorter.
    {
        Update sparse;
        sparse.after = sparse.before;
        sparse.after[sparse.after.size() / 2] ^= std::byte{0x11};
        const auto one = UpdateRowOf(sparse);
        std::vector<std::byte> scratch(one.size());
        std::vector<std::byte> delta(AlignToRecord(one.size()));
        std::vector<std::byte> packed(AlignToRecord(one.size()));
        const std::size_t n = EncodeDeltaUpdateRowPayload(one, scratch, delta);
        const std::size_t p = EncodePackedRowPayload(one, packed);
        ASSERT_NE(p, 0u);
        ASSERT_NE(n, 0u);
        EXPECT_LT(n, p);
    }
    // XOR with the before-image is its own inverse.
    Update u;
    auto one = UpdateRowOf(u);
    const auto kept = one;
    ASSERT_TRUE(XorUpdateRowTuple(one).ok());
    ASSERT_TRUE(XorUpdateRowTuple(one).ok());
    EXPECT_TRUE(one == kept);
}

// A delta record whose unpacked payload is not an exact UPDATE_ROW payload is
// refused by name, never rebuilt: a truncated one, and one whose tuple_len
// disagrees with its size.
TEST(UpdateRowCodec, ADeltaThatIsNotAnExactUpdateRowPayloadIsRefused) {
    const auto one = UpdateRowOf(Update{});
    const auto as_delta = [](std::vector<std::byte> unpacked) {
        std::vector<std::byte> packed(AlignToRecord(unpacked.size()) + 64);
        const std::size_t n = EncodePackedRowPayload(unpacked, packed);
        std::vector<std::byte> raw;
        if (n == 0) return std::string("did not pack");
        auto row = AsRowRecord(RecordOf(RecordType::kDeltaUpdateRow, kData, kTxn,
                                        std::span<const std::byte>(packed).first(n)),
                               raw);
        return row.ok() ? std::string("accepted") : std::string(row.status().message());
    };
    std::vector<std::byte> cut(one.begin(), one.end() - 8);
    EXPECT_NE(as_delta(cut), "accepted");
    EXPECT_NE(as_delta(cut), "did not pack");
    std::vector<std::byte> head(one.begin(), one.begin() + 40);
    EXPECT_NE(as_delta(head), "accepted");
    EXPECT_NE(as_delta(head), "did not pack");
    std::vector<std::byte> small(4, std::byte{1});
    EXPECT_EQ(XorUpdateRowTuple(small).code(), StatusCode::kCorruption);
    EXPECT_TRUE(small == std::vector<std::byte>(4, std::byte{1}));
}

TEST(UpdateRowCodec, APayloadThatIsNotExactlyOneEncodingIsRefused) {
    const auto one = UpdateRowOf(Update{});
    // Padded with zeros to the record alignment, as a verbatim record
    // arrives: one encoding.
    std::vector<std::byte> padded = one;
    padded.resize(AlignToRecord(one.size()));
    EXPECT_TRUE(DecodeUpdateRow(padded).ok());

    std::vector<std::byte> longer = one;
    longer.resize(AlignToRecord(one.size()) + kRecordAlignment);
    EXPECT_EQ(DecodeUpdateRow(longer).status().code(), StatusCode::kCorruption);
    EXPECT_EQ(DecodeUpdateRow(std::span<const std::byte>(one).first(one.size() - 1))
                  .status()
                  .code(),
              StatusCode::kCorruption);
    std::vector<std::byte> zero_field = one;
    zero_field[kUpdateRowZeroOffset] = std::byte{1};
    EXPECT_EQ(DecodeUpdateRow(zero_field).status().code(), StatusCode::kCorruption);
    // A row of an odd length leaves padding: zeros pass, a nonzero byte
    // does not, and a rebuilt (packed) payload takes none at all.
    Update odd;
    odd.before.resize(69);
    odd.after.resize(69);
    std::vector<std::byte> pad = UpdateRowOf(odd);
    ASSERT_NE(pad.size() % kRecordAlignment, 0u);
    pad.resize(AlignToRecord(pad.size()), std::byte{0});
    EXPECT_TRUE(DecodeUpdateRow(pad).ok());
    EXPECT_EQ(DecodeUpdateRow(pad, /*rebuilt=*/true).status().code(), StatusCode::kCorruption);
    pad.back() = std::byte{1};
    EXPECT_EQ(DecodeUpdateRow(pad).status().code(), StatusCode::kCorruption);
    Update no_undo;
    no_undo.undo_page = 0;
    EXPECT_EQ(DecodeUpdateRow(UpdateRowOf(no_undo)).status().code(), StatusCode::kCorruption);

    // Two images of different lengths are never encoded.
    Update uneven;
    uneven.before.pop_back();
    std::vector<std::byte> buf(UpdateRowSize(uneven.after.size()));
    EXPECT_EQ(EncodeUpdateRow(buf, UpdateRowFields{kUndo}, uneven.before, uneven.after)
                  .status()
                  .code(),
              StatusCode::kInvalidArgument);
}

TEST(UpdateRowCodec, SplitRefusesEveryPayloadR5Names) {
    std::vector<std::byte> a;
    std::vector<std::byte> b;
    const auto refused = [&](const DecodedRecord& r) {
        auto pair = SplitUpdateRow(r, a, b);
        if (pair.ok()) return std::string("accepted");
        EXPECT_EQ(pair.status().code(), StatusCode::kCorruption) << pair.status().message();
        EXPECT_NE(pair.status().message().find("UPDATE_ROW at lsn 100"), std::string::npos)
            << pair.status().message();
        return pair.status().message();
    };
    Update insert_type;
    insert_type.undo_type = static_cast<std::uint8_t>(txn::UndoRecordType::kInsert);
    insert_type.before.clear();
    insert_type.after.clear();
    const auto p1 = UpdateRowOf(insert_type);
    EXPECT_NE(refused(RecordOf(RecordType::kUpdateRow, kData, kTxn, p1)), "accepted");

    const auto good = UpdateRowOf(Update{});
    EXPECT_NE(refused(RecordOf(RecordType::kUpdateRow, kData, kNoTxnId, good)), "accepted");
    EXPECT_NE(refused(RecordOf(RecordType::kUpdateRow, kUndo, kTxn, good)), "accepted");

    Update in_header;
    in_header.offset = 8;
    const auto p2 = UpdateRowOf(in_header);
    EXPECT_NE(refused(RecordOf(RecordType::kUpdateRow, kData, kTxn, p2)), "accepted");
    Update past_page;
    past_page.offset = static_cast<std::uint16_t>(kPageSize - 16);
    const auto p3 = UpdateRowOf(past_page);
    EXPECT_NE(refused(RecordOf(RecordType::kUpdateRow, kData, kTxn, p3)), "accepted");
}

// ---- Redo and analysis, against E0' --------------------------------------

TEST(UpdateRowRedo, ItLaysBothPagesAsTodaysTwoRecordsAndGivesAnalysisTheSameHead) {
    const Recovered today = RedoLog(Form::kToday);
    ASSERT_FALSE(today.data.empty());
    for (const Form form : {Form::kOne, Form::kOnePacked, Form::kOneDelta}) {
        const Recovered one = RedoLog(form);
        const char* name = form == Form::kOne         ? "UPDATE_ROW"
                           : form == Form::kOnePacked ? "PACKED_UPDATE_ROW"
                                                      : "DELTA_UPDATE_ROW";
        EXPECT_TRUE(one.data == today.data) << name << ": the data page differs";
        EXPECT_TRUE(one.undo == today.undo) << name << ": the undo page differs";
        ASSERT_EQ(one.analysis.transactions.count(kTxn), 1u) << name;
        EXPECT_EQ(one.analysis.transactions.at(kTxn).last_undo_ptr,
                  today.analysis.transactions.at(kTxn).last_undo_ptr)
            << name;
        EXPECT_EQ(one.analysis.transactions.at(kTxn).last_undo_ptr,
                  txn::EncodeUndoPtr(kUndo, kOffset))
            << name << ": the head is not the payload's";
        EXPECT_EQ(one.analysis.dirty_pages.count(kData), 1u) << name;
        EXPECT_EQ(one.analysis.dirty_pages.count(kUndo), 1u) << name;
        EXPECT_EQ(one.analysis.max_page_id, kOther) << name;
        EXPECT_LT(one.analysis.end_lsn, today.analysis.end_lsn) << name << " is not shorter";
    }
    // The record was laid: the slot holds the new version, stamped.
    std::vector<std::byte> data = today.data;
    heap::PageView view(std::span<std::byte, kPageSize>(data.data(), kPageSize));
    auto t = view.ReadTuple(kSlot);
    ASSERT_TRUE(t.ok());
    EXPECT_EQ(t.value().trx_id, kTxn);
    EXPECT_EQ(t.value().undo_ptr, txn::EncodeUndoPtr(kUndo, kOffset));
}

// Q3 (a), and R5's page check: a slot holding another key, or a version
// another transaction wrote, refuses the record by name, and neither page
// takes any part of it.
TEST(UpdateRowRedo, ASlotWhoseKeyOrWriterDiffersRefusesTheRecordAndLaysNeitherPage) {
    const Recovered prefix = RedoLog(Form::kPrefix);
    Update other_key;
    other_key.tuple_key = kKey + 1;
    Update other_writer;
    other_writer.prior_trx_id = kPriorTxn + 1;
    Update not_undo;
    not_undo.undo_page = kOther;  // a heap data page: refused as not an undo page
    for (const Update& u : {other_key, other_writer}) {
        auto log = std::move(MemoryLogDevice::Create(kSegmentSize).value());
        WriteLog(*log, Form::kOne, u);
        storage::InMemoryPageStore store{server::kFirstUserPageId};
        auto analysis = Analyze(*log, 0, AnalysisStart{});
        ASSERT_TRUE(analysis.ok()) << analysis.status().message();
        auto redone = Redo(*log, 0, store, analysis.value());
        ASSERT_FALSE(redone.ok());
        EXPECT_EQ(redone.status().code(), StatusCode::kCorruption);
        EXPECT_NE(redone.status().message().find("UPDATE_ROW"), std::string::npos)
            << redone.status().message();
        EXPECT_TRUE(PageOf(store, kData) == prefix.data) << redone.status().message();
        EXPECT_TRUE(PageOf(store, kUndo) == prefix.undo) << redone.status().message();
    }
    {
        auto log = std::move(MemoryLogDevice::Create(kSegmentSize).value());
        WriteLog(*log, Form::kOne, not_undo);
        storage::InMemoryPageStore store{server::kFirstUserPageId};
        auto analysis = Analyze(*log, 0, AnalysisStart{});
        ASSERT_TRUE(analysis.ok());
        auto redone = Redo(*log, 0, store, analysis.value());
        ASSERT_FALSE(redone.ok());
        EXPECT_NE(redone.status().message().find("not an undo page"), std::string::npos)
            << redone.status().message();
        EXPECT_TRUE(PageOf(store, kData) == prefix.data) << redone.status().message();
    }
}

// Proof §6's two writeback orders: one page on the device past the record,
// the other below it. Redo lays the other page alone - and does not read
// the page it skips, whose slot now holds the new version (Q3 would refuse
// it).
TEST(UpdateRowRedo, OnePageWrittenBackPastTheRecordRedoesTheOtherAlone) {
    const Recovered prefix = RedoLog(Form::kPrefix);
    const Recovered whole = RedoLog(Form::kOne);
    for (const PageId behind : {kData, kUndo}) {
        auto log = std::move(MemoryLogDevice::Create(kSegmentSize).value());
        WriteLog(*log, Form::kOne);
        storage::InMemoryPageStore store{server::kFirstUserPageId};
        auto analysis = Analyze(*log, 0, AnalysisStart{});
        ASSERT_TRUE(analysis.ok());
        ASSERT_TRUE(Redo(*log, 0, store, analysis.value()).ok());
        // Put `behind` back as it stood below the record; the other page
        // stays past it.
        {
            auto p = store.Get(behind);
            ASSERT_TRUE(p.ok());
            const std::vector<std::byte>& below = behind == kData ? prefix.data : prefix.undo;
            const std::uint64_t lsn_below = 1;  // below every record but the first
            std::memcpy(p.value().bytes().data(), below.data(), kPageSize);
            storage::SetPageLsn(p.value().bytes(), lsn_below);
        }
        auto again = Redo(*log, 0, store, analysis.value());
        ASSERT_TRUE(again.ok()) << again.status().message();
        EXPECT_TRUE(PageOf(store, kData) == whole.data) << "behind " << behind;
        EXPECT_TRUE(PageOf(store, kUndo) == whole.undo) << "behind " << behind;
    }
}

}  // namespace
}  // namespace kds::wal
