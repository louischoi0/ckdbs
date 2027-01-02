#include "kds/txn/trx_id.hpp"

#include <string>

#include "kds/base/contention.hpp"

namespace kds::txn {

namespace {

Status Exhausted(std::uint64_t at) {
    return Status::OutOfRange("transaction id space exhausted at " + std::to_string(at) +
                              "; ids are never wrapped");
}

}  // namespace

StatusOr<TrxIdRange> TrxIdSequence::Carve(std::uint64_t count) {
    if (count == 0) {
        // Refused rather than answered with a zero-width range, which
        // `ReserveBlock` would turn into a window `Next()` issues straight
        // past.
        return Status::InvalidArgument("a transaction-id block of 0 ids was asked for");
    }
    // BA-R0's carve count and longest carve: the wait for the latch and the
    // raise under it.
    const StallTimer stall(Tally::kCarves, Longest::kCarveNs);
    // **The read and the raise are one step under the latch** (AT-S10b):
    // every core's sequence carves from this one superblock, and a read
    // outside it would let two cores read one high-water and carve the same
    // block. Taken from the **superblock's** high-water, not from this
    // sequence's `next_`: another core's carve raises it above this window.
    LatchGuard hold(superblock_latch_);
    const std::uint64_t first = superblock_.next_trx_id();
    if (first > kMaxTrxId) return Exhausted(first);
    // Clamped at the top of the space rather than allowed past it: the last
    // block is whatever is left, and it is still a block.
    const std::uint64_t left = kMaxTrxId + 1 - first;
    const std::uint64_t taken = count < left ? count : left;
    if (Status s = superblock_.SetNextTrxId(first + taken); !s.ok()) return s;
    return TrxIdRange{first, taken};
}

Status TrxIdSequence::ReserveBlock() {
    if (next_ > kMaxTrxId) return Exhausted(next_);
    auto carved = Carve(kTrxIdBlockSize);
    if (!carved.ok()) return carved.status();
    next_ = carved.value().first;
    ceiling_ = carved.value().first + carved.value().count;
    ++windows_installed_;
    return Status::OK();
}

Status TrxIdSequence::BurnWindow() {
    // `ReserveBlock()` unconditional: it is already the one place a window
    // is replaced, and burning is calling it while the current window still
    // has room, which is the whole of the mechanism.
    const std::uint64_t dropped = remaining();
    Status s = ReserveBlock();
    if (s.ok()) {
        ++window_burns_;
        window_burned_ids_ += dropped;
    }
    return s;
}

StatusOr<std::uint64_t> TrxIdSequence::Next() {
    if (next_ >= ceiling_) {
        if (Status s = ReserveBlock(); !s.ok()) return s;
    }
    if (next_ > kMaxTrxId) return Exhausted(next_);
    return next_++;
}

}  // namespace kds::txn
