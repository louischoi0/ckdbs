#include "kds/storage/varheap.hpp"

#include <algorithm>
#include <cstring>
#include <string>

#include "kds/base/cycle_guard.hpp"
#include "kds/storage/varheap_reuse.hpp"

// rules.md #2: all access to on-disk page bytes goes through field-wise
// memcpy helpers; reinterpret_cast of struct types onto page buffers is
// forbidden. Every read/write below copies one field at a time through an
// explicit byte offset, never the mirror structs directly - the same
// discipline heap_page.cpp follows.

namespace kds::varheap {

namespace {

// ChainAppend's and ChainLength's walks are bounded by `CycleGuard<PageId>`
// (`base/cycle_guard.hpp`, the audit's G2): a var-heap chain grows only at
// its tail and never relinks a page, so no legal walk revisits one.

Status CycleRefusal(PageId root) {
    return Status::Corruption("var-heap chain from page " + std::to_string(root) +
                              " revisits a page; its links form a cycle");
}

std::size_t SlotOffset(std::uint16_t idx) {
    return kVarHeapHeaderOffset + kHeaderSize + static_cast<std::size_t>(idx) * kSlotOnDiskSize;
}

VarHeapPageHeaderFields ReadHeader(std::span<const std::byte, kPageSize> page) {
    VarHeapPageHeaderFields h{};
    const std::byte* base = page.data() + kVarHeapHeaderOffset;
    std::memcpy(&h.flags, base + kHeaderFlagsOffset, sizeof(h.flags));
    std::memcpy(&h.nr_slots, base + kHeaderNrSlotsOffset, sizeof(h.nr_slots));
    std::memcpy(&h.lower, base + kHeaderLowerOffset, sizeof(h.lower));
    std::memcpy(&h.upper, base + kHeaderUpperOffset, sizeof(h.upper));
    return h;
}

void WriteHeader(std::span<std::byte, kPageSize> page, const VarHeapPageHeaderFields& h) {
    std::byte* base = page.data() + kVarHeapHeaderOffset;
    std::memcpy(base + kHeaderFlagsOffset, &h.flags, sizeof(h.flags));
    std::memcpy(base + kHeaderNrSlotsOffset, &h.nr_slots, sizeof(h.nr_slots));
    std::memcpy(base + kHeaderLowerOffset, &h.lower, sizeof(h.lower));
    std::memcpy(base + kHeaderUpperOffset, &h.upper, sizeof(h.upper));
}

VarHeapSlotFields ReadSlot(std::span<const std::byte, kPageSize> page, std::uint16_t idx) {
    VarHeapSlotFields s{};
    const std::byte* p = page.data() + SlotOffset(idx);
    std::memcpy(&s.offset, p + kSlotOffsetOffset, sizeof(s.offset));
    std::memcpy(&s.length, p + kSlotLengthOffset, sizeof(s.length));
    return s;
}

void WriteSlot(std::span<std::byte, kPageSize> page, std::uint16_t idx,
               const VarHeapSlotFields& s) {
    std::byte* p = page.data() + SlotOffset(idx);
    std::memcpy(p + kSlotOffsetOffset, &s.offset, sizeof(s.offset));
    std::memcpy(p + kSlotLengthOffset, &s.length, sizeof(s.length));
}

// A span of exactly one page, from a store that hands out one of the same
// size. Spelled out once because every entry point below needs it.
std::span<std::byte, kPageSize> Fixed(std::span<std::byte, kPageSize> page) { return page; }

}  // namespace

Status FormatPage(std::span<std::byte, kPageSize> page, std::uint64_t owner_oid) {
    // Zeroes the page and writes the common header: page_type kVarHeap,
    // page_lsn 0, checksum 0 (stamped at flush time, page.md section 8).
    storage::FormatPage(page, PageType::kVarHeap, /*flags=*/0, owner_oid);

    VarHeapPageHeaderFields h{};
    h.flags = kHeaderFlagInitialized;
    h.nr_slots = 0;
    h.lower = static_cast<std::uint16_t>(kVarHeapHeaderOffset + kHeaderSize);
    // Stops short of kPageSize by sizeof(PageId): that tail is permanently
    // reserved for the chain link and never counted as free space.
    h.upper = static_cast<std::uint16_t>(kNextPageIdOffset);
    WriteHeader(page, h);

    // kInvalidPageId, not 0: 0 is a real page (the superblock).
    const PageId none = kInvalidPageId;
    std::memcpy(page.data() + kNextPageIdOffset, &none, sizeof(none));
    return Status::OK();
}

std::uint16_t PageSlotCount(std::span<const std::byte, kPageSize> page) {
    return ReadHeader(page).nr_slots;
}

PageId PageNextPageId(std::span<const std::byte, kPageSize> page) {
    PageId id;
    std::memcpy(&id, page.data() + kNextPageIdOffset, sizeof(id));
    return id;
}

StatusOr<std::uint16_t> PageAppend(std::span<std::byte, kPageSize> page,
                                    std::span<const std::byte> value) {
    if (value.size() > kMaxValueSize) {
        return Status::NotImplemented("var-heap value of " + std::to_string(value.size()) +
                                    " bytes exceeds the " + std::to_string(kMaxValueSize) +
                                    " one slot can hold; a longer value is a chain of chunks");
    }

    VarHeapPageHeaderFields h = ReadHeader(page);
    const std::size_t needed = kSlotOnDiskSize + value.size();
    const std::size_t avail = h.upper > h.lower ? (h.upper - h.lower) : 0;
    if (avail < needed) {
        return Status::OutOfSpace("var-heap page has no room for this value");
    }

    const auto new_upper = static_cast<std::uint16_t>(h.upper - value.size());
    const std::uint16_t slot = h.nr_slots;

    if (!value.empty()) {
        std::memcpy(page.data() + new_upper, value.data(), value.size());
    }
    WriteSlot(page, slot, VarHeapSlotFields{new_upper, static_cast<std::uint16_t>(value.size())});

    h.nr_slots = static_cast<std::uint16_t>(h.nr_slots + 1);
    h.lower = static_cast<std::uint16_t>(h.lower + kSlotOnDiskSize);
    h.upper = new_upper;
    WriteHeader(page, h);
    return slot;
}

Status PageWriteAt(std::span<std::byte, kPageSize> page, std::uint16_t slot,
                   std::span<const std::byte> value) {
    if (value.size() > kMaxValueSize) {
        return Status::NotImplemented("var-heap value of " + std::to_string(value.size()) +
                                    " bytes exceeds the " + std::to_string(kMaxValueSize) +
                                    " a page can hold");
    }
    // The same guard `PageRelease` carries, and for the same reason: a heap
    // page holds `nr_slots` at the body offset this file reads, so a
    // mis-addressed redo would pass every bound below and write a value
    // into a heap page's header. Redo's input is a log record, which a
    // crash can leave naming whatever it likes.
    if (storage::RawPageType(page) != static_cast<std::uint8_t>(PageType::kVarHeap)) {
        return Status::Corruption("var-heap write names page type " +
                                  std::to_string(storage::RawPageType(page)) +
                                  ", not a kVarHeap page; this record is not this page's");
    }

    VarHeapPageHeaderFields h = ReadHeader(page);

    if (slot > h.nr_slots) {
        return Status::Corruption("redo names var-heap slot " + std::to_string(slot) +
                                  " on a page holding " + std::to_string(h.nr_slots) +
                                  "; slots are dense, so this record is not this page's");
    }

    // Re-application. A var-heap value is immutable per version (invariant
    // 14), so the only legal second write is the same bytes - which makes
    // this a verified no-op rather than a rewrite.
    if (slot < h.nr_slots) {
        auto existing = PageRead(page, slot);
        // **Already released**, which is a no-op: the value this record
        // would restore is one a later record killed.
        //
        // Reachable only through a release whose `StampPageLsn` failed
        // after the tombstone went in (otherwise the page's LSN would be past
        // the append's). `[quiet-wrong]` **It is why a page is set back by an
        // image** (SB4), and why a slot filled again has a record of its own
        // (VARHEAP_REFILL): an append replayed onto the released slot it
        // reused would be dropped here with no error.
        if (existing.status().code() == StatusCode::kNotFound) return Status::OK();
        if (!existing.ok()) {
            return existing.status();
        }
        if (existing.value().size() != value.size()) {
            return Status::Corruption("redo would change var-heap slot " + std::to_string(slot) +
                                      " from " + std::to_string(existing.value().size()) +
                                      " bytes to " + std::to_string(value.size()) +
                                      "; values are immutable per version");
        }
        return Status::OK();
    }

    // Append: slot == nr_slots, checked above, which is the slot PageAppend
    // takes - one writer of the slot layout, live and replayed.
    auto placed = PageAppend(page, value);
    return placed.ok() ? Status::OK() : placed.status();
}

StatusOr<std::span<const std::byte>> PageRead(std::span<const std::byte, kPageSize> page,
                                               std::uint16_t slot) {
    VarHeapPageHeaderFields h = ReadHeader(page);
    if (slot >= h.nr_slots) {
        return Status::Corruption("var-heap slot " + std::to_string(slot) +
                                   " is out of range (page holds " + std::to_string(h.nr_slots) +
                                   ")");
    }

    VarHeapSlotFields s = ReadSlot(page, slot);
    // Released, and that is **NotFound rather than Corruption** - the one
    // distinction this whole status choice exists for. Under the lifetime
    // model no live traversal can reach a tombstone: a slot is released only
    // when the version owning it is dead, and a dead version is unreachable
    // by every live and future read. So arriving here is not damage, and a
    // checker walking a delete-marked row must be able to say "released, as
    // expected" instead of reporting a corruption it invented.
    if (s.offset == kReleasedSlotOffset) {
        return Status::NotFound("var-heap slot " + std::to_string(slot) +
                                 " was released; its value is dead");
    }
    // Never size a read from an extent the page disagrees with. A value is
    // committed data, so a slot pointing outside the page is corruption to
    // report, not a range to clamp.
    if (s.offset < h.upper || static_cast<std::size_t>(s.offset) + s.length > kNextPageIdOffset) {
        return Status::Corruption("var-heap slot " + std::to_string(slot) + " has extent [" +
                                   std::to_string(s.offset) + ", +" + std::to_string(s.length) +
                                   ") outside the page's value area");
    }
    return page.subspan(s.offset, s.length);
}

Status PageRelease(std::span<std::byte, kPageSize> page, std::uint16_t slot) {
    // **The page must be the record's** (redo's ANCHOR_UPDATE arm's stance,
    // src/wal/redo.cpp): a record that is not this page's is refused, never
    // applied. Not defensive politeness - a heap page carries `nr_slots` at
    // the *same* body offset this file reads (heap_page.hpp
    // kHeaderNrSlotsOffset == 2), so a mis-addressed release passes the
    // bound below and writes two zero bytes over `min_key` or a slot
    // pointer, breaking invariant 2 silently. The input is untrusted where
    // it matters most: `RecoveryUndo::Compensate` takes `target_page_id`
    // off an undo page a crash may have torn, and every other undo type is
    // saved from that by the tuple key identity check this one skips.
    if (storage::RawPageType(page) != static_cast<std::uint8_t>(PageType::kVarHeap)) {
        return Status::Corruption("var-heap release names page type " +
                                  std::to_string(storage::RawPageType(page)) +
                                  ", not a kVarHeap page; this record is not this page's");
    }

    VarHeapPageHeaderFields h = ReadHeader(page);
    if (slot >= h.nr_slots) {
        // A record naming a slot this page does not have is not this page's
        // record - the same reading PageWriteAt gives, and the same refusal.
        return Status::Corruption("var-heap release names slot " + std::to_string(slot) +
                                  " on a page holding " + std::to_string(h.nr_slots) +
                                  "; slots are dense, so this record is not this page's");
    }

    VarHeapSlotFields s = ReadSlot(page, slot);
    // Already released: silently OK, because a crash-restarted rollback
    // replays this and a compensation that failed the second time would
    // turn a recoverable crash into a refused mount.
    if (s.offset == kReleasedSlotOffset) return Status::OK();

    // The slot dies; the bytes do not move and are not overwritten.
    s.offset = kReleasedSlotOffset;
    WriteSlot(page, slot, s);
    return Status::OK();
}

std::uint16_t PageSlotLength(std::span<const std::byte, kPageSize> page, std::uint16_t slot) {
    return ReadSlot(page, slot).length;
}

Status PageRefill(std::span<std::byte, kPageSize> page, std::uint16_t slot,
                  std::span<const std::byte> value, bool superseded) {
    const auto refuse = [slot](const std::string& why) {
        return Status::Corruption("var-heap slot " + std::to_string(slot) +
                                  " cannot be filled again: " + why);
    };
    if (storage::RawPageType(page) != static_cast<std::uint8_t>(PageType::kVarHeap)) {
        return refuse("its page is of type " + std::to_string(storage::RawPageType(page)));
    }
    const VarHeapPageHeaderFields h = ReadHeader(page);
    if (slot >= h.nr_slots) {
        return refuse("the page holds " + std::to_string(h.nr_slots) + " slots");
    }
    const VarHeapSlotFields s = ReadSlot(page, slot);
    if ((s.offset != kReleasedSlotOffset) != superseded) {
        return refuse(superseded ? "it holds no value to replace" : "it holds a value");
    }
    if (s.length != value.size()) {
        return refuse("it held " + std::to_string(s.length) + " bytes, not " +
                      std::to_string(value.size()));
    }
    // Where PageAppend laid it. Each live slot on the way says so too, and one
    // that does not means the sum names another value's bytes.
    std::size_t offset = kNextPageIdOffset;
    for (std::uint16_t i = 0; i <= slot; ++i) {
        const VarHeapSlotFields at = ReadSlot(page, i);
        if (offset < std::size_t{h.upper} + at.length) return refuse("the lengths up to it overrun the page");
        offset -= at.length;
        if (at.offset != kReleasedSlotOffset && at.offset != offset) {
            return refuse("slot " + std::to_string(i) + " lies at " + std::to_string(at.offset) +
                          ", not at " + std::to_string(offset));
        }
    }
    if (!value.empty()) std::memcpy(page.data() + offset, value.data(), value.size());
    WriteSlot(page, slot, VarHeapSlotFields{static_cast<std::uint16_t>(offset), s.length});
    return Status::OK();
}

std::uint16_t PageLiveSlots(std::span<const std::byte, kPageSize> page) {
    VarHeapPageHeaderFields h = ReadHeader(page);
    std::uint16_t live = 0;
    for (std::uint16_t i = 0; i < h.nr_slots; ++i) {
        if (ReadSlot(page, i).offset != kReleasedSlotOffset) ++live;
    }
    return live;
}

bool PageReusable(std::span<const std::byte, kPageSize> page, std::uint64_t owner_oid) {
    if (storage::RawPageType(page) != static_cast<std::uint8_t>(PageType::kVarHeap) ||
        storage::GetOwnerOid(page) != owner_oid || PageNextPageId(page) == kInvalidPageId) {
        return false;
    }
    // Newest first: releases come about in the order of the appends, so a page
    // still in use answers at its first slot or two.
    for (std::uint16_t i = ReadHeader(page).nr_slots; i-- > 0;) {
        if (ReadSlot(page, i).offset != kReleasedSlotOffset) return false;
    }
    return true;
}

Status BuildEmptied(std::span<const std::byte, kPageSize> page,
                    std::span<std::byte, kPageSize> out) {
    if (Status s = FormatPage(out, storage::GetOwnerOid(page)); !s.ok()) return s;
    std::memcpy(out.data() + kNextPageIdOffset, page.data() + kNextPageIdOffset, sizeof(PageId));
    return Status::OK();
}

// ---- Chain ---------------------------------------------------------------

StatusOr<PageId> CreateChain(storage::PageStore& store, std::uint64_t owner_oid) {
    auto created = store.CreateNew();
    if (!created.ok()) return created.status();
    auto& [page_id, bytes_ref] = created.value();
    const std::span<std::byte, kPageSize> bytes = bytes_ref.bytes();

    if (Status s = FormatPage(bytes, owner_oid); !s.ok()) return s;
    // A root is born with no hint (BN-R8,
    // `workorder-bn-opt-read-update-path.md`): its id may be a dropped chain's
    // root reused, and that chain's last tail - by now any page of any
    // relation - must never be where this chain's walk starts.
    store.SetVarHeapTailHint(page_id, page_id);
    return page_id;
}

namespace {

// The chain's tail, held exclusive.
struct Tail {
    PageId id;
    storage::PageRef page;
};

StatusOr<Tail> HoldTail(storage::PageStore& store, PageId root, std::uint64_t owner_oid) {
    // Walk to the tail and hold it exclusive **as** the tail. The walk reads
    // shared; the page whose link it finds invalid is then taken exclusive
    // and its link read again under that hold, because another core may
    // have grown the chain past it between the two (the latch has no
    // upgrade, so the shared hold is dropped first). A tail that links on
    // is not the tail: the walk continues from the link - without the
    // re-check a second grower would overwrite the first one's link and
    // leak its page (BB-R7). Bounded so a cycle fails rather than hangs.
    //
    // **The walk starts at the chain's last known tail** (BN-R8): the store
    // remembers the page the last append at this chain's tail landed in, so an
    // append is a page or two rather than a page per page the chain has.
    // Every hint names a page some append found on *this* chain - a root is
    // born with none (`CreateChain`), and a chain loses no page while its
    // relation exists - so the walk forward from it latches only pages the
    // walk from the root would have, and reaches the same tail. The page's
    // type and owner stamp (`page.md` §2a) are checked anyway, as a
    // backstop: anything else sends the walk back to the root.
    PageId tail_id = root;
    bool from_hint = false;
    if (const PageId hint = store.VarHeapTailHint(root); hint != kInvalidPageId && hint != root) {
        tail_id = hint;
        from_hint = true;
    }
    CycleGuard<PageId> guard(tail_id);
    for (;;) {
        PageId next = kInvalidPageId;
        {
            auto bytes = store.GetForRead(tail_id);
            if (from_hint) {
                from_hint = false;
                if (!bytes.ok() ||
                    storage::RawPageType(bytes.value().bytes()) !=
                        static_cast<std::uint8_t>(PageType::kVarHeap) ||
                    storage::GetOwnerOid(bytes.value().bytes()) != owner_oid) {
                    tail_id = root;
                    guard = CycleGuard<PageId>(root);
                    continue;
                }
            }
            if (!bytes.ok()) return bytes.status();
            next = PageNextPageId(bytes.value().bytes());
            // **How a page emptied before the last stop is found again**
            // (`heap-and-tuple.md` §3.4b): no hint outlives a mount, so a
            // chain's first append after one passes every page it has.
            if (PageReuse* const reuse = store.varheap_reuse();
                reuse != nullptr && PageReusable(bytes.value().bytes(), owner_oid)) {
                reuse->Note(owner_oid, tail_id, /*found=*/true);
            }
        }
        if (next == kInvalidPageId) {
            auto held = store.Get(tail_id);
            if (!held.ok()) return held.status();
            next = PageNextPageId(held.value().bytes());
            if (next == kInvalidPageId) {
                return Tail{tail_id, std::move(held.value())};
            }
        }
        if (guard.Revisits(next)) return CycleRefusal(root);
        tail_id = next;
    }
}

// Written only when it moves: every append to a hot relation would otherwise
// store the same word into a line every core reads.
void RememberTail(storage::PageStore& store, PageId root, PageId tail) {
    if (store.VarHeapTailHint(root) != tail) store.SetVarHeapTailHint(root, tail);
}

// `value` into a superseded value's slot handed over, or a released one offered,
// of its length: the page still held, or nothing, for a page set back or the
// tail to take it. **One slot is tried**: each costs a page's fetch, which a no-refuse window counts.
StatusOr<std::optional<ChainAppendResult>> AppendFilling(storage::PageStore& store,
                                                         std::span<const std::byte> value,
                                                         std::uint64_t owner_oid) {
    PageReuse* const reuse = store.varheap_reuse();
    if (reuse == nullptr) return std::optional<ChainAppendResult>{};
    const auto len = static_cast<std::uint16_t>(value.size());
    // A superseded value's slot first: taken, it costs the step no release.
    // It is this append's alone from here, and no look takes it back, for its
    // page is not empty while the old value stands in it.
    if (const std::optional<VarHeapPtr> at = reuse->TakeHanded(owner_oid, len); at.has_value()) {
        auto page = store.Get(at->page_id);
        const bool laid = page.ok() && storage::GetOwnerOid(page.value().bytes()) == owner_oid &&
                          PageRefill(page.value().bytes(), at->slot, value, /*superseded=*/true).ok();
        reuse->EndHanded(len, laid);
        if (laid) {
            return std::optional<ChainAppendResult>{
                ChainAppendResult{*at, kInvalidPageId, kInvalidPageId, SlotUse::kReplaced,
                                  std::move(page.value()), {}}};
        }
        if (page.status().code() == StatusCode::kResourceExhausted) return page.status();
        return std::optional<ChainAppendResult>{};
    }
    const std::optional<VarHeapPtr> at = reuse->ClaimSlot(owner_oid, len);
    if (!at.has_value()) return std::optional<ChainAppendResult>{};
    reuse->CandidateSeam();
    auto page = store.Get(at->page_id);
    if (!page.ok()) {
        // As for a listed page below. The slot is offered no more.
        if (reuse->EndClaim(owner_oid, len, *at)) reuse->CountRefused();
        if (page.status().code() == StatusCode::kResourceExhausted) return page.status();
        return std::optional<ChainAppendResult>{};
    }
    const std::span<std::byte, kPageSize> bytes = page.value().bytes();
    // `[quiet-wrong]` **Asked again under the hold** (SF4): a look that found
    // the page empty since took the claim away under its own hold, and the
    // page may be set back by now, its slots numbered afresh.
    if (!reuse->EndClaim(owner_oid, len, *at)) return std::optional<ChainAppendResult>{};
    if (storage::GetOwnerOid(bytes) != owner_oid || !PageRefill(bytes, at->slot, value).ok()) {
        reuse->CountRefused();
        return std::optional<ChainAppendResult>{};
    }
    return std::optional<ChainAppendResult>{ChainAppendResult{
        *at, kInvalidPageId, kInvalidPageId, SlotUse::kRefilled, std::move(page.value()), {}}};
}

// `value` into a page set back, where one is listed and has room: the page
// still held, or nothing, for the tail to take it. **The loop is short**: a
// turn that goes on took its page off the list as full or found it taken off,
// and the page behind a part-filled one is empty, which every value one slot
// can hold fits.
StatusOr<std::optional<ChainAppendResult>> AppendReused(storage::PageStore& store,
                                                        std::span<const std::byte> value,
                                                        std::uint64_t owner_oid) {
    PageReuse* const reuse = store.varheap_reuse();
    if (reuse == nullptr) return std::optional<ChainAppendResult>{};
    while (const std::optional<PageId> page_id = reuse->Candidate(owner_oid)) {
        reuse->CandidateSeam();
        auto page = store.Get(*page_id);
        if (!page.ok()) {
            // A full pool refuses the append as the tail's fetch would. A page
            // that does not read is offered no more, and fails no write: the
            // tail takes the value. **Not the next listed page**: under a
            // stopped log every one fails, each leaving a frame no writeback
            // can clean, and the pool would run out inside the window.
            if (page.status().code() == StatusCode::kResourceExhausted) return page.status();
            reuse->Unlist(owner_oid, *page_id);
            return std::optional<ChainAppendResult>{};
        }
        const std::span<std::byte, kPageSize> bytes = page.value().bytes();
        // `[quiet-wrong]` **Asked again under the hold** (SB6): the driver
        // takes a page off the list under its own hold before it counts the
        // page empty, so an append that lands here is one it will see.
        if (!reuse->Listed(owner_oid, *page_id)) continue;
        if (storage::RawPageType(bytes) == static_cast<std::uint8_t>(PageType::kVarHeap) &&
            storage::GetOwnerOid(bytes) == owner_oid) {
            auto slot = PageAppend(bytes, value);
            if (slot.ok()) {
                return std::optional<ChainAppendResult>{
                    ChainAppendResult{VarHeapPtr{*page_id, slot.value()}, kInvalidPageId,
                                      kInvalidPageId, SlotUse::kNew,
                                      std::move(page.value()), {}}};
            }
        }
        reuse->Unlist(owner_oid, *page_id);
    }
    return std::optional<ChainAppendResult>{};
}

}  // namespace

Status FindTail(storage::PageStore& store, PageId root, std::uint64_t owner_oid) {
    if (root == kInvalidPageId || store.VarHeapTailHint(root) != kInvalidPageId) {
        return Status::OK();
    }
    auto tail = HoldTail(store, root, owner_oid);
    if (!tail.ok()) return tail.status();
    RememberTail(store, root, tail.value().id);
    return Status::OK();
}

// Peak pins (MG03): 2 - the walk holds one page at a time (each hop's
// shared ref is dropped before the next fetch, and before the tail is
// taken exclusive), and growth holds the old tail and the new page together
// for the link write. A page tried for a released slot, or a reused one, is let
// go before the next is asked.
StatusOr<ChainAppendResult> ChainAppend(storage::PageStore& store, PageId root,
                                        std::span<const std::byte> value,
                                        std::uint64_t owner_oid, bool reuse) {
    if (root == kInvalidPageId) {
        return Status::InvalidArgument(
            "this relation has no var-heap chain; it was created without a spillable column");
    }
    if (value.size() > kMaxValueSize) {
        return Status::NotImplemented("var-heap value of " + std::to_string(value.size()) +
                                    " bytes exceeds the " + std::to_string(kMaxValueSize) +
                                    " one slot can hold; a longer value is a chain of chunks");
    }

    if (reuse) {
        auto filled = AppendFilling(store, value, owner_oid);
        if (!filled.ok()) return filled.status();
        if (filled.value().has_value()) return std::move(*filled.value());
        auto reused = AppendReused(store, value, owner_oid);
        if (!reused.ok()) return reused.status();
        if (reused.value().has_value()) return std::move(*reused.value());
    }

    auto held = HoldTail(store, root, owner_oid);
    if (!held.ok()) return held.status();
    const PageId tail_id = held.value().id;
    storage::PageRef tail = std::move(held.value().page);

    auto slot = PageAppend(Fixed(tail.bytes()), value);
    if (slot.ok()) {
        RememberTail(store, root, tail_id);
        // The common case, and the one that needs no structural record: an
        // existing page took the value, and the append record describes it
        // completely.
        return ChainAppendResult{VarHeapPtr{tail_id, slot.value()}, kInvalidPageId,
                                 kInvalidPageId, SlotUse::kNew, std::move(tail), {}};
    }
    if (slot.status().code() != StatusCode::kOutOfSpace) {
        return slot.status();  // a real failure, not a full page
    }

    // The tail is full: grow. Nothing is moved and no existing value's
    // pointer changes - values are immutable and never relocated, which is
    // the whole point of this class.
    auto created = store.CreateNew();
    if (!created.ok()) return created.status();
    auto& [new_id, new_bytes_ref] = created.value();
    const std::span<std::byte, kPageSize> new_bytes = new_bytes_ref.bytes();
    if (Status s = FormatPage(new_bytes, owner_oid); !s.ok()) return s;

    auto new_slot = PageAppend(Fixed(new_bytes), value);
    if (!new_slot.ok()) {
        // A value no empty page can hold. The allocated page is left
        // unlinked rather than freed - a free needs BF-R4's replay gate -
        // so nothing reaches it: no reclaim walk reaches an unlinked page,
        // so it is a stated leak (`drop-table.md` DT1). Same choice
        // heap_chain.cpp makes.
        return new_slot.status();
    }

    // Linked last, after the value is in the new page: the link is what
    // makes the page reachable, so publishing it earlier would expose an
    // empty page as the tail. Written through the tail's own hold: the
    // frame is pinned, and a pinned frame is never moved or evicted.
    std::memcpy(tail.bytes().data() + kNextPageIdOffset, &new_id, sizeof(new_id));
    store.SetVarHeapTailHint(root, new_id);
    // A tail emptied while it was the tail is noted by no release, and by this
    // link it may be set back (R4).
    if (PageReuse* const reuse_list = store.varheap_reuse();
        reuse_list != nullptr && PageReusable(tail.bytes(), owner_oid)) {
        reuse_list->Note(owner_oid, tail_id);
    }

    // Both halves of the growth reported, because neither is described by the
    // append record the caller is about to write (ChainAppendResult).
    return ChainAppendResult{VarHeapPtr{new_id, new_slot.value()}, new_id, tail_id,
                             SlotUse::kNew, std::move(new_bytes_ref), std::move(tail)};
}

StatusOr<std::span<const std::byte>> Fetch(storage::PageStore& store, VarHeapPtr ptr,
                                           storage::PageRef& pin) {
    if (ptr.page_id == kInvalidPageId) {
        return Status::Corruption("var-heap pointer names the invalid page id");
    }
    auto bytes = store.GetForRead(ptr.page_id);
    if (!bytes.ok()) return bytes.status();

    // The page class is checked rather than assumed: a pointer is only as
    // good as the tuple it came out of, and reading a heap page's bytes as
    // values would silently return garbage where this returns Corruption.
    if (Status s = storage::ValidatePageHeader(bytes.value().bytes(), PageType::kVarHeap); !s.ok()) {
        return s;
    }
    // The returned span points into the frame, so the caller owns the pin
    // for as long as it reads: a second Fetch in the same loop could
    // otherwise evict the first one's page (MG03).
    std::span<std::byte, kPageSize> page = bytes.value().bytes();
    pin = std::move(bytes.value());
    return PageRead(page, ptr.slot);
}

// ---- A value longer than one page ----------------------------------------

namespace {

void PutLink(std::byte* p, std::uint64_t word) {
    for (std::size_t i = 0; i < kChunkLinkSize; ++i) {
        p[i] = static_cast<std::byte>((word >> (8 * i)) & 0xFF);
    }
}

std::uint64_t GetLink(const std::byte* p) {
    std::uint64_t word = 0;
    for (std::size_t i = 0; i < kChunkLinkSize; ++i) {
        word |= static_cast<std::uint64_t>(p[i]) << (8 * i);
    }
    return word;
}

std::string PtrText(VarHeapPtr ptr) {
    return "page " + std::to_string(ptr.page_id) + " slot " + std::to_string(ptr.slot);
}

}  // namespace

void BuildChunk(std::span<const std::byte> value, std::size_t index, VarHeapPtr next,
                std::vector<std::byte>& out) {
    const auto part = value.subspan(index * kChunkBytes);
    const auto bytes = part.first(std::min(part.size(), kChunkBytes));
    out.resize(kChunkLinkSize + bytes.size());
    PutLink(out.data(), EncodePtr(next));
    std::copy(bytes.begin(), bytes.end(), out.begin() + kChunkLinkSize);
}

StatusOr<std::span<const std::byte>> SpillWalk::Next(storage::PageStore& store,
                                                     storage::PageRef& pin) {
    if (len_ > kMaxSpilledSize) {
        return Status::Corruption("the tuple's cell names a spilled value of " +
                                  std::to_string(len_) + " bytes, past the " +
                                  std::to_string(kMaxSpilledSize) + " one may hold");
    }
    auto held = Fetch(store, at_, pin);
    if (!held.ok()) return held.status();
    const std::span<const std::byte> bytes = held.value();

    if (!IsChained(len_)) {
        if (bytes.size() != len_) {
            return Status::Corruption("spilled value is " + std::to_string(bytes.size()) +
                                      " bytes in the var-heap but the tuple's cell says " +
                                      std::to_string(len_));
        }
        done_ = true;
        return bytes;
    }

    const std::size_t part = std::min(left_, kChunkBytes);
    if (bytes.size() != kChunkLinkSize + part) {
        return Status::Corruption("the chunk at " + PtrText(at_) + " is " +
                                  std::to_string(bytes.size()) + " bytes where a value of " +
                                  std::to_string(len_) + " has one of " +
                                  std::to_string(kChunkLinkSize + part));
    }
    left_ -= part;
    const VarHeapPtr next = DecodePtr(GetLink(bytes.data()));
    const bool ends = next.page_id == kInvalidPageId;
    if (ends != (left_ == 0)) {
        return Status::Corruption("the chunk at " + PtrText(at_) +
                                  (ends ? " ends its chain with " + std::to_string(left_) +
                                              " bytes of the value unread"
                                        : " is a value's last and links on"));
    }
    if (ends) {
        done_ = true;
    } else {
        if (guard_.Revisits(EncodePtr(next))) {
            return Status::Corruption("the chunks of a spilled value form a cycle at " +
                                      PtrText(next));
        }
        at_ = next;
    }
    return bytes.subspan(kChunkLinkSize);
}

StatusOr<std::uint32_t> ChainLength(storage::PageStore& store, PageId root) {
    if (root == kInvalidPageId) return 0u;

    std::uint32_t pages = 1;
    PageId current = root;
    CycleGuard<PageId> guard(root);
    for (;; ++pages) {
        auto bytes = store.GetForRead(current);
        if (!bytes.ok()) return bytes.status();
        const PageId next = PageNextPageId(bytes.value().bytes());
        if (next == kInvalidPageId) return pages;
        if (guard.Revisits(next)) return CycleRefusal(root);
        current = next;
    }
}

}  // namespace kds::varheap
