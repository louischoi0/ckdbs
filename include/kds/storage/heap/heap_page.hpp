#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <optional>
#include <span>

#include "kds/base/common.hpp"
#include "kds/base/status.hpp"
#include "kds/storage/page_header.hpp"

// Semi-sorted heap page (docs/spec/heap-and-tuple.md section 3). Layout within one
// kPageSize buffer:
//
//   [ common page header    ]  <- offset 0, 32 bytes: page_type, checksum,
//                                 page_lsn (page.md section 2). Owned by
//                                 page_header.hpp, not by this file.
//   [ HeapPageHeaderFields ]  <- offset kHeapHeaderOffset (32),
//                                kHeaderSize bytes; carries the page's
//                                immutable min_key
//   [ slot directory        ]  <- grows downward from the heap header;
//                                 header.lower tracks the offset just past
//                                 the last slot
//   [ ... free space ...    ]
//   [ tuple data            ]  <- grows upward from the tail reservation;
//                                 header.upper tracks the offset of the
//                                 start of the last tuple written
//   [ next_page_id          ]  <- last sizeof(PageId) bytes of the page,
//                                 permanently reserved (see kNextPageIdOffset)
//
// header.lower/upper are absolute byte offsets from the start of the page,
// so they already account for the common header sitting below the heap
// header. The heap page's own fields are placed *above* that header rather
// than at offset 0 because redo needs page_lsn at a fixed page-wide
// location (wal.md section 9) and the load path needs the checksum there
// (page.md section 10); a heap page is one of the headered page classes.
// The page is full when upper - lower is smaller than the next slot +
// tuple need. A PostgreSQL-style slotted page: slots are stable
// references, and this view never compacts dead slots. The one compaction
// is the B+ tree's: a full leaf with retired slots is rebuilt in place
// before it splits (`btree.cpp`'s `CompactLeafAndInsert`, BH-S5); a heap
// page is never compacted - there is no VACUUM equivalent.
//
// Concurrency: PageView has no internal synchronization. It is a thin view
// over caller-owned bytes; the caller holds the frame's page latch
// (`PageRef` from the store) - exclusive across any mutating call.
//
// This file stores trx_id/undo_ptr but does not interpret them -
// visibility is the reader's job (txn.md).

