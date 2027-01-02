#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>

#include "kds/base/status.hpp"
#include "kds/storage/btree/btree_page.hpp"
#include "kds/storage/heap/heap_page.hpp"
#include "kds/storage/insert_placement.hpp"
#include "kds/storage/page_store.hpp"
#include "kds/storage/visit.hpp"

// The clustered B+ tree: a relation whose `sys.tables.clustered_type` is
// `kBtree` stores its tuples in this tree's leaves, rooted at the same
// `desc_page_id` a heap-clustered relation roots its chain at.
//
// ---- What this is, next to heap_chain.hpp -------------------------------
//
// A heap-clustered relation is a linked list of pages: point lookup by tuple key
// is O(pages), and a range scan has to start at the head. This is the
// same tuple storage with an index above it - the
// leaves *are* heap pages (heap_page.hpp's CreateEmptyAs under a
// kBtreeLeaf header), linked by the same `next_page_id`, holding the same
// slotted tuples with the same MVCC header. What is added is the internal
// levels (btree_page.hpp), which turn a tuple key lookup into O(log n) page
// fetches and let a range scan start at the first qualifying leaf.
//
// Reusing the leaf body rather than defining a second tuple format is
// deliberate and load-bearing: `heap::PageView` insert/read/overwrite/
// delete-mark and `exec::EncodeRow`/`DecodeRow` apply to a leaf verbatim.
// A clustered-btree relation is therefore not a second storage engine,
// it is the heap with a directory over it. What differs is where a row
// goes and how its insert is logged (below).
//
// ---- A leaf is in key order by placement (BD-R1, BD-R2) -----------------
//
// `instructions/v3.0.0/workorder-bd-sorted-leaf-named-keys.md`. A row takes
// the slot its key sorts to (`heap::PageView::InsertTupleAt`): the
// directory entries after it move up one, no tuple byte moves, and every
// keyed slot of a leaf - live and delete-marked - ascends by Keystone id,
// whatever order keys arrive in and at every core count. That is the
// premise the `ORDER BY <tuple key>` elision reads, and `SearchLeaf` below is the
// one binary search every caller asks. An insert logs `BTREE_INSERT`, whose
// redo shifts as the placement did.
//
// **A full leaf with a retired slot is first compacted in place** when the
// result fits (`CompactLeafAndInsert`, BH-S5); otherwise **it grows three
// ways**. Every page a split or a compaction writes is logged as an image
// in one `BTREE_SPLIT` record that carries the row (BD-R12):
//
//   - **append** - the id sorts above every key the leaf holds: a new leaf
//     whose low key is the id, nothing moved, the old leaf linked to it and
//     the id copied up as the parent's separator;
//   - **insertion point** - the rightmost leaf, the id below one of its
//     keys: the id opens the new leaf and the keys above it move there, so
//     the left leaf stays full (BD-Q11 (a));
//   - **median** - any other divide (`SplitLeafAndInsert`): the keys cut at
//     their median, the upper half moved to a new leaf;
//   - **run** - only under `leaf_division_cut = run` (`LeafDivisionCut`
//     below), a leaf with a right sibling whose incoming id ends a run of
//     keys: the cut falls just above the id, so the id stays as the old
//     leaf's top key, every key above it moves, and the run's next id takes
//     the append shape.
//
// A divide or a compaction moves the old leaf's `page_epoch` one past
// its value, and a separator sorting
// inside a full internal node divides that node. docs/spec/heap-and-tuple.md
// section 4.1 carries why a divide keeps invariants 2 and 3.
//
// Two consequences worth stating because they are easy to assume away:
//
//   1. **A placement, a compaction and a divide move rows; nothing
//      rewrites a `min_key`**, so a leaf's `min_key` is immutable exactly as
//      a heap page's is (invariant 2). A `(page, slot)` is therefore true
//      only under the leaf's hold (`Location`).
//   2. Leaves are never merged. A deleted row's bytes come back only once
//      its slot is retired (a rollback, or the engine's retire) and its full leaf is
//      compacted before a split; a delete-marked row keeps its bytes.
//

