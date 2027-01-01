#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "kds/base/common.hpp"
#include "kds/base/cycle_guard.hpp"
#include "kds/base/status.hpp"
#include "kds/storage/page_header.hpp"
#include "kds/storage/page_store.hpp"

// The var-heap: the out-of-line store for values too long to fit in a
// tuple's fixed-width tagged cell (docs/spec/heap-and-tuple.md section 3.4,
// docs/rules/rule-fixed-length-tuple.md section 5).
//
// ---- The design goal is to be boring -------------------------------------
//
// Fixing the tuple length removed the mobility problem from the heap. This
// file must not reintroduce it, which is what every rule below is for.
//
// **Values are immutable per version.** An append writes `{len, bytes}` and
// returns a pointer; nothing is ever rewritten and nothing is ever moved.
// There is deliberately no Update(). Four things fall out of that one rule,
// and they are the rationale rather than side effects:
//
//   - MVCC correctness is free. An old-version reader follows an old
//     pointer to bytes that *cannot* have changed, so there is nothing to
//     version and nothing to copy on write.
//   - Pointers need no epoch, no validation and no forwarding - unlike a
//     Waystone entry, which is advisory precisely because what it points at
//     can move.
//   - The class is relayout-exempt by construction: no mover exists
//     (heap-and-tuple.md §7.1), and a kVarHeap page is outside any move.
//   - Reclamation is not new machinery: it rides on purge. Versions of one
//     tuple share every spilled value an UPDATE did not assign
//     (`exec::EncodeAssigned`, BN-R3 of
//     `workorder-bn-opt-read-update-path.md`), so a value may be released
//     only once **the newest version naming it** is reclaimed
//     (`heap-and-tuple.md` §3.4).
//
// ---- The one operation that ends a value: Release() ----------------------
//
// `PageRelease` (since 2026-08-28) tombstones a slot and weakens no line
// above; its contract is stated on its own declaration below.
//
// **Who may release, and when, is not this layer's decision.** A value dies
// with the newest version naming it: at the rollback of the transaction
// that appended it, or at the retire of the tombstone that names it - not
// when an older version that also names it dies, since an UPDATE carries
// every spilled cell it does not assign (BN-R3). This file only performs
// it, exactly as it performs an append without deciding what spills.
// `docs/spec/txn.md` §3.3 and §6 and `heap-and-tuple.md` §3.4 own the
// lifetime.
//
// **A page whose every slot is a tombstone is used again** once no unit that
// could hold a pointer into it lives (`varheap_reuse.hpp`,
// `heap-and-tuple.md` §3.4b): it is set back to empty in its place in the
// chain, and an append takes it ahead of the tail. A tombstone beside a live
// value is filled again, after the same wait, by a value of exactly its length
// (`PageRefill`), and by no other. No page leaves the chain before DROP
// TABLE's reclaim frees it (BF-R7).
//
// ---- Authoritative, not advisory -----------------------------------------
//
// kVarHeap is headered, checksummed and WAL-logged (`VARHEAP_APPEND`).
// Stated explicitly because everything added to this engine lately -
// waystone pages, the trail directory - was advisory, and the rules for
// those must not be pattern-matched onto this one. Losing a var-heap value
// loses a committed value, not a hint.
//
// ---- Page layout ---------------------------------------------------------
//
//   [ common page header ]  <- offset 0, 32 bytes (page_header.hpp)
//   [ VarHeapPageHeader   ]  <- kVarHeapHeaderOffset, 8 bytes
//   [ slot directory      ]  <- grows downward; one entry per value
//   [ ... free space ...  ]
//   [ value bytes         ]  <- grows upward from the tail reservation
//   [ next_page_id        ]  <- last sizeof(PageId) bytes, permanently reserved
//
// Deliberately the same shape as a heap page, for the same reason a btree
// leaf is one: a second slotted-page layout would be a second set of
// off-by-one bugs. What it is *not* is a heap page - there is no MVCC tuple
// header, no delete-mark and no slot retirement, because a value has no
// lifetime of its own. It lives and dies with the version pointing at it.
//
// ---- Chain --------------------------------------------------------------
//
// One chain per relation, rooted at `sys.tables.varheap_page_id`, grown by
// tail append exactly as heap_chain.cpp grows a heap: a full tail allocates
// a page, the value is written into it, and only then is the link
// published, because the link is what makes a page reachable. Per-relation
// rather than instance-wide so DROP TABLE's reclaim frees one chain, tail
// first (BF-R7), instead of sweeping a shared one.
//
// Unlike a heap chain there is no min_key and no ordering property: values
// are addressed only by the pointers in the tuples that own them, so a walk
// is never a search.
//
// ---- Concurrency ---------------------------------------------------------
//
// Free functions over a caller-supplied PageStore, holding no state. The
// caller holds whatever pin/latch the pages need, as with heap_chain.