namespace kds::heap {

// ---- Page header -----------------------------------------------------

// Where the heap's own header begins: immediately after the common one.
// Every offset constant below is relative to *this*, not to the page.
inline constexpr std::size_t kHeapHeaderOffset = storage::kPageBodyOffset;

struct HeapPageHeaderFields {
    std::uint16_t flags;
    std::uint16_t nr_slots;
    std::uint16_t lower;
    std::uint16_t upper;
    std::uint64_t min_key;
};

inline constexpr std::size_t kHeaderFlagsOffset = 0;
inline constexpr std::size_t kHeaderNrSlotsOffset = 2;
inline constexpr std::size_t kHeaderLowerOffset = 4;
inline constexpr std::size_t kHeaderUpperOffset = 6;
inline constexpr std::size_t kHeaderMinKeyOffset = 8;
// Sum of the fields above; HeapPageHeaderFields has no tail padding at
// this size (8-byte-aligned uint64_t after two 8-byte-aligned uint16 pairs)
// so sizeof() is safe to assert directly, unlike TupleHeaderFields below.
inline constexpr std::size_t kHeaderSize = 16;

static_assert(offsetof(HeapPageHeaderFields, flags) == kHeaderFlagsOffset);
static_assert(offsetof(HeapPageHeaderFields, nr_slots) == kHeaderNrSlotsOffset);
static_assert(offsetof(HeapPageHeaderFields, lower) == kHeaderLowerOffset);
static_assert(offsetof(HeapPageHeaderFields, upper) == kHeaderUpperOffset);
static_assert(offsetof(HeapPageHeaderFields, min_key) == kHeaderMinKeyOffset);
static_assert(sizeof(HeapPageHeaderFields) == kHeaderSize);

inline constexpr std::uint16_t kHeaderFlagInitialized = 0x1;
// **A root was grown over this page** (AT-S16) - meaningful on a
// `kBtreeLeaf` only, and set on exactly one: a leaf that was the tree's
// root when a split reached past it. It says the page has a parent, which
// nothing else on the page can say, and a core whose memo still names the
// page as the root reads it before growing a second root over it
// (btree.cpp's `SecureParents`). Never cleared: an old root stays its
// grower's leftmost child. A page written before the bit existed carries
// 0, which claims nothing - the same argument that let `page_epoch`
// take a zeroed word without a format event.
inline constexpr std::uint16_t kHeaderFlagGrownOver = 0x2;
// **This leaf was unlinked** (BTREE-AB-001 F3, `heap-and-tuple.md` §5) -
// meaningful on a `kBtreeLeaf` only. Set by the unlink under the leaf's
// exclusive hold, after its parent's entry for it is gone and its left
// sibling links past it, and never cleared: the page is pending its free.
// It holds no keyed slot and keeps its right link, so a walk that reached it
// by a link read before the unlink passes it; a descent or a hop that lands
// on it starts over from the root, since its key interval is its left
// sibling's now. Nothing places a row in it. A page written before the bit
// existed carries 0, which claims nothing (`kHeaderFlagGrownOver`'s
// argument).
inline constexpr std::uint16_t kHeaderFlagRemoved = 0x4;

// ---- Slot directory entry ---------------------------------------------

struct HeapSlotFields {
    // Absolute page offset of the tuple. **Kept when the slot is retired**:
    // FreeSlot reads a retired slot's reservation off the offsets.
    std::uint16_t offset;
    // Total tuple size (header + payload); 0 if dead, but for a free slot,
    // where it is the reservation (kSlotFlagFree).
    std::uint16_t length;
    std::uint8_t flags;
};

inline constexpr std::size_t kSlotOffsetOffset = 0;
inline constexpr std::size_t kSlotLengthOffset = 2;
inline constexpr std::size_t kSlotFlagsOffset = 4;
// 2+2+1 = 5 bytes actually read/written on disk. sizeof(HeapSlotFields)
// rounds up to 6 (uint16 alignment requires the struct's own size be a
// multiple of 2); that trailing byte is never touched, so it does not
// belong in the on-disk size constant.
inline constexpr std::size_t kSlotOnDiskSize = 5;

static_assert(offsetof(HeapSlotFields, offset) == kSlotOffsetOffset);
static_assert(offsetof(HeapSlotFields, length) == kSlotLengthOffset);
static_assert(offsetof(HeapSlotFields, flags) == kSlotFlagsOffset);

// Physically retired: the bytes are no longer reachable and the space is
// reclaimable by a future compaction. Logged as SLOT_RETIRE (wal.md 5.2).
inline constexpr std::uint8_t kSlotFlagDead = 0x1;

// Logically deleted, bytes still present: the row is gone for readers whose
// snapshot is after the deleting transaction, and still visible to older
// ones. The deleter's id is in the tuple header's trx_id - that is the
// whole of DELETE in this model (wal.md 5.1), and it is why there is no
// xmax field. Logged as HEAP_DELETE_MARK, which is a different record from
// SLOT_RETIRE above.
inline constexpr std::uint8_t kSlotFlagDeleted = 0x2;

// **Free: a dead slot no index entry names** (DN-R2, a heap data page
// only). Set with kSlotFlagDead, never alone, by the slot release
// (`PageView::FreeSlot`, logged as SLOT_FREE) once every index of the
// relation has been swept clean of the slot's rowid; cleared when an insert
// takes the slot again (`PageView::ReuseSlot`). While it is set the slot's
// `length` is its tuple reservation - the bytes its retired tuple occupied,
// which nothing reclaims - so a reader, which tests kSlotFlagDead first,
// still reads it retired. A dead slot without it is one an entry may still
// name, and no insert takes it.
inline constexpr std::uint8_t kSlotFlagFree = 0x4;

// ---- Tuple (MVCC) header ------------------------------------------------
//
// `trx_id` + `undo_ptr`, no xmax (wal.md 5.1): a
// version's death is the next version's birth, so walking the undo chain
// already tells a reader which transaction overwrote a version. Storing
// that boundary a second time in the older version would be redundant, and
// the lock-slot role xmax plays in Postgres belongs to the Keystone lock
// byte here (heap-and-tuple.md section 4).
//
// `trx_id` is the *writer* - whichever transaction last stamped this
// version, whether by insert, overwrite, or delete-mark. It is 48-bit
// (wal.md 4.2), stored zero-extended in 8 bytes with the upper 16 bits 0,
// the same convention ids follow outside the tuple header (invariant 7).

struct TupleHeaderFields {
    std::uint64_t trx_id;
    std::uint64_t undo_ptr;
    std::uint16_t data_len;
    std::uint8_t flags;
    std::uint8_t reserved;
};

inline constexpr std::size_t kTupleTrxIdOffset = 0;
inline constexpr std::size_t kTupleUndoPtrOffset = 8;
inline constexpr std::size_t kTupleDataLenOffset = 16;
inline constexpr std::size_t kTupleFlagsOffset = 18;
inline constexpr std::size_t kTupleReservedOffset = 19;
// 8+8+2+1+1 = 20 bytes actually read/written on disk. sizeof() rounds up
// to 24 for 8-byte tail alignment; never asserted against, since that
// padding is never touched (fields are memcpy'd individually, not the
// struct as a whole).
inline constexpr std::size_t kTupleHeaderOnDiskSize = 20;

static_assert(offsetof(TupleHeaderFields, trx_id) == kTupleTrxIdOffset);
static_assert(offsetof(TupleHeaderFields, undo_ptr) == kTupleUndoPtrOffset);
static_assert(offsetof(TupleHeaderFields, data_len) == kTupleDataLenOffset);
static_assert(offsetof(TupleHeaderFields, flags) == kTupleFlagsOffset);
static_assert(offsetof(TupleHeaderFields, reserved) == kTupleReservedOffset);

// Widest transaction id the header can hold (wal.md 4.2). Writers assert
// against it rather than silently truncating.
inline constexpr std::uint64_t kMaxTrxId = (std::uint64_t{1} << 48) - 1;

// ---- Tail next_page_id reservation --------------------------------------

inline constexpr std::size_t kNextPageIdOffset = kPageSize - sizeof(PageId);

// ---- Page capacity -------------------------------------------------------

// The largest payload a *freshly created* page can take: everything between
// an empty page's lower (the first slot's own offset) and its upper (the
// next_page_id reservation), less the one slot and one tuple header that
// payload would need. Derived rather than written down, so it moves with
// the layout constants above instead of drifting from them.
//
// It exists because invariant 13 makes a row's size a schema constant: a
// relation whose constant exceeds this is one no page can ever hold a row
// of, which catalog::RowLayout::Build() refuses at CREATE TABLE rather than
// letting the first INSERT discover.
inline constexpr std::size_t kMaxTuplePayloadSize =
    kNextPageIdOffset - (kHeapHeaderOffset + kHeaderSize) - kSlotOnDiskSize -
    kTupleHeaderOnDiskSize;

static_assert(kMaxTuplePayloadSize == 8115);

// ---- PageView ------------------------------------------------------------

class PageView {
public:
    // Wraps already-initialized heap page bytes (e.g. one just loaded off
    // disk). Does not validate or modify the buffer; use CreateEmpty() to
    // format a brand-new page. Never fails (rules.md #1: constructors must
    // not fail) because it does no validation - callers that need to know
    // the buffer is actually a well-formed heap page should check
    // header flags/invariants themselves before trusting it.
    explicit PageView(std::span<std::byte, kPageSize> page) noexcept : page_(page) {}

