#pragma once

#include <atomic>
#include <cstdint>
#include <deque>
#include <functional>
#include <span>
#include <vector>

#include "kds/base/common.hpp"
#include "kds/base/status.hpp"
#include "kds/storage/page_store.hpp"
#include "kds/storage/visit.hpp"
#include "kds/txn/undo_page.hpp"
#include "kds/wal/manager.hpp"

// The undo log: where before-images go, and how a reader walks back to the
// version its snapshot is entitled to (docs/spec/txn.md section 3).
//
// ---- One current page, shared by every transaction -----------------------
//
// The log keeps a single current page and appends every transaction's
// records to it until it fills, then chains a new one behind it through
// `prev_page_id`. **A page is not owned by a transaction.**
//
// Background: a page per transaction (until 2026-08-05) spent an 8 KB page
// per autocommit `UPDATE` for one ~88-byte record; sharing puts ~92 on a
// page. Nothing needs exclusivity: a reader follows `undo_ptr` (page and
// offset), rollback replays the in-memory trail (manager.hpp), redo names
// each record's offset so interleaved writers replay in LSN order, and the
// purge frees by a per-page bound because a page's records outlive their
// writer.
//
// So there are **three** chains here and no two of them are the same chain:
//
//   prev_page_id       page -> page, the log's pages in creation order
//   prior_undo_ptr     record -> record, one tuple's versions, for reading
//   txn_prev_undo_ptr  record -> record, one *transaction's* records, for
//                      recovery's undo phase (RV10)
//
// A version chain crosses transactions freely, and so does a page. The
// third exists because neither of the first two answers "what did this
// transaction write", and after a crash that is the only question undo
// asks. Its head per active transaction is durable in `CHECKPOINT_BEGIN`,
// so walking it does not depend on the redo start - which is what the WAL
// alone could not give (docs/workplan-wal-recovery.md §4b).
//
// ---- Allocation ----------------------------------------------------------
//
// `PageStore::CreateNew()` plus `FormatUndoPage()`, which stamps the common
// page header as `kUndo`. **`CreateNewHeaderless()` must never be used**
// (txn.md section 3.1): the page needs the checksum and, more importantly,
// the `page_lsn` the WAL-before-data gate reads, because undo writes are
// themselves WAL-logged.
//
// ---- WAL (txn.md section 3.5) --------------------------------------------
//
// Page creation logs `PAGE_INIT{min_key = 0, page_type = kUndo}`; each
// append logs `UNDO_WRITE` whose envelope `page_id` is the **undo** page,
// not the heap page the record describes. `lower` and `nr_records` are
// derivable by replaying a page's `UNDO_WRITE`s in LSN order, so there is
// no undo-page-header record type and none is needed.
//
// **An undo page is imaged as every logged page is** (DB, `wal.md` §10):
// its first write fetch after a fault-in or a writeback copy logs a
// `FULL_PAGE_IMAGE`, so a torn undo page heals where its `PAGE_INIT` has
// left the replay range. **A recycled page is the exception**: its
// `PAGE_INIT` is logged in the image's place (`PageStore::GetForReformat`),
// for an image there would be wiped by it at redo. A page's content is
// otherwise its `PAGE_INIT` plus its `UNDO_WRITE`s, which is what redo
// applies after the image.
//
// ---- The purge: pages recycle within the log ------------------------------
//
// (`txn.md` §4.1; ratified 2026-08-19 as the undo-purge workplan's D1-D3.)
//
// **The reachability fact**: a record holds the version its writer
// *replaced*, and a reader walks into undo only while writers are
// invisible - so a record whose writer is below the bound the manager
// installs is unreachable by every live and future traversal, and
// recovery's undo phase cannot need it either. **That bound is the
// instance's commit-order floor since AN-S2** (`instance_visibility.hpp`):
// below it every writer is resolved and visible to every live and future
// snapshot, and an active transaction holds it at or below its own id.
//
// **The floor is late by design, and a page is asked about its writers
// too.** It stands at the lowest id any core may still issue, and each core
// issues from a window of its own, so it passes a page's writers only once
// every lower window is spent. So a growth that finds nothing to reuse asks,
// oldest page first, whether every writer of the page committed at or below
// every live and future snapshot (`UndoWriters::kSettled`): a registered view follows a link to a record
// only when it cannot see that record's writer, and it sees all of these.
// **Two cases keep the floor's rule**: a page a rolled-back writer wrote
// (`kRolledBack`) - no snapshot says when the last reader of its version
// went - which leaves the chain for `floor_held_` so it blocks no other; and
// every page while a DDL is open, whose build reads undo that only its id
// holds (`TransactionManager::UndoWritersSettled`).
//
// The purge unit is a whole page (records are addressed by byte offset;
// nothing smaller can be reclaimed), the bound is a per-page maximum
// writer id kept **in memory** beside the chain - a record does not store
// its own writer, and this run's chain is the only one the log appends
// to, so the side table needs no on-disk home - and the trigger is
// growth: TailFor reclaims settled pages from the old end before it
// allocates, and allocation prefers the recycle list to CreateNew(). A
// freed page's stale `undo_ptr`s are harmless by the fact above - no walk
// follows one, since every view sees its writer - **and no walk asks
// its cycle guard about a link it does not follow** (EP): a record a
// growth writes into a recycled page can sit at the address a stale link
// names, its own included. Its stale `prev_page_id` links are why
// LivePages() counts the in-memory chain and no device walk remains.
//
// **Disarmed by default**: with no horizon source installed nothing is
// freed. TransactionManager
// installs the floor on construction, so every manager-owned log purges; a
// log built bare (tests, tools) does not. A crash forgets the
// recycle list and this run's chain alike; the next run starts a fresh
// chain and a previous run's undo pages leak (no mount-time reclaim).
//
// ---- Concurrency ----------------------------------------------------------
//
// Core-local: one log per core (rules.md section 3). Holds a reference to a store and a manager and no lock of its own; the caller
// holds whatever pin the pages need.
//
// ---- The recycle epoch: the one shared word (KG-051) ----------------------
//
// `RecycleEpoch()` is a **process-wide** atomic counter, raised by one in
// `TailFor`'s recycle arm **before** the reused page is fetched for writing,
// logged or wiped - before any byte of its old records can change - every
// time any log reuses a page. It is a seqlock's sequence for a walker whose
// view holds back no floor (the foreign key reverse check,
// `exec/fk_check.cpp`): the walker loads it before it takes its snapshot
// and judges any row's writer undecided, walks, and loads it again; an
// equal pair says no page
// was reused in the span, so every record the walk read is the one its link
// named. An unequal pair says nothing the walk read or concluded is to be
// trusted, a `Corruption` included.
//
// The ordering, for a walker on core A and a growth on core B:
//
//   1. If A's first load reads B's increment, all that B read before it -
//      of every writer on the page, a floor above it or a settled commit -
//      happens-before A's snapshot, which covers them: A follows no link to
//      that page. **This is why the load precedes the snapshot**, and the
//      edge is the word's own. So where A follows a link to the page, its
//      first load preceded the increment.
//   2. The increment is sequenced before B's write fetch, PAGE_INIT and
//      `FormatUndoPage`, all on B's thread; the wipe is under the page's
//      exclusive hold, and A reads the page under a shared one: a read of
//      wiped (or later) bytes follows the increment.
//   3. A's second load is sequenced after its last read.
//
// So a walk that read any byte a reuse changed sees the pair differ; step
// 2's edge is the page latch's.
//
// **Process-wide, not per instance**: a log knows its store and its WAL and
// no instance, and a walker reads other cores' pages through its own core's
// log. Two instances in one process (the simulation harness, the suite)
// share the word, which is conservative: another instance's reuse can only
// make a walker re-run, never trust a read it should not. The word counts
// from 0 in every process; no walker's span crosses a mount.
//
// **What the epoch does not cover**: nothing else rewrites an undo record in
// a running instance. A page is never freed to the store (a run's pages
// stay in `pages_`, `floor_held_` or `recycle_`, a previous run's leak), an append writes
// only free space, and `UndoPageWriteAt` is redo's, before service.

