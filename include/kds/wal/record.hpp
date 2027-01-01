#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

#include "kds/base/common.hpp"
#include "kds/base/status.hpp"

// WAL record and segment codec (docs/spec/wal.md sections 4.1 and 4.2). This
// file is format only: it turns records into bytes and back, and knows
// nothing about rings, devices, or when anything is flushed.
//
// Encoding rules are page_header.hpp's, for the same reason (rules.md
// sections 2 and 5): mirror struct, offsetof static_asserts, field-wise
// memcpy through named offsets, fixed-width little-endian, no bitfields.
//
// Two things make a stream self-delimiting, and both live here:
//
//   - Every record carries its own `total_len` and a CRC32C over
//     everything after the CRC field. Recovery walks forward and stops at
//     the first record whose length is impossible or whose CRC fails -
//     that is the durable end of the stream, not an error (section 4.2).
//     No commit marker is needed to find the tail.
//   - Records never span segments. A record that does not fit pads the
//     tail with PAD and seals the segment.
//
// An LSN is a stream-local byte offset (section 3), so it is also the
// position to read a record back from. Offset 0 is the segment header,
// which is why a valid record LSN is never 0 - and why page_lsn 0 keeps
// meaning "never logged" (page_header.hpp).

namespace kds::wal {

using Lsn = std::uint64_t;

// A page that has never been touched by the log carries this, matching
// storage::kNoPageLsn.
inline constexpr Lsn kNoLsn = 0;

// ---- Record types --------------------------------------------------------

// Frozen and append-only, like PageType: values are persisted, so an
// existing value's meaning never changes and a retired number is never
// reused. Adding one is a format-version event; an unknown type during
// replay is a hard error, never skipped (wal.md section 5.2).
enum class RecordType : std::uint8_t {
    kInvalid = 0,
    kTxnBegin = 1,
    kTxnCommit = 2,
    kTxnAbort = 3,
    kPageInit = 4,         // new heap page: common header + min_key
    kHeapInsert = 5,       // slot, tuple bytes, writer trx_id, undo_ptr
    kHeapOverwrite = 6,    // in-place new version
    kHeapDeleteMark = 7,   // the DELETE of wal.md section 5.1
    kSlotRetire = 8,       // physical retirement, distinct from delete-mark
    kAlloc = 9,            // reserved: emitted by nothing, refused at redo (BF-R4)
    kFullPageImage = 10,   // torn-page healing (section 10)
    kCheckpointBegin = 11,
    kCheckpointEnd = 12,
    kPad = 13,             // segment tail filler; carries no payload meaning
    kUndoWrite = 14,       // undo-page append: before-image + the chain link
    kFree = 15,            // reserved: emitted by nothing, refused at redo (BF-R4)
    // var-heap append: a spilled value's bytes and the slot they landed in
    // (docs/rules/rule-fixed-length-tuple.md section 5). Logged because a
    // var-heap value is *authoritative data* - losing one loses a committed
    // value, not a hint - which is what separates this page class from the
    // advisory waystone family.
    kVarHeapAppend = 16,
    // A secondary-index entry appended to a leaf: the slot it landed in and
    // its bytes (docs/spec/index.md §12.1). Logged because an index is
    // maintained on every write and a missing entry is a **lost row**, not a
    // lost hint - the same argument that makes the var-heap authoritative.
    //
    // Emitted **before** the HEAP_INSERT or HEAP_OVERWRITE it points at, and
    // the direction is forced rather than stylistic: if the index record is
    // durable and the row's is not, redo produces a dangling entry, which
    // verification drops on sight; the reverse produces a row no probe can
    // find. Same reasoning that puts VARHEAP_APPEND first, reached from the
    // opposite pointer direction.
    //
    // **Only for an append that split nothing.** A split's pages take full
    // page images, and those images are taken after the entry is in - so
    // emitting this as well would apply it twice.
    kIndexInsert = 17,
    // ---- The assertion records (docs/spec/assertion.md §7, AST05) --------
    //
    // A Bound Cabin is an authoritative constraint substrate, so its
    // maintenance is logged on the var-heap's and the index's argument:
    // losing an entry loses part of an admission check's answer, never a
    // hint. All five payloads carry their assertion's id, because one
    // relation may carry several assertions and the envelope's page_id
    // names a page, not an owner.
    //
    // One reservation admitted on the writing core (§6.2 step 3): the entry
    // written into the envelope's page, plus the group key that attributes
    // it - which is what lets replay rebuild the memory-resident group
    // directory without re-reading any relation row. txn_id is the writer,
    // and the entry bytes carry kEntryReserved set.
    kAssertReserve = 18,
    // **No longer written since CK (CK-R3)**: the number stays reserved and
    // replay still folds one from a log written before CK (CK-Q4), clearing
    // a bit no reader trusts (CK-R4). What it was:
    // the reserved→committed flag transition, batched **per page** rather
    // than per transaction: a physiological record describes one page, so a
    // transaction holding reservations on N pages commits them with N of
    // these. Replay touches flags only - a reservation counts in the
    // aggregate from the moment of admission, so commit moves no sum.
    kAssertCommit = 19,
    // The compensation of a live abort (§6.2 step 5): the reserved delta
    // subtracted and the entry forgotten by the group directory. The page
    // entry is only marked `kEntryOrphaned` (AS6b) - abort is a removal the
    // directory performs (cabin_bound_page.hpp) - so the slot is orphaned and
    // its 32 bytes ride on purge like every superseded value in this engine.
    // txn_id is the aborting transaction, SLOT_RETIRE's rollback rule. **A
    // mount writes none**: what a crash left undecided is given back unlogged
    // by assertion recovery (CL-R1, `ASSERT_PENDING` below), and redone at
    // every mount until a checkpoint's base carries it.
    kAssertRollback = 20,
    // One entry materialized by the CREATE-time builder (AST06): the same
    // payload shape as ASSERT_RESERVE, but owned by no transaction and with
    // kEntryReserved clear - §8.1a's build applies its deltas at commit, so
    // what it writes is committed by construction. One record per entry.
    kAssertBuild = 21,
    // Teardown (DROP ASSERTION): the directory forgets the assertion. Its
    // pages are not freed - no record and no reclaim frees a Bound Cabin
    // page (`drop-table.md` DT1's stated leaks).
    kAssertDrop = 22,
    // ---- Clearing a delete-mark (RC05, 2026-08-11) ----------------------
    //
    // Rollback's compensation for a DELETE: a type of its own because a
    // HEAP_DELETE_MARK cannot say which direction it meant. Background: RC05
    // found compensation logging kHeapDeleteMark to *clear* a mark, which
    // redo replayed as a set, so an aborted delete came back deleted. A
    // distinct type, never a payload flag, so no reader has to consult a bit
    // to know whether a record adds or removes state.
    kHeapDeleteUnmark = 23,
    // One Bound Cabin's group headers as of a checkpoint (AS6a): the base
    // assertion replay folds onto, so the fold starts at the last checkpoint
    // rather than at the cabin's birth. Chunked, because a cabin's group count is
    // bounded by the data and a record must fit a segment; `payload.hpp` carries
    // the format and each chunk's place in its run (AY-S8).
    kAssertSnapshot = 24,
    // BTREE_INSERT/BTREE_SPLIT (wal.md section 5.2) were not assigned here:
    // they are appended as 29 and 30 below, once BD gave them a payload.
    //
    // **Retired** (BP-R4): a page leaving one core's log stream. No build
    // that writes superblock 22 appends it, and analysis refuses it
    // `Corruption`. The number stays assigned so no later kind reuses it.
    kPageHandoff = 25,
    // One anchor-page slot update (storage/anchor_page.hpp; PW2,
    // workplan-peer-writer.md §7a): the clustered root (index_oid 0) or
    // one index's root moved. The record every growth-path catalog write
    // becomes - a root move writes the relation's anchor page, never
    // sys.tables/sys.indexes - and the second half of a
    // fresh anchor's durable story, since PAGE_INIT rebuilds only the
    // common header and the roots are body content. Physiological like
    // every page record: the envelope names the anchor page, the payload
    // the slot. **A root a split grew does not take one**: the anchor page
    // rides in that split's BTREE_SPLIT instead, so the two cannot be cut
    // apart (`Catalog::StageAnchorRoot`).
    kAnchorUpdate = 26,
    // **Retired** (BP-R4): a two-phase participant's prepare. No build that
    // writes superblock 22 appends it, and analysis refuses it
    // `Corruption`. The number stays assigned so no later kind reuses it.
    kTxnPrepare = 27,
    // A spilled value released: the slot it occupied is tombstoned, and its
    // bytes are dead (`varheap::PageRelease`). The var-heap's counterpart
    // to SLOT_RETIRE, and logged for the reason VARHEAP_APPEND is - a
    // var-heap value is authoritative data, so losing a release means a
    // recovered database still pointing at a value the live one let go.
    //
    // Written from two places with two envelope conventions, exactly the
    // split `txn.md` §6 states for SLOT_RETIRE: a **rollback** compensation
    // carries the aborting transaction's id, because analysis must see the
    // rollback; a **purge drain** carries `kNoTxnId`, because no
    // transaction owns it.
    kVarHeapRelease = 28,
    // **One row placed in a B+ tree leaf where its key sorts** (BD-R3 E2,
    // `instructions/v3.0.0/workorder-bd-sorted-leaf-named-keys.md`; the name
    // wal.md §5.2 proposed). HEAP_INSERT's payload, `{trx_id, undo_ptr,
    // slot, tuple_len}` and the tuple, with a different redo: the directory
    // entries at and after `slot` move up one, as the live placement moved
    // them. **Strict, with no re-application arm**: `slot <= nr_slots` and
    // the key sorts strictly between its new neighbours, or the record is
    // not this page's and redo refuses it `Corruption` - HEAP_INSERT's
    // overwrite-in-place reading of a slot below `nr_slots` would put a
    // mid-leaf row over its neighbour. Redo gates it on `page_lsn` like
    // every page record, and an insert whose split imaged the leaf logs no
    // BTREE_INSERT (the split's record carries the row), so a correct
    // stream never applies one twice. A heap page keeps HEAP_INSERT.
    kBtreeInsert = 29,
    // **Every page one B+ tree split writes, as one record** (BD-R12,
    // BD-Q10 (a)): the new leaf, the old leaf, every internal node created
    // or amended and a new root, each as a full image. Redo applies each
    // page gated by its own `page_lsn`, and the record's CRC makes the split
    // atomic: a torn record ends the log before it, so a split is replayed
    // whole or not at all. Before it a split was a run of separate records,
    // and a log ending between two of them left a leaf routed and unlinked
    // (BD-S1's `SortedLeafCrashTest.ALogCutInsideAnAppendSplit...`). The
    // envelope names the leaf that split; the payload
    // names every page (`payload.hpp`). It carries the inserted row, so no
    // insert record follows it.
    kBtreeSplit = 30,
    // **A backup's bounds** (BR-S2, `workorder-br-backup-restore.md`):
    // BACKUP_BEGIN at `BACKUP START`, BACKUP_END at `BACKUP STOP`, each
    // carrying the backup's id and its start LSN (`payload.hpp`). They name
    // no page and change none - redo passes them, analysis reads nothing off
    // them - and exist so the log itself says which windows were backed up:
    // a backup whose BACKUP_END is not in its log was abandoned and is not a
    // backup.
    kBackupBegin = 31,
    kBackupEnd = 32,
    // **One anchor slot removed** (BY-R5,
    // `instructions/v3.4.0/workorder-by-reindex-drop-index-reclaim.md`):
    // a dropped or orphaned index's slot, written once its tree is reclaimed
    // and every free durable. The envelope names the anchor page, the payload
    // the index oid. Strict: a slot the page does not hold is `Corruption`,
    // because redo reaches this only for a page below the record's LSN, and
    // every ANCHOR_UPDATE for the oid precedes it. Since superblock 29.
    kAnchorSlotRemove = 33,
    // **One reservation an undecided transaction held at a checkpoint** (CL-R1,
    // `instructions/v3.4.0/workorder-cl-assertion-reservations-of-an-undecided-transaction.md`),
    // written after that checkpoint's `ASSERT_SNAPSHOT` run, under the registry's
    // latch, for every reservation the registry still holds pending or is
    // unwinding. The snapshot's headers count it, and a page entry carries no
    // transaction id (and since CK its reserved bit says nothing about commit),
    // so this record is the only durable statement of whose it is: assertion
    // recovery compensates it if the envelope's transaction is not a winner.
    // The payload is `ASSERT_ROLLBACK`'s, the envelope's flag bit 0 the same
    // departure bit, the envelope's page the entry's. Not a page change: redo
    // passes it. Since superblock 35 (CL-Q6 (a), `superblock.hpp`): an older
    // build is refused at mount, since refusing the record kind alone would let
    // one mount a log whose scan holds none and leave a loser counted.
    kAssertPending = 34,
    // **The write fetch's image, packed** (DH, wal.md section 10): the page
    // a FULL_PAGE_IMAGE would carry verbatim, with its zero bytes left out
    // (`payload.hpp`). Written at `kNoTxnId` for the envelope's page when
    // the packed page is smaller than the page; a page that does not shrink
    // is logged as kind 10, which keeps its payload and meaning. Redo
    // rebuilds the page and lays it as an image, the heal of a torn page
    // included. **No superblock moved for it** (DH-Q11 (a)), unlike kind 34:
    // a log that holds none is replayed by an older build exactly as before,
    // and one that holds any is refused by it at redo, as a page record it
    // has no applier for (named `UNKNOWN`: it has no name for the kind) -
    // nothing an older build could mis-read. Its payload has two formats, the
    // second a byte code over the first; a build that reads only the first
    // refuses the second by name at the same step.
    kPackedPageImage = 35,
    // **A heap data page's slot released** (DN-R2, `heap-and-tuple.md`
    // §3.1b): the retired slot the envelope's page and the payload's slot
    // name is free - every index of the relation was swept with no entry
    // left naming its rowid - and an insert may take it again. The payload
    // is SLOT_RETIRE's. Written at `kNoTxnId` by the slot release, never
    // undone; redo marks the slot free, a re-application finding it free
    // already. Since superblock 39 (DN): a version-38 binary has no applier
    // for the kind, and would also refuse the reused slot's HEAP_INSERT.
    kSlotFree = 36,
    // **A B+ tree split, its pages packed** (FY,
    // `instructions/v3.6.0/workorder-fy-packed-split.md`): kind 30's split -
    // every page one split wrote, in one record, replayed whole or not at all
    // (BD-R12) - with each page carried as a PACKED_PAGE_IMAGE payload where
    // it packs smaller and verbatim where it does not (`payload.hpp`). A
    // split none of whose pages pack is logged as kind 30, which keeps its
    // payload and meaning. Redo decodes every page before it lays the first
    // (FY-R2). **No superblock moved for it** (FY-Q2 (a)), as for kind 35: an
    // older build replays a log that holds none exactly as before, and
    // refuses one that holds any at redo, as a page record it has no applier
    // for.
    kPackedBtreeSplit = 37,
    // **A row record, its payload packed** (GA,
    // `instructions/v3.6.0/workorder-ga-fixed-length-row-in-the-log.md`): the
    // payload of HEAP_INSERT (38), HEAP_OVERWRITE (39), BTREE_INSERT (40) or
    // UNDO_WRITE (41) with its zero bytes left out (`payload.hpp`, "The
    // packed row records"). A row is a constant number of bytes whatever it
    // holds, so its record is mostly the zero high bytes of small integers
    // and ids and a tagged cell's padding; nothing but a zero is left out,
    // so the payload the decoder rebuilds is the row kind's own, byte for
    // byte. A payload whose packed record would not be shorter is not
    // packed. **No superblock moved for them** (GA-Q3 (a)), as for kinds 35
    // and 37: an older build replays a log that holds none exactly as before,
    // and refuses one that holds any at redo, as a page record it has no
    // applier for. `WalManager::AppendRow` writes them; redo and analysis
    // read one as its row kind (`AsRowRecord`).
    kPackedHeapInsert = 38,
    kPackedHeapOverwrite = 39,
    kPackedBtreeInsert = 40,
    kPackedUndoWrite = 41,
    // **An update's undo append and row record as one record** (WAL-AE-001,
    // `wal.md` §5.2): the envelope names the data page and the writer, and
    // the payload carries the undo part (the undo page, its offset, the undo
    // record's fields and the before-image) and the row part (the slot and
    // the new tuple) - `payload.hpp`, "UPDATE_ROW". Redo rebuilds today's
    // UNDO_WRITE and HEAP_OVERWRITE payloads from it byte for byte and lays
    // each on its own page through that page's gates, after a check of both
    // that refuses the record whole (WAL-AE-001-R5); analysis takes the undo
    // head from the payload and notes both pages dirty. PACKED_UPDATE_ROW is
    // its payload packed as GA packs a row kind's. **A format event**: an
    // older build meets one at redo, past analysis's dirty note of its data
    // page, and refuses it there as a record it has no applier for.
    kUpdateRow = 42,
    kPackedUpdateRow = 43,
    // **An emptied B+ tree leaf unlinked** (BTREE-AB-001 F3, `wal.md` §5.2,
    // `heap-and-tuple.md` §4.1e): the three pages the unlink wrote - the
    // left sibling, now linked past the leaf; the leaf, marked removed with
    // its right link kept; its parent, without the leaf's entry - as one
    // record, replayed whole or not at all as a split is (BD-R12). The
    // envelope names the leaf. One form only: PACKED_BTREE_SPLIT's page
    // list, a page that does not pack carried verbatim inside it
    // (`payload.hpp`). Written at `kNoTxnId` by the retire driver; never
    // undone. A kind of its own so that a later stage's analysis can rebuild
    // the pending leaves from it, and so that an older build refuses it at
    // redo, as a page record it has no applier for, instead of replaying an
    // unlink it cannot pend. **No superblock moved for it** (BTREE-AB-001-S3,
    // as kinds 35, 37 and 38 to 41): a log that holds none replays on an
    // older build exactly as before.
    kBtreeUnlink = 44,
    // **An update's one record with its new tuple as its difference from
    // the before-image** (goal run G1796799834719; WAL-AC-001's step 1 by a
    // path that needs no page state): PACKED_UPDATE_ROW's payload, whose
    // second image - the new tuple - was XORed byte for byte with the first,
    // the before-image the same record carries, before the payload was
    // packed. A byte the update did not change is then a zero, which the
    // packing leaves out, so the record carries the before-image once and
    // the bytes that differ. `AsRowRecord` unpacks it and XORs the second
    // image back, which is the inverse, so redo and analysis are handed the
    // UPDATE_ROW payload byte for byte; **nothing is read from a page to
    // rebuild it**, unlike a record of changed ranges laid over the page's
    // tuple. Written by `WalManager::AppendRow` only where the stream's
    // `update_delta` is set (the setting `wal_update_delta`, on by default)
    // and only where it is shorter than the packed record. **A format
    // event, no superblock moved** (as kinds 38 to 41 and 43): a log that
    // holds none replays on an older build exactly as before, and an older
    // build refuses one at redo, as a page record it has no applier for.
    kDeltaUpdateRow = 45,
    // **A released var-heap slot filled again** (VHEAP-AA-001-S5,
    // `heap-and-tuple.md` §3.4c): VARHEAP_APPEND's payload, a slot and a
    // value of exactly the length the slot held (`varheap::PageRefill`). A
    // kind of its own because VARHEAP_APPEND's redo takes a released slot for
    // one a later record killed, and skips it: under that kind the value
    // would be lost at the next recovery with no error. **No superblock moved
    // for it** (as kinds 35 and 37 to 45): a log that holds none replays on
    // an older build exactly as before, and an older build refuses one at
    // redo, as a page record it has no applier for. The page it leaves is one
    // any build reads.
    kVarHeapRefill = 46,
    // A superseded value's slot given to a value of its length in one write
    // (VHEAP-AA-001-S6, `heap-and-tuple.md` §3.4d): VARHEAP_APPEND's payload, in
    // place of the release and the refill it does without. Apart from kind 46
    // so each one's redo refuses a slot in the other's state. An older build
    // answers it as it does kind 46.
    kVarHeapReplace = 47,
    // INDEX_PAGE_INIT (index.md §12.1's proposal) is not assigned: a new
    // index page leaves a divide holding half the entries, so only a full
    // page image describes it.
};

// The highest assigned type, derived from the last enumerator: `EncodeRecord`
// refuses any type above it, so a stale bound un-assigns whatever was
// appended (RC05's kHeapDeleteUnmark could not be written until 2026-08-12).
// Keep it pinned to the last enumerator; the test that every named type
// encodes proves it.
inline constexpr std::uint8_t kMaxAssignedRecordType =
    static_cast<std::uint8_t>(RecordType::kVarHeapReplace);

bool IsAssignedRecordType(std::uint8_t raw) noexcept;

// TXN_PREPARE and PAGE_HANDOFF (BP-R4): assigned, so no later kind reuses
// their numbers and a cell can still encode one, and refused `Corruption`
// wherever a log is replayed - analysis first, redo behind it.
constexpr bool IsRetiredRecordType(RecordType type) noexcept {
    return type == RecordType::kTxnPrepare || type == RecordType::kPageHandoff;
}

// The six kinds assertion recovery folds (`exec/assertion_replay.hpp`), and
// a mount's redo leaves to it.
constexpr bool IsAssertionRecord(RecordType type) noexcept {
    switch (type) {
        case RecordType::kAssertReserve:
        case RecordType::kAssertCommit:
        case RecordType::kAssertRollback:
        case RecordType::kAssertBuild:
        case RecordType::kAssertDrop:
        case RecordType::kAssertPending:
            return true;
        default:
            return false;
    }
}

// The refusal both replay passes return for a retired kind.
Status RetiredRecordRefusal(const char* pass, RecordType type, Lsn lsn);
const char* RecordTypeName(RecordType type) noexcept;

// ---- Record header -------------------------------------------------------

// **Bytes 4 to 7 are a keyed tag, not a checksum** (WAL-AB-001, wal.md
// §4.2): the low 32 bits of SipHash-2-4, under the segment's `RecordKey`,
// of the record's LSN, the CRC32C of bytes [8, total_len) and `total_len`.
// The CRC is what covers the bytes; the tag is what a party without the
// segment's key cannot compute, so bytes the stream did not write - an
// earlier segment's, in a recycled body, or a client's - are refused.
struct RecordHeaderFields {
    std::uint32_t total_len;  // header + payload + padding to 8 bytes
    std::uint32_t tag;        // RecordTag(key, lsn, crc32c of [8, total_len), total_len)
    Lsn lsn;                  // this record's stream offset
    std::uint64_t txn_id;     // 48-bit, zero-extended; 0 = non-transactional
    std::uint8_t type;        // RecordType
    std::uint8_t flags;       // per-type
    std::uint16_t reserved;   // 0
    PageId page_id;           // target page, kInvalidPageId where N/A
};

inline constexpr std::size_t kRecordTotalLenOffset = 0;
inline constexpr std::size_t kRecordTagOffset = 4;
inline constexpr std::size_t kRecordLsnOffset = 8;
inline constexpr std::size_t kRecordTxnIdOffset = 16;
inline constexpr std::size_t kRecordTypeOffset = 24;
inline constexpr std::size_t kRecordFlagsOffset = 25;
inline constexpr std::size_t kRecordReservedOffset = 26;
inline constexpr std::size_t kRecordPageIdOffset = 28;
// 4+4+8+8+1+1+2+4 = 32, every field naturally aligned, no tail padding.
inline constexpr std::size_t kRecordHeaderSize = 32;

// Where the CRC starts covering: everything from the LSN onward. The
// length is covered by the tag, which takes it as an input.
inline constexpr std::size_t kRecordCrcCoverageOffset = 8;

static_assert(offsetof(RecordHeaderFields, total_len) == kRecordTotalLenOffset);
static_assert(offsetof(RecordHeaderFields, tag) == kRecordTagOffset);
static_assert(offsetof(RecordHeaderFields, lsn) == kRecordLsnOffset);
static_assert(offsetof(RecordHeaderFields, txn_id) == kRecordTxnIdOffset);
static_assert(offsetof(RecordHeaderFields, type) == kRecordTypeOffset);
static_assert(offsetof(RecordHeaderFields, flags) == kRecordFlagsOffset);
static_assert(offsetof(RecordHeaderFields, reserved) == kRecordReservedOffset);
static_assert(offsetof(RecordHeaderFields, page_id) == kRecordPageIdOffset);
static_assert(sizeof(RecordHeaderFields) == kRecordHeaderSize);

// Records are 8-byte aligned, so every LSN is too.
inline constexpr std::size_t kRecordAlignment = 8;
constexpr std::size_t AlignToRecord(std::size_t n) noexcept {
    return (n + kRecordAlignment - 1) & ~(kRecordAlignment - 1);
}

// Widest transaction id a record can name (wal.md section 4.2 / 5.1),
// matching heap::kMaxTrxId.
inline constexpr std::uint64_t kMaxTxnId = (std::uint64_t{1} << 48) - 1;

// Non-transactional records (checkpoint, pad) use this in `txn_id`.
inline constexpr std::uint64_t kNoTxnId = 0;

// ---- The segment's key ---------------------------------------------------

// **The 128-bit key every record of one segment is tagged under**, drawn by
// the device when the segment is created (`LogDevice::DrawRecordKey`) and
// carried by the segment's header. A reader takes it from the header it
// validated, never from a caller (`ScanLog`), so no reader can apply a wrong
// one. **Never printed**: no refusal, view or log line carries a key or a
// tag (wal.md §4.2).
struct RecordKey {
    std::uint64_t k0 = 0;
    std::uint64_t k1 = 0;

