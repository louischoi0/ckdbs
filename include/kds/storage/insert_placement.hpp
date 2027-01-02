#pragma once

#include <array>
#include <atomic>
#include <optional>
#include <cstdint>
#include <span>
#include <vector>

#include "kds/base/common.hpp"
#include "kds/base/status.hpp"
#include "kds/storage/page_store.hpp"

// What one clustered-tree insert did: where the tuple landed, and every page
// the insert created or restructured on the way.
//
// It is deliberately a value with an inline array and no allocation: an
// insert is the hot path, and the bound is small and known
// (kMaxStructuralChanges, derived below).

namespace kds::storage {

// Deepest root-to-leaf path a B+ tree descent will follow before declaring
// the tree corrupt. With the internal node's 678-entry fanout, depth 4
// already addresses more leaves than there are page ids, so this is a
// cycle guard rather than a capacity limit - the same role kMaxPageWalkLength
// plays for the heap chain. **The index tree can reach it**, its fanout being
// two at its widest entry, and refuses the growth (index_tree.cpp's
// `SecureParents`). Lives here, not in btree.hpp, because the
// structural-change bound below is derived from it.
inline constexpr std::uint16_t kMaxBtreeDepth = 16;

// How many times a write descent may start over, having found its leaf no
// longer covers its key and spent its hops right (`kMaxLeafHops` below),
// before it gives up and asks the caller to retry (AT-S5c for the clustered
// tree, AT-S15 for the index tree). Each tree's `DescendTo` carries its own
// progress argument; the bound is here so that a pathological stream of
// splits - or a stale root the hops cannot cross, which fails the same way
// every attempt - ends in a refusal a client can read rather than in a loop
// nothing reports.
inline constexpr int kMaxDescentRestarts = 4;

// How many times one descent attempt may move right along the leaf chain,
// having found its leaf no longer covers its key, before it starts over
// from the root instead (DK's D2, `workorder-dk-descent-low-key.md` DK-Q4).
// A hop cannot loop - each strictly raises the low key, and a hop onto a
// leaf the retire unlinked restarts the descent - so this bounds the walk's length, not a cycle: past it a restart
// re-reads the routing, which a long walk says has moved a lot.
inline constexpr int kMaxLeafHops = 8;

// **A structural refusal, noted for the statement** (BA-S14, BA-R11). The
// four clustered-tree sites that give up a stale descent - descend, parent,
// secure and lookup - mark the calling thread before they return their `TxnConflict`, so the
// dispatcher can tell that refusal from a lock's or a write conflict's,
// which carry the same code. A reactor runs one statement at a time, so a
// thread-local is per statement: the dispatcher clears it before a
// statement runs and reads it after. **A caller that recovers from the
// refusal clears it** (a scan or walk fallback, the named-key pre-check),
// or a later, unrelated `TxnConflict` of the same statement would be
// re-run as though it were this one. The index tree's three sites do not
// mark: their refusal comes during index maintenance, after the row is
// placed, and a re-run would leave earlier indexes' entries behind.
namespace detail {
inline thread_local bool g_structural_refusal = false;
}  // namespace detail
inline void NoteStructuralRefusal() noexcept { detail::g_structural_refusal = true; }
inline bool StructuralRefusalNoted() noexcept { return detail::g_structural_refusal; }
inline void ClearStructuralRefusal() noexcept { detail::g_structural_refusal = false; }

// **A test seam: the next `n` root growths of any clustered tree are refused
// as grown over** (BTREE-AC-001 Q1 (b)), as though another core had grown
// a level over the root this descent read. It reaches `SecureParents`'
// refusal, its tally and its note, without a race a run may not meet; the
// tree is not touched, so the re-run grows the root. Process-wide, because
// a rig's reactors are not the thread that arms it. Zero in production,
// and read only where a tree is about to grow a level.
namespace detail {
inline std::atomic<int> g_forced_grown_over_for_test{0};
}  // namespace detail
inline void ForceGrownOverForTest(int n) noexcept {
    detail::g_forced_grown_over_for_test.store(n, std::memory_order_relaxed);
}
inline bool TakeForcedGrownOverForTest() noexcept {
    int n = detail::g_forced_grown_over_for_test.load(std::memory_order_relaxed);
    while (n > 0 && !detail::g_forced_grown_over_for_test.compare_exchange_weak(
                        n, n - 1, std::memory_order_relaxed)) {
    }
    return n > 0;
}

// One insert records at most: the new page, the old page whose link moved,
// **two** nodes per level it propagated a split back up (`depth <=
// kMaxBtreeDepth - 1`, since depth indexes a kMaxBtreeDepth-element path),
// and one new root.
//
// Two per level: a full internal node is *divided* - its upper half moved
// to a new node and the lower half written back - so both pages change and
// both need an image. The no-movement right split touches only one; this
// bound covers the worse of the two.
inline constexpr std::size_t kMaxStructuralChanges =
    2 + 2 * (static_cast<std::size_t>(kMaxBtreeDepth) - 1) + 1;

struct InsertPlacement {
    PageId page_id = kInvalidPageId;  // the page the tuple landed in
    std::uint16_t slot = 0;           // its slot within that page

