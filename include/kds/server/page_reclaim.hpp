#pragma once

// **DROP TABLE page reclamation** (`instructions/v3.0.0/workorder-bf-drop-table-page-reclaim.md`).
//
// A dropped relation's tombstone carries the roots its pages hang from
// (`SysObjectRow::pending_roots`, BF-R2). This class turns those roots back
// into free ids, one bounded step at a time, on core 0's system tick
// (BF-Q16):
//
// 1. **The gate (BF-R4).** Nothing is read or freed until the durable redo
//    start `D` is at or past the job's gate: no later mount can then replay
//    a record that names one of the relation's pages. For a tombstone a
//    mount found pending the gate is the end of that mount's recovery scan;
//    every record that names the pages precedes the drop's commit, which
//    precedes that end. No WAL record is added.
// 2. **The walk (BF-R3).** From the anchor: the clustered tree by descent
//    plus its leaf chain, every tree an anchor slot names by descent plus
//    its leaf chain, and the var-heap
//    chain. Every page is checked for the class its parent says it is and
//    for its owner - the relation's oid, or the slot's index oid. A page
//    that fails is counted (`reclaim_skipped`) and neither freed nor
//    descended through; one that is already free is passed over. A page
//    reached twice by descent refuses the job.
// 3. **The frees (BF-R5, BF-R7).** Children before parents: every tree's
//    leaves, a map sync, then each internal level in turn with a sync after
//    it; each chain - a heap's data pages, the var-heap's - tail-first with
//    a sync each time it leaves a map region; the anchor last and a sync. At most `kReclaimBatchPages` frees a step; a
//    deferred free ends the step and is asked again at the next.
// 4. **The clear.** Only once every free is durable is the tombstone's word
//    overwritten to 0 (`Catalog::ClearPendingRoots`), so a crash before it
//    leaves the job pending and the next mount drives it again. The walk's
//    checks make that re-drive idempotent: a freed page is passed over, and
//    one another relation has reused fails the owner check.
//
// **Which jobs exist.** A relation's: the tombstones a mount finds pending
// (BF-R8): no statement of that run can reach their pages - the name
// resolves NotFound, every memo and cache is built after the mount, and a
// trail entry for the dead oid is dropped at `TrailReplay::Build`
// (BF-S1's Census B). And a drop committed during the run (BF-R9), queued
// at its commit and walked only once every core's statement epoch has
// reached the schema word the commit moved to (`statement_epoch.hpp`). A
// crash loses that queue; the next mount finds the tombstone pending.
//
// **An index tree's** (BY, `instructions/v3.4.0/workorder-by-reindex-drop-
// index-reclaim.md`): a live relation's slot whose index no live row names -
// a committed `DROP INDEX`, a rolled-back or failed `CREATE INDEX` - found
// at mount (BY-R1) or queued at its decide (BY-R2), gated the same way. Its
// walk reads the slot's root and takes nothing else of the anchor; its
// clear removes the slot (BY-R4, BY-R5). **One job owns a tree** (BY-R3): a
// relation's job walks every slot, so every index job of the same relation
// is dropped before any job of the step walks.
//
// **Threading.** Stepped from one thread, core 0's reactor. The inbox the
// `Enqueue*` calls write is the one structure any core touches, under its
// own latch; the counters are atomic because `SHOW META` reads them from
// any core. The store calls it
// makes are the store's own concurrency (`device_page_store.hpp`), and the
// clear is an ordinary catalog write under the page latch.

#include <atomic>
#include <cstdint>
#include <deque>
#include <functional>
#include <mutex>
#include <span>
#include <string>
#include <unordered_set>
#include <vector>

#include "kds/base/common.hpp"
#include "kds/base/log.hpp"
#include "kds/base/status.hpp"
#include "kds/catalog/catalog.hpp"
#include "kds/server/statement_epoch.hpp"
#include "kds/storage/device_page_store.hpp"
#include "kds/wal/record.hpp"

namespace kds::server {

// Frees one step may make (BF-R8, BF-Q13): a constant, not a key, because
// it only paces a background task. A step's cost is up to 64 frame-table
// holds plus its map syncs: one per tree level it finishes and one per run
// of a chain's pages in one map region.
inline constexpr std::size_t kReclaimBatchPages = 64;

// BF-R11's reclaim half, read by `SHOW META` on every core.
struct ReclaimCounters {
    std::atomic<std::uint64_t> pending{0};   // jobs still owed: tombstones, index trees
    std::atomic<std::uint64_t> deferred{0};  // frees a held frame deferred
    std::atomic<std::uint64_t> skipped{0};   // pages BF-R3's check refused
    std::atomic<std::uint64_t> refused{0};   // jobs refused, left pending

