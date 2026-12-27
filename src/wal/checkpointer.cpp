#include "kds/wal/checkpointer.hpp"

#include <algorithm>
#include <chrono>
#include <thread>
#include <string>
#include <utility>

#include "kds/base/contention.hpp"
#include "kds/sched/wait_state.hpp"
#include "kds/stats/checkpoint_log.hpp"
#include "kds/stats/commit_span.hpp"
#include "kds/wal/analysis.hpp"

namespace kds::wal {

Checkpointer::Checkpointer(WalManager& wal, CheckpointTarget& target, ActiveTransactions& txns,
                           CheckpointAnchor& anchor, CheckpointerConfig config)
    : wal_(wal), target_(target), txns_(txns), anchor_(anchor), config_(config) {}

Status Checkpointer::LogBegin(std::span<const CheckpointActiveTxn> active_txns,
                              std::span<const CheckpointDirtyPage> dirty_pages, bool* busy,
                              std::span<const CheckpointPendingLeaf> pending_leaves) {
    // **The dirty table is cut to what one record carries** (wal.md §11-1),
    // keeping the highest page id - the allocation floor analysis takes from
    // a recLSN-0 page, which no record names; the redo start and the
    // writeback stay the whole table's (`Start`). The bound is the largest
    // split's, not the ring (`WalManager::shared_record_payload_bytes`).
    std::vector<CheckpointDirtyPage> cut;
    const std::size_t budget = wal_.shared_record_payload_bytes();
    // **The pending leaves take at most half** (BTREE-AB-001 Q6 (a)): an
    // entry cut here is a page left allocated past a crash, which the volume
    // census counts and no answer reads; the dirty table keeps the rest.
    {
        const std::size_t half = budget / 2;
        const std::size_t room = half > kPendingLeafCountSize
                                     ? (half - kPendingLeafCountSize) / kPendingLeafEntrySize
                                     : 0;
        if (pending_leaves.size() > room) pending_leaves = pending_leaves.first(room);
    }
    const std::size_t fixed = CheckpointBeginSize(active_txns.size(), 0, pending_leaves.size());
    if (CheckpointBeginSize(active_txns.size(), dirty_pages.size(), pending_leaves.size()) >
            budget &&
        fixed + kDirtyEntrySize <= budget) {
        const std::size_t fits = (budget - fixed) / kDirtyEntrySize;
        cut.assign(dirty_pages.begin(), dirty_pages.begin() + fits);
        const auto highest = std::ranges::max_element(dirty_pages, {}, &CheckpointDirtyPage::page_id);
        if (highest - dirty_pages.begin() >= static_cast<std::ptrdiff_t>(fits)) {
            cut.back() = *highest;
        }
        dirty_pages = cut;
    }

    payload_scratch_.assign(
        CheckpointBeginSize(active_txns.size(), dirty_pages.size(), pending_leaves.size()),
        std::byte{0});
    auto encoded = EncodeCheckpointBegin(payload_scratch_, active_txns, dirty_pages, pending_leaves);
    if (!encoded.ok()) {
        return encoded.status();
    }

    const RecordSpec spec{RecordType::kCheckpointBegin, kNoTxnId, kInvalidPageId};
    const std::span<const std::byte> payload = std::span(payload_scratch_).first(encoded.value());
    auto lsn = busy != nullptr ? wal_.TryAppend(spec, payload, busy) : wal_.Append(spec, payload);
    if (!lsn.ok()) {
        return lsn.status();
    }
    if (busy != nullptr && *busy) return Status::OK();  // nothing appended
    begin_lsn_ = lsn.value();
    return Status::OK();
}

namespace {

// One chunk of a run: a range of `cabin.groups` and its payload bytes.
struct SnapshotChunk {
    std::size_t first = 0;  // into `cabin.groups`
    std::size_t end = 0;
    std::size_t bytes = kAssertSnapshotFixedSize;
};

// **The run is cut before anything is written**, because every chunk carries
// the count. That also puts both refusals ahead of the first record, so
// neither leaves a partial run in the log; an append that fails mid-run still
// can, and the reader discards it.
//
// Both refusals are `NotImplemented` (AZ-Q2): the bound is the snapshot
// format's - one record per group, a `u16` count - and a later release can
// widen it. `OutOfSpace` would say storage is full, which it is not.
StatusOr<std::vector<SnapshotChunk>> CutRun(const AssertionCabinSnapshot& cabin,
                                            std::size_t budget) {
    std::vector<SnapshotChunk> chunks(1);  // a cabin with no groups still gets one - see the header
    for (std::size_t at = 0; at < cabin.groups.size(); ++at) {
        const std::size_t cost = AssertSnapshotGroupBytes(cabin.groups[at].key.size());
        if (kAssertSnapshotFixedSize + cost > budget) {
            // One group too large for an entire record. Refused rather than
            // dropped: a base missing a group under-counts, and an admission
            // check built on it would admit a write that violates the
            // assertion.
            return Status::NotImplemented(
                "assertion snapshot: assertion " + std::to_string(cabin.assertion_id) +
                " has a group key of " + std::to_string(cabin.groups[at].key.size()) +
                " bytes, which no ASSERT_SNAPSHOT record can carry");
        }
        if (chunks.back().end > chunks.back().first && chunks.back().bytes + cost > budget) {
            chunks.push_back(SnapshotChunk{at, at, kAssertSnapshotFixedSize});
        }
        chunks.back().end = at + 1;
        chunks.back().bytes += cost;
    }
    if (chunks.size() > kMaxAssertSnapshotChunks) {
        // Refused for the same reason: the count could not say the run.
        return Status::NotImplemented("assertion snapshot: assertion " +
                                      std::to_string(cabin.assertion_id) + " needs " +
                                      std::to_string(chunks.size()) +
                                      " ASSERT_SNAPSHOT records, more than one run can count");
    }
    return chunks;
}

}  // namespace

Status AssertionSnapshotFits(const AssertionCabinSnapshot& cabin, std::size_t record_budget) {
    return CutRun(cabin, record_budget).status();
}

Status LogAssertionSnapshot(WalManager& wal, const AssertionCabinSnapshot& cabin) {
    // The chunk bound: what one record's payload may hold. A cabin's group count
    // is bounded by the data, so a cabin can need several records - a run, each
    // chunk naming its place in it (payload.hpp, AY-R7). The largest split's
    // bound, not the ring's: a ring-sized chunk on the shared stream
    // fail-stops the log (`shared_record_payload_bytes`, G17).
    auto cut = CutRun(cabin, wal.shared_record_payload_bytes());
    if (!cut.ok()) return cut.status();
    const std::vector<SnapshotChunk>& chunks = cut.value();

    std::vector<std::byte> scratch;
    for (std::size_t i = 0; i < chunks.size(); ++i) {
        std::vector<SnapshotGroupEntry> entries;  // views into the owned keys
        entries.reserve(chunks[i].end - chunks[i].first);
        for (std::size_t at = chunks[i].first; at < chunks[i].end; ++at) {
            const AssertionSnapshotGroup& group = cabin.groups[at];
            SnapshotGroupEntry entry;
            entry.group_id = group.group_id;
            entry.count = group.count;
            entry.sum = group.sum;
            entry.key = std::as_bytes(std::span<const char>(group.key.data(), group.key.size()));
            entries.push_back(entry);
        }

        scratch.assign(chunks[i].bytes, std::byte{0});
        AssertSnapshotPayload fields{};
        fields.assertion_id = cabin.assertion_id;
        fields.chunk_index = static_cast<std::uint16_t>(i);
        fields.chunk_count = static_cast<std::uint16_t>(chunks.size());
        auto encoded = EncodeAssertSnapshot(scratch, fields, entries);
        if (!encoded.ok()) {
            return encoded.status();
        }
        auto lsn = wal.Append({RecordType::kAssertSnapshot, kNoTxnId, kInvalidPageId, 0},
                              std::span(scratch).first(encoded.value()));
        if (!lsn.ok()) {
            return lsn.status();
        }
    }
    // After the run, in the same hold: the reservations the headers count for
    // a transaction not yet decided (CL-R1). A mount that finds the run its
    // base reads these next, and compensates each whose transaction is not a
    // winner.
    for (const AssertionPendingReservation& r : cabin.pending) {
        std::vector<std::byte> payload(kAssertRollbackFixedSize + r.key.size());
        AssertRollbackPayload fields{};
        fields.assertion_id = cabin.assertion_id;
        fields.delta = r.delta;
        fields.index = r.index;
        auto used = EncodeAssertRollback(
            payload, fields, std::as_bytes(std::span<const char>(r.key.data(), r.key.size())));
        if (!used.ok()) return used.status();
        RecordSpec spec{RecordType::kAssertPending, r.txn_id, r.page_id};
        spec.flags = r.departure ? kAssertRollbackFlagDeparture : 0;
        if (auto lsn = wal.Append(spec, std::span(payload).first(used.value())); !lsn.ok()) {
            return lsn.status();
        }
    }
    return Status::OK();
}

Status Checkpointer::LogAssertionSnapshots() {
    if (assertions_ == nullptr) {
        return Status::OK();  // no assertions on this core: no records, no cost
    }
    return assertions_->VisitSnapshots(
        wal_.shared_record_payload_bytes(),
        [this](const std::vector<AssertionCabinSnapshot>& cabins) -> Status {
            for (const AssertionCabinSnapshot& cabin : cabins) {
                if (Status s = LogAssertionSnapshot(wal_, cabin); !s.ok()) {
                    return s;
                }
            }
            return Status::OK();
        });
}

namespace {

// `span x done / total` with no overflow at any interval the file admits:
// where a paced run's line stands after `done` of `total` (WAL-AF-001-S3).
std::uint64_t PacedShare(std::uint64_t span, std::size_t done, std::size_t total) {
    return static_cast<std::uint64_t>(static_cast<unsigned __int128>(span) * done / total);
}

// **The steps' part of a paced run's spread** (goal run G1796950862829, the
// question WAL-AF-004 asks): the whole spread less the publish's tail, a
// `kPublishTailDivisor`th of it. WAL-AF-001-S3 gave the steps half when the
// publish wrote every dirty page; since S4 the publish writes what its anchor
// needs, which that run's cells read at `publish_pages` under a tenth of a
// run's pages, so half the spread was held for a part that had little to
// write and the snapshot's pages reached the device at twice the rate the
// spread asked for. The tail is a share and not a time because what the
// publish writes grows with the run's length: the pages logged below the
// begin record and dirtied since, and the pages created since.
constexpr std::uint64_t kPublishTailDivisor = 10;
constexpr std::uint64_t StepsSpan(std::uint64_t spread_ns) {
    return spread_ns - spread_ns / kPublishTailDivisor;
}

// `CheckpointTarget::CollectDirty`'s default: the whole table at once.
class WholeCollection final : public DirtyCollection {
public:
    WholeCollection(CheckpointTarget& target, DirtyCollectionFor use) : target_(target), use_(use) {}
    bool Advance() override {
        if (use_ == DirtyCollectionFor::kStart) {
            table_ = target_.DirtyTable();
        } else {
            for (const PageId id : target_.DirtyPages()) table_.push_back({id, kNoLsn});
        }
        return true;
    }
    std::vector<CheckpointDirtyPage>& Table() override { return table_; }

private:
    CheckpointTarget& target_;
    DirtyCollectionFor use_;
    std::vector<CheckpointDirtyPage> table_;
};

}  // namespace

std::unique_ptr<DirtyCollection> CheckpointTarget::CollectDirty(DirtyCollectionFor use) {
    return std::make_unique<WholeCollection>(*this, use);
}

namespace {

// `CheckpointTarget::StageWrite`'s default: written at the stage.
class WrittenAtOnce final : public CheckpointTarget::StagedPages {
public:
    explicit WrittenAtOnce(std::size_t wrote) noexcept : wrote_(wrote) {}
    bool Done() const override { return true; }
    StatusOr<std::size_t> Finish() override { return wrote_; }

private:
    std::size_t wrote_;
};

}  // namespace

StatusOr<std::shared_ptr<CheckpointTarget::StagedPages>> CheckpointTarget::StageWrite(
    std::span<const PageId> page_ids, Lsn* defer) {
    auto wrote = WritePages(page_ids, defer);
    if (!wrote.ok()) return wrote.status();
    return std::shared_ptr<StagedPages>(std::make_shared<WrittenAtOnce>(wrote.value()));
}

Status Checkpointer::Start() { return Start(nullptr); }

Status Checkpointer::Start(bool* busy) {
    if (busy != nullptr) *busy = false;
    if (in_progress_) {
        return Status::AlreadyExists("checkpointer: a checkpoint is already in progress");
    }
    const std::unique_ptr<DirtyCollection> collection = target_.CollectDirty(DirtyCollectionFor::kStart);
    {
        // The walk is the start's (`CheckpointPhase::kStart`): its own
        // occurrence, beside `BeginWith`'s, since one scope may not nest
        // another's timer.
        const CheckpointPhaseScope scope(&wal_.clock(), run_report_);
        const PhaseTimer timed(CheckpointPhase::kStart);
        while (!collection->Advance()) {
        }
    }
    return BeginWith(collection->Table(), busy);
}

Status Checkpointer::BeginWith(std::span<const CheckpointDirtyPage> dirty, bool* busy) {
    if (busy != nullptr) *busy = false;
    const CheckpointPhaseScope scope(&wal_.clock(), run_report_);
    const PhaseTimer timed(CheckpointPhase::kStart);

    // Both tables are snapshotted before the record is written, so what
    // BEGIN carries is what recovery's analysis phase will see. **No
    // suspension lies between the active transactions and the append**
    // (CZ-R3, DZ-R1): a tried append that answers busy appends nothing, and
    // the task collects both again. The dirty table may have been collected
    // across yields (DZ-S1): it is then each frame's as of its slot's visit,
    // which DO's §5a, re-read at DZ-S0, proves enough for the redo start.
    // The transactions may not be, so they are taken last: one this core
    // began during a yield of the walk is listed if it is still undecided
    // now.
    //
    // **The cores' bound first, before the pending leaves are listed**
    // (`superblock_checkpoint_anchor.hpp`'s bound section `[quiet-wrong]`).
    // Every term only rises, so an earlier read is a lower one; and a peer
    // that unlinks a leaf after the list is read has its record at or above
    // the term read here, so in range.
    const Lsn cores_bound =
        assertion_presence_ != nullptr ? anchor_.CoresBound(wal_.core_id()) : kNoLsn;
    const std::vector<CheckpointActiveTxn> active_txns = txns_.Snapshot();
    const std::vector<CheckpointPendingLeaf> pending =
        pending_leaves_ ? pending_leaves_() : std::vector<CheckpointPendingLeaf>{};

    if (Status s = LogBegin(active_txns, dirty, busy, pending); !s.ok()) {
        // BI-S1 counts it: the BEGIN ceiling refuses here, at the append.
        // Only a gated run's, like every other census field.
        if (run_report_ != nullptr) {
            CheckpointCensus::Of(wal_.core_id()).start_refused.fetch_add(1, std::memory_order_relaxed);
        }
        return s;
    }
    // Busy is not a refusal: not counted in `start_refused`.
    if (busy != nullptr && *busy) return Status::OK();

    // **Asked after the begin record's append**: a create this answer misses
    // logs its base above that record. While one is declared the landing
    // keeps the fold (census A1 (b)).
    pending_cores_bound_ = kNoLsn;
    if (assertion_presence_ != nullptr && !assertion_presence_->AnyDeclared()) {
        pending_cores_bound_ = cores_bound;
    }

    // AS6a's base, immediately after BEGIN: ahead of every ASSERT_* record that
    // will be folded onto it, and inside the checkpoint the anchor names, which
    // is what lets replay find it without scanning to the cabin's birth.
    // **Blocking, inside the directory latch's one hold** (CZ-Q16 (a),
    // `[quiet-wrong]`): a run is a base only whole and its pending list is
    // read only directly behind it, so a task that gave up part-way would
    // leave undecided reservations no mount compensates. The visit's whole
    // time is counted.
    {
        const sched::MonoTimeNs visit = wal_.clock().Now();
        const Status s = LogAssertionSnapshots();
        if (run_report_ != nullptr && assertions_ != nullptr) {
            run_report_->assertion_visit_ns += wal_.clock().Now() - visit;
        }
        if (!s.ok()) return s;
    }

    // Redo start: the oldest LSN any page in the snapshot still needs
    // replayed. Zero recLSNs are pages that are dirty but that no record
    // describes (created, never logged) - "nothing to replay", not "replay
    // from the head of the log", so they are skipped rather than min()ed
    // in. With no logged page in the snapshot, nothing before this
    // checkpoint matters and the redo start is the checkpoint itself.
    //
    // Pages dirtied after the record need no special handling: their
    // recLSNs are necessarily above begin_lsn_, which is itself an upper
    // bound on what this computes. **Not so between the snapshot and the
    // append at `cores > 1`** (CZ-S0's census): another core can dirty and
    // log a page there, below begin_lsn_ and absent from the snapshot. Two
    // things cover it - that core's own term in the landing, at or below a
    // record it has appended and not stamped (`CoresBound`; the fold, where
    // the landing is the fold); and the publish, which writes every page dirty with a recLSN below
    // the write cut before the anchor's page (WAL-AF-001-S4; every dirty page
    // under `publish_all`), and the landing is at or below the cut. Both rest on no core yielding between an append
    // and its stamp.
    // §11-3's rule lives in RedoStartFrom (wal/analysis.hpp), shared with
    // recovery's analysis phase, which recomputes the same number backward
    // from the table it rebuilds. Two copies of "skip a recLSN of 0" is two
    // chances to lose the skip, and losing it drags the redo start to zero
    // and replays the whole stream.
    pending_redo_start_ = RedoStartFrom(begin_lsn_, dirty);
    pending_pages_.clear();
    pending_pages_.reserve(dirty.size());
    // **A page whose first unlanded change is young is left** (wal.md §11
    // item 2) `[quiet-wrong]`: written now, a page that keeps changing would
    // go out every run and owe a full image after each. The cut is the lowest
    // recLSN left, never the budget's own point, so the landing it bounds is a
    // record's first byte; a page the snapshot missed that lies below it is
    // the publish's, as one below the begin record was.
    write_cut_ = begin_lsn_;
    for (const CheckpointDirtyPage& page : dirty) {
        if (leave_bytes_ != 0 && page.rec_lsn != kNoLsn &&
            page.rec_lsn + leave_bytes_ >= begin_lsn_) {
            write_cut_ = std::min(write_cut_, page.rec_lsn);
        } else {
            pending_pages_.push_back(page.page_id);
        }
    }

    next_page_ = 0;
    in_progress_ = true;
    ++stats_.started;
    if (run_report_ != nullptr) run_report_->dirty_at_start = dirty.size();
    if (log_ != nullptr && log_->enabled(LogLevel::kDebug)) {
        log_->Debug("checkpoint", "started: begin_lsn=" + std::to_string(begin_lsn_) +
                                      " dirty_pages=" + std::to_string(dirty.size()) +
                                      " active_txns=" + std::to_string(active_txns.size()) +
                                      " redo_start=" + std::to_string(pending_redo_start_));
    }
    return Status::OK();
}

StatusOr<bool> Checkpointer::Step() {
    if (!in_progress_) {
        return Status::OutOfRange("checkpointer: no checkpoint in progress");
    }
    ++stats_.steps;
    if (run_report_ != nullptr) ++run_report_->steps;
    if (next_page_ >= pending_pages_.size()) {
        return true;
    }
    const CheckpointPhaseScope scope(&wal_.clock(), run_report_);

    const std::size_t batch =
        std::min(config_.pages_per_step, pending_pages_.size() - next_page_);
    const std::span<const PageId> pages(pending_pages_.data() + next_page_, batch);
    Status flushed;
    {
        // BI-Q9 (ii)'s quantities: the step's whole hold, and its page writes
        // summed, each maxed over the run.
        const sched::MonoTimeNs step_start = wal_.clock().Now();
        const std::size_t write = static_cast<std::size_t>(CheckpointPhase::kPageWrite);
        const std::uint64_t writes_before = run_report_ != nullptr ? run_report_->sum_ns[write] : 0;
        flushed = target_.FlushPages(pages);
        if (flushed.ok()) Contention::Add(Tally::kCheckpointPagesWritten, pages.size());
        if (run_report_ != nullptr) {
            const std::uint64_t held = wal_.clock().Now() - step_start;
            run_report_->step_max_ns = std::max(run_report_->step_max_ns, held);
            run_report_->step_page_write_max_ns = std::max(
                run_report_->step_page_write_max_ns, run_report_->sum_ns[write] - writes_before);
        }
    }
    if (Status s = std::move(flushed); !s.ok()) {
        // The cursor does not move: these pages are still the
        // checkpoint's responsibility, and the next Step() retries them.
        LogStepFailure(batch, s);
        return s;
    }
    next_page_ += batch;
    stats_.pages_flushed += batch;
    if (run_report_ != nullptr) run_report_->pages += batch;
    if (log_ != nullptr && log_->enabled(LogLevel::kTrace)) {
        log_->Trace("checkpoint", "flushed " + std::to_string(batch) + " page(s), " +
                                      std::to_string(pending_pages_.size() - next_page_) +
                                      " remaining");
    }
    return next_page_ >= pending_pages_.size();
}

void Checkpointer::LogStepFailure(std::size_t batch, const Status& s) const {
    // Logged because the retry makes this survivable and therefore silent -
    // a checkpoint that fails every step forever looks exactly like one that
    // is merely slow.
    if (log_ != nullptr && log_->enabled(LogLevel::kError)) {
        log_->Error("checkpoint", "flush of " + std::to_string(batch) + " page(s) failed at offset " +
                                      std::to_string(next_page_) + ", will retry: " + s.message());
    }
}

StatusOr<Lsn> Checkpointer::AppendEnd(bool* busy) {
    if (busy != nullptr) *busy = false;
    if (!in_progress_) {
        return Status::OutOfRange("checkpointer: no checkpoint in progress");
    }
    if (next_page_ < pending_pages_.size()) {
        // wal.md section 8-3: CHECKPOINT_END is written only once every
        // page in the table has been flushed. Writing it now would leave
        // an anchor recovery trusts pointing past pages that are not on
        // disk.
        return Status::OutOfRange(
            "checkpointer: " + std::to_string(pending_pages_.size() - next_page_) +
            " pages of the checkpoint's dirty table are still unflushed");
    }
    const CheckpointPhaseScope scope(&wal_.clock(), run_report_);
    payload_scratch_.assign(kCheckpointEndPayloadSize, std::byte{0});
    // Read here, after this run's CHECKPOINT_BEGIN was appended and before
    // its end is: every record below the begin was appended before this
    // read, which is what lets a time resolve to the begin (ED-S0, B14a).
    const std::uint64_t now_us =
        config_.wall_time_us != nullptr
            ? config_.wall_time_us()
            : static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::microseconds>(
                                             std::chrono::system_clock::now().time_since_epoch())
                                             .count());
    const CheckpointEndPayload fields{pending_redo_start_, now_us};
    auto encoded = EncodeCheckpointEnd(payload_scratch_, fields);
    if (!encoded.ok()) {
        return encoded.status();
    }
    const RecordSpec spec{RecordType::kCheckpointEnd, kNoTxnId, kInvalidPageId};
    const std::span<const std::byte> payload = std::span(payload_scratch_).first(encoded.value());
    return busy != nullptr ? wal_.TryAppend(spec, payload, busy) : wal_.Append(spec, payload);
}