    // Set when a B+ tree grew a level: the caller must repoint the
    // relation's anchor at it, inside the split's own record
    // (`CommandDispatcher::LogSplit`, `Catalog::StageAnchorRoot`). Returned
    // rather than written by the storage layer because that layer has no
    // catalog - and because a root published before its contents are
    // logged is a root recovery cannot reach.
    PageId new_root = kInvalidPageId;

    // **The key's slot holds a tombstone, and nothing was written**
    // (KEY-AA-001, `BtreeInsert`'s `over_tombstone`): `page_id` and `slot`
    // name the delete-marked row, its leaf is in `held`, and the caller
    // places the row as that slot's next version - or refuses - under the
    // hold. The tombstone's whole version state, read under that hold.
    struct Tombstone {
        std::uint64_t deleter = 0;         // the slot's writer: who delete-marked it
        std::uint64_t undo_ptr = 0;        // the link the tombstone carries
        std::vector<std::byte> image;      // its bytes, from the Keystone word
        // The insert-over undo record's pointer, once the caller appended
        // it: what the slot is stamped with and what the row's records name.
        std::uint64_t placed_undo_ptr = 0;
    };
    std::optional<Tombstone> tombstone;

    // **The tombstones a full leaf's compaction dropped** (KEY-AA-001, proof
    // RT6, `btree::TombstoneJudge`): every one the judge answered retirable,
    // or 0 where the leaf was not rebuilt. The rebuilt page is an image of
    // the placement's one `BTREE_SPLIT`, which is their retire's record; the
    // caller releases their spilled values after it is logged (RT3).
    std::uint16_t retired = 0;

    // Every page a split wrote, by id. Each is an image in the split's one
    // `BTREE_SPLIT` record, which carries the row too (BD-R12), so an id is
    // all the caller needs: no page of a split is described by a
    // `PAGE_INIT`.
    std::array<PageId, kMaxStructuralChanges> structural{};
    std::uint8_t n_structural = 0;

    // **The pages the insert changed, still held** (AT-S21, `wal.md` §8-1):
    // the page the tuple landed in and every page it rewrote that another
    // writer could reach - the leaf and the parents `SecureParents` took.
    // A page the insert created needs no hold of its own: it is reachable
    // only through one of these. The caller appends and stamps every record
    // naming them, then drops the holds - before a commit's durability wait,
    // which must not run under a latch. Empty on a placement that holds
    // nothing.
    std::vector<PageRef> held;
    // A split that grew a root: its anchor's `UnlatchedPin`.
    UnlatchedPin anchor;

    // The pages of the split's one `BTREE_SPLIT`. Empty for the
    // overwhelmingly common insert that just filled a slot.
    std::span<const PageId> changes() const {
        return std::span<const PageId>(structural.data(), n_structural);
    }
    bool restructured() const { return n_structural > 0; }

    void Record(PageId changed) {
        // Bounded by kMaxStructuralChanges above, which is a derivation and
        // not a hope. Dropping a change silently would be a page mutated
        // with no record describing it - the exact hole the WAL exists to
        // close - so this deliberately has no "if full, skip" arm.
        structural[n_structural++] = changed;
    }
};

}  // namespace kds::storage