    // Formats `page` as a brand-new, empty heap page whose min_key is
    // fixed for the rest of the page's lifetime - no method below ever
    // writes header.min_key again. Fails only if `min_key` does not fit
    // the Keystone column's id space, kMaxKeystoneId (docs/spec/heap-and-tuple.md invariant 7).
    // `owner_oid` (page.md §2a) is stamped with the same immutability:
    // the owning relation for a user page or a catalog chain's growth page,
    // 0 for an unattributed system page (the fixed catalog roots).
    static StatusOr<PageView> CreateEmpty(std::span<std::byte, kPageSize> page,
                                           std::uint64_t min_key,
                                           std::uint64_t owner_oid = 0);

    // CreateEmpty() for a page that stamps a different `page_type` in the
    // common header while keeping this exact body layout. The one caller
    // is the B+ tree, whose **leaves are heap pages** (btree.hpp): a leaf
    // holds tuples in the same slot directory, with the same MVCC tuple
    // header, and is walked by the same next_page_id link - the only
    // differences are the header byte that says so and what `min_key` and
    // the link *mean* (the leaf's low key, and its right sibling).
    //
    // Reusing the layout rather than defining a second slotted page is the
    // point: InsertTuple/ReadTuple/OverwriteTuple/DeleteMark, the row
    // codec and HEAP_INSERT redo all work on a leaf unchanged. `type` must be kHeap or kBtreeLeaf;
    // anything else is InvalidArgument, because nothing else has this body.
    static StatusOr<PageView> CreateEmptyAs(std::span<std::byte, kPageSize> page,
                                             std::uint64_t min_key, PageType type,
                                             std::uint64_t owner_oid = 0);

