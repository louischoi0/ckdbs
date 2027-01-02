#include "kds/exec/cabin_optimizer_exec.hpp"
#include "kds/exec/heap_store.hpp"

#include <unordered_map>
#include <utility>
#include <vector>

#include "kds/exec/row_codec.hpp"
#include "kds/exec/tuple_verify.hpp"
#include "kds/storage/btree/btree.hpp"
#include "kds/storage/heap/heap_page.hpp"
#include "kds/storage/keystone.hpp"
#include "kds/txn/visibility.hpp"

namespace kds::exec {

namespace {

// What a Bound Cabin page holds; the memory-resident sets' page proxy
// (see the header). Kept as a local constant rather than an include of the
// bound-page layout: the number is a pricing convention here, not a format.
constexpr std::uint64_t kEntriesPerPageProxy = 254;

}  // namespace

txn::ReadView CabinOptimizerExecutor::MintCheckView() {
    // No manager means no transactions: every row carries kBootstrapXid and
    // is committed, which is what the all-visible view says. With one, the
    // mint cannot fail (AN-S2). The all-visible view is never a fallback
    // here: under it `CheckVisibility` never answers kBusy and a banked set
    // can miss a live tuple key (cabin.md §6a).
    if (txn_ == nullptr) return txn::ReadView::Everything();
    return txn_->MintCheckView(txn::kNoTrxId);
}

std::uint64_t CabinOptimizerExecutor::PagesProxyOf(std::uint64_t cabin_id) const {
    return 1 + cabins_.InfoFor(cabin_id).entries / kEntriesPerPageProxy;
}

Status CabinOptimizerExecutor::Tick(stats::OptimizerSignals& signals,
                                    const std::function<bool()>& enabled) {
    if (!enabled()) return Status::OK();  // off means off: not even a snapshot
    catalog_.Revalidate();  // a task boundary (AT-S2): every apply below resolves
    ++counters_.ticks;
    const stats::OptimizerSnapshot snapshot = signals.Snapshot();
    return Apply(controller_.Decide(snapshot), enabled);
}

Status CabinOptimizerExecutor::Apply(const stats::ActionSet& actions,
                                     const std::function<bool()>& enabled) {
    // A budget swap's DROP that a plan RESTRICTs (CX-S3b), or an open
    // transaction holds off: the CREATE it was
    // to pay for does not run, or the budget would grow by a Cabin at every
    // such swap.
    bool swap_refused = false;
    for (const stats::ActionItem& action : actions) {
        if (!enabled()) return Status::OK();  // PO8: checked between actions
        Status applied = Status::OK();
        // The swap's CREATE is the action its DROP is followed by
        // (`CabinOptimizer::Decide` emits the two back to back).
        const bool pays_for_refused_swap = std::exchange(swap_refused, false);
        switch (action.action) {
            case stats::CabinAction::kCreate:
                if (pays_for_refused_swap) {
                    // The candidate waits (PO6), as it does where no victim
                    // repays it: back to CANDIDATE, nothing built.
                    controller_.NoteBuildFailed(action.rel_oid, action.col_pos);
                    ++counters_.builds_deferred;
                    break;
                }
                applied = ApplyCreate(action, enabled);
                break;
            case stats::CabinAction::kExtend:
                applied = ApplyExtend(action, enabled);
                break;
            case stats::CabinAction::kHeal:
                applied = ApplyHeal(action);
                break;
            case stats::CabinAction::kDrop:
                // CX-Q4 (a), CX-S3b: a Cabin an enabled administrator's
                // plan names is read through by that plan's statements, and
                // dropping it on the engine's judgement would move their arm
                // - the implicit change CX-Q6 (a) rules out. The entry stays
                // as the decision left it (DECAYING; ACTIVE after a
                // quality-collapse DROP) and is asked again at a later tick;
                // a plan made between this check and the row's
                // removal has its variant declined (CX-Q4 (b)).
                if (NamedByAPlan(action)) {
                    ++counters_.drops_restricted;
                    swap_refused = action.reason == stats::ActionReason::kBudgetSwap;
                    break;
                }
                applied = ApplyDrop(action);
                // An open transaction's rollback still needs the row - a
                // `DROP TABLE` that marked it (AUDIT_001 15-2). Left like a
                // restricted one: kept, and asked again at a later tick.
                if (applied.code() == StatusCode::kTxnConflict) {
                    swap_refused = action.reason == stats::ActionReason::kBudgetSwap;
                    applied = Status::OK();
                }
                break;
        }
        if (!applied.ok()) return applied;
    }
    return Status::OK();
}

StatusOr<std::size_t> CabinOptimizerExecutor::BuildSeededSets(
    const catalog::TableAccess& access, std::uint16_t col_pos, std::uint64_t cabin_id,
    const std::function<bool()>& enabled, bool* aborted) {
    *aborted = false;
    // The walk below covers the whole relation, so the set this banks
    // speaks for exactly what it read - and, since AY-S6, for every write
    // made while it read.
    //
    // **Each seed is announced before the walk** (`cabin.md` §6, the serve
    // path's order; `raft-marks-2026-09-30.md` §12). The announce installs
    // an unservable empty set the write hook appends to, from any core, so
    // a write behind the walk - on a page it has already read - is in the
    // set when the walk's matches merge into it. Until AY-S6 this path
    // walked and then committed, and such a write found the value
    // unobserved and was in neither; with the reverse check's clearing
    // return that was an orphaned child.
    std::vector<stats::CabinKey> seeds;
    for (const stats::CabinKey& seed : cabins_.SightedUnobservedOf(cabin_id)) {
        // Refused: already observed, another build's, or the value cap -
        // none of them this build's to commit.
        if (cabins_.BeginRecording(seed)) seeds.push_back(seed);
    }
    if (seeds.empty()) return std::size_t{0};
    // **Every exit before the commit ends the announce**, or the value
    // stays unservable for the life of the store.
    struct EndAnnounce {
        stats::CabinStore& cabins;
        const std::vector<stats::CabinKey>& seeds;
        bool committed = false;
        ~EndAnnounce() {
            if (committed) return;
            for (const stats::CabinKey& seed : seeds) cabins.CancelRecording(seed);
        }
    } announce{cabins_, seeds};

    std::unordered_map<stats::CabinKey, std::vector<stats::CabinEntry>, stats::CabinKeyHash>
        collected;
    for (const stats::CabinKey& seed : seeds) collected.emplace(seed, std::vector<stats::CabinEntry>{});

    // Minted after the announce, and gated as the serve path's view is
    // (§6a): a transaction unresolved anywhere, or a commit published
    // above this view's snapshot, may hold rows of a seeded value this walk
    // cannot see and that no hook appended before the announce. The walk's
    // own busy test below catches a row it meets; the gate is what covers
    // the window between a commit and the announce.
    const txn::ReadView check_view = MintCheckView();
    if (check_view.in_flight_at_mint ||
        (check_view.visibility != nullptr &&
         (check_view.visibility->AnyUnresolved() ||
          check_view.visibility->CommitCeiling() != check_view.snapshot_lsn))) {
        cabins_.NoteUnbankableView();
        *aborted = true;  // demand re-nominates, as for a busy row
        return std::size_t{0};
    }

    // PO4's mandate, structural: the walk's pages come from the scan ring,
    // so the build cannot displace the foreground working set.
    //
    // **What the ring costs this loop** (AM-R8): it holds one pin and one
    // shared page latch, on the page its last `Fetch` returned, until the
    // next `Fetch` or until it is destroyed. So a page this walk is reading
    // cannot be reclaimed under it, a foreground writer holding that page
    // exclusive is waited for rather than read through, and this function
    // must not park while a span is live - it does not, there is no
    // `co_await` in this file.
    auto ring = store_.OpenScanRing();

    // The leaf chain, from the leftmost leaf (the assertion builder's
    // shape).
    auto first = btree::BtreeLeftmostLeaf(store_, access.desc_page_id);
    if (!first.ok()) return first.status();
    PageId leaf = first.value();

    struct StagedRow {
        std::uint64_t tuple_key = 0;
        std::uint16_t slot = 0;
        std::vector<std::byte> payload;
    };

    storage::PageChainGuard guard("relation chain");
    while (leaf != kInvalidPageId) {
        if (Status s = guard.Visit(leaf); !s.ok()) return s;
        // PO8, between pages: an OFF mid-build discards cleanly, because
        // nothing commits until the walk completes.
        if (!enabled()) {
            *aborted = true;
            return std::size_t{0};
        }

        // Phase 1: copy out under the ring page, no fetch beneath it. The
        // ring's stricter lifetime is honored the same way: this page is
        // finished before anything can rotate it away.
        std::vector<StagedRow> staged;
        PageId next = kInvalidPageId;
        std::uint32_t page_epoch = 0;
        {
            auto bytes = ring->Fetch(leaf);
            if (!bytes.ok()) return bytes.status();
            heap::PageView page(bytes.value());
            page_epoch = static_cast<std::uint32_t>(page.PageEpoch());
            const std::uint16_t n = page.slot_count();
            staged.reserve(n);
            for (std::uint16_t i = 0; i < n; ++i) {
                auto tuple = page.ReadTuple(i);
                if (tuple.status().code() == StatusCode::kNotFound) continue;  // retired
                if (!tuple.ok()) return tuple.status();

                switch (txn::CheckVisibility(check_view, tuple.value().trx_id,
                                             tuple.value().deleted)) {
                    case txn::CheckVerdict::kBusy:
                        // An in-flight row can neither be counted (its
                        // abort would leave a phantom entry) nor skipped
                        // (its commit already passed the write hook while
                        // the value was unobserved). Defer the whole build;
                        // demand re-nominates (AST06's argument).
                        *aborted = true;
                        return std::size_t{0};
                    case txn::CheckVerdict::kAbsent:
                        continue;
                    case txn::CheckVerdict::kLive:
                        break;
                }

                auto tuple_key = kds::KeystoneIdOfPayload(tuple.value().payload);
                if (!tuple_key.ok()) return tuple_key.status();
                StagedRow row;
                row.tuple_key = tuple_key.value();
                row.slot = i;
                row.payload.assign(tuple.value().payload.begin(), tuple.value().payload.end());
                staged.push_back(std::move(row));
            }
            next = page.next_page_id();
        }

        // **The span is finished with; the ring's hold is not** (AM-R8).
        // A `ScanFetcher` drops its pin and its shared page latch at the
        // *next* `Fetch`, so the fetches below run under `S(leaf)` and
        // the pair `S(heap leaf) -> S(var-heap page)` is on
        // `device_page_store.hpp`'s page-against-page list because of
        // this loop. Two shares never block each other, so nothing waits
        // here. This loop must not *park* (AR2 R2: no latch across a
        // suspension); there is no `co_await` in this file.
        //
        // Phase 2: decode and collect. Spill fetches are legal here - the
        // page span is finished with - and they go through the ordinary
        // path, never the ring.
        // **A failure under a moved memo is this tick's stale layout, not a
        // fault** (CD-S0 P4): the tick holds no epoch slot and no relation
        // lock, so a DROP COLUMN committed since its `Revalidate` leaves it
        // decoding a dropped cell as live - a zeroed NOT NULL varchar is a
        // `kNull` tag the decode refuses, a cleaned spill is released. Only
        // `decoded[col_pos]` is used, whose offset no in-place drop moves,
        // so nothing it built is wrong; the build is deferred to a tick that
        // revalidates.
        const auto stale = [&](const Status& s) -> StatusOr<std::size_t> {
            if (catalog_.MemoIsCurrent()) return s;
            *aborted = true;
            return std::size_t{0};
        };
        if (staged_seam_for_test_) [[unlikely]] staged_seam_for_test_();
        for (const StagedRow& row : staged) {
            std::vector<PendingSpill> spills;
            auto decoded = DecodeRow(access.schema, access.layout, row.payload, &spills);
            if (!decoded.ok()) return stale(decoded.status());
            if (Status s = ResolveSpills(store_, spills, decoded.value()); !s.ok()) {
                return stale(s);
            }

            auto key = stats::MakeCabinKey(cabin_id, decoded.value()[col_pos]);
            if (!key.has_value()) continue;  // NULL: never observable
            auto bucket = collected.find(*key);
            if (bucket == collected.end()) continue;  // not a seeded value

            stats::CabinEntry entry;
            entry.tuple_key = row.tuple_key;
            entry.page_id = leaf;
            entry.page_epoch = page_epoch;
            entry.slot = row.slot;
            entry.flags = stats::kCabinHintValid;
            bucket->second.push_back(entry);
        }
        leaf = next;
    }

    // The walk completed - the superset invariant's precondition - so
    // every seed commits, **empty sets included**: an observed value with
    // no rows is the authoritative zero-rows answer.
    std::size_t committed = 0;
    announce.committed = true;  // `Commit` ends each announce, banked or not
    for (const stats::CabinKey& seed : seeds) {
        auto bucket = collected.find(seed);
        const std::size_t entries = bucket->second.size();
        if (cabins_.Commit(seed, std::move(bucket->second), stats::BankedLsnOf(check_view))) {
            committed += entries;
        }
        // A cap refusal is a complete answer, never an error (§1).
    }
    return committed;
}

Status CabinOptimizerExecutor::ApplyCreate(const stats::ActionItem& action,
                                           const std::function<bool()>& enabled) {
    auto created = catalog_.CreateCabin(action.rel_oid,
                                        static_cast<std::uint16_t>(action.col_pos),
                                        catalog::kCabinOriginAuto);
    if (!created.ok()) {
        // A *policy* refusal (`NO CABIN`, a vanished relation) is a
        // permanent "no": the candidate parks in BUILDING rather than
        // resetting to CANDIDATE, or the controller would retry a settled
        // refusal every confirm cycle forever. A transient failure resets
        // and retries.
        // `kNotImplemented` sits beside `kUnsupported`: the two differ in
        // what a *client* should do across releases, never in whether this
        // process can retry.
        if (created.status().code() != StatusCode::kInvalidArgument &&
            created.status().code() != StatusCode::kUnsupported &&
            created.status().code() != StatusCode::kNotImplemented &&
            created.status().code() != StatusCode::kNotFound) {
            controller_.NoteBuildFailed(action.rel_oid, action.col_pos);
            ++counters_.build_failures;
        }
        return Status::OK();
    }
    const std::uint64_t cabin_id = created.value();

    auto access = catalog_.InitTableAccess(action.rel_oid);
    if (!access.ok()) {
        (void)catalog_.DropCabin(cabin_id);
        cabins_.Forget(cabin_id);
        controller_.NoteBuildFailed(action.rel_oid, action.col_pos);
        ++counters_.build_failures;
        return Status::OK();
    }

    // The seeded build. Empty for a first-time column by construction (no
    // Cabin meant no CabinKey sightings), in which case the ordinary n=2
    // machinery populates from traffic - §II.5's observation-based
    // population, literally.
    bool aborted = false;
    auto built = BuildSeededSets(*access.value(), static_cast<std::uint16_t>(action.col_pos),
                                 cabin_id, enabled, &aborted);
    if (!built.ok() || aborted) {
        // BUILDING → discard, cleanly: drop the row, forget the store
        // side, re-nominate from scratch (PO5). Nothing was committed.
        (void)catalog_.DropCabin(cabin_id);
        cabins_.Forget(cabin_id);
        controller_.NoteBuildFailed(action.rel_oid, action.col_pos);
        if (aborted) {
            ++counters_.builds_deferred;
        } else {
            ++counters_.build_failures;
        }
        return built.ok() ? Status::OK() : built.status();
    }

    controller_.NoteCreated(action.rel_oid, action.col_pos, cabin_id, PagesProxyOf(cabin_id));
    ++counters_.creates;
    return Status::OK();
}

Status CabinOptimizerExecutor::ApplyExtend(const stats::ActionItem& action,
                                           const std::function<bool()>& enabled) {
    auto access = catalog_.InitTableAccess(action.rel_oid);
    if (!access.ok()) return Status::OK();  // the relation went away: nothing to widen

    bool aborted = false;
    auto built = BuildSeededSets(*access.value(), static_cast<std::uint16_t>(action.col_pos),
                                 action.cabin_id, enabled, &aborted);
    if (!built.ok()) {
        ++counters_.build_failures;
        return built.status();
    }
    // An aborted extend committed nothing and needs no unwinding; the
    // sighting evidence survives and the next tick may retry.
    if (aborted) {
        ++counters_.builds_deferred;
        return Status::OK();
    }
    // The completion edge (PHY06): the widened sets moved the page proxy,
    // and an unreported extend undercounts PO6's budget by the growth
    // forever. The new total, not a delta - idempotent by construction.
    controller_.NoteExtended(action.cabin_id, PagesProxyOf(action.cabin_id));
    ++counters_.extends;
    return Status::OK();
}

Status CabinOptimizerExecutor::ApplyHeal(const stats::ActionItem& action) {
    auto access = catalog_.InitTableAccess(action.rel_oid);
    if (!access.ok()) return Status::OK();

    for (const stats::CabinKey& key : cabins_.ObservedValuesOf(action.cabin_id)) {
        const stats::CabinSet set = cabins_.Find(key, stats::CabinStore::kAnySnapshot);
        if (!set.valid()) continue;

        // **Rebuilt and written back, not edited in place** (AT-S7). This
        // loop held a `std::vector<CabinEntry>*` and healed, erased and
        // appended through it, which one store for the instance forbids:
        // the set is another core's to read while this runs. What it does
        // instead is walk the handle, build the set those entries should
        // be, and hand it back through `Rebuild` - which replaces exactly
        // the entries this handle names and **keeps whatever the write
        // hook appended while the walk above ran**. A wholesale `Commit`
        // would drop those appends, and a set missing a live tuple key is the C1
        // break; `Rebuild`'s own comment carries the argument.
        //
        // A reader holding the old set walks on over it, which is safe for
        // the reason the store's header gives: what it holds is still a
        // superset.
        std::vector<stats::CabinEntry> rebuilt;
        rebuilt.reserve(set.size());
        for (std::size_t i = 0; i < set.size(); ++i) {
            stats::CabinEntry entry = set.At(i);
            if (!entry.hint_valid()) {
                rebuilt.push_back(entry);
                continue;
            }
            VerifiedTuple verified =
                VerifyTupleAt(store_, entry.page_id, entry.slot, entry.tuple_key, entry.page_epoch,
                              access.value()->oid);
            if (verified.ok()) {
                rebuilt.push_back(entry);
                continue;
            }
            auto found = exec::LocateRow(store_, *access.value(), entry.tuple_key);
            if (!found.ok()) {
                // Dangling: no row now, so left out of the set being
                // rebuilt; a later insert under the key witnesses itself.
                if (found.status().code() == StatusCode::kNotFound) continue;
                return found.status();
            }
            entry.page_id = found.value().page_id;
            entry.slot = found.value().slot;
            // The healed page's epoch, read off the leaf the lookup holds -
            // the epoch the slot is valid under, as the read path's heal
            // stamps it. A stamp of 0 against a bumped page misses on every
            // later resolve and re-heals forever.
            entry.page_epoch = CurrentPageEpoch(heap::PageView(found.value().leaf.bytes()));
            entry.flags |= stats::kCabinHintValid;
            rebuilt.push_back(entry);
        }
        // Nothing changed is the common case, and writing back then would
        // spend an allocation and a latch to restate what is already
        // there.
        bool same = rebuilt.size() == set.size();
        for (std::size_t i = 0; same && i < rebuilt.size(); ++i) {
            const stats::CabinEntry held = set.At(i);
            same = held.tuple_key == rebuilt[i].tuple_key && held.page_id == rebuilt[i].page_id &&
                   held.slot == rebuilt[i].slot && held.page_epoch == rebuilt[i].page_epoch &&
                   held.flags == rebuilt[i].flags;
        }
        if (!same) cabins_.Rebuild(key, set, std::move(rebuilt));
    }
    ++counters_.heals;
    return Status::OK();
}

bool CabinOptimizerExecutor::NamedByAPlan(const stats::ActionItem& action) {
    if (plans_ == nullptr || !plans_->any()) return false;
    auto access = catalog_.InitTableAccess(action.rel_oid);
    if (!access.ok() || action.col_pos >= access.value()->schema.columns.size()) return false;
    return plans_
        ->EnabledPinningCabin(
            action.rel_oid,
            catalog::NameView(access.value()->schema.columns[action.col_pos].name))
        .has_value();
}

Status CabinOptimizerExecutor::ApplyDrop(const stats::ActionItem& action) {
    // Row first, then the sets: the compiler stops emitting probes the
    // moment the row is gone, so the store-side forget is "late is fine".
    Status dropped = catalog_.DropCabin(action.cabin_id);
    if (!dropped.ok() && dropped.code() != StatusCode::kNotFound) return dropped;
    cabins_.Forget(action.cabin_id);
    controller_.NoteDropped(action.cabin_id);
    ++counters_.drops;
    return Status::OK();
}

}  // namespace kds::exec
