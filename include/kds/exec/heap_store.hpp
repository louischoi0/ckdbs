#pragma once

#include <cstdint>
#include <deque>
#include <mutex>
#include <optional>
#include <set>
#include <span>
#include <unordered_map>
#include <vector>

#include "kds/base/common.hpp"
#include "kds/base/status.hpp"
#include "kds/catalog/schema.hpp"
#include "kds/storage/btree/btree.hpp"
#include "kds/storage/heap/rowid.hpp"
#include "kds/storage/insert_placement.hpp"
#include "kds/storage/page_store.hpp"
#include "kds/txn/read_view.hpp"

// **A heap relation's rows** (DN, `docs/spec/heap-and-tuple.md` §3.1b): a
// chain of `kHeapData` pages from `desc_page_id`, linked through each page's
// `next_page_id`, its rows in no key order, each at a rowid
// (`heap::EncodeRowid`) that never changes while the row lives (an `UPDATE`
// is in place, invariant 13). A key access is the Keystone index's descent
// and the rowid's one page; a walk is the chain in page order, which is the
// btree's leaf walk over these pages (`btree::BtreeVisit` and its siblings
// take a data page as a leaf), and a key-ordered descent refuses one.
//
// **A rowid is resolved, never trusted** (DN-R3): every fetch by rowid
// checks the slot holds a tuple whose Keystone is the one the caller is
// after, and answers `NotFound` otherwise - so an entry that outlived its
// slot (DN-R2's defect) is a miss, never another row.
//
// Concurrency: the functions take page latches through the store, one data
// page at a time but for a growth, which holds the pages it creates and then
// the one page that links to them (a new page is reachable by no one else, so
// the order cannot cycle).
// `HeapSpace` is the instance's, under its own mutex; nothing it holds is
// authoritative, and every hint it gives is verified under the page's
// exclusive latch before a row is placed by it.

namespace kds::exec {

// The instance's placement hints for every heap relation (DN-Q7 (a)): the
// page each core fills with the empty one linked after it, and the slots the
// slot release found free. Memory only - a restart forgets them, a slot
// release finds the free slots again, and a core with no page fills the
// head's chain from the head.
class HeapSpace {
public:
    struct Filling {
        PageId current = kInvalidPageId;
        PageId next = kInvalidPageId;  // linked after `current`, empty until it fills
    };
    Filling FillingOf(std::uint64_t oid, std::uint32_t core) const;
    void SetFilling(std::uint64_t oid, std::uint32_t core, Filling pages);
    std::optional<heap::Rowid> TakeFree(std::uint64_t oid);
    void AddFree(std::uint64_t oid, heap::Rowid rowid);
    // A relation gone: its hints and its queue entry, which name pages a
    // reclaim frees.
    void Forget(std::uint64_t oid);

    // **The slot release's queue** (DN-R2): a relation a delete or a
    // taken-back insert left a slot to release in. Noted by the writer,
    // taken by the release's driver, one job a relation; a relation
    // noted twice before it is taken is queued once.
    void NoteDead(std::uint64_t oid);
    // A `DELETE`'s: its relation queued as above, and its key noted below.
    void NoteDead(std::uint64_t oid, std::uint64_t key);
    std::optional<std::uint64_t> TakeDead();