    std::uint64_t min_key() const;
    std::uint16_t slot_count() const;
    std::uint16_t lower() const;
    std::uint16_t upper() const;
    std::uint16_t free_space() const;

    PageId next_page_id() const;
    void set_next_page_id(PageId next);
    // The page's bytes, as an identity: two views of one frame answer the
    // same address (FE-S1's page count).
    const std::byte* data() const noexcept { return page_.data(); }

    // `kHeaderFlagGrownOver`, on a B+ tree leaf. The caller holds the page
    // exclusive to mark it; a reader that must act on the answer holds it
    // exclusive too, since only a holder of the page can grow over it.
    bool grown_over() const;
    void MarkGrownOver();
    // `kHeaderFlagRemoved`, on a B+ tree leaf. Marked under the exclusive
    // hold the unlink takes; read under any hold, since the mark is never
    // cleared and a holder that sees it clear holds the leaf before the
    // unlink (whose U3 then re-reads the leaf).
    bool removed() const;
    void MarkRemoved();

    // The common header's page epoch (docs/spec/heap-and-tuple.md
    // §3.1a R4), surfaced here because the callers that need it at tuple-access
    // time hold a PageView, not the raw span. Read-only on purpose: the
    // epoch is moved on the span under an exclusive hold - by the B+ tree's
    // leaf division and compaction (`btree.cpp`, storage::SetPageEpoch);
    // no mover exists (heap-and-tuple.md §7.1).
    std::uint64_t PageEpoch() const noexcept { return storage::GetPageEpoch(page_); }

    // A tuple read back out of the page. `payload` is a view into the
    // page buffer itself - valid only as long as the owning PageView (and
    // its underlying bytes) stay alive and untouched.
    struct Tuple {
        std::uint64_t trx_id;
        std::uint64_t undo_ptr;
        std::span<const std::byte> payload;
        bool deleted;  // slot carries kSlotFlagDeleted; trx_id is the deleter
    };

    // Inserts a new tuple with the given payload, stamping trx_id/undo_ptr
    // into its header. On success, returns the new slot index. Fails with
    // OutOfSpace if the page has no room, InvalidArgument if payload.size()
    // cannot fit a uint16_t length field or trx_id exceeds kMaxTrxId.
    StatusOr<std::uint16_t> InsertTuple(std::span<const std::byte> payload, std::uint64_t trx_id,
                                         std::uint64_t undo_ptr = 0);

    // InsertTuple() at slot index `at`, `at <= slot_count()`: the directory
    // entries at and after `at` move up one (5 bytes each) and no tuple byte
    // moves. A B+ tree leaf places a row where its key sorts this way (BD-R2,
    // `instructions/v3.0.0/workorder-bd-sorted-leaf-named-keys.md`); a heap
    // page appends, which is `at == slot_count()` and moves nothing. **The
    // rows after `at` change slot**, so a caller holding a `(page, slot)` on
    // this page past the hold that placed the row reads another row - every
    // such holder verifies its tuple key (btree.hpp `Location`). InvalidArgument
    // for `at` past the directory's end, otherwise InsertTuple()'s failures.
    StatusOr<std::uint16_t> InsertTupleAt(std::uint16_t at, std::span<const std::byte> payload,
                                           std::uint64_t trx_id, std::uint64_t undo_ptr = 0);

    // Takes back the tuple InsertTupleAt() just placed at `slot`, leaving the
    // slot directory and free space as they were before it: for a writer
    // that placed a row, has logged nothing of it, and must not leave it
    // behind (BD-R3 E5). The entries after `slot` move back down. Only while
    // its bytes are the last the page allocated - nothing was placed after
    // it, which the caller's exclusive hold on the page is what makes true.
    // Fails with InvalidArgument otherwise, and changes nothing.
    Status UnInsertTuple(std::uint16_t slot);

