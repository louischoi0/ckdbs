#pragma once

// SCHED-AA-001-S0 SPIKE - NOT LANDED (the order's R1, R5). Counters only: nothing here changes what a
// reactor, a kicker or a waiter does. Read through `sys.meta`'s section `sched_aa_spike`, every figure
// the instance's (summed over cores), cumulative since the process started.
//
// What it reads (the order's S0 row):
//   H1  kick-to-poll latency by cause and by whether the destination slept:
//         - a kicker stamps (time, slept) into the destination's per-cause slot, first stamp wins;
//         - the reactor takes the slots after every PollReady (`OnPollReturn`), and for a kick that found
//           it sleeping books kick -> PollReady's return (`wake_lat`);
//         - the first task of that cause resumed from its park books kick -> resume (`kick_to_poll`)
//           and, for a slept kick, PollReady's return -> resume (`wake_to_poll`);
//         - a lock waiter books its own slot's flip -> resume, same core and cross core (`lock_flip`).
//   H5  futile kicks: the WAL writer classes each core it kicks by the lowest LSN that core's parked
//       durability waits wait for against the watermark before and after the pass; the reactor counts a
//       stamp no resumed task claimed in the round that saw it (`unclaimed`), and a block a kick ended
//       after which the round resumed no parked task and ran no other (`kick_wake_nothing`).
//   A resumed task's place in its round: polls before it, and the round's time before it spent in polls
//       of tasks resumed from a park (`before_woken`) and in every other poll that ran (`before_fresh`).
//   Idle blocks by what ended them: timeout, a kick, another fd, both; each with its duration.
//
// One writer a word unless marked: a core's reactor writes its own `Core`, kickers write `kick_slot`,
// `kicks` and the writer's block with atomic RMWs.

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <ctime>
#include <string>
#include <vector>

namespace kds::sched::spike {

inline constexpr std::size_t kCores = 64;

enum Cause : std::uint8_t { kDurable = 0, kLock, kPageRead, kCeiling, kOther, kCauseCount };
inline constexpr std::array<const char*, kCauseCount> kCauseNames = {"durable", "lock", "page_read",
                                                                    "ceiling", "other"};

// How the iteration's PollReady ended.
enum End : std::uint8_t { kNoBlock = 0, kTimeout, kKick, kFd, kKickFd, kEndCount };
inline constexpr std::array<const char*, kEndCount> kEndNames = {"noblock", "timeout", "kick", "fd",
                                                                "kick_fd"};

inline std::uint64_t NowNs() noexcept {
    timespec ts{};
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return static_cast<std::uint64_t>(ts.tv_sec) * 1'000'000'000ull +
           static_cast<std::uint64_t>(ts.tv_nsec);
}

inline void Bump(std::atomic<std::uint64_t>& v, std::uint64_t d = 1) noexcept {
    v.store(v.load(std::memory_order_relaxed) + d, std::memory_order_relaxed);
}

// Bucket k holds [2^k, 2^(k+1)); 0 falls in bucket 0. One writer.
inline constexpr std::size_t kBuckets = 40;
struct Hist {
    std::atomic<std::uint64_t> n{0};
    std::atomic<std::uint64_t> sum{0};
    std::atomic<std::uint64_t> max{0};
    std::array<std::atomic<std::uint64_t>, kBuckets> b{};
    void Add(std::uint64_t v) noexcept {
        Bump(n);
        Bump(sum, v);
        if (v > max.load(std::memory_order_relaxed)) max.store(v, std::memory_order_relaxed);
        const std::size_t k = static_cast<std::size_t>(std::bit_width(v | 1)) - 1;
        Bump(b[k < kBuckets ? k : kBuckets - 1]);
    }
};

struct alignas(64) Core {
    // ---- written by kickers, any thread ----
    std::array<std::atomic<std::uint64_t>, kCauseCount> kick_slot{};  // (ns << 1) | slept; 0: empty
    std::array<std::array<std::atomic<std::uint64_t>, 2>, kCauseCount> kicks{};  // [cause][slept]