namespace kds::varheap {

// ---- Page header ---------------------------------------------------------

inline constexpr std::size_t kVarHeapHeaderOffset = storage::kPageBodyOffset;

struct VarHeapPageHeaderFields {
    std::uint16_t flags;
    std::uint16_t nr_slots;
    std::uint16_t lower;  // offset just past the last slot entry
    std::uint16_t upper;  // offset of the start of the last value written
};

inline constexpr std::size_t kHeaderFlagsOffset = 0;
inline constexpr std::size_t kHeaderNrSlotsOffset = 2;
inline constexpr std::size_t kHeaderLowerOffset = 4;
inline constexpr std::size_t kHeaderUpperOffset = 6;
// 2+2+2+2 = 8, every field naturally aligned and no tail padding.
inline constexpr std::size_t kHeaderSize = 8;

static_assert(offsetof(VarHeapPageHeaderFields, flags) == kHeaderFlagsOffset);
static_assert(offsetof(VarHeapPageHeaderFields, nr_slots) == kHeaderNrSlotsOffset);
static_assert(offsetof(VarHeapPageHeaderFields, lower) == kHeaderLowerOffset);
static_assert(offsetof(VarHeapPageHeaderFields, upper) == kHeaderUpperOffset);
static_assert(sizeof(VarHeapPageHeaderFields) == kHeaderSize);

inline constexpr std::uint16_t kHeaderFlagInitialized = 0x1;

// ---- Slot directory ------------------------------------------------------
//
// Two fields, and no flags: a released slot is expressed in `offset`
// (below). A value has no lifetime of its own; it has its owner's.

struct VarHeapSlotFields {
    // Absolute page offset of the value bytes, or **0 for a released
    // slot**. Zero is an unambiguous tombstone rather than a chosen
    // sentinel: a live value's offset is never below the page header, so no
    // legal value can carry it.
    std::uint16_t offset;
    // Value length in bytes. Kept across a release, and never changed for the
    // life of the directory: a tombstone's extent is found from the lengths up
    // to it (`PageRefill`).
    std::uint16_t length;
};

// The offset value that marks a released slot. Named rather than spelled
// `0` at each site, because "the slot is dead" and "the offset happens to
// be zero" must not be two readings of one literal.
inline constexpr std::uint16_t kReleasedSlotOffset = 0;

inline constexpr std::size_t kSlotOffsetOffset = 0;
inline constexpr std::size_t kSlotLengthOffset = 2;
inline constexpr std::size_t kSlotOnDiskSize = 4;

static_assert(offsetof(VarHeapSlotFields, offset) == kSlotOffsetOffset);
static_assert(offsetof(VarHeapSlotFields, length) == kSlotLengthOffset);
static_assert(sizeof(VarHeapSlotFields) == kSlotOnDiskSize);

inline constexpr std::size_t kNextPageIdOffset = kPageSize - sizeof(PageId);

// The largest value one slot can hold: everything between an empty page's
// lower and upper, less the one slot it needs. A longer value is a chain of
// chunks (below).
inline constexpr std::size_t kMaxValueSize =
    kNextPageIdOffset - (kVarHeapHeaderOffset + kHeaderSize) - kSlotOnDiskSize;

static_assert(kMaxValueSize == 8144);

// ---- The pointer ---------------------------------------------------------
//
// What a kSpilled tagged cell carries: `page_id u32 | slot u16 | reserved
// u16`, packed into the u64 the cell has room for
// (storage/tagged_cell.hpp).
//
// Encoded with explicit shift/mask helpers, never a bitfield: this is an
// on-disk format and bitfield layout is implementation-defined
// (docs/rules/rules.md section 5, invariant 6).

struct VarHeapPtr {
    PageId page_id = kInvalidPageId;
    std::uint16_t slot = 0;

