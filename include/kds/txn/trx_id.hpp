#pragma once

#include <cstdint>

#include "kds/base/latch.hpp"
#include "kds/base/status.hpp"
#include "kds/catalog/well_known.hpp"
#include "kds/server/superblock.hpp"
#include "kds/storage/heap/heap_page.hpp"

// The transaction id sequence (docs/spec/txn.md section 4.2, section 10-2).
//
// ---- A window per core, cut from one ceiling (AT-S10b, AT-R4) --------------
//
// Every core's sequence is built over the instance's one `SuperBlock` and
// its latch. A spent window is replaced by `Carve`: the superblock's ceiling
// read and raised by `kTrxIdBlockSize` in one step under the latch, so two
// cores carving at once get disjoint blocks. Nothing is written and nothing
// is synced: a carve is a latch and an addition.
//
// ---- What a crash reissues: no id that left a trace -------------------------
//
// The ceiling is raised in memory only. Page 0 carries it to disk with every
// checkpoint anchor, and **the mount raises it above every id the log names**
// before a sequence is built (`wal::ComputeHighWaterRepair`, `Expeditor::Open`).
// Together they cover every id a durable byte can carry:
//
//   - An anchor's encode takes the ceiling and the redo start together, under
//     the superblock latch. An id below that ceiling is below the mounted
//     one. An id at or above it was carved after the encode, so every record
//     of it is above that anchor's redo start, which is where the mount's
//     scan begins.
//   - An id whose records did not reach the disk is in no data page either:
//     a page is written only once its records are durable (WAL before data).
//     It left no trace, and issuing it again is issuing it once.
//
// So ids are **unique and monotonic over everything durable**, and a crash
// costs the ids between the two. Gaplessness is not promised and nothing
// needs it. What this rests on is a mount that scans the log to its durable
// end; one that stopped short would lose committed rows with the ids.
//
// Until G1798859459282 a ceiling was persisted and synced before an id below
// it was issued, which put a data-file sync on a `BEGIN`'s path (KG-463).
//
// ---- Concurrency ----------------------------------------------------------
//
// A sequence's window (`next_`, `ceiling_`) is its core's own and is read
// and written by that core alone (rules.md section 3). The superblock it
// carves from is declared shared, under the superblock latch - `SetLatch`.

namespace kds::txn {

// Ids never wrap: the header field is 48 bits (invariant 12) and exhaustion
// is OutOfRange, exactly as the row-id sequence reports it.
inline constexpr std::uint64_t kMaxTrxId = heap::kMaxTrxId;

// How many ids a core takes at once. `[PROPOSED]`. It bounds two costs: a
// carve takes the instance's superblock latch, so a smaller block takes it
// more often; and the instance's commit-order floor is the minimum of the
// cores' cursors (`InstanceVisibility::FloorCandidate`), so a larger block
// holds every other core's commits in the commit window for longer.
inline constexpr std::uint64_t kTrxIdBlockSize = 4096;

// A reserved run of ids: `[first, first + count)`.
struct TrxIdRange {
    std::uint64_t first = 0;
    std::uint64_t count = 0;
};

class TrxIdSequence {
public:
    // Over the superblock as mounted, its ceiling already raised above every
    // id the log names. The window opens empty at that ceiling.
    explicit TrxIdSequence(server::SuperBlock& superblock)
        : superblock_(superblock),
          next_(superblock.next_trx_id()),
          ceiling_(superblock.next_trx_id()) {}

    // **The superblock latch** (AT-S8), null where one thread writes page 0.
    // `Carve` raises the ceiling in the one `SuperBlock` every core's
    // checkpoint anchor also mutates and encodes whole
    // (`server::SuperBlockCheckpointAnchor::SetLatch`), so the raise is held
    // under it. `latch` must outlive this.
    void SetLatch(Latch* latch) noexcept { superblock_latch_ = latch; }

    // Issues the next id, carving a new block when the current one is spent.
    // Fails with OutOfRange past kMaxTrxId - never wrapped, because a
    // wrapped id would make an old row's writer look like a live one.
    StatusOr<std::uint64_t> Next();

    // Reserves `count` ids **without touching this sequence's own window**:
    // the read of the ceiling and its raise, one step under the superblock
    // latch. The one place a block leaves the superblock.
    StatusOr<TrxIdRange> Carve(std::uint64_t count);

    // Ids left in the current window.
    std::uint64_t remaining() const noexcept { return next_ >= ceiling_ ? 0 : ceiling_ - next_; }

    // The next id this sequence would issue, without issuing it. For
    // minting a read view's high-water mark, which must be an *exclusive*
    // bound over ids already handed out.
    std::uint64_t peek() const noexcept { return next_; }

    // The window's end. Everything in [peek(), ceiling()) is reserved and
    // unspent.
    std::uint64_t ceiling() const noexcept { return ceiling_; }
    // **The window's history on this core** (FD-S1, KG-138), for `SHOW
    // META`: windows installed - a burn's fresh window among them, so the
    // windows a spent one asked for are `windows_installed() -
    // window_burns()` - the burns `BurnWindow` made, and the ids those burns
    // dropped. This core's own words, like the window.
    std::uint64_t windows_installed() const noexcept { return windows_installed_; }
    std::uint64_t window_burns() const noexcept { return window_burns_; }
    std::uint64_t window_burned_ids() const noexcept { return window_burned_ids_; }

    // ---- Burning an unspent window on purpose (AN-R13) -------------------
    //
    // Discards `[peek(), ceiling())` and installs a fresh window, so
    // `peek()` jumps to the current high-water. A crash already does this,
    // so it adds a caller, not a property.
    //
    // Why anyone would: `peek()` is published as this core's bound on the
    // instance's commit-order floor
    // (`instructions/v3.0.0/workorder-an-read-view.md` AN-R8), and it rises
    // only when this core issues. A core that stops running transactions
    // freezes it, and the floor - a minimum over cores - freezes with it,
    // so the commit window can never drop an entry again. Burning is how an
    // idle core stops holding the instance.
    Status BurnWindow();

private:
    Status ReserveBlock();

    server::SuperBlock& superblock_;
    // `next_` and `ceiling_` first: the hot offsets.
    std::uint64_t next_;
    std::uint64_t ceiling_;
    Latch* superblock_latch_ = nullptr;  // SetLatch; off the hot offsets
    std::uint64_t windows_installed_ = 0;  // FD-S1: ReserveBlock
    std::uint64_t window_burns_ = 0;       // FD-S1: BurnWindow
    std::uint64_t window_burned_ids_ = 0;  // FD-S1: remaining() at each burn
};

}  // namespace kds::txn