    // ---- the reactor's own ----
    alignas(64) std::array<std::uint64_t, kCauseCount> pending{};  // the slots as last taken
    std::uint64_t wake_ns = 0;  // this iteration's PollReady return
    End end = kNoBlock;
    int after_futile = 0;
    std::uint64_t round_start_ns = 0;
    std::uint64_t round_polls = 0;
    std::uint64_t round_fresh_polls = 0;
    std::uint64_t round_fresh_ns = 0;
    std::uint64_t round_woken_ns = 0;
    std::uint64_t round_resumes = 0;
    bool cur_resumed = false;

    std::array<Hist, kCauseCount> wake_lat;                     // slept kick -> PollReady return
    std::array<std::array<Hist, 2>, kCauseCount> kick_to_poll;  // [cause][slept]: kick -> resume
    std::array<Hist, kCauseCount> wake_to_poll;                 // PollReady return -> resume
    std::array<std::array<std::atomic<std::uint64_t>, 2>, kCauseCount> unclaimed{};  // [cause][slept]
    std::array<std::array<std::atomic<std::uint64_t>, kEndCount>, kCauseCount> resumes{};
    std::array<std::atomic<std::uint64_t>, kCauseCount> resumes_no_stamp{};
    std::array<Hist, kCauseCount> place_polls;         // polls before the resumed task in its round
    std::array<Hist, kCauseCount> before_fresh_polls;  // of them, polls that ran and were no resume
    std::array<Hist, kCauseCount> before_fresh_ns;
    std::array<Hist, kCauseCount> before_woken_ns;
    std::array<Hist, kCauseCount> since_round_ns;  // FZ-S1's `resumed`, by cause
    std::array<Hist, 2> lock_flip;                 // a lock slot's flip -> its waiter's resume: [cross]
    std::array<Hist, kEndCount> block_ns;          // an idle block's length by what ended it
    std::array<std::atomic<std::uint64_t>, 3> block_asked{};  // timeout asked: 1 ms, 2-9 ms, 10 ms +
    std::array<std::atomic<std::uint64_t>, 32> kick_end_mask{};  // kick-ended blocks by stamps found
    std::array<std::atomic<std::uint64_t>, 32> futile_mask{};    // `kick_wake_nothing` by stamps found
    std::atomic<std::uint64_t> kick_wake_nothing{0};
    std::atomic<std::uint64_t> futile_then_block{0};
    std::atomic<std::uint64_t> rounds{0};
    std::atomic<std::uint64_t> rounds_with_resume{0};
    std::atomic<std::uint64_t> rounds_budget_hit{0};
};

struct Writer {
    std::atomic<std::uint64_t> passes{0};          // KickDurableWaiters rounds with a registry
    std::atomic<std::uint64_t> passes_kicking{0};  // of them, rounds that kicked a core
    // A kicked core by its lowest waited LSN: [0] not under the new watermark (futile by H5's
    // reading), [1] made durable by this pass, [2] already durable before it; then [slept].
    std::array<std::array<std::atomic<std::uint64_t>, 2>, 3> kicks{};
    // lowest LSN + 1 a core's parked durability waits wait for; 0: none. Written by the core.
    std::array<std::atomic<std::uint64_t>, kCores> min_wait{};
};

inline std::array<Core, kCores> g_cores;
inline Writer g_writer;

struct KickCtx {
    Cause cause = kOther;
    int klass = -1;  // the writer's class of this kick, -1 elsewhere
};
inline thread_local KickCtx tl_kick;
struct KickScope {
    KickCtx saved;
    explicit KickScope(Cause c, int klass = -1) noexcept : saved(tl_kick) { tl_kick = {c, klass}; }
    ~KickScope() { tl_kick = saved; }
    KickScope(const KickScope&) = delete;
    KickScope& operator=(const KickScope&) = delete;
};

// A kicker, before it returns: `t` read before the idle word's RMW.
inline void OnKick(std::uint32_t core, std::uint64_t t, bool slept) noexcept {
    if (core >= kCores) return;
    Core& c = g_cores[core];
    const KickCtx k = tl_kick;
    c.kicks[k.cause][slept ? 1 : 0].fetch_add(1, std::memory_order_relaxed);
    std::uint64_t empty = 0;
    c.kick_slot[k.cause].compare_exchange_strong(empty, (t << 1) | (slept ? 1u : 0u),
                                                 std::memory_order_relaxed);
    if (k.klass >= 0) {
        g_writer.kicks[static_cast<std::size_t>(k.klass)][slept ? 1 : 0].fetch_add(
            1, std::memory_order_relaxed);
    }
}

// The reactor, once PollReady returned and its idle word is cleared.
inline void OnPollReturn(std::uint32_t core, bool blocked, int timeout_ms, std::uint64_t block_ns,
                         bool waker_fired, std::size_t other_fds) noexcept {
    if (core >= kCores) return;
    Core& c = g_cores[core];
    const std::uint64_t now = NowNs();
    End end = kNoBlock;
    if (blocked) {
        end = waker_fired ? (other_fds != 0 ? kKickFd : kKick) : (other_fds != 0 ? kFd : kTimeout);
        c.block_ns[end].Add(block_ns);
        Bump(c.block_asked[timeout_ms <= 1 ? 0 : (timeout_ms < 10 ? 1 : 2)]);
        if (c.after_futile > 0) {
            Bump(c.futile_then_block);
            c.after_futile = 0;
        }
    } else if (c.after_futile > 0) {
        --c.after_futile;
    }
    c.end = end;
    c.wake_ns = now;
    unsigned mask = 0;
    for (std::size_t i = 0; i < kCauseCount; ++i) {
        std::uint64_t v = c.kick_slot[i].load(std::memory_order_relaxed);
        if (v != 0) v = c.kick_slot[i].exchange(0, std::memory_order_relaxed);
        c.pending[i] = v;
        if (v == 0) continue;
        mask |= 1u << i;
        const std::uint64_t t = v >> 1;
        if ((v & 1) != 0 && blocked && now > t) c.wake_lat[i].Add(now - t);
    }
    if (end == kKick || end == kKickFd) Bump(c.kick_end_mask[mask]);
}

inline void OnRoundBegin(std::uint32_t core) noexcept {
    if (core >= kCores) return;
    Core& c = g_cores[core];
    c.round_start_ns = NowNs();
    c.round_polls = 0;
    c.round_fresh_polls = 0;
    c.round_fresh_ns = 0;
    c.round_woken_ns = 0;
    c.round_resumes = 0;
}

inline void OnPollBegin(std::uint32_t core) noexcept {
    if (core < kCores) g_cores[core].cur_resumed = false;
}

inline void OnPollEnd(std::uint32_t core, std::uint64_t spent_ns, bool advanced) noexcept {
    if (core >= kCores) return;
    Core& c = g_cores[core];
    ++c.round_polls;
    if (c.cur_resumed) {
        c.round_woken_ns += spent_ns;
    } else if (advanced) {
        c.round_fresh_ns += spent_ns;
        ++c.round_fresh_polls;
    }
}

// A task parked inside a wait scope is resumed (`WaitOnPollEnter`'s scoped branch).
inline void OnResume(std::uint32_t core, Cause cause) noexcept {
    if (core >= kCores) return;
    Core& c = g_cores[core];
    const std::uint64_t now = NowNs();
    c.cur_resumed = true;
    ++c.round_resumes;
    Bump(c.resumes[cause][c.end]);
    std::uint64_t v = c.pending[cause];
    const bool from_snapshot = v != 0;
    // A kick that landed inside this round, after the slots were taken.
    if (v == 0 && c.kick_slot[cause].load(std::memory_order_relaxed) != 0) {
        v = c.kick_slot[cause].exchange(0, std::memory_order_relaxed);
    }
    c.pending[cause] = 0;
    if (v != 0) {
        const bool slept = (v & 1) != 0;
        const std::uint64_t t = v >> 1;
        if (now > t) c.kick_to_poll[cause][slept ? 1 : 0].Add(now - t);
        if (slept && from_snapshot && (c.end == kKick || c.end == kKickFd) && now > c.wake_ns) {
            c.wake_to_poll[cause].Add(now - c.wake_ns);
        }
    } else {
        Bump(c.resumes_no_stamp[cause]);
    }
    c.place_polls[cause].Add(c.round_polls);
    c.before_fresh_polls[cause].Add(c.round_fresh_polls);
    c.before_fresh_ns[cause].Add(c.round_fresh_ns);
    c.before_woken_ns[cause].Add(c.round_woken_ns);
    if (now > c.round_start_ns) c.since_round_ns[cause].Add(now - c.round_start_ns);
}

inline void OnRoundEnd(std::uint32_t core, bool budget_hit) noexcept {
    if (core >= kCores) return;
    Core& c = g_cores[core];
    Bump(c.rounds);
    if (c.round_resumes != 0) Bump(c.rounds_with_resume);
    if (budget_hit) Bump(c.rounds_budget_hit);
    unsigned mask = 0;
    for (std::size_t i = 0; i < kCauseCount; ++i) {
        if (c.pending[i] == 0) continue;
        mask |= 1u << i;
        Bump(c.unclaimed[i][c.pending[i] & 1]);
        c.pending[i] = 0;
    }
    if (c.end == kKick && c.round_resumes == 0 && c.round_fresh_polls == 0) {
        Bump(c.kick_wake_nothing);
        Bump(c.futile_mask[mask]);
        c.after_futile = 2;
    }
}

// A lock waiter resumed on a slot: `flip_ns` the slot's flip (0: none), `flip_core` its flipper's.
inline void OnLockResume(std::uint32_t core, std::uint64_t flip_ns, std::uint32_t flip_core) noexcept {
    if (core >= kCores || flip_ns == 0) return;
    const std::uint64_t now = NowNs();
    if (now > flip_ns) g_cores[core].lock_flip[flip_core == core ? 0 : 1].Add(now - flip_ns);
}

// A core's parked durability waits, for the writer's class of a kick. The calling thread is the core's.
inline thread_local std::vector<std::uint64_t> tl_durable_waits;
inline void PublishMinWait(std::uint32_t core) noexcept {
    if (core >= kCores) return;
    std::uint64_t min = 0;
    for (const std::uint64_t lsn : tl_durable_waits) {
        if (min == 0 || lsn + 1 < min) min = lsn + 1;
    }
    g_writer.min_wait[core].store(min, std::memory_order_relaxed);
}
inline void OnDurableEnter(std::uint32_t core, std::uint64_t lsn) noexcept {
    tl_durable_waits.push_back(lsn);
    PublishMinWait(core);
}
inline void OnDurableLeave(std::uint32_t core, std::uint64_t lsn) noexcept {
    const auto it = std::find(tl_durable_waits.begin(), tl_durable_waits.end(), lsn);
    if (it != tl_durable_waits.end()) tl_durable_waits.erase(it);
    PublishMinWait(core);
}
// The writer's class of a kick to `core` (`Writer::kicks`), -1 where the core registered no LSN.
inline int ClassOfDurableKick(std::uint32_t core, std::uint64_t before, std::uint64_t after) noexcept {
    if (core >= kCores) return -1;
    const std::uint64_t min = g_writer.min_wait[core].load(std::memory_order_relaxed);
    if (min == 0) return -1;
    const std::uint64_t lsn = min - 1;  // durable when the watermark is above it
    if (after <= lsn) return 0;
    return before <= lsn ? 1 : 2;
}

// ` key=value` tokens for `sys.meta`.
inline std::string Dump() {
    std::string out;
    const auto kv = [&out](const std::string& k, std::uint64_t v) {
        out += " spk_" + k + "=" + std::to_string(v);
    };
    const auto hist = [&kv](const std::string& name, const auto& pick) {
        std::uint64_t n = 0, sum = 0, max = 0;
        std::array<std::uint64_t, kBuckets> b{};
        for (const Core& c : g_cores) {
            const Hist& h = pick(c);
            n += h.n.load(std::memory_order_relaxed);
            sum += h.sum.load(std::memory_order_relaxed);
            max = std::max(max, h.max.load(std::memory_order_relaxed));
            for (std::size_t i = 0; i < kBuckets; ++i) b[i] += h.b[i].load(std::memory_order_relaxed);
        }
        kv(name + "_n", n);
        kv(name + "_sum", sum);
        kv(name + "_max", max);
        for (std::size_t i = 0; i < kBuckets; ++i) {
            if (b[i] != 0) kv(name + "_b" + std::to_string(i), b[i]);
        }
    };
    const auto sum = [&kv](const std::string& name, const auto& pick) {
        std::uint64_t v = 0;
        for (const Core& c : g_cores) v += pick(c).load(std::memory_order_relaxed);
        kv(name, v);
    };
    static constexpr std::array<const char*, 2> kSlept = {"busy", "slept"};
    for (std::size_t i = 0; i < kCauseCount; ++i) {
        const std::string cause = kCauseNames[i];
        for (std::size_t s = 0; s < 2; ++s) {
            sum("kicks_" + cause + "_" + kSlept[s], [=](const Core& c) -> const auto& { return c.kicks[i][s]; });
            sum("unclaimed_" + cause + "_" + kSlept[s],
                [=](const Core& c) -> const auto& { return c.unclaimed[i][s]; });
            hist("kick_to_poll_" + cause + "_" + kSlept[s],
                 [=](const Core& c) -> const Hist& { return c.kick_to_poll[i][s]; });
        }
        hist("wake_lat_" + cause, [=](const Core& c) -> const Hist& { return c.wake_lat[i]; });
        hist("wake_to_poll_" + cause, [=](const Core& c) -> const Hist& { return c.wake_to_poll[i]; });
        for (std::size_t e = 0; e < kEndCount; ++e) {
            sum("resumes_" + cause + "_" + kEndNames[e],
                [=](const Core& c) -> const auto& { return c.resumes[i][e]; });
        }
        sum("resumes_no_stamp_" + cause, [=](const Core& c) -> const auto& { return c.resumes_no_stamp[i]; });
        hist("place_polls_" + cause, [=](const Core& c) -> const Hist& { return c.place_polls[i]; });
        hist("before_fresh_polls_" + cause,
             [=](const Core& c) -> const Hist& { return c.before_fresh_polls[i]; });
        hist("before_fresh_ns_" + cause, [=](const Core& c) -> const Hist& { return c.before_fresh_ns[i]; });
        hist("before_woken_ns_" + cause, [=](const Core& c) -> const Hist& { return c.before_woken_ns[i]; });
        hist("since_round_ns_" + cause, [=](const Core& c) -> const Hist& { return c.since_round_ns[i]; });
    }
    hist("lock_flip_same", [](const Core& c) -> const Hist& { return c.lock_flip[0]; });
    hist("lock_flip_cross", [](const Core& c) -> const Hist& { return c.lock_flip[1]; });
    for (std::size_t e = 1; e < kEndCount; ++e) {
        hist(std::string("block_ns_") + kEndNames[e], [=](const Core& c) -> const Hist& { return c.block_ns[e]; });
    }
    static constexpr std::array<const char*, 3> kAsked = {"1ms", "2to9ms", "10ms"};
    for (std::size_t a = 0; a < 3; ++a) {
        sum(std::string("block_asked_") + kAsked[a], [=](const Core& c) -> const auto& { return c.block_asked[a]; });
    }
    for (std::size_t m = 0; m < 32; ++m) {
        std::uint64_t k = 0, f = 0;
        for (const Core& c : g_cores) {
            k += c.kick_end_mask[m].load(std::memory_order_relaxed);
            f += c.futile_mask[m].load(std::memory_order_relaxed);
        }
        if (k != 0) kv("kick_end_mask_" + std::to_string(m), k);
        if (f != 0) kv("futile_mask_" + std::to_string(m), f);
    }
    sum("kick_wake_nothing", [](const Core& c) -> const auto& { return c.kick_wake_nothing; });
    sum("futile_then_block", [](const Core& c) -> const auto& { return c.futile_then_block; });
    sum("rounds", [](const Core& c) -> const auto& { return c.rounds; });
    sum("rounds_with_resume", [](const Core& c) -> const auto& { return c.rounds_with_resume; });
    sum("rounds_budget_hit", [](const Core& c) -> const auto& { return c.rounds_budget_hit; });
    kv("writer_passes", g_writer.passes.load(std::memory_order_relaxed));
    kv("writer_passes_kicking", g_writer.passes_kicking.load(std::memory_order_relaxed));
    static constexpr std::array<const char*, 3> kClass = {"not_covered", "covered_new", "covered_before"};
    for (std::size_t k = 0; k < 3; ++k) {
        for (std::size_t s = 0; s < 2; ++s) {
            kv(std::string("writer_kick_") + kClass[k] + "_" + kSlept[s],
               g_writer.kicks[k][s].load(std::memory_order_relaxed));
        }
    }
    return out;
}

}  // namespace kds::sched::spike