    bool operator==(const VarHeapPtr&) const = default;
};

inline constexpr int kVarHeapPtrPageIdShift = 32;
inline constexpr int kVarHeapPtrSlotShift = 16;

constexpr std::uint64_t EncodePtr(VarHeapPtr ptr) noexcept {
    return (static_cast<std::uint64_t>(ptr.page_id) << kVarHeapPtrPageIdShift) |
           (static_cast<std::uint64_t>(ptr.slot) << kVarHeapPtrSlotShift);
}

constexpr VarHeapPtr DecodePtr(std::uint64_t word) noexcept {
    return VarHeapPtr{static_cast<PageId>(word >> kVarHeapPtrPageIdShift),
                      static_cast<std::uint16_t>((word >> kVarHeapPtrSlotShift) & 0xFFFF)};
}

static_assert(DecodePtr(EncodePtr(VarHeapPtr{0x01020304u, 0x0506})) ==
              VarHeapPtr{0x01020304u, 0x0506});

// ---- A value longer than one page ----------------------------------------
//
// **A chain of chunks, each an ordinary value of this file**: the next
// chunk's pointer (`EncodePtr`, little-endian; page `kInvalidPageId` ends the
// chain), then up to `kChunkBytes` of the value. Every chunk but the last is
// full. The last is appended first, so each is written once with its link in
// it and none is touched again (invariant 14). The tuple's cell is the one
// kSpilled cell there is: the whole value's length and the first chunk's
// pointer. **The length alone says which form a value is in**
// (`IsChained`); one of `kMaxValueSize` bytes or fewer is stored bare.
//
// Each chunk has its own undo record and `VARHEAP_APPEND`, as each spilled
// value has, so a rollback, a loser's undo and redo handle a chunk as they
// handle a value. Only a reader and a releaser walk the chain (`SpillWalk`).
inline constexpr std::size_t kChunkLinkSize = sizeof(std::uint64_t);
inline constexpr std::size_t kChunkBytes = kMaxValueSize - kChunkLinkSize;  // 8,136

// The cap on one value: 1 MiB, 129 chunks.
inline constexpr std::size_t kMaxSpilledSize = std::size_t{1} << 20;

constexpr bool IsChained(std::size_t len) noexcept { return len > kMaxValueSize; }

constexpr std::size_t ChunkCount(std::size_t len) noexcept {
    return IsChained(len) ? (len + kChunkBytes - 1) / kChunkBytes : 1;
}
static_assert(ChunkCount(kMaxSpilledSize) == 129);

// Chunk `index` (0 the first) of `value`, linked to `next`, into `out`.
void BuildChunk(std::span<const std::byte> value, std::size_t index, VarHeapPtr next,
                std::vector<std::byte>& out);

// ---- Page operations -----------------------------------------------------

// Formats `page` as a brand-new, empty var-heap page. `owner_oid`
// (page.md §2a) is the owning relation's oid — a chain is per-relation, so
// every page of it carries the same owner; 0 only from replay of a
// pre-§2a record.
Status FormatPage(std::span<std::byte, kPageSize> page, std::uint64_t owner_oid = 0);

// Appends `value` to this page alone, returning its slot. Fails with
// OutOfSpace if the page has no room - which is the signal the chain uses
// to grow, exactly as PageView::InsertTuple's is.
StatusOr<std::uint16_t> PageAppend(std::span<std::byte, kPageSize> page,
                                    std::span<const std::byte> value);

// Writes a value at a **named** slot, for redo. The counterpart of
// PageView::RedoWriteTuple and txn::UndoPageWriteAt, and it exists for the
// reason VARHEAP_APPEND records its slot at all: the tuple cell that points
// here already carries `(page_id, slot)`, so a value that came back at a
// different slot would be a value silently swapped for another.
//
// `slot == nr_slots` appends exactly as PageAppend does; `slot < nr_slots`
// is a re-application and must find the same length already there, which is
// what makes replaying a record twice a no-op (values are immutable per
// version - invariant 14 - so identical bytes are the only legal
// re-application). A slot past the end is Corruption: slots are dense.
Status PageWriteAt(std::span<std::byte, kPageSize> page, std::uint16_t slot,
                   std::span<const std::byte> value);

// Reads the value at `slot`. The returned span points into `page` itself,
// so it is valid only while those bytes stay alive and untouched - callers
// that keep the value must copy it. Fails with Corruption for a slot that
// is out of range or whose extent does not lie inside the page.
StatusOr<std::span<const std::byte>> PageRead(std::span<const std::byte, kPageSize> page,
                                               std::uint16_t slot);

// Tombstones `slot`: its value is dead and its bytes are no longer
// reachable.
//
// **Writes a slot, never a value.** The value's bytes stay exactly where
// they are, so invariant 14 holds to the letter - a released value is
// *dead*, not moved and not rewritten.
//
// **Idempotent.** Releasing a released slot writes the same zero, which is
// what makes it legal both as a rollback compensation replayed after a
// crash (`recovery_undo.hpp` - no CLR) and as a redo application.
//
// **Frees no space by itself**: the slot is filled again by `PageRefill`, or its
// page set back (`PageReusable`), each only after a wait this layer does not
// make.
//
// Fails with Corruption for a page that is not a kVarHeap page, and for a
// slot past this page's directory - both meaning "this record is not this
// page's". Never for a slot already released.
Status PageRelease(std::span<std::byte, kPageSize> page, std::uint16_t slot);

// **Fills a released slot again**, with a value of exactly the length it held,
// where that value lay: values are packed from the page's tail in slot order and
// no length ever changes, so the lengths up to the slot place it, and nothing
// else on the page moves. `[quiet-wrong]` Only once no unit that could hold a
// pointer to the slot lives (`varheap_reuse.hpp`): one that does would read this
// value for the one it was given.
//
// Logged as `VARHEAP_REFILL`, never as `VARHEAP_APPEND`, whose redo takes a
// released slot for one a later record killed and drops the value.
//
// Writes nothing unless it answers OK. Corruption for a page that is not a
// kVarHeap page, a slot past its directory, a slot that still holds a value, a
// value of another length, and a live slot that is not where the lengths place
// it.
//
// `superseded`: the slot holds a value still, one no unit can reach any more,
// and is given the new one in one write, with no release between
// (`PageReuse::Hand`). Logged as `VARHEAP_REPLACE`. A released slot is then the
// one refused.
Status PageRefill(std::span<std::byte, kPageSize> page, std::uint16_t slot,
                  std::span<const std::byte> value, bool superseded = false);

// The length `slot` has or had. `slot` is within the directory.
std::uint16_t PageSlotLength(std::span<const std::byte, kPageSize> page, std::uint16_t slot);

// How many of the page's slots still hold a value.
std::uint16_t PageLiveSlots(std::span<const std::byte, kPageSize> page);

// Whether `page` may be set back (SB1): a page of `owner_oid`'s chain, not the
// chain's tail, with no live slot. Read under a hold.
bool PageReusable(std::span<const std::byte, kPageSize> page, std::uint64_t owner_oid);

// What a set-back makes of `page`, into `out`: empty, its owner and its chain
// link kept.
Status BuildEmptied(std::span<const std::byte, kPageSize> page,
                    std::span<std::byte, kPageSize> out);

std::uint16_t PageSlotCount(std::span<const std::byte, kPageSize> page);
PageId PageNextPageId(std::span<const std::byte, kPageSize> page);

// ---- Chain operations ----------------------------------------------------

// Creates a relation's var-heap root page and returns its id. Called once,
// at CREATE TABLE, for a relation whose schema can spill - so the root is
// fixed by DDL and stays a cacheable fact (catalog_cache.hpp's rule).
// `owner_oid` is that relation's oid (page.md §2a) — deliberately not
// defaulted: every chain has a relation, so every caller can say which.
StatusOr<PageId> CreateChain(storage::PageStore& store, std::uint64_t owner_oid);

// A count of values and their bytes.
struct ValueTally {
    std::uint64_t values = 0;
    std::uint64_t bytes = 0;
    void Add(std::uint64_t len) noexcept {
        ++values;
        bytes += len;
    }
    void Add(const ValueTally& t) noexcept {
        values += t.values;
        bytes += t.bytes;
    }
    void Take(const ValueTally& t) noexcept {
        values -= t.values;
        bytes -= t.bytes;
    }
};

// Where the value was laid, which names its record.
enum class SlotUse : std::uint8_t {
    kNew,       // a slot of its own, on the tail or a page set back: VARHEAP_APPEND
    kRefilled,  // a released slot: VARHEAP_REFILL
    kReplaced,  // a superseded value's, in one write: VARHEAP_REPLACE
};

// What an append changed besides writing the value, so a logging caller can
// describe all of it.
//
// **Why this is a struct and not just a pointer.** A `VARHEAP_APPEND` record
// says "these bytes, at this slot, on this page". It does not say the page was
// *created*, nor that the previous tail's link now points at it; a caller
// logging only the append would leave recovery a record naming a page nothing
// creates, or an unreachable value page. The heap and btree paths report
// their structural changes the same way (`insert_placement.hpp`).
struct ChainAppendResult {
    VarHeapPtr ptr;