    // Reads the tuple at `slot`. A delete-marked tuple is returned, with
    // `deleted` set - whether the reader may see it depends on its snapshot
    // versus `trx_id`, which is not this layer's decision. Fails with
    // NotFound if `slot` is out of range or physically retired, and with
    // Corruption if the slot leaves the page (BF-R10) or its data_len runs
    // past the slot.
    StatusOr<Tuple> ReadTuple(std::uint16_t slot) const;

    // ReadTuple() with the page header's slot count supplied by the caller,
    // as PayloadAt() takes it: a walk reads `slot_count()` once per page
    // rather than five header fields per slot (BM-R5,
    // `workorder-bm-scan-row-kernel.md`). Every check ReadTuple() makes is
    // made, with its message; `nr_slots` must be this page's slot_count()
    // under the hold the caller reads the slots under.
    StatusOr<Tuple> ReadTupleIn(std::uint16_t slot, std::uint16_t nr_slots) const;

    // What TryReadTupleIn() found at a slot: a tuple, or the reason
    // ReadTupleIn() refuses it.
    enum class TupleRead : std::uint8_t {
        kRead,
        kOutOfRange,      // `slot >= nr_slots`
        kRetired,         // dead-flagged or zero-length
        kLeavesPage,      // the slot's span leaves the page (BF-R10)
        kOverlongPayload  // data_len runs past the slot's span
    };

    // ReadTupleIn()'s read and every check it makes, with no Status: `out`
    // is filled only on kRead. **Inline, because a walk reads every slot
    // through it** and a Status holds a std::string (BT-S2,
    // `instructions/v3.2.0/workorder-bt-accept-tuple-row.md`); ReadTupleIn()
    // is this plus the wording of a refusal, so the checks have one body.
    TupleRead TryReadTupleIn(std::uint16_t slot, std::uint16_t nr_slots,
                             Tuple& out) const noexcept {
        if (slot >= nr_slots) return TupleRead::kOutOfRange;
        const HeapSlotFields s = ReadSlot(slot);
        if (Retired(s)) return TupleRead::kRetired;
        if (s.length < kTupleHeaderOnDiskSize ||
            static_cast<std::size_t>(s.offset) + s.length > kPageSize) {
            return TupleRead::kLeavesPage;
        }
        const std::byte* tuple_base = page_.data() + s.offset;
        std::uint16_t data_len;
        std::memcpy(&data_len, tuple_base + kTupleDataLenOffset, sizeof(data_len));
        if (static_cast<std::size_t>(data_len) + kTupleHeaderOnDiskSize > s.length) {
            return TupleRead::kOverlongPayload;
        }
        std::memcpy(&out.trx_id, tuple_base + kTupleTrxIdOffset, sizeof(out.trx_id));
        std::memcpy(&out.undo_ptr, tuple_base + kTupleUndoPtrOffset, sizeof(out.undo_ptr));
        out.deleted = (s.flags & kSlotFlagDeleted) != 0;
        out.payload = std::span<const std::byte>(tuple_base + kTupleHeaderOnDiskSize, data_len);
        return TupleRead::kRead;
    }

    // Whether TryReadTupleIn() answers kRetired for every slot below
    // `nr_slots`: a page no reader finds a row on, whatever its snapshot
    // (vacuously true for `nr_slots == 0`, which the walk does not pass). One pass over the slot directory, stopping
    // at the first slot that is not retired; `nr_slots` as TryReadTupleIn()
    // takes it (BTREE-AB-001 F1, `pass_emptied_leaves`).
    bool AllSlotsRetired(std::uint16_t nr_slots) const noexcept {
        for (std::uint16_t i = 0; i < nr_slots; ++i) {
            if (!Retired(ReadSlot(i))) return false;
        }
        return true;
    }

