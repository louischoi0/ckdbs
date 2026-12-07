#pragma once

#include <algorithm>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "kds/base/status.hpp"
#include "kds/storage/insert_placement.hpp"
#include "kds/storage/page_store.hpp"
#include "kds/wal/log_page_init.hpp"
#include "kds/wal/manager.hpp"
#include "kds/wal/payload.hpp"
#include "kds/wal/record.hpp"
#include "kds/wal/stream.hpp"

// The FULL_PAGE_IMAGE writer of the paths that image a page they changed (an
// index build's tree, a chain's link edit, a Bound Cabin's old tail):
// append the image, then stamp the page. One function so the stamp cannot
// be lost from a hand-copied block - redo gates on `page_lsn`, so an
// unstamped image replays a record whose effect the page already holds.
// The write fetch's owed image (DB, `wal.md` §10) is the store's own
// (`DevicePageStore::LogOwedImage`), which appends and stamps the same way
// through the gate's `LogPageImage`.
//
// Lives in storage rather than wal because the WAL layer owns no
// PageStore by design (wal.md: segments are not pages); storage already
// depends on the WAL through the write gate.

namespace kds::storage {

inline Status LogFullPageImage(wal::WalManager* wal, PageStore& store, std::uint64_t txn_id,
                               PageId page_id) {
    if (wal == nullptr) return Status::OK();

    auto bytes = store.Get(page_id);
    if (!bytes.ok()) return bytes.status();
    // The payload is the page itself (`payload.hpp`: no prefix), so the
    // held bytes are appended as they stand.
    static_assert(wal::kFullPageImagePayloadSize == kPageSize);
    auto fpi = wal->Append(wal::RecordSpec{wal::RecordType::kFullPageImage, txn_id, page_id},
                           bytes.value().bytes());
    if (!fpi.ok()) return fpi.status();
    return store.StampWholePage(page_id, fpi.value());
}

// **A page's creation, logged and stamped** (WAL-AF-002-S2): the
// `PAGE_INIT` appended and its page stamped whole with the record's LSN,
// before anything that can suspend. The stamp is what lets a publish under
// `checkpoint_publish = needed` leave a page created after its run's begin
// record (the anchor replays the `PAGE_INIT`), and what puts the created
// page under the write-ahead gate. The caller has formatted the page as
// redo's `ApplyPageInit` does. A null `wal` logs and stamps nothing.
inline Status LogCreatedPage(wal::WalManager* wal, PageStore& store, std::uint64_t txn_id,
                             PageId page_id, PageType type, std::uint64_t min_key,
                             std::uint64_t owner_oid) {
    auto rec = wal::LogPageInit(wal, txn_id, page_id, type, min_key, owner_oid);
    if (!rec.ok()) return rec.status();
    if (rec.value() == wal::kNoLsn) return Status::OK();
    return store.StampWholePage(page_id, rec.value());
}

// **A B+ tree split, as one record** (BTREE_SPLIT, BD-R12): every page a
// split wrote imaged into a single record whose envelope names the first,
// and every page stamped with its LSN. One record is what makes the split
// replay whole or not at all - its CRC ends the log before a torn one -
// where a run of FULL_PAGE_IMAGEs could end between the parent and the
// link (BD-S1's `SortedLeafCrashTest.ALogCutInsideAnAppendSplit...`). The
// caller holds every page another writer could reach - the leaf and the
// parents it secured, `held` - so the images are the split as it finished.
//
// **No page is pinned twice.** A held page, and the anchor below, is imaged
// through the caller's hold; a page the split created, which nothing reaches
// but through a held one, is fetched, copied and unpinned before the next, so
// imaging adds at most one pin to the split's own and a deep split stays
// within the pool's per-pinner ceiling (`kPinCeiling`). Unpinned, a created
// page can be written back and evicted before its stamp; its disk copy is
// then this record's image, which redo replays over a lower `page_lsn`, so
// its stamp finding no frame is not a failure.
//
// **A split that grew a root passes the relation's anchor page too**, its
// root slot already moved and still held by the caller
// (`Catalog::StageAnchorRoot`): the root a mount reads is then replayed with
// the split or not at all, and never names a root the log did not keep or
// misses one it did. Used by the clustered tree and a secondary index alike.
//
// **The record fits the stream whole** (BD-R12's size rule): a split writes
// at most `kMaxStructuralChanges` pages (`index::kMaxIndexChanges` for an
// index, asserted where it is logged), one more for the anchor, and that is
// `wal::kMaxBtreeSplitPages`, which every stream's ring and segment floors
// hold (`stream.hpp`) - so the append is never refused for its size after
// the pages changed.
static_assert(kMaxStructuralChanges + 1 <= wal::kMaxBtreeSplitPages);

// The page list both records carry, encoded packed where a page packs, as
// `kind` - or, where `kind` is not given, as kind 37 where any page packed
// and kind 30 where none did - appended and every page stamped whole. A
// copied page written back and evicted before its stamp is answered OK by
// the store (`DevicePageStore::StampWholePage`): its disk copy is the
// record's image.
inline StatusOr<wal::Lsn> AppendPageList(wal::WalManager* wal, PageStore& store,
                                         std::uint64_t txn_id, PageId envelope,
                                         std::span<const wal::BtreeSplitImage> images,
                                         std::optional<wal::RecordType> kind) {
    std::vector<std::byte> payload(wal::BtreeSplitSize(images.size()));
    auto size = wal::EncodePackedBtreeSplit(payload, images);
    if (!size.ok()) return size.status();
    const wal::RecordType chosen =
        kind.value_or(size.value() < payload.size() ? wal::RecordType::kPackedBtreeSplit
                                                    : wal::RecordType::kBtreeSplit);
    auto rec = wal->Append(wal::RecordSpec{chosen, txn_id, envelope},
                           std::span<const std::byte>(payload).first(size.value()));
    if (!rec.ok()) return rec.status();
    for (const wal::BtreeSplitImage& image : images) {
        if (Status s = store.StampWholePage(image.page_id, rec.value()); !s.ok()) return s;
    }
    return rec.value();
}

inline Status LogBtreeSplit(wal::WalManager* wal, PageStore& store, std::uint64_t txn_id,
                            std::span<const PageId> pages, std::span<const PageRef> held,
                            const PageRef* anchor = nullptr) {
    if (wal == nullptr) return Status::OK();
    if (pages.empty()) return Status::InvalidArgument("a BTREE_SPLIT names at least one page");

    std::vector<std::vector<std::byte>> created;
    std::vector<wal::BtreeSplitImage> images;
    created.reserve(pages.size());
    images.reserve(pages.size() + 1);
    for (const PageId page_id : pages) {
        const auto hold = std::ranges::find(held, page_id, &PageRef::page_id);
        if (hold != held.end()) {
            images.push_back({page_id, hold->bytes()});
            continue;
        }
        auto page = store.GetForRead(page_id);
        if (!page.ok()) return page.status();
        const auto bytes = page.value().bytes();
        created.emplace_back(bytes.begin(), bytes.end());
        images.push_back({page_id, created.back()});
    }
    if (anchor != nullptr) images.push_back({anchor->page_id(), anchor->bytes()});
    // **Packed where a page packs** (FY, `wal.md` §10): one
    // PACKED_BTREE_SPLIT carrying each page as the write fetch's packed image
    // would, verbatim where it does not shrink. A split no page of which
    // packs encodes to kind 30's payload byte for byte and is logged as
    // kind 30 (`payload.hpp`). Either is one record, so BD-R12 stands, and
    // neither is longer than kind 30's, so the stream's floors hold it.
    auto rec = AppendPageList(wal, store, txn_id, pages.front(), images, std::nullopt);
    return rec.ok() ? Status::OK() : rec.status();
}

// **An emptied leaf's unlink, as one record** (BTREE_UNLINK, kind 44;
// BTREE-AB-001 F3, `wal.md` §5.2): the left sibling, the leaf and the
// parent, every one held exclusive by the caller (`btree::BtreeUnlinkLeaf`),
// imaged into PACKED_BTREE_SPLIT's page list whatever packs, at `kNoTxnId`,
// the envelope naming the leaf; each page stamped with the record's LSN.
// Answers the LSN. Three pages are within `wal::kMaxBtreeSplitPages`, so the
// append is never refused for its size after the pages changed.
inline StatusOr<wal::Lsn> LogBtreeUnlink(wal::WalManager* wal, PageStore& store,
                                         std::span<const PageRef> held, PageId leaf) {
    static_assert(3 <= wal::kMaxBtreeSplitPages);
    if (wal == nullptr) return wal::Lsn{0};
    std::vector<wal::BtreeSplitImage> images;
    images.reserve(held.size());
    for (const PageRef& page : held) images.push_back({page.page_id(), page.bytes()});
    return AppendPageList(wal, store, wal::kNoTxnId, leaf, images, wal::RecordType::kBtreeUnlink);
}

}  // namespace kds::storage
