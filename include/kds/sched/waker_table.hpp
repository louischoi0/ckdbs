#pragma once

#include <atomic>
#include <cstdint>
#include <vector>

#include "kds/sched/waker.hpp"

// AU-S1: the instance's map from core id to "how to wake that reactor".
//
// **This is AR0-6's one cross-core primitive.** The amendment retires the
// ring transport and keeps the interrupt underneath it: a cross-core wake is
// *write the shared state under its own latch, then kick the destination*.
// The kick carries no meaning; a woken reactor learns why from the structure
// it parks on, never from a payload (AR0-6-R1).
//
// It holds the pair a kick needs - the destination's idle word and its
// `Waker`. Both halves belong to the destination's reactor.
//
// **This is the instance's only wake registry** (AU-S1b), and every
// cross-core wake kicks through it - a stop, a lock release, a ceiling
// lift, a WAL sync for a parked commit, a connection handoff.
//
// ---- The seam, and why it is the table rather than the waker ------------
//
// `WakeRegistry` is what `Scheduler::AttachWakerTable` takes, and
// `WakerTable` is its one production implementation. The interface exists for exactly one other
// implementation, `SimWakerTable` (`sim_waker_table.hpp`), which *wraps* a
// real table for the two-core rig: it logs `(tick, dst)` per kick and
// forwards at a seeded tick. The seam is the table, not `Waker` (AV-R1,
// 2026-09-07): `Waker::Wake()` stays non-virtual, and the cost is one
// indirect call per cross-core `Kick`. Because the sim wraps rather than
// reimplements, the flag read and the skip counter live once, below, and a
// rig cannot disagree with the protocol it is testing.
//
// ---- The idle word, and why no kick is lost (EN-S1) ----------------------
//
// A write to an eventfd is a syscall, and a busy reactor is never asleep, so
// kicking one unconditionally buys a syscall for nothing. The kicker writes
// only when the destination says it is blocking - and **one word carries
// both halves of the handshake**, so the decision cannot race:
//
//   - the kicker `fetch_or`s `kIdlePending` and writes the eventfd only if
//     the value it replaced had `kIdleSleeping`;
//   - the reactor, about to block, `fetch_or`s `kIdleSleeping`; if the value
//     it replaced had `kIdlePending` it does not block, clears the word and
//     re-polls its parked tasks; after a block it clears the word.
//
// Read-modify-writes of one atomic are totally ordered, so of a kick and a
// block one comes first: a kick first leaves `kIdlePending` for the block to
// find, a block first leaves `kIdleSleeping` for the kick to find. Before
// EN-S1 the flag was read relaxed and a kick landing between the reactor's
// last poll and its raising the flag was skipped, the destination sleeping
// out a whole idle block (`max_idle_block_ms`: 10 ms in a server, 5 s in the
// two-core rig) with its event already published -
// `instructions/v3.5.0/workorder-en-two-core-cells.md` §1.1.
//
// A kick to a busy reactor still writes nothing; it leaves `kIdlePending`,
// which costs that reactor's next block at most two non-blocking turns: the
// one it finds the bit in, and the next, which a turn that found it counts
// as advanced.

namespace kds::sched {

// The idle word's bits (`WakerTable` above).
inline constexpr std::uint8_t kIdleSleeping = 1;  // the reactor is blocking, or about to
inline constexpr std::uint8_t kIdlePending = 2;   // a kick landed since the reactor last cleared

class WakeRegistry {
public:
    virtual ~WakeRegistry() = default;

    // Called by each reactor for itself, before any peer can kick it, and
    // never again (`WakerTable::Register` says why that needs no latch).
    virtual void Register(std::uint32_t core, std::atomic<std::uint8_t>* idle_word,
                          const Waker* waker) = 0;

    // **The entry back out, as the reactor goes**: after it a kick to
    // `core` does nothing. Called by the scheduler that registered, from its
    // destructor, because a destructor that runs later - another core's
    // transaction manager releasing an open transaction's locks - kicks the
    // cores its waiters were on (a heap-use-after-free BS-S7's history cells
    // found). **So a registry outlives every scheduler registered in it.**
    // Unsynchronised, like `Register`: sound only while no other thread
    // kicks `core` beside it - so a background kicker is stopped first: the
    // WAL writer's teardown quiesce, `WalManager::StopKicking`, returns once
    // no kick of its is in flight (`sched.md` §5). `waker` is the one it
    // registered: an entry another reactor of the core registered since is
    // not this one's to drop. A registry that keeps no entries has none to
    // drop.
    virtual void Unregister(std::uint32_t /*core*/, const Waker* /*waker*/) noexcept {}

    // **Callable from any thread.** The caller has already published what
    // it wants seen; this ends the destination's idle block if it is in one.
    virtual void Kick(std::uint32_t core) const noexcept = 0;