Status Checkpointer::Complete() {
    auto end_lsn = AppendEnd();
    if (!end_lsn.ok()) return end_lsn.status();

    // The end record has to be on disk before anything points at it: an
    // anchor naming a redo start that a crash then erases is worse than no
    // checkpoint at all, because recovery would skip records it still
    // needs.
    {
        const CheckpointPhaseScope scope(&wal_.clock(), run_report_);
        const PhaseTimer timed(CheckpointPhase::kEndWait);
        if (Status s = wal_.EnsureDurable(end_lsn.value()); !s.ok()) {
            return s;
        }
    }
    return PublishAnchor();
}

CheckpointAnchorRecord Checkpointer::AnchorRecord() const {
    return CheckpointAnchorRecord{wal_.core_id(), begin_lsn_, pending_redo_start_,
                                  wal_.durable_lsn(), pending_redo_start_ / wal_.segment_size()};
}

CheckpointAnchorRecord Checkpointer::BoundedAnchorRecord() const {
    CheckpointAnchorRecord anchor = AnchorRecord();
    if (pending_cores_bound_ == kNoLsn) return anchor;
    // **The write cut is the page term** (`[quiet-wrong]`), not the
    // snapshot's oldest recLSN: the publish before this wrote every dirty
    // page whose recLSN is below it, or that has none, and synced them, so
    // the device lacks no stamped change logged below it. It is the begin
    // record, or the lowest recLSN of the pages the run left. A change another
    // core logged below it and had not stamped is above that core's
    // `max(B_c, W_c)`, the other term. A torn page heals: the first change
    // after a page's last copy logs its image, and one logged below the cut
    // left a recLSN below it, so the publish copied the page again;
    // the image a later write can need is therefore at or above it. A
    // synchronous publish does not run this class's publish and keeps
    // `AnchorRecord`.
    anchor.redo_start_lsn = std::min(write_cut_, pending_cores_bound_);
    anchor.segment_no = anchor.redo_start_lsn / wal_.segment_size();
    anchor.cores_bounded = true;
    return anchor;
}

