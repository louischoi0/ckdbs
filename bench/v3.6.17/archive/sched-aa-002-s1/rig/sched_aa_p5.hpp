#pragma once

// SCHED-AA-001-S2 SPIKE, carried to SCHED-AA-002-S0 with H6's counter - NOT LANDED (SCHED-AA-002-R1). P5: the WAL writer kicks a core only where
// one of its parked durability waits became durable, by the census's §4
// (`instructions/v3.6.0/sched-aa-001-s0-census.md`): each core's slot is one word, the lowest LSN its
// parked durability waits wait for (`g_writer.min_wait`, S0's, written by the core alone, stored before
// `EnterDurableWait`'s fence), and the writer compares it, after its own fence, against the higher of the
// writer's and the stream's durable marks (§4 item 7).
//
// One binary carries both arms. Arm A is today's rule (a core whose count is above 0 is kicked); arm B is
// the slot's rule. The arm is the presence of a flag file the writer's thread looks for once every 64 kick
// rounds; the count and the slot are both kept in both arms, so a switch at any instant leaves each rule's
// own fence argument whole. Every counter is the writer thread's or one core's own, read through
// `sys.meta`'s section `sched_aa_spike` as `spk_p5_*`.
//
// Beside it: a server-side latency histogram of the two `CALL` transaction types and of an explicit
// transaction's `COMMIT`, at 16 buckets an octave, because the driver reports percentiles a run and the
// arms alternate inside one run.

#include <unistd.h>

#include <string_view>

#include "kds/sched/sched_aa_spike.hpp"