    // **A wake written whatever the destination's word says** (DE-Q14).
    // Built while `Kick` could be skipped for one idle block, for the page
    // reader (`storage/thread_disk_queue.hpp`), whose waiter's whole wait is a
    // fraction of a block; since EN-S1 `Kick` loses nothing and this costs
    // that path one eventfd write a call where `Kick` would have written
    // none to a busy core. A registry with no stronger wake than `Kick`
    // answers with `Kick`.
    virtual void Wake(std::uint32_t core) const noexcept { Kick(core); }
    // Kicks actually written - what `Scheduler::wakes_sent()` reports.
    virtual std::uint64_t kicks() const noexcept = 0;
};

class WakerTable final : public WakeRegistry {
public:
    explicit WakerTable(std::uint32_t core_count) : entries_(core_count) {}

    // Called by each reactor for itself, before any peer can kick it, and
    // never again - so this is not synchronised and does not need to be.
    // A core that never registers is simply never kicked and falls back to
    // its idle block, which is what every build did before this existed.
    void Register(std::uint32_t core, std::atomic<std::uint8_t>* idle_word,
                  const Waker* waker) override {
        if (core >= entries_.size()) return;
        entries_[core] = Entry{idle_word, waker};
    }

    void Unregister(std::uint32_t core, const Waker* waker) noexcept override {
        if (core < entries_.size() && entries_[core].waker == waker) entries_[core] = Entry{};
    }

    // **Callable from any thread**, which is the whole point: the caller is
    // another core. The caller has already published whatever it wants seen;
    // this marks the destination's word pending and writes the eventfd only
    // when the destination was blocking.
    //
    // **No kick is lost** (EN-S1, EN-R1; the header's handshake). The
    // `acq_rel` RMW orders the caller's publication before the pending bit
    // the reactor's own RMW reads, so a reactor that finds the bit and
    // re-polls sees what the caller published.
    void Kick(std::uint32_t core) const noexcept override {
        if (core >= entries_.size()) return;
        const Entry& entry = entries_[core];
        if (entry.idle_word == nullptr || entry.waker == nullptr) return;
        const std::uint8_t was = entry.idle_word->fetch_or(kIdlePending, std::memory_order_acq_rel);
        if ((was & kIdleSleeping) == 0) {
            skipped_.fetch_add(1, std::memory_order_relaxed);
            return;
        }
        entry.waker->Wake();
        kicks_.fetch_add(1, std::memory_order_relaxed);
    }

    // The idle word is not read (`WakeRegistry::Wake`): a write, always. Counted
    // with the kicks, so `sched_wakes_sent` still equals what was written.
    void Wake(std::uint32_t core) const noexcept override {
        if (core >= entries_.size()) return;
        const Entry& entry = entries_[core];
        if (entry.waker == nullptr) return;
        entry.waker->Wake();
        kicks_.fetch_add(1, std::memory_order_relaxed);
    }

    // Kicks written, and kicks a busy destination made unnecessary - left
    // pending for its next block to find rather than written. The second is
    // the counter that shows the word is doing its job: on a loaded instance
    // it should dwarf the first.
    //
    // `kicks()` is what `SHOW META`'s `sched_wakes_sent` reports, and
    // `sched.md` §4's check - that it equals the sum of the cores'
    // `sched_wakes_received` - **holds by construction now and did not
    // before**. Every counted kick is one `Waker::Wake()`, and `Wake()`
    // increments the destination's own received counter on the sender's
    // thread. While the transport kept its own counter, AU-S3's stop-kicks
    // moved a destination's received count and left the sent count alone,
    // so the identity was already false on any instance that stopped a
    // peer. The one residual gap is a *failed* eventfd write, which is
    // `EAGAIN` at 2^64 pending wakes and lands in `wake_failures_`.
    std::uint64_t kicks() const noexcept override {
        return kicks_.load(std::memory_order_relaxed);
    }
    std::uint64_t kicks_skipped() const noexcept {
        return skipped_.load(std::memory_order_relaxed);
    }

    // **The size.** `Kick` returns silently for a core outside the table,
    // so a table built smaller than the instance disables every wake to the
    // high cores with no failure, no counter and no wrong answer. The
    // two-core assembly cell compares this against the instance's core
    // count, which is the only thing in the tree that would notice.
    std::uint32_t core_count() const noexcept {
        return static_cast<std::uint32_t>(entries_.size());
    }

private:
    struct Entry {
        std::atomic<std::uint8_t>* idle_word = nullptr;
        const Waker* waker = nullptr;
    };

    std::vector<Entry> entries_;
    mutable std::atomic<std::uint64_t> kicks_{0};
    mutable std::atomic<std::uint64_t> skipped_{0};
};

}  // namespace kds::sched