Status Checkpointer::PublishAnchor() {
    const CheckpointPhaseScope scope(&wal_.clock(), run_report_);
    const CheckpointAnchorRecord anchor = AnchorRecord();
    if (Status s = anchor_.Publish(anchor); !s.ok()) {
        // The end record is durable but nothing points at it: recovery
        // will replay from the previous anchor, which is correct and
        // slower. Worth an Error - the checkpoint bought nothing.
        if (log_ != nullptr && log_->enabled(LogLevel::kError)) {
            log_->Error("checkpoint", "anchor publish failed after a durable CHECKPOINT_END: " +
                                          s.message());
        }
        return s;
    }
    Published(anchor);
    return Status::OK();
}

void Checkpointer::Published(const CheckpointAnchorRecord& anchor) {
    if (log_ != nullptr && log_->enabled(LogLevel::kInfo)) {
        log_->Info("checkpoint", "anchor published: core=" + std::to_string(anchor.core_id) +
                                     " checkpoint_lsn=" + std::to_string(anchor.checkpoint_lsn) +
                                     " redo_start=" + std::to_string(anchor.redo_start_lsn) +
                                     " durable_lsn=" + std::to_string(anchor.durable_lsn) +
                                     " segment=" + std::to_string(anchor.segment_no) +
                                     // R8: which term bound the start - the run's begin
                                     // record, the oldest page it left, or a core's
                                     // transaction term (WAL-AI-001).
                                     (anchor.cores_bounded
                                          ? (anchor.redo_start_lsn < write_cut_ ? " bound=cores"
                                             : write_cut_ < begin_lsn_          ? " bound=left"
                                                                                : " bound=begin")
                                          : " bound=fold"));
    }
    redo_start_lsn_ = anchor.redo_start_lsn;
    last_checkpoint_lsn_ = begin_lsn_;
    in_progress_ = false;
    pending_pages_.clear();
    next_page_ = 0;
    ++stats_.completed;
}

