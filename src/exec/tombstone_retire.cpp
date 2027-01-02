#include "kds/exec/tombstone_retire.hpp"

#include <algorithm>
#include <cassert>
#include <chrono>
#include <string>
#include <utility>

#include "kds/exec/wal_row_log.hpp"
#include "kds/sched/unit_stamps.hpp"
#include "kds/storage/btree/btree.hpp"
#include "kds/storage/keystone.hpp"
#include "kds/storage/log_page_image.hpp"
#include "kds/storage/page_header.hpp"
#include "kds/txn/manager.hpp"
#include "kds/txn/varheap_release.hpp"
#include "kds/wal/manager.hpp"

namespace kds::exec {

bool DeleterRetirable(const txn::TransactionManager& txns, std::uint64_t deleter) {
    return !txns.IsInFlight(deleter) && txns.ResolvedForEveryReader(deleter);
}

Status RetireHeldTombstone(storage::PageStore& store, wal::WalManager* wal,
                           const catalog::TableAccess& access, heap::PageView& page,
                           PageId page_id, std::uint16_t slot, std::vector<SpillRef>& spills) {
    // Decoded before anything is written; only the references outlive the
    // hold. Handed to `spills` only once the retire is logged: a cell that
    // fails part-way, or a retire whose record failed, must not leave a
    // reference a caller releases while the tombstone stands (RT3).
    std::vector<SpillRef> own;
    {
        auto tuple = page.ReadTuple(slot);
        if (!tuple.ok()) return tuple.status();
        if (Status s = RowSpills(access, tuple.value().payload, own); !s.ok()) return s;
    }
    if (Status s = page.RetireSlot(slot); !s.ok()) return s;
    if (Status s = LogSlotRetire(wal, store, wal::kNoTxnId, page_id, slot); !s.ok()) return s;
    spills.insert(spills.end(), own.begin(), own.end());
    return Status::OK();
}

Status ReleaseRetiredSpills(storage::PageStore& store, wal::WalManager* wal,
                            std::span<const SpillRef> spills) {
    // Nothing names these values again, so a full pool is drained rather than
    // left to refuse and leak them.
    const storage::DrainOnPressure drain(store);
    // One value's failure leaks that value, not the ones after it.
    Status failed = Status::OK();
    for (const SpillRef& ref : spills) {
        auto released = txn::ReleaseVarHeapValue(store, wal, wal::kNoTxnId,
                                                 {ref.page_id, ref.slot}, ref.len);
        if (!failed.ok()) continue;
        if (!released.ok()) {
            failed = released.status();
        } else if (released.value() == txn::ReleaseOutcome::kNothingToRelease) {
            failed = Status::Corruption("a dead version's cell names var-heap slot " +
                                        std::to_string(ref.page_id) + ":" +
                                        std::to_string(ref.slot) + ", which does not exist");
        }
    }
    return failed;
}

// ---- RetireQueue ----------------------------------------------------------

void RetireQueue::Add(std::uint64_t oid, std::uint64_t key) {
    std::lock_guard<std::mutex> lock(mu_);
    const std::uint64_t seq = ++seq_;
    Relation& rel = relations_[oid];
    if (auto it = rel.due.find(key); it != rel.due.end()) {
        it->second = Due{0, seq};  // deleted again: due now
        return;
    }
    if (pending_ >= kMaxNotes) {
        ++dropped_;
        if (rel.due.empty()) relations_.erase(oid);
        return;
    }
    rel.due.emplace(key, Due{0, seq});
    ++pending_;
    ++noted_;
}

void RetireQueue::BeginStep() {
    std::lock_guard<std::mutex> lock(mu_);
    ++step_;
}

std::optional<RetireQueue::Note> RetireQueue::TakeOf(std::uint64_t oid, Relation& rel) {
    // From the cursor round once: a leaf waiting for a reader is passed
    // over, not served again and again ahead of the others. One note stands
    // for one leaf (`Settle`), so the notes not yet due are few.
    auto take = [&](auto it) {
        const Note note{oid, it->first};
        rel.cursor = it->first + 1;
        rel.due.erase(it);
        --pending_;
        return note;
    };
    const auto from = rel.due.lower_bound(rel.cursor);
    for (auto it = from; it != rel.due.end(); ++it) {
        if (it->second.step <= step_) return take(it);
    }
    for (auto it = rel.due.begin(); it != from; ++it) {
        if (it->second.step <= step_) return take(it);
    }
    return std::nullopt;
}

std::optional<RetireQueue::Note> RetireQueue::Take(std::optional<std::uint64_t> only) {
    std::lock_guard<std::mutex> lock(mu_);
    taken_seq_ = seq_;
    if (only.has_value()) {
        auto rel = relations_.find(*only);
        if (rel == relations_.end()) return std::nullopt;
        std::optional<Note> note = TakeOf(*only, rel->second);
        if (rel->second.due.empty()) relations_.erase(rel);
        return note;
    }
    // Each relation in turn, from the one after the last served.
    auto rel = relations_.upper_bound(last_oid_);
    for (std::size_t tried = 0; tried < relations_.size(); ++tried, ++rel) {
        if (rel == relations_.end()) rel = relations_.begin();
        std::optional<Note> note = TakeOf(rel->first, rel->second);
        if (!note.has_value()) continue;
        last_oid_ = rel->first;
        if (rel->second.due.empty()) relations_.erase(rel);
        return note;
    }
    return std::nullopt;
}

void RetireQueue::Settle(std::uint64_t oid, std::uint64_t lo, std::uint64_t hi, bool again) {
    std::lock_guard<std::mutex> lock(mu_);
    auto rel = relations_.find(oid);
    if (rel != relations_.end()) {
        auto& due = rel->second.due;
        for (auto it = due.lower_bound(lo); it != due.end() && it->first <= hi;) {
            // Added since the visit's note was taken: the scan may have
            // passed before its row was marked, so it stands for a visit of
            // its own.
            if (it->second.seq > taken_seq_) {
                ++it;
                continue;
            }
            it = due.erase(it);
            --pending_;
        }
        if (due.empty() && !again) relations_.erase(rel);
    }
    if (again) Keep(oid, lo);
}

void RetireQueue::Keep(std::uint64_t oid, std::uint64_t key) {
    if (relations_[oid].due.emplace(key, Due{step_ + kRetrySteps, 0}).second) ++pending_;
}

void RetireQueue::Defer(const Note& note) {
    std::lock_guard<std::mutex> lock(mu_);
    Keep(note.oid, note.key);
}

void RetireQueue::Forget(std::uint64_t oid) {
    std::lock_guard<std::mutex> lock(mu_);
    auto rel = relations_.find(oid);
    if (rel == relations_.end()) return;
    pending_ -= rel->second.due.size();
    relations_.erase(rel);
}

namespace {
std::uint64_t SteadyNs() {
    return static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(
                                          std::chrono::steady_clock::now().time_since_epoch())
                                          .count());
}
}  // namespace

