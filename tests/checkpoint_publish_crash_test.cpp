#include <algorithm>
#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <tuple>
#include <vector>

#include <gtest/gtest.h>

#include "kds/sched/clock.hpp"
#include "kds/sched/io_backend.hpp"
#include "kds/sched/scheduler.hpp"
#include "kds/storage/device_page_store.hpp"
#include "kds/storage/heap/heap_chain.hpp"
#include "kds/storage/heap/heap_page.hpp"
#include "kds/storage/keystone.hpp"
#include "kds/storage/log_page_image.hpp"
#include "kds/storage/memory_page_device.hpp"
#include "kds/storage/page_header.hpp"
#include "kds/storage/page_store_checkpoint_target.hpp"
#include "kds/txn/undo_log.hpp"
#include "kds/wal/analysis.hpp"
#include "kds/wal/checkpointer.hpp"
#include "kds/wal/log_page_init.hpp"
#include "kds/wal/memory_log_device.hpp"
#include "kds/wal/redo.hpp"

#include "kds/exec/wal_row_log.hpp"

#include "heap_chain_walk.hpp"

// KG-534's crash cells (WAL-AF-002-S1, the order's R7: before the change).
// Each cell runs one cadence run under `checkpoint_publish = needed` - the
// filtered publish - with a page created inside it, crashes after the run's
// anchor (the store's frames are dropped; the device keeps what was written,
// the log what was made durable), and mounts: the store reopened over the
// same device, analysis and redo from the anchor's redo start. The claim is
// WAL-AF-001's (the order's R1): a page the publish leaves loses nothing at a
// crash after the anchor. So every cell reads the page after the mount, on a
// fresh id and on a reused one (a freed id whose old bytes the device holds),
// created in two places:
//
//   - **in the start's walk**: after the snapshot, before the begin record -
//     the creation's record is below the redo start (the S4 review's B1);
//   - **after the begin record**: the creation's record is in the replay.
//
// A cell does not say which pages the publish writes: today it writes every
// created page, and after S2 it leaves a stamped creation at or above the
// begin record. Both must pass the cell; H1 reads the difference.

namespace kds::storage {
namespace {

constexpr std::uint64_t kSegmentSize = 1024 * 1024;
constexpr PageId kFirstNewPageId = 16;
constexpr std::uint64_t kOwnerOid = 77;
constexpr std::size_t kMarkerOffset = kPageBodyOffset + 100;
constexpr std::byte kOldMarker{0xEE};  // the reused id's old bytes
constexpr std::byte kNewMarker{0x6B};  // the created page's own bytes

enum class When { kInTheWalk, kAfterTheBegin };

std::string VariantName(const ::testing::TestParamInfo<std::tuple<bool, When>>& info) {
    return std::string(std::get<0>(info.param) ? "Reused" : "Fresh") +
           (std::get<1>(info.param) == When::kInTheWalk ? "InTheWalk" : "AfterTheBegin");
}

class CheckpointPublishCrashTest : public ::testing::TestWithParam<std::tuple<bool, When>> {
protected:
    void SetUp() override {
        auto mem = MemoryPageDevice::Create(/*extent_pages=*/512, /*initial_pages=*/0);
        ASSERT_TRUE(mem.ok());
        memory_ = std::move(mem.value());
        auto store = DevicePageStore::Open(*memory_, FrameCapacity{4096}, kFirstNewPageId);
        ASSERT_TRUE(store.ok()) << store.status().message();
        store_ = std::move(store.value());
        auto log = wal::MemoryLogDevice::Create(kSegmentSize);
        ASSERT_TRUE(log.ok());
        log_ = std::move(log.value());
        auto wal = wal::WalManager::Open(log_.get(), clock_, 0);
        ASSERT_TRUE(wal.ok());
        wal_ = std::move(wal.value());
        target_ = std::make_unique<PageStoreCheckpointTarget>(*store_);
        // Resident pages, so the start's walk has a chunk to pass.
        for (int i = 0; i < 4; ++i) {
            auto made = store_->CreateNew();
            ASSERT_TRUE(made.ok());
            FormatPage(made.value().second.bytes(), PageType::kHeap);
        }
    }

    void TearDown() override {
        if (store_ != nullptr) store_->data_sync().Stop();
    }

