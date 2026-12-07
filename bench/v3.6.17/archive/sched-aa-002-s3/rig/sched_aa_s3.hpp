#pragma once

// SCHED-AA-002-S3 SPIKE - NOT LANDED (SCHED-AA-002-R1). Q6 (b): `call_yields_to_durable_commit` read from a flag
// file each core polls, so its two arms alternate in windows of one rep; and a server-side latency histogram of the
// three transaction types C02 sends as explicit transactions under `--templates mixed` (OrderStatus, Delivery,
// StockLevel) and of a NewOrder sent explicit (15 lines), beside S0's histograms of the two `CALL` types and of
// `COMMIT` (sched_aa_p5.hpp).
//
// The switch. Each core, at the head of every statement it dispatches (`CommandDispatcher::Dispatch`), looks for the
// flag file once 20 ms have passed since its last look and sets its dispatcher's member to the answer. The member is
// read where the build reads it: a commit's park names itself at construction (`ParkedCommit::named_`, kept to its
// destructor, so a switch mid-park leaves `parked_commits_` whole) and a `CALL` body asks it at each boundary. A
// switch therefore reaches a core within 20 ms of its next statement.
//
// An explicit transaction's latency: from its `BEGIN` statement's first dispatch to its `COMMIT` or `ROLLBACK`
// statement's end, on its core (a transaction is one core's, `crosscore.md`), the client's round trips inside it
// included. Its type is the first statement inside it that names one (`Classify`); a transaction none names is
// counted `untyped`. Every counter has one writer, its core.

#include <unistd.h>

#include <string_view>

#include "kds/sched/sched_aa_p5.hpp"