Status Checkpointer::RunToCompletion() {
    // **A checkpoint a failed step or completion left running is resumed, not
    // refused** (BC-S4): `Start` refuses a nested one, so one transient
    // writeback error would otherwise wedge the checkpointer - the anchor
    // stops moving and nothing is recycled again. The resumed run keeps its snapshot, whose
    // redo start was valid when taken and stays so; a `Complete` that failed
    // after appending its `CHECKPOINT_END` appends a second one, which no
    // reader consumes.
    if (!in_progress_) {
        leave_bytes_ = 0;  // its publish is the whole store's
        if (Status s = Start(); !s.ok()) {
            return s;
        }
    }
    while (true) {
        auto done = Step();
        if (!done.ok()) {
            return done.status();
        }
        if (done.value()) {
            break;
        }
    }
    return Complete();
}

Status Checkpointer::RunGated(CheckpointGate* gate, std::uint32_t core_id) {
    // A run task of this checkpointer is queued or parked: a synchronous run
    // now would finish its snapshot under it. Shutdown abandons the task
    // first (BI-R4); any other caller skips, as at a held gate.
    if (task_in_flight_) {
        LogSkip(core_id);
        return Status::OK();
    }
    const CheckpointGate::Hold run(gate);
    if (!run.entered()) {
        LogSkip(core_id);
        return Status::OK();
    }
    CheckpointRunReport report;
    // The two amounts as this run finds them (WAL-AH-001-Q7). A synchronous
    // run sets no mark, so it moves neither.
    if (gate != nullptr) {
        const Lsn appended = wal_.appended_lsn();
        report.log_since_newest_mark = gate->LogSinceNewestMark(appended);
        report.log_since_oldest_mark = gate->LogSinceOldestMark(appended);
    }
    BeginRun(core_id, report);
    const Status ran = RunToCompletion();
    EndRun(core_id, ran);
    return ran;
}

void Checkpointer::SubmitRun(sched::Scheduler& scheduler, CheckpointGate* gate,
                             std::uint32_t core_id) {
    // A tick during a run submits nothing; `SubmitEvery` already coalesces
    // the periods a run outlasts.
    if (task_in_flight_) return;
    SubmitTask(scheduler, gate, core_id, /*by_volume=*/false);
}

void Checkpointer::SubmitTask(sched::Scheduler& scheduler, CheckpointGate* gate,
                              std::uint32_t core_id, bool by_volume) {
    task_in_flight_ = true;
    scheduler.Submit(sched::MakeCoroTask(sched::SchedulingGroup::kSystem,
                                         RunTask(gate, core_id, task_generation_, by_volume)));
}

void Checkpointer::SubmitRunIfLogDue(sched::Scheduler& scheduler, CheckpointGate* gate,
                                     std::uint32_t core_id) {
    // The same task as the clock's, so one run of this checkpointer is in
    // flight at a time; the gate answers the turn and the threshold again
    // under its hold.
    if (task_in_flight_ || gate == nullptr || !gate->VolumeDue(wal_.appended_lsn())) return;
    SubmitTask(scheduler, gate, core_id, /*by_volume=*/true);
}