    bool reused() const { return std::get<0>(GetParam()); }
    When when() const { return std::get<1>(GetParam()); }

    // An id a page of this store held, written with `kOldMarker` and freed,
    // so the next creation is handed it with its old bytes on the device.
    PageId FreedIdWithOldBytes() {
        PageId id = kInvalidPageId;
        {
            auto made = store_->CreateNew();
            EXPECT_TRUE(made.ok());
            if (!made.ok()) return kInvalidPageId;
            FormatPage(made.value().second.bytes(), PageType::kHeap);
            made.value().second.bytes()[kMarkerOffset] = kOldMarker;
            id = made.value().first;
        }
        auto low = wal_->Commit(3, wal::DurabilityClass::kGroup);
        EXPECT_TRUE(low.ok());
        EXPECT_TRUE(store_->StampPageLsn(id, low.value()).ok());
        const PageId only[] = {id};
        EXPECT_TRUE(store_->FlushPages(only).ok());
        auto freed = store_->FreePage(id);
        EXPECT_TRUE(freed.ok()) << freed.status().message();
        return id;
    }

    static bool TurnUntil(sched::Scheduler& reactor, const std::function<bool()>& done) {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
        while (!done()) {
            if (std::chrono::steady_clock::now() > deadline) return false;
            reactor.RunOnce();
        }
        return true;
    }

    // One cadence run under `needed`, every page clean at its start (an empty
    // snapshot: the redo start is the begin record). `create` runs once where
    // the variant says; `after_begin` runs once the begin record is appended,
    // before any step or the publish, in both variants - a creation's first
    // row above the begin record. Asserts the cells' premise: a walk
    // creation's records below the redo start, an after-begin one's above it.
    void RunFilteredRun(const std::function<void()>& create,
                        const std::function<void()>& after_begin,
                        wal::CheckpointAnchorRecord* out) {
        ASSERT_TRUE(store_->Sync().ok());
        wal::InMemoryCheckpointAnchor anchor;
        wal::Checkpointer c(*wal_, *target_, txns_, anchor,
                            wal::CheckpointerConfig{.pages_per_step = 4});
        bool created = false;
        wal::Lsn before = wal::kNoLsn;
        wal::Lsn after = wal::kNoLsn;
        const auto make = [&] {
            created = true;
            before = wal_->appended_lsn();
            create();
            after = wal_->appended_lsn();
        };
        if (when() == When::kInTheWalk) {
            store_->SetAfterDirtyTableChunkForTest([&](std::size_t) {
                if (!created && c.stats().started == 0) make();
            });
        }
        c.SubmitRun(reactor_, nullptr, 0);
        const bool started = TurnUntil(reactor_, [&] { return c.stats().started == 1; });
        store_->SetAfterDirtyTableChunkForTest(nullptr);
        ASSERT_TRUE(started);
        ASSERT_TRUE(c.run_in_flight());
        ASSERT_EQ(anchor.publishes(), 0u) << "the cell's premise: no publish before after_begin";
        if (when() == When::kAfterTheBegin) make();
        ASSERT_TRUE(created) << "the start's walk visited no chunk";
        ASSERT_NO_FATAL_FAILURE(after_begin());
        ASSERT_EQ(anchor.publishes(), 0u) << "the cell's premise: no publish before after_begin";
        ASSERT_TRUE(TurnUntil(reactor_, [&] { return !c.run_in_flight(); }));
        ASSERT_EQ(anchor.publishes(), 1u);
        *out = anchor.anchor();
        ASSERT_EQ(out->redo_start_lsn, out->checkpoint_lsn) << "the cell's premise: an empty snapshot";
        if (when() == When::kInTheWalk) {
            ASSERT_LE(after, out->redo_start_lsn) << "the cell's premise: the creation below the redo start";
        } else {
            ASSERT_GT(before, out->redo_start_lsn) << "the cell's premise: the creation in the replay";
        }
    }