    // Just the payload bytes of the tuple at `slot` - ReadTuple() without
    // the MVCC header decode, and without re-reading the page header.
    // `nr_slots` is the caller's already-read slot_count(): a key search
    // over a page reads the header once and passes it in, where ReadTuple()
    // re-reads all five header fields on every single call. That is the
    // point of this method - a search probe touches the slot directory and
    // the payload, nothing else.
    //
    // Deliberately returns bytes, not a decoded key: what the leading bytes
    // of a payload *mean* is the row encoding's business, and this layer
    // reads one Keystone constant - the id ceiling a min_key is checked
    // against (BK-R2) - and nothing of the word's layout. Callers searching
    // by tuple key pair this with KeystoneIdOfPayload() from
    // storage/keystone.hpp.
    //
    // Fails on exactly the slots ReadTupleIn() does, with its code and
    // message: NotFound when out of range or physically retired, so a
    // search can treat NotFound as "no key here" and keep going, and
    // Corruption when the slot leaves the page (BF-R10) or its data_len
    // runs past the slot. A delete-marked slot still has its bytes
    // and still returns them, for the same reason ReadTuple() still returns
    // the tuple: visibility is not this layer's decision.
    StatusOr<std::span<const std::byte>> PayloadAt(std::uint16_t slot,
                                                    std::uint16_t nr_slots) const;

    // Returns the payload capacity (slot.length - kTupleHeaderOnDiskSize)
    // reserved for the tuple at `slot` - the largest new payload
    // OverwriteTuple() could write there without relocating. Fails with
    // NotFound if the slot is out of range or dead.
    StatusOr<std::uint16_t> SlotCapacity(std::uint16_t slot) const;

    // Overwrites the tuple at `slot` in place (same physical offset) with
    // new header fields and new payload bytes - a HOT-style update: no
    // slot directory or free-space change, so the row's tid (page_id +
    // slot) is preserved, unlike RetireSlot()+InsertTuple(). Fails with
    // OutOfSpace if payload.size() exceeds SlotCapacity(slot) - callers
    // needing more room must fall back to RetireSlot() + InsertTuple().
    // Fails with NotFound if `slot` is out of range or dead.
    Status OverwriteTuple(std::uint16_t slot, std::span<const std::byte> payload,
                          std::uint64_t trx_id, std::uint64_t undo_ptr);

    // DELETE: marks `slot` deleted and stamps `trx_id` as the deleter,
    // leaving the tuple bytes in place for readers whose snapshot predates
    // it. This is the whole of delete in the no-xmax model (wal.md 5.1) -
    // physical reclamation is RetireSlot(), a separate operation a purge
    // pass performs once no snapshot needs the version. Fails with NotFound
    // if `slot` is out of range or retired, InvalidArgument if trx_id
    // exceeds kMaxTrxId. Delete-marking an already-marked slot re-stamps
    // the deleter rather than failing.
    Status DeleteMark(std::uint16_t slot, std::uint64_t trx_id);

    // The inverse of DeleteMark, for rollback (docs/spec/txn.md section 6):
    // clears the mark and restores the header the tuple carried before the
    // deleter stamped it. Both halves matter - a cleared mark with the
    // deleter still in `trx_id` would leave the row attributed to a
    // transaction that aborted.
    //
    // Deliberately not "undelete": nothing above the transaction manager
    // may call this. A delete-mark is undone by the transaction that made
    // it and by nothing else.
    Status ClearDeleteMark(std::uint16_t slot, std::uint64_t trx_id, std::uint64_t undo_ptr);

    // Marks `slot` dead; its bytes are not reclaimed here (only a B+ tree
    // leaf's rebuild before a split drops them, BH-S5). Fails with NotFound
    // if `slot` is already out of range/dead.
    Status RetireSlot(std::uint16_t slot);

    // **Slot release and reuse, a heap data page's** (DN-D1, DN-R2;
    // `docs/spec/heap-and-tuple.md` §3.1b). A kHeapData page alone: on any
    // other page type each refuses `InvalidArgument`, since a btree leaf
    // places by key and a chain only appends.
    //
    // FreeSlot marks a retired slot free, its `length` set to the tuple
    // reservation it still occupies - from its offset up to the next tuple
    // above it, or to the tail reservation, since a data page's tuples are
    // written downward with no gap and never compacted. Freeing a free slot
    // is OK (redo's re-application); a live or delete-marked slot is
    // `InvalidArgument`, an out-of-range one `NotFound`.
    Status FreeSlot(std::uint16_t slot);
    // The lowest free slot whose reservation holds a tuple of
    // `payload_size` payload bytes, or nullopt.
    std::optional<std::uint16_t> FindFreeSlot(std::size_t payload_size) const;
    // Writes a tuple into a free slot and clears its dead and free flags.
    // `InvalidArgument` if the slot is not free, `OutOfSpace` if the
    // payload exceeds its reservation.
    Status ReuseSlot(std::uint16_t slot, std::span<const std::byte> payload,
                     std::uint64_t trx_id, std::uint64_t undo_ptr);