namespace kds::txn {

// How far `UndecidedInsert` (command_dispatcher.cpp) asks down a chain of
// in-flight versions before it answers "not an insert". **Not a bound on a
// version-chain walk**: a legal chain is as long as its row's write history
// a reader's snapshot keeps - one transaction updating one row 65,537
// times, or a hot row updated under one long `SELECT` - so `Walk` and
// `ResolveThroughUndo` take a cycle check instead (the audit's G21).
inline constexpr std::uint32_t kMaxUndoChainLength = 1u << 16;

// What the manager answers of the writers of one page (the purge note).
enum class UndoWriters : std::uint8_t {
    kSettled,     // every one is visible to every live and future snapshot
    kOpen,        // not yet
    kRolledBack,  // one rolled back: the floor alone settles the page
};

// One version-chain step, as `Walk` reports it. The image is **copied**,
// not viewed: the next step fetches another page, and a store is free to
// move its frames when it hands one out. That copy is also what keeps the
// nested-access rule (docs/spec/parser-v2.md I15 R1) satisfiable on the read
// path - see visibility.hpp, which reads one step at a time, and
// `exec::IndexBuild`'s backfill, the walk's one production caller.
struct UndoVersion {
    UndoRecordType type = UndoRecordType::kInvalid;
    std::uint64_t prior_trx_id = 0;
    std::uint64_t prior_undo_ptr = kNoUndoPtr;
    std::vector<std::byte> image;