RetireQueue::Counters RetireQueue::counters() const {
    std::lock_guard<std::mutex> lock(mu_);
    Counters c{noted_, dropped_, pending_};
    c.leaves_unlinked = leaves_unlinked_;
    c.pending_leaves = pending_leaves_.size();
    c.leaves_freed = leaves_freed_;
    if (!pending_leaves_.empty()) {
        std::uint64_t oldest = pending_leaves_.front().pended_ns;
        for (const PendingLeaf& leaf : pending_leaves_) oldest = std::min(oldest, leaf.pended_ns);
        const std::uint64_t now = SteadyNs();
        c.oldest_pending_age_ms = now > oldest ? (now - oldest) / 1'000'000 : 0;
    }
    return c;
}

void RetireQueue::Pend(PendingLeaf leaf, bool unlinked) {
    if (leaf.pended_ns == 0) leaf.pended_ns = SteadyNs();
    std::lock_guard<std::mutex> lock(mu_);
    std::erase_if(pending_leaves_, [&](const PendingLeaf& p) { return p.page == leaf.page; });
    pending_leaves_.push_back(leaf);
    if (unlinked) ++leaves_unlinked_;
}

std::vector<RetireQueue::PendingLeaf> RetireQueue::PendingLeaves() const {
    std::lock_guard<std::mutex> lock(mu_);
    return pending_leaves_;
}

std::vector<PageId> RetireQueue::PagesOf(std::uint64_t oid, bool claim) {
    std::lock_guard<std::mutex> lock(mu_);
    std::vector<PageId> pages;
    for (PendingLeaf& leaf : pending_leaves_) {
        if (leaf.oid != oid) continue;
        if (claim) leaf.claimed = true;
        pages.push_back(leaf.page);
    }
    return pages;
}

