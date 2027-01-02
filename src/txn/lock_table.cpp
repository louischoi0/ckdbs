#include "kds/txn/lock_table.hpp"

#include "kds/base/contention.hpp"
#include "kds/base/current_core.hpp"
#include "kds/sched/wait_state.hpp"
#include "kds/sched/waker_table.hpp"

#include <algorithm>
#include <string>

namespace kds::txn {
namespace {

// Splitmix64's finalizer: cheap, and it moves the low bits, which a
// modulo by the partition count reads.
constexpr std::uint64_t Mix(std::uint64_t x) noexcept {
    x += 0x9E3779B97F4A7C15ULL;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ULL;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBULL;
    return x ^ (x >> 31);
}

// A fence is a range-unit borrow in any non-intention mode - `S`, `U` or
// `X` (AR2 §2 as amended at CP-S2b). The counter gates the probe, so it
// must count exactly what the probe matches: this predicate, read at the
// raise, the give-backs and the lower, and `IsIntention` at both scans'
// skips, are one rule.
constexpr bool IsFence(const LockKey& key, LockMode mode) noexcept {
    return key.IsFenceUnit() && !IsIntention(mode);
}

}  // namespace

const char* LockUnitName(LockUnit unit) noexcept {
    switch (unit) {
        case LockUnit::kRelation:
            return "relation";
        case LockUnit::kRange:
            return "range";
        case LockUnit::kTuple:
            return "tuple";
        case LockUnit::kIndexKey:
            return "index key";
        case LockUnit::kAdvisory:
            return "advisory";
    }
    return "?";
}

const char* LockModeName(LockMode mode) noexcept {
    switch (mode) {
        case LockMode::kIntentionShared:
            return "IS";
        case LockMode::kIntentionExclusive:
            return "IX";
        case LockMode::kShared:
            return "S";
        case LockMode::kUpdate:
            return "U";
        case LockMode::kExclusive:
            return "X";
    }
    return "?";
}

LockTable::LockTable(std::uint32_t core_count, std::size_t max_locks_per_txn)
    : partitions_(kLockPartitions),
      max_locks_per_txn_(max_locks_per_txn),
      // Sized in the member-init list: a `vector<atomic<T>>` cannot be
      // assigned into place, and its elements value-initialize to zero.
      fence_counters_(kLockPartitions) {
    // **At one core no latch is constructed at all** (AO-R9): the table
    // exists, the conflicts are still answered, and the synchronization is
    // what compiles out. `LatchGuard(nullptr)` is then two predictable
    // branches, `base/latch.hpp`'s stated shape for exactly this.
    if (core_count > 1) {
        wait_latch_ = std::make_unique<Latch>(LatchKind::kLockWaitFor);
        latches_.reserve(partitions_.size());
        for (std::size_t i = 0; i < partitions_.size(); ++i) {
            latches_.push_back(std::make_unique<PartitionLatch>(LatchKind::kLockPartition));
            partitions_[i].latch = latches_.back().get();
        }
    }
}

StatusOr<std::unique_ptr<LockTable>> LockTable::Create(std::uint32_t core_count,
                                                       std::size_t max_locks_per_txn) {
    if (core_count == 0) {
        return Status::InvalidArgument(
            "a lock table needs at least one core: it serves the instance's cores and arms its "
            "latches by their count");
    }
    if (max_locks_per_txn == 0) {
        return Status::InvalidArgument(
            "max_locks_per_txn must be at least 1: a cap of zero refuses every borrow, which is "
            "not a cap but a disabled lock family");
    }
    return std::unique_ptr<LockTable>(new LockTable(core_count, max_locks_per_txn));
}

std::uint64_t LockTable::HashOf(const LockKey& key) noexcept {
    return Mix(key.rel_oid * 0x100000001B3ULL) ^
           Mix(static_cast<std::uint64_t>(key.unit) * 0xD6E8FEB86659FD93ULL) ^ Mix(key.lo);
}

std::size_t LockTable::PartitionOf(const LockKey& key) const noexcept {
    return static_cast<std::size_t>(HashOf(key) % partitions_.size());
}

LockTable::Partition& LockTable::PartitionFor(const LockKey& key) noexcept {
    return partitions_[PartitionOf(key)];
}

const LockTable::Partition& LockTable::PartitionFor(const LockKey& key) const noexcept {
    return partitions_[PartitionOf(key)];
}

const Latch* LockTable::LatchOf(const LockKey& key) const noexcept {
    return PartitionFor(key).latch;
}

std::atomic<std::uint64_t>& LockTable::FenceCounterFor(catalog::Oid rel) noexcept {
    return fence_counters_[static_cast<std::size_t>(Mix(rel) % fence_counters_.size())];
}

const std::atomic<std::uint64_t>& LockTable::FenceCounterFor(catalog::Oid rel) const noexcept {
    return fence_counters_[static_cast<std::size_t>(Mix(rel) % fence_counters_.size())];
}

const LockTable::Entry* LockTable::FindEntry(const Partition& part, const LockKey& key) noexcept {
    for (std::uint32_t i = part.BucketOf(HashOf(key)); i != kNoEntry; i = part.entries[i].next) {
        if (part.entries[i].key == key) return &part.entries[i];
    }
    return nullptr;
}

LockTable::Entry* LockTable::AddEntry(Partition& part, const LockKey& key) {
    if (part.entries.size() == part.buckets.size()) {
        part.buckets.assign(part.buckets.size() * 2, kNoEntry);
        for (std::uint32_t i = 0; i < part.entries.size(); ++i) {
            part.entries[i].next = std::exchange(part.BucketOf(part.entries[i].hash), i);
        }
    }
    const std::uint64_t hash = HashOf(key);
    const auto at = static_cast<std::uint32_t>(part.entries.size());
    part.entries.push_back(Entry{key, {}, {}, hash, part.BucketOf(hash)});
    part.BucketOf(hash) = at;
    return &part.entries.back();
}

void LockTable::EraseIfIdle(Partition& part, Entry* e) {
    // An entry nobody holds and nobody waits on is erased, so the table
    // measures live borrows rather than every key ever touched - and
    // `EntryCount`/`WaiterCount`, AO-R3's probe gate, return to zero.
    if (!e->holders.empty() || !e->waiters.empty()) return;
    // The link that names entry `i`: its bucket's, or the entry's before it.
    const auto link_to = [&part](std::uint32_t i) {
        std::uint32_t* link = &part.BucketOf(part.entries[i].hash);
        while (*link != i) link = &part.entries[*link].next;
        return link;
    };
    const auto hole = static_cast<std::uint32_t>(e - part.entries.data());
    const auto last = static_cast<std::uint32_t>(part.entries.size() - 1);
    *link_to(hole) = e->next;
    if (hole != last) {
        *link_to(last) = hole;
        *e = std::move(part.entries[last]);
    }
    part.entries.pop_back();
}

StatusOr<bool> LockTable::TryAcquire(std::uint64_t txn, const LockKey& key, LockMode mode,
                                     LockHoldings& holdings, std::uint64_t* blocker,
                                     LockWake* wake) {
    // A handed-in registration is the woken waiter's own under `kFirst`
    // only (the declaration). Passed as is: `*wake` is written only after
    // `AcquireInner` returns.
    const bool carrying = first_wake() && wake != nullptr && wake->slot != nullptr;
    auto r = AcquireInner(txn, key, mode, holdings, /*register_wake=*/wake != nullptr,
                          carrying ? wake : nullptr);
    if (!r.ok()) return r.status();
    if (wake != nullptr && !r.value().granted) *wake = r.value().wake;
    // `AcquireInner` has always computed this and this wrapper has always
    // dropped it. Reported only on a refusal: `blocking_txn` is zero on a
    // grant, and writing that out would let a caller read "granted by
    // nobody" as "refused by transaction 0".
    if (blocker != nullptr && !r.value().granted) *blocker = r.value().blocking_txn;
    return r.value().granted;
}

StatusOr<AcquireResult> LockTable::AcquireInner(std::uint64_t txn, const LockKey& key,
                                                LockMode mode, LockHoldings& holdings,
                                                bool register_wake, const LockWake* carried) {
    AcquireResult result;
    // `kFirst`'s re-selections, kicked once the partition latch is released.
    DeferredKicks kicks{*this, {}};

    const bool fence = IsFence(key, mode);

    // A fence's counter rises **before** its entry is published, so that a
    // thread which observes the entry observes the counter with it - both
    // are published under the partition mutex below. It does not order a
    // writer that read zero against a taker that has not incremented yet;
    // the publish-then-verify below closes that (the header's fence note).
    if (fence) FenceCounterFor(key.rel_oid).fetch_add(1, std::memory_order_release);

    {
        Partition& part = PartitionFor(key);
        LatchGuard guard(part.latch);

        Entry* entry = FindEntry(part, key);

        if (entry != nullptr) {
            // Already covered by this transaction's own hold: no entry, no
            // cap spent. A walk that re-enters a unit it borrowed must not
            // pay the cap per visit.
            for (const Tenant& h : entry->holders) {
                if (h.txn == txn && Covers(h.mode, mode)) {
                    if (fence) FenceCounterFor(key.rel_oid).fetch_sub(1, std::memory_order_release);
                    result.granted = true;
                    return result;
                }
            }
        }

        // **The cap, before the conflict test.** A capped transaction must
        // be refused outright rather than queued: the grant it would wait
        // for is one this same check would refuse on arrival, so queuing it
        // would turn a refusal into a wait that ends in the same refusal -
        // which is the shape AR2-R10 forbids for a different reason and
        // AO-R10's "a cap refuses" forbids for this one.
        if (holdings.held_.size() >= max_locks_per_txn_) {
            if (fence) FenceCounterFor(key.rel_oid).fetch_sub(1, std::memory_order_release);
            return Status::ResourceExhausted(
                "transaction reached max_locks_per_txn (" + std::to_string(max_locks_per_txn_) +
                " borrows); the borrow model never escalates a transaction's fine borrows into a "
                "coarse one, so a cap refuses rather than truncating (AR2-R4)");
        }

        if (entry != nullptr) {
            // A conflicting holder that is not us. Two holds by one
            // transaction never conflict: a transaction cannot deadlock
            // against itself, and refusing here would make a statement that
            // takes `IX` then `X` on one unit fail rather than proceed.
            for (const Tenant& h : entry->holders) {
                if (h.txn == txn) continue;
                if (!Compatible(h.mode, mode)) {
                    if (fence)
                        FenceCounterFor(key.rel_oid).fetch_sub(1, std::memory_order_release);
                    result.granted = false;
                    result.blocking_txn = h.txn;
                    sched::RecordCounterEvent(stats::WaitEvent::kAppLockConflict);
                    // **The plain exit** (AO-S6a): the caller asked for
                    // the unit only if it was free, so a conflict leaves the
                    // table exactly as it was found - no waiter record and
                    // no slot. `blocking_txn` is still reported, because a
                    // caller that declines to wait may still want to say
                    // who it declined to wait for.
                    //
                    // **Unless it asked for a wake** (AO-S6e-b), which is
                    // the same record without the queue position: written
                    // here, under the latch that just observed the
                    // conflict, because a registration made after the
                    // refusal returned would race the holder's release and
                    // park on a slot nobody will flip again.
                    if (!register_wake) return result;
                    // A re-ask by an already-registered waiter keeps the slot it
                    // is parked on. Handing it a fresh one would strand the
                    // `WaitUntil` predicate on a slot the next decide no
                    // longer knows about - a lost wakeup whose only exit is
                    // the fault net, which AO-R8 says is never the normal
                    // end of a wait.
                    Tenant* queued = nullptr;
                    for (Tenant& w : entry->waiters) {
                        if (w.txn == txn) {
                            queued = &w;
                            break;
                        }
                    }
                    bool rearmed = false;
                    if (queued == nullptr) {
                        // Queued on the core that asked, which is the core
                        // whose reactor will poll the slot (AU-S2) - or,
                        // under `kFirst`, the woken registration `carried`
                        // names, re-armed in its place (TXN-AA-001-S2).
                        queued = &RegisterWake(*entry, txn, mode, h.txn, carried, &rearmed);
                    } else if (first_wake()) {
                        rearmed = LockWaitReady(queued->slot);
                    }
                    // **The wake is consumed here, under this latch.** A
                    // waiter that was woken, re-asked, and is refused again
                    // must park on a slot that is *not* already flipped, or
                    // its predicate is satisfied on entry, `WaitUntil` never
                    // suspends, and the acquire loop spins the reactor
                    // instead of waiting on it.
                    //
                    // Clearing it here rather than in the caller is what
                    // makes the clear race-free: `WakeWaiters` takes this
                    // same partition latch, so a wake either lands before
                    // this clear - in which case the conflict check above
                    // has just seen the state that wake announced - or
                    // after it, in which case the flip stands and the next
                    // poll picks it up. There is no interleaving that
                    // clears a wake the waiter has not already accounted
                    // for, which is the lost wakeup AO-R8's fault net would
                    // otherwise be the only exit from.
                    queued->slot->ready.store(false, std::memory_order_release);
                    queued->slot->blocker.store(h.txn, std::memory_order_relaxed);
                    queued->mode = mode;
                    // And the core, so a re-ask parks where it will be
                    // polled rather than where it first asked.
                    queued->core = CurrentCore();
                    result.wake = LockWake{key, queued->slot};
                    // **A re-armed waiter's claim ends here** (`kFirst`):
                    // the waiters its woken re-run held off are selected
                    // again, under this latch. After `result.wake` took
                    // its copy, so the selection's erase of abandoned
                    // records cannot take this one; `queued` is not read
                    // again.
                    if (rearmed) WakeAdmissible(*entry, kicks.cores);
                    // **A wake is not a queue position** (AO-S6e-b), and
                    // `Release` does not withdraw it: a registration
                    // outlives the transaction that asked for it, since the
                    // statement is torn down and re-run under a new id
                    // before the grant it is waiting for arrives. The
                    // waiter drops it (`DropWake`).
                    return result;
                }
            }
        }

        if (entry == nullptr) entry = AddEntry(part, key);
        entry->holders.push_back(Tenant{txn, mode, nullptr});
        // Under `kFirst`, a woken waiter of this transaction granted here
        // ends its claim: the others are selected again, against the
        // holder just added.
        const bool granted_woken =
            first_wake() && std::any_of(entry->waiters.begin(), entry->waiters.end(),
                                        [&](const Tenant& w) {
                                            return w.txn == txn && w.slot != nullptr &&
                                                   LockWaitReady(w.slot);
                                        });
        // A granted request leaves no queued request of its own behind. Its
        // slot dies with the record unless the waiter still holds a
        // `shared_ptr` to it, which is exactly the parked-and-since-granted
        // case: that predicate reads a slot nobody will flip again, and it
        // does not matter, because the waiter has already been granted and
        // is not parked on it any more.
        entry->waiters.erase(std::remove_if(entry->waiters.begin(), entry->waiters.end(),
                                            [&](const Tenant& w) { return w.txn == txn; }),
                             entry->waiters.end());
        if (granted_woken) {
            WakeAdmissible(*entry, kicks.cores);
        } else if (first_wake()) {
            NameBlockers(*entry);  // a grant past waiters left unwoken
        }
    }

    holdings.held_.push_back(LockHoldings::Held{key, mode});

    // ---- The verify, outside the grant's latch (AO-S6b) ------------------
    //
    // The grant is published; now look at the side this key's own
    // partition cannot see. The declaration carries the ordering argument
    // for why publishing first is what makes a mutual miss impossible; what
    // matters here is only that this runs **after** the block above and
    // holds no partition latch of its own when it starts, so the scans may
    // take theirs one at a time (AO-R2).
    if (verify_hook_) verify_hook_(txn, VerifyPoint::kPublished);
    std::uint64_t blocker = 0;
    bool conflicted = false;
    // **The containment wake** (AY-S2): a refusal found here is registered
    // on the entry that refused it, by the scan, under the latch that saw
    // its holder - `AcquireResult::wake` states the argument.
    // Seeded with the carried registration, so a scan that refuses on its
    // unit re-arms it in place (`RegisterWake`).
    LockWake cross = carried != nullptr ? *carried : LockWake{};
    LockWake* const registering = register_wake ? &cross : nullptr;
    if (fence) {
        // A fence-taker looks down: any tuple inside the interval, held in
        // a mode this fence conflicts with.
        conflicted = ConflictingOverlap(key, mode, txn, &blocker, registering);
    } else if (key.unit == LockUnit::kTuple) {
        // A tuple-taker looks up, and reads the counter first: AO-R3's
        // whole point is that the common case pays one acquire load and
        // no scan at all. The counter is raised before its
        // fence is published, so a nonzero reading may name a fence that
        // is not there yet - a false positive that costs one scan, never
        // an answer.
        if (RelationFenceCount(key.rel_oid) != 0) {
            conflicted = FenceCoversKey(key.rel_oid, key.lo, txn, mode, &blocker, registering);
        }
    }
    if (verify_hook_) verify_hook_(txn, VerifyPoint::kScanned);
    if (conflicted) {
        // Unwound to exactly the state the in-latch conflict path leaves:
        // no holder record, no ledger entry, no counter movement. The
        // caller is told the same thing it would have been told had the
        // conflict been visible one line earlier.
        ReleaseOne(txn, key, mode, holdings);
        result.granted = false;
        result.blocking_txn = blocker;
        sched::RecordCounterEvent(stats::WaitEvent::kAppLockConflict);
        result.wake = std::move(cross);
        return result;
    }

    result.granted = true;
    return result;
}

bool LockTable::NoteWaitFor(std::uint64_t waiter, std::uint64_t holder) {
    LatchGuard guard(wait_latch_.get());
    // Walk from the holder along the edges already recorded. If the walk
    // reaches the waiter, the edge about to be added closes a cycle and the
    // waiter is the victim (AO-R7). The walk is bounded by the edge count,
    // which is bounded by the instance's live transactions (the wait-for
    // graph is the instance's), and it cannot
    // loop forever: an existing cycle would have been refused at the
    // registration that closed it, so the graph is acyclic on entry.
    std::uint64_t at = holder;
    for (std::size_t steps = 0; steps <= wait_edges_.size(); ++steps) {
        if (at == waiter) return true;
        bool advanced = false;
        for (const auto& [w, h] : wait_edges_) {
            if (w == at) {
                at = h;
                advanced = true;
                break;
            }
        }
        if (!advanced) break;  // the chain ends at a transaction that waits for nothing
    }

    for (auto& [w, h] : wait_edges_) {
        if (w == waiter) {
            h = holder;
            return false;
        }
    }
    wait_edges_.emplace_back(waiter, holder);
    wait_edge_count_.fetch_add(1, std::memory_order_release);
    return false;
}

bool LockTable::FollowBlocker(std::uint64_t waiter, const LockWaitSlot& slot,
                              std::uint64_t* drawn) {
    const std::uint64_t blocker = slot.blocker.load(std::memory_order_relaxed);
    if (blocker == *drawn) return false;
    *drawn = blocker;
    if (waiter == 0) return false;
    // Nobody is named (0), or a read holder, which never waits, so no edge
    // names one (`NoteWaitFor`'s callers): the edge to the blocker that went
    // says nothing now.
    if (blocker == 0 || IsReadHolder(blocker)) {
        ClearWaitFor(waiter);
        return false;
    }
    return NoteWaitFor(waiter, blocker);
}

void LockTable::ClearWaitFor(std::uint64_t waiter) {
    // **Gated on the count before the latch is taken** - AO-R3's shape,
    // the fence counter gating the probe. Every decide on every core calls
    // this (`Release`), and above one core `wait_latch_` is a real mutex,
    // so an ungated clear would put one instance-wide lock on the commit
    // path of every reactor for a graph that is empty whenever nothing
    // waits. Sound without the latch because every edge is its waiter's
    // own: a transaction is one core's, so its registrations and its decide
    // run in order on one reactor, and a zero read here cannot miss an edge
    // its own statements added.
    if (wait_edge_count_.load(std::memory_order_acquire) == 0) return;
    LatchGuard guard(wait_latch_.get());
    auto gone = std::remove_if(wait_edges_.begin(), wait_edges_.end(),
                               [&](const auto& e) { return e.first == waiter; });
    const auto erased = static_cast<std::size_t>(wait_edges_.end() - gone);
    wait_edges_.erase(gone, wait_edges_.end());
    if (erased != 0) wait_edge_count_.fetch_sub(erased, std::memory_order_release);
}

std::size_t LockTable::WaitEdgeCount() const {
    LatchGuard guard(wait_latch_.get());
    return wait_edges_.size();
}

void LockTable::WakeWaiters(const LockKey& key) {
    // Flip every queued slot on the unit. **A wake is not a grant**: each
    // woken waiter re-asks through `TryAcquire`, and those that still
    // conflict register again on the slot they already hold. That costs a
    // poll per waiter per decide and never a wrong answer, which is the trade
    // AO-R4's mandatory re-check makes unavoidable - a grant handed out
    // here would be a grant decided under this latch and consumed after it,
    // with nothing holding the unit in between.
    //
    // **Under `kFirst`, only the waiters the unit could admit**
    // (TXN-AA-001-S2, `WakeAdmissible`): a waiter left unflipped is held
    // off by a holder, whose own release selects again, or by a woken
    // waiter's claim, whose end - a re-arm, a grant, a drop - does.
    std::vector<std::uint32_t> kick;
    {
        Partition& part = PartitionFor(key);
        LatchGuard guard(part.latch);
        if (Entry* e = FindEntry(part, key)) {
            if (first_wake()) {
                WakeAdmissible(*e, kick);
                EraseIfIdle(part, e);
            } else {
                for (Tenant& w : e->waiters) FlipSlot(w, kick);
            }
        }
    }
    // Write, then kick (AR0-6-R1): the flips above are the write, published
    // by the latch's release; the kicks carry nothing and run with no latch
    // held, so a decide never holds a partition across a syscall.
    KickAll(kick);
}

void LockTable::FlipSlot(Tenant& w, std::vector<std::uint32_t>& kick) {
    if (w.slot == nullptr) return;
    w.slot->ready.store(true, std::memory_order_release);
    // A waiter on this core is polled by the reactor running this flip, so
    // it needs no kick; one on another core does, or it learns of the flip
    // at its block's expiry (the header, "cross-core"). One kick per core,
    // not per waiter: eight waiters parked on one core are one sleeping
    // reactor, and the registry's skip does not fire between two writes to
    // a flag that stays raised.
    if (w.core == CurrentCore()) return;
    if (std::find(kick.begin(), kick.end(), w.core) == kick.end()) kick.push_back(w.core);
}

void LockTable::KickAll(const std::vector<std::uint32_t>& cores) const noexcept {
    if (wake_ == nullptr) return;
    for (const std::uint32_t core : cores) wake_->Kick(core);
}

std::vector<std::uint64_t> LockTable::IntentionWriters(const LockKey& relation,
                                                       std::uint64_t self,
                                                       const std::vector<std::uint64_t>* among,
                                                       LockWake* wake) {
    std::vector<std::uint64_t> writers;
    Partition& part = PartitionFor(relation);
    LatchGuard guard(part.latch);
    Entry* entry = FindEntry(part, relation);
    if (entry == nullptr) return writers;
    for (const Tenant& h : entry->holders) {
        if (h.mode != LockMode::kIntentionExclusive || h.txn == self || IsReadHolder(h.txn)) {
            continue;
        }
        if (among != nullptr && std::find(among->begin(), among->end(), h.txn) == among->end()) {
            continue;
        }
        // One holder record per mode a transaction holds, so at most once
        // here; the test keeps the answer a set whatever the table does.
        if (std::find(writers.begin(), writers.end(), h.txn) == writers.end()) {
            writers.push_back(h.txn);
        }
    }
    if (writers.empty() || wake == nullptr) return writers;
    // Armed under the latch that read the holders: a removal after this
    // section flips the slot, and one before it is not in the answer.
    if (wake->slot != nullptr && wake->key == relation) {
        for (const Tenant& w : entry->waiters) {
            if (w.slot == wake->slot) {
                // No re-selection under `kFirst`: the drain's `IS` claim
                // held off only an `X`, which the `IX` holder just counted
                // refuses all the same - and a selection after this clear
                // would admit the drain itself and flip it straight back,
                // a drain spinning until the net.
                wake->slot->ready.store(false, std::memory_order_release);
                return writers;
            }
        }
    }
    // `IS`, not the `S` it never asks: the drain waits for a member's decide,
    // not to be admitted, so under `kFirst` (`WakeAdmissible`) a writer that
    // began after the build - an `IX` holder outside `among` - must not hold
    // its wake off, or the drain waits for the net on a busy relation. `IS`
    // meets only an `X`. Under `kEvery` a waiter's mode is read by nothing.
    Tenant& registered = RegisterWake(*entry, self, LockMode::kIntentionShared, writers.front());
    wake->key = relation;
    wake->slot = registered.slot;
    return writers;
}

void LockTable::DropWake(const LockKey& key, const std::shared_ptr<LockWaitSlot>& slot) {
    if (slot == nullptr) return;
    DeferredKicks kicks{*this, {}};
    Partition& part = PartitionFor(key);
    LatchGuard guard(part.latch);
    Entry* e = FindEntry(part, key);
    if (e == nullptr) return;
    // By the slot and not by the transaction id: the statement that
    // registered this has since been torn down, and the one dropping it is
    // the same statement under a new id. Nothing is flipped on the way out:
    // the caller here has already left the park it registered for.
    e->waiters.erase(std::remove_if(e->waiters.begin(), e->waiters.end(),
                                    [&](const Tenant& w) { return w.slot == slot; }),
                     e->waiters.end());
    // **Under `kFirst` the drop passes the wake** (TXN-AA-001-S2, R7): a
    // woken waiter leaving by any exit but a re-arm ends its claim, so the
    // others are selected again. Unconditional, because a selection only
    // flips what the unit admits: a drop that held no claim changes
    // nothing it would read.
    if (first_wake()) WakeAdmissible(*e, kicks.cores);
    EraseIfIdle(part, e);
}

void LockTable::ReleaseHeld(std::uint64_t txn, const LockHoldings::Held& held, bool decided) {
    bool removed_holder = false;
    bool waited_on = false;
    {
        Partition& part = PartitionFor(held.key);
        LatchGuard guard(part.latch);
        if (Entry* e = FindEntry(part, held.key)) {
            for (std::size_t j = 0; j < e->holders.size(); ++j) {
                if (e->holders[j].txn == txn && e->holders[j].mode == held.mode) {
                    e->holders.erase(e->holders.begin() + static_cast<std::ptrdiff_t>(j));
                    removed_holder = true;
                    break;
                }
            }
            waited_on = !e->waiters.empty();
            // The wake below names the next holder where there is one
            // (`NameBlockers`); under a claim alone nobody is named.
            if (!decided && first_wake()) {
                for (Tenant& w : e->waiters) {
                    if (w.slot != nullptr &&
                        w.slot->blocker.load(std::memory_order_relaxed) == txn) {
                        w.slot->blocker.store(0, std::memory_order_relaxed);
                    }
                }
            }
            EraseIfIdle(part, e);
        }
    }
    // Lowered **only when a holder was actually removed**, and after
    // the entry is gone - the mirror of raising it before publication.
    // Unconditional here would underflow the counter to 2^64-1 on any
    // double release, and a permanently nonzero gate sends every writer
    // on the relation through the all-partition scan for the life of
    // the instance.
    if (removed_holder && IsFence(held.key, held.mode)) {
        FenceCounterFor(held.key.rel_oid).fetch_sub(1, std::memory_order_release);
    }
    // Then wake whoever was queued on it, in a second acquisition of the
    // same partition latch rather than inside the one above: a wake is
    // a store nobody is waiting on synchronously, and keeping it out of
    // the release's own critical section keeps that section the length
    // of a vector erase. **Only where the erase saw a waiter**: one that
    // registers after that hold read the unit without this holder, so it
    // has nothing of this release to hear of - and on a relation every core
    // writes, this is one acquisition of its one partition fewer a release.
    if (removed_holder && waited_on) WakeWaiters(held.key);
}

void LockTable::ReleaseOne(std::uint64_t txn, const LockKey& key, LockMode mode,
                           LockHoldings& holdings) {
    ReleaseHeld(txn, LockHoldings::Held{key, mode});
    // **The ledger entry goes with the table's.** The cap counts
    // `held_`, so a record left behind for a borrow the transaction does
    // not have would spend the cap on nothing and would be released a
    // second time at `Release` - which `ReleaseHeld`'s own comment says
    // underflows the fence counter.
    for (std::size_t i = holdings.held_.size(); i > 0; --i) {
        const LockHoldings::Held& h = holdings.held_[i - 1];
        if (h.key == key && h.mode == mode) {
            holdings.held_.erase(holdings.held_.begin() + static_cast<std::ptrdiff_t>(i - 1));
            break;
        }
    }
}

void LockTable::Release(std::uint64_t txn, LockHoldings& holdings) {
    for (const LockHoldings::Held& held : holdings.held_) ReleaseHeld(txn, held, /*decided=*/true);
    holdings.held_.clear();

    // A decided transaction's wait-for edge goes with it: it waits for
    // nothing, and an edge left behind would be a false cycle for the next
    // waiter to close against.
    ClearWaitFor(txn);
}

std::uint64_t LockTable::RelationFenceCount(catalog::Oid rel) const {
    return FenceCounterFor(rel).load(std::memory_order_acquire);
}

bool LockTable::FenceCoversKey(catalog::Oid rel, std::uint64_t tuple_key, std::uint64_t txn,
                               LockMode want, std::uint64_t* holder, LockWake* wake) {
    // Every partition, because a fence's partition is decided by its own
    // `lo` and the key being probed is not it. Reached only when the
    // relation's fence counter is nonzero (AO-R3), which is why a scan is
    // the right shape and an interval index is not: the common case does
    // not run this at all.
    Contention::Add(Tally::kFenceWalks);
    DeferredKicks kicks{*this, {}};
    for (Partition& part : partitions_) {
        LatchGuard guard(part.latch);
        for (Entry& e : part.entries) {
            if (e.key.rel_oid != rel || !e.key.IsFenceUnit()) continue;
            if (!e.key.ContainsKey(tuple_key)) continue;
            for (const Tenant& h : e.holders) {
                if (h.txn == txn) continue;
                // A fence is held in any non-intention mode; an intention
                // mode on a range key is not one and fences nothing. Given
                // a real fence, the compatibility table is what decides -
                // the same table `ConflictingOverlap` reads from the other
                // side, so the two answers cannot drift apart: a tuple `S`
                // under a range `U` is admitted, a tuple `U` or `X` refused.
                if (IsIntention(h.mode)) continue;
                if (!Compatible(h.mode, want)) {
                    if (holder != nullptr) *holder = h.txn;
                    if (wake != nullptr) {
                        bool rearmed = false;
                        *wake = LockWake{e.key, RegisterWake(e, txn, want, h.txn, wake, &rearmed).slot};
                        if (rearmed) WakeAdmissible(e, kicks.cores);
                    }
                    return true;
                }
            }
        }
    }
    return false;
}

LockTable::Tenant& LockTable::RegisterWake(Entry& e, std::uint64_t txn, LockMode mode,
                                           std::uint64_t blocker, const LockWake* carried,
                                           bool* rearmed) {
    // Under the caller's latch, the one that observed the refusing holder,
    // and on the core that asked, whose reactor polls the slot (AU-S2). A
    // wake and not a queue position: `DropWake` by the slot, or the
    // waiter's own grant, is its only removal.
    //
    // **Under `kFirst`, the woken waiter's own record first** (TXN-AA-001-S2):
    // a re-run refused on the unit it was woken from keeps its place. Its
    // slot is cleared under this latch, as a same-transaction re-ask's is
    // in `AcquireInner`: a release either lands before this - and the
    // conflict just seen is what it left - or after it, and flips the slot
    // again.
    if (first_wake() && carried != nullptr && carried->slot != nullptr && carried->key == e.key) {
        for (Tenant& w : e.waiters) {
            if (w.slot != carried->slot) continue;
            if (rearmed != nullptr) *rearmed = LockWaitReady(w.slot);
            w.slot->ready.store(false, std::memory_order_release);
            w.slot->blocker.store(blocker, std::memory_order_relaxed);
            w.txn = txn;
            w.mode = mode;
            w.core = CurrentCore();
            return w;
        }
    }
    e.waiters.push_back(Tenant{txn, mode, std::make_shared<LockWaitSlot>(), CurrentCore()});
    e.waiters.back().slot->blocker.store(blocker, std::memory_order_relaxed);
    return e.waiters.back();
}

void LockTable::NameBlockers(Entry& e) {
    for (Tenant& w : e.waiters) {
        if (w.slot == nullptr || LockWaitReady(w.slot)) continue;
        const std::uint64_t named = w.slot->blocker.load(std::memory_order_relaxed);
        std::uint64_t now = 0;
        for (const Tenant& h : e.holders) {
            if (h.txn == w.txn || Compatible(h.mode, w.mode)) continue;
            if (now == 0 || h.txn == named) now = h.txn;
        }
        // Kept while it still holds, so a waiter behind several draws once.
        if (now != 0 && now != named) w.slot->blocker.store(now, std::memory_order_relaxed);
    }
}

void LockTable::WakeAdmissible(Entry& e, std::vector<std::uint32_t>& kick) {
    // **A record only the table holds is a waiter nobody will re-run** -
    // its frame destroyed mid-wait, or a caller that let its copy go
    // without `DropWake`. Every live waiter keeps a copy of its slot until
    // it drops it (the dispatcher's park, its carry, `WakeHold`), and only
    // the table hands copies out, under this latch: a count of one here
    // cannot rise again. Erased, so an abandoned woken record holds no
    // claim and an abandoned unwoken one is never woken into one.
    e.waiters.erase(std::remove_if(e.waiters.begin(), e.waiters.end(),
                                   [](const Tenant& w) {
                                       return w.slot != nullptr && w.slot.use_count() == 1;
                                   }),
                    e.waiters.end());
    // Admitted against every holder but its own transaction's, as the ask
    // tests (`AcquireInner`), and against every woken waiter's mode: a woken
    // waiter is running its statement again and will ask the unit, so a
    // waiter it would refuse is not woken to lose. In order, so a waiter
    // flipped here is a claim on every one after it.
    const auto admitted = [&e](const Tenant& w) {
        for (const Tenant& h : e.holders) {
            if (h.txn != w.txn && !Compatible(h.mode, w.mode)) return false;
        }
        for (const Tenant& o : e.waiters) {
            if (&o == &w || o.slot == nullptr || !LockWaitReady(o.slot)) continue;
            if (o.txn != w.txn && !Compatible(o.mode, w.mode)) return false;
        }
        return true;
    };
    for (Tenant& w : e.waiters) {
        if (w.slot == nullptr || LockWaitReady(w.slot)) continue;
        if (admitted(w)) FlipSlot(w, kick);
    }
    NameBlockers(e);
}

bool LockTable::ConflictingOverlap(const LockKey& fence, LockMode mode, std::uint64_t txn,
                                   std::uint64_t* holder, LockWake* wake) {
    // The mirror of `FenceCoversKey`, and it scans every partition for the
    // mirror reason: an overlapping unit's partition is decided by its own
    // `lo`, which this interval does not name. Reached only by a
    // fence-taker, which is one statement's single ask rather than a
    // per-row cost.
    DeferredKicks kicks{*this, {}};
    for (Partition& part : partitions_) {
        LatchGuard guard(part.latch);
        for (Entry& e : part.entries) {
            // One overlap test for tuples and fences alike - the
            // declaration says why it must reach both, and why a relation
            // unit's empty interval correctly matches nothing. `Overlaps`
            // tests the relation too, so no separate `rel_oid` guard.
            if (!e.key.Overlaps(fence)) continue;
            for (const Tenant& h : e.holders) {
                // **This is also what excludes the asker's own entry**,
                // which by now is published and overlaps itself: a
                // transaction never conflicts with itself, so no separate
                // identity test is needed or would be correct - the key
                // passed in is the caller's copy, not the table's.
                if (h.txn == txn) continue;
                // **An intention mode on an interval unit neither fences
                // nor is fenced** (AO-S6e-b; AO-0 item 27, ratified
                // 2026-09-29) - `FenceCoversKey`'s rule from this side.
                //
                // Why the rule and not raw compatibility: a declaration of
                // **where a statement is** - the read borrow's slice `IS`,
                // until CP-S2a - is for an operation changing a key's unit
                // to wait on, and a `DELETE FROM t WHERE id < 50` changes
                // no key's assignment; it writes row versions, and MVCC
                // already answers a concurrent reader from its snapshot.
                // Letting it wait for readers would buy the writer nothing
                // and cost a bulk write every scan on the relation. Since
                // CP-S2a no engine ask holds an intention mode on an
                // interval unit - the slice unit is gone, no mover exists -
                // so the rule has no live instance and stays as a table
                // property. What stops a write inside a fence is every unit
                // that is not an intention: a tuple `U` or `X` inside its
                // window, another fence over it. The relation entry is where a
                // reader and DDL meet, by the intention rule.
                if (IsIntention(h.mode)) continue;
                // **The fence's own mode decides**, not a fixed pair: an
                // `S` fence admits an `S` descendant and refuses an `X`
                // one, and the compatibility table is the single place
                // that knows which - re-deriving it here is how the two
                // answers drift apart.
                if (!Compatible(h.mode, mode)) {
                    if (holder != nullptr) *holder = h.txn;
                    if (wake != nullptr) {
                        bool rearmed = false;
                        *wake = LockWake{e.key, RegisterWake(e, txn, mode, h.txn, wake, &rearmed).slot};
                        if (rearmed) WakeAdmissible(e, kicks.cores);
                    }
                    return true;
                }
            }
        }
    }
    return false;
}

std::size_t LockTable::WaiterCount(const LockKey& key) const {
    const Partition& part = PartitionFor(key);
    LatchGuard guard(part.latch);
    const Entry* e = FindEntry(part, key);
    return e == nullptr ? 0 : e->waiters.size();
}

std::size_t LockTable::WokenWaiterCount(const LockKey& key) const {
    const Partition& part = PartitionFor(key);
    LatchGuard guard(part.latch);
    const Entry* e = FindEntry(part, key);
    if (e == nullptr) return 0;
    return static_cast<std::size_t>(
        std::count_if(e->waiters.begin(), e->waiters.end(), [](const Tenant& w) {
            return w.slot != nullptr && LockWaitReady(w.slot);
        }));
}

std::size_t LockTable::EntryCount() const {
    std::size_t n = 0;
    for (const Partition& part : partitions_) {
        LatchGuard guard(part.latch);
        n += part.entries.size();
    }
    return n;
}

std::vector<LockTable::AdvisoryHold> LockTable::AdvisoryHolds() const {
    std::vector<AdvisoryHold> out;
    for (const Partition& part : partitions_) {
        LatchGuard guard(part.latch);
        for (const Entry& e : part.entries) {
            if (e.key.unit != LockUnit::kAdvisory) continue;
            for (const Tenant& h : e.holders) {
                out.push_back({e.key, h.mode, h.txn, e.waiters.size()});
            }
        }
    }
    return out;
}

}  // namespace kds::txn
