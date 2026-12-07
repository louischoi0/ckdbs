#include "kds/wal/memory_log_device.hpp"

#include <algorithm>
#include <vector>
#include <string>

namespace kds::wal {

StatusOr<std::unique_ptr<MemoryLogDevice>> MemoryLogDevice::Create(std::uint64_t segment_size) {
    if (segment_size == 0) {
        return Status::InvalidArgument("MemoryLogDevice: segment_size must be non-zero");
    }
    return std::unique_ptr<MemoryLogDevice>(new MemoryLogDevice(segment_size));
}

Status MemoryLogDevice::CreateSegment(std::uint64_t segment_no, std::span<const std::byte> header) {
    std::lock_guard<std::mutex> guard(mutex_);
    if (power_lost_) return Status::IoError("MemoryLogDevice: the power is lost");
    if (segment_no != base_.size()) {
        return Status::InvalidArgument("MemoryLogDevice: segments are created in order (expected " +
                                       std::to_string(base_.size()) + ", got " +
                                       std::to_string(segment_no) + ")");
    }
    if (adopted_from_ != kNoneAdopted) {
        return Status::InvalidArgument(
            "MemoryLogDevice: segment " + std::to_string(adopted_from_) +
            " was adopted and is not named yet; a sync names it before segment " +
            std::to_string(segment_no) + " is created");
    }
    if (!header.empty()) {
        if (auto failure = fail_next_write_.Take(); failure.has_value()) {
            ++stats_.injections_fired;
            return std::move(*failure);
        }
    }
    // The body built ahead, if any, was this number's: used or not, it is
    // not a later creation's.
    prepared_no_ = kNoneAdopted;
    base_.push_back(TakeBody(header));
    pending_.emplace_back();
    if (!header.empty()) {
        // Into the durable base, and the segment's existence with it.
        for (std::size_t i = 0; i < header.size(); ++i) base_.back()[i] = header[i];
        durable_end_ = base_.size();
    }
    ++stats_.segments_created;
    trace_.push_back({OpKind::kCreate, segment_no, 0, header.size()});
    return Status::OK();
}

MemoryLogDevice::Segment MemoryLogDevice::TakeBody(std::span<const std::byte> header) {
    // A whole header block or no take (P6): a shorter header would leave an
    // earlier segment's under the new one, and a creation with none is the
    // test double it always was.
    if (!pool_on_ || pool_.empty() || header.size() < kSegmentHeaderSize) {
        ++pool_counts_.built;
        return Segment{};
    }
    // The newest, as `FileLogDevice::TakePooled` takes (P5).
    Segment body = std::move(pool_.back());
    pool_.pop_back();
    ++pool_counts_.taken;
    return body;
}

void MemoryLogDevice::ResetPool() {
    pool_.clear();
    poolable_from_ = base_.size();
}

void MemoryLogDevice::BeginRun(BodyPool pool) {
    std::lock_guard<std::mutex> guard(mutex_);
    pool_on_ = pool == BodyPool::kOn;
    ResetPool();
}

BodyPoolCounts MemoryLogDevice::body_pool() const noexcept {
    std::lock_guard<std::mutex> guard(mutex_);
    BodyPoolCounts counts = pool_counts_;
    counts.held = pool_.size();
    return counts;
}

void MemoryLogDevice::PrepareSegment(std::uint64_t segment_no, std::span<const std::byte> header) {
    std::lock_guard<std::mutex> guard(mutex_);
    // Only a header-bearing body is anything here: with no zeroing to move,
    // a body without one is what `CreateSegment` makes anyway.
    if (power_lost_ || !prepare_ahead_ || header.empty() || segment_no != base_.size()) return;
    prepared_no_ = segment_no;
    prepared_header_.assign(header.begin(), header.end());
}

Adoption MemoryLogDevice::AdoptPrepared(std::uint64_t segment_no,
                                        std::span<const std::byte> header) {
    std::lock_guard<std::mutex> guard(mutex_);
    if (power_lost_ || prepared_no_ != segment_no || segment_no != base_.size() ||
        !std::ranges::equal(prepared_header_, header)) {
        return Adoption::kNotReady;
    }
    const std::uint64_t unnamed =
        adopted_from_ == kNoneAdopted ? 0 : base_.size() - adopted_from_;
    if (unnamed >= kMaxUnnamedSegments) return Adoption::kAtBound;
    // The header is in the base - the preparer synced it - and still lost
    // with the segment at any crash before its name (`DropUnnamed`).
    base_.push_back(TakeBody(header));
    pending_.emplace_back();
    for (std::size_t i = 0; i < header.size(); ++i) base_.back()[i] = header[i];
    if (adopted_from_ == kNoneAdopted) adopted_from_ = segment_no;
    prepared_no_ = kNoneAdopted;
    ++stats_.segments_adopted;
    trace_.push_back({OpKind::kAdopt, segment_no, 0, header.size()});
    return Adoption::kEntered;
}

void MemoryLogDevice::SetPrepareAhead(bool on) {
    std::lock_guard<std::mutex> guard(mutex_);
    prepare_ahead_ = on;
    if (!on) prepared_no_ = kNoneAdopted;
}

std::uint64_t MemoryLogDevice::named_end() const noexcept {
    std::lock_guard<std::mutex> guard(mutex_);
    return adopted_from_ == kNoneAdopted ? base_.size() : adopted_from_;
}

void MemoryLogDevice::CutNextNamingSync(std::uint64_t names) {
    std::lock_guard<std::mutex> guard(mutex_);
    cut_naming_sync_ = names;
}

void MemoryLogDevice::DropUnnamed() {
    prepared_no_ = kNoneAdopted;
    if (adopted_from_ == kNoneAdopted) return;
    base_.resize(adopted_from_);
    pending_.resize(adopted_from_);
    adopted_from_ = kNoneAdopted;
}

Status MemoryLogDevice::WriteAt(std::uint64_t segment_no, std::uint64_t offset,
                                std::span<const std::byte> in) {
    std::lock_guard<std::mutex> guard(mutex_);
    if (power_lost_) return Status::IoError("MemoryLogDevice: the power is lost");
    if (Status s =
            CheckSegmentRange(segment_no, offset, in.size(), first_, base_.size(), segment_size_);
        !s.ok()) {
        return s;
    }

    trace_.push_back({OpKind::kWrite, segment_no, offset, in.size()});

    if (auto failure = fail_next_write_.Take(); failure.has_value()) {
        ++stats_.injections_fired;
        return std::move(*failure);
    }

    std::size_t transferred = in.size();
    if (tear_next_write_.has_value()) {
        transferred = std::min(*tear_next_write_, in.size());
        tear_next_write_.reset();
        ++stats_.injections_fired;
    }

    for (std::size_t i = 0; i < transferred; ++i) {
        pending_[segment_no][offset + i] = in[i];
    }

    ++stats_.writes;
    stats_.bytes_written += transferred;
    return Status::OK();
}

Status MemoryLogDevice::ReadAt(std::uint64_t segment_no, std::uint64_t offset,
                               std::span<std::byte> out) {
    std::lock_guard<std::mutex> guard(mutex_);
    if (power_lost_) return Status::IoError("MemoryLogDevice: the power is lost");
    if (Status s =
            CheckSegmentRange(segment_no, offset, out.size(), first_, base_.size(), segment_size_);
        !s.ok()) {
        return s;
    }

    const Segment& pending = pending_[segment_no];
    const Segment& base = base_[segment_no];
    for (std::size_t i = 0; i < out.size(); ++i) {
        // Un-synced overlay first, then the durable base. Never-written
        // bytes read as zeroes, as a body `FileLogDevice` built does - or,
        // where the base was taken from the pool, as the retired segment's
        // bytes, as its pooled file does.
        if (auto it = pending.find(offset + i); it != pending.end()) {
            out[i] = it->second;
            continue;
        }
        auto it = base.find(offset + i);
        out[i] = it == base.end() ? std::byte{0} : it->second;
    }

    ++stats_.reads;
    trace_.push_back({OpKind::kRead, segment_no, offset, out.size()});
    return Status::OK();
}

Status MemoryLogDevice::Sync() {
    std::lock_guard<std::mutex> guard(mutex_);
    if (power_lost_) return Status::IoError("MemoryLogDevice: the power is lost");
    trace_.push_back({OpKind::kSync, 0, 0, 0});

    if (auto failure = fail_next_sync_.Take(); failure.has_value()) {
        ++stats_.injections_fired;
        return std::move(*failure);
    }

    // Merge the overlay down: cost proportional to bytes written since the
    // last sync, never to the log's history.
    for (std::size_t seg = 0; seg < pending_.size(); ++seg) {
        for (const auto& [offset, value] : pending_[seg]) {
            base_[seg][offset] = value;
        }
        pending_[seg].clear();
    }
    // **The writes first, then the names** (DY, P0.3): each adopted segment
    // in ascending order. The cut, when armed and there is something to
    // name, falls after the writes and after `names` of the names.
    if (adopted_from_ != kNoneAdopted) {
        const std::uint64_t unnamed = base_.size() - adopted_from_;
        const std::uint64_t names =
            cut_naming_sync_.has_value() ? std::min(*cut_naming_sync_, unnamed) : unnamed;
        for (std::uint64_t i = 0; i < names; ++i) {
            trace_.push_back({OpKind::kName, adopted_from_ + i, 0, 0});
        }
        stats_.segments_named += names;
        durable_end_ = adopted_from_ + names;
        adopted_from_ = names == unnamed ? kNoneAdopted : adopted_from_ + names;
        if (cut_naming_sync_.has_value()) {
            cut_naming_sync_.reset();
            ++stats_.injections_fired;
            power_lost_ = true;
            return Status::IoError("MemoryLogDevice: the power is lost (while naming)");
        }
    } else {
        durable_end_ = base_.size();
    }
    ++stats_.syncs;
    return Status::OK();
}

Status MemoryLogDevice::DetachBelow(std::uint64_t segment_no) {
    std::lock_guard<std::mutex> guard(mutex_);
    if (power_lost_) return Status::IoError("MemoryLogDevice: the power is lost");
    if (Status s = CheckDetachBound(segment_no, first_, base_.size()); !s.ok()) {
        return s;
    }
    if (segment_no > durable_end_) {
        return Status::InvalidArgument(
            "MemoryLogDevice: cannot detach below segment " + std::to_string(segment_no) +
            "; segments from " + std::to_string(durable_end_) + " are not durable yet");
    }
    trace_.push_back({OpKind::kDetach, segment_no, 0, 0});
    first_ = segment_no;
    return Status::OK();
}

Status MemoryLogDevice::ReclaimDetached() {
    std::lock_guard<std::mutex> guard(mutex_);
    if (power_lost_) return Status::IoError("MemoryLogDevice: the power is lost");
    trace_.push_back({OpKind::kReclaim, first_, 0, 0});
    for (std::uint64_t seg = durable_first_; seg < first_; ++seg) {
        // P2, P3: a segment this run built, while the pool has room, keeps
        // its durable bytes for a later segment; any other is emptied.
        if (pool_on_ && seg >= poolable_from_) {
            if (pool_.size() < kMaxPooledBodies) {
                pool_.push_back(std::move(base_[seg]));
                ++pool_counts_.pooled;
            } else {
                ++pool_counts_.overflow;
            }
        }
        base_[seg].clear();
        pending_[seg].clear();
    }
    stats_.segments_removed += first_ - durable_first_;
    durable_first_ = first_;
    return Status::OK();
}

// The injection setters take the lock too: a shared stream writes to this
// device while the writer thread syncs it, so arming a fault is a mutation
// like any other. No test arms one concurrently today; the lock is what
// makes that a supported use rather than an accident waiting.
void MemoryLogDevice::FailNextWrite(Status status, std::uint64_t skip) {
    std::lock_guard<std::mutex> guard(mutex_);
    fail_next_write_.Arm(std::move(status), skip);
}
void MemoryLogDevice::FailNextSync(Status status, std::uint64_t skip) {
    std::lock_guard<std::mutex> guard(mutex_);
    fail_next_sync_.Arm(std::move(status), skip);
}
void MemoryLogDevice::TearNextWrite(std::size_t prefix_bytes) {
    std::lock_guard<std::mutex> guard(mutex_);
    tear_next_write_ = prefix_bytes;
}

void MemoryLogDevice::LosePower() noexcept {
    std::lock_guard<std::mutex> guard(mutex_);
    power_lost_ = true;
}

void MemoryLogDevice::ClearInjections() noexcept {
    std::lock_guard<std::mutex> guard(mutex_);
    fail_next_write_.Clear();
    fail_next_sync_.Clear();
    tear_next_write_.reset();
    cut_naming_sync_.reset();
}

void MemoryLogDevice::Crash() {
    std::lock_guard<std::mutex> guard(mutex_);
    power_lost_ = false;
    DropUnnamed();
    // Everything un-synced dies: the overlay whole, and the segments
    // created since the last sync with it. A detach that was never reclaimed
    // never happened.
    base_.resize(durable_end_);
    pending_.clear();
    pending_.resize(durable_end_);
    first_ = durable_first_;
    ResetPool();
}

std::uint64_t MemoryLogDevice::UnsyncedBytes() const noexcept {
    std::lock_guard<std::mutex> guard(mutex_);
    // Below the first unnamed segment only (the header's note).
    const std::size_t end = adopted_from_ == kNoneAdopted
                                ? pending_.size()
                                : static_cast<std::size_t>(adopted_from_);
    std::uint64_t total = 0;
    for (std::size_t seg = 0; seg < end; ++seg) total += pending_[seg].size();
    return total;
}

void MemoryLogDevice::Crash(std::uint64_t keep_bytes) {
    // ---- H2: the prefix crash --------------------------------------------
    //
    // `Crash()` above drops the whole overlay, which is what a power loss
    // does to writes the device never started. It is **not** what the loss
    // does to the write it interrupted: that one had begun, so a prefix of
    // it reached the platter and the rest did not. `sim/faults.hpp` records
    // the absence of this primitive as the reason torn injection waits, and
    // `recovery_undo.cpp`'s H1 case is a state only this can produce -
    // a log whose readable prefix ends *between* two records of one
    // statement, which `Crash()` cannot express because it cuts only where
    // a `Sync()` already was.
    //
    // **The order is (segment, offset) ascending, which is append order.**
    // A log is written sequentially, so the unsynced bytes form one run and
    // "the first `keep_bytes` of it" is exactly the image an interrupted
    // flush leaves. Sorting per segment rather than assuming a dense range
    // because the overlay is a sparse map: a segment written at 0 and at
    // 4096 with a hole between has two entries, not 4097, and the hole is
    // not bytes that survived.
    //
    // What is deliberately **not** modelled is a hole in the middle - later
    // records durable while an earlier one is not. `faults.hpp` argues that
    // case is unrealistic for a power cut, and this primitive keeps that
    // scope: the cut is a suffix truncation, never a scatter. What `wal.md`
    // §4.2 does write against it - the open zeroing past the tail - is
    // pinned by a cell that plants the hole by hand (`wal_stream_test.cpp`).
    std::lock_guard<std::mutex> guard(mutex_);
    power_lost_ = false;
    // **An adopted, unnamed segment goes whole, whatever the cut kept**
    // (DY): its bytes are in a temporary file, which no mount reads. They
    // are the highest of the unsynced run, so the prefix below is unchanged
    // by their going.
    DropUnnamed();
    std::uint64_t kept = 0;
    for (std::size_t seg = 0; seg < pending_.size(); ++seg) {
        Segment& segment = pending_[seg];
        if (kept >= keep_bytes) {
            segment.clear();
            continue;
        }
        if (segment.size() <= keep_bytes - kept) {
            kept += segment.size();
            continue;  // this whole segment's unsynced bytes survive
        }
        // The segment the cut falls inside: keep its lowest offsets.
        std::vector<std::uint64_t> offsets;
        offsets.reserve(segment.size());
        for (const auto& [offset, value] : segment) offsets.push_back(offset);
        std::sort(offsets.begin(), offsets.end());
        const std::size_t survivors = static_cast<std::size_t>(keep_bytes - kept);
        for (std::size_t i = survivors; i < offsets.size(); ++i) segment.erase(offsets[i]);
        kept = keep_bytes;
    }
    // A segment created since the last sync but left with no surviving
    // bytes never existed as far as the next mount is concerned - the same
    // reading `Crash()` gives, applied to the tail this cut produced.
    while (base_.size() > durable_end_ && pending_.back().empty()) {
        base_.pop_back();
        pending_.pop_back();
    }
    first_ = durable_first_;
    ResetPool();
}

}  // namespace kds::wal