    void Reset() noexcept {
        pending = 0;
        deferred = 0;
        skipped = 0;
        refused = 0;
    }
};

class PageReclaimer {
public:
    PageReclaimer(catalog::Catalog& catalog, storage::DevicePageStore& store,
                  ReclaimCounters& counters, Logger* log) noexcept
        : catalog_(catalog), store_(store), counters_(counters), log_(log) {}

    PageReclaimer(const PageReclaimer&) = delete;
    PageReclaimer& operator=(const PageReclaimer&) = delete;

    // Queues every tombstone the catalog holds pending, gated on `D`
    // reaching `gate_lsn` - the end of the mount's recovery scan.
    //
    // **And every create the mount's undo retired** (`undone`; DV-S2,
    // `instructions/v3.5.0/workorder-dv-unreachable-page-reclaim.md`): a
    // crash loser's relation, whose `sys.tables` row is gone, so nothing
    // else names its pages. Gated on `undone_gate`, the log's end after
    // undo: unlike a drop's, a loser's own rows were compensated on the
    // relation's pages, and those records must lie below the redo start
    // before a page is freed. **Its oid can be issued again before the job
    // runs** (`page.md` §2a: a burned oid after a restart), so the owner
    // check tells nothing apart here; what keeps the new relation's pages
    // is that the walk follows links from the loser's own anchor, and the
    // whole walk precedes the first free. **Nothing keyed by that oid is the
    // loser's either** (AUDIT_001 06-1, `[quiet-wrong]`): the job asks for no
    // pending leaves and forgets nothing under it (`Job::oid_reissuable`).
    // The leaves the loser unlinked, if any, are on recovery's own list.
    Status CollectAtMount(wal::Lsn gate_lsn,
                          std::span<const catalog::Catalog::PendingReclaim> undone = {},
                          wal::Lsn undone_gate = 0);

    // **A create rolled back during the run** (DV-S2), queued at its
    // transaction's end as a rolled-back `CREATE INDEX`'s tree is (BY-R2):
    // gated on `D` reaching `gate` - the log's end at the rollback, past
    // every record the create and its rows wrote - and on every statement
    // epoch reaching `word`. Walked as a dropped relation's pages are, every
    // page checked for the relation's oid; it owes no row, so its clear
    // writes nothing. A crash loses it, and the pages stay leaked
    // (`known-gaps.md`).
    void EnqueueUndoneCreate(catalog::Oid oid, catalog::PendingRoots roots, wal::Lsn gate,
                             std::uint64_t word);

    // **A drop committed during the run** (BF-R9), queued by its commit arm
    // from whichever core committed it: gated on `D` past the commit and on
    // every statement epoch reaching `word`, the schema word after the
    // commit's move. Thread-safe: the inbox is the one structure a peer
    // touches, and `Step` drains it on core 0. A crash loses the inbox; the
    // next mount finds the tombstone pending and drives it (BF-R7).
    void EnqueueCommittedDrop(catalog::Oid oid, catalog::PendingRoots roots,
                              wal::Lsn commit_lsn, std::uint64_t word);

    // **An index tree its DDL orphaned during the run** (BY-R2,
    // `instructions/v3.4.0/workorder-by-reindex-drop-index-reclaim.md`): a
    // committed `DROP INDEX`, or a rolled-back `CREATE INDEX` whose tree was
    // logged. Gated as a relation's drop is, until the redo start reaches
    // `gate` and every statement epoch `word`; the root is read from the slot when the job
    // walks, and the job ends by removing the slot (BY-R4, BY-R5).
    //
    // **`regate`: a rolled-back create whose tree peers wrote into** (CI §3.5
    // A5, `instructions/v3.4.0/workorder-ci-online-index-build.md`). An
    // online build's index is maintained by writers on other cores, and one
    // whose statement began before the rollback keeps logging into the tree
    // above `gate` until it ends. So once the epochs pass - every such
    // statement has ended - the gate is taken again at the log's end read
    // after that (the next `Step`'s `appended_lsn`), and the job waits for
    // the redo start to pass that too.
    void EnqueueOrphanedIndex(catalog::Oid rel_oid, PageId anchor, catalog::Oid index_oid,
                              wal::Lsn gate, std::uint64_t word, bool regate = false);

