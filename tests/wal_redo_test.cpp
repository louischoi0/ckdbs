#include "kds/wal/redo.hpp"

#include <array>
#include <cstddef>
#include <cstring>
#include <memory>
#include <utility>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "kds/server/superblock.hpp"
#include "kds/storage/anchor_page.hpp"
#include "kds/storage/device_page_store.hpp"
#include "kds/storage/memory_page_device.hpp"
#include "kds/storage/heap/heap_page.hpp"
#include "kds/storage/in_memory_page_store.hpp"
#include "kds/storage/keystone.hpp"
#include "kds/storage/page_header.hpp"
#include "kds/storage/varheap.hpp"
#include "kds/txn/undo_page.hpp"
#include "kds/wal/analysis.hpp"
#include "kds/wal/memory_log_device.hpp"
#include "kds/wal/payload.hpp"
#include "kds/wal/stream.hpp"

// RC03 - the redo phase (docs/workplan-wal-recovery.md).
//
// Two properties carry this task and both are about *re-running*, because
// recovery must survive being interrupted by the crash that follows it:
//
//   - a record at or below its page's page_lsn is skipped (RV5);
//   - replaying the whole range twice leaves the pages byte-identical.
//
// The primitives underneath get their own tests, because "place at the
// slot the record names" is the property every durable reference to a
// tuple depends on - an undo record names (page, slot), so a tuple that
// came back elsewhere would leave the chain pointing at the wrong row.

namespace kds::wal {
namespace {

constexpr std::uint64_t kSegmentSize = kMinSegmentSize;  // the stream's floor (`stream.hpp`)
constexpr PageId kPage = server::kFirstUserPageId;

std::vector<std::byte> Bytes(std::size_t n, unsigned char fill) {
    return std::vector<std::byte>(n, static_cast<std::byte>(fill));
}

class RedoTest : public ::testing::Test {
protected:
    std::unique_ptr<MemoryLogDevice> device_ =
        std::move(MemoryLogDevice::Create(kSegmentSize).value());
    storage::InMemoryPageStore store_{server::kFirstUserPageId};

    // Appends one HEAP_INSERT at `slot` and returns its LSN (0 on failure).
    Lsn AppendHeapInsert(WalStream& w, std::uint16_t slot, unsigned char fill) {
        const auto payload = Bytes(24, fill);
        std::vector<std::byte> buf(kHeapWriteFixedSize + payload.size(), std::byte{0});
        const HeapWritePayload hw{/*trx_id=*/7, /*undo_ptr=*/0, slot,
                                  static_cast<std::uint16_t>(payload.size())};
        auto n_enc = EncodeHeapWrite(buf, hw, payload);
        EXPECT_TRUE(n_enc.ok()) << n_enc.status().message();
        if (!n_enc.ok()) return 0;
        auto lsn = w.Append({RecordType::kHeapInsert, 7, kPage},
                            std::span(buf).first(n_enc.value()));
        EXPECT_TRUE(lsn.ok()) << lsn.status().message();
        return lsn.ok() ? lsn.value() : 0;
    }

    // Appends PAGE_INIT for a heap page plus `n` tuple inserts, and returns
    // the analysis of the resulting stream.
    void WriteHeapStream(int n, unsigned char fill = 0xA1) {
        auto s = WalStream::Open(device_.get(), 0);
        ASSERT_TRUE(s.ok()) << s.status().message();

        std::vector<std::byte> init(kPageInitPayloadSize, std::byte{0});
        const PageInitPayload fields{/*min_key=*/1, static_cast<std::uint8_t>(PageType::kHeap),
                                     {0, 0, 0}, /*reserved2=*/0, /*owner_oid=*/0};
        ASSERT_TRUE(EncodePageInit(init, fields).ok());
        ASSERT_TRUE(s.value()->Append({RecordType::kPageInit, 1, kPage}, init).ok());

        for (int i = 0; i < n; ++i) {
            ASSERT_NE(AppendHeapInsert(*s.value(), static_cast<std::uint16_t>(i),
                                       static_cast<unsigned char>(fill + i)),
                      0u);
        }
        ASSERT_TRUE(s.value()->Sync().ok());
    }

    // PAGE_INIT + one insert, logged as `core` would log them - the record
    // naming its core in the envelope's flags byte, which is what a peer
    // appending to the instance's one stream produces.
    void WriteHeapStreamLoggedBy(std::uint32_t core) {
        auto s = WalStream::Open(device_.get(), 0);
        ASSERT_TRUE(s.ok()) << s.status().message();

        std::vector<std::byte> init(kPageInitPayloadSize, std::byte{0});
        const PageInitPayload fields{/*min_key=*/1, static_cast<std::uint8_t>(PageType::kHeap),
                                     {0, 0, 0}, /*reserved2=*/0, /*owner_oid=*/0};
        ASSERT_TRUE(EncodePageInit(init, fields).ok());
        ASSERT_TRUE(s.value()
                        ->Append({RecordType::kPageInit, 1, kPage,
                                  static_cast<std::uint8_t>(core)},
                                 init)
                        .ok());
        ASSERT_NE(AppendHeapInsert(*s.value(), /*slot=*/0, 0xA1), 0u);
        ASSERT_TRUE(s.value()->Sync().ok());
    }

    AnalysisResult Analyzed() {
        auto a = Analyze((*device_), 0, AnalysisStart{});
        EXPECT_TRUE(a.ok()) << a.status().message();
        return a.ok() ? a.value() : AnalysisResult{};
    }