sched::Coro Checkpointer::RunTask(CheckpointGate* gate, std::uint32_t core_id,
                                  std::uint64_t generation, bool by_volume) {
    // Abandoned before its first poll (BI-R4): nothing of this checkpointer
    // is its own any more.
    if (generation != task_generation_) co_return Status::OK();
    task_core_ = core_id;
    // **What else the log took during this run** (WAL-AG-001, the review's
    // B1): read at the entry, after the begin call and against the end
    // record, so a write that lands inside the run - which the mark, read
    // after the publish, would absorb - still raises the gate's data floor.
    const Lsn entry_appended = wal_.appended_lsn();
    Lsn after_begin = entry_appended;
    bool wrote_inside = false;
    // Read before the entry: the two amounts the run was asked on
    // (WAL-AH-001-Q7), which its own mark moves at the publish.
    const std::uint64_t since_newest =
        gate != nullptr ? gate->LogSinceNewestMark(entry_appended) : 0;
    const std::uint64_t since_oldest =
        gate != nullptr ? gate->LogSinceOldestMark(entry_appended) : 0;
    task_hold_.emplace(gate, core_id, wal_.clock().Now(), entry_appended, by_volume);
    if (!task_hold_->entered()) {
        const bool idle = task_hold_->idle();
        task_hold_.reset();
        task_in_flight_ = false;
        LogSkip(core_id, idle);
        co_return Status::OK();
    }
    task_report_ = CheckpointRunReport{};
    task_report_.by_volume = by_volume;
    task_report_.log_since_newest_mark = since_newest;
    task_report_.log_since_oldest_mark = since_oldest;
    BeginRun(core_id, task_report_);
    // The setting that writes every page leaves none.
    leave_bytes_ = gate != nullptr && !config_.publish_all ? gate->LeaveBytes(entry_appended) : 0;

    // **One synchronous call per poll** (BI-R1): `Start`, each `Step`, and
    // `Complete`, a yield after each. A failed one ends the task with the
    // run left in progress; the next tick's task resumes it.
    //
    // **The begin record is tried** (CZ-S3, C1b): on a roll already begun
    // the task parks before it collects anything; a roll that begins during
    // the sliced walk (DZ-S1) is met by the tried append, which appends
    // nothing, and the task collects both tables again after the park
    // (CZ-R3). Each busy answer, the roll flag's included, counts against
    // `kLatchTries`.
    if (!in_progress_) {
        CheckpointRunReport::LatchSite& site = Site(CheckpointLatchSite::kBegin);
        for (int answers = 0;; ++answers) {
            bool busy = false;
            if (answers < kLatchTries) {
                busy = wal_.rolling();
                if (!busy) {
                    // **The table in slices, a yield between** (DZ-S1); the
                    // transactions and the tried append in the one call after
                    // it (`BeginWith`). A busy answer collects both again.
                    const std::unique_ptr<DirtyCollection> collection =
                        target_.CollectDirty(DirtyCollectionFor::kStart);
                    if (!(co_await CollectSliced(*collection, generation, /*start=*/true)).ok()) {
                        co_return Status::OK();
                    }
                    if (Status s = BeginWith(collection->Table(), &busy); !s.ok()) {
                        co_return FinishTask(core_id, generation, s);
                    }
                }
            } else {
                ++site.bound;
                const sched::MonoTimeNs blocked = wal_.clock().Now();
                const Status s = Start();
                site.blocking_ns += wal_.clock().Now() - blocked;
                if (!s.ok()) co_return FinishTask(core_id, generation, s);
            }
            if (!busy) break;
            ++site.busy;
            // The sixteenth busy answer is the last: the blocking entry next,
            // with no park before it (§8.8 item 6).
            if (site.busy >= static_cast<std::uint64_t>(kLatchTries)) continue;
            if (Status s = co_await ParkOnBusy(CheckpointLatchSite::kBegin, kNoLsn, generation); !s.ok()) {
                co_return FinishTask(core_id, generation, s);
            }
            if (generation != task_generation_) co_return Status::OK();
        }
        // Read in the call that appended the begin record and its assertion
        // snapshots, before any yield: a writer on another thread between
        // the two is missed, a window of one call, never the run's length.
        after_begin = wal_.appended_lsn();
        wrote_inside = begin_lsn_ > entry_appended;
        co_await sched::Yield{};
        if (generation != task_generation_) co_return Status::OK();
    }
    // **One park for the whole snapshot first** (BI-S5): every recLSN in it
    // is ahead of `CHECKPOINT_BEGIN`, so once the log is durable through
    // that record a step defers only for a page changed since - where a park per step cost each of a run's steps a
    // reactor iteration, and under load an iteration is a statement long.
    if (!wal_.IsDurable(begin_lsn_)) ++task_report_.gate_parks;
    if (Status s = co_await ParkOnLog(begin_lsn_, core_id, generation); !s.ok()) {
        co_return FinishTask(core_id, generation, s);
    }
    if (generation != task_generation_) co_return Status::OK();
    // **The page writes against the clock** (WAL-AF-001-S3). With a spread
    // set, the steps are held to a line from here to `StepsSpan` of it - nine
    // tenths - and the publish's batches to the rest: after each, a park until the clock
    // reads the share of the span its progress stands for. The line is of
    // progress, never a gap between two writes, so a step or a log park that
    // ran long is caught up by the parks after it being shorter or none. A
    // resumed run paces what it has left.
    const sched::MonoTimeNs paced_from = wal_.clock().Now();
    const std::size_t paced_first = next_page_;
    // **Every wait is a park** (BI-R2). A step that needs the log further
    // hands back the LSN instead of waiting (BI-Q4 (a)); the task asks the
    // writer for the sync and parks, counted into the writer's kick
    // (BI-Q6-R), and runs the step again, inline after `kGateParks` parks.
    // **A step waits for no data-file sync** (BI-Q13): the publish's sync of
    // its collection follows every step's writes and precedes the anchor's
    // page, which is the order the anchor needs, and a sync per step cost
    // each step a park. A step asks for a backlog sync and goes on
    // (WAL-AF-001-S2). The reactor polls everything else meanwhile.
    // **And every write is off the reactor** (DZ-S2): a step's batch is
    // staged here and written by the data-sync thread while the task parks.
    // **A backlog request by pages written** (WAL-AF-003-S1): the steps and
    // the paced publish batches count what they wrote since the last request
    // and ask when the count reaches `backlog_pages` (Q1 (a), Q6 (a)).
    std::size_t backlog_owed = 0;
    const auto ask_backlog = [this, &backlog_owed] {
        backlog_owed = 0;
        target_.RequestBacklogSync();
    };
    const auto owe_backlog = [this, &backlog_owed, &ask_backlog](std::size_t wrote) {
        backlog_owed += wrote;
        if (wrote > 0 && backlog_owed >= config_.backlog_pages) ask_backlog();
    };
    int parks = 0;
    while (next_page_ < pending_pages_.size()) {
        ++stats_.steps;
        ++task_report_.steps;
        const std::size_t batch =
            std::min(config_.pages_per_step, pending_pages_.size() - next_page_);
        const std::span<const PageId> pages(pending_pages_.data() + next_page_, batch);
        Lsn deferred = kNoLsn;
        std::size_t wrote = 0;
        const Status written = co_await WriteOffReactor(
            pages, parks < kGateParks ? &deferred : nullptr, &wrote, generation);
        if (generation != task_generation_) co_return Status::OK();
        if (!written.ok()) {
            LogStepFailure(batch, written);
            co_return FinishTask(core_id, generation, written);
        }
        if (wrote > 0) {
            Contention::Add(Tally::kCheckpointPagesWritten, wrote);
            // Asked for and not waited on (BI-Q13): the data-sync thread
            // keeps the unsynced backlog near `backlog_pages`, so a
            // synchronous sync landing mid-run - a carve's page 0, the
            // reclaimer's maps - does not inherit a run's worth of
            // writeback; only the publish parks.
            // **A backlog request, not a ticket** (WAL-AF-001-S2): a data
            // sync that completes nothing durable, and that a durable
            // request arriving beside it is served ahead of.
            owe_backlog(wrote);
        }
        if (deferred != kNoLsn) {
            // A page_lsn at or past the append point names no record, and no
            // sync satisfies a park on it: the next step's inline gate
            // refuses it, as before, rather than the task parking for good on
            // the instance's gate.
            if (deferred >= wal_.appended_lsn()) {
                parks = kGateParks;
                continue;
            }
            ++parks;
            ++task_report_.gate_parks;
            if (Status s = co_await ParkOnLog(deferred, core_id, generation); !s.ok()) {
                co_return FinishTask(core_id, generation, s);
            }
            if (generation != task_generation_) co_return Status::OK();
            continue;
        }
        // The pages before a deferred run were written and the next stage
        // skips them; the cursor moves only past a whole batch.
        next_page_ += batch;
        stats_.pages_flushed += batch;
        task_report_.pages += batch;
        parks = 0;
        if (config_.spread_ns != 0 && next_page_ < pending_pages_.size()) {
            const sched::MonoTimeNs due =
                paced_from + PacedShare(StepsSpan(config_.spread_ns), next_page_ - paced_first,
                                        pending_pages_.size() - paced_first);
            if (Status s = co_await ParkPaced(due, generation); !s.ok()) {
                co_return FinishTask(core_id, generation, s);
            }
            if (generation != task_generation_) co_return Status::OK();
        }
        co_await sched::Yield{};
        if (generation != task_generation_) co_return Status::OK();
    }
    // What the steps wrote and did not ask about is asked about once here
    // (WAL-AF-003-R4), so the steps' remainder is not left unasked for the
    // publish's sync.
    if (backlog_owed > 0) ask_backlog();

    // `CHECKPOINT_END`, durable before anything points at it. **Tried**
    // (CZ-S3, C1b): no snapshot is behind it, so a busy answer parks and
    // appends again, to `kLatchTries` answers and then the blocking append.
    Lsn end_lsn = kNoLsn;
    {
        CheckpointRunReport::LatchSite& site = Site(CheckpointLatchSite::kEnd);
        for (int answers = 0;; ++answers) {
            bool busy = false;
            StatusOr<Lsn> appended = kNoLsn;
            if (answers < kLatchTries) {
                appended = AppendEnd(&busy);
            } else {
                ++site.bound;
                const sched::MonoTimeNs blocked = wal_.clock().Now();
                appended = AppendEnd();
                site.blocking_ns += wal_.clock().Now() - blocked;
            }
            if (!appended.ok()) co_return FinishTask(core_id, generation, appended.status());
            if (!busy) {
                end_lsn = appended.value();
                break;
            }
            ++site.busy;
            // The sixteenth busy answer is the last: the blocking entry next,
            // with no park before it (§8.8 item 6).
            if (site.busy >= static_cast<std::uint64_t>(kLatchTries)) continue;
            if (Status s = co_await ParkOnBusy(CheckpointLatchSite::kEnd, kNoLsn, generation); !s.ok()) {
                co_return FinishTask(core_id, generation, s);
            }
            if (generation != task_generation_) co_return Status::OK();
        }
    }
    wrote_inside = wrote_inside || end_lsn > after_begin;
    if (!wal_.IsDurable(end_lsn)) ++task_report_.end_parks;
    if (Status s = co_await ParkOnLog(end_lsn, core_id, generation); !s.ok()) {
        co_return FinishTask(core_id, generation, s);
    }
    if (generation != task_generation_) co_return Status::OK();

    // **The publish, paced** (BI-Q5 (a)). The pages dirty now that the anchor
    // needs (WAL-AF-001-S4, below), written in a
    // step's batches with a yield between, then the maps after all of them
    // (BI-Q12), then one parked sync. Only then is the anchor encoded and its
    // page written and synced, so the anchor reaches the device after every
    // page it stands for - a snapshot page another core's writeback carried,
    // which no step of this run synced, among them.
    // The maps go in two halves with a park between (`page.md` section 5,
    // the map write order), owed only when a headerless map changed.
    // The collection in slices, a yield between (DZ-S1): DZ-S0 measured it
    // whole at about 10 ms on the reactor at 1 Mi dirty frames.
    const std::unique_ptr<DirtyCollection> collection =
        target_.CollectDirty(DirtyCollectionFor::kPublish);
    if (!(co_await CollectSliced(*collection, generation, /*start=*/false)).ok()) co_return Status::OK();
    // **What the anchor needs, and no more** (WAL-AF-001-S4, Q10 (b)
    // `[quiet-wrong]`). The anchor's redo start is at most the
    // run's write cut (`begin_lsn_`, or below it where the run left pages),
    // and a frame's recLSN is the minimum LSN stamped on it that no landed
    // copy holds (`DevicePageStore::StampPageLsn`), so a page whose recLSN is
    // at or above the cut lacks nothing on the device that redo from this
    // anchor does not replay. Written still: a page with no recLSN - one no
    // record describes, which the maps written next may name - and every
    // page below the cut, the one another core logged below it and
    // dirtied after the snapshot passed (CZ-S0) among them. That last rests
    // on what the whole publish rested on: no core yields between a
    // record's append and its page's stamp (`wal/stamp_audit.hpp`).
    // **And a page that never landed since it was created reads no recLSN
    // here** (`DevicePageStore::Frame::never_landed`): `PAGE_INIT` is the
    // one record that stamps nothing, so a page created while this run's
    // start walked - below the begin record and outside the snapshot - and
    // stamped since would read at or above the begin record with its
    // creation on no device (the review's B1). The store's publish table
    // answers 0 for it.
    std::vector<PageId> dirty;
    {
        const std::vector<CheckpointDirtyPage>& collected = collection->Table();
        dirty.reserve(collected.size());
        for (const CheckpointDirtyPage& page : collected) {
            if (config_.publish_all || page.rec_lsn == kNoLsn || page.rec_lsn < write_cut_) {
                dirty.push_back(page.page_id);
            }
        }
        task_report_.publish_left += collected.size() - dirty.size();
        task_report_.publish_pages += dirty.size();
    }
    std::vector<PageId> batch;
    batch.reserve(config_.pages_per_step);
    // **The batches on the rest of the line** (WAL-AF-001-S3): from the
    // collection to the spread's end, or with no park when the steps ran
    // past it. A paced batch counts toward a backlog request as a step does
    // (WAL-AF-003-Q6 (a)), so the publish's `fsync` is left under
    // `backlog_pages` unasked and not the whole collection.
    const sched::MonoTimeNs publish_from = wal_.clock().Now();
    const sched::MonoTimeNs publish_by = paced_from + config_.spread_ns;
    const bool publish_paced = config_.spread_ns != 0 && publish_from < publish_by;
    for (std::size_t at = 0; at < dirty.size(); at += config_.pages_per_step) {
        const std::size_t end = std::min(dirty.size(), at + config_.pages_per_step);
        batch.assign(dirty.begin() + static_cast<std::ptrdiff_t>(at),
                     dirty.begin() + static_cast<std::ptrdiff_t>(end));
        std::size_t wrote = 0;
        if (Status s = co_await WriteForPublish(batch, core_id, generation, &wrote); !s.ok()) {
            co_return FinishTask(core_id, generation, s);
        }
        if (generation != task_generation_) co_return Status::OK();
        if (publish_paced && end < dirty.size()) {
            owe_backlog(wrote);
            const sched::MonoTimeNs due =
                publish_from + PacedShare(publish_by - publish_from, end, dirty.size());
            if (Status s = co_await ParkPaced(due, generation); !s.ok()) {
                co_return FinishTask(core_id, generation, s);
            }
            if (generation != task_generation_) co_return Status::OK();
        }
        co_await sched::Yield{};
        if (generation != task_generation_) co_return Status::OK();
    }
    // **Each half tried** (DZ-Q6 (a)): a busy map write barrier is a
    // blocking flush holding it across a data-file `fsync`, which the task
    // parks out instead of waiting on its reactor, to `kLatchTries` busy
    // answers a half and then the blocking call.
    std::uint64_t map_ticket = 0;
    if (Status s = co_await TryMapHalf(
            [this](bool* busy) { return target_.WriteHeaderlessMaps(busy); }, &map_ticket, generation);
        !s.ok()) {
        co_return FinishTask(core_id, generation, s);
    }
    if (generation != task_generation_) co_return Status::OK();
    if (Status s = co_await ParkOnDataSyncTicket(map_ticket, generation); !s.ok()) {
        co_return FinishTask(core_id, generation, s);
    }
    if (generation != task_generation_) co_return Status::OK();
    if (Status s = co_await TryMapHalf(
            [this](bool* busy) -> StatusOr<std::uint64_t> {
                if (Status w = target_.WriteFreeMaps(busy); !w.ok()) return w;
                return std::uint64_t{0};
            },
            nullptr, generation);
        !s.ok()) {
        co_return FinishTask(core_id, generation, s);
    }
    if (generation != task_generation_) co_return Status::OK();
    if (Status s = co_await ParkOnDataSync(generation); !s.ok()) {
        co_return FinishTask(core_id, generation, s);
    }
    if (generation != task_generation_) co_return Status::OK();

    // The one landing the cores' bound reaches (WAL-AI-001, census A3 (a)):
    // a synchronous publish keeps the fold.
    const CheckpointAnchorRecord anchor = BoundedAnchorRecord();
    auto anchor_page = anchor_.Encode(anchor);
    if (!anchor_page.ok()) co_return FinishTask(core_id, generation, anchor_page.status());
    if (anchor_page.value() != kInvalidPageId) {
        const PageId page[] = {anchor_page.value()};
        if (Status s = co_await WriteForPublish(page, core_id, generation); !s.ok()) {
            co_return FinishTask(core_id, generation, s);
        }
        if (generation != task_generation_) co_return Status::OK();
        if (Status s = co_await ParkOnDataSync(generation); !s.ok()) {
            co_return FinishTask(core_id, generation, s);
        }
        if (generation != task_generation_) co_return Status::OK();
        // The recycle it owes, tried (C1c): skipped on a busy latch, and
        // counted either way it went past the try.
        switch (anchor_.Commit()) {
            case RecycleOutcome::kSkipped: ++task_report_.recycle_skips; break;
            case RecycleOutcome::kBlocked: ++task_report_.recycle_blocked; break;
            case RecycleOutcome::kNone:
            case RecycleOutcome::kDone: break;
        }
    }
    Published(anchor);
    // **The core's idle mark** (WAL-AG-001 R1, Q2 (a)): the append point as
    // this publish leaves it, so the run's own records count toward no
    // later test. Only a cadence run's publish sets it.
    if (gate != nullptr) {
        const Lsn at_mark = wal_.appended_lsn();
        wrote_inside = wrote_inside ||
                       at_mark > end_lsn + EncodedRecordSize(kCheckpointEndPayloadSize);
        gate->Mark(core_id, at_mark, wal_.clock().Now(), wrote_inside,
                   /*left=*/write_cut_ < begin_lsn_);
    }
    co_return FinishTask(core_id, generation, Status::OK());
}

