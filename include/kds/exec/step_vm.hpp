#pragma once

#include <algorithm>
#include <atomic>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

#include "kds/base/status.hpp"
#include "kds/catalog/catalog.hpp"
#include "kds/exec/budget.hpp"
#include "kds/exec/bytes_fold.hpp"
#include "kds/exec/chain_frame.hpp"
#include "kds/exec/read_ahead.hpp"
#include "kds/exec/step_chain.hpp"
#include "kds/exec/trail_collector.hpp"
#include "kds/exec/trail_replay.hpp"
#include "kds/sched/clock.hpp"
#include "kds/sched/coro.hpp"
#include "kds/stats/cabin_store.hpp"
#include "kds/storage/page_store.hpp"
#include "kds/storage/visit.hpp"
#include "kds/txn/visibility.hpp"

// Executes a compiled StepChain (docs/inflight/in-progress/parser-v2-workplan.md V17).
//
// ---- What this is not --------------------------------------------------
//
// There is **no shape analysis here**. The executor does not look at a
// statement and decide anything: which relation is read in which order,
// which step descends and which walks, where each predicate is evaluated -
// all of it was settled by the compiler and is sitting in the chain. This
// file is a loop that does what it is told. That is deliberate and
// grep-checkable: a second place that reasons about shape is a second
// answer to "what does this statement do", and the first one is the one a
// Waystone trail was recorded against.
//
// ---- The three rules for nested access (spec I15) -----------------------
//
// R1 - **decode before descending.** A relation walk hands out a span into
//      a live page frame. Descending into the next step fetches another
//      page, and nothing pins the first: the span may be invalidated
//      underneath. So a step decodes its row into the chain frame and
//      *releases the span* before the nested loop runs. Enforced by
//      PageSpanGuard below rather than left to discipline: the pool
//      evicts (docs/spec/eviction.md), so a span held across a fetch can
//      point into a reclaimed frame.
//
// R2 - **nested steps are read-only.** Every page a nested step touches is
//      fetched for read. Structural: the walk is opened with
//      PageAccess::kRead and there is no write path in this file at all.
//
// R3 - **recursion is bounded at both ends.** The parser caps nesting and
//      so does the compiler; the executor carries its own depth counter,
//      because a bound only one layer enforces is not a bound.

namespace kds::exec {

class OutputSort;  // exec/sort.hpp

// Called once per output row, with the frame holding every bound relation.
// Returning kStop ends the statement successfully - which is what `LIMIT`
// and a top-level `EXISTS` will use, and which V03 made expressible.
using RowSink = std::function<StatusOr<storage::VisitControl>(const ChainFrame&)>;

// What one step did.
//
// `relation_opens` counts the times the step began reading its relation -
// a walk started, a descent made, or a trail replayed, since all three read
// a page. It is how "a false uncorrelated EXISTS opens zero pages" is
// checkable: the claim is about work not done, and work not done leaves no
// other trace. Pair it with `trail_replays` to tell a replay from a
// descent; `relation_opens` alone cannot, and deliberately does not try -
// it answers "did this step touch its relation at all".
//
// `rows_examined` and `rows_matched` are the pair that makes **selectivity
// visible**: how many tuples the step decoded, and how many of those
// survived its residual list. A statement that is slow because a step
// reads a hundred rows to keep one says so here, and nowhere else - the
// totals alone cannot, because they cannot say *which* step.
struct StepStats {
    std::uint64_t relation_opens = 0;
    std::uint64_t rows_examined = 0;   // tuples filtered: decoded, or rejected by the scan
                                       // kernel before any decode (BM-R2)
    std::uint64_t rows_matched = 0;    // of those, the ones passing the residual
    // Of `rows_examined`, the ones the scan kernel rejected before any
    // decode (BM-R2: examined, never matched). A witness for the cells that
    // the kernel ran, and printed nowhere, so `ANALYZE` reads the same with
    // `scan_kernel` on and off.
    std::uint64_t rows_kernel_rejected = 0;
    // Of `rows_matched`, the ones a `BytesFold` took from the page's bytes
    // (EH-S1) and the row sink never saw. Not printed by `ANALYZE`: it says
    // which path a row took, never what the statement answered.
    std::uint64_t rows_folded_in_place = 0;
    std::uint64_t sub_chain_runs = 0;  // sub-chain evaluations, hoisted or per row

