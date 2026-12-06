#pragma once

// SCHED-AA-001-S3 SPIKE - NOT LANDED (the order's R1, R5, R6). P4 (1): a `CALL` body gives its core back
// between two of its statements, as a walked write's slice boundary does (`AwaitWalkPause`), and is
// dispatched again from the statement it had reached.
//
// The bound is "a kick stands": the body pauses at a statement boundary (the one before its first statement
// included, where it holds no row) while a kick stamped on its core is unserved - S0's stamp of the cause
// (`sched_aa_spike.hpp`: `kick_slot`, first wins, and `pending`), newer than the body's last pause. A stamp
// is served where a parked task of its cause resumes (`OnResume` claims it) and is dropped at the end of
// the round after the one it landed in (`OnRoundEnd`), by when every task of the core was polled once. Between
// a body's pause and its next poll every other task of the core is polled once (the round's order is the
// queue's), so a stamp no newer than the pause triggers no second one.
//
// One binary carries three arms, set by two flag files the WAL writer's thread looks for once every 64 kick
// rounds (as P5's flag is, `sched_aa_p5.hpp`; P5's own flag stays absent, so the writer's kick is today's):
//   A  no flag      today's behaviour: the body runs every statement in one poll
//   B  p4.kd        the body pauses for the WAL writer's kick alone (a commit's resume: a short poll)
//   C  p4.k         the body pauses for a kick of any cause (a lock release's among them: the resumed
//                   waiter then runs its own body)
//
// The readings, kept in every arm (the order's S0 entry: "whose poll a kick waits for at a busy
// destination, whether that poll has a statement boundary to pause at, and what a pause adds to the body's
// holds"):
//   - `kick_at`: a kick that found its destination not sleeping, by what the destination was running, read
//     by the kicker from a byte the reactor publishes (between polls, a poll that is no call, a call's body
//     by type, a call's tail after its last statement);
//   - `to_boundary` / `to_end`: for a stamp that landed inside a poll, the time to the first statement
//     boundary after it and to the poll's end (equal where no boundary was left, counted `no_boundary`);
//   - a call's wall time from its BEGIN to its body's end and to its commit staged (the span its row locks
//     are held over), its polls' lengths, its pauses (before the first statement or later; by the cause
//     that stood), each pause's gap to the body's next poll, and the pauses during whose gap no parked task
//     resumed on the core.
// One writer a word: a core's reactor writes its own `PCore` but `kick_at` (kickers, atomic RMW). Read
// through `sys.meta`'s section `sched_aa_spike` as `spk_p4_*`, summed over cores.

#include <unistd.h>

#include <string_view>

#include "kds/sched/sched_aa_spike.hpp"

namespace kds::sched::spike::p4 {

inline constexpr const char* kFlagKd = "/home/ukjin/bench-runs/sched-aa-001/s3/p4.kd";
inline constexpr const char* kFlagK = "/home/ukjin/bench-runs/sched-aa-001/s3/p4.k";

enum Mode : std::uint8_t { kOff = 0, kDurableKick, kAnyKick, kModeCount };
inline constexpr std::array<const char*, kModeCount> kModeNames = {"a", "b", "c"};

// The poll's kind: a poll that entered no call, or the call's type.
enum Kind : std::uint8_t { kGeneric = 0, kNewOrder, kPayment, kOtherCall, kKindCount };
inline constexpr std::array<const char*, kKindCount> kKindNames = {"generic", "no", "pay", "othercall"};

// What a kick found a reactor that was not sleeping doing.
enum At : std::uint8_t {
    kBetween = 0,  // no task's poll: PollReady, an io handler, a timer, the post-task hook
    kAtGeneric,    // a poll that has entered no call
    kAtBody,       // + (kind - 1): a call's body, by type
    kAtTail = kAtBody + 3,  // + (kind - 1): after the body's last statement (its commit's stage)
    kAtCount = kAtTail + 3
};
inline constexpr std::array<const char*, kAtCount> kAtNames = {
    "between", "generic", "no_body", "pay_body", "othercall_body", "no_tail", "pay_tail", "othercall_tail"};

inline constexpr std::size_t kReadCauses = 2;  // the two causes timed inside a poll: kDurable, kLock

// A call's own state, kept on its `Session::TemplateCallRun`.
struct CallState {
    std::uint64_t begin_ns = 0;   // its BEGIN ran
    std::uint64_t served_ns = 0;  // its last pause: no stamp at or before it triggers another
    std::uint64_t pause_ns = 0;   // a pause is open
    std::uint64_t resume_seq = 0;
    std::uint32_t dispatches = 0;
    Kind kind = kGeneric;
};

struct alignas(64) PCore {
    std::atomic<std::uint8_t> at{kBetween};  // the reactor's; read by kickers
    std::array<std::array<std::atomic<std::uint64_t>, kAtCount>, kCauseCount> kick_at{};  // kickers'