    friend constexpr bool operator==(const RecordKey&, const RecordKey&) = default;
};

// A record's tag: the low 32 bits of SipHash-2-4 under `key` of the 16
// bytes `lsn || crc32c || total_len`, each little-endian.
std::uint32_t RecordTag(const RecordKey& key, Lsn lsn, std::uint32_t crc32c,
                        std::uint32_t total_len) noexcept;

// **What the open's scrub leaves at a torn end** (wal.md §4.2): a
// `total_len` of 1 and zeroes, in place of the record header that stood
// there. Not zero, so every later scan still reads the tail as torn;
// refused by the length's test before a tag is looked at, whatever the key.
// A header left there would be a true tag under a key the reopened stream
// keeps, and could stand again under a later run's bytes.
inline constexpr std::uint32_t kTornMarkerTotalLen = 1;

// ---- Encoding ------------------------------------------------------------

// What a caller supplies; `lsn`, `total_len`, and the tag are the codec's
// to compute or take as a parameter.
struct RecordSpec {
    RecordType type = RecordType::kInvalid;
    std::uint64_t txn_id = kNoTxnId;
    PageId page_id = kInvalidPageId;
    std::uint8_t flags = 0;
};

// Bytes a record with this payload occupies, including padding. Callers
// size buffers and check segment fit with this.
std::size_t EncodedRecordSize(std::size_t payload_size) noexcept;

// Writes one record at the front of `out`, stamped with `lsn` and tagged
// under `key`, and returns how many bytes it used. Padding bytes are zeroed so an encoded record is
// a pure function of its inputs (the deterministic simulator compares
// streams byte for byte). Fails with InvalidArgument for an unassigned
// type, a txn_id above kMaxTxnId, or an `out` too small.
StatusOr<std::size_t> EncodeRecord(const RecordKey& key, std::span<std::byte> out,
                                   const RecordSpec& spec, Lsn lsn,
                                   std::span<const std::byte> payload);

// ---- Decoding ------------------------------------------------------------

struct DecodedRecord {
    RecordHeaderFields header;
    std::span<const std::byte> payload;  // view into the caller's buffer