namespace {

// As `WriteBack` answers it: nothing is written after a log fail-stop.
Status LogStopped() {
    return Status::IoError("checkpointer: the log fail-stopped; no page is written back and no "
                           "anchor published until a restart");
}

}  // namespace

sched::Coro Checkpointer::CollectSliced(DirtyCollection& collection, std::uint64_t generation,
                                        bool start) {
    // A start's slices are each an occurrence of its phase (the census's
    // `start`), timed one poll at a time: no scope spans a yield.
    const auto advance = [&] {
        const CheckpointPhaseScope scope(&wal_.clock(), start ? run_report_ : nullptr);
        const PhaseTimer timed(CheckpointPhase::kStart);
        return collection.Advance();
    };
    while (!advance()) {
        co_await sched::Yield{};
        // Abandoned meanwhile: nothing of this checkpointer is the task's.
        if (generation != task_generation_) co_return Status::Cancelled("checkpoint run abandoned");
    }
    co_return Status::OK();
}

sched::Coro Checkpointer::WriteOffReactor(std::span<const PageId> pages, Lsn* defer,
                                          std::size_t* wrote, std::uint64_t generation) {
    *wrote = 0;
    const auto hold = [this](sched::MonoTimeNs since) {
        task_report_.step_max_ns = std::max(task_report_.step_max_ns, wal_.clock().Now() - since);
    };
    {
        // Under the run's scope, so the gate and claim timers inside the
        // stage record into its report as a step's did (BI-S1).
        const CheckpointPhaseScope scope(&wal_.clock(), run_report_);
        const sched::MonoTimeNs since = wal_.clock().Now();
        auto staged = target_.StageWrite(pages, defer);
        hold(since);
        if (!staged.ok()) co_return staged.status();
        staged_ = std::move(staged.value());
    }
    if (!staged_->Done()) {
        // The predicate holds its own reference: a frame of an abandoned run
        // asks it after `Abandon` let `staged_` go.
        const std::shared_ptr<CheckpointTarget::StagedPages> in_flight = staged_;
        const std::function<bool()> done = [in_flight] { return in_flight->Done(); };
        const sched::MonoTimeNs parked = wal_.clock().Now();
        {
            sched::WaitScope wait(stats::WaitEvent::kSysioCheckpoint);
            co_await sched::WaitUntil{&done};
        }
        if (generation != task_generation_) co_return Status::OK();
        task_report_.write_park_ns += wal_.clock().Now() - parked;
    }
    const CheckpointPhaseScope scope(&wal_.clock(), run_report_);
    const sched::MonoTimeNs since = wal_.clock().Now();
    auto finished = staged_->Finish();
    staged_.reset();
    hold(since);
    if (!finished.ok()) co_return finished.status();
    *wrote = finished.value();
    co_return Status::OK();
}