    // V19's meters.
    //
    // `probe_memo_hits` counts descents skipped because the step's key
    // repeated. `correlated_scans` counts sub-chain evaluations whose
    // driving step **actually walked** its relation - the shape that makes
    // a statement quadratic, and the one worth being able to point at when
    // a statement is refused for its budget. Counted at execution (since
    // 2026-08-19, replacing a compile-time kind test), so a served probe,
    // which walks nothing, counts nothing.
    std::uint64_t probe_memo_hits = 0;
    std::uint64_t correlated_scans = 0;

    // Var-heap values fetched to complete a row (row_codec.hpp's
    // ResolveSpills). Counted per step because it is a property of the
    // *relation* a step reads - a wide-string table pays it and a numeric
    // one never does - and because it is the one page fetch on the decode
    // path that a row count does not imply.
    std::uint64_t spill_fetches = 0;
    // The var-heap page reads of those that were vectors, a shared page once a
    // value (PLAN-AF-001-R6).
    std::uint64_t vector_pages = 0;

    // Pages this step demonstrably read (cabin-controller.md §II.2
    // S2 - the cost-benefit model's currency is page accesses, and this is
    // its collector). Counted exactly where the count is exact: a walk
    // counts each chain page once as the visitor crosses onto it, and every
    // keyed access - a descent, a replay verify, a memo re-read, an index
    // seek or resolve - counts **one** per access rather than one per
    // b-tree level, because the VM sees the descent as a call, not a path.
    // An undercount on descents is the honest direction: the signal exists
    // to price *scans*, where it is exact.
    std::uint64_t pages_fetched = 0;

    // Waystone replay (workplan P11). `trail_replays` counts descents this
    // step skipped because a recorded location validated; `trail_misses`
    // counts consultations that found an entry and fell through anyway -
    // the page gone, the slot retired, or a different tuple at the target.
    //
    // **`trail_replays` is how spec §11-4 is checked rather than asserted.**
    // A trail may replace a lookup and never a search (invariant 9), so a
    // step whose predicate is not a tuple key equality must report zero here
    // forever. That is a property nothing else makes visible: a search that
    // was wrongly skipped returns *plausible* rows, so the only evidence is
    // the work not done.
    std::uint64_t trail_replays = 0;
    std::uint64_t trail_misses = 0;

    // A kRange walk that stopped early because a page's `min_key` proved
    // the rest of the relation is past the high bound. 0 or 1 per
    // execution - it counts the *stop*, not the pages skipped, because the
    // pages after it are never fetched and so were never counted.
    //
    // The honest reading: non-zero means the range ended before the
    // relation did. Zero means either the range reached the end or nothing
    // was pruned, and `rows_examined` is what tells those apart.
    std::uint64_t range_pages_pruned = 0;

    // Pages of `pages_fetched` a walk passed whole, every slot retired, with
    // `pass_emptied_leaves` on (BTREE-AB-001 F1): read, never slot-visited.
    // 0 with the key off.
    std::uint64_t pages_passed = 0;

    // Secondary index (docs/spec/index.md §§1, 7).
    //
    // `index_entries_scanned` counts entries the walk read between its two
    // bounds; `index_rows_resolved` counts the tuple keys it then descended for.
    // The gap between them is what the layer actually saved, and it has two
    // sources the third counter separates: a duplicate tuple key (maintenance is
    // append-only, so a key round trip leaves two entries naming one row)
    // and `index_entries_filtered`, the entries whose own bytes - a key
    // column past the bounds, or a covered one - failed a conjunct (spec §7).
    // **One per entry, on every step, and so no count of rows**: a row with
    // several entries counts each that fails, resolved by another or not
    // (AT-S22). It bounds the descents avoided from above. What is saved is a
    // *descent*, never a base read: visibility still requires the tuple.
    std::uint64_t index_entries_scanned = 0;
    std::uint64_t index_entries_filtered = 0;
    std::uint64_t index_rows_resolved = 0;

