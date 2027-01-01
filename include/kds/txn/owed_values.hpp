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
//   ready     released under its relation's `IX`, taken out of the queue
//             before its release starts, and never tried twice (RL4).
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
    // The most values held, every stage counted: 2^20, 16 MiB of them. A value
    // past it is dropped and counted.
    static constexpr std::size_t kMaxValues = std::size_t{1} << 20;
    // How many writers one step judges, and how many values one step moves to
    // ready: a single commit can owe any number.
    static constexpr std::size_t kWritersAStep = 4096;
    static constexpr std::size_t kReadyAStep = 16384;

    struct Tally {
        std::uint64_t values = 0;
        std::uint64_t bytes = 0;
        void Add(const OwedValue& v) noexcept {
            ++values;
            bytes += v.len;
        }
        void Take(const OwedValue& v) noexcept {
            --values;
            bytes -= v.len;
        }
        void Add(const Tally& t) noexcept {
            values += t.values;
            bytes += t.bytes;
        }
        void Take(const Tally& t) noexcept {
            values -= t.values;
            bytes -= t.bytes;
        }
    };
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
    // What became of values `TakeReady` gave.
    void Settle(const Tally& released, const Tally& refused);
    // A dropped relation: its ready values name pages that are another's by
    // now, and go unreleased. One still in an earlier stage meets the same
    // answer when it is ready, an oid being issued once.
    void Forget(std::uint32_t rel_oid);

    Counters counters() const;

private:
    struct Group {
        std::uint64_t writer = 0;
        std::vector<OwedValue> values;
    };
    struct Batch {
        std::uint64_t stamp = 0;
        std::vector<Group> groups;
    };

    mutable Latch latch_{LatchKind::kOther};
    Latch* const armed_;
    // Under the latch.
    std::vector<Group> inbox_;
    Counters counters_;

    // Core 0's.
    std::deque<Group> owed_;  // in commit order, about
    std::optional<Batch> first_;
    std::optional<Batch> second_;
    std::map<std::uint32_t, std::deque<OwedValue>> ready_;
    std::uint32_t last_served_ = 0;
};

}  // namespace kds::txn