    // The crash after the anchor, and the mount: what was appended is made
    // durable (a later strict commit), the store's frames are dropped
    // unwritten, and the store reopened over the device is replayed from the
    // anchor's redo start.
    StatusOr<std::unique_ptr<DevicePageStore>> CrashAndMount(const wal::CheckpointAnchorRecord& a) {
        auto tail = wal_->Commit(9, wal::DurabilityClass::kStrict);
        if (!tail.ok()) return tail.status();
        target_.reset();
        store_->data_sync().Stop();
        store_.reset();
        auto store = DevicePageStore::Open(*memory_, FrameCapacity{4096}, kFirstNewPageId);
        if (!store.ok()) return store.status();
        auto analysis = wal::Analyze(*log_, 0, wal::AnalysisStart{a.redo_start_lsn, a.durable_lsn});
        if (!analysis.ok()) return analysis.status();
        auto redo = wal::Redo(*log_, 0, *store.value(), analysis.value());
        if (!redo.ok()) return redo.status();
        return std::move(store.value());
    }

    sched::ManualClock clock_{1'000};
    sched::NullIoBackend io_;
    sched::Scheduler reactor_{clock_, io_};
    std::unique_ptr<MemoryPageDevice> memory_;
    std::unique_ptr<DevicePageStore> store_;
    std::unique_ptr<wal::MemoryLogDevice> log_;
    std::unique_ptr<wal::WalManager> wal_;
    std::unique_ptr<PageStoreCheckpointTarget> target_;
    wal::NoActiveTransactions txns_;
};

std::vector<std::byte> MakeTuple(std::uint64_t id, std::size_t filler) {
    auto word = Keystone::Encode(id, 0, 0);
    EXPECT_TRUE(word.ok());
    std::vector<std::byte> out(kKeystoneWordSize + filler, std::byte{0xAB});
    std::uint64_t v = word.ok() ? word.value() : 0;
    for (std::size_t i = 0; i < kKeystoneWordSize; ++i) {
        out[i] = static_cast<std::byte>(v & 0xFF);
        v >>= 8;
    }
    return out;
}

// ---- A PAGE_INIT site that stamps its creation: the undo log ------------------

using UndoPageCrashTest = CheckpointPublishCrashTest;

// `UndoLog::TailFor`'s fresh arm: the page formatted, its PAGE_INIT logged and
// stamped, then the UNDO_WRITE. The record must read back after the mount
// through a replayed or a written page (census C5: redo's undo page matches
// the live one in `page_lsn` only, and `Read` is what a loser's rollback
// reads).
TEST_P(UndoPageCrashTest, TheUndoPageCreatedInTheRunReadsBackAfterTheMount) {
    const PageId reused_id = reused() ? FreedIdWithOldBytes() : kInvalidPageId;
    txn::UndoLog undo(*store_, wal_.get());
    const std::vector<std::byte> image(64, kNewMarker);
    const auto fields = [&](std::uint64_t prior_ptr) {
        return txn::UndoRecordFields{.prior_trx_id = 1,
                                     .prior_undo_ptr = prior_ptr,
                                     .target_page_id = kFirstNewPageId,
                                     .target_slot = 0,
                                     .image_len = static_cast<std::uint16_t>(image.size()),
                                     .type = static_cast<std::uint8_t>(txn::UndoRecordType::kOverwrite),
                                     .flags = 0,
                                     .reserved = 0,
                                     .txn_prev_undo_ptr = prior_ptr,
                                     .tuple_key = 5};
    };
    std::uint64_t first = txn::kNoUndoPtr;
    std::uint64_t second = txn::kNoUndoPtr;
    wal::CheckpointAnchorRecord anchor;
    ASSERT_NO_FATAL_FAILURE(RunFilteredRun(
        [&] {
            auto ptr = undo.Append(42, fields(txn::kNoUndoPtr), image);
            ASSERT_TRUE(ptr.ok()) << ptr.status().message();
            first = ptr.value();
        },
        [&] {
            auto ptr = undo.Append(42, fields(first), image);
            ASSERT_TRUE(ptr.ok()) << ptr.status().message();
            second = ptr.value();
        },
        &anchor));
    const PageId page = txn::UndoPtrPageId(first);
    ASSERT_EQ(txn::UndoPtrPageId(second), page) << "the cell's premise: one undo page";
    if (reused()) ASSERT_EQ(page, reused_id) << "the cell's premise: the freed id reused";

    auto mounted = CrashAndMount(anchor);
    ASSERT_TRUE(mounted.ok()) << mounted.status().message();
    {
        // `Read` reads the record at its offset whatever the page is, so on a
        // reused id the old page's class is what tells a lost creation.
        auto bytes = mounted.value()->Get(page);
        ASSERT_TRUE(bytes.ok()) << "the undo page after the mount: " << bytes.status().message();
        EXPECT_EQ(bytes.value().bytes()[kPageTypeOffset], static_cast<std::byte>(PageType::kUndo))
            << "the undo page's creation was lost";
    }
    txn::UndoLog after(*mounted.value());
    for (const std::uint64_t ptr : {first, second}) {
        auto read = after.Read(ptr);
        ASSERT_TRUE(read.ok()) << "undo record at " << ptr << ": " << read.status().message();
        EXPECT_EQ(read.value().image, image);
        EXPECT_EQ(read.value().prior_trx_id, 1u);
    }
}

// ---- A PAGE_INIT site that does not stamp its creation: a heap chain's growth --

using HeapChainGrowthCrashTest = CheckpointPublishCrashTest;

// `heap::ChainInsert` grows the chain and `exec::LogChainInsert` logs the new
// page's PAGE_INIT unstamped, the old tail's image and the HEAP_INSERT, which
// stamps (census §2 A). A second row lands on the new page above the begin
// record. After the mount the chain is two pages and holds every row.
TEST_P(HeapChainGrowthCrashTest, TheChainsNewPageHoldsItsRowsAfterTheMount) {
    constexpr std::size_t kFiller = 5000;  // one such row a page: the second grows the chain
    PageId head = kInvalidPageId;
    {
        auto made = store_->CreateNew();
        ASSERT_TRUE(made.ok());
        head = made.value().first;
        ASSERT_TRUE(heap::PageView::CreateEmpty(made.value().second.bytes(), 0, kOwnerOid).ok());
        auto init = wal::LogPageInit(wal_.get(), wal::kNoTxnId, head, PageType::kHeap, 0, kOwnerOid);
        ASSERT_TRUE(init.ok());
        ASSERT_TRUE(store_->StampPageLsn(head, init.value()).ok());
    }
    const auto insert = [&](std::uint64_t id, std::size_t filler) -> PageId {
        const auto tuple = MakeTuple(id, filler);
        auto placed = heap::ChainInsert(*store_, head, id, tuple, /*trx_id=*/1, kOwnerOid);
        EXPECT_TRUE(placed.ok()) << placed.status().message();
        if (!placed.ok()) return kInvalidPageId;
        EXPECT_TRUE(exec::LogChainInsert(wal_.get(), *store_, placed.value(), tuple, 1, kOwnerOid).ok());
        return placed.value().page_id;
    };
    ASSERT_EQ(insert(1, kFiller), head);
    const PageId reused_id = reused() ? FreedIdWithOldBytes() : kInvalidPageId;
    PageId grown = kInvalidPageId;
    wal::CheckpointAnchorRecord anchor;
    ASSERT_NO_FATAL_FAILURE(RunFilteredRun([&] { grown = insert(2, kFiller); },
                                       [&] { ASSERT_EQ(insert(3, 16), grown); }, &anchor));
    ASSERT_NE(grown, head) << "the cell's premise: the chain grew";
    if (reused()) ASSERT_EQ(grown, reused_id) << "the cell's premise: the freed id reused";

    auto mounted = CrashAndMount(anchor);
    ASSERT_TRUE(mounted.ok()) << mounted.status().message();
    auto length = heap::WalkChain(*mounted.value(), head);
    ASSERT_TRUE(length.ok()) << length.status().message();
    EXPECT_EQ(length.value().pages, 2u);
    std::vector<std::uint64_t> ids;
    std::vector<PageId> where;
    ASSERT_TRUE(heap::ChainVisit(*mounted.value(), head, PageAccess::kRead,
                                 [&](PageId page, heap::PageView& view,
                                     std::uint16_t slot) -> StatusOr<VisitControl> {
                                     auto t = view.ReadTuple(slot);
                                     if (!t.ok()) return t.status();
                                     auto id = KeystoneIdOfPayload(t.value().payload);
                                     if (!id.ok()) return id.status();
                                     ids.push_back(id.value());
                                     where.push_back(page);
                                     return VisitControl::kContinue;
                                 })
                    .ok());
    EXPECT_EQ(ids, (std::vector<std::uint64_t>{1, 2, 3}));
    EXPECT_EQ(where, (std::vector<PageId>{head, grown, grown}));
    auto page = mounted.value()->Get(grown);
    ASSERT_TRUE(page.ok());
    EXPECT_NE(page.value().bytes()[kMarkerOffset], kOldMarker) << "a row laid over the id's old bytes";
}

// ---- A page created by a whole-page record: a split's page list ---------------

using SplitRecordCrashTest = CheckpointPublishCrashTest;

// A heap relation's growth and a btree split create their page under a
// BTREE_SPLIT (or its packed kind) that carries it whole, and
// `AppendPageList` stamps it (census §2 B). After the mount the page is the
// record's image.
TEST_P(SplitRecordCrashTest, TheSplitsNewPageIsItsImageAfterTheMount) {
    const PageId reused_id = reused() ? FreedIdWithOldBytes() : kInvalidPageId;
    PageId created = kInvalidPageId;
    wal::CheckpointAnchorRecord anchor;
    ASSERT_NO_FATAL_FAILURE(RunFilteredRun(
        [&] {
            auto made = store_->CreateNew();
            ASSERT_TRUE(made.ok());
            created = made.value().first;
            ASSERT_TRUE(heap::PageView::CreateEmptyAs(made.value().second.bytes(), 1, PageType::kHeap,
                                                      kOwnerOid)
                            .ok());
            made.value().second.bytes()[kMarkerOffset] = kNewMarker;
            const PageId pages[] = {created};
            ASSERT_TRUE(LogBtreeSplit(wal_.get(), *store_, wal::kNoTxnId, pages,
                                      std::span<const PageRef>(&made.value().second, 1))
                            .ok());
        },
        [&] {
            // A row's stamp above the begin record (no record of the page:
            // the cell reads the creation's image).
            auto high = wal_->Commit(7, wal::DurabilityClass::kGroup);
            ASSERT_TRUE(high.ok());
            ASSERT_TRUE(store_->StampPageLsn(created, high.value()).ok());
        },
        &anchor));
    if (reused()) ASSERT_EQ(created, reused_id) << "the cell's premise: the freed id reused";

    auto mounted = CrashAndMount(anchor);
    ASSERT_TRUE(mounted.ok()) << mounted.status().message();
    auto page = mounted.value()->Get(created);
    ASSERT_TRUE(page.ok()) << "the split's page after the mount: " << page.status().message();
    EXPECT_EQ(page.value().bytes()[kPageTypeOffset], static_cast<std::byte>(PageType::kHeap));
    EXPECT_EQ(page.value().bytes()[kMarkerOffset], kNewMarker);
}

// ---- A page of an unlogged class: still written (the order's R2) -------------

using UnloggedPageCrashTest = CheckpointPublishCrashTest;

// A Waystone entry page is created and filled with no record, so its recLSN
// is 0 for life and the publish writes it before the maps that name it; no
// replay can rebuild it. The page is on the device after the mount.
TEST_P(UnloggedPageCrashTest, AWaystonePageCreatedInTheRunIsOnTheDeviceAfterTheMount) {
    const PageId reused_id = reused() ? FreedIdWithOldBytes() : kInvalidPageId;
    PageId created = kInvalidPageId;
    wal::CheckpointAnchorRecord anchor;
    ASSERT_NO_FATAL_FAILURE(RunFilteredRun(
        [&] {
            auto made = store_->CreateNew();
            ASSERT_TRUE(made.ok());
            created = made.value().first;
            FormatPage(made.value().second.bytes(), PageType::kWaystone);
        },
        [&] {
            auto page = store_->Get(created);
            ASSERT_TRUE(page.ok());
            page.value().bytes()[kMarkerOffset] = kNewMarker;
        },
        &anchor));
    if (reused()) ASSERT_EQ(created, reused_id) << "the cell's premise: the freed id reused";
    {
        const auto dirty = store_->DirtyPageIds();
        EXPECT_EQ(std::count(dirty.begin(), dirty.end(), created), 0)
            << "the publish left an unlogged page the maps name";
    }

    auto mounted = CrashAndMount(anchor);
    ASSERT_TRUE(mounted.ok()) << mounted.status().message();
    auto page = mounted.value()->Get(created);
    ASSERT_TRUE(page.ok()) << "the Waystone page after the mount: " << page.status().message();
    EXPECT_EQ(page.value().bytes()[kPageTypeOffset], static_cast<std::byte>(PageType::kWaystone));
    EXPECT_EQ(page.value().bytes()[kMarkerOffset], kNewMarker);
}

// ---- The census's C4: a copy of the zeroed frame before its creator formats it --

using ZeroedCopyCrashTest = CheckpointPublishCrashTest;

// `CreatePinned` admits a writeback copy of a just-created, still-zeroed frame
// before the creator's exclusive grant (`device_page_store.cpp`, the comment
// above its `AcquirePageLatch`). Modelled here by the unpinned create, a
// writeback of the frame, then the creator's fetch: it formats, logs its
// PAGE_INIT unstamped (`CREATE TABLE`'s roots, census §2 A), and the page's
// first row is stamped above the begin record. Today the landed copy clears
// `never_landed`, the frame's recLSN is the row's, the publish leaves it, and
// the device holds the zeroed copy while the PAGE_INIT of a creation in the
// walk is below the redo start (KG-534, amended). Expected red until S2 (the
// census's C4: a copy clears the mark only when it carries a `page_lsn`);
// instantiated disabled below until then.
TEST_P(ZeroedCopyCrashTest, ACopyOfTheZeroedFrameDoesNotLeaveTheCreationToNoOne) {
    const PageId reused_id = reused() ? FreedIdWithOldBytes() : kInvalidPageId;
    PageId created = kInvalidPageId;
    wal::CheckpointAnchorRecord anchor;
    ASSERT_NO_FATAL_FAILURE(RunFilteredRun(
        [&] {
            auto raw = store_->CreateNewUnpinned();
            ASSERT_TRUE(raw.ok());
            created = raw.value().first;
            const PageId only[] = {created};
            auto copied = store_->WriteBackPages(only, nullptr);
            ASSERT_TRUE(copied.ok()) << copied.status().message();
            ASSERT_EQ(copied.value(), 1u) << "the cell's premise: the zeroed frame was copied";
            auto page = store_->Get(created);
            ASSERT_TRUE(page.ok());
            ASSERT_TRUE(heap::PageView::CreateEmpty(page.value().bytes(), 0, kOwnerOid).ok());
            auto init = wal::LogPageInit(wal_.get(), wal::kNoTxnId, created, PageType::kHeap, 0,
                                         kOwnerOid);
            ASSERT_TRUE(init.ok());
        },
        [&] {
            auto high = wal_->Commit(7, wal::DurabilityClass::kGroup);
            ASSERT_TRUE(high.ok());
            ASSERT_TRUE(store_->StampPageLsn(created, high.value()).ok());
        },
        &anchor));
    if (reused()) ASSERT_EQ(created, reused_id) << "the cell's premise: the freed id reused";

    auto mounted = CrashAndMount(anchor);
    ASSERT_TRUE(mounted.ok()) << mounted.status().message();
    auto page = mounted.value()->Get(created);
    ASSERT_TRUE(page.ok()) << "the created page after the mount: " << page.status().message();
    EXPECT_EQ(page.value().bytes()[kPageTypeOffset], static_cast<std::byte>(PageType::kHeap))
        << "the anchor stands over a page whose creation is on no device and below its redo start";
    EXPECT_NE(page.value().bytes()[kMarkerOffset], kOldMarker);
}

const auto kVariants = ::testing::Combine(::testing::Bool(),
                                          ::testing::Values(When::kInTheWalk, When::kAfterTheBegin));
INSTANTIATE_TEST_SUITE_P(Kg534, UndoPageCrashTest, kVariants, VariantName);
INSTANTIATE_TEST_SUITE_P(Kg534, HeapChainGrowthCrashTest, kVariants, VariantName);
INSTANTIATE_TEST_SUITE_P(Kg534, SplitRecordCrashTest, kVariants, VariantName);
INSTANTIATE_TEST_SUITE_P(Kg534, UnloggedPageCrashTest, kVariants, VariantName);
// Disabled until S2 builds the census's C4: its two walk variants are red on
// `2a966a511`'s code (read at S1, the order's Stage log). S2 enables it.
INSTANTIATE_TEST_SUITE_P(Kg534, ZeroedCopyCrashTest, kVariants, VariantName);

}  // namespace
}  // namespace kds::storage