template <typename Write>
sched::Coro Checkpointer::TryMapHalf(Write write, std::uint64_t* ticket, std::uint64_t generation) {
    for (int answers = 0;; ++answers) {
        bool busy = false;
        StatusOr<std::uint64_t> wrote = std::uint64_t{0};
        {
            const CheckpointPhaseScope scope(&wal_.clock(), run_report_);
            const PhaseTimer timed(CheckpointPhase::kPublishWriteback);
            wrote = write(answers < kLatchTries ? &busy : nullptr);
        }
        if (!wrote.ok()) co_return wrote.status();
        if (!busy) {
            if (ticket != nullptr) *ticket = wrote.value();
            co_return Status::OK();
        }
        ++task_report_.map_busy;
        co_await ParkBriefly();
        if (generation != task_generation_) co_return Status::OK();
    }
}

sched::Coro Checkpointer::ParkBriefly() {
    const sched::MonoTimeNs deadline = wal_.clock().Now() + kBusyParkNs;
    const std::function<bool()> ended = [this, deadline] { return wal_.clock().Now() >= deadline; };
    {
        sched::WaitScope wait(stats::WaitEvent::kSysioCheckpoint);
        co_await sched::WaitUntil{&ended};
    }
    co_return Status::OK();
}

sched::Coro Checkpointer::ParkPaced(sched::MonoTimeNs until, std::uint64_t generation) {
    const sched::MonoTimeNs parked = wal_.clock().Now();
    if (parked >= until) co_return Status::OK();  // behind the line: no park
    const std::function<bool()> ended = [this, until] {
        return wal_.stopped() || wal_.clock().Now() >= until;
    };
    {
        sched::WaitScope wait(stats::WaitEvent::kIdleBackground);
        co_await sched::WaitUntil{&ended};
    }
    // Abandoned meanwhile: the report is a newer task's.
    if (generation != task_generation_) co_return Status::OK();
    ++task_report_.pace_parks;
    task_report_.pace_park_ns += wal_.clock().Now() - parked;
    // The stop ends every park, and the task ends with it (CZ-R8).
    co_return wal_.stopped() ? LogStopped() : Status::OK();
}

sched::Coro Checkpointer::ParkOnDataSync(std::uint64_t generation) {
    co_return co_await ParkOnDataSyncTicket(target_.RequestSync(), generation);
}

sched::Coro Checkpointer::ParkOnDataSyncTicket(std::uint64_t ticket, std::uint64_t generation) {
    if (ticket == 0) co_return Status::OK();  // a target with nothing to wait on
    const std::function<bool()> synced = [this, ticket] { return target_.SyncDone(ticket); };
    const sched::MonoTimeNs parked = wal_.clock().Now();
    {
        sched::WaitScope wait(stats::WaitEvent::kSysioCheckpoint);
        co_await sched::WaitUntil{&synced};
    }
    // Abandoned meanwhile: the report is a newer task's, and the ticket's
    // result is nothing this frame acts on.
    if (generation != task_generation_) co_return Status::OK();
    task_report_.data_park_ns += wal_.clock().Now() - parked;
    co_return target_.SyncResult(ticket);
}

sched::Coro Checkpointer::WriteForPublish(std::span<const PageId> pages, std::uint32_t core_id,
                                          std::uint64_t generation, std::size_t* wrote_out) {
    for (int parks = 0;; ++parks) {
        Lsn deferred = kNoLsn;
        std::size_t wrote = 0;
        const Status written = co_await WriteOffReactor(
            pages, parks < kGateParks && !pages.empty() ? &deferred : nullptr, &wrote, generation);
        if (generation != task_generation_) co_return Status::OK();
        if (!written.ok()) co_return written;
        Contention::Add(Tally::kCheckpointPagesWritten, wrote);
        if (wrote_out != nullptr) *wrote_out += wrote;
        if (deferred == kNoLsn) co_return Status::OK();
        if (deferred >= wal_.appended_lsn()) {
            parks = kGateParks - 1;  // the next attempt's inline gate refuses it
            continue;
        }
        ++task_report_.gate_parks;
        if (Status s = co_await ParkOnLog(deferred, core_id, generation); !s.ok()) co_return s;
        if (generation != task_generation_) co_return Status::OK();
    }
}

sched::Coro Checkpointer::ParkOnBusy(CheckpointLatchSite site, Lsn durable,
                                     std::uint64_t generation) {
    const bool on_roll = wal_.rolling();
    const sched::MonoTimeNs parked = wal_.clock().Now();
    const sched::MonoTimeNs deadline = parked + (on_roll ? kRollParkCeilingNs : kBusyParkNs);
    const std::function<bool()> ended = [this, on_roll, deadline, durable] {
        if (wal_.stopped() || wal_.clock().Now() >= deadline) return true;
        if (durable != kNoLsn && wal_.IsDurable(durable)) return true;
        return on_roll && !wal_.rolling();
    };
    CheckpointRunReport::LatchSite& counted = Site(site);
    if (on_roll) ++counted.roll_parks;
    if (!ended()) {
        sched::WaitScope wait(stats::WaitEvent::kSysioWalRoll, static_cast<std::uint64_t>(site),
                              on_roll ? 1u : 0u);
        co_await sched::WaitUntil{&ended};
    }
    if (generation != task_generation_) co_return Status::OK();
    counted.park_ns += wal_.clock().Now() - parked;
    // The stop ends every park, and the task ends with it (CZ-R8).
    co_return wal_.stopped() ? LogStopped() : Status::OK();
}

sched::Coro Checkpointer::ParkOnLog(Lsn lsn, std::uint32_t core_id, std::uint64_t generation) {
    if (wal_.IsDurable(lsn)) co_return Status::OK();
    if (wal_.stopped()) co_return LogStopped();
    // **The flush is tried** (C1a, CZ-Q14 (a) and CZ-Q15 (a)). Busy, the
    // writer was asked for `flushed_lsn()` alone (`TryRequestSyncNow`), and
    // the park below is also the durability park: under a roll it ends
    // durable, the roll's seal having flushed the ring and its sync
    // published it, with no second try; on any other holder it ends after
    // 1 ms and the flush is tried again. Core 0's drain, which flushes the
    // whole ring within `relaxed_flush_interval`, is the backstop the model
    // does not rest on.
    {
        // The bound is the run's at this site (CZ-Q15 (a), "one bound of 16"),
        // not this call's: a run parks on the log once per begin, deferred
        // step, end and publish write, so a per-call count would let one run
        // take 16 busy answers at each.
        CheckpointRunReport::LatchSite& site = Site(CheckpointLatchSite::kFlush);
        for (;;) {
            bool busy = false;
            if (site.busy < static_cast<std::uint64_t>(kLatchTries)) {
                if (Status s = wal_.TryRequestSyncNow(&busy); !s.ok()) co_return s;
            } else {
                ++site.bound;
                const sched::MonoTimeNs blocked = wal_.clock().Now();
                const Status s = wal_.RequestSyncNow();
                site.blocking_ns += wal_.clock().Now() - blocked;
                if (!s.ok()) co_return s;
            }
            if (!busy) break;
            ++site.busy;
            // The sixteenth busy answer is the last: the blocking entry next,
            // with no park before it (§8.8 item 6).
            if (site.busy >= static_cast<std::uint64_t>(kLatchTries)) continue;
            {
                // Counted into the writer's kick for the length of the park:
                // the writer's sync of `flushed_lsn()` may be what ends it.
                const WalManager::DurableWait waiting(wal_, core_id);
                if (Status s = co_await ParkOnBusy(CheckpointLatchSite::kFlush, lsn, generation); !s.ok()) {
                    co_return s;
                }
            }
            if (generation != task_generation_) co_return Status::OK();
            if (wal_.IsDurable(lsn)) co_return Status::OK();
        }
    }
    const std::function<bool()> durable = [this, lsn] {
        return wal_.IsDurable(lsn) || wal_.stopped();
    };
    if (!durable()) {
        const WalManager::DurableWait waiting(wal_, core_id);
        const sched::MonoTimeNs parked = wal_.clock().Now();
        {
            sched::WaitScope wait(stats::WaitEvent::kSysioWalWrite, lsn);
            co_await sched::WaitUntil{&durable};
        }
        if (generation != task_generation_) co_return Status::OK();
        task_report_.log_park_ns += wal_.clock().Now() - parked;
    }
    co_return wal_.IsDurable(lsn) ? Status::OK() : LogStopped();
}

Status Checkpointer::FinishTask(std::uint32_t core_id, std::uint64_t generation,
                                const Status& ran) {
    // **The generation before the status** (EY-S5, KG-216): a frame
    // `Abandon` left behind, polled again with a park that failed, ends
    // nothing - the run in flight is a newer task's, or there is none and
    // `run_report_` is the null `Abandon` left. The second line: every park
    // already answers a stale frame `OK` before it reads what it waited on,
    // so no failure of one reaches here; this is what keeps a park added
    // without that check from ending a run.
    if (generation != task_generation_) return Status::OK();
    EndRun(core_id, ran);
    // A timer-driven run has no caller to return a status to, so a failure
    // unlogged is a silently widening loss window. A synchronous caller logs
    // its own, with what the failure costs it.
    if (!ran.ok() && log_ != nullptr && log_->enabled(LogLevel::kError)) {
        log_->Error("checkpoint",
                    "core " + std::to_string(core_id) + ": checkpoint failed: " + ran.message());
    }
    task_hold_.reset();
    task_in_flight_ = false;
    return ran;
}

