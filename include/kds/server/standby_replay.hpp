#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>

#include "kds/base/status.hpp"
#include "kds/server/superblock.hpp"
#include "kds/server/superblock_checkpoint_anchor.hpp"
#include "kds/storage/device_page_store.hpp"
#include "kds/wal/analysis.hpp"
#include "kds/wal/durability.hpp"
#include "kds/wal/log_device.hpp"
#include "kds/wal/log_scanner.hpp"
#include "kds/wal/redo.hpp"

// A standby's replay (HA-AA-001-S1): recovery's analysis and redo carried
// from one segment to the next, with no undo between, and the restart point
// published from what they carry. It knows devices and no files; the loop
// that feeds it an archive is `server/standby.hpp`.
//
// ---- What it may do -------------------------------------------------------
//
// It appends nothing: the log it replays is another instance's, whose next
// segment uses the LSNs an append here would take. So it undoes nothing and
// writes no checkpoint record, and between two segments its pages hold the
// writes of transactions not yet decided. **They may not be read**
// `[quiet-wrong]`: below the visibility floor such a write reads as committed
// (`docs/spec/txn.md`). Only a mount's recovery, which undoes, may open them.
//
// ---- The restart point ----------------------------------------------------
//
// Page 0's anchor, computed from the carried state and from no checkpoint
// pair of the log: a pair speaks for one core. Every page is written back and
// synced, then page 0 in one image with the transaction-id ceiling. **The
// redo start is the lowest of** `[quiet-wrong]`:
//
// - the last applied record: a scan starts at a record, never at a boundary;
// - the first record naming each undecided transaction, so the next analysis
//   finds every loser and its undo head;
// - the last mention of each pending leaf (space only);
// - the start of each assertion's last whole snapshot run, the base assertion
//   recovery folds onto. The entries below it are on the pages, `RedoPass`
//   having applied them;
// - **the heal term**: the begin record of the last run completed before the
//   newest one began. The primary logs a page whole on its first change after
//   a copy, and a run's publish copies every page dirtied below its begin
//   record before the next run begins (`Checkpointer::BoundedAnchorRecord`).
//   So the image of any page a later write here can tear is at or above it.
//   A primary whose publish failed breaks that, and a tear then refuses by
//   name (`RedoPass::CheckHealed`), as page 0's and a map page's always do.
//
// One thread drives an object. After any failure it is not used again: the
// next `Open` resumes from the restart point on the device.
namespace kds::server {

class StandbyReplay {
public:
    struct Progress {
        wal::Lsn applied_lsn = 0;     // the end of the last record applied
        std::uint64_t records = 0;    // applied by this object
        std::uint64_t mark_time_us = 0;  // the last CHECKPOINT_END's wall time
        std::uint64_t restart_points = 0;
    };

    // Over a laid-out or an earlier standby's data file, both of which hold a
    // page 0: none is created here. `device` must outlive the object.
    static StatusOr<std::unique_ptr<StandbyReplay>> Open(storage::PageDevice& device,
                                                         storage::FrameCapacity frames,
                                                         std::uint64_t segment_size);

    // Replays the local log from page 0's anchor to its end, which may lie
    // inside a segment. `Corruption` where it ends below the anchor's durable
    // point - a restore's stop, or an earlier restart point.
    Status Start(wal::LogDevice& log);

    // Whether `log` continues what is applied: from the first record of
    // `next_segment()` to its end, every segment whole and sealed. Changes
    // nothing. `Corruption` names the segment that is not.
    Status Check(wal::LogDevice& log) const { return CheckedEnd(log).status(); }

    // `Check`, and then the replay of what lies past the applied position. A
    // refusal by the check has applied nothing. The segments must be durable
    // already.
    Status Apply(wal::LogDevice& log);

    // The segment that continues the log: the one the applied position is in,
    // or the next where that one was sealed.
    std::uint64_t next_segment() const noexcept { return position_ / segment_size_; }

    // Whether a checkpoint run completed in the log since the last restart
    // point: the cadence a caller publishes at.
    bool restart_point_due() const noexcept { return restart_point_due_; }
    Status PublishRestartPoint();
    // The last one, which a promotion's mount starts from: the volume's own
    // archive lineage changes to `lineage` in the same image of page 0.
    Status PublishPromotionPoint(std::uint64_t lineage) {
        superblock_.SetLineageId(lineage);
        return PublishRestartPoint();
    }
    // The first segment the published restart point still needs. From the redo
    // start: a restore's layout states the segment at the format's own size.
    std::uint64_t first_needed_segment() const noexcept {
        return superblock_.wal_anchor(0).redo_start_lsn / segment_size_;
    }

    const Progress& progress() const noexcept { return progress_; }
    const SuperBlock& superblock() const noexcept { return superblock_; }

private:
    // Every segment is durable here before a record of it is applied, so the
    // gate waits for nothing; past the segments given it refuses.
    class Gate final : public wal::WalDurability {
    public:
        wal::Lsn durable_lsn() const noexcept override { return end_; }
        Status EnsureDurable(wal::Lsn lsn) override;
        void Raise(wal::Lsn end) noexcept { end_ = end; }

    private:
        wal::Lsn end_ = 0;
    };

    struct AssertionBase {
        wal::Lsn whole = 0;  // the last whole run's first record; 0: none
        wal::Lsn open = 0;   // an open run's first record; 0: none open
        std::uint16_t chunk_count = 0;
        std::uint16_t next_index = 0;
        std::uint32_t runs_since = 0;  // runs completed since its last snapshot
        bool dropped = false;
    };
    struct PendingLeaf {
        wal::Lsn mention = 0;
        std::uint32_t runs_since = 0;
    };

    StandbyReplay(std::unique_ptr<storage::DevicePageStore> store, const SuperBlock& superblock,
                  std::uint64_t segment_size);

    StatusOr<wal::Lsn> CheckedEnd(wal::LogDevice& log) const;
    Status Replay(wal::LogDevice& log, wal::Lsn from, wal::Lsn end);
    Status Track(const wal::DecodedRecord& record);
    void RunCompleted();
    wal::Lsn RedoStart() const;

    Gate gate_;
    std::unique_ptr<storage::DevicePageStore> store_;
    storage::DrainOnPressure drain_;  // recovery's mode, for the object's life
    SuperBlock superblock_;
    SuperBlockCheckpointAnchor anchor_;
    const std::uint64_t segment_size_;

    wal::AnalysisResult analysis_;
    wal::AnalysisFold fold_{analysis_};
    wal::RedoPass redo_;

    wal::Lsn position_ = 0;     // where the next record is read
    wal::Lsn last_record_ = 0;  // the last applied record's own LSN
    // The heal term and the two begin records it moves through.
    wal::Lsn heal_start_ = 0;
    wal::Lsn completed_begin_ = 0;
    wal::Lsn open_begin_ = 0;
    std::map<std::uint64_t, AssertionBase> assertions_;
    std::map<PageId, PendingLeaf> pending_;
    bool restart_point_due_ = false;
    Progress progress_;
};

}  // namespace kds::server
