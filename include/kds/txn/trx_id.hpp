#pragma once

#include <cstdint>
#include <functional>
#include <optional>

#include "kds/base/latch.hpp"
#include "kds/base/status.hpp"
#include "kds/catalog/well_known.hpp"
#include "kds/server/superblock.hpp"
#include "kds/storage/heap/heap_page.hpp"

// The transaction id sequence (docs/spec/txn.md section 4.2, section 10-2).
//
// ---- Bump-ahead, and what it does and does not buy ------------------------
//
// Persisting a ceiling per id would be one durable write per transaction,
// so a block of `kTrxIdBlockSize` is reserved and persisted once, ids are
// handed out of memory, and a crash burns the unspent remainder (the v2
// row-id measurement this rests on: a block of 4096 cost 1.24x an
// in-memory bump, a write per id 2629x).
//
// What that buys: ids are **unique and monotonic**, never reissued across a
// restart. What it does not buy: gaplessness, which nothing needs.
//
// ---- Durable before issued ------------------------------------------------
//
// The superblock is **unlogged**, so the ceiling's crash safety is an
// order: the ceiling is raised under the superblock latch, page 0 is
// persisted and the data file synced (`persist`,
// `DevicePageStore::PersistPage`, or the staged halves), and **only then**
// is an id below it issued. So a crash can only burn ids, never reissue
// one. A failed persist returns the error and leaves the in-memory ceiling
// raised - the safe direction (trx_id.cpp). With no `persist` (a fixture)
// nothing is durable at all. Two shapes keep that order: a sequence with no
// lead carves a block and persists before it returns it (`Carve`); a served
// instance's sequences cut from the durable lead below, whose room is only
// ever what a finished sync covered.
//
// ---- One ceiling, a window per core (AT-S10b, AT-R4) -----------------------
//
// Every core carves its own block from the instance's one ceiling: each
// core's sequence is built over the same `SuperBlock`, the same `persist`
// and the same superblock latch, and `Carve()` reads and raises the ceiling
// inside that latch, which makes it the `fetch_add` AT-R4 names - two
// cores carving at once get two disjoint blocks. There is no refill
// protocol, no grant and no refusal: a spent window is another carve - or,
// in a served instance, another cut from the instance's lead (`TrxIdLead`,
// below), which is the same step under the same latch with the persist
// already made. Every core writes page 0, under the superblock latch
// (AT-S5, AT-S8). The transaction-id lease retired (AT-S10b); its history is
// at cf889b63.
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

// How many ids one durable write reserves. `[PROPOSED]` - and the number is
// a **floor**, not a default: below ~4096 the durable write stops
// amortizing (see the header comment's measurements). Raising it costs only
// ids burned by a crash, which are free.
inline constexpr std::uint64_t kTrxIdBlockSize = 4096;

// ---- The instance's durable lead (FA-S4) ------------------------------------
//
// **What it is for.** "Durable before issued" makes every carve wait for a
// data-file sync, and a window lasts 68 ms at 60,000 ids a second. The early
// carve (BA-S13, DZ-S3) hands that sync to the data-sync thread, which helps
// only where the sync is done before the window drains; FA-S0 measured it
// lose 77 to 86 times in 5 s, each a `BEGIN` that persisted its block whole
// on its own path and held its core 0.3 s to 1.0 s.
//
// **What it is.** One object for the instance, under the superblock latch:
// `[carve, durable)` is a run of ids whose ceiling is already on the platter
// and that no core has taken. A core's window is cut from it - a latch and
// an addition, no write and no sync - and the instance's one maintainer
// (core 0's tick, `TrxIdSequence::MaintainLead`) raises the persisted
// ceiling far ahead of it, through the data-sync thread, before it runs low.
//
// **The window does not grow, and that is the point.** Every core cuts the
// same `kTrxIdBlockSize` from one carve point, so the cores' cursors stay
// within a few windows of each other. The instance's commit-order floor is
// the minimum of those cursors (`InstanceVisibility::FloorCandidate`): a
// core holding a larger block would hold every other core's commits in the
// commit window until its cursor left it, which is a cost on every read. So
// what is sized to the sync is the ceiling's distance, never a window.
//
// **How far ahead.** `kTrxIdLeadSupplySeconds` of the instance's rate of
// taking windows, as the maintainer's ticks see it, between
// `kTrxIdLeadFloor` and `kMaxTrxIdLead`; raised again once less than
// `kTrxIdLeadLowWaterSeconds` of it - or one window - is left. **A lead that
// still loses doubles** (`stretch`, to `kMaxTrxIdLeadStretch`): a core that
// found no durable room while a raise was in flight persists the ceiling
// itself, as a carve always could, and every later raise of the run is that
// much larger and that much earlier. `[PROPOSED]`, each of the five: what a
// longer lead costs is ids a crash burns - at most the lead and a window a
// core, against 2^48 - and nothing else, since no window is larger for it.
inline constexpr std::uint64_t kTrxIdLeadFloor = 16 * kTrxIdBlockSize;
inline constexpr std::uint64_t kMaxTrxIdLead = std::uint64_t{1} << 22;
inline constexpr std::uint64_t kTrxIdLeadSupplySeconds = 4;
inline constexpr std::uint64_t kTrxIdLeadLowWaterSeconds = 1;
inline constexpr std::uint64_t kMaxTrxIdLeadStretch = 8;