    // The step's window (`read_ahead_pages`, `page.md` §12.1); zero with it off.
    AheadCounts ahead;
    // The times the step walked its index between one pair of bounds: one
    // an opening of an equality or a range step, one a value of a key set
    // (CU), one a descent under `INDEX (SKIP)`, and none where the step fell back to a walk of its relation -
    // which `relation_opens` cannot tell from a use - but for an index
    // union's and a capped step's, which read their index before they
    // declined. Printed nowhere;
    // `sys.indexes`' `probes` and `ranges` are folded from it (DF-S3).
    std::uint64_t index_walks = 0;

    // Cabin (docs/spec/cabin.md §7's "ANALYZE narrates all three").
    //
    // `cabin_hits` counts probes served from an observed value's entry set -
    // authoritatively, so the relation was **not** walked; `cabin_misses`
    // counts probes for a value nothing has observed, which walked. Those
    // two are the layer's whole story, and the pair is what makes "the
    // second execution stops scanning" checkable rather than asserted:
    // a hit with `rows_examined` still equal to the relation's size would
    // mean the set was not actually serving.
    //
    // `cabin_hint_hits` / `cabin_hint_misses` split the C6 advisory tier out
    // of that: how often an entry's location was still right, and how often
    // it had to be resolved through the tuple key instead. A rising miss count is a
    // relation whose tuples are moving - a btree leaf divided, or a row
    // placed below them shifted them a slot (BD-R2); the tuple key check catches
    // both (BD-R3's epoch rule: a shift bumps no epoch).
    //
    // `cabin_recordings` counts values that *became* observed during this
    // step - the miss path paying for the next execution's hit.
    std::uint64_t cabin_hits = 0;
    std::uint64_t cabin_misses = 0;
    std::uint64_t cabin_entries_served = 0;
    std::uint64_t cabin_hint_hits = 0;
    std::uint64_t cabin_hint_misses = 0;
    std::uint64_t cabin_recordings = 0;

    // The statement-local inner build (join-inner-build.md §4's
    // honesty clause; workplan JB3/JB4 collect, JB7 prints).
    //
    // `inner_builds` counts maps this step *published* - a completed first
    // walk on an annotated step, so 0 or 1 per step. Per *statement* it is
    // one per annotated step, which is more than one as soon as the join
    // is: a three-relation walked join annotates two steps and totals 2.
    // `build_rows`
    // counts entries bucketed while building: every walked row that passed
    // the step's non-correlated residual, matching or not, which is why it
    // can exceed `rows_matched` and is the number that pins "the map holds
    // the whole relation's match sets" (JB3's done-condition).
    // `build_probes` counts the outer rows served from a built map instead
    // of walking - spec §4's `probes=k` minus the first row, whose walk
    // was the build.
    std::uint64_t inner_builds = 0;
    std::uint64_t build_rows = 0;
    std::uint64_t build_probes = 0;

    StepStats& operator+=(const StepStats& other) noexcept;
};

// What one branch of an index union did (PLAN-AD-001): what it read of
// `kMaxUnionReads`, and of its index - the entries, the walks between a pair
// of bounds - and the rows resolved for a key it was the first to find.
struct UnionBranchStats {
    std::uint64_t reads = 0;
    std::uint64_t entries_scanned = 0;
    std::uint64_t index_walks = 0;
    std::uint64_t rows_resolved = 0;
};

// What an execution did, per step.
//
// Indexed by `Step::step_id`, which is global across the whole statement:
// the outer chain and every sub-chain share one counter (step_chain.hpp),
// so a step_id identifies a step without any parent linkage and this
// vector needs none either.
//
// Total() sums them into the statement-wide view.
struct ExecStats {
    std::vector<StepStats> steps;

    // Whether the outermost walk stopped before its end - a LIMIT's quota
    // or a sink's stop. A stopped run's counts describe a prefix, so the
    // join planner's statistics fold nothing from it (plan-stats.md PS2).
    bool stopped = false;

