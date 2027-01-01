#include "kds/server/superblock_checkpoint_anchor.hpp"

#include <algorithm>
#include <limits>

namespace kds::server {

wal::CheckpointAnchorRecord SuperBlockCheckpointAnchor::MountAnchorOf(
    const SuperBlock& superblock) noexcept {
    // Slot 0, the one slot ever written (the header says why). A zero
    // `redo_start_lsn` is not an anchor at 0, it is a volume that has never
    // completed a checkpoint (`superblock.hpp`), and it seeds nothing.
    const WalAnchorFields slot = superblock.wal_anchor(0);
    wal::CheckpointAnchorRecord record{};
    // `core_id` is left 0 and means nothing here: the mount anchor is the
    // volume's, not a core's, and nothing reads this field off the fold.
    if (slot.redo_start_lsn != 0) {
        record.checkpoint_lsn = slot.checkpoint_lsn;
        record.redo_start_lsn = slot.redo_start_lsn;
        record.durable_lsn = slot.durable_lsn;
        record.segment_no = slot.segment_no;
    }
    return record;
}

wal::CheckpointAnchorRecord SuperBlockCheckpointAnchor::FoldedAnchor() const noexcept {
    // **The warm-up** (the header's second fold section): a core that has
    // not published in this process lifetime contributes nothing to a
    // minimum, so until every core has published the anchor is held where
    // the mount found it. `popcount` asks which cores, not how many
    // entries - the two differ if an id were ever out of range.
    if (folded_cores() < superblock_.core_count()) {
        return mount_anchor_;
    }

    // The minimum by redo start, carrying that core's whole set of numbers
    // rather than a field-wise minimum - four numbers from four cores would
    // describe a checkpoint that never happened, and `segment_no` is the
    // proof: it is `redo_start_lsn / segment_size` *of the same core*, so a
    // field-wise minimum could name a segment that does not hold the LSN.
    const wal::CheckpointAnchorRecord* lowest = nullptr;
    for (std::uint32_t core = 0; core < kMaxCores; ++core) {
        if ((published_ & (std::uint64_t{1} << core)) == 0) continue;
        const wal::CheckpointAnchorRecord& record = per_core_[core];
        if (lowest == nullptr || record.redo_start_lsn < lowest->redo_start_lsn) {
            lowest = &record;
        }
    }
    // Unreachable: `CheckCoreCount` refuses 0, so passing the gate above
    // means at least one bit is set. Answered rather than dereferenced.
    return lowest == nullptr ? mount_anchor_ : *lowest;
}

wal::Lsn SuperBlockCheckpointAnchor::CoresBound(std::uint32_t publishing_core) const {
    // `B_c` under the latch the fold is written under; the words beside it,
    // acquire, each pairing with its core's release store.
    LatchGuard hold(latch_);
    if (folded_cores() < superblock_.core_count()) return wal::kNoLsn;  // the warm-up
    // No other core (one core): no term but the run's own begin record.
    wal::Lsn bound = std::numeric_limits<wal::Lsn>::max();
    for (std::uint32_t core = 0; core < superblock_.core_count(); ++core) {
        if (core == publishing_core) continue;  // its term is its own begin record
        const wal::Lsn begin = per_core_[core].checkpoint_lsn;
        const wal::Lsn word = txn_floor_[core].load(std::memory_order_acquire);
        bound = std::min(bound, std::max(begin, word));
    }
    return bound;
}

wal::Lsn SuperBlockCheckpointAnchor::NewestTxnFloor() const noexcept {
    wal::Lsn newest = wal::kNoLsn;
    for (const std::atomic<wal::Lsn>& word : txn_floor_) {
        newest = std::max(newest, word.load(std::memory_order_acquire));
    }
    return newest;
}

Status SuperBlockCheckpointAnchor::Contribute(const wal::CheckpointAnchorRecord& anchor) {
    if (anchor.core_id >= superblock_.core_count()) {
        // Refused rather than recorded: an out-of-range id would set a
        // bit no `core_count` accounts for, releasing the warm-up early
        // and putting a phantom core's number into the minimum. Every
        // core's checkpointer publishes here directly since AT-S8, so the
        // id is the calling core's own configuration.
        return Status::InvalidArgument(
            "superblock: checkpoint anchor names core " + std::to_string(anchor.core_id) +
            ", which this database's core count (" + std::to_string(superblock_.core_count()) +
            ") does not have");
    }
    LatchGuard hold(latch_);
    per_core_[anchor.core_id] = anchor;
    published_ |= std::uint64_t{1} << anchor.core_id;
    return Status::OK();
}

StatusOr<wal::CheckpointAnchorRecord> SuperBlockCheckpointAnchor::EncodeLanding(
    const wal::CheckpointAnchorRecord& anchor) {
    // **Always into slot 0**: the fold, or a bounded run's own landing (the
    // header's fold and bound sections).
    if (Status s = Contribute(anchor); !s.ok()) return s;
    // The fold, the field and the image under one hold (`SetLatch`) - and
    // page 0's pin with them. The sync below is outside both: a pin kept
    // across it holds page 0's exclusive page latch through the fsync, and
    // a carve on any core, already under the superblock latch, would spin
    // on it.
    wal::CheckpointAnchorRecord landing;
    std::size_t folded = 0;
    {
        LatchGuard hold(latch_);
        // **A run bounded by the cores' terms lands as it is** (WAL-AI-001):
        // its redo start is already the lowest of its begin record and every
        // other core's term (`CoresBound`); anything else is the fold.
        landing = anchor.cores_bounded ? anchor : FoldedAnchor();
        folded = folded_cores();  // read here: another core's publish writes the mask
        // Never below what an earlier publish encoded (BC-R1): the fold can
        // step back, and an anchor recycling has already read past must not.
        if (landing.redo_start_lsn < encoded_floor_.redo_start_lsn) {
            landing = encoded_floor_;
        }
        encoded_floor_ = landing;

        constexpr std::uint32_t kFoldSlot = 0;
        const WalAnchorFields fields{landing.checkpoint_lsn, landing.redo_start_lsn,
                                     landing.durable_lsn, landing.segment_no};
        if (Status s = superblock_.SetWalAnchor(kFoldSlot, fields); !s.ok()) {
            return s;
        }
        // **A restore is discharged by the first anchor written after it**
        // (BR-R2, `br-s0-census.md` §2). Every publish follows the mount's
        // recovery, which refused to open short of the stop, so the fields
        // and the anchor change in this one page image: a crash before it
        // lands mounts the restore again from the backup's start, and none
        // after it can see the copied anchor's start without the fields.
        superblock_.SetRestoreBackupId(0);

        // Fetched rather than cached: the superblock page is the store's to
        // move, and holding a span across calls would outlive whatever frame
        // it came from.
        auto page = store_.Get(kSuperBlockPageId);
        if (!page.ok()) {
            if (log_ != nullptr && log_->enabled(LogLevel::kError)) {
                log_->Error("superblock", "anchor publish could not read the superblock page: " +
                                              page.status().message());
            }
            return page.status();
        }
        superblock_.Encode(page.value().bytes());
    }
    if (log_ != nullptr && log_->enabled(LogLevel::kDebug)) {
        // The superblock is the one page whose every rewrite matters -
        // it is what a restart reads first.
        log_->Debug("superblock", "wal anchor written for core " +
                                      std::to_string(anchor.core_id) + ": redo_start=" +
                                      std::to_string(landing.redo_start_lsn) + " durable_lsn=" +
                                      std::to_string(landing.durable_lsn) + " (folded over " +
                                      std::to_string(folded) + " of " +
                                      std::to_string(superblock_.core_count()) + " cores)");
    }
    return landing;
}

StatusOr<PageId> SuperBlockCheckpointAnchor::Encode(const wal::CheckpointAnchorRecord& anchor) {
    auto landing = EncodeLanding(anchor);
    if (!landing.ok()) return landing.status();
    encoded_landing_ = landing.value();
    return kSuperBlockPageId;
}

wal::RecycleOutcome SuperBlockCheckpointAnchor::Commit() {
    return Landed(encoded_landing_, /*tried=*/true);
}

Status SuperBlockCheckpointAnchor::Publish(const wal::CheckpointAnchorRecord& anchor) {
    // **Every page the anchor stands for is synced before page 0 is encoded**,
    // the cadence publish's order: encoded first and synced with them, page 0
    // could reach the platter in an `fsync` that dropped one of its pages, and
    // the next mount would start redo past records that page needed. The
    // contribution goes into the fold first, so a failed sync still leaves
    // the core's number in the minimum the next publish encodes.
    if (Status s = Contribute(anchor); !s.ok()) return s;
    if (Status s = SyncForAnchor("pages"); !s.ok()) return s;

    auto encoded = EncodeLanding(anchor);
    if (!encoded.ok()) return encoded.status();
    if (Status s = SyncForAnchor("page 0"); !s.ok()) return s;

    (void)Landed(encoded.value(), /*tried=*/false);
    return Status::OK();
}

Status SuperBlockCheckpointAnchor::SyncForAnchor(const char* what) {
    Status s = store_.Sync();
    if (!s.ok() && log_ != nullptr && log_->enabled(LogLevel::kError)) {
        // The in-memory anchor may now claim more than the platter does. That
        // is the safe direction - the *previous* anchor is what is on disk,
        // and recovery replaying from an older redo start costs time, never
        // correctness (wal.md section 11) - but the caller is told, because
        // a checkpoint whose anchor did not land bought nothing.
        log_->Error("superblock", std::string("anchor sync of ") + what +
                                      " failed; on-disk anchor is still the previous one: " +
                                      s.message());
    }
    return s;
}

wal::RecycleOutcome SuperBlockCheckpointAnchor::Landed(const wal::CheckpointAnchorRecord& landing,
                                                      bool tried) {
    ++publishes_;

    // `D` moves only on a sync that returned OK, and only forward: two
    // publishes can finish in either order, and the image this one encoded
    // is on the platter now whichever landed last (the floor above).
    wal::Lsn seen = durable_redo_start_.load(std::memory_order_relaxed);
    bool advanced = false;
    while (landing.redo_start_lsn > seen) {
        if (durable_redo_start_.compare_exchange_weak(seen, landing.redo_start_lsn,
                                                      std::memory_order_acq_rel,
                                                      std::memory_order_relaxed)) {
            advanced = true;
            break;
        }
    }
    if (!advanced || !recycler_) return wal::RecycleOutcome::kNone;
    // The anchor advances `D` before it recycles, so a skip is retried only
    // when a later publish advances it again; the detach is cumulative and
    // covers what this one skipped (CZ order §8.4).
    const bool bounded =
        tried && recycle_skips_in_row_.load(std::memory_order_relaxed) >= kRecycleSkipBound;
    if (recycler_(landing.redo_start_lsn, tried && !bounded)) {
        recycle_skips_in_row_.store(0, std::memory_order_relaxed);
        return bounded ? wal::RecycleOutcome::kBlocked : wal::RecycleOutcome::kDone;
    }
    recycle_skips_in_row_.fetch_add(1, std::memory_order_relaxed);
    return wal::RecycleOutcome::kSkipped;
}

}  // namespace kds::server