    RecordType type() const noexcept { return static_cast<RecordType>(header.type); }
};

// Reads the record at the front of `in`. Fails with Corruption for a
// length that cannot be right (too small, unaligned, past the buffer) or a
// tag that is not `key`'s for these bytes - both of which recovery reads as
// "the stream ends here", and neither of which is distinguishable from the
// other in a torn tail.
StatusOr<DecodedRecord> DecodeRecord(const RecordKey& key, std::span<const std::byte> in);

// Walks the records in a buffer that starts at `base_lsn`. Next() returns
// nullopt at the durable end: no more bytes, or a record that does not
// decode. `stopped_early()` distinguishes a clean end from a torn tail for
// callers that want to meter it; neither is an error.
class RecordReader {
public:
    RecordReader(const RecordKey& key, std::span<const std::byte> buffer, Lsn base_lsn) noexcept
        : key_(key), buffer_(buffer), base_lsn_(base_lsn) {}

    std::optional<DecodedRecord> Next();

    // Stream offset just past the last successfully decoded record - the
    // durable end of the stream once Next() has returned nullopt.
    Lsn end_lsn() const noexcept { return base_lsn_ + cursor_; }
    bool stopped_early() const noexcept { return stopped_early_; }

private:
    RecordKey key_;
    std::span<const std::byte> buffer_;
    Lsn base_lsn_;
    std::size_t cursor_ = 0;
    bool stopped_early_ = false;
};

// ---- Segment header ------------------------------------------------------

struct SegmentHeaderFields {
    std::uint64_t magic;
    std::uint32_t format_version;
    std::uint32_t core_id;
    std::uint64_t segment_no;
    Lsn start_lsn;         // stream offset of this segment's first byte
    std::uint32_t crc32c;  // over bytes [0, 32) and [36, kSegmentUsedSize)
    std::uint32_t reserved;
    RecordKey record_key;     // every record of this segment is tagged under it
    std::uint64_t volume_id;  // the superblock's: whose log this segment is
};

inline constexpr std::size_t kSegmentMagicOffset = 0;
inline constexpr std::size_t kSegmentFormatVersionOffset = 8;
inline constexpr std::size_t kSegmentCoreIdOffset = 12;
inline constexpr std::size_t kSegmentNoOffset = 16;
inline constexpr std::size_t kSegmentStartLsnOffset = 24;
inline constexpr std::size_t kSegmentCrcOffset = 32;
inline constexpr std::size_t kSegmentReservedOffset = 36;
inline constexpr std::size_t kSegmentRecordKeyOffset = 40;
inline constexpr std::size_t kSegmentVolumeIdOffset = 56;
// 40 bytes of version 2's header, a 16-byte key and an 8-byte identity.
inline constexpr std::size_t kSegmentUsedSize = 64;

static_assert(offsetof(SegmentHeaderFields, magic) == kSegmentMagicOffset);
static_assert(offsetof(SegmentHeaderFields, format_version) == kSegmentFormatVersionOffset);
static_assert(offsetof(SegmentHeaderFields, core_id) == kSegmentCoreIdOffset);
static_assert(offsetof(SegmentHeaderFields, segment_no) == kSegmentNoOffset);
static_assert(offsetof(SegmentHeaderFields, start_lsn) == kSegmentStartLsnOffset);
static_assert(offsetof(SegmentHeaderFields, crc32c) == kSegmentCrcOffset);
static_assert(offsetof(SegmentHeaderFields, record_key) == kSegmentRecordKeyOffset);
static_assert(offsetof(SegmentHeaderFields, volume_id) == kSegmentVolumeIdOffset);
static_assert(sizeof(SegmentHeaderFields) == kSegmentUsedSize);

// One 4 KiB block, so the first record starts at a device-friendly
// boundary and no record ever shares a block with the header.
inline constexpr std::size_t kSegmentHeaderSize = 4096;
static_assert(kSegmentUsedSize <= kSegmentHeaderSize);

inline constexpr std::uint64_t kSegmentMagic = 0x314C41575344584BULL;  // "KXDSWAL1"
// 2 since 2026-08-12: AS6a's `group_id` (AssertEntryPayload 16 -> 20 bytes)
// and RC03's UNDO_WRITE correction moved payload offsets, so a version-1
// stream cannot be decoded.
//
// 3 (WAL-AB-001): the header carries the segment's `RecordKey` and the
// volume's identity, its CRC covers them, and a record's bytes 4 to 7 are a
// tag under that key instead of a CRC32C. A version-2 stream's records all
// fail the tag, so it is refused by its version at the header.
inline constexpr std::uint32_t kSegmentFormatVersion = 3;

// The oldest stream this build reads, raised with kSegmentFormatVersion while
// no compatibility promise exists: without the floor an older segment would
// be accepted and its records misread.
inline constexpr std::uint32_t kMinReadableSegmentFormatVersion = 3;
static_assert(kMinReadableSegmentFormatVersion <= kSegmentFormatVersion);

// Zeroes the block and writes the header into it. `out` must be at least
// kSegmentHeaderSize bytes.
Status EncodeSegmentHeader(std::span<std::byte> out, const SegmentHeaderFields& fields);

// Fails with Corruption on a bad magic, a CRC mismatch, or a
// format_version outside [kMinReadableSegmentFormatVersion,
// kSegmentFormatVersion] - refused rather than misparsed. **The version is
// read before the CRC is tested**: an older header's CRC covers fewer bytes,
// so it is tested by its own rule and then refused by its version, by name.
StatusOr<SegmentHeaderFields> DecodeSegmentHeader(std::span<const std::byte> in);

}  // namespace kds::wal