    std::vector<std::byte> PageBytes(PageId id) {
        auto p = store_.Get(id);
        EXPECT_TRUE(p.ok()) << p.status().message();
        if (!p.ok()) return {};
        return std::vector<std::byte>(p.value().bytes().begin(), p.value().bytes().end());
    }
};

// ---- The phase -----------------------------------------------------------

TEST_F(RedoTest, PageInitReplaysTheOwnerStamp) {
    // page.md section 2a: the owner rides the PAGE_INIT record, so a page
    // recreated by redo is exactly as attributed as the live path left it.
    auto s = WalStream::Open(device_.get(), 0);
    ASSERT_TRUE(s.ok()) << s.status().message();
    std::vector<std::byte> init(kPageInitPayloadSize, std::byte{0});
    const PageInitPayload fields{/*min_key=*/1, static_cast<std::uint8_t>(PageType::kHeap),
                                 {0, 0, 0}, /*reserved2=*/0, /*owner_oid=*/4001};
    ASSERT_TRUE(EncodePageInit(init, fields).ok());
    ASSERT_TRUE(s.value()->Append({RecordType::kPageInit, 1, kPage}, init).ok());
    ASSERT_TRUE(s.value()->Sync().ok());

    auto r = Redo((*device_), 0, store_, Analyzed());
    ASSERT_TRUE(r.ok()) << r.status().message();

    const auto bytes = PageBytes(kPage);
    ASSERT_EQ(bytes.size(), kPageSize);
    EXPECT_EQ(storage::GetOwnerOid(
                  std::span<const std::byte, kPageSize>(bytes.data(), kPageSize)),
              4001u);
}

TEST_F(RedoTest, ReplaysAHeapStreamOntoAStoreThatNeverSawIt) {
    WriteHeapStream(3);
    auto r = Redo((*device_), 0, store_, Analyzed());
    ASSERT_TRUE(r.ok()) << r.status().message();
    EXPECT_EQ(r.value().applied, 4u);       // one PAGE_INIT + three inserts
    EXPECT_EQ(r.value().pages_created, 1u);

    auto page = store_.Get(kPage);
    ASSERT_TRUE(page.ok());
    heap::PageView view(page.value().bytes());
    EXPECT_EQ(view.slot_count(), 3u);
    auto tuple = view.ReadTuple(1);
    ASSERT_TRUE(tuple.ok()) << tuple.status().message();
    EXPECT_EQ(tuple.value().trx_id, 7u);
    EXPECT_EQ(std::vector<std::byte>(tuple.value().payload.begin(), tuple.value().payload.end()),
              Bytes(24, 0xA2));
}

TEST_F(RedoTest, ReplayingTwiceIsAByteForByteNoOp) {
    // The property the phase exists to keep: recovery can be interrupted by
    // another crash and re-run, so applying the same range twice must not
    // move a byte.
    WriteHeapStream(4);
    const AnalysisResult analysis = Analyzed();

    ASSERT_TRUE(Redo((*device_), 0, store_, analysis).ok());
    const std::vector<std::byte> after_first = PageBytes(kPage);

    auto second = Redo((*device_), 0, store_, analysis);
    ASSERT_TRUE(second.ok()) << second.status().message();
    EXPECT_EQ(PageBytes(kPage), after_first);

    // And the second pass did the work of skipping rather than of applying.
    EXPECT_EQ(second.value().applied, 0u);
    EXPECT_EQ(second.value().skipped_by_lsn, 5u);
}

TEST_F(RedoTest, ARetiresSlotRetireReplaysOnceAndTwiceIsANoOp) {
    // BH-R7 (`instructions/v3.0.0/workorder-bh-purge-key.md`), RT3: a retire
    // logs `SLOT_RETIRE` at `kNoTxnId`, no transaction's. Redo applies it
    // with the rollback's own applier - the slot answers NotFound - and a
    // second pass over the same range moves no byte.
    WriteHeapStream(4);
    {
        auto s = WalStream::Open(device_.get(), 0);
        ASSERT_TRUE(s.ok()) << s.status().message();
        std::array<std::byte, kSlotRetirePayloadSize> buf{};
        ASSERT_TRUE(EncodeSlotRetire(buf, SlotRetirePayload{/*slot=*/1}).ok());
        ASSERT_TRUE(s.value()->Append({RecordType::kSlotRetire, kNoTxnId, kPage}, buf).ok());
        ASSERT_TRUE(s.value()->Sync().ok());
    }
    const AnalysisResult analysis = Analyzed();

    ASSERT_TRUE(Redo((*device_), 0, store_, analysis).ok());
    {
        auto page = store_.Get(kPage);
        ASSERT_TRUE(page.ok()) << page.status().message();
        heap::PageView view(page.value().bytes());
        EXPECT_EQ(view.ReadTuple(1).status().code(), StatusCode::kNotFound)
            << "the purge's retire was not replayed";
        EXPECT_TRUE(view.ReadTuple(0).ok());
    }
    const std::vector<std::byte> after_first = PageBytes(kPage);
    auto second = Redo((*device_), 0, store_, analysis);
    ASSERT_TRUE(second.ok()) << second.status().message();
    EXPECT_EQ(PageBytes(kPage), after_first);
    EXPECT_EQ(second.value().applied, 0u);
}

// DN-R2: a heap data page's slot is retired, freed (SLOT_FREE) and taken
// again by a HEAP_INSERT naming it. Replayed onto a store that never saw
// the page, the reused slot holds the new row; a second pass moves no byte.
TEST_F(RedoTest, ADataPagesFreedSlotAndItsReuseReplayOnceAndTwiceIsANoOp) {
    {
        auto s = WalStream::Open(device_.get(), 0);
        ASSERT_TRUE(s.ok()) << s.status().message();
        std::vector<std::byte> init(kPageInitPayloadSize, std::byte{0});
        const PageInitPayload fields{/*min_key=*/1, static_cast<std::uint8_t>(PageType::kHeapData),
                                     {0, 0, 0}, /*reserved2=*/0, /*owner_oid=*/0};
        ASSERT_TRUE(EncodePageInit(init, fields).ok());
        ASSERT_TRUE(s.value()->Append({RecordType::kPageInit, 1, kPage}, init).ok());
        ASSERT_NE(AppendHeapInsert(*s.value(), /*slot=*/0, 0xA1), 0u);
        ASSERT_NE(AppendHeapInsert(*s.value(), /*slot=*/1, 0xA2), 0u);
        std::array<std::byte, kSlotRetirePayloadSize> buf{};
        ASSERT_TRUE(EncodeSlotRetire(buf, SlotRetirePayload{/*slot=*/0}).ok());
        ASSERT_TRUE(s.value()->Append({RecordType::kSlotRetire, kNoTxnId, kPage}, buf).ok());
        ASSERT_TRUE(s.value()->Append({RecordType::kSlotFree, kNoTxnId, kPage}, buf).ok());
        ASSERT_NE(AppendHeapInsert(*s.value(), /*slot=*/0, 0xB1), 0u);
        ASSERT_TRUE(s.value()->Sync().ok());
    }
    const AnalysisResult analysis = Analyzed();
    auto r = Redo((*device_), 0, store_, analysis);
    ASSERT_TRUE(r.ok()) << r.status().message();
    EXPECT_EQ(r.value().applied, 6u);
    {
        auto page = store_.Get(kPage);
        ASSERT_TRUE(page.ok()) << page.status().message();
        heap::PageView view(page.value().bytes());
        EXPECT_EQ(view.slot_count(), 2u) << "a reuse adds no slot";
        auto reused = view.ReadTuple(0);
        ASSERT_TRUE(reused.ok()) << reused.status().message();
        EXPECT_EQ(std::vector<std::byte>(reused.value().payload.begin(),
                                         reused.value().payload.end()),
                  Bytes(24, 0xB1));
    }
    const std::vector<std::byte> after_first = PageBytes(kPage);
    auto second = Redo((*device_), 0, store_, analysis);
    ASSERT_TRUE(second.ok()) << second.status().message();
    EXPECT_EQ(PageBytes(kPage), after_first);
    EXPECT_EQ(second.value().applied, 0u);
}

// VHEAP-AA-001-S5: a var-heap slot released and filled again. The value is laid
// by its own record; laid already under a page whose LSN is behind it, it is
// left, and a slot holding another value is refused.
TEST_F(RedoTest, AVarHeapSlotsRefillReplaysAndLaysNothingOverItself) {
    Lsn released = 0;
    {
        auto s = WalStream::Open(device_.get(), 0);
        ASSERT_TRUE(s.ok()) << s.status().message();
        std::vector<std::byte> init(kPageInitPayloadSize, std::byte{0});
        const PageInitPayload fields{/*min_key=*/0, static_cast<std::uint8_t>(PageType::kVarHeap),
                                     {0, 0, 0}, /*reserved2=*/0, /*owner_oid=*/9};
        ASSERT_TRUE(EncodePageInit(init, fields).ok());
        ASSERT_TRUE(s.value()->Append({RecordType::kPageInit, 1, kPage}, init).ok());
        const auto value = [&](RecordType type, std::uint16_t slot, unsigned char fill) {
            std::vector<std::byte> buf(kVarHeapAppendFixedSize + 100);
            EXPECT_TRUE(EncodeVarHeapAppend(buf, {slot, 0, 100}, Bytes(100, fill)).ok());
            EXPECT_TRUE(s.value()->Append({type, 7, kPage}, buf).ok());
        };
        value(RecordType::kVarHeapAppend, 0, 0xA1);
        value(RecordType::kVarHeapAppend, 1, 0xA2);
        std::array<std::byte, kVarHeapReleasePayloadSize> buf{};
        ASSERT_TRUE(EncodeVarHeapRelease(buf, VarHeapReleasePayload{0}).ok());
        auto lsn = s.value()->Append({RecordType::kVarHeapRelease, kNoTxnId, kPage}, buf);
        ASSERT_TRUE(lsn.ok());
        released = lsn.value();
        value(RecordType::kVarHeapRefill, 0, 0xB1);
        ASSERT_TRUE(s.value()->Sync().ok());
    }
    const AnalysisResult analysis = Analyzed();
    auto r = Redo((*device_), 0, store_, analysis);
    ASSERT_TRUE(r.ok()) << r.status().message();
    EXPECT_EQ(r.value().applied, 5u);
    const auto slot = [&](std::uint16_t i) {
        auto page = store_.Get(kPage);
        auto held = varheap::PageRead(page.value().bytes(), i);
        EXPECT_TRUE(held.ok()) << held.status().message();
        return held.ok() ? std::vector<std::byte>(held.value().begin(), held.value().end())
                         : std::vector<std::byte>{};
    };
    EXPECT_EQ(slot(0), Bytes(100, 0xB1));
    EXPECT_EQ(slot(1), Bytes(100, 0xA2));

    const std::vector<std::byte> after_first = PageBytes(kPage);
    ASSERT_TRUE(store_.StampPageLsn(kPage, released).ok());
    auto second = Redo((*device_), 0, store_, analysis);
    ASSERT_TRUE(second.ok()) << second.status().message();
    EXPECT_EQ(second.value().applied, 1u);
    EXPECT_EQ(PageBytes(kPage), after_first);

    ASSERT_TRUE(store_.StampPageLsn(kPage, released).ok());
    {
        auto page = store_.Get(kPage);
        ASSERT_TRUE(varheap::PageRelease(page.value().bytes(), 0).ok());
        ASSERT_TRUE(varheap::PageRefill(page.value().bytes(), 0, Bytes(100, 0xC1)).ok());
    }
    EXPECT_EQ(Redo((*device_), 0, store_, analysis).status().code(), StatusCode::kCorruption);
    EXPECT_EQ(slot(0), Bytes(100, 0xC1));
}

// VHEAP-AA-001-S6: a superseded value replaced in one record, which replays over
// the value it found, is left where it lies already, and is refused by a slot
// that was released: each of kinds 46 and 47 meets the slot its writer met.
TEST_F(RedoTest, AVarHeapSlotsReplacementReplaysOverALiveSlotAlone) {
    for (const bool live : {true, false}) {
        SCOPED_TRACE(live);
        std::array<std::byte, kPageSize> buf{};
        const std::span<std::byte, kPageSize> page(buf);
        ASSERT_TRUE(varheap::FormatPage(page, /*owner_oid=*/9).ok());
        ASSERT_TRUE(varheap::PageAppend(page, Bytes(100, 0xA1)).ok());
        ASSERT_TRUE(varheap::PageAppend(page, Bytes(100, 0xA2)).ok());
        if (!live) ASSERT_TRUE(varheap::PageRelease(page, 0).ok());
        EXPECT_EQ(varheap::PageRefill(page, 0, Bytes(100, 0xB1), /*superseded=*/true).ok(), live);
    }
    {
        auto s = WalStream::Open(device_.get(), 0);
        ASSERT_TRUE(s.ok()) << s.status().message();
        std::vector<std::byte> init(kPageInitPayloadSize, std::byte{0});
        const PageInitPayload fields{/*min_key=*/0, static_cast<std::uint8_t>(PageType::kVarHeap),
                                     {0, 0, 0}, /*reserved2=*/0, /*owner_oid=*/9};
        ASSERT_TRUE(EncodePageInit(init, fields).ok());
        ASSERT_TRUE(s.value()->Append({RecordType::kPageInit, 1, kPage}, init).ok());
        const auto value = [&](RecordType type, std::uint16_t slot, unsigned char fill) {
            std::vector<std::byte> buf(kVarHeapAppendFixedSize + 100);
            EXPECT_TRUE(EncodeVarHeapAppend(buf, {slot, 0, 100}, Bytes(100, fill)).ok());
            EXPECT_TRUE(s.value()->Append({type, 7, kPage}, buf).ok());
        };
        value(RecordType::kVarHeapAppend, 0, 0xA1);
        value(RecordType::kVarHeapAppend, 1, 0xA2);
        value(RecordType::kVarHeapReplace, 0, 0xB1);
        value(RecordType::kVarHeapReplace, 0, 0xB2);
        ASSERT_TRUE(s.value()->Sync().ok());
    }
    const AnalysisResult analysis = Analyzed();
    auto r = Redo((*device_), 0, store_, analysis);
    ASSERT_TRUE(r.ok()) << r.status().message();
    EXPECT_EQ(r.value().applied, 5u);
    auto page = store_.Get(kPage);
    ASSERT_TRUE(page.ok());
    for (const auto& [slot, fill] : {std::pair<std::uint16_t, unsigned char>{0, 0xB2}, {1, 0xA2}}) {
        auto held = varheap::PageRead(page.value().bytes(), slot);
        ASSERT_TRUE(held.ok()) << held.status().message();
        EXPECT_TRUE(std::ranges::equal(held.value(), Bytes(100, fill)));
    }
}

// An overwrite names a live row: a HEAP_OVERWRITE meeting a free slot is
// not this page's record, never a reuse.
TEST_F(RedoTest, AnOverwriteNamingAFreeSlotIsCorruption) {
    {
        auto s = WalStream::Open(device_.get(), 0);
        ASSERT_TRUE(s.ok()) << s.status().message();
        std::vector<std::byte> init(kPageInitPayloadSize, std::byte{0});
        const PageInitPayload fields{/*min_key=*/1, static_cast<std::uint8_t>(PageType::kHeapData),
                                     {0, 0, 0}, /*reserved2=*/0, /*owner_oid=*/0};
        ASSERT_TRUE(EncodePageInit(init, fields).ok());
        ASSERT_TRUE(s.value()->Append({RecordType::kPageInit, 1, kPage}, init).ok());
        ASSERT_NE(AppendHeapInsert(*s.value(), /*slot=*/0, 0xA1), 0u);
        std::array<std::byte, kSlotRetirePayloadSize> buf{};
        ASSERT_TRUE(EncodeSlotRetire(buf, SlotRetirePayload{/*slot=*/0}).ok());
        ASSERT_TRUE(s.value()->Append({RecordType::kSlotRetire, kNoTxnId, kPage}, buf).ok());
        ASSERT_TRUE(s.value()->Append({RecordType::kSlotFree, kNoTxnId, kPage}, buf).ok());
        const auto payload = Bytes(24, 0xC1);
        std::vector<std::byte> hw_buf(kHeapWriteFixedSize + payload.size(), std::byte{0});
        const HeapWritePayload hw{/*trx_id=*/7, /*undo_ptr=*/0, /*slot=*/0,
                                  static_cast<std::uint16_t>(payload.size())};
        auto n = EncodeHeapWrite(hw_buf, hw, payload);
        ASSERT_TRUE(n.ok()) << n.status().message();
        ASSERT_TRUE(s.value()
                        ->Append({RecordType::kHeapOverwrite, 7, kPage},
                                 std::span(hw_buf).first(n.value()))
                        .ok());
        ASSERT_TRUE(s.value()->Sync().ok());
    }
    auto r = Redo((*device_), 0, store_, Analyzed());
    EXPECT_EQ(r.status().code(), StatusCode::kCorruption) << r.status().message();
}

TEST_F(RedoTest, ARecordAtOrBelowThePagesLsnIsSkipped) {
    WriteHeapStream(2);
    const AnalysisResult analysis = Analyzed();

    // Stamp the page past the whole stream: nothing may be applied.
    auto created = store_.CreateAt(kPage);
    ASSERT_TRUE(created.ok());
    storage::FormatPage(created.value().bytes(), PageType::kHeap);
    storage::SetPageLsn(created.value().bytes(), analysis.end_lsn + 1);

    auto r = Redo((*device_), 0, store_, analysis);
    ASSERT_TRUE(r.ok()) << r.status().message();
    EXPECT_EQ(r.value().applied, 0u);
    EXPECT_EQ(r.value().skipped_by_lsn, 3u);
}

TEST_F(RedoTest, AFullPageImageRestoresTheWholePage) {
    std::vector<std::byte> image(kPageSize, std::byte{0});
    {
        auto s = WalStream::Open(device_.get(), 0);
        ASSERT_TRUE(s.ok());
        // A page built by hand, logged whole.
        auto view = heap::PageView::CreateEmpty(
            std::span<std::byte, kPageSize>(image.data(), kPageSize), /*min_key=*/5);
        ASSERT_TRUE(view.ok());
        ASSERT_TRUE(view.value().InsertTuple(Bytes(16, 0xEE), 3, 0).ok());

        std::vector<std::byte> buf(kFullPageImagePayloadSize, std::byte{0});
        ASSERT_TRUE(EncodeFullPageImage(
                        buf, std::span<const std::byte, kPageSize>(image.data(), kPageSize))
                        .ok());
        ASSERT_TRUE(s.value()->Append({RecordType::kFullPageImage, 3, kPage}, buf).ok());
        ASSERT_TRUE(s.value()->Sync().ok());
    }

    auto r = Redo((*device_), 0, store_, Analyzed());
    ASSERT_TRUE(r.ok()) << r.status().message();
    EXPECT_EQ(r.value().page_images, 1u);

    auto page = store_.Get(kPage);
    ASSERT_TRUE(page.ok());
    heap::PageView view(page.value().bytes());
    EXPECT_EQ(view.min_key(), 5u);
    EXPECT_EQ(view.slot_count(), 1u);
}

TEST_F(RedoTest, TransactionAndCheckpointRecordsChangeNoPage) {
    {
        auto s = WalStream::Open(device_.get(), 0);
        ASSERT_TRUE(s.ok());
        ASSERT_TRUE(s.value()->Append({RecordType::kTxnBegin, 1, kInvalidPageId}).ok());
        ASSERT_TRUE(s.value()->Append({RecordType::kTxnCommit, 1, kInvalidPageId}).ok());
        ASSERT_TRUE(s.value()->Sync().ok());
    }
    // Redone from the head of the log, deliberately. What is under test is
    // the *classification* - that a transaction boundary reaches redo and is
    // counted as touching no page - and an honest analysis of this stream
    // makes redo skip it entirely: no record here dirties a page, so
    // `RedoStartFrom` returns end_lsn and there is correctly nothing to
    // replay (wal.md §11-3). Asking for the classification means arranging
    // for the records to be visited; the redo-start optimization is a
    // separate claim with its own tests.
    AnalysisResult from_head = Analyzed();
    from_head.redo_start_lsn = 0;

    auto r = Redo((*device_), 0, store_, from_head);
    ASSERT_TRUE(r.ok()) << r.status().message();
    EXPECT_EQ(r.value().applied, 0u);
    EXPECT_EQ(r.value().no_page, 2u);
}

TEST_F(RedoTest, AnAnchorReplaysItsInitAndItsSlotUpdates) {
    // PW2-1: PAGE_INIT rebuilds only the common header, so the anchor's
    // durable story is PAGE_INIT + ANCHOR_UPDATE - one per slot. A crash
    // losing the unflushed anchor must recover the relation's entry
    // points whole, or the relation loses its roots (RC03's argument one
    // page over).
    {
        auto s = WalStream::Open(device_.get(), 0);
        ASSERT_TRUE(s.ok());
        WalStream& w = *s.value();
        std::vector<std::byte> init(kPageInitPayloadSize, std::byte{0});
        const PageInitPayload fields{/*min_key=*/0,
                                     static_cast<std::uint8_t>(PageType::kAnchor),
                                     {0, 0, 0}, /*reserved2=*/0, /*owner_oid=*/4001};
        ASSERT_TRUE(EncodePageInit(init, fields).ok());
        ASSERT_TRUE(w.Append({RecordType::kPageInit, 1, kPage}, init).ok());
        std::array<std::byte, kAnchorUpdatePayloadSize> upd{};
        ASSERT_TRUE(EncodeAnchorUpdate(upd, AnchorUpdatePayload{0, 262}).ok());
        ASSERT_TRUE(w.Append({RecordType::kAnchorUpdate, 1, kPage}, upd).ok());
        ASSERT_TRUE(EncodeAnchorUpdate(upd, AnchorUpdatePayload{9001, 300}).ok());
        ASSERT_TRUE(w.Append({RecordType::kAnchorUpdate, 1, kPage}, upd).ok());
        ASSERT_TRUE(w.Sync().ok());
    }
    auto r = Redo((*device_), 0, store_, Analyzed());
    ASSERT_TRUE(r.ok()) << r.status().message();
    EXPECT_EQ(r.value().applied, 3u);

    auto page = store_.Get(kPage);
    ASSERT_TRUE(page.ok());
    EXPECT_EQ(storage::RawPageType(page.value().bytes()),
              static_cast<std::uint8_t>(PageType::kAnchor));
    EXPECT_EQ(storage::AnchorClusteredRoot(page.value().bytes()), 262u);
    auto idx = storage::AnchorIndexRoot(page.value().bytes(), 9001);
    ASSERT_TRUE(idx.ok()) << idx.status().message();
    EXPECT_EQ(idx.value(), 300u);
}

TEST_F(RedoTest, AnAnchorSlotRemoveReplaysAfterTheUpdatesThatNamedTheSlot) {
    // BY-R5: three slots, the middle one removed. Redo applies every
    // ANCHOR_UPDATE first - each precedes the removal in the log - and the
    // table is compacted, the third slot moving into the second's place.
    {
        auto s = WalStream::Open(device_.get(), 0);
        ASSERT_TRUE(s.ok());
        WalStream& w = *s.value();
        std::vector<std::byte> init(kPageInitPayloadSize, std::byte{0});
        const PageInitPayload fields{/*min_key=*/0,
                                     static_cast<std::uint8_t>(PageType::kAnchor),
                                     {0, 0, 0}, /*reserved2=*/0, /*owner_oid=*/4001};
        ASSERT_TRUE(EncodePageInit(init, fields).ok());
        ASSERT_TRUE(w.Append({RecordType::kPageInit, 1, kPage}, init).ok());
        std::array<std::byte, kAnchorUpdatePayloadSize> upd{};
        for (const auto& [oid, root] : {std::pair<std::uint64_t, std::uint32_t>{9001, 300},
                                        {9002, 301}, {9003, 302}, {9002, 303}}) {
            ASSERT_TRUE(EncodeAnchorUpdate(upd, AnchorUpdatePayload{oid, root}).ok());
            ASSERT_TRUE(w.Append({RecordType::kAnchorUpdate, 1, kPage}, upd).ok());
        }
        std::array<std::byte, kAnchorSlotRemovePayloadSize> rm{};
        ASSERT_TRUE(EncodeAnchorSlotRemove(rm, 9002).ok());
        ASSERT_TRUE(w.Append({RecordType::kAnchorSlotRemove, 0, kPage}, rm).ok());
        ASSERT_TRUE(w.Sync().ok());
    }
    auto r = Redo((*device_), 0, store_, Analyzed());
    ASSERT_TRUE(r.ok()) << r.status().message();

    auto page = store_.Get(kPage);
    ASSERT_TRUE(page.ok());
    auto slots = storage::AnchorIndexSlots(page.value().bytes());
    ASSERT_TRUE(slots.ok()) << slots.status().message();
    ASSERT_EQ(slots.value().size(), 2u);
    EXPECT_EQ(slots.value()[0].index_oid, 9001u);
    EXPECT_EQ(slots.value()[1].index_oid, 9003u);
    EXPECT_EQ(slots.value()[1].root, 302u);
}

TEST_F(RedoTest, AnAnchorSlotRemoveOfASlotThePageDoesNotHoldIsCorruption) {
    {
        auto s = WalStream::Open(device_.get(), 0);
        ASSERT_TRUE(s.ok());
        WalStream& w = *s.value();
        std::vector<std::byte> init(kPageInitPayloadSize, std::byte{0});
        const PageInitPayload fields{/*min_key=*/0,
                                     static_cast<std::uint8_t>(PageType::kAnchor),
                                     {0, 0, 0}, /*reserved2=*/0, /*owner_oid=*/4001};
        ASSERT_TRUE(EncodePageInit(init, fields).ok());
        ASSERT_TRUE(w.Append({RecordType::kPageInit, 1, kPage}, init).ok());
        std::array<std::byte, kAnchorSlotRemovePayloadSize> rm{};
        ASSERT_TRUE(EncodeAnchorSlotRemove(rm, 9002).ok());
        ASSERT_TRUE(w.Append({RecordType::kAnchorSlotRemove, 0, kPage}, rm).ok());
        ASSERT_TRUE(w.Sync().ok());
    }
    auto r = Redo((*device_), 0, store_, Analyzed());
    ASSERT_FALSE(r.ok());
    EXPECT_EQ(r.status().code(), StatusCode::kCorruption) << r.status().message();
}

TEST_F(RedoTest, AnAnchorUpdateAgainstANonAnchorPageIsCorruption) {
    // The 3f07eda review's C2: the applier must refuse a record that is
    // not this page's - a heap page's body bytes read as an entry count
    // are exactly the forged bound the anchor accessors refuse.
    WriteHeapStream(1);
    ASSERT_TRUE(Redo((*device_), 0, store_, Analyzed()).ok());
    {
        auto s = WalStream::Open(device_.get(), 0);
        ASSERT_TRUE(s.ok());
        std::array<std::byte, kAnchorUpdatePayloadSize> upd{};
        ASSERT_TRUE(EncodeAnchorUpdate(upd, AnchorUpdatePayload{0, 262}).ok());
        ASSERT_TRUE(s.value()->Append({RecordType::kAnchorUpdate, 1, kPage}, upd).ok());
        ASSERT_TRUE(s.value()->Sync().ok());
    }
    auto r = Redo((*device_), 0, store_, Analyzed());
    ASSERT_FALSE(r.ok());
    EXPECT_EQ(r.status().code(), StatusCode::kCorruption) << r.status().message();
}

// **No stamp** (BP-H5): a page redo creates keeps the `flags` word its
// format wrote, 0, whatever core's byte the record's envelope carries.
TEST_F(RedoTest, ACreatedPageCarriesNoStreamStamp) {
    WriteHeapStreamLoggedBy(/*core=*/2);

    auto r = Redo((*device_), 0, store_, Analyzed());
    ASSERT_TRUE(r.ok()) << r.status().message();
    ASSERT_GT(r.value().applied, 0u);

    auto page = store_.Get(kPage);
    ASSERT_TRUE(page.ok());
    EXPECT_EQ(storage::ReadPageHeader(page.value().bytes()).flags, 0u)
        << "redo wrote a stream stamp";
}

// ---- The UNDO_WRITE gap, asserted rather than worked around -------------

TEST_F(RedoTest, RedoOfUndoWriteRebuildsARecordThatNamesItsTuple) {
    // The case that could not be written before 2026-08-10: the record now
    // carries the undo record's tail, so replay restores target_page_id,
    // target_slot and type - the fields that say *which tuple* the image
    // belongs to, and without which RC05's undo would roll back the wrong
    // row rather than fail.
    const auto image = Bytes(8, 0x5A);
    {
        auto s = WalStream::Open(device_.get(), 0);
        ASSERT_TRUE(s.ok());
        std::vector<std::byte> init(kPageInitPayloadSize, std::byte{0});
        const PageInitPayload f{0, static_cast<std::uint8_t>(PageType::kUndo), {0, 0, 0},
                                /*reserved2=*/0, /*owner_oid=*/0};
        ASSERT_TRUE(EncodePageInit(init, f).ok());
        ASSERT_TRUE(s.value()->Append({RecordType::kPageInit, 1, kPage}, init).ok());

        txn::UndoRecordFields rec{};
        rec.target_page_id = 777;
        rec.target_slot = 3;
        rec.type = static_cast<std::uint8_t>(txn::UndoRecordType::kOverwrite);
        std::vector<std::byte> tail(txn::UndoRecordTailSize(image.size()));
        ASSERT_TRUE(txn::EncodeUndoRecordTail(tail, rec, image).ok());

        std::vector<std::byte> buf(kUndoWriteFixedSize + tail.size(), std::byte{0});
        const UndoWritePayload p{/*prior_trx_id=*/2, /*prior_undo_ptr=*/0,
                                 static_cast<std::uint16_t>(txn::kUndoRecordsOffset),
                                 static_cast<std::uint16_t>(tail.size())};
        auto n = EncodeUndoWrite(buf, p, tail);
        ASSERT_TRUE(n.ok()) << n.status().message();
        ASSERT_TRUE(
            s.value()->Append({RecordType::kUndoWrite, 1, kPage}, std::span(buf).first(n.value()))
                .ok());
        ASSERT_TRUE(s.value()->Sync().ok());
    }

    auto r = Redo((*device_), 0, store_, Analyzed());
    ASSERT_TRUE(r.ok()) << r.status().message();

    auto page = store_.Get(kPage);
    ASSERT_TRUE(page.ok());
    auto back = txn::UndoPageRead(std::span<const std::byte, kPageSize>(page.value().bytes()),
                                  static_cast<std::uint16_t>(txn::kUndoRecordsOffset));
    ASSERT_TRUE(back.ok()) << back.status().message();
    EXPECT_EQ(back.value().fields.target_page_id, 777u);
    EXPECT_EQ(back.value().fields.target_slot, 3u);
    EXPECT_EQ(back.value().fields.prior_trx_id, 2u);
    EXPECT_EQ(std::vector<std::byte>(back.value().image.begin(), back.value().image.end()), image);
}

// ---- The heap primitive --------------------------------------------------

class RedoWriteTupleTest : public ::testing::Test {
protected:
    std::vector<std::byte> buf_ = std::vector<std::byte>(kPageSize, std::byte{0});
    std::span<std::byte, kPageSize> page() {
        return std::span<std::byte, kPageSize>(buf_.data(), kPageSize);
    }
    void Format() {
        auto v = heap::PageView::CreateEmpty(page(), 1);
        ASSERT_TRUE(v.ok()) << v.status().message();
    }
};

TEST_F(RedoWriteTupleTest, AppendsWhenTheSlotIsTheNextOne) {
    Format();
    heap::PageView view(page());
    ASSERT_TRUE(view.RedoWriteTuple(0, Bytes(16, 1), 9, 0).ok());
    ASSERT_TRUE(view.RedoWriteTuple(1, Bytes(16, 2), 9, 0).ok());
    EXPECT_EQ(view.slot_count(), 2u);
    auto t = view.ReadTuple(1);
    ASSERT_TRUE(t.ok());
    EXPECT_EQ(std::vector<std::byte>(t.value().payload.begin(), t.value().payload.end()),
              Bytes(16, 2));
}

TEST_F(RedoWriteTupleTest, ReWritingAnExistingSlotIsAByteForByteNoOp) {
    Format();
    heap::PageView view(page());
    ASSERT_TRUE(view.RedoWriteTuple(0, Bytes(16, 1), 9, 0).ok());
    const std::vector<std::byte> after_first = buf_;

    ASSERT_TRUE(view.RedoWriteTuple(0, Bytes(16, 1), 9, 0).ok());
    EXPECT_EQ(buf_, after_first);
    EXPECT_EQ(view.slot_count(), 1u) << "a re-application allocated a second slot";
}

TEST_F(RedoWriteTupleTest, ASlotPastTheDirectoryIsCorruption) {
    Format();
    heap::PageView view(page());
    auto s = view.RedoWriteTuple(3, Bytes(16, 1), 9, 0);
    ASSERT_FALSE(s.ok());
    EXPECT_EQ(s.code(), StatusCode::kCorruption) << s.message();
}

TEST_F(RedoWriteTupleTest, ARetiredSlotIsCorruptionRatherThanAResurrection) {
    Format();
    heap::PageView view(page());
    ASSERT_TRUE(view.RedoWriteTuple(0, Bytes(16, 1), 9, 0).ok());
    ASSERT_TRUE(view.RetireSlot(0).ok());
    auto s = view.RedoWriteTuple(0, Bytes(16, 1), 9, 0);
    ASSERT_FALSE(s.ok());
    EXPECT_EQ(s.code(), StatusCode::kCorruption) << s.message();
}

// ---- The var-heap primitive ---------------------------------------------

class VarHeapWriteAtTest : public ::testing::Test {
protected:
    std::vector<std::byte> buf_ = std::vector<std::byte>(kPageSize, std::byte{0});
    std::span<std::byte, kPageSize> page() {
        return std::span<std::byte, kPageSize>(buf_.data(), kPageSize);
    }
    void SetUp() override { ASSERT_TRUE(varheap::FormatPage(page()).ok()); }
};

TEST_F(VarHeapWriteAtTest, AppendsAtTheNamedSlotAndIsIdempotent) {
    ASSERT_TRUE(varheap::PageWriteAt(page(), 0, Bytes(32, 7)).ok());
    const std::vector<std::byte> after_first = buf_;
    ASSERT_TRUE(varheap::PageWriteAt(page(), 0, Bytes(32, 7)).ok());
    EXPECT_EQ(buf_, after_first);

    auto v = varheap::PageRead(page(), 0);
    ASSERT_TRUE(v.ok());
    EXPECT_EQ(v.value().size(), 32u);
}

TEST_F(VarHeapWriteAtTest, ARewriteOfADifferentLengthIsCorruption) {
    // Invariant 14: a var-heap value is immutable per version, so the only
    // legal second write is the same bytes.
    ASSERT_TRUE(varheap::PageWriteAt(page(), 0, Bytes(32, 7)).ok());
    auto s = varheap::PageWriteAt(page(), 0, Bytes(48, 7));
    ASSERT_FALSE(s.ok());
    EXPECT_EQ(s.code(), StatusCode::kCorruption) << s.message();
}

TEST_F(VarHeapWriteAtTest, ASlotPastTheEndIsCorruption) {
    auto s = varheap::PageWriteAt(page(), 4, Bytes(8, 1));
    ASSERT_FALSE(s.ok());
    EXPECT_EQ(s.code(), StatusCode::kCorruption) << s.message();
}

// ---- BTREE_INSERT and BTREE_SPLIT (BD-S2) ---------------------------------
//
// `instructions/v3.0.0/workorder-bd-sorted-leaf-named-keys.md` BD-R3 E2 and
// BD-R12: a leaf insert replays where its key sorts, shifting the rows after
// it, and refuses a record whose key does not sort there; a split's one
// record replays every page it names.

// A row whose Keystone word carries `tuple_key`.
std::vector<std::byte> Row(std::uint64_t tuple_key) {
    std::vector<std::byte> out(24, std::byte{0x5A});
    auto word = Keystone::Encode(tuple_key, 0, 0);
    EXPECT_TRUE(word.ok());
    const std::uint64_t w = word.ok() ? word.value() : 0;
    std::memcpy(out.data(), &w, sizeof(w));
    return out;
}

void AppendLeafInit(WalStream& w) {
    std::vector<std::byte> init(kPageInitPayloadSize, std::byte{0});
    const PageInitPayload fields{/*min_key=*/1, static_cast<std::uint8_t>(PageType::kBtreeLeaf),
                                 {0, 0, 0}, /*reserved2=*/0, /*owner_oid=*/0};
    ASSERT_TRUE(EncodePageInit(init, fields).ok());
    ASSERT_TRUE(w.Append({RecordType::kPageInit, 1, kPage}, init).ok());
}

void AppendBtreeInsert(WalStream& w, std::uint16_t slot, std::uint64_t tuple_key) {
    const std::vector<std::byte> row = Row(tuple_key);
    std::vector<std::byte> buf(kHeapWriteFixedSize + row.size());
    const HeapWritePayload hw{/*trx_id=*/7, /*undo_ptr=*/0, slot,
                              static_cast<std::uint16_t>(row.size())};
    ASSERT_TRUE(EncodeHeapWrite(buf, hw, row).ok());
    ASSERT_TRUE(w.Append({RecordType::kBtreeInsert, 7, kPage}, buf).ok());
}

std::vector<std::uint64_t> LeafKeys(storage::PageStore& store, PageId page_id) {
    auto p = store.Get(page_id);
    EXPECT_TRUE(p.ok()) << p.status().message();
    if (!p.ok()) return {};
    heap::PageView view(p.value().bytes());
    std::vector<std::uint64_t> keys;
    for (std::uint16_t i = 0; i < view.slot_count(); ++i) {
        auto payload = view.PayloadAt(i, view.slot_count());
        if (!payload.ok()) continue;
        auto id = KeystoneIdOfPayload(payload.value());
        EXPECT_TRUE(id.ok());
        keys.push_back(id.ok() ? id.value() : 0);
    }
    return keys;
}

TEST_F(RedoTest, ABtreeInsertReplaysAtItsSlotAndShiftsTheRowsAfterIt) {
    auto s = WalStream::Open(device_.get(), 0);
    ASSERT_TRUE(s.ok()) << s.status().message();
    AppendLeafInit(*s.value());
    AppendBtreeInsert(*s.value(), 0, 10);
    AppendBtreeInsert(*s.value(), 1, 30);
    AppendBtreeInsert(*s.value(), 1, 20);  // between them: 30 moves to slot 2
    ASSERT_TRUE(s.value()->Sync().ok());

    auto redone = Redo(*device_, 0, store_, Analyzed());
    ASSERT_TRUE(redone.ok()) << redone.status().message();
    EXPECT_EQ(LeafKeys(store_, kPage), (std::vector<std::uint64_t>{10, 20, 30}))
        << "a mid-leaf insert replayed over its neighbour (HEAP_INSERT's overwrite arm)";
}

TEST_F(RedoTest, ABtreeInsertWhoseKeyDoesNotSortAtItsSlotIsCorruption) {
    // Strict, with no re-application arm: a record whose key would land out
    // of order is not this page's.
    auto s = WalStream::Open(device_.get(), 0);
    ASSERT_TRUE(s.ok()) << s.status().message();
    AppendLeafInit(*s.value());
    AppendBtreeInsert(*s.value(), 0, 30);
    AppendBtreeInsert(*s.value(), 1, 20);  // after 30: out of order
    ASSERT_TRUE(s.value()->Sync().ok());

    auto redone = Redo(*device_, 0, store_, Analyzed());
    ASSERT_FALSE(redone.ok());
    EXPECT_EQ(redone.status().code(), StatusCode::kCorruption) << redone.status().message();
}

TEST_F(RedoTest, ABtreeSplitReplaysEveryPageItNamesAndAnalysisDirtiesEach) {
    // Two leaves as a split leaves them: the old one linked to the new one.
    constexpr PageId kNew = kPage + 1;
    std::vector<std::byte> left(kPageSize);
    std::vector<std::byte> right(kPageSize);
    {
        auto l = heap::PageView::CreateEmptyAs(std::span<std::byte, kPageSize>(left.data(), kPageSize),
                                               1, PageType::kBtreeLeaf);
        ASSERT_TRUE(l.ok());
        ASSERT_TRUE(l.value().InsertTuple(Row(10), 7).ok());
        l.value().set_next_page_id(kNew);
        auto r = heap::PageView::CreateEmptyAs(
            std::span<std::byte, kPageSize>(right.data(), kPageSize), 20, PageType::kBtreeLeaf);
        ASSERT_TRUE(r.ok());
        ASSERT_TRUE(r.value().InsertTuple(Row(20), 7).ok());
    }
    const BtreeSplitImage images[] = {{kNew, right}, {kPage, left}};
    std::vector<std::byte> payload(BtreeSplitSize(2));
    ASSERT_TRUE(EncodeBtreeSplit(payload, images).ok());

    auto s = WalStream::Open(device_.get(), 0);
    ASSERT_TRUE(s.ok()) << s.status().message();
    ASSERT_TRUE(s.value()->Append({RecordType::kBtreeSplit, 7, kPage}, payload).ok());
    ASSERT_TRUE(s.value()->Sync().ok());

    const AnalysisResult analysis = Analyzed();
    EXPECT_EQ(analysis.dirty_pages.count(kPage), 1u);
    EXPECT_EQ(analysis.dirty_pages.count(kNew), 1u) << "the split's second page was not dirtied";
    EXPECT_EQ(analysis.max_page_id, kNew);

    auto redone = Redo(*device_, 0, store_, analysis);
    ASSERT_TRUE(redone.ok()) << redone.status().message();
    EXPECT_EQ(redone.value().page_images, 2u);
    EXPECT_EQ(LeafKeys(store_, kPage), std::vector<std::uint64_t>{10});
    EXPECT_EQ(LeafKeys(store_, kNew), std::vector<std::uint64_t>{20});
    auto old_leaf = store_.Get(kPage);
    ASSERT_TRUE(old_leaf.ok());
    EXPECT_EQ(heap::PageView(old_leaf.value().bytes()).next_page_id(), kNew)
        << "the link the split wrote did not replay with it";
}

// FY: the same split, packed. Analysis dirties every page it names, and redo
// lays the pages kind 30 would have laid.
TEST_F(RedoTest, APackedBtreeSplitReplaysEveryPageItNamesAndAnalysisDirtiesEach) {
    constexpr PageId kNew = kPage + 1;
    std::vector<std::byte> left(kPageSize);
    std::vector<std::byte> right(kPageSize);
    {
        auto l = heap::PageView::CreateEmptyAs(std::span<std::byte, kPageSize>(left.data(), kPageSize),
                                               1, PageType::kBtreeLeaf);
        ASSERT_TRUE(l.ok());
        ASSERT_TRUE(l.value().InsertTuple(Row(10), 7).ok());
        l.value().set_next_page_id(kNew);
        auto r = heap::PageView::CreateEmptyAs(
            std::span<std::byte, kPageSize>(right.data(), kPageSize), 20, PageType::kBtreeLeaf);
        ASSERT_TRUE(r.ok());
        ASSERT_TRUE(r.value().InsertTuple(Row(20), 7).ok());
    }
    const BtreeSplitImage images[] = {{kNew, right}, {kPage, left}};
    std::vector<std::byte> payload(BtreeSplitSize(2));
    auto enc = EncodePackedBtreeSplit(payload, images);
    ASSERT_TRUE(enc.ok()) << enc.status().message();
    ASSERT_LT(enc.value(), payload.size()) << "no page packed";
    payload.resize(enc.value());
    ASSERT_EQ(payload[kPackedSplitFixedSize + kPackedSplitEntryHeaderSize + kPackedImageFormatOffset],
              static_cast<std::byte>(kPackedImageCoded))
        << "the pages are not logged under the byte code";

    auto s = WalStream::Open(device_.get(), 0);
    ASSERT_TRUE(s.ok()) << s.status().message();
    ASSERT_TRUE(s.value()->Append({RecordType::kPackedBtreeSplit, 7, kPage}, payload).ok());
    ASSERT_TRUE(s.value()->Sync().ok());

    const AnalysisResult analysis = Analyzed();
    EXPECT_EQ(analysis.dirty_pages.count(kPage), 1u);
    EXPECT_EQ(analysis.dirty_pages.count(kNew), 1u) << "the split's second page was not dirtied";
    EXPECT_EQ(analysis.max_page_id, kNew);

    auto redone = Redo(*device_, 0, store_, analysis);
    ASSERT_TRUE(redone.ok()) << redone.status().message();
    EXPECT_EQ(redone.value().page_images, 2u);
    for (const auto& [id, want] : {std::pair{kPage, &left}, std::pair{kNew, &right}}) {
        auto page = store_.Get(id);
        ASSERT_TRUE(page.ok());
        // Every byte but the page LSN, which redo stamps with the record's.
        std::vector<std::byte> got(page.value().bytes().begin(), page.value().bytes().end());
        std::vector<std::byte> expect = *want;
        for (std::vector<std::byte>* p : {&got, &expect}) {
            std::memset(p->data() + storage::kPageLsnOffset, 0, sizeof(std::uint64_t));
            // and the checksum the store keeps
            std::memset(p->data() + storage::kPageChecksumOffset, 0, sizeof(std::uint32_t));
        }
        EXPECT_TRUE(got == expect) << "page " << id << " is not the page the split logged";
    }
    EXPECT_EQ(LeafKeys(store_, kPage), std::vector<std::uint64_t>{10});
    EXPECT_EQ(LeafKeys(store_, kNew), std::vector<std::uint64_t>{20});
}

// FY-R2: a packed split one of whose pages does not decode ends recovery by
// name, and no page of it is laid - not even the ones before the bad one.
TEST_F(RedoTest, APackedBtreeSplitThatDoesNotDecodeChangesNoPage) {
    constexpr PageId kNew = kPage + 1;
    {
        auto created = store_.CreateAt(kPage);
        ASSERT_TRUE(created.ok());
        auto view = heap::PageView::CreateEmpty(created.value().bytes(), /*min_key=*/5);
        ASSERT_TRUE(view.ok());
        ASSERT_TRUE(view.value().InsertTuple(Bytes(16, 0xEE), 3, 0).ok());
    }
    std::array<std::byte, kPageSize> before{};
    std::memcpy(before.data(), store_.Get(kPage).value().bytes().data(), kPageSize);
    std::vector<std::byte> good(kPageSize, std::byte{0});
    good[0] = static_cast<std::byte>(PageType::kBtreeLeaf);
    good[100] = std::byte{0x42};
    const BtreeSplitImage images[] = {{kPage, good}, {kNew, good}};
    std::vector<std::byte> payload(BtreeSplitSize(2));
    auto enc = EncodePackedBtreeSplit(payload, images);
    ASSERT_TRUE(enc.ok());
    payload.resize(enc.value());
    // The second entry's form: the first entry is a header and an aligned
    // packed image, whose length its prefix carries.
    const std::size_t first_body = kPackedSplitFixedSize + kPackedSplitEntryHeaderSize;
    std::uint16_t packed_len = 0;
    std::memcpy(&packed_len, payload.data() + first_body + kPackedImageLenOffset, sizeof packed_len);
    const std::size_t second = first_body + AlignToRecord(kPackedImagePrefixSize + packed_len);
    constexpr std::size_t kFormOffset = 4;  // [page_id:u32 | form:u8 | ...]
    ASSERT_EQ(payload[second + kFormOffset], static_cast<std::byte>(kSplitPagePacked));
    payload[second + kFormOffset] = std::byte{9};
    Lsn at = 0;
    {
        auto s = WalStream::Open(device_.get(), 0);
        ASSERT_TRUE(s.ok());
        auto lsn = s.value()->Append({RecordType::kPackedBtreeSplit, kNoTxnId, kPage}, payload);
        ASSERT_TRUE(lsn.ok());
        at = lsn.value();
        ASSERT_TRUE(s.value()->Sync().ok());
    }
    // Analysis decodes the split first and refuses it by name ...
    auto analysis = Analyze((*device_), 0, AnalysisStart{});
    ASSERT_EQ(analysis.status().code(), StatusCode::kCorruption);
    EXPECT_NE(analysis.status().message().find("PACKED_BTREE_SPLIT"), std::string::npos)
        << analysis.status().message();
    // ... and redo, handed the range by hand, refuses it before a page is laid.
    AnalysisResult range;
    range.end_lsn = at + EncodedRecordSize(payload.size());
    range.redo_start_lsn = at;
    range.dirty_pages[kPage] = at;
    auto r = Redo((*device_), 0, store_, range);
    ASSERT_EQ(r.status().code(), StatusCode::kCorruption);
    EXPECT_NE(r.status().message().find("PACKED_BTREE_SPLIT"), std::string::npos)
        << r.status().message();
    EXPECT_EQ(std::memcmp(before.data(), store_.Get(kPage).value().bytes().data(), kPageSize), 0)
        << "a refused split laid its first page";
}

// ---- The heal (wal.md §10) ------------------------------------------------
//
// On a `DevicePageStore`, because what refused the heal was the store's
// claim: a torn page is an allocated id whose device bytes are neither
// zeros nor a page that verifies.

class RedoHealTest : public RedoTest {
protected:
    std::unique_ptr<storage::MemoryPageDevice> pages_ =
        std::move(storage::MemoryPageDevice::Create(8, 0).value());