    // Writes a tuple at a **named** slot, for redo. The counterpart of
    // txn::UndoPageWriteAt, and it exists for the same reason: replay must
    // reproduce the exact position the original write chose, because that
    // position is *durably referenced elsewhere* - an undo record names
    // `target_page_id` + `target_slot`, so a tuple that came back at a
    // different slot would leave every undo chain pointing at the wrong
    // row. InsertTuple() alone cannot be the contract: it allocates the next
    // slot and returns it, which is right for a writer and wrong for a
    // replayer - so the append case delegates to InsertTupleAt only once
    // `slot == nr_slots` is proven.
    //
    // Three cases, and only the first two are reachable from a correct
    // stream:
    //
    //   slot == nr_slots   append, exactly as InsertTuple does - the new
    //                      slot index is `slot` by construction;
    //   slot <  nr_slots   the slot exists, so this is a re-application:
    //                      overwrite in place. **This is what makes redo
    //                      idempotent** - replaying a record twice writes
    //                      identical bytes the second time and moves no
    //                      header field;
    //   slot >  nr_slots   a gap. Slots are allocated densely and in order,
    //                      so no writer could have produced this: Corruption.
    //
    // A dead slot is also Corruption rather than a resurrection: retirement
    // follows its insert in LSN order, so redo reaching a dead slot means
    // the page is not the page the record was written against - **except a
    // free slot on a heap data page**, which a reused insert names: the
    // record is replayed through ReuseSlot (DN-R2).
    //
    // Fails with OutOfSpace if the payload does not fit the existing slot's
    // capacity (an append that does not fit fails the same way InsertTuple
    // does). Under invariant 13 a relation's rows are one size, so that is
    // a corruption signal in practice rather than a resize request.
    Status RedoWriteTuple(std::uint16_t slot, std::span<const std::byte> payload,
                          std::uint64_t trx_id, std::uint64_t undo_ptr);

    // Raw slot-directory contents for `slot_idx`, dead or alive - unlike
    // ReadTuple()/SlotCapacity(), a dead slot is reported (dead=true)
    // rather than treated as NotFound. For development/inspection tooling
    // only (e.g. the server's `SHOW PAGE` command); not part of the
    // transactional read path.
    struct SlotInfo {
        std::uint16_t offset;
        std::uint16_t length;
        std::uint8_t flags;
        bool dead;
    };
    StatusOr<SlotInfo> DebugSlotInfo(std::uint16_t slot_idx) const;

private:
    // The one writer of a new tuple's header and payload at `offset`: an
    // append's and a reused slot's (an overwrite keeps the tuple flags).
    void WriteNewTuple(std::uint16_t offset, std::span<const std::byte> payload,
                       std::uint64_t trx_id, std::uint64_t undo_ptr);
    HeapPageHeaderFields ReadHeader() const;
    void WriteHeader(const HeapPageHeaderFields& header);
    // Inline for TryReadTupleIn(); the slot directory starts after the header.
    static constexpr std::size_t SlotOffset(std::uint16_t idx) noexcept {
        return kHeapHeaderOffset + kHeaderSize + static_cast<std::size_t>(idx) * kSlotOnDiskSize;
    }
    HeapSlotFields ReadSlot(std::uint16_t idx) const noexcept {
        HeapSlotFields s{};
        const std::byte* p = page_.data() + SlotOffset(idx);
        std::memcpy(&s.offset, p + kSlotOffsetOffset, sizeof(s.offset));
        std::memcpy(&s.length, p + kSlotLengthOffset, sizeof(s.length));
        std::memcpy(&s.flags, p + kSlotFlagsOffset, sizeof(s.flags));
        return s;
    }
    void WriteSlot(std::uint16_t idx, const HeapSlotFields& slot);
    // A retired slot holds no row: dead-flagged or zero-length. The one
    // test TryReadTupleIn() and AllSlotsRetired() share.
    static constexpr bool Retired(const HeapSlotFields& s) noexcept {
        return (s.flags & kSlotFlagDead) != 0 || s.length == 0;
    }

    std::span<std::byte, kPageSize> page_;
};

}  // namespace kds::heap