    // The branches of the statement's index union - one step at most, the
    // outermost block's driving one - and whether it declined to the walk.
    // Not on `StepStats`, which every step of every statement pays for.
    std::vector<UnionBranchStats> union_branches;
    bool union_declined = false;
    // The driving step's index asked for more than its plan's `CAP` (`CapOf`)
    // or, under `INDEX (SKIP)` with none, than `kMaxSkipValues`, so the step
    // walked its relation.
    bool cap_declined = false;
    // The leading values an `INDEX (SKIP)` step found.
    std::uint64_t skip_values = 0;
    // The distances computed, whatever read them (`ChainFrame::CountDistance`):
    // the statement's and no step's, as a computed value is none's.
    std::uint64_t distances = 0;

    // The step's counters, growing the vector as needed. Called on the hot
    // path, so it does not check anything a compiled chain guarantees, and
    // is defined here so it inlines: it runs per counter bump on every row a
    // walk examines (BN-S3,
    // `workorder-bn-opt-read-update-path.md`).
    //
    // Forced inline, the growth out of line: GCC kept `For` a call at all
    // 25 sites in the walk's coroutine bodies, 2 % of a scan's server CPU
    // (`bench/v3.2.0/results-ca-s0-premise-*.md`), and moving `resize` out
    // alone did not change its mind. `Execute` pre-sizes, so the walk never
    // takes the cold path.
    [[gnu::always_inline]] StepStats& For(std::uint32_t step_id) {
        if (step_id >= steps.size()) [[unlikely]] return Grow(step_id);
        return steps[step_id];
    }