    alignas(64) std::uint64_t poll_start_ns = 0;
    Kind kind = kGeneric;
    std::array<bool, kReadCauses> boundary_booked{};
    std::uint64_t resume_seq = 0;  // parked tasks resumed on this core
    std::array<std::array<Hist, kKindCount>, kReadCauses> to_boundary;
    std::array<std::array<Hist, kKindCount>, kReadCauses> to_end;
    std::array<std::array<std::atomic<std::uint64_t>, kKindCount>, kReadCauses> no_boundary{};
    std::array<Hist, kKindCount> poll_ns;       // a poll that entered a call, by its type
    std::array<Hist, kKindCount> body_ns;       // BEGIN -> the body's end
    std::array<Hist, kKindCount> hold_ns;       // BEGIN -> the commit staged
    std::array<Hist, kKindCount> pause_gap_ns;  // a pause -> the body's next poll
    std::array<Hist, kKindCount> dispatches;    // `HandleCall` entries a committed call
    std::array<std::atomic<std::uint64_t>, kKindCount> boundaries{};
    std::array<std::array<std::atomic<std::uint64_t>, 2>, kKindCount> pauses{};  // [0] before statement 0
    std::array<std::atomic<std::uint64_t>, kKindCount> pauses_nothing{};
    std::array<std::atomic<std::uint64_t>, kCauseCount> pauses_by_cause{};
    std::array<std::atomic<std::uint64_t>, kModeCount> pauses_by_mode{};
    std::array<std::atomic<std::uint64_t>, kKindCount> commits_refused{};
};

inline std::array<PCore, kCores> g;
inline std::atomic<std::uint8_t> g_mode{kOff};
inline std::atomic<std::uint64_t> g_switches{0};

// The WAL writer's thread, once a kick round.
inline void PollMode() noexcept {
    static thread_local std::uint32_t n = 0;
    if ((n++ & 63u) != 0) return;
    const Mode now = ::access(kFlagK, F_OK) == 0    ? kAnyKick
                     : ::access(kFlagKd, F_OK) == 0 ? kDurableKick
                                                    : kOff;
    if (now != g_mode.load(std::memory_order_relaxed)) {
        g_mode.store(now, std::memory_order_relaxed);
        Bump(g_switches);
    }
}

// A kicker, after the idle word's RMW.
inline void OnKick(std::uint32_t core, bool slept) noexcept {
    if (core >= kCores || slept) return;
    PCore& p = g[core];
    p.kick_at[tl_kick.cause][p.at.load(std::memory_order_relaxed)].fetch_add(1, std::memory_order_relaxed);
}

inline void OnPollBegin(std::uint32_t core) noexcept {
    if (core >= kCores) return;
    PCore& p = g[core];
    p.kind = kGeneric;
    p.boundary_booked = {};
    p.at.store(kAtGeneric, std::memory_order_relaxed);
    p.poll_start_ns = NowNs();
}

inline void OnPollEnd(std::uint32_t core) noexcept {
    if (core >= kCores) return;
    PCore& p = g[core];
    const Core& c = g_cores[core];
    p.at.store(kBetween, std::memory_order_relaxed);
    std::uint64_t now = 0;
    for (std::size_t i = 0; i < kReadCauses; ++i) {
        const std::uint64_t t = c.kick_slot[i].load(std::memory_order_relaxed) >> 1;
        if (t == 0 || t < p.poll_start_ns) continue;
        if (now == 0) now = NowNs();
        const std::uint64_t d = now > t ? now - t : 0;
        p.to_end[i][p.kind].Add(d);
        if (!p.boundary_booked[i]) {
            p.to_boundary[i][p.kind].Add(d);
            Bump(p.no_boundary[i][p.kind]);
        }
    }
    if (p.kind != kGeneric) {
        if (now == 0) now = NowNs();
        p.poll_ns[p.kind].Add(now - p.poll_start_ns);
    }
}

// A parked task is resumed on `core` (beside S0's `OnResume`).
inline void OnResume(std::uint32_t core) noexcept {
    if (core < kCores) ++g[core].resume_seq;
}

inline Kind KindOf(std::string_view line) noexcept {
    if (line.starts_with("CALL oc_no")) return kNewOrder;
    if (line.starts_with("CALL oc_pay")) return kPayment;
    return kOtherCall;
}

// `HandleCall`, the call's head done and its BEGIN run.
inline void OnCallBegin(std::string_view line, CallState& s) noexcept {
    s.kind = KindOf(line);
    s.begin_ns = NowNs();
}

// `HandleCall` reaches the body: this poll is the call's.
inline void OnCallEnter(std::uint32_t core, CallState& s) noexcept {
    if (core >= kCores) return;
    PCore& p = g[core];
    ++s.dispatches;
    p.kind = s.kind;
    p.at.store(static_cast<std::uint8_t>(kAtBody + (s.kind - 1)), std::memory_order_relaxed);
    if (s.pause_ns != 0) {
        const std::uint64_t now = NowNs();
        p.pause_gap_ns[s.kind].Add(now > s.pause_ns ? now - s.pause_ns : 0);
        if (p.resume_seq == s.resume_seq) Bump(p.pauses_nothing[s.kind]);
        s.served_ns = s.pause_ns;
        s.pause_ns = 0;
    }
}

// A statement boundary of the body, before the statement at it runs. True: the body pauses here.
// `first`: the boundary before statement 0; `may_pause`: the dispatch can park and the call holds no
// rows of a reply.
inline bool AtBoundary(std::uint32_t core, CallState& s, bool first, bool may_pause) noexcept {
    if (core >= kCores) return false;
    PCore& p = g[core];
    const Core& c = g_cores[core];
    Bump(p.boundaries[s.kind]);
    const std::uint8_t mode = g_mode.load(std::memory_order_relaxed);
    std::uint64_t now = 0;
    int due = -1;
    for (std::size_t i = 0; i < kCauseCount; ++i) {
        const std::uint64_t slot = c.kick_slot[i].load(std::memory_order_relaxed) >> 1;
        if (i < kReadCauses && slot != 0 && slot >= p.poll_start_ns && !p.boundary_booked[i]) {
            if (now == 0) now = NowNs();
            p.boundary_booked[i] = true;
            p.to_boundary[i][s.kind].Add(now > slot ? now - slot : 0);
        }
        if (mode == kOff || (mode == kDurableKick && i != kDurable)) continue;
        if (due < 0 && (slot > s.served_ns || (c.pending[i] >> 1) > s.served_ns)) due = static_cast<int>(i);
    }
    if (due < 0 || !may_pause) return false;
    if (now == 0) now = NowNs();
    s.pause_ns = now;
    s.resume_seq = p.resume_seq;
    Bump(p.pauses[s.kind][first ? 0 : 1]);
    Bump(p.pauses_by_cause[static_cast<std::size_t>(due)]);
    Bump(p.pauses_by_mode[mode]);
    return true;
}

// The body's last statement ran; its commit's stage follows in the same poll.
inline void OnBodyEnd(std::uint32_t core, const CallState& s) noexcept {
    if (core >= kCores) return;
    PCore& p = g[core];
    const std::uint64_t now = NowNs();
    p.body_ns[s.kind].Add(now > s.begin_ns ? now - s.begin_ns : 0);
    p.at.store(static_cast<std::uint8_t>(kAtTail + (s.kind - 1)), std::memory_order_relaxed);
}

inline void OnCommitStaged(std::uint32_t core, const CallState& s, bool committed) noexcept {
    if (core >= kCores) return;
    PCore& p = g[core];
    if (!committed) {
        Bump(p.commits_refused[s.kind]);
        return;
    }
    const std::uint64_t now = NowNs();
    p.hold_ns[s.kind].Add(now > s.begin_ns ? now - s.begin_ns : 0);
    p.dispatches[s.kind].Add(s.dispatches);
}

// ` key=value` tokens for `sys.meta`. A histogram is its count, sum and max and, for the percentiles the
// derivation reads, its buckets.
inline std::string Dump() {
    std::string out;
    const auto kv = [&out](const std::string& k, std::uint64_t v) {
        out += " spk_p4_" + k + "=" + std::to_string(v);
    };
    const auto hist = [&kv](const std::string& name, const auto& pick, bool buckets) {
        std::uint64_t n = 0, sum = 0, max = 0;
        std::array<std::uint64_t, kBuckets> b{};
        for (const PCore& p : g) {
            const Hist& h = pick(p);
            n += h.n.load(std::memory_order_relaxed);
            sum += h.sum.load(std::memory_order_relaxed);
            max = std::max(max, h.max.load(std::memory_order_relaxed));
            for (std::size_t i = 0; i < kBuckets; ++i) b[i] += h.b[i].load(std::memory_order_relaxed);
        }
        kv(name + "_n", n);
        kv(name + "_sum", sum);
        kv(name + "_max", max);
        if (!buckets) return;
        for (std::size_t i = 0; i < kBuckets; ++i) {
            if (b[i] != 0) kv(name + "_b" + std::to_string(i), b[i]);
        }
    };
    const auto sum = [&kv](const std::string& name, const auto& pick) {
        std::uint64_t v = 0;
        for (const PCore& p : g) v += pick(p).load(std::memory_order_relaxed);
        kv(name, v);
    };
    kv("mode", g_mode.load(std::memory_order_relaxed));
    kv("switches", g_switches.load(std::memory_order_relaxed));
    for (std::size_t i = 0; i < kCauseCount; ++i) {
        const std::string cause = kCauseNames[i];
        for (std::size_t a = 0; a < kAtCount; ++a) {
            sum("kick_at_" + cause + "_" + kAtNames[a],
                [=](const PCore& p) -> const auto& { return p.kick_at[i][a]; });
        }
        sum("pauses_by_" + cause, [=](const PCore& p) -> const auto& { return p.pauses_by_cause[i]; });
    }
    for (std::size_t m = 0; m < kModeCount; ++m) {
        sum(std::string("pauses_mode_") + kModeNames[m],
            [=](const PCore& p) -> const auto& { return p.pauses_by_mode[m]; });
    }
    for (std::size_t k = 0; k < kKindCount; ++k) {
        const std::string kind = kKindNames[k];
        for (std::size_t i = 0; i < kReadCauses; ++i) {
            const std::string cause = kCauseNames[i];
            hist("to_boundary_" + cause + "_" + kind,
                 [=](const PCore& p) -> const Hist& { return p.to_boundary[i][k]; }, false);
            hist("to_end_" + cause + "_" + kind,
                 [=](const PCore& p) -> const Hist& { return p.to_end[i][k]; }, false);
            sum("no_boundary_" + cause + "_" + kind,
                [=](const PCore& p) -> const auto& { return p.no_boundary[i][k]; });
        }
        if (k == kGeneric) continue;
        hist("poll_ns_" + kind, [=](const PCore& p) -> const Hist& { return p.poll_ns[k]; }, true);
        hist("body_ns_" + kind, [=](const PCore& p) -> const Hist& { return p.body_ns[k]; }, false);
        hist("hold_ns_" + kind, [=](const PCore& p) -> const Hist& { return p.hold_ns[k]; }, true);
        hist("pause_gap_ns_" + kind, [=](const PCore& p) -> const Hist& { return p.pause_gap_ns[k]; }, true);
        hist("dispatches_" + kind, [=](const PCore& p) -> const Hist& { return p.dispatches[k]; }, false);
        sum("boundaries_" + kind, [=](const PCore& p) -> const auto& { return p.boundaries[k]; });
        sum("pauses_first_" + kind, [=](const PCore& p) -> const auto& { return p.pauses[k][0]; });
        sum("pauses_later_" + kind, [=](const PCore& p) -> const auto& { return p.pauses[k][1]; });
        sum("pauses_nothing_" + kind, [=](const PCore& p) -> const auto& { return p.pauses_nothing[k]; });
        sum("commits_refused_" + kind, [=](const PCore& p) -> const auto& { return p.commits_refused[k]; });
    }
    return out;
}

}  // namespace kds::sched::spike::p4