void RetireQueue::ReplacePending(std::vector<PendingLeaf> owed, std::uint64_t freed) {
    std::lock_guard<std::mutex> lock(mu_);
    pending_leaves_ = std::move(owed);
    leaves_freed_ += freed;
}

// ---- The driver's visit ---------------------------------------------------

namespace {

// RT1 for the deleters one leaf's tombstones name, each asked once. A
// verdict of resolved never goes back - a commit below the horizon stays
// below it - so the shared scan's answers serve the exclusive one; a deleter
// the shared scan did not meet is left for a later visit.
class DeleterVerdicts {
public:
    explicit DeleterVerdicts(const txn::TransactionManager& txns) : txns_(txns) {}

    bool Judge(std::uint64_t deleter) {
        if (const bool* known = Known(deleter); known != nullptr) return *known;
        const bool resolved = DeleterRetirable(txns_, deleter);
        judged_.emplace_back(deleter, resolved);
        return resolved;
    }
    const bool* Known(std::uint64_t deleter) const {
        for (const auto& [id, resolved] : judged_) {
            if (id == deleter) return &resolved;
        }
        return nullptr;
    }

private:
    const txn::TransactionManager& txns_;
    std::vector<std::pair<std::uint64_t, bool>> judged_;
};

}  // namespace

StatusOr<LeafRetire> RetireLeafTombstones(storage::PageStore& store, wal::WalManager* wal,
                                          const txn::TransactionManager& txns,
                                          const catalog::TableAccess& access, std::uint64_t key,
                                          const std::function<void()>& between) {
    LeafRetire out;
    out.lo = out.hi = key;
    auto leaf_id = btree::BtreeSeekLeaf(store, access.desc_page_id, key);
    if (!leaf_id.ok()) return leaf_id.status();

    out.leaf = leaf_id.value();
    DeleterVerdicts verdicts(txns);
    bool any_resolved = false;
    {
        auto ref = btree::BtreeFetchLeaf(store, leaf_id.value(), storage::PageAccess::kRead);
        if (!ref.ok()) return ref.status();
        heap::PageView page(ref.value().bytes());
        out.emptied = page.AllSlotsRetired(page.slot_count());
        for (std::uint16_t i = 0, n = page.slot_count(); i < n; ++i) {
            auto tuple = page.ReadTupleIn(i, n);
            if (!tuple.ok()) continue;  // a retired slot
            if (auto id = KeystoneIdOfPayload(tuple.value().payload); id.ok()) {
                out.lo = std::min(out.lo, id.value());
                out.hi = std::max(out.hi, id.value());
            }
            if (!tuple.value().deleted) continue;
            if (verdicts.Judge(tuple.value().trx_id)) {
                any_resolved = true;
            } else {
                out.again = true;
            }
        }
    }
    if (!any_resolved) return out;
    if (between) between();

    std::vector<SpillRef> spills;
    Status refused = Status::OK();
    {
        auto ref = btree::BtreeFetchLeaf(store, leaf_id.value(), storage::PageAccess::kWrite);
        if (!ref.ok()) return ref.status();
        heap::PageView page(ref.value().bytes());
        out.again = false;
        for (std::uint16_t i = 0, n = page.slot_count(); i < n; ++i) {
            // RT2: the slot as this hold reads it - still delete-marked, by
            // a deleter judged resolved.
            auto tuple = page.ReadTupleIn(i, n);
            if (!tuple.ok() || !tuple.value().deleted) continue;
            const bool* resolved = verdicts.Known(tuple.value().trx_id);
            if (resolved == nullptr || !*resolved) {
                out.again = true;
                continue;
            }
            refused = RetireHeldTombstone(store, wal, access, page, leaf_id.value(), i, spills);
            if (!refused.ok()) break;
            ++out.retired;
        }
        out.emptied = page.AllSlotsRetired(page.slot_count());
    }
    // The slots retired before a refusal are retired: their values go.
    if (Status s = ReleaseRetiredSpills(store, wal, spills); !s.ok()) return s;
    if (!refused.ok()) return refused;
    return out;
}