    // Summed across every step - the old statement-wide view.
    StepStats Total() const noexcept;

private:
    StepStats& Grow(std::uint32_t step_id);
};

// Runs `chain` and calls `sink` for each row that satisfies it.
//
// Rows arrive in the order the chain produces them: steps[0] in relation
// order, and for each of its rows, steps[1] in relation order, and so on.
// That is the written order of the statement, which spec §1 makes a client
// contract.
//
// Fails with `CardinalityViolation` when a scalar subquery returns more
// than one row - a runtime verdict, since parse time cannot prove
// cardinality in general (spec §2) - and with `ResourceExhausted` when the
// statement spends `budget` (exec/budget.hpp).
//
// `trail`, when given, collects the tuples that trail-replayable steps
// accepted, in execution order (exec/trail_collector.hpp, workplan P09).
// Null means nothing is recording, which is a valid production
// configuration and costs one null check per accepted row.
//
// **Passing a collector cannot change what this returns.** It is written
// to and never read here; no branch below depends on its contents, and a
// full one drops silently rather than failing the statement. That is what
// makes "results are identical with recording on and off" a property of
// the structure rather than of the test data.
//
// `replay`, when given, is the trail a previous execution of this instance
// recorded (exec/trail_replay.hpp, workplan P11/P13). **Passing it cannot
// change what this returns either**, and for a sharper reason than the
// collector's: a trail supplies only a *location*, which is then read and
// filtered by the same code a descent's location would have been. Every
// entry is validated first, and any failure falls through to the descent
// for that step alone. Deleting every trail in the database changes
// latency and nothing else (invariant 8).
// `cabins`, when given, is the instance's Cabin store (stats/cabin_store.hpp,
// docs/spec/cabin.md). **Passing it cannot change what this returns either**,
// and the argument is a third variation on the same theme: a Cabin supplies a
// set of *locations*, each of which is then read and filtered by the code a
// walk would have fed - visibility, the residual (which still carries the
// cabin's own equality), sub-chains, the next step. What it changes is which
// rows are *looked at*: a served value reads its entries instead of the
// relation. Deleting every Cabin in the database costs latency and nothing
// else, one value at a time (spec §1's corollary).
// `snapshot` is the read view every tuple is filtered through, plus the
// undo log an invisible writer is stepped back through (docs/spec/txn.md §4).
// **It is applied at exactly one place** - `AcceptTupleAt` - which every
// access kind funnels into: the chain walk, the btree descent, the probe
// memo, a Waystone replay and a Cabin resolve. That is what makes Waystone
// §3.1 rule 2 ("MVCC visibility is applied exactly as it would be on the
// authoritative path") true by construction rather than by discipline.
//
// The default snapshot (null) admits every writer and needs no undo log.
// `indexes` is the read-path switch (`indexes`, default on). Off makes an
// index step take the walk it would have taken had the index not existed -
// **the compiled chain is unchanged either way**, exactly as `cabins` leaves
// a `kCabinProbe` step compiled and steers only the branch inside it. That is
// what keeps the plan `f(shape, catalog)`, and it makes the A/B comparison a
// sharper test than a compiler switch would: identical plan, identical rows,
// different work.
//
// There is deliberately no switch for index **maintenance**. An index that
// stops being maintained is *wrong* rather than slow, and a config key that
// can produce a wrong answer is not a config key.
// `sorter` is the top-N `sink` offers its rows to, asked ahead of it where the
// last step says what to ask (`Step::ask_columns`); null asks nothing and the
// answer is the same.
// The executor declares nothing to the lock family: a statement's relations
// are declared at the bind (`step_compiler.hpp`, `PositionSink`, AT-S1), and
// the per-page slice `IS` the outermost walk reported until CP-S2a left with
// the slice unit (CP-Q3 (a), `txn.md` §5).
Status Execute(catalog::Catalog& catalog, storage::PageStore& store, const StepChain& chain,
               const RowSink& sink, ExecStats* stats = nullptr,
               const Budget& budget = Budget(), TrailCollector* trail = nullptr,
               const TrailReplay* replay = nullptr, stats::CabinStore* cabins = nullptr,
               const txn::Snapshot* snapshot = nullptr, bool indexes = true,
               BytesFold* fold = nullptr, OutputSort* sorter = nullptr);

// **A statement's walk yields every `pages_per_slice` pages** (BA-S15,
// BA-R12): the outermost walk, at the bottom of its page loop - its one
// place with no pin and no span - gives its core back with `sched::Yield`
// and continues on a later turn, so a long walk no longer holds every other
// session on its core until it ends (`sched.md` §3). Only the statement's
// own driver passes a policy: `Execute` above passes none and runs to the
// end as before, and a yield under the synchronous driver is resumed inline
// anyway. The pages counted are the outermost walk's, which bounds a scan;
// a nested-loop join's inner work under one outer page is not sliced. **The
// outermost index step yields too** (FA-S1), between two of the descents
// that resolve its rows, counted by `descents_per_slice()`; its collection
// of the range's entries is read whole first - but an index union's, which
// yields between two walks and between two leaves (`index.md` §8b), and a
// step's a few rows can end, which collects by passes (IX8d), and a skip's,
// which yields between two seeks or two leaves (IX8f). **A slice
// ends at its time too** (FA-S2, `SlicePolicy::clock`).
//
// **The boundary is where a cancel is observed** (docs/spec/protocol.md §10):
// `cancel`, when set, is the session's flag, taken there - before the yield
// and again after it - and a taken flag ends the walk `Cancelled`.
//
// **The boundary is where a streamed reply leaves** (CE,
// `instructions/v3.4.0/workorder-ce-streaming-reply.md`): `at_boundary`, when
// set, runs there before the yield - the rows emitted so far go to the
// client with no page held - and `resume_when`, when set, replaces the yield
// with a wait on it, which is how a client that is not reading parks the
// walk (CE-Q5 (a)). The caller owns both and keeps them alive for the walk.
struct SlicePolicy {
    std::uint32_t pages_per_slice = 64;
    // **An index step's slice is counted in descents** (FA-S1): the
    // outermost index step resolves the rows its range named one descent
    // each, and gives its core back every `descents_per_slice()` of them. A
    // descent is a row's work where a page is a leaf's, so the slice is
    // `kDescentsPerPage` descents a page: 1,024 by default, 256 for an
    // `analytic` session. `[PROPOSED]`, read against FA-S0's 0.5 us a
    // resolved row: a slice is about 0.5 ms hot, and a range under one
    // slice never reaches a boundary. **16, not 4**: at 4 a 2,000-row range
    // cost +1.8 % of its CPU at FA's close, gone at 16 (the close's results
    // file, §3 and §11.10) - a boundary is a flush of the rows so far and a
    // turn of the reactor, about 2 us by that figure's own arithmetic (14 us
    // over 7 boundaries) - and the slice's time (below) is what bounds a
    // slice whose descents are read from the device, so the count need not.
    static constexpr std::uint32_t kDescentsPerPage = 16;
    std::uint32_t descents_per_slice() const noexcept {
        return pages_per_slice * kDescentsPerPage;
    }
    // **A slice ends at its count or at its time, whichever comes first**
    // (FA-S2, `SliceClock` below). The count bounds a slice whose pages are
    // in the pool; one whose pages are read from the device is as long as
    // its reads. With a clock the walk asks it every `kPagesPerClockRead`
    // pages, and a slice older than `kSliceTimeNs` is spent. **The bound is
    // that plus the pages up to the next ask**: 2 ms and up to 8 pages for a
    // slice that began at a boundary; for a statement's first slice, whose
    // clock starts at its first ask, 8 pages, 2 ms and up to 8 more. A
    // statement under 8 pages never asks. Unset - a walk run where it
    // cannot park, a fixture - the count alone ends a slice. `[PROPOSED]`,
    // both: 2 ms is a fifth of FA-R1's bar, and a clock read an eighth page
    // is some 20 ns against a leaf's microseconds.
    static constexpr sched::MonoTimeNs kSliceTimeNs = 2'000'000;
    static constexpr std::uint32_t kPagesPerClockRead = 8;
    const sched::Clock* clock = nullptr;
    std::atomic<bool>* cancel = nullptr;
    std::function<void()> at_boundary;
    const std::function<bool()>* resume_when = nullptr;
    // **Where the outermost walk hands a leaf whose read would wait**
    // (DE-Q8, `storage/miss_refusal.hpp`). Set, the walk fetches each leaf
    // with `PageAccess::kScanNoWait`; a leaf the device cannot hand over at
    // once is given to this call, which returns what the walk parks on, and
    // the walk then fetches that leaf again, synchronously. The walk holds
    // no pin and no span there - it is the top of its page loop. Unset -
    // every walk run where it cannot park - a leaf is read as it always
    // was.
    std::function<const std::function<bool()>*(PageId)> hand_page;