void Checkpointer::Abandon() noexcept {
    // A batch off the reactor is written and cleaned before anything else:
    // its claims would keep the shutdown checkpoint's writes waiting.
    if (staged_ != nullptr) {
        // On the thread acting as the core, which an unarmed store's clean
        // needs; the write is the writer thread's and ends on its own.
        while (!staged_->Done()) std::this_thread::sleep_for(std::chrono::microseconds(50));
        (void)staged_->Finish();
        staged_.reset();
    }
    if (run_report_ == &task_report_) {
        // The run's census edge is closed as a run's end would close it, and
        // its record is not published: it did not finish.
        CheckpointCensus::RunEdge(task_core_);
        run_report_ = nullptr;
    }
    ++task_generation_;  // a frame that is ever polled again returns at once
    task_hold_.reset();
    task_in_flight_ = false;
    in_progress_ = false;
    pending_pages_.clear();
    next_page_ = 0;
}

void Checkpointer::LogSkip(std::uint32_t core_id, bool idle) const {
    if (log_ != nullptr && log_->enabled(LogLevel::kDebug)) {
        log_->Debug("checkpoint",
                    "core " + std::to_string(core_id) +
                        (idle ? ": period not taken: the log since this core's last run is "
                                "within checkpoint_skip_log_percent"
                              : ": skipped: another core's checkpoint is running or due"));
    }
}

namespace {

// The instance's log-sync and commit totals now (WAL-AF-001-S1): every word a
// relaxed load of another thread's counter, so a moment's view.
CheckpointRunReport::LogShare ReadLogShare(const WalManager& wal) noexcept {
    CheckpointRunReport::LogShare now;
    if (const WalStream* stream = wal.stream()) {
        const sched::EventTotals& beside = stream->spans().sync_beside_data_totals();
        now.syncs_beside_data = beside.count.get();
        now.sync_beside_data_ns = beside.total_ns.get();
    }
    for (std::uint32_t core = 0; core < sched::kWaitCores; ++core) {
        const sched::CoreWaitTotals* c = sched::WaitContextOfCore(core);
        if (c == nullptr) continue;
        const sched::CommitSpanTotals& t = c->commit_spans;
        now.commits += t.commits.get();
        now.commit_sync_ns +=
            t.spans[static_cast<std::size_t>(stats::CommitSpan::kSyncWait)].total_ns.get() +
            t.spans[static_cast<std::size_t>(stats::CommitSpan::kSync)].total_ns.get();
    }
    return now;
}

}  // namespace

void Checkpointer::BeginRun(std::uint32_t core_id, CheckpointRunReport& report) {
    report.start_ns = wal_.clock().Now();
    report.resumed = in_progress_;
    run_report_ = &report;
    report.log = ReadLogShare(wal_);  // the base, until `EndRun` takes it from its own reading
    CheckpointCensus::RunEdge(core_id);
}

void Checkpointer::EndRun(std::uint32_t core_id, const Status& ran) {
    CheckpointRunReport& r = *run_report_;
    run_report_ = nullptr;
    r.end_ns = wal_.clock().Now();
    r.completed = ran.ok();
    {
        // A total only grows where its one writer holds: clamped for the
        // cases it does not - a slot reset under the run, or two threads
        // bound to one core's slot, whose adds can lose one another.
        const CheckpointRunReport::LogShare now = ReadLogShare(wal_);
        const auto since = [](std::uint64_t at, std::uint64_t base) {
            return at > base ? at - base : 0;
        };
        r.log.syncs_beside_data = since(now.syncs_beside_data, r.log.syncs_beside_data);
        r.log.sync_beside_data_ns = since(now.sync_beside_data_ns, r.log.sync_beside_data_ns);
        r.log.commits = since(now.commits, r.log.commits);
        r.log.commit_sync_ns = since(now.commit_sync_ns, r.log.commit_sync_ns);
    }
    CheckpointCensus::Publish(core_id, r);
    CheckpointCensus::RunEdge(core_id);
    // `sys.checkpoints`' row (BO-S7): the report handed over, nothing else
    // written. The wall clock dates it; the injected clock timed it.
    stats::CheckpointLog::Record(
        core_id, r,
        std::chrono::duration_cast<std::chrono::microseconds>(
            std::chrono::system_clock::now().time_since_epoch())
            .count());
    // BA-R0's checkpoint count and longest run, on the periodic path - fed
    // from this record, so a run has one timing source (BI-Q1 (a)).
    Contention::Add(Tally::kCheckpointRuns);
    Contention::Max(Longest::kCheckpointNs, r.wall_ns());
    LogRun(core_id, r);
}

void Checkpointer::LogRun(std::uint32_t core_id, const CheckpointRunReport& r) const {
    // One line per run at Info, which the server logs by default: what a
    // probe sample is classed against (BI-S1, §5.1). `start_ns`/`end_ns` are
    // the injected monotonic clock's, CLOCK_MONOTONIC on a real instance.
    if (log_ == nullptr || !log_->enabled(LogLevel::kInfo)) return;
    std::string line = "run: core=" + std::to_string(core_id) +
                       " completed=" + (r.completed ? "1" : "0") +
                       " resumed=" + (r.resumed ? "1" : "0") +
                       " start_ns=" + std::to_string(r.start_ns) +
                       " end_ns=" + std::to_string(r.end_ns) +
                       " wall_us=" + std::to_string(r.wall_ns() / 1000) +
                       " steps=" + std::to_string(r.steps) + " pages=" + std::to_string(r.pages) +
                       " dirty_at_start=" + std::to_string(r.dirty_at_start) +
                       " step_max_us=" + std::to_string(r.step_max_ns / 1000) +
                       " step_page_write_max_us=" + std::to_string(r.step_page_write_max_ns / 1000) +
                       " gate_parks=" + std::to_string(r.gate_parks) +
                       " end_parks=" + std::to_string(r.end_parks) +
                       " log_park_us=" + std::to_string(r.log_park_ns / 1000) +
                       " data_park_us=" + std::to_string(r.data_park_ns / 1000) +
                       " pace_parks=" + std::to_string(r.pace_parks) +
                       " pace_park_us=" + std::to_string(r.pace_park_ns / 1000) +
                       " publish_left=" + std::to_string(r.publish_left) +
                       " publish_pages=" + std::to_string(r.publish_pages) +
                       " by_volume=" + (r.by_volume ? "1" : "0") +
                       " log_since_newest_mark=" + std::to_string(r.log_since_newest_mark) +
                       " log_since_oldest_mark=" + std::to_string(r.log_since_oldest_mark) +
                       " log_syncs_beside_data=" + std::to_string(r.log.syncs_beside_data) +
                       " log_sync_beside_data_us=" +
                       std::to_string(r.log.sync_beside_data_ns / 1000) +
                       " commits=" + std::to_string(r.log.commits) +
                       " commit_sync_us=" + std::to_string(r.log.commit_sync_ns / 1000);
    // CZ-S3's sites (§8.7 of the CZ order), then the assertion visit and the
    // recycle.
    for (std::size_t i = 0; i < r.latch_sites.size(); ++i) {
        const CheckpointRunReport::LatchSite& site = r.latch_sites[i];
        const std::string at = std::string(" latch_") + kCheckpointLatchSiteNames[i];
        line += at + "_busy=" + std::to_string(site.busy) + at +
                "_roll_parks=" + std::to_string(site.roll_parks) + at +
                "_bound=" + std::to_string(site.bound) + at +
                "_park_us=" + std::to_string(site.park_ns / 1000) + at +
                "_blocking_us=" + std::to_string(site.blocking_ns / 1000);
    }
    line += " assertion_visit_us=" + std::to_string(r.assertion_visit_ns / 1000) +
            " recycle_skips=" + std::to_string(r.recycle_skips) +
            " recycle_blocked=" + std::to_string(r.recycle_blocked);
    for (std::size_t i = 0; i < kCheckpointPhaseCount; ++i) {
        line += std::string(" ") + kCheckpointPhaseNames[i] +
                "_n=" + std::to_string(r.count[i]) + " " + kCheckpointPhaseNames[i] +
                "_sum_us=" + std::to_string(r.sum_ns[i] / 1000) + " " +
                kCheckpointPhaseNames[i] + "_max_us=" + std::to_string(r.max_ns[i] / 1000);
    }
    log_->Info("checkpoint", line);
}

}  // namespace kds::wal