// Every field is read and written under the superblock latch. Not persisted:
// a restart opens it empty at the mounted ceiling, which burns what was left.
struct TrxIdLead {
    // `carve <= durable <= high <= superblock.next_trx_id()`. Ids below
    // `carve` are in some core's window, or were; ids in `[carve, durable)`
    // are free and durable; ids at or above `durable` are not to be issued
    // yet.
    std::uint64_t carve = 0;
    std::uint64_t durable = 0;
    // The ceiling as the lead's own last raise left it. **A ceiling above it
    // is a block some sequence carved directly** - one never handed the lead
    // - and that block's ids are not the lead's to cut: a raise that finds
    // one gives up what room it has and starts again above it (`Rebase`), so
    // a sequence left off the lead costs burned ids and never a second
    // issue of one.
    std::uint64_t high = 0;
    // Ids handed to windows in this run: what the maintainer takes a rate from.
    std::uint64_t taken = 0;
    // A raise whose page write is made and whose sync is asked. `ticket` is
    // empty for the moment the maintainer is between the two halves; `lost`
    // once a core has had to persist for itself while it was in flight.
    struct Pending {
        std::uint64_t target = 0;
        std::optional<std::uint64_t> ticket;
        bool lost = false;
    };
    std::optional<Pending> pending;
    std::uint64_t stretch = 1;
    // The maintainer's: `taken` at its last tick, and the windows' ids a
    // tick as a moving average in 1/256ths (a quarter of each new tick).
    std::uint64_t taken_at_tick = 0;
    std::uint64_t per_tick_q8 = 0;
    // Raises made ahead by the maintainer, and raises a core made for itself.
    std::uint64_t raises_ahead = 0;
    std::uint64_t raises_inline = 0;

    void Open(std::uint64_t ceiling) noexcept { carve = durable = high = ceiling; }
    std::uint64_t room() const noexcept { return durable - carve; }
    // Before a raise, with the ceiling as it stands: nothing below `ceiling`
    // is cut from here on if anyone but the lead raised it.
    void Rebase(std::uint64_t ceiling) noexcept {
        if (ceiling != high) carve = durable = high = ceiling;
    }
};

// A reserved run of ids: `[first, first + count)`.
struct TrxIdRange {
    std::uint64_t first = 0;
    std::uint64_t count = 0;
};

// **The early carve's persist in halves** (DZ-S3): `stage` writes the
// superblock page with the raised ceiling and asks the data file's sync,
// answering its ticket (`storage::DataSyncer`); `done` and `result` answer
// it. DZ-S3 measured the early carve's whole persist on its reactor at
// 437-511 ms at `relaxed` - the data-file `fsync` BA's diagnosis read - and
// the reactor's longest hold outside a checkpoint run equal to it. Empty
// where the owner has no such thread to hand the sync to: the early carve
// then persists whole, as before.
struct StagedCeilingPersist {
    std::function<StatusOr<std::uint64_t>()> stage;
    std::function<bool(std::uint64_t)> done;
    std::function<Status(std::uint64_t)> result;
};