namespace kds::sched::spike::p5 {

inline constexpr const char* kFlagPath = "/home/ukjin/bench-runs/sched-aa-002/s0/p5.on";

// The stream's durable mark: set by `WalManager::StartWriter` before the writer's thread exists.
inline const void* g_stream = nullptr;
inline std::uint64_t (*g_stream_mark)(const void*) = nullptr;
inline std::uint64_t StreamMark() noexcept { return g_stream_mark != nullptr ? g_stream_mark(g_stream) : 0; }

// ---- SCHED-AA-002-S1: the writer's self-ask (arms `B+flushask`, `A+ask`), the presence of a second flag file.
// After a pass whose sync succeeded and whose kick round ran, the writer tries a flush of the instance's ring
// (`WalStream::TryFlush`: busy answered, never waited on) and asks itself for the stream's flushed point where it is
// above the mark it just published. Safe by the snapshot rule: every byte below `flushed_lsn()` was written before
// the read (`WalManager::RequestSyncNowMaybeTried`'s own rule). Set beside `g_stream`: the tried flush and the
// flushed point read after it; `*busy` the flush's answer, `*ok` false on a stopped or failed stream.
inline constexpr const char* kAskPath = "/home/ukjin/bench-runs/sched-aa-002/s1/ask.on";
inline std::uint64_t (*g_flush_ask)(const void*, bool* busy, bool* ok) = nullptr;
// The writer's published mark (its `durable_` after a successful sync), for H6's `no_round` breakdown.
inline std::atomic<std::uint64_t> g_writer_published{0};
struct AskStat {
    std::atomic<bool> on{false};
    std::atomic<std::uint64_t> switches{0};
    std::atomic<std::uint64_t> passes{0};   // passes that tried the flush and read the point
    std::atomic<std::uint64_t> busy{0};     // the flush answered busy (latch held or a flush in flight)
    std::atomic<std::uint64_t> failed{0};   // a stopped or failed stream: nothing asked
    std::atomic<std::uint64_t> moved{0};    // the point was above the published mark: the writer asked itself
    std::atomic<std::uint64_t> bytes{0};    // of them, the bytes asked beyond the published mark
    std::atomic<std::uint64_t> none{0};     // the point was not above the published mark
};
inline AskStat g_ask;

// The writer's thread, once a pass; the flag file looked for once every 64 passes.
inline bool PollAsk() noexcept {
    static thread_local std::uint32_t n = 0;
    bool on = g_ask.on.load(std::memory_order_relaxed);
    if ((n++ & 63u) == 0) {
        const bool now = ::access(kAskPath, F_OK) == 0;
        if (now != on) {
            g_ask.on.store(now, std::memory_order_relaxed);
            Bump(g_ask.switches);
            on = now;
        }
    }
    return on;
}

// The writer's thread, after a successful pass's kick round: the LSN it asks itself for, or 0 for none.
inline std::uint64_t FlushAsk(std::uint64_t published) noexcept {
    if (!PollAsk() || g_flush_ask == nullptr) return 0;
    Bump(g_ask.passes);
    bool busy = false, ok = true;
    const std::uint64_t point = g_flush_ask(g_stream, &busy, &ok);
    if (!ok) {
        Bump(g_ask.failed);
        return 0;
    }
    if (busy) Bump(g_ask.busy);
    if (point <= published) {
        Bump(g_ask.none);
        return 0;
    }
    Bump(g_ask.moved);
    Bump(g_ask.bytes, point - published);
    return point;
}

struct Stat {
    std::atomic<bool> on{false};
    std::atomic<std::uint64_t> switches{0};
    // [arm]: 0 today's rule, 1 the slot's.
    std::array<std::atomic<std::uint64_t>, 2> rounds{};
    std::array<std::atomic<std::uint64_t>, 2> rounds_failed{};
    std::array<std::atomic<std::uint64_t>, 2> kicks{};             // kicks sent
    std::array<std::atomic<std::uint64_t>, 2> owed{};              // a slot the mark covers (or a failed sync)
    std::array<std::atomic<std::uint64_t>, 2> owed_stream_only{};  // of them, covered by the stream's mark alone
    std::array<std::atomic<std::uint64_t>, 2> not_owed{};          // a slot the mark does not cover
    std::array<std::atomic<std::uint64_t>, 2> count_no_slot{};     // count above 0, slot "none"
    std::array<std::atomic<std::uint64_t>, 2> slot_no_count{};     // a slot, count 0
    std::array<std::atomic<std::uint64_t>, 2> slot_no_count_owed{};
};
inline Stat g;

// The writer's thread, once a kick round.
inline bool PollMode() noexcept {
    static thread_local std::uint32_t n = 0;
    bool on = g.on.load(std::memory_order_relaxed);
    if ((n++ & 63u) == 0) {
        const bool now = ::access(kFlagPath, F_OK) == 0;
        if (now != on) {
            g.on.store(now, std::memory_order_relaxed);
            Bump(g.switches);
            on = now;
        }
    }
    return on;
}

// One core in a kick round: whether the round kicks it. `counted`: the core's count is above 0;
// `mine`: the writer's own mark after the pass; `mark`: the higher of it and the stream's, both read after
// the round's fence; `failed`: this pass's sync failed (every parked wait is owed its kick).
// ---- SCHED-AA-002-S0: H6's counter. The writer records every kick round (the mark it compared, its end,
// the cores it kicked) in a ring; a core's durable wait that resumes in a round whose block the timeout ended
// looks up the first round whose mark covered its LSN. Where that round ended before the block ended, a kick
// latched in the eventfd would have ended the block: such a round that did not kick the core is a lost kick.
inline thread_local std::uint64_t tl_round_mask = 0;  // the writer's: cores this round kicked
inline constexpr std::size_t kRing = 16384;
struct RoundRec {
    std::atomic<std::uint64_t> seq{0};  // 2r + 1 while written, 2r + 2 once round r is whole
    std::atomic<std::uint64_t> mark{0};
    std::atomic<std::uint64_t> end_ns{0};
    std::atomic<std::uint64_t> mask{0};
    std::atomic<std::uint64_t> arm{0};  // the round's arm: 0 today's rule, 1 the slot's
};
inline std::array<RoundRec, kRing> g_ring;
inline std::atomic<std::uint64_t> g_ring_head{0};  // rounds recorded
struct H6 {
    std::array<std::atomic<std::uint64_t>, 2> timeout_resumes{};  // durable leaves after a timeout-ended block
    std::array<std::atomic<std::uint64_t>, 2> covered_before{};   // the first covering round ended before it
    std::array<std::atomic<std::uint64_t>, 2> lost{};             // ... and did not kick the core
    std::array<std::atomic<std::uint64_t>, 2> covered_at_enter{}; // ... the round ran before the wait registered
    std::array<std::atomic<std::uint64_t>, 2> covered_after{};    // the first covering round ended after it
    std::array<std::atomic<std::uint64_t>, 2> no_round{};         // no recorded round covers the LSN
    std::array<std::atomic<std::uint64_t>, 2> aged{};             // the ring's oldest round already covers it
    std::array<std::atomic<std::uint64_t>, 2> torn{};
    // SCHED-AA-002-S1: `no_round`, by what covered the LSN when the wait ended (first match):
    std::array<std::atomic<std::uint64_t>, 2> nr_late_round{};  // a round recorded after the head was read covers it
    std::array<std::atomic<std::uint64_t>, 2> nr_writer{};      // the writer's published mark covers it, no round yet
    std::array<std::atomic<std::uint64_t>, 2> nr_stream{};      // the stream's durable mark alone covers it
    std::array<std::atomic<std::uint64_t>, 2> nr_neither{};     // none of the three covers it
};
inline H6 g_h6;

// SCHED-AA-002-S1: a `no_round` wait, booked by what covered `lsn` as it ended. The writer records a round after
// its kick loop, so a wait its kick round ended can leave before the round is recorded (`nr_late_round`,
// `nr_writer`); the stream's own syncs (a roll's, `WalStream::Sync`) move the stream's mark with no writer round
// (`nr_stream`).
inline void NoRound(std::size_t m, std::uint64_t lsn, std::uint64_t head) noexcept;

// The writer's thread, at a kick round's end.
inline void RecordRound(std::uint64_t mark, bool p5) noexcept {
    const std::uint64_t r = g_ring_head.load(std::memory_order_relaxed);
    RoundRec& e = g_ring[r % kRing];
    e.seq.store(2 * r + 1, std::memory_order_relaxed);
    std::atomic_thread_fence(std::memory_order_release);
    e.mark.store(mark, std::memory_order_relaxed);
    e.end_ns.store(NowNs(), std::memory_order_relaxed);
    e.mask.store(tl_round_mask, std::memory_order_relaxed);
    e.arm.store(p5 ? 1 : 0, std::memory_order_relaxed);
    e.seq.store(2 * r + 2, std::memory_order_release);
    g_ring_head.store(r + 1, std::memory_order_release);
    tl_round_mask = 0;
}

// Reads round r whole; false where the writer has overwritten or is writing it.
inline bool ReadRound(std::uint64_t r, std::uint64_t* mark, std::uint64_t* end_ns, std::uint64_t* mask,
                      std::uint64_t* arm = nullptr) noexcept {
    const RoundRec& e = g_ring[r % kRing];
    if (e.seq.load(std::memory_order_acquire) != 2 * r + 2) return false;
    *mark = e.mark.load(std::memory_order_relaxed);
    *end_ns = e.end_ns.load(std::memory_order_relaxed);
    *mask = e.mask.load(std::memory_order_relaxed);
    if (arm != nullptr) *arm = e.arm.load(std::memory_order_relaxed);
    std::atomic_thread_fence(std::memory_order_acquire);
    return e.seq.load(std::memory_order_relaxed) == 2 * r + 2;
}

// The core's thread, as a durable wait for `lsn` ends (`DurableWait`'s destructor). `enter_head`: the ring's head
// read after the wait registered (after `EnterDurableWait`'s fence): a round numbered above it began its kick loop
// after the registration, so its slot read saw the wait; one at or below it may not have.
inline void OnDurableLeaveH6(std::uint32_t core, std::uint64_t lsn, std::uint64_t enter_head) noexcept;

inline bool Decide(bool p5, std::uint32_t core, bool counted, std::uint64_t mine, std::uint64_t mark,
                   bool failed) noexcept {
    const std::uint64_t min = core < kCores ? g_writer.min_wait[core].load(std::memory_order_relaxed) : 0;
    const std::size_t m = p5 ? 1 : 0;
    bool owed = false;
    if (min != 0) {
        const std::uint64_t lsn = min - 1;  // durable when the mark is above it (`WalDurability::IsDurable`)
        owed = failed || mark > lsn;
        if (owed) {
            Bump(g.owed[m]);
            if (!failed && mine <= lsn) Bump(g.owed_stream_only[m]);
        } else {
            Bump(g.not_owed[m]);
        }
        if (!counted) {
            Bump(g.slot_no_count[m]);
            if (owed) Bump(g.slot_no_count_owed[m]);
        }
    } else if (counted) {
        Bump(g.count_no_slot[m]);
    }
    const bool kick = p5 ? owed : counted;
    if (kick) Bump(g.kicks[m]);
    if (kick && core < 64) tl_round_mask |= std::uint64_t{1} << core;
    return kick;
}

inline void NoRound(std::size_t m, std::uint64_t lsn, std::uint64_t head) noexcept {
    Bump(g_h6.no_round[m]);
    const std::uint64_t now = g_ring_head.load(std::memory_order_acquire);
    std::uint64_t mark = 0, end_ns = 0, mask = 0;
    if (now > head && ReadRound(now - 1, &mark, &end_ns, &mask) && mark > lsn) {
        Bump(g_h6.nr_late_round[m]);
    } else if (g_writer_published.load(std::memory_order_acquire) > lsn) {
        Bump(g_h6.nr_writer[m]);
    } else if (StreamMark() > lsn) {
        Bump(g_h6.nr_stream[m]);
    } else {
        Bump(g_h6.nr_neither[m]);
    }
}

inline void OnDurableLeaveH6(std::uint32_t core, std::uint64_t lsn, std::uint64_t enter_head) noexcept {
    if (core >= kCores) return;
    const Core& c = g_cores[core];
    if (!c.cur_resumed || c.end != kTimeout) return;
    const std::size_t m = g.on.load(std::memory_order_relaxed) ? 1 : 0;
    Bump(g_h6.timeout_resumes[m]);
    const std::uint64_t head = g_ring_head.load(std::memory_order_acquire);
    if (head == 0) {
        NoRound(m, lsn, head);
        return;
    }
    // Keep a margin from the writer's next slot so a read is rarely torn.
    std::uint64_t lo = head > kRing - 64 ? head - (kRing - 64) : 0;
    std::uint64_t hi = head;  // first round with mark > lsn lies in [lo, hi]; hi == head: none
    std::uint64_t mark = 0, end_ns = 0, mask = 0;
    if (!ReadRound(lo, &mark, &end_ns, &mask)) {
        Bump(g_h6.torn[m]);
        return;
    }
    if (mark > lsn) {
        if (lo != 0) {  // round 0 is the first ever; any later one may have a covering round before it
            Bump(g_h6.aged[m]);
            return;
        }
        hi = lo;
    } else {
        while (hi - lo > 1) {
            const std::uint64_t mid = lo + (hi - lo) / 2;
            if (!ReadRound(mid, &mark, &end_ns, &mask)) {
                Bump(g_h6.torn[m]);
                return;
            }
            if (mark > lsn) hi = mid; else lo = mid;
        }
        if (hi == head) {
            NoRound(m, lsn, head);
            return;
        }
    }
    std::uint64_t arm = 0;
    if (!ReadRound(hi, &mark, &end_ns, &mask, &arm)) {
        Bump(g_h6.torn[m]);
        return;
    }
    if (end_ns < c.wake_ns) {
        const std::size_t ra = arm != 0 ? 1 : 0;  // the covering round's arm, which a lost kick is booked to
        Bump(g_h6.covered_before[ra]);
        if (hi <= enter_head) {
            Bump(g_h6.covered_at_enter[ra]);
        } else if ((mask & (std::uint64_t{1} << core)) == 0) {
            Bump(g_h6.lost[ra]);
        }
    } else {
        Bump(g_h6.covered_after[m]);
    }
}

// ---- a statement's latency, server side: its first dispatch to its end, in microseconds ----
enum Kind : std::uint8_t { kNewOrder = 0, kPayment, kCommit, kKindCount };
inline constexpr std::array<const char*, kKindCount> kKindNames = {"no", "pay", "commit"};
// Buckets: 0..15 one microsecond each; above, 16 an octave: index 16 + (k - 4) * 16 + s holds
// [(16 + s) << (k - 4), (17 + s) << (k - 4)) for k = bit_width - 1 >= 4.
inline constexpr std::size_t kFine = 16 + 27 * 16;
inline std::size_t FineBucket(std::uint64_t us) noexcept {
    if (us < 16) return static_cast<std::size_t>(us);
    const unsigned k = static_cast<unsigned>(std::bit_width(us)) - 1;
    const std::size_t i = 16 + (k - 4) * 16 + static_cast<std::size_t>((us >> (k - 4)) & 15u);
    return i < kFine ? i : kFine - 1;
}
struct Lat {
    std::atomic<std::uint64_t> n{0};
    std::atomic<std::uint64_t> sum{0};
    std::atomic<std::uint64_t> refused{0};
    std::array<std::atomic<std::uint64_t>, kFine> b{};
};
inline std::array<std::array<Lat, kKindCount>, kCores> g_lat;

// The statement's end, on its core (`CommandDispatcher`'s statistics record).
inline void OnStatement(std::uint32_t core, std::string_view line, bool refused, std::uint64_t us) noexcept {
    if (core >= kCores) return;
    Kind kind;
    if (line.starts_with("CALL oc_no")) {
        kind = kNewOrder;
    } else if (line.starts_with("CALL oc_pay")) {
        kind = kPayment;
    } else if (line.starts_with("COMMIT")) {
        kind = kCommit;
    } else {
        return;
    }
    Lat& l = g_lat[core][kind];
    if (refused) {
        Bump(l.refused);
        return;
    }
    Bump(l.n);
    Bump(l.sum, us);
    Bump(l.b[FineBucket(us)]);
}

inline std::string Dump() {
    std::string out;
    const auto kv = [&out](const std::string& k, std::uint64_t v) {
        out += " spk_p5_" + k + "=" + std::to_string(v);
    };
    kv("on", g.on.load(std::memory_order_relaxed) ? 1 : 0);
    kv("switches", g.switches.load(std::memory_order_relaxed));
    static constexpr std::array<const char*, 2> kArm = {"a", "b"};
    for (std::size_t m = 0; m < 2; ++m) {
        const std::string arm = kArm[m];
        kv("rounds_" + arm, g.rounds[m].load(std::memory_order_relaxed));
        kv("rounds_failed_" + arm, g.rounds_failed[m].load(std::memory_order_relaxed));
        kv("kicks_" + arm, g.kicks[m].load(std::memory_order_relaxed));
        kv("owed_" + arm, g.owed[m].load(std::memory_order_relaxed));
        kv("owed_stream_only_" + arm, g.owed_stream_only[m].load(std::memory_order_relaxed));
        kv("not_owed_" + arm, g.not_owed[m].load(std::memory_order_relaxed));
        kv("count_no_slot_" + arm, g.count_no_slot[m].load(std::memory_order_relaxed));
        kv("slot_no_count_" + arm, g.slot_no_count[m].load(std::memory_order_relaxed));
        kv("slot_no_count_owed_" + arm, g.slot_no_count_owed[m].load(std::memory_order_relaxed));
        kv("h6_timeout_resumes_" + arm, g_h6.timeout_resumes[m].load(std::memory_order_relaxed));
        kv("h6_covered_before_" + arm, g_h6.covered_before[m].load(std::memory_order_relaxed));
        kv("h6_lost_" + arm, g_h6.lost[m].load(std::memory_order_relaxed));
        kv("h6_covered_at_enter_" + arm, g_h6.covered_at_enter[m].load(std::memory_order_relaxed));
        kv("h6_covered_after_" + arm, g_h6.covered_after[m].load(std::memory_order_relaxed));
        kv("h6_no_round_" + arm, g_h6.no_round[m].load(std::memory_order_relaxed));
        kv("h6_aged_" + arm, g_h6.aged[m].load(std::memory_order_relaxed));
        kv("h6_torn_" + arm, g_h6.torn[m].load(std::memory_order_relaxed));
        kv("h6_nr_late_round_" + arm, g_h6.nr_late_round[m].load(std::memory_order_relaxed));
        kv("h6_nr_writer_" + arm, g_h6.nr_writer[m].load(std::memory_order_relaxed));
        kv("h6_nr_stream_" + arm, g_h6.nr_stream[m].load(std::memory_order_relaxed));
        kv("h6_nr_neither_" + arm, g_h6.nr_neither[m].load(std::memory_order_relaxed));
    }
    kv("ask_on", g_ask.on.load(std::memory_order_relaxed) ? 1 : 0);
    kv("ask_switches", g_ask.switches.load(std::memory_order_relaxed));
    kv("ask_passes", g_ask.passes.load(std::memory_order_relaxed));
    kv("ask_busy", g_ask.busy.load(std::memory_order_relaxed));
    kv("ask_failed", g_ask.failed.load(std::memory_order_relaxed));
    kv("ask_moved", g_ask.moved.load(std::memory_order_relaxed));
    kv("ask_bytes", g_ask.bytes.load(std::memory_order_relaxed));
    kv("ask_none", g_ask.none.load(std::memory_order_relaxed));
    for (std::size_t k = 0; k < kKindCount; ++k) {
        const std::string name = std::string("lat_") + kKindNames[k];
        std::uint64_t n = 0, sum = 0, refused = 0;
        std::array<std::uint64_t, kFine> b{};
        for (const auto& core : g_lat) {
            const Lat& l = core[k];
            n += l.n.load(std::memory_order_relaxed);
            sum += l.sum.load(std::memory_order_relaxed);
            refused += l.refused.load(std::memory_order_relaxed);
            for (std::size_t i = 0; i < kFine; ++i) b[i] += l.b[i].load(std::memory_order_relaxed);
        }
        kv(name + "_n", n);
        kv(name + "_sum", sum);
        kv(name + "_refused", refused);
        for (std::size_t i = 0; i < kFine; ++i) {
            if (b[i] != 0) kv(name + "_f" + std::to_string(i), b[i]);
        }
    }
    return out;
}

}  // namespace kds::sched::spike::p5