    // **The deleted keys whose Keystone entries go ahead of that release**
    // (`PurgeKeystoneEntries`): a queue's consumers delete at the head of a
    // window every one of them reads, and the release, which walks the whole
    // relation, leaves those entries in the way for a whole pass. Noted by
    // the `DELETE` with its relation, taken by the same driver a **run** at
    // a time: `dead_run` keys of one relation inside `kDeadRunSpan` ids, so a
    // few leaves are rewritten for many entries. Scattered deletes make no
    // run and are left to the release. A note is a hint: past `kMaxDeadKeys`
    // it is dropped, and one whose entry the release already took stands
    // until then and costs a look. `TakeDeadRuns` is the driver's alone,
    // called once a tick, and hands out `kDeadRunsATick` at most; a key is
    // put in a run a turn of `kDeadKeyTurn` ticks after it was noted at the
    // earliest, and handed out once.
    struct DeadKey {
        std::uint64_t oid = 0;
        std::uint64_t key = 0;
        auto operator<=>(const DeadKey&) const = default;
    };
    struct DeadRun {
        std::uint64_t oid = 0;
        std::vector<std::uint64_t> keys;  // ascending, each once
    };
    static constexpr std::size_t kMaxDeadKeys = std::size_t{1} << 14;
    static constexpr std::uint32_t kDeadKeyTurn = 4;  // 200 ms of the 50 ms tick
    static constexpr std::size_t kDeadRun = 64;     
    static constexpr std::uint64_t kDeadRunSpan = 1024;
    static constexpr std::size_t kDeadRunsATick = 4;
    std::vector<DeadRun> TakeDeadRuns();
    // A harness's, on the driver's thread: every noted key is a run at 1.
    void SetDeadRun(std::size_t keys) noexcept { dead_run_ = keys; }

private:
    struct Relation {
        std::unordered_map<std::uint32_t, Filling> filling;
        // Encoded rowids, so a slot the release finds free again is one hint.
        std::set<std::uint64_t> free;
    };
    mutable std::mutex mu_;
    std::unordered_map<std::uint64_t, Relation> relations_;
    // Queued once (`dead_set_`), taken in arrival order (`dead_`), so a
    // relation re-queued every tick does not starve the others.
    std::set<std::uint64_t> dead_set_;
    std::deque<std::uint64_t> dead_;
    std::vector<DeadKey> dead_keys_;  // this turn's
    // The driver's own, outside `mu_`: `TakeDeadRuns` alone touches them.
    std::size_t dead_run_ = kDeadRun;
    std::vector<DeadKey> aged_dead_keys_;  // older ones in no run yet, sorted
    std::deque<DeadRun> dead_runs_;
    std::uint32_t dead_key_ticks_ = 0;
};

// The heap's Keystone index (`kIndexFlagKeystone`), or nullptr on any other
// relation. Every heap has exactly one.
const catalog::TableAccess::IndexRef* KeystoneIndexOf(const catalog::TableAccess& access);

// The row at `rowid`, held under `mode`, checked to be `tuple_key`'s: a
// `kHeapData` page of this relation, a slot in range holding a tuple - live
// or delete-marked - whose Keystone is `tuple_key`. `NotFound` for any
// other slot (DN-R3), and for a page that is not this heap's: an entry a
// crash left naming a page redo never created (IX1's dangling entry).
StatusOr<btree::Location> FetchHeapRow(storage::PageStore& store,
                                       const catalog::TableAccess& access,
                                       std::uint64_t rowid, std::uint64_t tuple_key,
                                       storage::PageAccess mode = storage::PageAccess::kRead);

// **Whether the slot `rowid` names holds no row for `view`** - free, retired,
// or a tuple phase 1 finds no version of (a delete this view sees, an insert
// it does not) - so an entry naming it is no row of a statement under that
// view, and its key needs no descent. False where phase 1 does not settle it
// and for a page not this heap's, which the descent answers. `page` is the
// page last read, kept held between calls and taken only when the rowid
// moves off it; **a caller releases it before it takes any other page or
// waits**.
StatusOr<bool> NoRowAt(storage::PageStore& store, const catalog::TableAccess& access,
                       std::uint64_t rowid, const txn::ReadView& view, storage::PageRef& page);

// **Where a relation's row keyed `tuple_key` is** - every relation's
// `btree::BtreeLookup`: a btree's descent, or a heap's Keystone index
// probe and the rowid's page. The answer is authoritative for a hit and a
// miss alike (K3), a delete-marked row included; `NotFound` is absence.
StatusOr<btree::Location> LocateRow(storage::PageStore& store,
                                    const catalog::TableAccess& access, std::uint64_t tuple_key,
                                    storage::PageAccess mode = storage::PageAccess::kRead);

// The rowids the Keystone index names for `tuple_key`, in index order:
// what `LocateRow` resolves, for a caller that resolves them itself.
// **The bounds of a heap's Keystone index for the tuple keys `[lo, hi)`**
// (DU-S1): whole entries, `first` the low and `second` the high, for
// `AppendIndexRangeTupleKeys`. `ix` is `KeystoneIndexOf(access)` and
// `lo < hi <= kIdSpaceEnd`. The key is the Keystone column's own
// order-preserving encoding, so the entries between the bounds are exactly
// the Keystone ids in the window.
StatusOr<std::pair<std::vector<std::byte>, std::vector<std::byte>>> KeystoneIndexBounds(
    const catalog::TableAccess& access, const catalog::TableAccess::IndexRef& ix,
    std::uint64_t lo, std::uint64_t hi);

StatusOr<std::vector<std::uint64_t>> KeystoneRowids(storage::PageStore& store,
                                                    const catalog::TableAccess& access,
                                                    std::uint64_t tuple_key);

// **A heap row's placement** (DN-Q7 (a), DN-R10): a free slot the slot
// release left, then the page this core fills, then the head, then a growth -
// each taken only where its `min_key` admits `tuple_key` (invariant 3). A
// page a growth creates has the lowest valid key, 1 (DN-Q11 (b)): a heap's
// rows are in no key order, and a higher one would turn the next lower key
// away from a page with room.
//
// **A core keeps an empty page linked after the one it fills**, so a growth
// writes two pages with next to nothing on them - the empty one, which takes
// the row, and a new empty one linked after it - and never the page that
// filled. A core's first growth has no empty page yet: it creates both and
// links them after the page that filled.
//
// The answer holds every page the insert wrote, exclusive, the row's in
// `held[0]`; the caller logs under those holds and releases them. **A growth
// is logged as a split is** (`placed.restructured()`, its pages as
// `placed.changes()`): one BTREE_SPLIT imaging them, the row already on its
// page, so a page and the link that reaches it replay whole or not at all.
// Otherwise the row is one HEAP_INSERT at its slot.
// `payload` is the encoded tuple, its Keystone `tuple_key`.
struct HeapPlacement {
    storage::InsertPlacement placed;
    // The row took a freed slot (its HEAP_INSERT replays through
    // `PageView::ReuseSlot`); a take-back retires it, never frees it, since
    // an index may already hold an entry naming it.
    bool reused = false;
};
StatusOr<HeapPlacement> HeapInsert(storage::PageStore& store, const catalog::TableAccess& access,
                                   HeapSpace& space, std::uint32_t core, std::uint64_t tuple_key,
                                   std::span<const std::byte> payload, std::uint64_t trx_id);

}  // namespace kds::exec