    // ---- What the *version* walk does not need, and undo does -----------
    //
    // A reader stepping back through versions has the tuple in hand, so it
    // needs only "what did it look like before" - the three fields above.
    // Recovery's undo phase arrives from the other end: it has a chain of
    // records and no idea which tuple any of them is about, so it needs
    // every one of these.
    PageId target_page_id = kInvalidPageId;
    std::uint16_t target_slot = 0;
    std::uint64_t txn_prev_undo_ptr = kNoUndoPtr;  // the transaction chain (RV10)
    std::uint64_t tuple_key = 0;                          // the identity check (§4a)
};

class UndoLog {
public:
    // `wal` may be null, which means undo pages are mutated without being
    // logged - the unlogged path every pre-existing socket-free test runs
    // on, matching CommandDispatcher's own optional WalManager.
    UndoLog(storage::PageStore& store, wal::WalManager* wal = nullptr) noexcept
        : store_(store), wal_(wal) {}

    // Appends one before-image on behalf of `trx_id` and returns the
    // `undo_ptr` to stamp into the tuple that now supersedes it. Allocates
    // a page only when the log has none or the current one is full - a
    // transaction is not entitled to a page of its own.
    //
    // `fields.prior_undo_ptr` is the *tuple's* current undo_ptr - the
    // version chain's next link - and `fields.prior_trx_id` its current
    // writer. Both come off the tuple header the caller is about to
    // overwrite, which is the only place they exist.
    //
    // Fails with InvalidArgument for an image the codec refuses, and with
    // whatever the store or the log reports otherwise. **A failure here
    // must abort the write**: a tuple stamped with an undo_ptr whose record
    // was never written is a version chain that dead-ends in garbage.
    StatusOr<std::uint64_t> Append(std::uint64_t trx_id, const UndoRecordFields& fields,
                                    std::span<const std::byte> image);

    // **Append's first half, unlogged** (WAL-AE-001, proof §1): the tail
    // page found (its `PAGE_INIT` or owed image logged there, as Append's)
    // and the record written on it, and the page **held** in `page` - the
    // undo page exclusive - for the caller to log and stamp. An update's one
    // record (UPDATE_ROW) carries this record's append; the caller stamps
    // `page_id` with its LSN before `page` is released, and suspends nothing
    // in between. A failure is Append's: nothing to publish.
    struct Reservation {
        storage::PageRef page;
        PageId page_id = kInvalidPageId;
        std::uint16_t offset = 0;
        std::uint64_t ptr = 0;  // EncodeUndoPtr(page_id, offset)
    };
    StatusOr<Reservation> Reserve(std::uint64_t trx_id, const UndoRecordFields& fields,
                                  std::span<const std::byte> image);

    // Reads the record `ptr` names, copying its image out. Fails with
    // Corruption for an implausible pointer or a damaged record - undo is
    // authoritative data, so a bad pointer is an error and never a miss
    // (invariant 8 governs Waystone, not this).
    StatusOr<UndoVersion> Read(std::uint64_t ptr);

    // Walks a version chain newest -> oldest from `ptr`, calling `fn` for
    // each version until it returns `kStop` or the chain ends at
    // kNoUndoPtr. A chain that revisits a record is Corruption, found by
    // `kds::CycleGuard`; length alone is never refused. The check is sound
    // because a record's `prior_undo_ptr` names a record written before it
    // and no record is rewritten while a reader can follow a link to it
    // (the purge note above; the guard is asked only of a followed link,
    // which `fn` chooses by returning `kContinue`), outside the
    // backfill's recycled-record window (txn.md section 3.7). **A visitor's
    // failure leaves by its Status**, as in every other walk
    // (`storage/visit.hpp`).
    //
    // A caller that only needs one step calls Read(); this is for the index
    // backfill, which indexes every version of a row a reader can reach,
    // and for tests that
    // assert a whole chain.
    Status Walk(std::uint64_t ptr,
                const std::function<StatusOr<storage::VisitControl>(const UndoVersion&)>& fn);

    // ---- The purge (header note above) ------------------------------------

    // Arms purge-on-growth: `horizon` answers a trx id below which every
    // writer's records are unreachable - the instance's floor, from the
    // manager. Null disarms (the default). The source is called only from
    // inside Append(), so a captured object need only be alive while
    // appends run; TransactionManager, the sole appender, uninstalls it on
    // destruction anyway.
    void SetHorizonSource(std::function<std::uint64_t()> horizon) {
        horizon_ = std::move(horizon);
    }

