#include "kds/wal/manager.hpp"
#include "kds/wal/stamp_audit.hpp"

#include <array>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <utility>

#include "kds/base/contention.hpp"
#include "kds/base/current_core.hpp"
#include "kds/sched/wait_state.hpp"
#include "kds/wal/payload.hpp"

namespace kds::wal {
namespace {

// How many times an append drains a full ring before reporting it. One is
// enough on an unshared stream (nothing else can refill it); above one is
// for the shared stream, where another core can take the space this drain
// just made. Small, because past a couple of attempts the ring is not
// momentarily full - it is undersized for the write rate, which is
// AL-S8's `wal_ring_full` cell and not something to spin through.
constexpr int kRingDrainAttempts = 4;

}  // namespace

const char* DurabilityClassName(DurabilityClass durability) noexcept {
    switch (durability) {
        case DurabilityClass::kStrict:
            return "strict";
        case DurabilityClass::kGroup:
            return "group";
        case DurabilityClass::kRelaxed:
            return "relaxed";
    }
    return "unknown";
}

StatusOr<DurabilityClass> ParseDurabilityClass(std::string_view name) {
    std::string lowered;
    lowered.reserve(name.size());
    for (const char c : name) {
        lowered.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
    }

    if (lowered == "strict" || lowered == "d1") return DurabilityClass::kStrict;
    if (lowered == "group" || lowered == "d2") return DurabilityClass::kGroup;
    if (lowered == "relaxed" || lowered == "d3") return DurabilityClass::kRelaxed;
    return Status::InvalidArgument("unknown durability class '" + std::string(name) +
                                   "'; expected strict|d1, group|d2 or relaxed|d3");
}

WalManager::WalManager(WalStream* stream, std::unique_ptr<WalStream> owned_stream,
                       WalWriter* writer, const sched::Clock& clock, std::uint32_t core_id,
                       WalManagerConfig config)
    : stream_(stream),
      owned_stream_(std::move(owned_stream)),
      writer_(writer),
      clock_(clock),
      core_id_(core_id),
      config_(config),
      last_sync_ns_(clock.Now()) {}

StatusOr<std::unique_ptr<WalManager>> WalManager::Open(LogDevice* device,
                                                       const sched::Clock& clock,
                                                       std::uint32_t core_id,
                                                       WalManagerConfig config) {
    auto stream = WalStream::Open(device, core_id, config.ring_capacity, config.shared_stream);
    if (!stream.ok()) {
        return stream.status();
    }
    WalStream* borrowed = stream.value().get();
    return std::unique_ptr<WalManager>(new WalManager(borrowed, std::move(stream.value()),
                                                      /*writer=*/nullptr, clock, core_id, config));
}

StatusOr<std::unique_ptr<WalManager>> WalManager::Attach(WalStream* stream, WalWriter* writer,
                                                         const sched::Clock& clock,
                                                         std::uint32_t core_id,
                                                         WalManagerConfig config) {
    if (stream == nullptr) {
        return Status::InvalidArgument("WalManager::Attach: stream must not be null");
    }
    if (!stream->shared()) {
        // An unshared stream has no latch, so a second thread appending to
        // it would race - refused here rather than corrupting the log.
        return Status::InvalidArgument(
            "WalManager::Attach: the stream was not opened shared; core " +
            std::to_string(core_id) + " cannot append to it");
    }
    if (writer == nullptr) {
        // An attached manager never touches the device: the writer is its
        // only way to make anything durable, so one is required rather
        // than a sync path that fails later on a core with a parked
        // committer.
        return Status::InvalidArgument("WalManager::Attach: core " + std::to_string(core_id) +
                                       " needs the instance's writer to make anything durable");
    }
    if (writer->device() != stream->device()) {
        // A writer over a different device would sync bytes nobody is
        // waiting for while the wait never ends. Refused rather than
        // documented, since the caller cannot see it go wrong.
        return Status::InvalidArgument(
            "WalManager::Attach: the writer syncs a different device than the stream writes; "
            "core " +
            std::to_string(core_id) + " would wait on a durability point that never arrives");
    }
    return std::unique_ptr<WalManager>(new WalManager(stream, /*owned_stream=*/nullptr, writer,
                                                      clock, core_id, config));
}

Status WalManager::Flush() { return FlushMaybeTried(nullptr); }

Status WalManager::FlushMaybeTried(bool* busy) {
    if (busy != nullptr) *busy = false;
    // The stream no-ops an empty flush; only count the ones that moved
    // bytes, or the metric stops meaning anything.
    if (stream_->ring_used() == 0) {
        return Status::OK();
    }
    if (Status s = busy != nullptr ? stream_->TryFlush(busy) : stream_->Flush(); !s.ok()) {
        return s;
    }
    if (busy == nullptr || !*busy) ++stats_.flushes;
    return Status::OK();
}

Status WalManager::SyncAll() {
    // The reactor's, like every other waited-on sync. It also has to cover
    // whatever the writer thread has in flight, which Sync() does by
    // syncing the device itself on an owning manager and by waiting on the
    // writer's watermark on an attached one - the two watermarks are
    // merged by durable_lsn() either way.
    return Sync();
}

void WalManager::StartWriter(WalWriter::Threading threading) {
    if (writer_ != nullptr) return;
    // The writer syncs through the stream's gate, as the stream's own sync
    // does: one device sync at a time for the log, and a failure on either
    // thread stops it for both (`wal/stream.hpp`'s `SyncDevice`).
    owned_writer_ = std::make_unique<WalWriter>(
        stream_->device(), [stream = stream_](Lsn target) { return stream->SyncDevice(target); },
        threading);
    writer_ = owned_writer_.get();
    if (log_ != nullptr && log_->enabled(LogLevel::kInfo)) {
        log_->Info("wal", "writer thread started; syncs leave the reactor from here on");
    }
}

bool WalManager::RecycleBelow(Lsn durable_redo_start, bool tried) {
    bool busy = false;
    const Status detached = tried ? stream_->TryDetachBelow(durable_redo_start, &busy)
                                  : stream_->DetachBelow(durable_redo_start);
    if (busy) return false;
    if (!detached.ok()) {
        recycle_failures_.fetch_add(1, std::memory_order_relaxed);
        if (log_ != nullptr && log_->enabled(LogLevel::kError)) {
            log_->Error("wal", "recycling could not detach below lsn " +
                                   std::to_string(durable_redo_start) + ": " +
                                   detached.message());
        }
        return true;
    }
    if (writer_ != nullptr) {
        writer_->RequestReclaim();
        return true;
    }
    if (!stream_->device()->ReclaimDetached().ok()) {
        recycle_failures_.fetch_add(1, std::memory_order_relaxed);
    }
    return true;
}

Status WalManager::Sync() {
    // **On the calling thread on an owning manager, always**: every caller
    // has someone waiting on the result - a parked committer, a client's
    // SYNC, a synchronous checkpoint's gate (mount, shutdown, a cadence
    // step's inline remainder) - and a hand-off would add a wake-up to that
    // latency. A `group` commit's sync on a manager whose writer kicks does
    // not come here (the drain hands it to the writer, BA-R4 part 1) - but
    // a one-core instance's while its device is fast, which does
    // (`SyncGroupInline`, FA-S4) - nor does a cadence
    // checkpoint's since BI-S3 (`RequestSyncNow`, then park); the writer also
    // takes D3's loss-window tick (`DrainOnce`).
    //
    // **An attached manager** (M0, AL-R1) does not own the device and must
    // not `fdatasync` on its reactor: it flushes its bytes through the latch,
    // asks the writer, **and then waits** on a condition variable, because
    // every caller's meaning is "wait" (manager.hpp): a D1 commit,
    // `EnsureDurable` (the WAL-before-data gate, wal.md §8-1) and `SyncAll`.
    // Returning on a sync merely *asked for* would let a data page reach the
    // platter ahead of its log record. The non-blocking path is
    // `RequestSyncNow()`, which the drain takes.
    if (attached()) {
        const bool staged = stream_->ring_used() > 0;
        if (Status s = stream_->Flush(); !s.ok()) {
            ++stats_.sync_failures;
            return s;
        }
        if (staged) ++stats_.flushes;
        const Lsn target = stream_->flushed_lsn();
        if (Status s = writer_->EnsureDurable(target); !s.ok()) {
            ++stats_.sync_failures;
            if (log_ != nullptr && log_->enabled(LogLevel::kError)) {
                log_->Error("wal", "sync failed on the instance writer: " + s.message());
            }
            return s;
        }
        last_sync_ns_ = clock_.Now();
        ResolveBatches();
        return Status::OK();
    }

    // **The owner's arm runs as the owner's core** (BA-S1). What follows
    // writes this manager's statistics, its batch and its D3 clock, which
    // `manager.hpp` gives to its core alone; a writeback on another core
    // asks that core's gate, never this one. Core identity rather than
    // thread identity, because core 0's owning manager is also synced off
    // its reactor - the startup thread mounts and recovers as core 0 before
    // that reactor exists, and the shutdown tail runs on core 0's thread.
#ifndef NDEBUG
    if (CurrentCore() != core_id_) {
        std::fprintf(stderr,
                     "WalManager: core %u ran core %u's owning sync. The owner's statistics, "
                     "batch and D3 clock are its core's alone (manager.hpp); a writeback on "
                     "another core must ask that core's gate (BA-S1).\n",
                     CurrentCore(), static_cast<unsigned>(core_id_));
        std::abort();
    }
#endif

    const bool had_staged_bytes = stream_->ring_used() > 0;
    if (Status s = stream_->Sync(); !s.ok()) {
        // Sync() flushes first, so the failure could be either half; either
        // way the log is stopped and the durable point stays where it was.
        // The batch is not resolved: its commits are answered by the stop
        // (the dispatcher's durability wait), never acknowledged.
        ++stats_.sync_failures;
        if (log_ != nullptr && log_->enabled(LogLevel::kError)) {
            log_->Error("wal", "sync failed: " + s.message());
        }
        return s;
    }
    if (had_staged_bytes) {
        ++stats_.flushes;
    }
    ++stats_.syncs;
    Contention::Add(Tally::kSyncsInline);
    last_sync_ns_ = clock_.Now();

    // Debug rather than Trace: a sync is a durability point, and there is
    // one per group-commit batch rather than one per record.
    if (log_ != nullptr && log_->enabled(LogLevel::kDebug)) {
        log_->Debug("wal", "sync durable_lsn=" + std::to_string(durable_lsn()) +
                               " appended_lsn=" + std::to_string(appended_lsn()) +
                               " pending_group_commits=" +
                               std::to_string(pending_group_commits_));
    }

    ResolveBatches();
    return Status::OK();
}

Status WalManager::RequestSyncNow() { return RequestSyncNowMaybeTried(nullptr); }

Status WalManager::TryRequestSyncNow(bool* busy) { return RequestSyncNowMaybeTried(busy); }

Status WalManager::RequestSyncNowMaybeTried(bool* busy) {
    if (busy != nullptr) *busy = false;
    if (writer_ == nullptr) {
        // Nobody to ask - an owning manager that never started a writer,
        // which is every in-process test and tool. Its sync is its own, on
        // this thread, and never busy.
        return Sync();
    }
    // The stream's flush, never `Flush()`'s empty-ring early-out: a flush in
    // flight empties the ring with the caller's record still being written,
    // and the blocking flush waits that out (the tried one answers busy).
    const bool staged = stream_->ring_used() > 0;
    if (Status s = busy != nullptr ? stream_->TryFlush(busy) : stream_->Flush(); !s.ok()) {
        ++stats_.sync_failures;
        return s;
    }
    const bool skipped = busy != nullptr && *busy;
    // Counted here rather than by the caller, so every path through this
    // function reports its flush. `DrainOnce`'s D3 branch therefore does
    // not count one of its own.
    if (staged && !skipped) ++stats_.flushes;
    // **Never above `flushed_lsn()`** (manager.hpp): every byte below it was
    // written before this read, whoever wrote it, so the writer's sync covers
    // it. A skipped flush leaves the D3 clock unstamped: no flush happened.
    writer_->RequestSync(stream_->flushed_lsn());
    if (!skipped) last_sync_ns_ = clock_.Now();
    // The batch is not resolved here: nothing is durable yet. A later
    // drain tick closes it, at `DrainOnce`'s opening `ResolveBatches`.
    return Status::OK();
}

WalManager::CommitWaitStamp WalManager::BeginCommitWait(Lsn lsn) noexcept {
    const CommitSpanLog& log = stream_->spans();
    CommitWaitStamp stamp;
    stamp.lsn = lsn;
    // The counts before the watermarks: an event is noted before the
    // watermark it moves, so one noted after these reads is numbered at or
    // above them. One noted before them whose watermark this thread then
    // reads unmoved is numbered below them, and `EndCommitWait` reads from a
    // margin below for it (`commit_span_log.hpp`, "Why the event...").
    stamp.write_head = log.writes();
    stamp.sync_head = log.syncs();
    stamp.written = stream_->flushed_lsn() > lsn;
    stamp.durable = IsDurable(lsn);
    if (writer_ != nullptr && !stamp.durable) writer_->NoteCommitParked();
    stamp.rolls = stream_->roll_stat(RollStat::kRolls);
    stamp.drain_epoch = drain_epoch_;
    commit_parked_since_drain_ = true;
    stamp.parked_ns = log.Now();
    return stamp;
}

void WalManager::EndCommitWait(const CommitWaitStamp& stamp) noexcept {
    const CommitSpanLog& log = stream_->spans();
    sched::CommitSpanTotals& totals = sched::WaitTotals().commit_spans;
    const sched::MonoTimeNs parked = stamp.parked_ns;
    const sched::MonoTimeNs resumed = std::max(log.Now(), parked);

    // The order's H5: a roll ended inside the wait, or holds the latch now.
    if (stream_->roll_stat(RollStat::kRolls) != stamp.rolls || stream_->rolling()) {
        totals.roll_overlapped.add(1);
        totals.roll_overlapped_ns.add(resumed - parked);
    }
    const auto unattributed = [&] {
        totals.unattributed.add(1);
        totals.unattributed_ns.add(resumed - parked);
    };
    // Every refusal to book is decided before anything is booked. The drain
    // stamps are a ring too: past `kDrainEpochs` drains this park's is gone.
    if (drain_epoch_ - stamp.drain_epoch > kDrainEpochs) return unattributed();
    // An event noted before the park whose watermark the park read unmoved
    // is numbered below the park's count. A write's noter publishes before
    // it lets another write begin, so that write is the last one; a sync's
    // noter publishes after it left the gate, so other syncs may be noted
    // between, with no bound. The margin is two for both: a sync further
    // back is a miss, which costs the commit a later cut or its spans and
    // never a wrong event (`commit_span_log.hpp`, "Why the event...").
    const auto from = [](std::uint64_t head) { return head >= 2 ? head - 2 : 0; };

    // The device write that carried the record.
    CommitSpanLog::Event write{.lsn = 0, .begin_ns = parked, .end_ns = parked};
    bool write_known = false;
    if (!stamp.written && !stamp.durable) {
        if (log.FirstWriteAbove(stamp.lsn, from(stamp.write_head), &write) !=
            CommitSpanLog::Find::kFound) {
            return unattributed();
        }
        write_known = true;
    }
    // The device sync whose published point covered it.
    CommitSpanLog::Event sync{.lsn = 0, .begin_ns = parked, .end_ns = parked};
    if (!stamp.durable) {
        if (log.FirstSyncAbove(stamp.lsn, from(stamp.sync_head), &sync) !=
            CommitSpanLog::Find::kFound) {
            return unattributed();
        }
        if (sync.end_ns != last_releasing_sync_end_ns_) {
            last_releasing_sync_end_ns_ = sync.end_ns;
            totals.releasing_syncs.add(1);
        }
    }
    // This core's first drain after the park, where it ran before the wait
    // ended.
    sched::MonoTimeNs drained = write.begin_ns;
    if (drain_epoch_ > stamp.drain_epoch) {
        const sched::MonoTimeNs own = drain_began_ns_[stamp.drain_epoch % kDrainEpochs];
        if (own <= write.begin_ns) {
            drained = own;
        } else if (write_known) {
            totals.written_before_drain.add(1);
        }
    } else if (write_known) {
        totals.written_before_drain.add(1);
    }

    // Each cut at or after the one before it and at or before the resume, so
    // the five spans sum to `resumed - parked`.
    sched::MonoTimeNs at = parked;
    const auto book = [&](stats::CommitSpan span, sched::MonoTimeNs until) {
        const sched::MonoTimeNs cut = std::clamp(until, at, resumed);
        const sched::MonoTimeNs length = cut - at;
        totals.spans[static_cast<std::size_t>(span)].Record(length);
        at = cut;
        return length;
    };
    book(stats::CommitSpan::kDrain, drained);
    book(stats::CommitSpan::kFlush, write.end_ns);
    const sched::MonoTimeNs sync_wait_from = at;
    const sched::MonoTimeNs sync_wait = book(stats::CommitSpan::kSyncWait, sync.begin_ns);
    const sched::MonoTimeNs synced = book(stats::CommitSpan::kSync, sync.end_ns);
    book(stats::CommitSpan::kResume, resumed);
    totals.commits.add(1);
    if (!stamp.durable) {
        // WAL-AF-001-S1: the two spans a second time where a data-file sync
        // stood beside the log sync behind them (`sched/wait_state.hpp`).
        // The sync before the covering one is the one the gate served just
        // ahead of it; one written over costs the commit this row only. It
        // is the one the commit waited out where it overlaps the span: it
        // was called before the covering sync was (a sync's `begin_ns` is
        // its call, ahead of its wait at the gate) and ended inside or after
        // the span. Called after, it ran inside `w4_sync`'s gate wait.
        if (sync.beside_data) totals.sync_beside_data.Record(synced);
        CommitSpanLog::Event before;
        if (sync_wait > 0 && sync.number > 0 && log.SyncNumbered(sync.number - 1, &before) &&
            before.beside_data && before.begin_ns < sync.begin_ns &&
            before.end_ns > sync_wait_from) {
            totals.sync_wait_beside_data.Record(sync_wait);
        }
        // The syncs noted from the park's count through the covering one. A
        // covering sync numbered below that count ended before the park.
        const std::uint64_t ended =
            sync.number >= stamp.sync_head ? sync.number - stamp.sync_head + 1 : 1;
        totals.syncs_waited[std::min<std::uint64_t>(ended, totals.syncs_waited.size()) - 1].add(1);
    }
    if (write_known) {
        // The write's part inside the wait, so it is a part of `w2_flush`.
        const sched::MonoTimeNs begin = std::max(write.begin_ns, parked);
        totals.flush_write.Record(write.end_ns > begin ? write.end_ns - begin : 0);
    }
}

void WalManager::ResolveBatches() noexcept {
    // Group commit: one sync past the last staged commit record resolves
    // every commit in the batch, which is the whole mechanism. **Which
    // thread performed that sync is not this bookkeeping's business** -
    // under a shared stream another core's sync, or the writer's, covers
    // this core's records too, and the batch is counted here when the
    // watermark passes it (the drain calls this every tick for exactly
    // that case).
    if (pending_group_commits_ > 0 && IsDurable(highest_group_commit_lsn_)) {
        ++stats_.group_batches;
        // The spread, recorded before the count is cleared (manager.hpp's
        // `group_batch_max` says which question it answers). `min` is
        // seeded on the first batch rather than initialised to a sentinel,
        // so "no batch yet" stays 0 and is not confusable with a batch of
        // that size.
        if (pending_group_commits_ > stats_.group_batch_max) {
            stats_.group_batch_max = pending_group_commits_;
        }
        if (stats_.group_batch_min == 0 || pending_group_commits_ < stats_.group_batch_min) {
            stats_.group_batch_min = pending_group_commits_;
        }
        stats_.batched_commits += pending_group_commits_;
        pending_group_commits_ = 0;
        highest_group_commit_lsn_ = 0;
    }
}

Status WalManager::EnsureDurable(Lsn lsn) {
    if (IsDurable(lsn)) {
        return Status::OK();
    }
    if (lsn >= appended_lsn()) {
        // Nothing was ever appended at this LSN, so no amount of syncing
        // will make it durable. A page claiming a page_lsn the log never
        // issued is a corrupt page, not a slow one.
        return Status::InvalidArgument("WalManager: lsn " + std::to_string(lsn) +
                                       " is at or past the append point " +
                                       std::to_string(appended_lsn()) +
                                       "; no such record was logged");
    }
    return Sync();
}

namespace {

// **The per-roll line** (BQ-S1): one Info line per roll, written by the
// appender that rolled, after the stream latch is released but still under
// the page latches of the mutation it logs - `base/log.hpp`'s one sanctioned
// write under a page latch, once per segment. Steady-clock
// start and end, so a driver's monotonic stamps line up with it; every
// duration in microseconds.
void LogRoll(Logger* log, const RollRecord& r) {
    if (log == nullptr || !log->enabled(LogLevel::kInfo)) return;
    const auto us = [](std::uint64_t ns) { return std::to_string(ns / 1000); };
    const char* body = "unreported";
    switch (r.create.body) {
        case BodyOutcome::kHit: body = "hit"; break;
        case BodyOutcome::kWaited: body = "waited"; break;
        case BodyOutcome::kInline: body = "inline"; break;
        case BodyOutcome::kUnreported: break;
    }
    log->Info("wal", "roll seg=" + std::to_string(r.segment_no) +
                         " core=" + std::to_string(r.core) +
                         " start_ns=" + std::to_string(r.start_ns) +
                         " end_ns=" + std::to_string(r.end_ns) + " hold_us=" + us(r.hold_ns()) +
                         " seal_us=" + us(r.seal_ns) + " flush_us=" + us(r.flush_ns) +
                         " sync_gate_us=" + us(r.sync_gate_ns) + " sync_us=" + us(r.sync_ns) +
                         " sync_tail_us=" + us(r.sync.tail_ns) +
                         " sync_rest_us=" + us(r.sync.rest_ns) +
                         " sync_segs=" + std::to_string(r.sync.segments) +
                         " sync_synced=" + std::to_string(r.sync.synced) +
                         " waited_syncs=" + std::to_string(r.waited_syncs) +
                         " waited_sync_tail_us=" + us(r.waited_sync.tail_ns) +
                         " waited_sync_rest_us=" + us(r.waited_sync.rest_ns) +
                         " waited_sync_segs=" + std::to_string(r.waited_sync.segments) +
                         " waited_sync_synced=" + std::to_string(r.waited_sync.synced) +
                         " create_us=" + us(r.create_ns) + " body=" + body +
                         " body_wait_us=" + us(r.create.body_wait_ns) +
                         " body_us=" + us(r.create.body_ns) +
                         " header_us=" + us(r.create.header_ns) +
                         " rename_us=" + us(r.create.rename_ns) +
                         " dirsync_us=" + us(r.create.dir_sync_ns));
}

}  // namespace

StatusOr<Lsn> WalManager::Append(const RecordSpec& spec, std::span<const std::byte> payload) {
    return AppendThrough(spec, payload, /*seal=*/false);
}

StatusOr<Lsn> WalManager::AppendAndSeal(const RecordSpec& spec,
                                        std::span<const std::byte> payload) {
    return AppendThrough(spec, payload, /*seal=*/true);
}

StatusOr<bool> WalManager::SealAndRoll(std::uint64_t segment_no) {
    RollRecord roll;
    if (Status s = stream_->SealAndRoll(segment_no, &roll); !s.ok()) return s;
    if (roll.end_ns == 0) return false;
    LogRoll(log_, roll);
    if (Status s = RequestSyncNow(); !s.ok()) return s;
    return true;
}

StatusOr<Lsn> WalManager::TryAppend(const RecordSpec& spec, std::span<const std::byte> payload,
                                    bool* busy) {
    return AppendThrough(spec, payload, /*seal=*/false, busy);
}

StatusOr<Lsn> WalManager::AppendThrough(const RecordSpec& spec,
                                        std::span<const std::byte> payload, bool seal,
                                        bool* busy) {
    if (busy != nullptr) *busy = false;
    RollRecord roll;
    const auto append = [&] {
        auto appended = busy != nullptr ? stream_->TryAppend(spec, payload, busy, &roll)
                        : seal          ? stream_->AppendAndSeal(spec, payload, &roll)
                                        : stream_->Append(spec, payload, &roll);
        if (roll.end_ns != 0) {
            LogRoll(log_, roll);
            roll = RollRecord{};
        }
        return appended;
    };
    auto lsn = append();
    // wal.md section 6-4's backpressure. Synchronous I/O means the drain
    // happens right here, on the appender's own stack.
    //
    // **Bounded rather than a single retry, because the stream may be
    // shared** (AL-R1): the drain this core performs can be consumed by
    // another core's append before this one gets the latch back, so one
    // retry is no longer a proof of progress. The bound turns a pathology
    // into a reported `OutOfSpace` - the same status a caller already
    // handles - instead of a spin on the reactor.
    for (int attempt = 0; attempt < kRingDrainAttempts && !lsn.ok() &&
                          lsn.status().code() == StatusCode::kOutOfSpace;
         ++attempt) {
        ++stats_.ring_full_drains;
        // The tried append drains with the tried flush (CZ-S3): a full ring
        // never makes the cadence checkpoint wait on its thread.
        if (Status s = FlushMaybeTried(busy); !s.ok()) {
            return s;
        }
        if (busy != nullptr && *busy) return kNoLsn;
        lsn = append();
    }
    if (busy != nullptr && *busy) return kNoLsn;
    if (!lsn.ok()) {
        // Only the exhausted-bound case is the ring's: every other status
        // out of `Append` is the record's or the device's, and counting
        // those here would make the refusal counter unreadable.
        if (lsn.status().code() == StatusCode::kOutOfSpace) {
            ++stats_.ring_full_refusals;
            // A refused record after a mutation is the case fail-stop exists
            // for, whatever refused it (`wal/stream.hpp`).
            return stream_->FailStop(lsn.status());
        }
        return lsn.status();
    }
    const std::size_t record_bytes = EncodedRecordSize(payload.size());
    ++stats_.records_appended;
    stats_.bytes_appended += record_bytes;
    static_assert(sizeof(spec.type) == 1 && WalStats::kKindSlots == 256);
    ++stats_.kind_records[static_cast<std::size_t>(spec.type)];
    stats_.kind_bytes[static_cast<std::size_t>(spec.type)] += record_bytes;
    // The appending statement's own count (DF-Q12 (a)): this runs on the
    // appender's thread, where the task being polled is the statement's.
    sched::BookLogAppend(record_bytes);

    // One line per WAL record. Trace only: an append accompanies every
    // logged page mutation, so this is a per-mutation syscall when enabled.
    if (log_ != nullptr && log_->enabled(LogLevel::kTrace)) {
        log_->Trace("wal", std::string("append ") + RecordTypeName(spec.type) + " lsn=" +
                               std::to_string(lsn.value()) + " txn=" +
                               std::to_string(spec.txn_id) + " page=" +
                               std::to_string(spec.page_id) + " bytes=" +
                               std::to_string(EncodedRecordSize(payload.size())));
    }
    // DZ-S1: the page it names is owed a stamp before this thread suspends.
    NoteAppendAwaitingStamp(spec.type, spec.page_id, lsn.value());
    return lsn.value();
}

StatusOr<Lsn> WalManager::AppendRow(const RecordSpec& spec, std::span<const std::byte> payload) {
    const RecordType packed_kind = PackedRowKindOf(spec.type);
    // A row kind's payload is under a page: a tuple and its fixed fields, or
    // an undo record's tail. One that is not is declined by the encoder,
    // whose output must hold the verbatim size, and is logged as given,
    // which is always a correct record.
    std::array<std::byte, kPageSize> packed;
    if (packed_kind != RecordType::kInvalid) {
        if (spec.type == RecordType::kUpdateRow && stream_->update_delta()) {
            return AppendUpdateRowDelta(spec, payload);
        }
        const std::size_t packed_size = EncodePackedRowPayload(payload, packed);
        if (packed_size != 0) {
            return Append(RecordSpec{packed_kind, spec.txn_id, spec.page_id, spec.flags},
                          std::span<const std::byte>(packed).first(packed_size));
        }
    }
    return Append(spec, payload);
}

// **An update's record where the stream allows its delta form**
// (`kDeltaUpdateRow`): the shortest of the three is appended - the delta
// where its record is shorter than the packed one's, which it is unless the
// update zeroed bytes the before-image held; else the packed record; else
// the payload as given. A function of its own so that `AppendRow`'s frame
// stays one page buffer for every other kind.
StatusOr<Lsn> WalManager::AppendUpdateRowDelta(const RecordSpec& spec,
                                               std::span<const std::byte> payload) {
    std::array<std::byte, kPageSize> delta;
    std::array<std::byte, kPageSize> plain;  // the XOR's scratch first, then the packed form
    const std::size_t delta_size = EncodeDeltaUpdateRowPayload(payload, plain, delta);
    // The packed form is taken only where its record is no longer than the
    // delta's, so it is packed no further than that: most updates leave the
    // before-image packed twice over long before its end.
    const std::size_t packed_size =
        delta_size == 0 ? EncodePackedRowPayload(payload, plain)
                        : EncodePackedRowPayload(payload, plain, AlignToRecord(delta_size));
    if (delta_size != 0 && packed_size == 0) {
        return Append(
            RecordSpec{RecordType::kDeltaUpdateRow, spec.txn_id, spec.page_id, spec.flags},
            std::span<const std::byte>(delta).first(delta_size));
    }
    if (packed_size != 0) {
        return Append(
            RecordSpec{RecordType::kPackedUpdateRow, spec.txn_id, spec.page_id, spec.flags},
            std::span<const std::byte>(plain).first(packed_size));
    }
    return Append(spec, payload);
}

StatusOr<Lsn> WalManager::AppendRowOrStop(const RecordSpec& spec,
                                          std::span<const std::byte> payload) {
    auto lsn = AppendRow(spec, payload);
    if (!lsn.ok() && !stream_->stopped()) return stream_->FailStop(lsn.status());
    return lsn;
}

StatusOr<WalManager::LoggedPageImage> WalManager::LogPageImage(
    PageId page_id, std::span<const std::byte, kPageSize> page) {
    // Packed first, on this stack: the caller holds the page exclusive, so
    // the bytes packed are the bytes that would have been logged verbatim.
    std::array<std::byte, kPackedImageMaxPayload> packed;
    const std::size_t packed_size = EncodeShortestPageImage(page, packed);
    const bool is_packed = packed_size != 0;
    const std::span<const std::byte> payload =
        is_packed ? std::span<const std::byte>(packed).first(packed_size)
                  : std::span<const std::byte>(page);
    auto lsn = Append(RecordSpec{is_packed ? RecordType::kPackedPageImage
                                           : RecordType::kFullPageImage,
                                 kNoTxnId, page_id},
                      payload);
    if (!lsn.ok()) return lsn.status();
    return LoggedPageImage{lsn.value(), EncodedRecordSize(payload.size())};
}

StatusOr<Lsn> WalManager::Commit(std::uint64_t txn_id, DurabilityClass durability) {
    auto lsn = Append({RecordType::kTxnCommit, txn_id, kInvalidPageId, 0});
    if (!lsn.ok()) {
        return lsn.status();
    }

    switch (durability) {
        case DurabilityClass::kStrict: {
            // D1 and D2 share a durability point; only the batching
            // differs, so this is the same sync the drain would do - just
            // now, on this task's stack, instead of at the next tick.
            //
            // **The commit's durability wait, taken without a park**: booked
            // here because the dispatcher's park, the other `commit.wal_flush`
            // site, is never reached by a commit that syncs inline (EG-S1).
            // The scope waits on nothing and decides nothing.
            sched::WaitScope wait(stats::WaitEvent::kCommitWalFlush, lsn.value(),
                                  static_cast<std::uint32_t>(DurabilityClass::kStrict));
            // **The record is appended and its sync failed: the engine does
            // not know the outcome** (EL-S1, `txn.md` §6). Its bytes may be
            // on the platter, and the log has stopped, so no `TXN_ABORT`
            // after them can be made durable either: a restart may replay
            // the transaction as a winner. The caller still aborts it for
            // this run.
            if (Status s = Sync(); !s.ok()) {
                return Status::UnknownOutcome(
                    "the commit record of transaction " + std::to_string(txn_id) +
                    " was appended and its sync failed, so it may be durable: " + s.message());
            }
            ++stats_.strict_commits;
            break;
        }

        case DurabilityClass::kGroup:
            ++pending_group_commits_;
            highest_group_commit_lsn_ = lsn.value();
            ++stats_.group_commits;
            break;

        case DurabilityClass::kRelaxed:
            // Acknowledged as soon as it is in the ring; the drain bounds
            // how long it can stay there.
            ++stats_.relaxed_commits;
            break;
    }
    return lsn.value();
}

StatusOr<Lsn> WalManager::StageStrictCommit(std::uint64_t txn_id) {
    auto lsn = Append({RecordType::kTxnCommit, txn_id, kInvalidPageId, 0});
    if (!lsn.ok()) return lsn.status();
    ++pending_group_commits_;
    highest_group_commit_lsn_ = lsn.value();
    ++stats_.strict_commits;
    return lsn.value();
}

StatusOr<Lsn> WalManager::Abort(std::uint64_t txn_id) {
    return Append({RecordType::kTxnAbort, txn_id, kInvalidPageId, 0});
}

bool WalManager::GroupSyncIsInlineNow() noexcept {
    if (!inline_while_fast_) return false;
    if (handoff_left_ == 0) return true;
    // Counted in syncs the writer finished, not in drain passes: a pass asks
    // again for a sync already in flight.
    const std::uint64_t synced = writer_->syncs();
    const std::uint64_t since = synced - writer_syncs_seen_;
    writer_syncs_seen_ = synced;
    handoff_left_ -= static_cast<std::uint32_t>(std::min<std::uint64_t>(since, handoff_left_));
    if (handoff_left_ != 0) return false;
    // The run is over. **Not while the writer has a sync in flight**: this
    // thread's would wait for it at the stream's gate, and the reactor would
    // be held for two. One more batch is the writer's instead - a few times
    // at most, so a writer that is never idle cannot keep the run forever.
    if (!writer_->idle() && probe_waits_ < kProbeWaits) {
        ++probe_waits_;
        handoff_left_ = 1;
        return false;
    }
    probe_waits_ = 0;
    return true;
}

bool WalManager::DrainForIdlePolicy(Status* drained) {
    const bool staged_commit_is_work = StagedCommitIsWork();
    *drained = DrainOnce();
    return staged_commit_is_work || last_drain_synced_inline_;
}

Status WalManager::SyncGroupInline() {
    const sched::MonoTimeNs began = clock_.Now();
    const Status synced = Sync();
    last_drain_synced_inline_ = true;
    if (clock_.Now() - began > kInlineSyncBudgetNs) {
        // The device has turned: the next run of batches is the writer's,
        // and a longer one each time it turns out still slow.
        handoff_left_ = handoff_penalty_;
        handoff_penalty_ = std::min(handoff_penalty_ * 2, kMaxGroupHandoffSyncs);
        writer_syncs_seen_ = writer_->syncs();
        inline_clean_run_ = 0;
    } else if (++inline_clean_run_ >= kInlineForgiveRun) {
        handoff_penalty_ = kGroupHandoffSyncs;
    }
    return synced;
}

Status WalManager::DrainOnce() {
    last_drain_synced_inline_ = false;
    // A stopped log takes no drain: every sync would be refused and logged
    // as a failure on every tick, for the life of the process
    // (`wal/stream.hpp`'s fail-stop).
    if (stream_->stopped()) return Status::OK();
    // **What this pass waited on the stream latch** (BQ-S1, H5): this
    // thread's own slot, read before and after. The drain is synchronous on
    // its core's thread, so nothing else writes that slot's stream-latch
    // wait in between; every return below is covered by the guard.
    struct DrainLatchWait {
        std::uint64_t before = Contention::MineWaitNs(LatchKind::kWalStream);
        ~DrainLatchWait() {
            const std::uint64_t after = Contention::MineWaitNs(LatchKind::kWalStream);
            if (after != before) Contention::Add(Tally::kWalDrainLatchWaitNs, after - before);
        }
    } drain_latch_wait;
    // BA-R0's drain count: a pass taken while a group commit waits on it.
    if (HasPendingGroupCommits()) Contention::Add(Tally::kDrainPassesPending);
    // GC-S1: the first drain after a commit parked is where its `w1_drain`
    // ends (`BeginCommitWait`). One clock read a parked commit at most.
    if (commit_parked_since_drain_) {
        commit_parked_since_drain_ = false;
        drain_began_ns_[drain_epoch_ % kDrainEpochs] = stream_->spans().Now();
        ++drain_epoch_;
    }
    // **First, close what somebody else's sync already made durable.**
    // Under a shared stream this core's commit records can reach the
    // platter on another core's sync or the writer's, and the batch
    // bookkeeping is this manager's alone - without this the count would
    // stay open until this core happened to sync for itself.
    ResolveBatches();

    // **The free-tick test skips a peer**: on an attached manager
    // `appended_lsn()` is the instance's append point, which core 0 moves
    // constantly, so the equality would almost never hold; a peer only closes its own batches (the
    // `ResolveBatches` above) and asks for a sync if somebody is parked.
    //
    // **On core 0 this test is deliberately over the *whole log*, and it
    // must stay that way.** `appended_lsn()` there includes every peer's
    // staged bytes, which is the *only* thing bounding a peer's `relaxed`
    // loss window: core 0 cannot take this early-out while any peer has bytes
    // unflushed, so it reaches the D3 branch and flushes them within one
    // `relaxed_flush_interval_ns`. Making it symmetric would leave every
    // peer's relaxed data unbounded, silently and with no test failing.
    // **It has a second dependant since CZ-S3**: a cadence checkpoint whose
    // tried flush was skipped (`TryRequestSyncNow`) leaves its bytes staged,
    // and this flush is what makes them durable when nothing else does.
    if (!attached() && appended_lsn() == durable_lsn()) {
        return Status::OK();  // nothing to do; a tick must be free
    }
    if (pending_group_commits_ > 0) {
        // Someone is parked on this. On an owning manager it is performed
        // here, on the reactor, for the reason Sync() gives: a waiter pays
        // for a hand-off.
        //
        // **On an attached manager it is asked for and not waited on.**
        // The waiter is a parked task polling `IsDurable`, not this tick,
        // and a drain that blocked would hold the whole reactor - every
        // other session on this core - for another thread's `fdatasync`.
        // The batch closes on a later tick, at the `ResolveBatches` above.
        //
        // **An owning manager hands it over too once the writer kicks**
        // (BA-R4 part 1; the BA-S4 census measured the inline sync far slower
        // than the writer's). Without a kick the parked committer would wait
        // out an idle block, so an owner with no registry - every in-process
        // rig - syncs inline. **A one-core instance has a registry since
        // FA-S4 and hands its sync over only while the device is slow**
        // (`SyncGroupInlineWhileFast`): the hand-off costs a batch two
        // thread wake-ups, which a sync of 0.2 ms does not earn.
        if (attached()) return RequestSyncNow();
        if (!KicksDurableWaiters()) return Sync();
        return GroupSyncIsInlineNow() ? SyncGroupInline() : RequestSyncNow();
    }

    // **The loss window is the log's, and under one stream the log has one
    // drain that bounds it** - core 0's, which runs on the same cadence
    // (`expeditor.cpp`) and cannot skip a peer's bytes, for the reason the
    // early-out above gives. So an attached manager does not take this
    // branch at all: a peer's flush would carry core 0's staged bytes and
    // force syncs above the coalescing a single drain exists to get.
    if (attached()) {
        return Status::OK();
    }

    // No commit is waiting, so the only thing forcing a sync is the D3
    // loss-window bound - and **nobody is waiting for it**. That is what
    // makes it the writer thread's: the fsync leaves this thread entirely,
    // and the statement that would have been charged for it keeps running
    // (it was `relaxed`'s p99 stall). `RequestSyncNow` is that hand-off, and its
    // no-writer arm is the inline sync a writerless manager still owes.
    if (clock_.Now() - last_sync_ns_ >= config_.relaxed_flush_interval_ns) {
        // No flush counting here: `RequestSyncNow` counts its own on both
        // arms (the writerless one through `Sync`).
        if (Status s = RequestSyncNow(); !s.ok()) {
            return s;
        }
        ++stats_.interval_syncs;
    }
    return Status::OK();
}

}  // namespace kds::wal
