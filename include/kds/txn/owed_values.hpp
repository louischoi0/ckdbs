#pragma once

#include <cstddef>
#include <cstdint>
#include <deque>
#include <map>
#include <optional>
#include <vector>

#include "kds/base/latch.hpp"
#include "kds/storage/varheap.hpp"

namespace kds::sched {
class UnitStamps;
}

// **The spilled values a committed write left with no live version** (VHEAP-AA-001;
// `docs/spec/heap-and-tuple.md` §3.4a; the proof's OW1 to OW5 and RL1 to RL4,
// `instructions/v3.7.0/vheap-aa-001-s1-proof.md` §2).
//
// An `UPDATE` that assigns a spilled column, and an `INSERT` placed over a
// tombstone, leave the old value named by an undo record alone. The write
// notes it on its transaction (`TransactionManager::NoteOwed`), once the write
// can no longer be taken back; the transaction's commit hands its notes here
// with its id, and every other end drops them. Core 0's tick then
// (`CommandDispatcher::StepOwedRelease`) takes a value through two graces and
// releases it:
//
//   owed      its writer is asked `ResolvedForEveryReader`, then whether a DDL
//             is open, then `UnitStamps::Advance` is called: the first stamp.
//   first     once that stamp is past, the same three again: the second.
//   second    once that stamp is past, the value may go.
//             Each of these two is a queue of batches, one entering a step: a
//             backlog waits the graces out once and not once a batch.
//   ready     released under its relation's `IX`, taken out of the queue
//             before its release starts, and never tried twice (RL4); or, a
//             value of one slot whose length appends are asking for, handed to
//             them unreleased (`storage/varheap_reuse.hpp`, `Hand`).
//
// **Two stamps, not one** `[quiet-wrong]` (the proof's G1): a mint under way
// may put the horizon back below a writer already judged resolved, so a walk
// that asks in that instant is told "not resolved" and reads the version. The
// first stamp outlives every such mint, the second every such walk.
//
// Nothing here is persisted. A value lost - a full queue, a restart, a refused
// release - is space until `DROP TABLE`, never an answer.
//
// **Concurrency.** `Add` is any core's, under a leaf latch taken inside no
// other but the committing core's own state and held over no page; `counters`
// is any core's under the same latch. Everything else is core 0's tick alone:
// the stages past the inbox are its own and unlatched. At one core the latch
// is not armed.

namespace kds::txn {

class TransactionManager;

struct OwedValue {
    std::uint32_t rel_oid = 0;
    std::uint32_t len = 0;
    varheap::VarHeapPtr first;  // its one slot, or its first chunk's
};

class OwedValues {
public:
    // The most values held, every stage counted: 2^20, 24 MiB of them, and as
    // much again in each of the two flat queues, which keep the room of their
    // fullest hour. A value past it is dropped and counted.
    static constexpr std::size_t kMaxValues = std::size_t{1} << 20;
    // The most values in a batch, and so the most a step moves from one stage to
    // the next, or judges there: a single commit can owe any number.
    static constexpr std::size_t kBatchValues = 4096;
    // The most `Add` takes in under one hold of the latch.
    static constexpr std::size_t kAddALatch = 4096;

    using Tally = varheap::ValueTally;
    // noted = pending + released + refused + forgotten; `dropped` is beside it.
    struct Counters {
        Tally noted;     // handed over by commits and taken in, cumulative
        Tally dropped;   // refused by a full queue, cumulative
        Tally pending;   // held now
        Tally released;  // cumulative
        Tally refused;   // whose release failed: leaked, cumulative
        Tally forgotten;  // whose relation was dropped: its pages went with it, cumulative
    };

    explicit OwedValues(std::uint32_t cores)
        : armed_(cores > 1 ? &latch_ : nullptr) {}
    OwedValues(const OwedValues&) = delete;
    OwedValues& operator=(const OwedValues&) = delete;

    // Any core, from `writer`'s commit, after its commit is published.
    void Add(std::uint64_t writer, std::vector<OwedValue> values);

    // ---- Core 0's tick ---------------------------------------------------

    // Moves what can move one stage on (RL1). Never waits.
    void Advance(const TransactionManager& txns, sched::UnitStamps& stamps);
    // The relations with a value ready: those after the last one served
    // first, so one that always has more than a step releases holds back none.
    std::vector<std::uint32_t> ReadyRelations() const;
    // One ready value of `rel_oid`, which leaves the queue here (RL4).
    std::optional<OwedValue> TakeReady(std::uint32_t rel_oid);
    // What became of values `TakeReady` gave: released, or their slots taken by
    // appends (`storage/varheap_reuse.hpp`), which is a release too.
    void Settle(const Tally& released, const Tally& refused, const Tally& forgotten);
    // A dropped relation: its ready values name pages that are another's by
    // now, and go unreleased. One still in an earlier stage meets the same
    // answer when it is ready, an oid being issued once.
    void Forget(std::uint32_t rel_oid);

    Counters counters() const;

private:
    // Flat, a commit's side by side: most commits owe one, and a vector for
    // each was half of the step's time, every session of core 0 waiting it out.
    struct Entry {
        std::uint64_t writer = 0;
        OwedValue value;
    };
    struct Batch {
        std::uint64_t stamp = 0;
        std::vector<Entry> entries;
    };

    mutable Latch latch_{LatchKind::kOther};
    Latch* const armed_;
    // Under the latch.
    std::vector<Entry> inbox_;
    Counters counters_;

    // Core 0's.
    // Takes a stamp for `entries`, whose verdict the caller has just had.
    static void Enter(std::deque<Batch>& stage, std::vector<Entry> entries, sched::UnitStamps& stamps);

    std::vector<Entry> owed_;  // the inbox as last swapped out, in commit order, about
    std::size_t owed_at_ = 0;  // its first entry not yet in `first_`
    std::deque<Batch> first_;
    std::deque<Batch> second_;
    std::map<std::uint32_t, std::deque<OwedValue>> ready_;
    std::uint32_t last_served_ = 0;
};

// When the tick over them comes next. **Short and often while many move, seldom
// otherwise**: every session of core 0 waits a step out, so a step of each 10 ms'
// values held one operation in a hundred up for its whole length, which is their
// p99; a tenth of it ten times as often is lost in each. A few values are a short
// step at any cadence, and ticks for them would cost the core more than they do.
class ReleaseCadence {
public:
    static constexpr std::uint64_t kIdleNs = 10'000'000;  // 10 ms
    static constexpr std::uint64_t kBusyNs = 1'000'000;   // 1 ms
    // Moves of the counters between two steps, not values: one value is counted
    // where it is noted, where it is released, and where its slot is.
    static constexpr std::uint64_t kQuickMoves = 32;
    // Busy steps after the last that found so many: a batch waits out three
    // graces, each as long as the units then running.
    static constexpr std::uint32_t kQuickSteps = 20;

    // After a step: `moved` is the counters' sum now, `more` whether anything is
    // still held and the step did not fail.
    std::uint64_t After(std::uint64_t moved, bool more) noexcept {
        if (moved - moved_ >= kQuickMoves) quick_ = kQuickSteps;
        moved_ = moved;
        const bool quick = quick_ != 0 && more;
        if (quick_ != 0) --quick_;
        return quick ? kBusyNs : kIdleNs;
    }

private:
    std::uint64_t moved_ = 0;
    std::uint32_t quick_ = 0;
};

}  // namespace kds::txn