    // The session's cancel, taken at a slice boundary (`protocol.md` §10):
    // `Cancelled` once, the flag cleared - one cancel, one statement.
    Status TakeCancel() const {
        if (cancel == nullptr || !cancel->exchange(false, std::memory_order_acq_rel)) {
            return Status::OK();
        }
        return Status::Cancelled("cancelled by request");
    }
};

// **A slice's age** (FA-S2): one rule for a `SELECT`'s walks and a write's
// (`CommandDispatcher::WalkSlice`). `Restart` begins the slice where its
// holder resumed - a boundary, a park - and reads the clock once; a slice
// never restarted begins at its first ask, so a statement that reaches no
// boundary reads no clock before its eighth page.
struct SliceClock {
    bool running = false;
    sched::MonoTimeNs began = 0;

    void Restart(const sched::Clock* clock) noexcept {
        running = clock != nullptr;
        if (running) began = clock->Now();
    }
    // Whether the slice is older than `SlicePolicy::kSliceTimeNs`, asked of
    // the clock at every `kPagesPerClockRead`th of the `done` pages or
    // descents since the slice began. `step` is how many of them the last ask
    // did not count: more than one where a row's vectors were read from pages
    // of their own (R8 of TYPE-AC-001), which may step over that count.
    bool Spent(const sched::Clock* clock, std::uint32_t done, std::uint32_t step = 1) noexcept {
        constexpr std::uint32_t kEvery = SlicePolicy::kPagesPerClockRead;
        if (clock == nullptr || done / kEvery == (done - std::min(step, done)) / kEvery) {
            return false;
        }
        const sched::MonoTimeNs now = clock->Now();
        if (!running) {
            running = true;
            began = now;
            return false;
        }
        return now - began >= SlicePolicy::kSliceTimeNs;
    }
};

// The statement's chain as a coroutine its caller awaits - `Execute`'s body,
// yielding per `slice`. Everything the chain reads must outlive the
// coroutine: the caller owns the chain, the sink, the stats, the trail, the
// replay and the snapshot across every suspension.
sched::Coro ExecuteAsync(catalog::Catalog& catalog, storage::PageStore& store,
                         const StepChain& chain, const RowSink& sink, ExecStats* stats,
                         const Budget& budget, TrailCollector* trail, const TrailReplay* replay,
                         stats::CabinStore* cabins, const txn::Snapshot* snapshot, bool indexes,
                         const SlicePolicy& slice, BytesFold* fold = nullptr,
                         OutputSort* sorter = nullptr);

// Evaluates one step's conjuncts that read no sub-chain against a frame
// already holding that step's row; `StepSubChains` below evaluates the rest,
// which the caller asks for only where these passed. **The
// caller has run `CheckConjuncts` on `step` against this frame**,
// once, at its first row (BT-R5, `workorder-bt-accept-tuple-row.md`): this
// compares and checks nothing.
//
// For statements that walk a relation themselves rather than through
// `Execute`: UPDATE and DELETE. They need the two so their
// WHERE means exactly what a SELECT's does, down to `NOT IN`'s tri-state
// collapse. A second evaluator would be a second answer to "does this row
// qualify", and the two would drift on the first NULL.
// `first` is `EvaluateBoolConjuncts`' (chain_frame.hpp): the leaf a write's
// key set descended for, asked before the rest of its conjunct (CU-Q9).
StatusOr<bool> EvaluateConjuncts(const std::vector<const catalog::Schema*>& schemas,
                                 const Step& step, const ChainFrame& frame,
                                 const BoolLeafFirst* first = nullptr);

// **The sub-chains of a write's WHERE, over every row of one statement**:
// one budget, `budget`'s limits at zero spent, that the rows they read and
// the rows `ChargeRow` is told of are both charged to, and one answer for an
// uncorrelated `EXISTS`, as `Execute` gives a SELECT. They read pages, so the
// caller holds none. `snapshot` is the write's: a subquery reads relations
// through the view the write does. Everything handed in must outlive it, and
// the statement may not suspend meanwhile.
class StepSubChains {
public:
    StepSubChains(catalog::Catalog& catalog, storage::PageStore& store,
                  const std::vector<const catalog::Schema*>& schemas, const Step& step,
                  const Budget& budget, const txn::Snapshot* snapshot);
    ~StepSubChains();
    StepSubChains(const StepSubChains&) = delete;
    StepSubChains& operator=(const StepSubChains&) = delete;