class TrxIdSequence {
public:
    // `persist` makes the superblock's raised ceiling durable. It is a
    // callback rather than a PageStore reference because *what* durable
    // means here belongs to whoever owns the superblock page - bootstrap
    // holds it, the expeditor writes it - and this class must not acquire
    // an opinion about page layout to do arithmetic.
    //
    // A null `persist` means the ceiling is raised in memory only: the
    // unlogged path every socket-free test runs on, and the same shape as
    // CommandDispatcher's optional WalManager. Ids stay unique within the
    // run and may be reissued after a restart.
    TrxIdSequence(server::SuperBlock& superblock, std::function<Status()> persist = nullptr)
        : superblock_(superblock),
          persist_(std::move(persist)),
          next_(superblock.next_trx_id()),
          ceiling_(superblock.next_trx_id()) {}

    // **The superblock latch** (AT-S8), null where one thread writes page 0.
    // `Carve` raises the ceiling in the one `SuperBlock` every core's
    // checkpoint anchor also mutates and encodes whole
    // (`server::SuperBlockCheckpointAnchor::SetLatch`), so the raise is held
    // under it; `persist` takes it again around its own encode. `latch` must
    // outlive this.
    void SetLatch(Latch* latch) noexcept { superblock_latch_ = latch; }

    // Issues the next id, reserving and persisting a new block when the
    // current one is spent. Fails with OutOfRange past kMaxTrxId - never
    // wrapped, because a wrapped id would make an old row's writer look
    // like a live one.
    StatusOr<std::uint64_t> Next();

    // Reserves `count` ids and makes the raised ceiling durable, **without
    // touching this sequence's own window**. The one place a block leaves
    // the superblock, for whichever core's sequence calls it - the read of
    // the ceiling and its raise are one step under the superblock latch.
    //
    // The range is durable before it is returned. That ordering is a
    // correctness statement rather than a preference:
    // a mount refuses a log that names an id above the superblock's
    // ceiling, so issuing before persisting would let a crash produce
    // exactly that log and refuse the mount of a database that did nothing
    // wrong.
    StatusOr<TrxIdRange> Carve(std::uint64_t count);

    // Ids left in the current window.
    std::uint64_t remaining() const noexcept { return next_ >= ceiling_ ? 0 : ceiling_ - next_; }

    // The next id this sequence would issue, without issuing it. For
    // minting a read view's high-water mark, which must be an *exclusive*
    // bound over ids already handed out.
    std::uint64_t peek() const noexcept { return next_; }

    // The durable ceiling. Everything in [peek(), ceiling()) is reserved
    // and unspent, and a crash burns it.
    std::uint64_t ceiling() const noexcept { return ceiling_; }
    // **The window's history on this core** (FD-S1, KG-138), for `SHOW
    // META`: windows installed (a carve, a block ahead or a cut from the
    // lead) - a burn's fresh window among them, so the windows a spent one
    // asked for are `windows_installed() - window_burns()` - the burns
    // `BurnWindow` made, and the ids those burns dropped, a block ahead's
    // or a pending one's included. This core's own words, like the window.
    std::uint64_t windows_installed() const noexcept { return windows_installed_; }
    std::uint64_t window_burns() const noexcept { return window_burns_; }
    std::uint64_t window_burned_ids() const noexcept { return window_burned_ids_; }

    // ---- Burning an unspent window on purpose (AN-R13) -------------------
    //
    // Discards `[peek(), ceiling())` and installs a fresh window, so
    // `peek()` jumps to the current high-water. **A crash and a stopped
    // core already do this** - the file's opening trade is that ids are
    // unique and monotonic and *never gapless*, and that a burned id costs
    // nothing - so this adds a caller, not a property.
    //
    // Why anyone would: `peek()` is published as this core's bound on the
    // instance's commit-order floor
    // (`instructions/v3.0.0/workorder-an-read-view.md` AN-R8), and it rises
    // only when this core issues. A core that stops running transactions
    // freezes it, and the floor - a minimum over cores - freezes with it,
    // so the commit window can never drop an entry again. Burning is how an
    // idle core stops holding the instance. It is a carve like any other,
    // on any core, since AT-S10b - and with a lead a cut like any other,
    // which writes nothing while the lead has room.
    Status BurnWindow();