// ---- Structural changes are reported, not logged here -------------------
//
// This file mutates pages; it does not know about the WAL. An insert
// reports every page it created or restructured (`InsertPlacement::
// changes()`) and the caller emits the split's one record. Same division
// as heap_chain.hpp, where `linked_from` and `grew_chain` exist for
// exactly that.
//
// ---- Concurrency: one page at a time, and one window that is checked ---
//
// No synchronisation of its own, like heap_chain.hpp: a descent takes and
// releases each page through the `PageStore`, and the pin and the page
// latch ride in the `PageRef` it holds (`page.md` §6 - the latch is held
// by a *core*, so it serialises cores as readily as tasks on one). There
// is still **no latch coupling and no B-link right-link protocol**: a
// descent holds two pages at once only in the coverage check (its leaf and
// the right sibling, read rightward), and an internal node is read and let
// go before its child is asked for. At the leaf level a descent that
// finds its leaf no longer covers the key **moves right** along the leaf
// chain before it starts over (DK's D2): the low key it passes never
// moves, so the walk needs no coupling, and no internal node gains a link.
//
// A write runs where the session is (AT-S5), so two cores reach one
// relation's leaves, and one place in this file depends on that: **the
// window between a parent's read and its leaf's fetch**, which a write
// descent crosses holding nothing - it takes the leaf exclusive at once
// below a level-1 node, and at a root leaf drops its shared hold before
// asking for it exclusive, because the page latch is never upgraded.
// `DescendTo` carries the window's whole account; what closes it is that a
// leaf's coverage
// interval can shrink in exactly one way, and that way rewrites the leaf's
// own `next_page_id`.
//
// **What is still owed to the single-core reading** is the *absence* of a
// protocol rather than any particular line: a reader holds one page's
// share while it reads, and nothing here reasons across two pages without
// holding both - but one: D2's move right trusts, after both pages are
// released, the right leaf's `min_key` it read with both held, which is
// sound only because a `min_key` never moves. A structural change that had to be seen atomically across
// levels - a merge, a rebalance - would need the coupling this file does
// not have, and none exists.