    std::unique_ptr<storage::DevicePageStore> OpenPages() {
        auto opened = storage::DevicePageStore::Open(*pages_, storage::FrameCapacity{4096},
                                                     server::kFirstUserPageId);
        EXPECT_TRUE(opened.ok()) << opened.status().message();
        return opened.ok() ? std::move(opened.value()) : nullptr;
    }

    // A heap page with `rows` tuples written to the device, then one body
    // byte flipped behind the store's back: the shape a torn write leaves.
    void WriteTornPage() {
        {
            auto store = OpenPages();
            ASSERT_NE(store, nullptr);
            {
                auto created = store->CreateAt(kPage);
                ASSERT_TRUE(created.ok()) << created.status().message();
                auto view = heap::PageView::CreateEmpty(created.value().bytes(), /*min_key=*/1);
                ASSERT_TRUE(view.ok());
                ASSERT_TRUE(view.value().InsertTuple(Bytes(24, 0x11), 3, 0).ok());
            }
            ASSERT_TRUE(store->Sync().ok());
        }
        std::array<std::byte, kPageSize> raw{};
        ASSERT_TRUE(pages_->ReadPage(kPage, std::span<std::byte, kPageSize>(raw)).ok());
        raw[kPageSize - 100] ^= std::byte{0xFF};
        ASSERT_TRUE(pages_->WritePage(kPage, std::span<const std::byte, kPageSize>(raw)).ok());
    }