    // One bounded step against the durable redo start `durable_redo_start`.
    // Returns OK when it did nothing or made progress; a job that cannot
    // proceed for a reason a later step cannot change is refused - counted,
    // logged, left pending for the next mount - and never fails the step.
    // `appended_lsn` is the log's end, read by the caller before this step;
    // a `regate` job takes it at the first step after the one that saw its
    // epochs pass. 0 (no log) leaves its gate as it was.
    Status Step(wal::Lsn durable_redo_start, const StatementEpochs* epochs = nullptr,
                wal::Lsn appended_lsn = 0);

    // Whether `Step` has anything to do: a job, those still in the inbox
    // included, or a finished relation's forget the hook put off. Core 0's, as
    // `Step` is.
    bool owes_step() const noexcept {
        return counters_.pending.load(std::memory_order_relaxed) != 0 || !forgets_owed_.empty();
    }

    // Jobs this run still holds, refused ones included.
    std::size_t jobs() const noexcept { return jobs_.size(); }

    // The creates that did not stand whose jobs this run still holds, for
    // the volume census: no catalog row names their roots, so the queue is
    // the one place they are named. Core 0's, as `Step` is; the inbox's are
    // not listed until a step drains them.
    struct UndoneCreate {
        catalog::Oid oid = 0;
        catalog::PendingRoots roots;
        bool oid_reissuable = false;
    };
    std::vector<UndoneCreate> UndoneCreates() const;

    // **The walk alone, freeing nothing** (BF-R12): every page `roots`
    // reach for relation `oid`, by the same descent, links and checks a
    // reclaim makes, with the count of pages the check refused - a link to a
    // page that is free or never written among them. The sim's
    // census ledgers a drop with it, and asks it of every live relation:
    // a live relation's walk skips nothing and shares no page with another.
    // Not gated, and not counted in `ReclaimCounters`. `oid_reissuable` as
    // the job's: the leaves pending under `oid` are not this walk's.
    struct Reach {
        std::vector<PageId> pages;
        std::uint64_t skipped = 0;
    };
    StatusOr<Reach> ReachFrom(catalog::Oid oid, catalog::PendingRoots roots,
                              bool oid_reissuable = false);

    // **The crash-cut seam**: runs at every point a crash can cut a reclaim
    // - after each free, after each map sync, and on each side of the
    // tombstone's clear - naming which. A cell takes a crash image there.
    // Set and cleared while no step runs; empty in production.
    void SetCutForTest(std::function<void(const char*)> hook) { cut_for_test_ = std::move(hook); }

    // **Told each relation whose reclaim finished** (FE-S3, FE-Q2 (a)): a
    // dropped relation's, or a create's that never stood, once its pages
    // are free and its owing record cleared - on the step's thread, core
    // 0's tick. The instance forgets its statistics there; a hook answering
    // false (a store's latch was busy) is asked again at the next step. An
    // index's reclaim tells nothing. Set before the first step.
    // **A dropped relation's unlinked leaves** (BTREE-AB-001 F3): pages no
    // descent and no link of its tree reaches, held on the retire's pending
    // list. A relation job's walk takes them with its tree's leaves, so the
    // drop frees them; the list's own free then finds each gone or another
    // owner's and drops it. The drop's gates are enough for them: its `X`
    // waited out every transaction that wrote the relation, and the
    // statement epoch every statement that bound it. Unset, a drop leaves
    // them to the list's free.
    //
    // `claim` is set by a job's walk, whose frees take the pages from the
    // list's; a walk that frees nothing (`ReachFrom`) only asks.
    void SetPendingLeaves(std::function<std::vector<PageId>(catalog::Oid, bool claim)> source) {
        pending_leaves_of_ = std::move(source);
    }
    void SetOnRelationReclaimed(std::function<bool(catalog::Oid)> hook) {
        on_relation_reclaimed_ = std::move(hook);
    }

private:
    // What the parent says a page is: the class to check, and the owner.
    enum class Expect : std::uint8_t { kAnchor, kBtree, kIndex, kVarHeapChain };

    struct Visit {
        PageId page = kInvalidPageId;
        Expect expect = Expect::kBtree;
        std::uint64_t owner = 0;
        // A tree page: the level its parent routes to (0 is a leaf); a
        // root's is unknown until read. A chain page: its chain's index.
        std::uint16_t level = 0;
        std::uint32_t chain = 0;
        // Reached by a leaf's sibling link rather than by descent. Such a
        // page is often one a descent already reached, which is no cycle;
        // a page a *descent* reaches twice is.
        bool by_link = false;
    };
    static constexpr std::uint16_t kAnyLevel = 0xFFFF;