namespace kds::sched::spike::s3 {

inline constexpr const char* kYieldPath = "/home/ukjin/bench-runs/sched-aa-002/s3/yield.on";
inline constexpr std::uint64_t kPollNs = 20'000'000;

struct alignas(64) CoreYield {
    std::atomic<std::uint64_t> on{0};
    std::atomic<std::uint64_t> switches{0};
    std::atomic<std::uint64_t> polls{0};
};
inline std::array<CoreYield, kCores> g_yield;

// The core's thread, at a statement's head: the setting's value for this core now.
inline bool CallYieldOn(std::uint32_t core) noexcept {
    static thread_local std::uint64_t last_ns = 0;
    static thread_local bool on = false;
    const std::uint64_t now = NowNs();
    if (now - last_ns >= kPollNs) {
        last_ns = now;
        const bool seen = ::access(kYieldPath, F_OK) == 0;
        if (core < kCores) {
            Bump(g_yield[core].polls);
            if (seen != on) {
                Bump(g_yield[core].switches);
                g_yield[core].on.store(seen ? 1 : 0, std::memory_order_relaxed);
            }
        }
        on = seen;
    }
    return on;
}

enum Kind : std::uint8_t { kOrderStatus = 0, kDelivery, kStockLevel, kNewOrderX, kPaymentX, kUntyped, kKindCount };
inline constexpr std::array<const char*, kKindCount> kKindNames = {"os", "dl", "sl", "nox", "payx", "untyped"};

// The statement texts C02's driver sends inside each explicit form (db-perf-archive harness/oltpc/src/oltpc.rs).
inline Kind Classify(std::string_view line) noexcept {
    if (line.find("DELETE FROM oc_new_order") != std::string_view::npos ||
        line.find("UPDATE oc_orders SET o_carrier_id") != std::string_view::npos) {
        return kDelivery;
    }
    if (line.find("COUNT(DISTINCT") != std::string_view::npos) return kStockLevel;
    if (line.find("FROM oc_orders WHERE o_c_key") != std::string_view::npos) return kOrderStatus;
    if (line.find("INSERT INTO oc_orders") != std::string_view::npos) return kNewOrderX;
    if (line.find("INSERT INTO oc_history") != std::string_view::npos) return kPaymentX;
    return kUntyped;
}

struct Open {
    const void* session = nullptr;
    std::uint64_t start_ns = 0;
    Kind kind = kUntyped;
};
inline constexpr std::size_t kOpen = 64;
struct CoreTx {
    std::array<p5::Lat, kKindCount> lat{};
    std::atomic<std::uint64_t> overflow{0};  // a BEGIN with every slot of the core's table taken: not timed
    std::atomic<std::uint64_t> orphan{0};    // a COMMIT/ROLLBACK with no BEGIN timed on this core
};
inline std::array<CoreTx, kCores> g_tx;
inline thread_local std::array<Open, kOpen> tl_open{};
inline thread_local std::size_t tl_open_n = 0;

// The statement's end, on its core (`CommandDispatcher::RecordStatement`, beside p5::OnStatement).
inline void OnStatement(std::uint32_t core, std::string_view line, bool refused, std::uint64_t us,
                        const void* session) noexcept {
    if (core >= kCores || session == nullptr) return;
    CoreTx& c = g_tx[core];
    const auto find = [session]() -> Open* {
        for (Open& o : tl_open) {
            if (o.session == session) return &o;
        }
        return nullptr;
    };
    if (line.starts_with("BEGIN")) {
        if (refused) return;
        Open* o = find();
        if (o == nullptr) {
            for (Open& e : tl_open) {
                if (e.session == nullptr) {
                    o = &e;
                    ++tl_open_n;
                    break;
                }
            }
        }
        if (o == nullptr) {
            Bump(c.overflow);
            return;
        }
        o->session = session;
        o->start_ns = NowNs() - us * 1000;
        o->kind = kUntyped;
        return;
    }
    if (tl_open_n == 0) {
        if (line.starts_with("COMMIT") || line.starts_with("ROLLBACK")) Bump(c.orphan);
        return;
    }
    Open* o = find();
    const bool end = line.starts_with("COMMIT") || line.starts_with("ROLLBACK");
    if (o == nullptr) {
        if (end) Bump(c.orphan);
        return;
    }
    if (!end) {
        if (o->kind == kUntyped) o->kind = Classify(line);
        return;
    }
    p5::Lat& l = c.lat[o->kind];
    if (refused || line.starts_with("ROLLBACK")) {
        Bump(l.refused);
    } else {
        const std::uint64_t txus = (NowNs() - o->start_ns) / 1000;
        Bump(l.n);
        Bump(l.sum, txus);
        Bump(l.b[p5::FineBucket(txus)]);
    }
    *o = Open{};
    --tl_open_n;
}

inline std::string Dump() {
    std::string out;
    const auto kv = [&out](const std::string& k, std::uint64_t v) {
        out += " spk_s3_" + k + "=" + std::to_string(v);
    };
    std::uint64_t on = 0, switches = 0, polls = 0, overflow = 0, orphan = 0;
    for (std::size_t i = 0; i < kCores; ++i) {
        on += g_yield[i].on.load(std::memory_order_relaxed);
        switches += g_yield[i].switches.load(std::memory_order_relaxed);
        polls += g_yield[i].polls.load(std::memory_order_relaxed);
        overflow += g_tx[i].overflow.load(std::memory_order_relaxed);
        orphan += g_tx[i].orphan.load(std::memory_order_relaxed);
    }
    kv("yield_on_cores", on);
    kv("yield_switches", switches);
    kv("yield_polls", polls);
    kv("tx_overflow", overflow);
    kv("tx_orphan", orphan);
    for (std::size_t k = 0; k < kKindCount; ++k) {
        const std::string name = std::string("lat_") + kKindNames[k];
        std::uint64_t n = 0, sum = 0, refused = 0;
        std::array<std::uint64_t, p5::kFine> b{};
        for (const CoreTx& c : g_tx) {
            const p5::Lat& l = c.lat[k];
            n += l.n.load(std::memory_order_relaxed);
            sum += l.sum.load(std::memory_order_relaxed);
            refused += l.refused.load(std::memory_order_relaxed);
            for (std::size_t i = 0; i < p5::kFine; ++i) b[i] += l.b[i].load(std::memory_order_relaxed);
        }
        kv(name + "_n", n);
        kv(name + "_sum", sum);
        kv(name + "_refused", refused);
        for (std::size_t i = 0; i < p5::kFine; ++i) {
            if (b[i] != 0) kv(name + "_f" + std::to_string(i), b[i]);
        }
    }
    return out;
}

}  // namespace kds::sched::spike::s3