    void AppendImage(WalStream& w, int rows, bool packed = false) {
        std::vector<std::byte> image(kPageSize, std::byte{0});
        auto view = heap::PageView::CreateEmpty(
            std::span<std::byte, kPageSize>(image.data(), kPageSize), /*min_key=*/1);
        ASSERT_TRUE(view.ok());
        for (int i = 0; i < rows; ++i) {
            ASSERT_TRUE(view.value().InsertTuple(Bytes(24, 0x20 + i), 3, 0).ok());
        }
        const std::span<const std::byte, kPageSize> page(image.data(), kPageSize);
        if (packed) {
            std::vector<std::byte> buf(kPackedImageMaxPayload);
            const std::size_t n = EncodeShortestPageImage(page, buf);
            ASSERT_NE(n, 0u);
            buf.resize(n);
            ASSERT_TRUE(w.Append({RecordType::kPackedPageImage, kNoTxnId, kPage}, buf).ok());
            return;
        }
        std::vector<std::byte> buf(kFullPageImagePayloadSize, std::byte{0});
        ASSERT_TRUE(EncodeFullPageImage(buf, page).ok());
        ASSERT_TRUE(w.Append({RecordType::kFullPageImage, 3, kPage}, buf).ok());
    }
};

// DH: the write fetch's image, packed. It is an image like the verbatim
// one to every gate redo has - the tear's heal first of all.
TEST_F(RedoHealTest, APackedImageHealsATornPageAndTheRecordsAfterItLand) {
    WriteTornPage();
    {
        auto s = WalStream::Open(device_.get(), 0);
        ASSERT_TRUE(s.ok()) << s.status().message();
        ASSERT_NE(AppendHeapInsert(*s.value(), /*slot=*/1, 0x30), 0u);  // poisons
        AppendImage(*s.value(), /*rows=*/1, /*packed=*/true);           // heals
        ASSERT_NE(AppendHeapInsert(*s.value(), /*slot=*/1, 0x40), 0u);  // lands
        ASSERT_TRUE(s.value()->Sync().ok());
    }

    auto store = OpenPages();
    ASSERT_NE(store, nullptr);
    ASSERT_EQ(store->Get(kPage).status().code(), StatusCode::kCorruption) << "the page is not torn";
    auto redone = Redo(*device_, 0, *store, Analyzed());
    ASSERT_TRUE(redone.ok()) << redone.status().message();
    EXPECT_EQ(redone.value().pages_healed, 1u);
    EXPECT_EQ(redone.value().page_images, 1u);

    auto page = store->Get(kPage);
    ASSERT_TRUE(page.ok()) << page.status().message();
    heap::PageView view(page.value().bytes());
    ASSERT_EQ(view.slot_count(), 2u) << "the delta after the image did not land";
    auto first = view.ReadTuple(0);
    ASSERT_TRUE(first.ok());
    EXPECT_EQ(std::vector<std::byte>(first.value().payload.begin(), first.value().payload.end()),
              Bytes(24, 0x20))
        << "slot 0 is not the image's";

    // Recovery run twice changes nothing (DH-R1): the second pass meets the
    // page's own LSN and lays nothing.
    auto again = Redo(*device_, 0, *store, Analyzed());
    ASSERT_TRUE(again.ok()) << again.status().message();
    EXPECT_EQ(again.value().applied, 0u);
    EXPECT_EQ(heap::PageView(store->Get(kPage).value().bytes()).slot_count(), 2u);
}

TEST_F(RedoHealTest, APackedImageIsThePageAVerbatimImageWouldHaveLaid) {
    // The same page logged both ways, each replayed onto its own store:
    // every byte the two leave is the same.
    std::array<std::array<std::byte, kPageSize>, 2> laid{};
    for (const bool packed : {false, true}) {
        auto pages = std::move(storage::MemoryPageDevice::Create(8, 0).value());
        auto log = std::move(MemoryLogDevice::Create(kSegmentSize).value());
        {
            auto s = WalStream::Open(log.get(), 0);
            ASSERT_TRUE(s.ok()) << s.status().message();
            AppendImage(*s.value(), /*rows=*/3, packed);
            ASSERT_TRUE(s.value()->Sync().ok());
        }
        auto store = storage::DevicePageStore::Open(*pages, storage::FrameCapacity{4096},
                                                    server::kFirstUserPageId);
        ASSERT_TRUE(store.ok()) << store.status().message();
        auto analysis = Analyze(*log, 0, AnalysisStart{});
        ASSERT_TRUE(analysis.ok()) << analysis.status().message();
        auto redone = Redo(*log, 0, *store.value(), analysis.value());
        ASSERT_TRUE(redone.ok()) << redone.status().message();
        ASSERT_EQ(redone.value().page_images, 1u);
        auto page = store.value()->GetForRead(kPage);
        ASSERT_TRUE(page.ok()) << page.status().message();
        std::memcpy(laid[packed].data(), page.value().bytes().data(), kPageSize);
    }
    // The page LSN is each log's own record LSN, and the two logs' records
    // start at the same offset: nothing is left to differ.
    EXPECT_TRUE(laid[0] == laid[1]);
}

// FY: a page a packed split carries heals over a torn copy as an image does,
// and a second recovery lays nothing.
TEST_F(RedoHealTest, APackedSplitHealsATornPageAndASecondRecoveryLaysNothing) {
    WriteTornPage();
    std::vector<std::byte> image(kPageSize, std::byte{0});
    {
        auto view = heap::PageView::CreateEmpty(
            std::span<std::byte, kPageSize>(image.data(), kPageSize), /*min_key=*/1);
        ASSERT_TRUE(view.ok());
        ASSERT_TRUE(view.value().InsertTuple(Bytes(24, 0x21), 3, 0).ok());
    }
    {
        auto s = WalStream::Open(device_.get(), 0);
        ASSERT_TRUE(s.ok()) << s.status().message();
        ASSERT_NE(AppendHeapInsert(*s.value(), /*slot=*/1, 0x30), 0u);  // poisons
        const BtreeSplitImage images[] = {{kPage, image}};
        std::vector<std::byte> payload(BtreeSplitSize(1));
        auto enc = EncodePackedBtreeSplit(payload, images);
        ASSERT_TRUE(enc.ok());
        ASSERT_LT(enc.value(), payload.size()) << "the page did not pack";
        payload.resize(enc.value());
        ASSERT_TRUE(s.value()->Append({RecordType::kPackedBtreeSplit, 3, kPage}, payload).ok());
        ASSERT_TRUE(s.value()->Sync().ok());
    }
    auto store = OpenPages();
    ASSERT_NE(store, nullptr);
    ASSERT_EQ(store->Get(kPage).status().code(), StatusCode::kCorruption) << "the page is not torn";
    auto redone = Redo(*device_, 0, *store, Analyzed());
    ASSERT_TRUE(redone.ok()) << redone.status().message();
    EXPECT_EQ(redone.value().pages_healed, 1u);
    auto page = store->Get(kPage);
    ASSERT_TRUE(page.ok()) << page.status().message();
    auto first = heap::PageView(page.value().bytes()).ReadTuple(0);
    ASSERT_TRUE(first.ok());
    EXPECT_EQ(std::vector<std::byte>(first.value().payload.begin(), first.value().payload.end()),
              Bytes(24, 0x21));
    auto again = Redo(*device_, 0, *store, Analyzed());
    ASSERT_TRUE(again.ok()) << again.status().message();
    EXPECT_EQ(again.value().applied, 0u);
}

// ---- GA: the packed row records -------------------------------------------
//
// `instructions/v3.6.0/workorder-ga-fixed-length-row-in-the-log.md`: a row
// record or an undo append logged packed (kinds 38 to 41) is read as the row
// kind it stands beside, by the row kind's applier, on the payload it would
// have been handed verbatim (GA-R3); one that is not exactly one encoding
// ends recovery by name and changes no page (GA-R5).

// A HEAP_INSERT, HEAP_OVERWRITE or BTREE_INSERT payload.
std::vector<std::byte> HeapWriteOf(std::uint16_t slot, std::span<const std::byte> tuple,
                                   std::uint64_t trx_id, std::uint64_t undo_ptr) {
    std::vector<std::byte> buf(kHeapWriteFixedSize + tuple.size());
    const HeapWritePayload hw{trx_id, undo_ptr, slot, static_cast<std::uint16_t>(tuple.size())};
    EXPECT_TRUE(EncodeHeapWrite(buf, hw, tuple).ok());
    return buf;
}

// A row as the engine's are: a Keystone word, small integers with zero high
// bytes, a short value in a padded cell.
std::vector<std::byte> SparseRow(std::uint64_t tuple_key, unsigned char mark) {
    std::vector<std::byte> out(72, std::byte{0});
    auto word = Keystone::Encode(tuple_key, 0, 0);
    EXPECT_TRUE(word.ok());
    const std::uint64_t w = word.ok() ? word.value() : 0;
    std::memcpy(out.data(), &w, sizeof(w));
    out[8] = static_cast<std::byte>(mark);
    out[16] = std::byte{3};
    out[24] = static_cast<std::byte>(mark);
    out[25] = static_cast<std::byte>(mark + 1);
    out[71] = static_cast<std::byte>(mark);  // the last byte: a short last word's
    return out;
}

// Appends `payload` as `row_kind`, or packed under the kind beside it.
Lsn AppendRowPayload(WalStream& w, RecordType row_kind, std::uint64_t txn, PageId page,
                     std::span<const std::byte> payload, bool packed) {
    std::vector<std::byte> buf(AlignToRecord(payload.size()));
    RecordType kind = row_kind;
    if (packed) {
        const std::size_t n = EncodePackedRowPayload(payload, buf);
        EXPECT_NE(n, 0u) << RecordTypeName(row_kind) << " did not pack";
        if (n == 0) return 0;
        kind = PackedRowKindOf(row_kind);
        payload = std::span<const std::byte>(buf).first(n);
    }
    auto lsn = w.Append({kind, txn, page}, payload);
    EXPECT_TRUE(lsn.ok()) << lsn.status().message();
    return lsn.ok() ? lsn.value() : 0;
}

void AppendInit(WalStream& w, PageId page, PageType type) {
    std::vector<std::byte> init(kPageInitPayloadSize, std::byte{0});
    const PageInitPayload fields{/*min_key=*/type == PageType::kUndo ? 0u : 1u,
                                 static_cast<std::uint8_t>(type), {0, 0, 0}, /*reserved2=*/0,
                                 /*owner_oid=*/0};
    ASSERT_TRUE(EncodePageInit(init, fields).ok());
    ASSERT_TRUE(w.Append({RecordType::kPageInit, 1, page}, init).ok());
}

constexpr PageId kGaHeap = kPage;
constexpr PageId kGaLeaf = kPage + 1;
constexpr PageId kGaUndo = kPage + 2;
constexpr std::uint64_t kGaTxn = 7;

// One stream over three pages, every row kind in it: a heap page's inserts
// and an overwrite, a leaf's placed rows (one mid-leaf), an undo page's
// appends with an image and without one. Returns the undo pointer of the
// last append, which is the transaction's chain head.
std::uint64_t WriteEveryRowKind(WalStream& w, bool packed) {
    AppendInit(w, kGaHeap, PageType::kHeap);
    for (std::uint16_t slot = 0; slot < 3; ++slot) {
        const auto row = SparseRow(100 + slot, static_cast<unsigned char>(0x21 + slot));
        AppendRowPayload(w, RecordType::kHeapInsert, kGaTxn, kGaHeap,
                         HeapWriteOf(slot, row, kGaTxn, 0), packed);
    }
    AppendRowPayload(w, RecordType::kHeapOverwrite, kGaTxn, kGaHeap,
                     HeapWriteOf(1, SparseRow(101, 0x7C), kGaTxn, /*undo_ptr=*/0x30040), packed);

    AppendInit(w, kGaLeaf, PageType::kBtreeLeaf);
    const std::pair<std::uint16_t, std::uint64_t> placed[] = {{0, 10}, {1, 30}, {1, 20}};
    for (const auto& [slot, key] : placed) {
        AppendRowPayload(w, RecordType::kBtreeInsert, kGaTxn, kGaLeaf,
                         HeapWriteOf(slot, SparseRow(key, 0x41), kGaTxn, 0), packed);
    }

    // The undo appends, at the offsets the live append gives them.
    AppendInit(w, kGaUndo, PageType::kUndo);
    std::array<std::byte, kPageSize> scratch{};
    EXPECT_TRUE(txn::FormatUndoPage(scratch, kGaTxn, kInvalidPageId).ok());
    std::uint64_t head = 0;
    const std::vector<std::byte> before_image = SparseRow(101, 0x22);
    const std::pair<txn::UndoRecordType, std::span<const std::byte>> appends[] = {
        {txn::UndoRecordType::kOverwrite, before_image},
        {txn::UndoRecordType::kInsert, {}},
    };
    for (const auto& [type, image] : appends) {
        txn::UndoRecordFields rec{};
        rec.prior_trx_id = 2;
        rec.target_page_id = kGaHeap;
        rec.target_slot = 1;
        rec.type = static_cast<std::uint8_t>(type);
        rec.txn_prev_undo_ptr = head;
        rec.tuple_key = 101;
        auto offset = txn::UndoPageAppend(scratch, rec, image);
        EXPECT_TRUE(offset.ok()) << offset.status().message();
        if (!offset.ok()) return 0;
        std::vector<std::byte> tail(txn::UndoRecordTailSize(image.size()));
        EXPECT_TRUE(txn::EncodeUndoRecordTail(tail, rec, image).ok());
        std::vector<std::byte> buf(kUndoWriteFixedSize + tail.size());
        const UndoWritePayload fields{rec.prior_trx_id, rec.prior_undo_ptr, offset.value(),
                                      static_cast<std::uint16_t>(tail.size())};
        EXPECT_TRUE(EncodeUndoWrite(buf, fields, tail).ok());
        AppendRowPayload(w, RecordType::kUndoWrite, kGaTxn, kGaUndo, buf, packed);
        head = txn::EncodeUndoPtr(kGaUndo, offset.value());
    }
    return head;
}

// GA-R3: the same payloads logged as their row kinds and packed, each log
// replayed onto its own store - every page the two leave is the same, and
// analysis reads the same undo chain head off either.
TEST_F(RedoTest, APackedRowRecordLaysThePageItsRowKindWouldHaveLaid) {
    std::array<std::vector<std::vector<std::byte>>, 2> laid;
    std::array<Lsn, 2> log_end{};
    for (const bool packed : {false, true}) {
        auto log = std::move(MemoryLogDevice::Create(kSegmentSize).value());
        storage::InMemoryPageStore store{server::kFirstUserPageId};
        std::uint64_t head = 0;
        {
            auto s = WalStream::Open(log.get(), 0);
            ASSERT_TRUE(s.ok()) << s.status().message();
            head = WriteEveryRowKind(*s.value(), packed);
            ASSERT_FALSE(HasFailure());
            ASSERT_TRUE(s.value()->Sync().ok());
        }
        auto analysis = Analyze(*log, 0, AnalysisStart{});
        ASSERT_TRUE(analysis.ok()) << analysis.status().message();
        log_end[packed] = analysis.value().end_lsn;
        ASSERT_EQ(analysis.value().transactions.count(kGaTxn), 1u);
        EXPECT_EQ(analysis.value().transactions.at(kGaTxn).last_undo_ptr, head)
            << (packed ? "a PACKED_UNDO_WRITE" : "an UNDO_WRITE")
            << " did not give analysis the chain head";
        for (const PageId id : {kGaHeap, kGaLeaf, kGaUndo}) {
            EXPECT_EQ(analysis.value().dirty_pages.count(id), 1u) << id;
        }
        auto redone = Redo(*log, 0, store, analysis.value());
        ASSERT_TRUE(redone.ok()) << redone.status().message();
        EXPECT_EQ(redone.value().applied, 12u);  // 3 inits, 4 heap, 3 leaf, 2 undo
        for (const PageId id : {kGaHeap, kGaLeaf, kGaUndo}) {
            auto page = store.Get(id);
            ASSERT_TRUE(page.ok()) << page.status().message();
            std::vector<std::byte> bytes(page.value().bytes().begin(), page.value().bytes().end());
            // Every byte but the page LSN: a packed record is shorter, so
            // the records after it sit at lower offsets.
            std::memset(bytes.data() + storage::kPageLsnOffset, 0, sizeof(std::uint64_t));
            laid[packed].push_back(std::move(bytes));
        }
        EXPECT_EQ(LeafKeys(store, kGaLeaf), (std::vector<std::uint64_t>{10, 20, 30}));
    }
    EXPECT_LT(log_end[1], log_end[0]) << "the packed log is not the shorter one";
    ASSERT_EQ(laid[0].size(), laid[1].size());
    const char* const names[] = {"the heap page", "the leaf", "the undo page"};
    for (std::size_t i = 0; i < laid[0].size(); ++i) {
        EXPECT_TRUE(laid[0][i] == laid[1][i])
            << names[i] << " replayed from packed records is not the page its row kinds lay";
    }
}

// GA-R5: a packed row record that is not one encoding of one payload ends
// recovery by name and leaves the page as it was; analysis, which reads an
// undo append's offset, refuses a PACKED_UNDO_WRITE the same way.
TEST_F(RedoTest, APackedRowRecordThatDoesNotDecodeChangesNoPageAndEndsRecoveryByName) {
    {
        auto created = store_.CreateAt(kPage);
        ASSERT_TRUE(created.ok());
        auto view = heap::PageView::CreateEmpty(created.value().bytes(), /*min_key=*/1);
        ASSERT_TRUE(view.ok());
        ASSERT_TRUE(view.value().InsertTuple(SparseRow(100, 0x21), 3, 0).ok());
    }
    std::array<std::byte, kPageSize> before{};
    std::memcpy(before.data(), store_.Get(kPage).value().bytes().data(), kPageSize);

    const std::vector<std::byte> raw = HeapWriteOf(0, SparseRow(100, 0x7C), kGaTxn, 0);
    std::vector<std::byte> packed(AlignToRecord(raw.size()));
    const std::size_t n = EncodePackedRowPayload(raw, packed);
    ASSERT_NE(n, 0u);
    packed.resize(n);
    // A stored byte made zero: what the mask says is there is not.
    const std::size_t words = (raw.size() + kPackedRowWordSize - 1) / kPackedRowWordSize;
    const std::size_t first_byte = kPackedRowPrefixSize + (words + 7) / 8 + 1;
    const std::byte stored = packed[first_byte];
    ASSERT_NE(stored, std::byte{0});
    packed[first_byte] = std::byte{0};
    Lsn at = 0;
    {
        auto s = WalStream::Open(device_.get(), 0);
        ASSERT_TRUE(s.ok());
        auto lsn = s.value()->Append({RecordType::kPackedHeapOverwrite, kGaTxn, kPage}, packed);
        ASSERT_TRUE(lsn.ok());
        at = lsn.value();
        ASSERT_TRUE(s.value()->Sync().ok());
    }
    // Analysis reads a packed row record by its envelope, as its row kind's.
    const AnalysisResult analysis = Analyzed();
    EXPECT_EQ(analysis.dirty_pages.count(kPage), 1u);
    auto r = Redo((*device_), 0, store_, analysis);
    ASSERT_EQ(r.status().code(), StatusCode::kCorruption);
    EXPECT_NE(r.status().message().find("PACKED_HEAP_OVERWRITE at lsn " + std::to_string(at)),
              std::string::npos)
        << r.status().message();
    EXPECT_NE(r.status().message().find("stores a zero byte"), std::string::npos)
        << r.status().message();
    EXPECT_EQ(std::memcmp(before.data(), store_.Get(kPage).value().bytes().data(), kPageSize), 0)
        << "a refused packed row record changed the page";

    // The undo append: analysis needs its offset, so the refusal is there.
    auto log = std::move(MemoryLogDevice::Create(kSegmentSize).value());
    {
        auto s = WalStream::Open(log.get(), 0);
        ASSERT_TRUE(s.ok());
        // One defect a record: the stored byte is whole again, the reserved
        // byte is not zero.
        packed[first_byte] = stored;
        packed[kPackedRowReservedOffset] = std::byte{1};
        ASSERT_TRUE(s.value()->Append({RecordType::kPackedUndoWrite, kGaTxn, kPage}, packed).ok());
        ASSERT_TRUE(s.value()->Sync().ok());
    }
    auto refused = Analyze(*log, 0, AnalysisStart{});
    ASSERT_EQ(refused.status().code(), StatusCode::kCorruption);
    EXPECT_NE(refused.status().message().find("PACKED_UNDO_WRITE"), std::string::npos)
        << refused.status().message();
    EXPECT_NE(refused.status().message().find("has a nonzero reserved byte"), std::string::npos)
        << refused.status().message();
}

// GA: packed row records on a torn page are held until its image heals it,
// the ones after the image land, and a second recovery lays nothing.
TEST_F(RedoHealTest, PackedRowRecordsLandOnAHealedPageAndASecondRecoveryLaysNothing) {
    WriteTornPage();
    const std::vector<std::byte> second = SparseRow(200, 0x40);
    const std::vector<std::byte> rewritten = SparseRow(201, 0x50);
    {
        auto s = WalStream::Open(device_.get(), 0);
        ASSERT_TRUE(s.ok()) << s.status().message();
        AppendRowPayload(*s.value(), RecordType::kHeapInsert, kGaTxn, kPage,
                         HeapWriteOf(1, SparseRow(199, 0x30), kGaTxn, 0), true);  // poisons
        AppendImage(*s.value(), /*rows=*/1);                                      // heals
        AppendRowPayload(*s.value(), RecordType::kHeapInsert, kGaTxn, kPage,
                         HeapWriteOf(1, second, kGaTxn, 0), true);  // lands
        AppendRowPayload(*s.value(), RecordType::kHeapInsert, kGaTxn, kPage,
                         HeapWriteOf(2, second, kGaTxn, 0), true);
        AppendRowPayload(*s.value(), RecordType::kHeapOverwrite, kGaTxn, kPage,
                         HeapWriteOf(2, rewritten, kGaTxn, 0), true);
        ASSERT_FALSE(HasFailure());
        ASSERT_TRUE(s.value()->Sync().ok());
    }
    auto store = OpenPages();
    ASSERT_NE(store, nullptr);
    ASSERT_EQ(store->Get(kPage).status().code(), StatusCode::kCorruption) << "the page is not torn";
    auto redone = Redo(*device_, 0, *store, Analyzed());
    ASSERT_TRUE(redone.ok()) << redone.status().message();
    EXPECT_EQ(redone.value().pages_healed, 1u);
    {
        auto page = store->Get(kPage);
        ASSERT_TRUE(page.ok()) << page.status().message();
        heap::PageView view(page.value().bytes());
        ASSERT_EQ(view.slot_count(), 3u) << "the records after the image did not land";
        const auto tuple_at = [&](std::uint16_t slot) {
            auto t = view.ReadTuple(slot);
            EXPECT_TRUE(t.ok());
            return t.ok() ? std::vector<std::byte>(t.value().payload.begin(), t.value().payload.end())
                          : std::vector<std::byte>{};
        };
        EXPECT_EQ(tuple_at(0), Bytes(24, 0x20)) << "slot 0 is not the image's";
        EXPECT_EQ(tuple_at(1), second);
        EXPECT_EQ(tuple_at(2), rewritten);
    }
    auto again = Redo(*device_, 0, *store, Analyzed());
    ASSERT_TRUE(again.ok()) << again.status().message();
    EXPECT_EQ(again.value().applied, 0u);
}

// wal.md §5.2, and DH-R3's statement of what an older build does with a
// PACKED_PAGE_IMAGE: a page record redo has no applier for ends recovery by
// name. `ALLOC` is the kind this build has none for; to a build that
// predates kind 35 that kind reads the same way - a type its applier table
// does not hold - and takes this branch.
TEST_F(RedoTest, APageRecordWithNoApplierEndsRecoveryByName) {
    {
        auto s = WalStream::Open(device_.get(), 0);
        ASSERT_TRUE(s.ok());
        ASSERT_TRUE(s.value()->Append({RecordType::kAlloc, kNoTxnId, kPage}).ok());
        ASSERT_TRUE(s.value()->Sync().ok());
    }
    auto r = Redo((*device_), 0, store_, Analyzed());
    ASSERT_EQ(r.status().code(), StatusCode::kCorruption);
    EXPECT_NE(r.status().message().find("no applier for record type ALLOC"), std::string::npos)
        << r.status().message();
}

// DH-R2: a packed image that is not one encoding of one page ends recovery
// by name and leaves the page as it was.
TEST_F(RedoTest, APackedImageThatDoesNotDecodeIsRefusedAndThePageIsUntouched) {
    {
        auto created = store_.CreateAt(kPage);
        ASSERT_TRUE(created.ok());
        auto view = heap::PageView::CreateEmpty(created.value().bytes(), /*min_key=*/5);
        ASSERT_TRUE(view.ok());
        ASSERT_TRUE(view.value().InsertTuple(Bytes(16, 0xEE), 3, 0).ok());
    }
    std::array<std::byte, kPageSize> before{};
    std::memcpy(before.data(), store_.Get(kPage).value().bytes().data(), kPageSize);
    {
        auto s = WalStream::Open(device_.get(), 0);
        ASSERT_TRUE(s.ok());
        std::array<std::byte, kPageSize> image{};
        image[100] = std::byte{0x42};
        std::vector<std::byte> buf(kPackedImageMaxPayload);
        const std::size_t n =
            EncodePackedPageImage(std::span<const std::byte, kPageSize>(image), buf);
        ASSERT_NE(n, 0u);
        buf.resize(n);
        buf[kPackedImageFormatOffset] = std::byte{9};  // a format this build does not read
        ASSERT_TRUE(s.value()->Append({RecordType::kPackedPageImage, kNoTxnId, kPage}, buf).ok());
        ASSERT_TRUE(s.value()->Sync().ok());
    }

    auto r = Redo((*device_), 0, store_, Analyzed());
    ASSERT_EQ(r.status().code(), StatusCode::kCorruption);
    EXPECT_NE(r.status().message().find("PACKED_PAGE_IMAGE"), std::string::npos)
        << r.status().message();
    EXPECT_EQ(std::memcmp(before.data(), store_.Get(kPage).value().bytes().data(), kPageSize), 0)
        << "a refused image changed the page";
}

// The audit's G33: the heal was counted only when a record before the image
// had met the tear. A torn page whose first record in range is its image -
// a split's new sibling, a page a checkpoint imaged - was healed and
// reported as `pages_healed = 0`, so a mount that repaired a tear said it
// had repaired none.
TEST_F(RedoHealTest, AnImageThatIsTheTornPagesFirstRecordCountsAsAHeal) {
    WriteTornPage();
    {
        auto s = WalStream::Open(device_.get(), 0);
        ASSERT_TRUE(s.ok()) << s.status().message();
        // Two images: the first heals, the second lands on a healed page
        // and is an image like any other - one heal, not two.
        AppendImage(*s.value(), /*rows=*/1);
        AppendImage(*s.value(), /*rows=*/1);
        ASSERT_NE(AppendHeapInsert(*s.value(), /*slot=*/1, 0x40), 0u);
        ASSERT_TRUE(s.value()->Sync().ok());
    }

    auto store = OpenPages();
    ASSERT_NE(store, nullptr);
    ASSERT_EQ(store->Get(kPage).status().code(), StatusCode::kCorruption) << "the page is not torn";
    auto redone = Redo(*device_, 0, *store, Analyzed());
    ASSERT_TRUE(redone.ok()) << redone.status().message();
    EXPECT_EQ(redone.value().pages_healed, 1u);
    EXPECT_EQ(redone.value().page_images, 2u);

    auto page = store->Get(kPage);
    ASSERT_TRUE(page.ok()) << page.status().message();
    EXPECT_EQ(heap::PageView(page.value().bytes()).slot_count(), 2u);
}

TEST_F(RedoHealTest, AFullPageImageHealsAnAllocatedPageThatFailedItsChecksum) {
    WriteTornPage();
    {
        auto s = WalStream::Open(device_.get(), 0);
        ASSERT_TRUE(s.ok()) << s.status().message();
        // A delta before the image poisons the page; the image heals it; the
        // delta after it lands on the healed bytes.
        ASSERT_NE(AppendHeapInsert(*s.value(), /*slot=*/1, 0x30), 0u);
        AppendImage(*s.value(), /*rows=*/1);
        ASSERT_NE(AppendHeapInsert(*s.value(), /*slot=*/1, 0x40), 0u);
        ASSERT_TRUE(s.value()->Sync().ok());
    }

    auto store = OpenPages();
    ASSERT_NE(store, nullptr);
    ASSERT_EQ(store->Get(kPage).status().code(), StatusCode::kCorruption) << "the page is not torn";
    auto redone = Redo(*device_, 0, *store, Analyzed());
    ASSERT_TRUE(redone.ok()) << redone.status().message();
    EXPECT_EQ(redone.value().pages_healed, 1u);
    EXPECT_EQ(redone.value().page_images, 1u);

    auto page = store->Get(kPage);
    ASSERT_TRUE(page.ok()) << page.status().message();
    heap::PageView view(page.value().bytes());
    ASSERT_EQ(view.slot_count(), 2u) << "the delta after the image did not land";
    auto first = view.ReadTuple(0);
    ASSERT_TRUE(first.ok());
    EXPECT_EQ(std::vector<std::byte>(first.value().payload.begin(), first.value().payload.end()),
              Bytes(24, 0x20))
        << "slot 0 is not the image's";
    auto second = view.ReadTuple(1);
    ASSERT_TRUE(second.ok());
    EXPECT_EQ(std::vector<std::byte>(second.value().payload.begin(), second.value().payload.end()),
              Bytes(24, 0x40));
}

// DB: a page created and never copied owes no image, so the tear of its
// first write is healed by its PAGE_INIT - a whole-page format, laid over a
// zeroed page as the creation laid it - and the records after it. A delta
// met before the PAGE_INIT poisons the page and the PAGE_INIT lifts it.
TEST_F(RedoHealTest, APageInitHealsATornPageAndTheRecordsAfterItLand) {
    WriteTornPage();
    {
        auto s = WalStream::Open(device_.get(), 0);
        ASSERT_TRUE(s.ok()) << s.status().message();
        ASSERT_NE(AppendHeapInsert(*s.value(), /*slot=*/1, 0x30), 0u);
        std::vector<std::byte> init(kPageInitPayloadSize, std::byte{0});
        const PageInitPayload fields{/*min_key=*/1, static_cast<std::uint8_t>(PageType::kHeap),
                                     {0, 0, 0}, /*reserved2=*/0, /*owner_oid=*/0};
        ASSERT_TRUE(EncodePageInit(init, fields).ok());
        ASSERT_TRUE(s.value()->Append({RecordType::kPageInit, 1, kPage}, init).ok());
        ASSERT_NE(AppendHeapInsert(*s.value(), /*slot=*/0, 0x50), 0u);
        ASSERT_TRUE(s.value()->Sync().ok());
    }

    auto store = OpenPages();
    ASSERT_NE(store, nullptr);
    ASSERT_EQ(store->Get(kPage).status().code(), StatusCode::kCorruption) << "the page is not torn";
    auto redone = Redo(*device_, 0, *store, Analyzed());
    ASSERT_TRUE(redone.ok()) << redone.status().message();
    EXPECT_EQ(redone.value().pages_healed, 1u);
    EXPECT_EQ(redone.value().page_images, 0u) << "a PAGE_INIT is not an image";

    auto page = store->Get(kPage);
    ASSERT_TRUE(page.ok()) << page.status().message();
    heap::PageView view(page.value().bytes());
    ASSERT_EQ(view.slot_count(), 1u) << "the PAGE_INIT did not format a fresh page";
    auto row = view.ReadTuple(0);
    ASSERT_TRUE(row.ok());
    EXPECT_EQ(std::vector<std::byte>(row.value().payload.begin(), row.value().payload.end()),
              Bytes(24, 0x50));
}

TEST_F(RedoHealTest, ATornPageNoImageRestoresIsStillRefusedByName) {
    WriteTornPage();
    {
        auto s = WalStream::Open(device_.get(), 0);
        ASSERT_TRUE(s.ok()) << s.status().message();
        ASSERT_NE(AppendHeapInsert(*s.value(), /*slot=*/1, 0x30), 0u);
        ASSERT_TRUE(s.value()->Sync().ok());
    }
    auto store = OpenPages();
    ASSERT_NE(store, nullptr);
    auto redone = Redo(*device_, 0, *store, Analyzed());
    ASSERT_FALSE(redone.ok());
    EXPECT_EQ(redone.status().code(), StatusCode::kCorruption) << redone.status().message();
    EXPECT_NE(redone.status().message().find("no full page image restored it"), std::string::npos)
        << redone.status().message();
}

TEST_F(RedoHealTest, OnlyTheHealTakesATornIdAndNeitherTakesALivePage) {
    WriteTornPage();
    {
        auto store = OpenPages();
        ASSERT_NE(store, nullptr);
        EXPECT_EQ(store->CreateAt(kPage).status().code(), StatusCode::kAlreadyExists)
            << "an ordinary create took a torn page";
        {
            auto healed = store->CreateOverTorn(kPage);
            ASSERT_TRUE(healed.ok()) << healed.status().message();
            storage::FormatPage(healed.value().bytes(), PageType::kHeap);
        }
        ASSERT_TRUE(store->Sync().ok());
    }
    // The id now holds a page that verifies, on the device and not resident.
    auto store = OpenPages();
    ASSERT_NE(store, nullptr);
    EXPECT_EQ(store->CreateOverTorn(kPage).status().code(), StatusCode::kAlreadyExists)
        << "the heal clobbered a page that verifies";
    EXPECT_TRUE(store->Get(kPage).ok());
}

}  // namespace
}  // namespace kds::wal