    // One row of the written relation judged.
    Status ChargeRow();
    StatusOr<bool> Match(const ChainFrame& frame);

private:
    struct State;
    std::unique_ptr<State> state_;
};

// Whether a debug-build page-span guard has fired during this process.
// Exposed for the test that deliberately violates R1; production code has
// no reason to read it.
bool PageSpanGuardTripped() noexcept;
void ResetPageSpanGuard() noexcept;

// Page spans live right now. Zero everywhere outside a step's decode
// window, which is what makes it a usable suspension-safety predicate.
int LivePageSpans() noexcept;

// Installs the executor's suspension audit into `sched` (coro.hpp's
// SuspendAuditFn), so a coroutine that suspends while holding a page span,
// a page pin (workplan-crosscore.md P4d-3) or a no-refuse window is
// detected rather than merely forbidden in prose. The pin half is
// `storage::PinsHeldOnThisThread() != 0` at the suspension point - this
// thread's pins, on any store, so every core installs the whole audit,
// whether it owns its pool or borrows core 0's.
//
// Call once per core, on the core's own thread, before running
// statements. It is idempotent and core-local, like the guard counters
// it reads.
void InstallSuspendAudit() noexcept;

// Withdraws the audit from this thread.
void UninstallSuspendAudit() noexcept;

}  // namespace kds::exec