    // One free of the plan, and whether a map sync follows it. A chain
    // page's id is withheld from reuse until that sync: reused before it, the
    // page would cut the chain ahead of a free the device does not hold yet.
    struct Free {
        PageId page = kInvalidPageId;
        bool sync_after = false;
        bool in_chain = false;
    };

    enum class Phase : std::uint8_t { kWalk, kFree, kClear, kRefused };

    struct Job {
        // The relation; with `index_oid`, the relation whose anchor holds the
        // owed slot, and `roots.anchor` that anchor (BY-R4).
        catalog::Oid oid = 0;
        catalog::Oid index_oid = 0;
        catalog::PendingRoots roots;
        // A create that never committed (DV-S2): no tombstone to clear.
        bool undone_create = false;
        // An undone create a mount found: a live relation of this run can hold
        // the oid, so the job touches nothing found by it.
        bool oid_reissuable = false;
        wal::Lsn gate = 0;
        // The schema word every running statement must have revalidated at
        // (BF-R9); 0 for a tombstone a mount found, which no statement of
        // its run can reach (BF-R8).
        std::uint64_t word = 0;
        // Take `gate` again at the log's end once `word` passes (CI A5).
        bool regate = false;
        Phase phase = Phase::kWalk;
        // The walk's frontier, every page it took, and what it found: tree
        // pages by level (every tree's level-L pages together), a heap's data
        // pages and each chain in link order. A leaf's sibling link, kept until the
        // descents are done, finds a leaf no descent reaches.
        std::vector<Visit> frontier;
        std::vector<Visit> leaf_links;
        std::unordered_set<PageId> seen;
        std::vector<std::vector<PageId>> levels;
        std::vector<PageId> data_pages;
        std::vector<std::vector<PageId>> chains;
        bool anchor_live = false;
        // Pages BF-R3's check refused, this job's own count.
        std::uint64_t skipped = 0;
        // A walk for `ReachFrom`: nothing here reaches the counters.
        bool census = false;
        std::string refusal;
        // The last visit met a refused fault (BE-R4's `ResourceExhausted`):
        // put back, and the step ends.
        bool stalled = false;
        // The plan, and how far it has gone.
        std::vector<Free> plan;
        std::size_t next = 0;
    };

    // Reads up to `budget` pages of the walk; false when the job refused.
    bool WalkSome(Job& job, std::size_t& budget);
    // Reads one page and queues what it names; false when the job refused.
    bool VisitOne(Job& job, const Visit& visit);
    // Takes a page the check passed: into the walk's record, false on a
    // descent that reaches it twice.
    bool Take(Job& job, const Visit& visit, PageId page);
    void BuildPlan(Job& job);
    // Frees up to `budget` pages; false when the job refused.
    bool FreeSome(Job& job, std::size_t& budget);
    void Refuse(Job& job, const std::string& why);
    // BY-R3: drops every index job whose relation has a job of its own.
    void DropIndexJobsOfRelationJobs();
    static Job MakeJob(catalog::Oid oid, catalog::Oid index_oid, catalog::PendingRoots roots,
                       wal::Lsn gate, std::uint64_t word);
    void Enqueue(Job job);
    // The job's owing record settled once every free is durable: a
    // tombstone's word, or an index's slot (BY-R5).
    Status Clear(const Job& job);
    static std::string JobName(const Job& job);
    void Skip(Job& job, PageId page, const std::string& why);

    catalog::Catalog& catalog_;
    storage::DevicePageStore& store_;
    ReclaimCounters& counters_;
    Logger* log_;
    std::deque<Job> jobs_;
    // Committed drops from every core, drained into `jobs_` by `Step`.
    std::mutex inbox_latch_;
    std::vector<Job> inbox_;
    std::function<void(const char*)> cut_for_test_;
    std::function<bool(catalog::Oid)> on_relation_reclaimed_;
    std::function<std::vector<PageId>(catalog::Oid, bool)> pending_leaves_of_;
    std::vector<catalog::Oid> forgets_owed_;  // the hook answered false
    void Cut(const char* what) {
        if (cut_for_test_) cut_for_test_(what);
    }
};

}  // namespace kds::server
