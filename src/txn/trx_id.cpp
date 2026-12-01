#include "kds/txn/trx_id.hpp"

#include <algorithm>
#include <cassert>
#include <limits>
#include <string>

#include "kds/base/contention.hpp"

namespace kds::txn {

namespace {

// A rate times a duration, held at the top of the range: the product only
// ever feeds a clamp or a comparison.
std::uint64_t SaturatingMul(std::uint64_t a, std::uint64_t b) noexcept {
    if (a != 0 && b > std::numeric_limits<std::uint64_t>::max() / a) {
        return std::numeric_limits<std::uint64_t>::max();
    }
    return a * b;
}

// `first + count`, held at the top of the id space as `Raise` holds a block.
std::uint64_t CeilingAt(std::uint64_t first, std::uint64_t count) noexcept {
    const std::uint64_t ceiling = first + count;
    return ceiling > kMaxTrxId + 1 || ceiling < first ? kMaxTrxId + 1 : ceiling;
}

}  // namespace

void TrxIdSequence::SetLead(TrxIdLead* lead) noexcept {
    lead_ = lead;
    if (lead == nullptr) return;
    assert(next_ == ceiling_ && "SetLead after an id was issued");
    LatchGuard hold(superblock_latch_);
    next_ = ceiling_ = lead->carve;
}

Status TrxIdSequence::SettleLeadLocked() {
    TrxIdLead& lead = *lead_;
    if (!lead.pending.has_value() || !lead.pending->ticket.has_value()) return Status::OK();
    if (!staged_.done(*lead.pending->ticket)) return Status::OK();
    const Status synced = staged_.result(*lead.pending->ticket);
    // Durable only on a sync that succeeded. A failed one leaves the ceiling
    // raised in memory - the safe direction, as a failed carve does - and
    // the room where it was. A target the lead has since moved above
    // (`Rebase`) adds nothing either: `durable` is already past it, as it is
    // past every raise made before the rebase.
    if (synced.ok() && lead.pending->target > lead.durable) lead.durable = lead.pending->target;
    lead.pending.reset();
    return synced;
}

StatusOr<TrxIdRange> TrxIdSequence::TakeWindow() {
    TrxIdLead& lead = *lead_;
    for (;;) {
        std::uint64_t raised_to = 0;
        {
            LatchGuard hold(superblock_latch_);
            if (Status s = SettleLeadLocked(); !s.ok()) return s;
            if (lead.carve > kMaxTrxId) {
                return Status::OutOfRange("transaction id space exhausted at " +
                                          std::to_string(lead.carve) + "; ids are never wrapped");
            }
            // The last window is whatever is left of the space, as the last
            // block is.
            const std::uint64_t count = CeilingAt(lead.carve, kTrxIdBlockSize) - lead.carve;
            if (lead.room() >= count) {
                const TrxIdRange window{lead.carve, count};
                lead.carve += count;
                lead.taken += count;
                return window;
            }
            // **No durable room: this core makes it**, on its own path, as a
            // carve always could - the maintainer was late, or was never
            // asked (the first id of an instance, before its first tick).
            // Raised by the floor lead and no more: sizing is the
            // maintainer's. Where a raise of its is in flight the ceiling
            // already stands at its target, and the persist below makes all
            // of that durable.
            lead.Rebase(superblock_.next_trx_id());
            const std::uint64_t target = CeilingAt(lead.carve, kTrxIdLeadFloor);
            if (superblock_.next_trx_id() < target) {
                if (Status s = superblock_.SetNextTrxId(target); !s.ok()) return s;
            }
            // Whatever the image holds now is what the persist below writes.
            raised_to = lead.high = superblock_.next_trx_id();
            ++lead.raises_inline;
            // A raise was in flight and lost to this window: the device is
            // slower than the lead it was given (trx_id.hpp). Once a raise.
            if (lead.pending.has_value() && !lead.pending->lost) {
                lead.pending->lost = true;
                if (lead.stretch < kMaxTrxIdLeadStretch) lead.stretch *= 2;
            }
        }
        if (persist_ != nullptr) {
            const StallTimer stall(Tally::kCarves, Longest::kCarveNs);
            if (Status s = persist_(); !s.ok()) return s;
        }
        LatchGuard hold(superblock_latch_);
        if (raised_to > lead.durable) lead.durable = raised_to;
    }
}

Status TrxIdSequence::MaintainLead(std::uint64_t period_ns) {
    if (lead_ == nullptr) return Status::OK();
    TrxIdLead& lead = *lead_;
    std::uint64_t target = 0;
    {
        LatchGuard hold(superblock_latch_);
        if (Status s = SettleLeadLocked(); !s.ok()) return s;
        const std::uint64_t since = lead.taken - lead.taken_at_tick;
        lead.taken_at_tick = lead.taken;
        lead.per_tick_q8 = (lead.per_tick_q8 * 3 + (since << 8)) / 4;
        if (lead.pending.has_value()) return Status::OK();
        const std::uint64_t rate =
            period_ns == 0 ? 0 : (SaturatingMul(lead.per_tick_q8, 1'000'000'000ULL) / period_ns) >> 8;
        const std::uint64_t low = std::max(
            kTrxIdBlockSize,
            SaturatingMul(SaturatingMul(rate, kTrxIdLeadLowWaterSeconds), lead.stretch));
        if (lead.room() > low || lead.carve > kMaxTrxId) return Status::OK();
        lead.Rebase(superblock_.next_trx_id());
        const std::uint64_t supply = std::clamp(
            SaturatingMul(SaturatingMul(rate, kTrxIdLeadSupplySeconds), lead.stretch),
            kTrxIdLeadFloor, kMaxTrxIdLead);
        target = CeilingAt(lead.carve, supply);
        if (target <= lead.durable) return Status::OK();  // the top of the space
        if (superblock_.next_trx_id() < target) {
            if (Status s = superblock_.SetNextTrxId(target); !s.ok()) return s;
        }
        lead.high = superblock_.next_trx_id();
        lead.pending = TrxIdLead::Pending{target, std::nullopt, false};
        ++lead.raises_ahead;
    }
    // Outside the latch: both persists encode the superblock under it. The
    // raise and the page write are this reactor's; `Carve`'s wait for the
    // sync is not made where the data-sync thread takes it.
    const StallTimer stall(Tally::kCarves, Longest::kCarveNs);
    if (!staged_.stage) {
        const Status persisted = persist_ != nullptr ? persist_() : Status::OK();
        LatchGuard hold(superblock_latch_);
        if (persisted.ok() && target > lead.durable) lead.durable = target;
        lead.pending.reset();
        return persisted;
    }
    auto ticket = staged_.stage();
    LatchGuard hold(superblock_latch_);
    if (!ticket.ok()) {
        lead.pending.reset();  // the raise stays in memory; the next tick asks again
        return ticket.status();
    }
    if (lead.pending.has_value()) lead.pending->ticket = ticket.value();
    return Status::OK();
}

StatusOr<TrxIdRange> TrxIdSequence::Carve(std::uint64_t count) {
    // BA-R0's carve count and longest carve: the latched raise and the
    // persist, which is the whole stall a carve puts on its reactor.
    const StallTimer stall(Tally::kCarves, Longest::kCarveNs);
    auto raised = Raise(count);
    if (!raised.ok()) return raised.status();
    if (persist_ != nullptr) {
        // **Raised in memory first, then made durable, and not rolled back
        // on failure.** The asymmetry is deliberate and it only errs one
        // way: a lost persist leaves the in-memory ceiling *above* the
        // durable one, so the next carve starts higher and burns the
        // difference. Ids are never gapless and a burned one costs nothing.
        // The reverse - lowering the ceiling after a failed write - is what
        // would reissue an id, and invariant 12 has no room for that.
        if (Status s = persist_(); !s.ok()) return s;
    }
    return raised;
}

StatusOr<TrxIdRange> TrxIdSequence::Raise(std::uint64_t count) {
    if (count == 0) {
        // Refused rather than answered with a zero-width range, which
        // `InstallWindow` would turn into a window `Next()` issues straight
        // past.
        return Status::InvalidArgument("a transaction-id block of 0 ids was asked for");
    }
    std::uint64_t first = 0;
    std::uint64_t ceiling = 0;
    {
        // **The read and the raise are one step under the latch** (AT-S10b):
        // every core's sequence carves from this one superblock, and a read
        // outside it would let two cores read one high-water and carve the
        // same block. Taken from the **superblock's** high-water, not from
        // this sequence's `next_`, for the same reason: another core's carve
        // raises it above this core's window, and reserving from `next_`
        // would compute a ceiling *below* the durable one, which
        // `SetNextTrxId` refuses to write.
        LatchGuard hold(superblock_latch_);
        first = superblock_.next_trx_id();
        if (first > kMaxTrxId) {
            return Status::OutOfRange("transaction id space exhausted at " +
                                      std::to_string(first) + "; ids are never wrapped");
        }
        // Clamped at the top of the space rather than allowed to overflow
        // past it: the last block is whatever is left, and it is still a
        // block.
        ceiling = CeilingAt(first, count);
        if (Status s = superblock_.SetNextTrxId(ceiling); !s.ok()) return s;
    }
    return TrxIdRange{first, ceiling - first};
}

void TrxIdSequence::InstallWindow(TrxIdRange window) noexcept {
    next_ = window.first;
    ceiling_ = window.first + window.count;
    ++windows_installed_;
}

Status TrxIdSequence::ReserveBlock() {
    if (next_ > kMaxTrxId) {
        return Status::OutOfRange("transaction id space exhausted at " + std::to_string(next_) +
                                  "; ids are never wrapped");
    }
    // **A served instance's window is cut from the lead** (FA-S4): durable
    // already, so installing it is the whole of the work.
    if (lead_ != nullptr) {
        auto window = TakeWindow();
        if (!window.ok()) return window.status();
        // The carve point only rises, and `SetLead` put this cursor on it.
        assert(window.value().first >= next_ && "a window cut below this core's cursor");
        InstallWindow(window.value());
        return Status::OK();
    }

    // A block the early carve staged and whose sync is not yet known done
    // (DZ-S3): made durable here, on this path, as a carve here always is.
    if (pending_.has_value()) {
        if (!staged_.done(pending_->ticket)) {  // pending only where `persist_` is set
            const StallTimer stall(Tally::kCarves, Longest::kCarveNs);
            if (Status s = persist_(); !s.ok()) return s;
        } else if (Status s = staged_.result(pending_->ticket); !s.ok()) {
            pending_.reset();
            return s;
        }
        ahead_ = pending_->block;
        pending_.reset();
    }
    // The block carved ahead, if a tick got there first (BA-S13): durable
    // already, so installing it is the whole of the work.
    if (ahead_.has_value()) {
        InstallWindow(*ahead_);
        ahead_.reset();
        return Status::OK();
    }
    auto carved = Carve(kTrxIdBlockSize);
    if (!carved.ok()) return carved.status();
    InstallWindow(carved.value());
    return Status::OK();
}

Status TrxIdSequence::BurnWindow() {
    // `ReserveBlock()` unconditional: it is already the one place a window
    // is replaced, and a carved block is already durable before it is
    // returned. Burning is calling it while the current window still has
    // room, which is the whole of the mechanism - with any block carved
    // ahead dropped first, so the burn carves above every id this core has.
    // Every id the burn drops: the window's, and a block ahead's or a
    // pending one's.
    const std::uint64_t dropped = remaining() + (ahead_.has_value() ? ahead_->count : 0) +
                                  (pending_.has_value() ? pending_->block.count : 0);
    ahead_.reset();
    pending_.reset();  // its ids burned with the block ahead's
    Status s = ReserveBlock();
    if (s.ok()) {
        ++window_burns_;
        window_burned_ids_ += dropped;
    }
    return s;
}

Status TrxIdSequence::CarveAheadIfLow() {
    // With a lead there is no block to carve ahead: the next window is a cut
    // from room the maintainer keeps durable (`MaintainLead`).
    if (lead_ != nullptr) return Status::OK();
    if (pending_.has_value()) {
        // The staged block's sync (DZ-S3): ahead once done, dropped on a
        // failure - its ids burned - and asked again at the next tick.
        if (!staged_.done(pending_->ticket)) return Status::OK();
        const Status synced = staged_.result(pending_->ticket);
        if (synced.ok()) ahead_ = pending_->block;
        pending_.reset();
        return synced;
    }
    if (ahead_.has_value() || remaining() > kTrxIdBlockSize / 4) return Status::OK();
    if (!staged_.stage || persist_ == nullptr) {
        auto carved = Carve(kTrxIdBlockSize);
        if (!carved.ok()) return carved.status();
        ahead_ = carved.value();
        return Status::OK();
    }
    // The raise and the page write on this reactor, the sync on the
    // data-sync thread: what `Carve` waits for here is no longer waited for.
    const StallTimer stall(Tally::kCarves, Longest::kCarveNs);
    auto raised = Raise(kTrxIdBlockSize);
    if (!raised.ok()) return raised.status();
    auto ticket = staged_.stage();
    if (!ticket.ok()) return ticket.status();  // the raise stays: a burn, the safe direction
    pending_ = Pending{raised.value(), ticket.value()};
    return Status::OK();
}

StatusOr<std::uint64_t> TrxIdSequence::Next() {
    if (next_ >= ceiling_) {
        if (Status s = ReserveBlock(); !s.ok()) return s;
    }
    if (next_ > kMaxTrxId) {
        return Status::OutOfRange("transaction id space exhausted at " + std::to_string(next_) +
                                  "; ids are never wrapped");
    }
    return next_++;
}

}  // namespace kds::txn
