#pragma once

// **Start stamps: whether every task and transaction that could hold an id
// read before an instant has ended** (BTREE-AB-001 Q5 (a'),
// `instructions/v3.6.0/btree-ab-001-s2-proof.md` §5, gates 1 and 2).
//
// One instance-wide counter. It moves only at `Advance`, which an unlink
// calls under its three page holds to read its stamp `s_L`, the release of
// superseded values calls twice a batch (`txn/owed_values.hpp`), and the
// var-heap's reuse calls once a batch of freed slots and once a relation whose
// emptied pages it looked at (`storage/varheap_reuse.hpp`): a few times a tick
// of core 0. Everything else only loads it:
//
// - **Gate 1, the reactor's units.** A task is stamped with the counter at
//   `Scheduler::Submit`, and its stamp is held until the task is destroyed.
//   A task that hosts other work in a loop and holds no page id between
//   iterations (the connection host) is submitted unstamped
//   (`Task::set_unit(false)`). So is **a checkpoint's run**
//   (`wal::Checkpointer`): parked through most of its spread, it holds page
//   ids, but as names of frames to write back, never to read what the page
//   held when the id was collected. `FreePage` defers on a frame it has
//   claimed, and a page freed or reused meanwhile is written as what it now
//   is. Code that runs on the reactor outside a task,
//   such as a timer callback or an io handler, is covered by the iteration:
//   at the top of every `RunOnce` the core publishes the minimum of the
//   counter, read there, and every live task's stamp. Whatever runs in that
//   iteration started after that read, and the next publish follows it.
// - **Gate 2, transactions.** A transaction is stamped at `Begin`, and its
//   stamp is held until it ends (commit, abort). Its trail can name a leaf
//   it wrote, and a rollback fetches that leaf by id
//   (`src/txn/manager.cpp`), so a transaction is a holder for its life,
//   across statements. The core's transaction manager publishes the minimum
//   at each begin and end.
//
// `AllPast(s)` answers whether every core's two words are at or above `s`:
// then no task and no transaction begun before the `Advance` that returned
// `s` is still live. A task or transaction began before it exactly when its
// stamp is below `s`, since `s` is the counter's value after that
// `Advance`.
//
// **Ordering.** The counter and the words are `seq_cst`. A task's stamp is
// loaded before it reads anything, and an unlink's `Advance` is made under
// the holds a reader of the unlinked leaf's id must have taken first; so a
// task that read the id loaded a stamp below `s` (G1).
//
// **Threading.** `LiveStamps` is one core's, its thread alone. A word's one
// writer is its core; any thread reads it. An unpublished unit word is 0,
// which holds every gate but a stamp of 0's: a core that has not iterated
// has not shown that it holds nothing. An unpublished transaction word is
// `kNone`: a core with no transaction manager holds no trail.
//
// **Cost.** One load at a submit and a begin, and a load and a store per
// reactor iteration. Nothing waits (`rules.md` §3a).

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <deque>
#include <limits>
#include <memory>

namespace kds::sched {

// One core's live stamps, as a count per distinct stamp, ascending. Stamps
// are loaded from a counter that only rises and are entered by one thread,
// so an entry almost always counts into the last one; the counter moves a few
// times a tick, so the table holds one entry for each distinct stamp a live
// unit still has.
class LiveStamps {
public:
    static constexpr std::uint64_t kNone = std::numeric_limits<std::uint64_t>::max();

    void Enter(std::uint64_t stamp) {
        if (!entries_.empty() && entries_.back().stamp == stamp) {
            ++entries_.back().count;
            return;
        }
        // Sorted anyway: the minimum is a safety bound, and it must not rest
        // on the order the entries arrived in.
        const auto it = std::lower_bound(
            entries_.begin(), entries_.end(), stamp,
            [](const Entry& e, std::uint64_t s) { return e.stamp < s; });
        if (it != entries_.end() && it->stamp == stamp) {
            ++it->count;
        } else {
            entries_.insert(it, Entry{stamp, 1});
        }
    }
    void Leave(std::uint64_t stamp) noexcept {
        const auto it = std::lower_bound(
            entries_.begin(), entries_.end(), stamp,
            [](const Entry& e, std::uint64_t s) { return e.stamp < s; });
        if (it == entries_.end() || it->stamp != stamp || it->count == 0) return;
        if (--it->count == 0) entries_.erase(it);
    }
    std::uint64_t Min() const noexcept {
        return entries_.empty() ? kNone : entries_.front().stamp;
    }
    bool empty() const noexcept { return entries_.empty(); }

private:
    struct Entry {
        std::uint64_t stamp;
        std::uint64_t count;
    };
    std::deque<Entry> entries_;
};

class UnitStamps {
public:
    static constexpr std::uint64_t kNone = LiveStamps::kNone;

    explicit UnitStamps(std::uint32_t cores)
        : cores_(cores), slots_(std::make_unique<Slot[]>(cores)) {}

    std::uint32_t cores() const noexcept { return cores_; }

    // The counter, for a stamp. Starts at 1, so an `Advance` answers 2 or
    // more and a stamp of 0 is passed by every published word.
    std::uint64_t Now() const noexcept { return counter_.load(std::memory_order_seq_cst); }
    // An unlink's `s_L`, a release batch's stamp or a look's: the counter after this
    // call's move.
    std::uint64_t Advance() noexcept {
        return counter_.fetch_add(1, std::memory_order_seq_cst) + 1;
    }

    void PublishUnits(std::uint32_t core, std::uint64_t word) noexcept {
        if (core < cores_) slots_[core].units.store(word, std::memory_order_seq_cst);
    }
    void PublishTxns(std::uint32_t core, std::uint64_t word) noexcept {
        if (core < cores_) slots_[core].txns.store(word, std::memory_order_seq_cst);
    }

    // Gates 1 and 2 together: no unit and no transaction begun before the
    // `Advance` that answered `stamp` is live on any core.
    bool AllPast(std::uint64_t stamp) const noexcept {
        for (std::uint32_t core = 0; core < cores_; ++core) {
            if (slots_[core].units.load(std::memory_order_seq_cst) < stamp) return false;
            if (slots_[core].txns.load(std::memory_order_seq_cst) < stamp) return false;
        }
        return true;
    }

private:
    // A cache line each: one core's publish does not bounce another's.
    struct alignas(64) Slot {
        std::atomic<std::uint64_t> units{0};
        std::atomic<std::uint64_t> txns{kNone};
    };
    std::atomic<std::uint64_t> counter_{1};
    std::uint32_t cores_;
    std::unique_ptr<Slot[]> slots_;
};

}  // namespace kds::sched