    // **Inert with a lead** (`SetLead`): a served instance's next window is
    // a cut from room its maintainer keeps durable, and nothing is carved
    // ahead. What follows is a sequence with none.
    //
    // **The next block, carved before this one runs dry** (BA-S13, BA-R10):
    // once three-quarters of the window is issued, a `system`-group tick
    // carves the next block and keeps it ahead, so the `Begin` that drains
    // the window installs it without a carve on its path. A no-op while a
    // block is already ahead or a quarter of the window is left. The block
    // ahead is durable when carved, like every carve; a burn drops it,
    // because a burn's fresh block sits above it and issuing it afterwards
    // would move this core's ids backwards.
    //
    // **With a staged persist** (DZ-S3, `SetStagedPersist`) the carve does
    // not wait for its sync: the raise and the page write are made, the sync
    // asked, and the block is held pending; a later call that finds the sync
    // done makes it the block ahead. Until then nothing issues from it, so
    // "durable before issued" stands. The `Begin` that drains the window with
    // a block still pending persists it whole on its own path, as a carve
    // there always has, and installs it. A failed sync drops the pending
    // block - its ids burned - and returns the failure.
    Status CarveAheadIfLow();
    bool has_block_ahead() const noexcept { return ahead_.has_value(); }
    bool has_block_pending() const noexcept { return pending_.has_value(); }
    void SetStagedPersist(StagedCeilingPersist staged) { staged_ = std::move(staged); }

    // **The instance's durable lead** (FA-S4, the block comment above),
    // handed to every core's sequence of a served instance before its first
    // id. From then on a window is cut from the lead and neither carved nor
    // carved ahead: `CarveAheadIfLow` has nothing to do, and a burn's fresh
    // window costs no write. Null - every fixture - is the sequence as it
    // was: a carve a block. `lead` must outlive this. After `SetLatch`.
    //
    // **The sequence's cursor moves to the lead's carve point here.** It was
    // built at the superblock's ceiling, which a raise has put above the
    // carve point, and its owner publishes `peek()` as this core's issue
    // cursor before its first id: a first window cut below a published
    // cursor would be ids the instance's floor has already been told this
    // core will not begin (`InstanceVisibility::FloorCandidate`). The carve
    // point is at or above every id any core was handed, so it is the
    // lowest value that claim is true of.
    void SetLead(TrxIdLead* lead) noexcept;
    // **The maintainer's tick**, on one core of the instance (core 0's
    // writeback tick), every `period_ns`: settles a raise whose sync is
    // done, takes the rate, and raises the ceiling ahead when the lead is
    // low - the raise and the page write here, the sync on the data-sync
    // thread, or whole on this thread where there is none. A no-op with no
    // lead. A failed sync is returned, and the raise it was for is dropped:
    // the ids it would have freed stay unissued.
    Status MaintainLead(std::uint64_t period_ns);

private:
    Status ReserveBlock();
    void InstallWindow(TrxIdRange window) noexcept;

    server::SuperBlock& superblock_;
    std::function<Status()> persist_;
    // `next_` and `ceiling_` first: the hot offsets.
    std::uint64_t next_;
    std::uint64_t ceiling_;
    Latch* superblock_latch_ = nullptr;  // SetLatch; off the hot offsets
    std::optional<TrxIdRange> ahead_;    // CarveAheadIfLow; after the latch, off them too
    std::uint64_t windows_installed_ = 0;  // FD-S1: InstallWindow
    std::uint64_t window_burns_ = 0;       // FD-S1: BurnWindow
    std::uint64_t window_burned_ids_ = 0;  // FD-S1: remaining() at each burn
    // DZ-S3: the early carve's block whose sync is asked and not yet done,
    // and the ticket that answers it.
    struct Pending {
        TrxIdRange block;
        std::uint64_t ticket = 0;
    };
    std::optional<Pending> pending_;
    StagedCeilingPersist staged_;
    TrxIdLead* lead_ = nullptr;  // SetLead
    // The next window, cut from the lead; persists the ceiling on this
    // thread first where the lead has no durable room.
    StatusOr<TrxIdRange> TakeWindow();
    // A pending raise whose sync is done becomes durable room. The caller
    // holds the superblock latch.
    Status SettleLeadLocked();
    // `Carve`'s raise under the superblock latch, alone.
    StatusOr<TrxIdRange> Raise(std::uint64_t count);
};

}  // namespace kds::txn