namespace kds::btree {

// The descent's depth bound and the shape an insert reports back live in
// insert_placement.hpp: `kMaxBtreeDepth`, `InsertPlacement`.

// Where a tuple lives, and the leaf it lives in, **held**: what a descent
// hands back to a reader or a writer.
//
// **`slot` is true only while `leaf` is held** (AT-0 item 12). Another
// core's insert below the row shifts it a slot up (BD-R2), and a divide
// rebuilds the leaf and renumbers its slots (`SplitLeafAndInsert`), so a
// `(page_id, slot)` read after the hold is
// gone can name a different row: a point read answers zero rows through
// its residual, a point write declines the row it was sent to, an FK check
// decides on another row. Read or write the slot through `leaf`, and never
// re-fetch `page_id` to reach it. `leaf` is a `PageRef` - the pin and the
// page latch (AM-S1) - and every other site in the engine cites this
// comment rather than restating it.
struct Location {
    PageId page_id = kInvalidPageId;
    std::uint16_t slot = 0;
    storage::PageRef leaf;
};

// **Where a leaf with a right sibling divides** (`leaf_division_cut`,
// goal run G1796789916324; BTREE-AA-002's candidate C2 behind a setting).
// `kMedian` is BD-Q11 (a)'s rule and what a process that sets nothing uses; a
// server sets `kRun` by default. `kRun` cuts just above the
// incoming id when that id ends a run: it has a key below it in the leaf, a
// key above it, and the gap up to that next key is more than twice the span
// from the leaf's lowest key to the id (`kRunGapFactor`). Keys issued in
// ascending order inside key groups - an order's lines under each district -
// meet it at each group's top; keys spread evenly do not, and take the
// median. **Any cut is a division BD-R1 and invariants 2 to 4 admit**: the
// cut is in `(0, merged.size())`, each half fits one leaf, the old leaf
// keeps its `min_key` and the new one's is the smallest key moved. The cut
// is not in the split's record, and redo lays the images whatever it was.
//
// Process-wide, set once at start before any core runs a statement
// (`Expeditor::Open`) and read relaxed: every tree of the process divides
// by one rule. A test sets it and puts it back.
enum class LeafDivisionCut : std::uint8_t { kMedian = 0, kRun = 1 };
inline constexpr std::uint64_t kRunGapFactor = 2;
void SetLeafDivisionCut(LeafDivisionCut cut) noexcept;
LeafDivisionCut GetLeafDivisionCut() noexcept;

// **Where `id` sits among a leaf's keyed slots** (BD-R2,
// `instructions/v3.0.0/workorder-bd-sorted-leaf-named-keys.md`).
//
// Every keyed slot of a leaf ascends by Keystone id - live rows and
// delete-marked rows alike - because a row is placed at the slot its key
// sorts to and a divide writes each half back in key order. A retired slot
// carries no key and sits anywhere. So one binary search answers what an
// insert, a lookup, redo's BTREE_INSERT and recovery undo's re-find ask: is
// the key present, and where would it go. `at` is the first keyed slot whose
// key is at or above `id`, or `slot_count()` when there is none - the slot
// a placement takes, so redo checks a record's slot against it.
struct LeafPosition {
    std::uint16_t at = 0;
    bool present = false;  // the key at `at` is `id`
};
StatusOr<LeafPosition> SearchLeaf(heap::PageView& leaf, std::uint64_t id);

// The duplicate a named key meets (BD-R5's first reason): *"duplicate tuple
// key k"*, or *"... k: held by a deleted row whose key is not free yet"*
// for a delete-marked row. Since KEY-AA-001 a tombstone whose deleter has
// decided is no duplicate on a btree - the row is placed over it
// (`BtreeInsert`'s `over_tombstone`) - so the second text is what a caller
// that cannot place over one answers: no undo log to record the rebind in,
// a deleter still in flight, or a heap whose slot a reader is still owed.
Status DuplicateKey(std::uint64_t id, PageId leaf_id, std::uint16_t slot, bool deleted);

// Formats `page` as a brand-new relation's root: an empty leaf with
// min_key 0, so a relation that never outgrows one page is exactly one
// page, the same as a heap-clustered one. The tree gains its first
// internal level only when this leaf splits. `owner_oid` (page.md §2a) is
// the relation's oid, stamped into this and every page the tree ever
// creates — not defaulted, because a clustered tree always has a relation.
Status FormatRoot(std::span<std::byte, kPageSize> page, std::uint64_t owner_oid);

// **Whether a full leaf's tombstone may go** (KEY-AA-001, proof RT1, RT6;
// `docs/spec/heap-and-tuple.md` §4.1e). An insert that finds its leaf full
// asks this of every delete-marked slot there, under the leaf's exclusive
// hold and before anything is written - so the judge's answer and the slot
// it was given are one moment's (RT2). A tombstone answered retirable is
// dropped by the compaction as a retired slot is, in place of a split. The
// judge owns what this layer cannot: whether `deleter` is resolved for every
// reader, and the spilled values `payload` names, which its caller releases
// once the placement reports them dropped (`InsertPlacement::retired`) and
// its record is logged. An answer of true for a leaf that is then not
// rebuilt retires nothing; the placement says 0.
class TombstoneJudge {
public:
    virtual bool Retirable(std::uint64_t deleter, std::span<const std::byte> payload) = 0;

protected:
    ~TombstoneJudge() = default;
};

// Inserts `payload` (whose leading Keystone word must carry `id`) into the
// tree rooted at `root`, at the slot `id` sorts to, splitting and growing as
// needed. **The one door a row comes through** (BD-R6): any id, issued or
// named - the issue-under-hold doors BB-R1 asked for are deleted with it.
//
// Fails with:
//   AlreadyExists  a tuple in the target leaf already carries `id`: live,
//                  or delete-marked without `over_tombstone`
//                  (`DuplicateKey`'s text says which)
//   OutOfRange     `id` is below the target leaf's min_key (invariant 3)
//   OutOfSpace     the leaf is full, `id` sorts inside it, and it holds
//                  fewer than two live tuples, so no division makes room;
//                  or a tuple no empty leaf could hold
//   Corruption     the payload is too short for a Keystone word, its id
//                  disagrees with `id`, or the descent exceeded
//                  kMaxBtreeDepth / hit a page of the wrong type
//   ...            whatever the store reports when a page cannot be
//                  allocated
//
// **A split claims every page it creates before it writes one**
// (`PageStore::ClaimNew`), so a store that cannot grow, or a free map it
// cannot read, refuses the insert with the tree as it was; the claims go
// back. On a later failure nothing is reported as structural, but pages
// *may* already have been allocated, and none is freed here - a free needs
// BF-R4's replay gate. The new leaf a failed promotion leaves is linked
// into the leaf chain on a dividing split and reached by no descent; an append split's
// new leaf, and any internal node the promotion created, are reached by
// neither. A dropped relation's reclaim follows the leaf chain, so it frees
// the first; the rest is a stated leak (`drop-table.md` DT1).
//
// `anchor_page` is the anchor a growth pins (`UnlatchedPin`), and the one a
// restart re-reads the clustered root from when the root it was given is
// marked grown over (FX-S1); none pins nothing and re-reads nothing.
//
// **`over_tombstone`** (KEY-AA-001, proof IO-1, IO-2): where the key's slot
// is delete-marked, nothing is written and the placement comes back OK with
// `tombstone` set, the leaf held exclusive in `held`. The caller owns the
// rest under that hold - whether the deleter has decided, the undo record,
// the two page writes - because each needs the transaction manager, which
// this layer does not have. Off, a tombstone is `AlreadyExists`.
//
// **`retire`** (proof RT6): the judge a full leaf's delete-marked slots are
// put to before the leaf is split; none, and a tombstone is moved or kept as
// any keyed slot is.
StatusOr<storage::InsertPlacement> BtreeInsert(storage::PageStore& store, PageId root,
                                                std::uint64_t id,
                                                std::span<const std::byte> payload,
                                                std::uint64_t trx_id,
                                                std::uint64_t owner_oid,
                                                PageId anchor_page = kInvalidPageId,
                                                bool over_tombstone = false,
                                                TombstoneJudge* retire = nullptr);

// Descends to the leaf that owns `id` and finds its live slot. This is the
// point-lookup the whole structure exists for: O(depth) page fetches plus
// one leaf scan, against the heap chain's O(pages).
//
// Fails with NotFound if no live tuple in that leaf carries `id` - which,
// because the descent is exact, means the row does not exist. The answer
// is **authoritative**: the tree is the relation's storage, not a hint
// over it - and so is the payload, because the leaf comes back held.
//
// `access` is how the leaf is held: `kRead` shared, `kWrite` exclusive and
// marked dirty, for a caller that writes the slot it was handed. A writer
// must ask for `kWrite` rather than re-fetch: the latch is never upgraded,
// so dropping a shared hold to take an exclusive one reopens the window
// `Location` exists to close.
//
// `anchor_page` is the one a stale `root` is re-read from, as
// `BtreeInsert`'s is (FX-S1), asked by a `kWrite` lookup only: a read moves
// right from the named root itself.
StatusOr<Location> BtreeLookup(storage::PageStore& store, PageId root, std::uint64_t id,
                               storage::PageAccess access = storage::PageAccess::kRead,
                               PageId anchor_page = kInvalidPageId);


// Calls `fn` once per slot of every leaf, left to right - which is tuple key
// order page by page, and within a leaf slot order, which is key order on
// every leaf (BD-R1). Signature matches heap::ChainVisit deliberately, so a
// caller can hand the same lambda to either - `access` and the
// VisitControl contract included, with the same meaning and the same
// consequence for getting either wrong. kStop ends the walk with
// Status::OK() and leaves the remaining leaves unread.
// The leaf that holds `id`, or that *would* hold it - the descent alone,
// without asking whether the key is present.
//
// It exists for a range: `WHERE id BETWEEN low AND high` on a clustered
// relation should start at `low`, not at the leftmost leaf. Walking from the
// head and stopping at the tail reads everything before the range, which for
// a uniformly drawn bound is half the relation.
//
// The distinction from BtreeLookup is the whole point: a lookup answers
// NotFound when the key is absent, and a range's low bound very often is.
//
// `access` is a read's: `kRead`, or `kHint` for a descent made so that a
// later one finds its pages resident (`docs/spec/page.md` §12.3).
StatusOr<PageId> BtreeSeekLeaf(storage::PageStore& store, PageId root, std::uint64_t id,
                               storage::PageAccess access = storage::PageAccess::kRead);

// **The first page on `id`'s path that is not in the pool** (IO-AF-001,
// `docs/spec/page.md` §12.1): an inner page, or the leaf, named one level
// above it. `kInvalidPageId` where every page of the path is resident, the tree
// is one resident leaf, or a page does not read as the path's. `[low, end)` is
// the keys the answer holds for, so a caller with sorted keys asks once a page.
// Reads no device, fetches no leaf below the root and leaves no note.
//
// **A place to start a read and nothing else** `[quiet-wrong]`: no coverage is
// checked, so the page may have been divided or freed since.
struct ColdPage {
    PageId page = kInvalidPageId;
    bool leaf = false;  // named by a level-1 node; else what lies below is not known yet
    std::uint64_t low = 0;
    std::uint64_t end = 0;
};
ColdPage BtreeNameColdPage(storage::PageStore& store, PageId root, std::uint64_t id);

// A leaf, fetched and held, with its id.
struct HeldLeaf {
    PageId id = kInvalidPageId;
    storage::PageRef ref;
};

// The leaf that holds the greatest keys at or below `key`, fetched under
// `access` and **held** (CV O2, the reverse walk's step).
//
// A read descent may land one leaf short of `key`'s, a split having moved
// the top of the range right after the parent was read, and a walk that
// goes left would then never see what moved. So the leaf is asked, while it
// is held, whether its right neighbour's `min_key` is above `key` - a
// leaf covers `[min_key, right sibling's min_key)`, both ends immutable
// (invariant 2) - and the walk moves right until it is. Holding a leaf and
// asking its right neighbour is the order a forward walk takes, so it
// closes no latch cycle. Every key at or below `key` the tree held before
// the call is in the leaf returned or to its left.
StatusOr<HeldLeaf> BtreeFetchLeafAtOrBelow(storage::PageStore& store, PageId root,
                                           std::uint64_t key, storage::PageAccess access);

// BtreeVisit, starting at a given leaf rather than the leftmost one.
//
// `first_leaf` comes from BtreeSeekLeaf. Everything else is identical -
// including that a `kStop` never fetches the leaves to its right, which is
// what lets a range end at its high bound.
Status BtreeVisitFrom(
    storage::PageStore& store, PageId first_leaf, storage::PageAccess access,
    const std::function<StatusOr<storage::VisitControl>(PageId, heap::PageView&, std::uint16_t)>&
        fn);

Status BtreeVisit(
    storage::PageStore& store, PageId root, storage::PageAccess access,
    const std::function<StatusOr<storage::VisitControl>(PageId, heap::PageView&, std::uint16_t)>&
        fn);

// The leftmost leaf - where a full walk starts. BtreeVisit descends
// through it; exposed for callers that own the page loop themselves
// (exec's RunWalkStep).
StatusOr<PageId> BtreeLeftmostLeaf(storage::PageStore& store, PageId root);

// A leaf, fetched under `access` and checked to be one: the page a leaf
// walk reads its slots from, whether `BtreeVisitLeafPage` drives the slot
// loop or the caller does (the step VM's walk, BM-R5). A page of another
// type is `Corruption`, naming it.
StatusOr<storage::PageRef> BtreeFetchLeaf(storage::PageStore& store, PageId leaf,
                                          storage::PageAccess access);

// One leaf of the walk BtreeVisit makes: calls `fn` per slot of exactly
// `leaf`, under the same visitor contract, and returns the right sibling
// the walk continues at - kInvalidPageId when `fn` stopped the walk or
// this is the rightmost leaf. The leaf's pin is held only inside this
// call, so the gap between two calls is a legal suspension point, and the
// caller owns the cycle guard the whole-chain forms apply
// (storage::PageChainGuard).
StatusOr<PageId> BtreeVisitLeafPage(
    storage::PageStore& store, PageId leaf, storage::PageAccess access,
    const std::function<StatusOr<storage::VisitControl>(PageId, heap::PageView&, std::uint16_t)>&
        fn);

// Levels from root to leaf inclusive: 1 while the root is still a leaf.
// For DESCRIBE/SHOW and tests, not a hot path.
StatusOr<std::uint16_t> BtreeHeight(storage::PageStore& store, PageId root);

// Leaves in the tree, counted off the level-1 nodes' children: no leaf is
// read, so the cost is about one page in some hundreds of the tree's. A heap's
// pages, which have no node over them, are counted along their chain. No
// snapshot: a split of an inner node, or a root grown, between two of its
// reads leaves the moved half's leaves uncounted.
// Same audience as BtreeHeight().
StatusOr<std::uint32_t> BtreeLeafCount(storage::PageStore& store, PageId root);

// **The unlink of an emptied leaf** (BTREE-AB-001 F3,
// `heap-and-tuple.md` §4.1e and §5; the proof is
// `instructions/v3.6.0/btree-ab-001-s2-proof.md` §2, U1 to U4). Takes
// `leaf`'s left sibling, `leaf` and its level-1 parent exclusive, in that
// order, and, where `leaf` still holds no keyed slot, its parent's entry
// for it names it with the left sibling immediately to its left and the
// left sibling links to it: removes the entry, links the left sibling to
// `leaf`'s right neighbour and marks `leaf` removed, keeping its right link.
// The three pages come back held and written, for the caller to log as one
// `BTREE_UNLINK` under the holds (`storage::LogBtreeUnlink`). `std::nullopt`
// is an unlink abandoned with nothing written: a root leaf, a parent's
// leftmost child (the relation's head among them), a leaf no longer empty,
// or a route that moved. The caller holds no page of the tree on entry.
struct UnlinkedLeaf {
    PageId left = kInvalidPageId;
    PageId leaf = kInvalidPageId;
    PageId parent = kInvalidPageId;
    PageId right = kInvalidPageId;  // the left sibling's new link; may be invalid
    // The left sibling, the leaf, the parent, held exclusive in that order.
    std::array<storage::PageRef, 3> held;
};
StatusOr<std::optional<UnlinkedLeaf>> BtreeUnlinkLeaf(storage::PageStore& store, PageId root,
                                                      PageId anchor_page, PageId leaf);

}  // namespace kds::btree
