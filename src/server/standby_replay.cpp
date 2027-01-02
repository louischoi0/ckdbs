#include "kds/server/standby_replay.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <span>
#include <string>
#include <utility>

#include "kds/catalog/well_known.hpp"
#include "kds/storage/page_header.hpp"
#include "kds/wal/payload.hpp"

namespace kds::server {

namespace {

// How many completed runs may pass without a word of an assertion or of a
// pending leaf before the restart point stops waiting for it. The records do
// not name the core that ran, and core 0 alone snapshots assertions.
//
// - An assertion whose drop is logged: two, so that one run began after the
//   drop's statement ended. A drop that failed after its record leaves an
//   assertion the next snapshot brings back.
// - Any other: twice round the most cores a volume has. One gone with no drop
//   record would otherwise hold the start for ever; one dropped from the term
//   wrongly finds no base at promotion and refuses its relation's writes.
// - A leaf: twice round the volume's cores; wrongly, its page leaks.
constexpr std::uint32_t kDroppedAssertionRuns = 2;
constexpr std::uint32_t kSilentAssertionRuns = 2 * kMaxCores;

}  // namespace

Status StandbyReplay::Gate::EnsureDurable(wal::Lsn lsn) {
    if (IsDurable(lsn)) return Status::OK();
    return Status::Corruption("standby: a page carries lsn " + std::to_string(lsn) +
                              ", past the applied log's end at " + std::to_string(end_));
}

StandbyReplay::StandbyReplay(std::unique_ptr<storage::DevicePageStore> store,
                             const SuperBlock& superblock, std::uint64_t segment_size)
    : store_(std::move(store)),
      drain_(*store_),
      superblock_(superblock),
      anchor_(superblock_, *store_),
      segment_size_(segment_size),
      redo_(*store_, /*assertion_pages=*/true) {
    store_->SetWalGate(&gate_);
}

StatusOr<std::unique_ptr<StandbyReplay>> StandbyReplay::Open(storage::PageDevice& device,
                                                             storage::FrameCapacity frames,
                                                             std::uint64_t segment_size) {
    // Page 0 before the store: `DevicePageStore::Open` makes a fresh volume of
    // an empty device, and a standby is never that.
    if (device.page_capacity() == 0) {
        return Status::NotFound("standby: the data file is empty; it was not laid out");
    }
    alignas(8) std::array<std::byte, kPageSize> page{};
    const std::span<std::byte, kPageSize> bytes(page);
    if (Status s = device.ReadPage(kSuperBlockPageId, bytes); !s.ok()) return s;
    if (Status s = storage::VerifyPageChecksum(bytes); !s.ok()) {
        return Status::Corruption("standby: page 0 is not a whole superblock (" + s.message() +
                                  "); no log describes it, so seed the standby again from a "
                                  "backup");
    }
    auto superblock = SuperBlock::Decode(bytes);
    if (!superblock.ok()) return superblock.status();
    if (superblock.value().wal_anchor(0).redo_start_lsn == 0) {
        return Status::InvalidArgument(
            "standby: page 0 names no redo start, so this volume was not laid out as a standby");
    }

    auto store = storage::DevicePageStore::Open(device, frames, kFirstUserPageId);
    if (!store.ok()) return store.status();
    store.value()->SetResidentLimit(kFirstUserPageId);
    if (Status s = store.value()->ApplyMountFloor(); !s.ok()) return s;
    return std::unique_ptr<StandbyReplay>(
        new StandbyReplay(std::move(store.value()), superblock.value(), segment_size));
}

Status StandbyReplay::Start(wal::LogDevice& log) {
    const WalAnchorFields anchor = superblock_.wal_anchor(0);
    // Until this scan meets two runs, the point the volume carries is the
    // heal term: whoever published it held it to the same rule.
    heal_start_ = anchor.redo_start_lsn;
    auto end = wal::ScanLogToEnd(log, /*core_id=*/0, anchor.redo_start_lsn);
    if (!end.ok()) return end.status();
    if (end.value().end_lsn < anchor.durable_lsn) {
        return Status::Corruption(
            "standby: the local log ends at lsn " + std::to_string(end.value().end_lsn) +
            ", short of lsn " + std::to_string(anchor.durable_lsn) +
            " its pages may already carry; seed the standby again from a backup");
    }
    return Replay(log, anchor.redo_start_lsn, end.value().end_lsn);
}

StatusOr<wal::Lsn> StandbyReplay::CheckedEnd(wal::LogDevice& log) const {
    const std::uint64_t first = next_segment();
    if (log.end_segment() <= first) {
        return Status::InvalidArgument("standby: the log given ends before segment " +
                                       std::to_string(first));
    }
    bool zero_tail = false;
    // From the segment's first record, not the applied position: a segment
    // the layout holds in part is replaced by its whole copy, and a restart
    // may read all of it.
    auto whole = wal::ScanLogToEnd(
        log, /*core_id=*/0, first * segment_size_ + wal::kSegmentHeaderSize,
        [&](std::uint64_t, std::uint64_t, std::span<const std::byte> past) -> Status {
            // Sealed with no room for a PAD: a tail too short for a record's
            // header, zeroed (`WalStream::Seal`).
            zero_tail = past.size() < wal::kRecordHeaderSize &&
                        std::all_of(past.begin(), past.end(),
                                    [](std::byte b) { return b == std::byte{0}; });
            return Status::OK();
        });
    if (!whole.ok()) return whole.status();
    const wal::ScanOutcome& scan = whole.value();
    if (scan.last_segment + 1 != log.end_segment() || !(scan.sealed || zero_tail) ||
        scan.end_lsn < position_) {
        return Status::Corruption(
            "standby: segment " + std::to_string(scan.last_segment) +
            " does not decode to its seal: its records end at lsn " +
            std::to_string(scan.end_lsn) +
            ", so it is damaged or was never sealed; nothing of it is applied");
    }
    return scan.end_lsn;
}

Status StandbyReplay::Apply(wal::LogDevice& log) {
    auto end = CheckedEnd(log);
    if (!end.ok()) return end.status();
    const wal::Lsn from =
        position_ % segment_size_ == 0 ? position_ + wal::kSegmentHeaderSize : position_;
    return Replay(log, from, end.value());
}

Status StandbyReplay::Replay(wal::LogDevice& log, wal::Lsn from, wal::Lsn end) {
    gate_.Raise(std::max(gate_.durable_lsn(), end));
    auto scan = wal::ScanLog(log, /*core_id=*/0, from,
                             [this](const wal::DecodedRecord& record) -> Status {
                                 if (Status s = fold_.Visit(record); !s.ok()) return s;
                                 if (Status s = Track(record); !s.ok()) return s;
                                 return redo_.Visit(record);
                             });
    if (!scan.ok()) return scan.status().WithContext("standby");
    if (scan.value().end_lsn != end) {
        return Status::IoError("standby: the log read twice ended at lsn " + std::to_string(end) +
                               " and then at " + std::to_string(scan.value().end_lsn));
    }
    if (Status s = redo_.CheckHealed(); !s.ok()) {
        return s.WithMessage(s.message() + "; seed the standby again from a backup");
    }
    // A tail with no room for a record belongs to a sealed segment.
    position_ = segment_size_ - end % segment_size_ < wal::kRecordHeaderSize
                    ? (end / segment_size_ + 1) * segment_size_
                    : end;
    return Status::OK();
}

Status StandbyReplay::Track(const wal::DecodedRecord& record) {
    const wal::Lsn lsn = record.header.lsn;
    last_record_ = lsn;
    progress_.applied_lsn = lsn + record.header.total_len;
    ++progress_.records;

    switch (record.type()) {
        case wal::RecordType::kCheckpointBegin: {
            // The run before this one has published by now (one run at a time,
            // its publish included), so its begin record bounds every image a
            // page changed from here on can need.
            if (completed_begin_ != 0) heal_start_ = completed_begin_;
            open_begin_ = lsn;
            auto begin = wal::DecodeCheckpointBegin(record.payload);
            if (!begin.ok()) return begin.status();
            for (const wal::CheckpointPendingLeaf& leaf : begin.value().pending_leaves) {
                pending_[leaf.page_id] = PendingLeaf{lsn, 0};
            }
            return Status::OK();
        }
        case wal::RecordType::kCheckpointEnd: {
            auto end = wal::DecodeCheckpointEnd(record.payload);
            if (!end.ok()) return end.status();
            if (end.value().wall_time_us != 0) progress_.mark_time_us = end.value().wall_time_us;
            // An end whose begin lies below a restart's scan says nothing.
            if (open_begin_ != 0) RunCompleted();
            return Status::OK();
        }
        case wal::RecordType::kBtreeUnlink:
            pending_[record.header.page_id] = PendingLeaf{lsn, 0};
            return Status::OK();
        case wal::RecordType::kAssertSnapshot: {
            // `RecoverAssertions`' own rule for a run: chunk 0 opens one, a
            // chunk out of its place discards it.
            auto snapshot = wal::DecodeAssertSnapshot(record.payload);
            if (!snapshot.ok()) return snapshot.status();
            const wal::AssertSnapshotPayload& fields = snapshot.value().fields;
            AssertionBase& base = assertions_[fields.assertion_id];
            base.runs_since = 0;
            base.dropped = false;
            if (fields.chunk_index == 0) {
                base.open = lsn;
                base.chunk_count = fields.chunk_count;
                base.next_index = 0;
            } else if (base.open == 0 || base.chunk_count != fields.chunk_count ||
                       base.next_index != fields.chunk_index) {
                base.open = 0;
                return Status::OK();
            }
            if (++base.next_index == base.chunk_count) {
                base.whole = base.open;
                base.open = 0;
            }
            return Status::OK();
        }
        case wal::RecordType::kAssertDrop: {
            auto drop = wal::DecodeAssertDrop(record.payload);
            if (!drop.ok()) return drop.status();
            if (auto it = assertions_.find(drop.value().assertion_id); it != assertions_.end()) {
                it->second.dropped = true;
                it->second.runs_since = 0;
            }
            return Status::OK();
        }
        default:
            return Status::OK();
    }
}

void StandbyReplay::RunCompleted() {
    completed_begin_ = std::exchange(open_begin_, 0);
    restart_point_due_ = true;
    std::erase_if(assertions_, [](auto& entry) {
        return ++entry.second.runs_since >
               (entry.second.dropped ? kDroppedAssertionRuns : kSilentAssertionRuns);
    });
    std::erase_if(pending_, [this](auto& entry) {
        return ++entry.second.runs_since > 2 * superblock_.core_count();
    });
}

wal::Lsn StandbyReplay::RedoStart() const {
    wal::Lsn start = std::min(last_record_, heal_start_);
    for (const auto& [id, txn] : analysis_.transactions) {
        // The bootstrap id never logs a commit, and no mount undoes it
        // (`mount_recovery.cpp`).
        if (id == catalog::kBootstrapXid || txn.outcome != wal::TxnOutcome::kLoser) continue;
        start = std::min(start, txn.first_lsn);
    }
    for (const auto& [id, base] : assertions_) {
        const wal::Lsn at = base.whole != 0 ? base.whole : base.open;
        if (at != 0) start = std::min(start, at);
    }
    for (const auto& [id, leaf] : pending_) start = std::min(start, leaf.mention);
    return start;
}

Status StandbyReplay::PublishRestartPoint() {
    if (last_record_ == 0) {
        return Status::InvalidArgument("standby: no record is applied, so there is no point to "
                                       "publish");
    }
    // In page 0's one image with the anchor: a mount raises the ceiling from
    // the ids its scan meets, and this point moves the scan past some.
    if (analysis_.max_txn_id >= superblock_.next_trx_id()) {
        if (Status s = superblock_.SetNextTrxId(analysis_.max_txn_id + 1); !s.ok()) return s;
    }
    const wal::Lsn start = RedoStart();
    wal::CheckpointAnchorRecord record;
    record.checkpoint_lsn = start;
    record.redo_start_lsn = start;
    record.durable_lsn = progress_.applied_lsn;
    record.segment_no = start / segment_size_;
    record.cores_bounded = true;  // every core's term is in `start` already
    if (Status s = anchor_.Publish(record); !s.ok()) return s;

    // Nothing below the start is read again: what was decided there is done.
    analysis_.dirty_pages.clear();
    analysis_.pending_leaves.clear();
    std::erase_if(analysis_.transactions, [start](const auto& entry) {
        return entry.second.decided_lsn != 0 && entry.second.decided_lsn < start;
    });
    restart_point_due_ = false;
    ++progress_.restart_points;
    return Status::OK();
}

}  // namespace kds::server