StatusOr<bool> UnlinkEmptiedLeaf(storage::PageStore& store, wal::WalManager* wal,
                                 const catalog::TableAccess& access, PageId leaf,
                                 RetireQueue& queue, sched::UnitStamps* stamps) {
    auto unlinked =
        btree::BtreeUnlinkLeaf(store, access.desc_page_id, access.anchor_page_id, leaf);
    if (!unlinked.ok()) return unlinked.status();
    if (!unlinked.value().has_value()) return false;
    // `s_L`, under the three holds (G1): every task that read the leaf's id
    // from its parent or its left sibling took that hold before this, and so
    // loaded its stamp below this one.
    const std::uint64_t stamp =
        stamps != nullptr ? stamps->Advance() : sched::UnitStamps::kNone;
    // U4's record, under the three holds (`wal.md` §8-1), then U5. A failed
    // append fail-stops the log (`wal.md` §6), as a split's does.
    auto lsn = storage::LogBtreeUnlink(wal, store, unlinked.value()->held, leaf);
    if (!lsn.ok()) return lsn.status();
    queue.Pend(RetireQueue::PendingLeaf{access.oid, leaf, lsn.value(), stamp, 0});
    return true;
}

StatusOr<LeafFrees> FreePendingLeaves(storage::PageStore& store, RetireQueue& queue,
                                      const sched::UnitStamps* stamps,
                                      std::uint64_t durable_redo_start,
                                      const wal::WalManager* wal) {
    LeafFrees out;
    std::vector<RetireQueue::PendingLeaf> pending = queue.PendingLeaves();
    std::vector<RetireQueue::PendingLeaf> owed;
    Status failed = Status::OK();
    for (std::size_t i = 0; i < pending.size(); ++i) {
        RetireQueue::PendingLeaf& leaf = pending[i];
        const auto keep = [&] { owed.push_back(leaf); };
        if (!failed.ok()) {
            keep();
            continue;
        }
        // Gates 1 and 2. A mount's entry (stamp 0) has passed both. A
        // claimed entry is only asked whether its page is gone (gate 4).
        if (!leaf.claimed && leaf.stamp != 0 &&
            (stamps == nullptr || leaf.stamp == sched::UnitStamps::kNone ||
             !stamps->AllPast(leaf.stamp))) {
            keep();
            continue;
        }
        // Gate 5, its append point read after gates 1 and 2 answered.
        if (!leaf.claimed && leaf.stamp != 0 && wal != nullptr) {
            if (leaf.ended_lsn == 0) leaf.ended_lsn = wal->appended_lsn();
            if (wal->durable_lsn() < leaf.ended_lsn) {
                keep();
                continue;
            }
        }
        // Gate 3 on the unlink's own LSN, which the page's is never below: an
        // entry it holds costs the tick no page fetch.
        if (!leaf.claimed && leaf.unlink_lsn >= durable_redo_start) {
            keep();
            continue;
        }
        // Gate 4, then gate 3 on the `page_lsn` read after gates 1 and 2.
        std::uint64_t page_lsn = 0;
        {
            auto ref = store.GetForRead(leaf.page);
            if (!ref.ok()) {
                if (ref.status().code() == StatusCode::kNotFound) {
                    ++out.dropped;  // a clear id: the free is done
                } else if (ref.status().code() == StatusCode::kResourceExhausted) {
                    keep();  // the pool refused a fault; the next tick asks
                } else {
                    keep();
                    failed = ref.status();
                }
                continue;
            }
            const auto bytes = ref.value().bytes();
            const bool leaf_page =
                storage::RawPageType(bytes) == static_cast<std::uint8_t>(PageType::kBtreeLeaf);
            const std::uint64_t owner = storage::GetOwnerOid(bytes);
            if (!leaf_page || !heap::PageView(bytes).removed() ||
                (leaf.oid != 0 && owner != leaf.oid)) {
                ++out.dropped;  // freed and reused since: not this entry's page
                continue;
            }
            if (leaf.oid == 0) leaf.oid = owner;
            page_lsn = storage::GetPageLsn(bytes);
        }
        // The reclaim's to free (`PagesOf`): kept until it is gone.
        if (leaf.claimed || page_lsn >= durable_redo_start) {
            keep();
            continue;
        }
        auto freed = store.FreePage(leaf.page);
        if (!freed.ok()) {
            if (freed.status().code() == StatusCode::kNotFound) {
                ++out.dropped;
            } else {
                keep();
                // A store that cannot free leaves the list as it is, quietly:
                // a fixture's memory store.
                if (freed.status().code() != StatusCode::kNotImplemented) failed = freed.status();
            }
            continue;
        }
        if (freed.value() == storage::PageStore::FreeOutcome::kDeferred) {
            keep();
            continue;
        }
        ++out.freed;
    }
    queue.ReplacePending(std::move(owed), out.freed);
    if (!failed.ok()) return failed;
    return out;
}

}  // namespace kds::exec