    // The second question a growth asks (the purge note): about the writers
    // of the oldest page. Null asks nothing. As the horizon's source, called
    // only from inside Append().
    void SetSettledSource(std::function<UndoWriters(std::span<const std::uint64_t>)> settled) {
        settled_ = std::move(settled);
    }

    // This run's live chain length and lifetime recycle count, for
    // SHOW META. Plateauing live pages under a write-heavy loop is the
    // whole feature; the recycle count is what proves the plateau came
    // from reuse rather than from idleness.
    std::uint32_t LivePages() const noexcept {
        return static_cast<std::uint32_t>(pages_.size() + floor_held_.size());
    }
    std::uint64_t PagesRecycled() const noexcept { return pages_recycled_; }

    // The most pages one growth asks about their writers. It needs one page,
    // runs under the caller's leaf hold, and pays a look-up a writer of each
    // page: a long reader's end can leave the whole chain settled at once.
    // The rest waits for the next growth that finds nothing to reuse.
    static constexpr std::size_t kSettleBatch = 64;

    // The process's count of undo page reuses, any log's (the header's
    // "recycle epoch" note). A walker that holds back no floor compares two
    // loads around its span.
    static std::uint64_t RecycleEpoch() noexcept {
        return recycle_epoch_.load(std::memory_order_seq_cst);
    }

    // This run's pages - the live chain and the recycle list - appended to
    // `out`, for the volume census (`server/volume_census.hpp`). The caller
    // holds the log quiescent, as every other reader of `pages_` is the
    // appender itself.
    void AppendOwnedPages(std::vector<PageId>& out) const {
        for (const TrackedPage& page : pages_) out.push_back(page.page_id);
        for (const TrackedPage& page : floor_held_) out.push_back(page.page_id);
        out.insert(out.end(), recycle_.begin(), recycle_.end());
    }

private:
    // The page the next record goes on, **held**: the caller appends
    // through the hold that checked its room (BN-S3,
    // `workorder-bn-opt-read-update-path.md`), not through a second
    // fetch of the same page.
    StatusOr<storage::PageRef> TailFor(std::uint64_t trx_id, std::size_t need);
    // Appends the PAGE_INIT for a new or reclaimed page and returns its
    // LSN - `wal::kNoLsn` on the unlogged path. **Stamping is separate**
    // because FormatUndoPage memsets the frame, `page_lsn` included, so
    // the stamp must follow the format while on a reclaimed page the
    // format must follow the append (TailFor says why).
    StatusOr<wal::Lsn> LogPageInit(std::uint64_t trx_id, PageId page_id);
    Status StampInit(PageId page_id, wal::Lsn lsn);
    Status LogUndoWrite(std::uint64_t trx_id, PageId page_id, std::uint16_t offset,
                        const UndoRecordFields& fields, std::span<const std::byte> image);
    // Moves every settled page - maximum writer below the horizon, or with
    // nothing to reuse then, every writer settled - from the old end of the
    // chain to the recycle list. Stops at the first page that fails (append
    // order is not id order, so later pages may be settled too; skipping
    // them is conservative and bounds the pass), asks about at
    // most `kSettleBatch` pages' writers, and never takes the tail, whose
    // free space is in use.
    void ReclaimSettledPages();

    storage::PageStore& store_;
    wal::WalManager* wal_;
    // The log's current page. kInvalidPageId until the first append, and after a restart:
    // a page from a previous run is still readable through a tuple's
    // undo_ptr, but nothing appends to it, because its free space is not
    // recorded anywhere this log reads at startup.
    PageId tail_ = kInvalidPageId;

    // This run's chain, oldest first, each page with the largest writer id
    // ever appended to it - the purge bound, kept here because a record
    // does not store its own writer and the page header has no 48-bit
    // field free. `pages_.back().page_id == tail_` whenever non-empty.
    struct TrackedPage {
        PageId page_id = kInvalidPageId;
        std::uint64_t max_trx_id = 0;
        std::vector<std::uint64_t> writers;  // each once; max_trx_id among them
    };
    std::deque<TrackedPage> pages_;  // taken from the front a batch at a time
    // Pages out of the chain that wait for the floor alone (the purge note).
    std::vector<TrackedPage> floor_held_;
    std::vector<PageId> recycle_;
    std::function<std::uint64_t()> horizon_;
    std::function<UndoWriters(std::span<const std::uint64_t>)> settled_;
    std::uint64_t pages_recycled_ = 0;

    // Raised before a reused page's bytes change (`TailFor`); the header
    // says why it is the process's and what orders it.
    static inline std::atomic<std::uint64_t> recycle_epoch_{0};
};

}  // namespace kds::txn