    // The page this append created, or kInvalidPageId when the tail had room.
    // Needs a PAGE_INIT with page_type kVarHeap before the append record -
    // which `wal::ApplyPageInit` already formats, so nothing new is needed on
    // the replay side.
    PageId created_page_id = kInvalidPageId;

    // The old tail, whose next-page link now points at `created_page_id`.
    // kInvalidPageId whenever nothing was linked. No record type describes a
    // link edit, so the caller logs a full page image - the same answer the
    // heap path gives for the same question.
    PageId linked_page_id = kInvalidPageId;

    SlotUse use = SlotUse::kNew;

    // The page the value landed in, and - when the chain grew - the old
    // tail whose link reaches it, still held (AT-S21): a value's record is
    // slot-relative, and another core's append to the same page between the
    // write and its record would log the two out of order, which redo
    // refuses. The caller logs and stamps, then drops them.
    storage::PageRef value_page;
    storage::PageRef linked_page;
};

// Appends `value` to the chain rooted at `root`, growing it by one page if
// the tail is full, and returns the pointer to write into the tuple's cell
// plus whatever growth it had to do (above).
//
// `reuse` lets it take a released slot of the value's length, then a page set
// back (`PageStore::varheap_reuse`), ahead of the tail. `[quiet-wrong]` **Only
// for an append under a transaction, whose undo record and the value's own
// record go in under the hold this hands back** (SB6): both rest on every
// appender into the page having a start stamp and an end record. The tail's hint never moves to such a page (SB7).
//
// Fails with NotImplemented if `value` is larger than kMaxValueSize - a
// longer value is the caller's to cut (`BuildChunk`) - and with whatever the
// store reports otherwise.
StatusOr<ChainAppendResult> ChainAppend(storage::PageStore& store, PageId root,
                                        std::span<const std::byte> value,
                                        std::uint64_t owner_oid, bool reuse = false);

// Has the store remember the chain's tail, walking to it where no append to
// this chain is remembered. For a caller about to append inside a no-refuse
// window: every miss there spends the window's share, and the first append
// after a mount walks from the root. A remembered tail is normally one miss,
// which the window's usual share covers (`eviction.md` §3.3 has the exceptions).
Status FindTail(storage::PageStore& store, PageId root, std::uint64_t owner_oid);

// Resolves `ptr`, one slot. Fetches exactly one page - the pointer names it
// directly, so this is never a walk. A tuple's cell is read by `SpillWalk`,
// which knows the value's length and so its form.
//
// The returned span points into a page frame owned by `store`. It is valid
// only until the caller touches the store again; every caller in the engine
// copies it immediately, which is also what keeps the nested-access rule
// (docs/spec/parser-v2.md I15 R1) satisfiable on the decode path.
// `pin` keeps the value's page resident: the span points into its frame,
// and dies with the pin, not with the call. Passing a fresh PageRef per
// call is the whole contract.
StatusOr<std::span<const std::byte>> Fetch(storage::PageStore& store, VarHeapPtr ptr,
                                           storage::PageRef& pin);

// Reads the value a kSpilled cell names, a part at a time: one part for a
// value of one page, one a chunk for a chained one. No page is held across
// two parts, beyond the pin the caller chose to keep.
//
//     for (SpillWalk walk(ptr, len); !walk.done();) {
//         storage::PageRef pin;
//         auto part = walk.Next(store, pin);
//         ...
//     }
//
// The cell's length and the slots' are two records of one fact, so every
// disagreement - a part of another size, a chain that ends early or goes on,
// a length past the cap - is `Corruption`. A released part is `NotFound`,
// `Fetch`'s answer. Bounded by the cell's length, and by a cycle check: a
// chunk links only to one written before it, so no legal walk meets one twice.
class SpillWalk {
public:
    SpillWalk(VarHeapPtr first, std::uint32_t len) noexcept
        : at_(first), len_(len), left_(len), guard_(EncodePtr(first)) {}

    bool done() const noexcept { return done_; }
    // The slot `Next` reads.
    VarHeapPtr at() const noexcept { return at_; }

    // The part at `at()`, valid while `pin` is, and moves to the next.
    StatusOr<std::span<const std::byte>> Next(storage::PageStore& store, storage::PageRef& pin);

private:
    VarHeapPtr at_;
    std::uint32_t len_;
    std::size_t left_;  // bytes of the value not yet read
    bool done_ = false;
    CycleGuard<std::uint64_t> guard_;
};

// Pages in the chain. For tests and inspection, not a hot path.
StatusOr<std::uint32_t> ChainLength(storage::PageStore& store, PageId root);

}  // namespace kds::varheap
