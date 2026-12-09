#pragma once
// TMPL-AB-001-S0's premise spike, GB-S0's (bench/v3.5.3/archive/gb-s0-premise-*)
// carried to `55f069866` with the call's head, `WithReturning`'s parts, the
// write's plan and window, and a part's heap bytes added.
// Never committed to the engine (EU-R4's rule). Times,
// inside the server, what a statement and a templated call pay per part,
// attributed to a slot per statement text (digits collapsed) - a statement
// outside any call included - and to a slot per body statement of a call.
//
// Clocks. A part's span and a statement's span are read with `rdtsc`
// (calibrated against the steady clock over the process's life, written at
// exit): about 7 ns a read, where the steady clock is about 20 ns. A
// statement's span is also read by `CLOCK_THREAD_CPUTIME_ID`, once at each
// end, so the thread-CPU total and the rdtsc total can be set side by side.
//
// Slots. `AsyncScope` (the head of `DispatchAsync`) chooses the slot by the
// statement's text under the current phase; a phase is set by the driver by a
// marker statement `SELECT * FROM gb_phase_<name>` (refused by the engine after
// the spike reads it). A call's body statements switch the slot to
// `<phase>|<template>#<ordinal>` for their span. A `Timer` adds to the slot it
// was constructed under and to nothing when no slot is current.
// Dumped to `$GB_SPIKE_OUT` at process exit: `<slot>\t<part>\t<ns>\t<count>`,
// and under `$TMPL_SPIKE_BYTES` a line `<slot>\t<part>.bytes\t<net>\t<gross>`:
// the heap bytes a part's span left live at its end (its result's, where the
// result outlives the span) and the bytes it asked for in all
// (`malloc_usable_size`, counted by the replaced `operator new`/`delete` in
// `command_dispatcher.cpp`). A bytes arm's times are not read.

#include <malloc.h>
#include <time.h>
#include <x86intrin.h>

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>

namespace kds::gb_spike {

enum Part {
    kInnerTicks,   // DispatchInner's outermost span (a body statement's, in a call)
    kInnerCpu,     // the same span, thread CPU time (ns)
    kAsyncTicks,   // DispatchAsync's span
    kKwpBind,      // BindKept in the KWP session (before the dispatch)
    kCallParse,    // ParseTemplateCall
    kCallBindText, // BindTemplateStatement, every statement of the body
    kCallBindKept, // BindKeptStatement, every statement of the body
    kParse,        // parser::Parser::Parse
    kMaterialize,  // BoundStatement::Materialize
    kBind,         // names, borrow declaration, TableAccess, admission (until the compile)
    kCompileChain, // exec::Compile
    kCompileWhere, // exec::CompileWhere
    kCompileSet,   // exec::CompileAssignments
    kCompileSel,   // exec::CompileSelectList
    kInsEval,      // EvaluateInsertExpressions
    kInsNorm,      // NormalizeInsertRows
    kClaim,        // BorrowOrWait + WriteWalk::Claim (relation IX, tuple U/X, index key units)
    kClaimRow,     // BorrowOrWait inside InsertOneRow (the new row's tuple X)
    kLocate,       // LocateByTupleKey
    kRowRead,      // ReadRowByKey
    kQualify,      // WriteWalk::Qualify
    kApply,        // UPDATE's per-row `apply`
    kInsRow,       // InsertOneRow
    kEncode,       // the insert's row encode
    kPlace,        // the insert's placement (descent + page write)
    kPlaceLocate,  // the heap placement's duplicate-check descent
    kIdIssue,      // AllocateRowId
    kIndexMaint,   // MaintainIndexes
    kWalAppend,    // WalManager::Append
    kUndo,         // TransactionManager::AppendUndo
    kReturning,    // WithReturning
    kRetType,      // TypeQueryExpression inside WithReturning
    kScope,        // BeginWrite + SnapshotFor + EndWrite
    kBegin,        // HandleBegin
    kCommit,       // HandleCommit
    kCallHead,     // HandleCall's head whole: from its first test to the run installed (holds kBegin)
    kCallFind,     // schema_word_now + TemplateTable::Find
    kCallArgs,     // CheckTemplateArgument, every parameter
    kCallAlloc,    // the TemplateCallRun made and sized
    kCallBindCarried, // BindCarriedStatement (a statement that reads a carried name)
    kCallCheck,    // CheckOfCall
    kCallCarry,    // BindCarried (the carried row taken into the run)
    kCallTail,     // after HandleCommit: the reply built
    kRetParse,     // WithReturning: ParseKeepingShape again
    kRetResolve,   // WithReturning: ResolveNames + InitTableAccess
    kRetItems,     // WithReturning: the items typed, the fields described (holds kRetType)
    kRetTrail,     // WithReturning: the trail read for the statement's keys
    kRetRead,      // WithReturning: ReadRowByKey (the read-back descent)
    kWritePlan,    // UPDATE: DeclaredWriteBorrow + StatementWritePlan + FoldTupleKeyWindow + BoundBy
    kStepCopy,     // a copy of CompileWhere's Step, made and dropped (what a kept form's serve would copy)
    kSetCopy,      // a clone of every typed SET expression, made and dropped
    kSelCopy,      // a copy of the locking read's SelectList, made and dropped
    kParts
};
inline const char* const kNames[kParts] = {
    "inner_ticks", "inner_cpu", "async_ticks", "kwp_bind", "call_parse", "call_bind_text",
    "call_bind_kept", "parse", "materialize", "bind", "compile_chain", "compile_where",
    "compile_set", "compile_sel", "ins_eval", "ins_norm", "claim", "claim_row", "locate", "row_read",
    "qualify", "apply", "ins_row", "encode", "place", "place_locate", "id_issue", "index_maint",
    "wal_append", "undo", "returning", "ret_type", "scope", "begin", "commit",
    "call_head", "call_find", "call_args", "call_alloc", "call_bind_carried", "call_check",
    "call_carry", "call_tail", "ret_parse", "ret_resolve", "ret_items", "ret_trail", "ret_read",
    "write_plan", "step_copy", "set_copy", "sel_copy"};

struct Slot {
    std::uint64_t v[kParts] = {};  // ticks (rdtsc) except kInnerCpu (ns)
    std::uint64_t n[kParts] = {};
    std::int64_t net[kParts] = {};    // heap bytes left live by the part's spans
    std::uint64_t gross[kParts] = {}; // heap bytes the part's spans asked for
};

inline bool g_bytes = std::getenv("TMPL_SPIKE_BYTES") != nullptr;
inline thread_local std::int64_t g_alloc_net = 0;
inline thread_local std::uint64_t g_alloc_gross = 0;
inline std::size_t g_sizes[8] = {};
inline thread_local std::uintptr_t g_sink = 0;  // keeps a probe copy from being optimised away  // sizeof of the types a form would hold, set by the dispatcher

inline std::uint64_t Tsc() { return __rdtsc(); }
inline std::uint64_t ThreadCpuNs() {
    timespec ts;
    clock_gettime(CLOCK_THREAD_CPUTIME_ID, &ts);
    return static_cast<std::uint64_t>(ts.tv_sec) * 1000000000ull +
           static_cast<std::uint64_t>(ts.tv_nsec);
}
inline std::uint64_t SteadyNs() {
    return static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(
                                          std::chrono::steady_clock::now().time_since_epoch())
                                          .count());
}

inline thread_local Slot* g_slot = nullptr;
inline thread_local int g_depth[kParts] = {};
inline thread_local int g_inner_depth = 0;
inline thread_local bool g_in_returning = false;
inline thread_local bool g_in_insrow = false;
inline thread_local std::uint64_t g_pending_kwp_bind = 0;
inline bool g_enabled = std::getenv("GB_SPIKE_OUT") != nullptr;
inline std::string g_phase = "none";

struct Registry {
    std::mutex mu;
    std::map<std::string, std::unique_ptr<Slot>> slots;
    std::uint64_t t0_tsc = Tsc();
    std::uint64_t t0_ns = SteadyNs();
    Slot* For(const std::string& key) {
        const std::lock_guard<std::mutex> hold(mu);
        auto& slot = slots[key];
        if (slot == nullptr) slot = std::make_unique<Slot>();
        return slot.get();
    }
    ~Registry();
};
inline Registry g_registry;

// A part's span under the slot current at its construction. Outermost per part.
struct Timer {
    explicit Timer(Part part) : part_(part), slot_(g_slot) {
        if (slot_ == nullptr) return;
        counted_ = true;
        if (g_depth[part_]++ == 0) {
            if (g_bytes) {
                net0_ = g_alloc_net;
                gross0_ = g_alloc_gross;
            }
            start_ = Tsc();
            live_ = true;
        }
    }
    void Stop() {
        if (live_) {
            live_ = false;
            slot_->v[part_] += Tsc() - start_;
            ++slot_->n[part_];
            if (g_bytes) {
                slot_->net[part_] += g_alloc_net - net0_;
                slot_->gross[part_] += g_alloc_gross - gross0_;
            }
        }
        if (counted_) {
            counted_ = false;
            --g_depth[part_];
        }
    }
    ~Timer() { Stop(); }
    Timer(const Timer&) = delete;
    Timer& operator=(const Timer&) = delete;

private:
    Part part_;
    Slot* slot_;
    std::uint64_t start_ = 0;
    std::int64_t net0_ = 0;
    std::uint64_t gross0_ = 0;
    bool live_ = false;
    bool counted_ = false;
};

// TypeQueryExpression's span, only while a RETURNING list is being typed.
struct RetTypeTimer {
    std::optional<Timer> t;
    RetTypeTimer() {
        if (g_in_returning) t.emplace(kRetType);
    }
};

// Statement text -> slot key: digit runs (with an embedded '.') collapse to '#'.
inline std::string Normalize(std::string_view line) {
    std::string out;
    out.reserve(line.size());
    const std::size_t paren = line.rfind("CALL ", 0) == 0 ? line.find('(') : std::string_view::npos;
    if (paren != std::string_view::npos) line = line.substr(0, paren);
    for (std::size_t i = 0; i < line.size() && out.size() < 220; ++i) {
        const char c = line[i];
        if (c >= '0' && c <= '9') {
            while (i + 1 < line.size() && ((line[i + 1] >= '0' && line[i + 1] <= '9') || line[i + 1] == '.')) ++i;
            out.push_back('#');
        } else {
            out.push_back(c);
        }
    }
    return out;
}

// The head of DispatchAsync (RAII in the coroutine frame).
struct AsyncScope {
    explicit AsyncScope(std::string_view line) {
        if (!g_enabled) return;
        constexpr std::string_view kMark = "SELECT * FROM gb_phase_";
        if (line.substr(0, kMark.size()) == kMark) {
            g_phase = std::string(line.substr(kMark.size()));
            return;
        }
        slot_ = g_registry.For(g_phase + "|" + Normalize(line));
        g_slot = slot_;
        slot_->v[kKwpBind] += g_pending_kwp_bind;
        if (g_pending_kwp_bind != 0) ++slot_->n[kKwpBind];
        g_pending_kwp_bind = 0;
        start_ = Tsc();
    }
    ~AsyncScope() {
        if (slot_ == nullptr) return;
        slot_->v[kAsyncTicks] += Tsc() - start_;
        ++slot_->n[kAsyncTicks];
        g_slot = nullptr;
    }
    AsyncScope(const AsyncScope&) = delete;
    AsyncScope& operator=(const AsyncScope&) = delete;

private:
    Slot* slot_ = nullptr;
    std::uint64_t start_ = 0;
};

// DispatchInner's span: the outermost only (a call's body statements are BodyScope's).
struct InnerScope {
    InnerScope() {
        if (g_slot == nullptr || g_inner_depth++ != 0) {
            if (g_slot != nullptr) counted_ = true;
            return;
        }
        slot_ = g_slot;
        cpu0_ = ThreadCpuNs();
        t0_ = Tsc();
    }
    ~InnerScope() {
        if (slot_ != nullptr) {
            slot_->v[kInnerTicks] += Tsc() - t0_;
            slot_->v[kInnerCpu] += ThreadCpuNs() - cpu0_;
            ++slot_->n[kInnerTicks];
            ++slot_->n[kInnerCpu];
        }
        if (slot_ != nullptr || counted_) --g_inner_depth;
    }
    InnerScope(const InnerScope&) = delete;
    InnerScope& operator=(const InnerScope&) = delete;

private:
    Slot* slot_ = nullptr;
    bool counted_ = false;
    std::uint64_t t0_ = 0, cpu0_ = 0;
};

// A call's body statement: the slot switches to the statement's for its span.
struct BodyScope {
    BodyScope(std::string_view tmpl, std::size_t ordinal) : saved_(g_slot) {
        if (saved_ == nullptr) return;
        slot_ = g_registry.For(g_phase + "|" + std::string(tmpl) + "#" + std::to_string(ordinal));
        g_slot = slot_;
        cpu0_ = ThreadCpuNs();
        t0_ = Tsc();
    }
    ~BodyScope() {
        if (slot_ == nullptr) return;
        slot_->v[kInnerTicks] += Tsc() - t0_;
        slot_->v[kInnerCpu] += ThreadCpuNs() - cpu0_;
        ++slot_->n[kInnerTicks];
        ++slot_->n[kInnerCpu];
        g_slot = saved_;
    }
    BodyScope(const BodyScope&) = delete;
    BodyScope& operator=(const BodyScope&) = delete;

private:
    Slot* saved_;
    Slot* slot_ = nullptr;
    std::uint64_t t0_ = 0, cpu0_ = 0;
};

// KWP's BindKept (outside any slot: held for the next DispatchAsync).
struct KwpBindTimer {
    KwpBindTimer() : t0_(g_enabled ? Tsc() : 0) {}
    ~KwpBindTimer() {
        if (g_enabled) g_pending_kwp_bind += Tsc() - t0_;
    }
    std::uint64_t t0_;
};

// Materialize outside a RETURNING list (inside one it is the list's span).
struct MatTimer {
    std::optional<Timer> t;
    MatTimer() {
        if (!g_in_returning) t.emplace(kMaterialize);
    }
};

// BorrowOrWait's span: the new row's own unit apart from the statement's others.
struct ClaimTimer {
    Timer t;
    ClaimTimer() : t(g_in_insrow ? kClaimRow : kClaim) {}
};

struct InsRowScope {
    InsRowScope() { g_in_insrow = true; }
    ~InsRowScope() { g_in_insrow = false; }
};

struct ReturningScope {
    ReturningScope() { g_in_returning = true; }
    ~ReturningScope() { g_in_returning = false; }
};

inline Registry::~Registry() {
    const char* path = std::getenv("GB_SPIKE_OUT");
    if (path == nullptr) return;
    std::FILE* f = std::fopen(path, "w");
    if (f == nullptr) return;
    const double ns_per_tick = static_cast<double>(SteadyNs() - t0_ns) / static_cast<double>(Tsc() - t0_tsc);
    // The timers' own cost, measured here: an empty Timer pair, a thread-CPU read, an rdtsc.
    Slot probe;
    Slot* const saved = g_slot;
    g_slot = &probe;
    constexpr int kRounds = 2000000;
    const std::uint64_t a = SteadyNs();
    for (int i = 0; i < kRounds; ++i) {
        Timer t(kBind);
    }
    const double timer_ns = static_cast<double>(SteadyNs() - a) / kRounds;
    const std::uint64_t b = SteadyNs();
    std::uint64_t sink = 0;
    for (int i = 0; i < 200000; ++i) sink += ThreadCpuNs();
    const double cpu_ns = static_cast<double>(SteadyNs() - b) / 200000;
    const std::uint64_t c = SteadyNs();
    for (int i = 0; i < kRounds; ++i) sink += Tsc();
    const double tsc_ns = static_cast<double>(SteadyNs() - c) / kRounds;
    g_slot = saved;
    std::fprintf(f, "__cal\tns_per_tick\t%.9f\t%llu\n", ns_per_tick, static_cast<unsigned long long>(sink & 1));
    std::fprintf(f, "__cal\ttimer_pair_ns\t%.3f\t0\n", timer_ns);
    std::fprintf(f, "__cal\tthread_cpu_read_ns\t%.3f\t0\n", cpu_ns);
    std::fprintf(f, "__cal\trdtsc_ns\t%.3f\t0\n", tsc_ns);
    static const char* const kSized[8] = {"sizeof_step", "sizeof_step_predicate",
                                          "sizeof_compiled_assignment", "sizeof_select_list",
                                          "sizeof_typed_set_expr", "sizeof_ast_value",
                                          "sizeof_table_access", "sizeof_update_stmt"};
    for (int i = 0; i < 8; ++i) {
        std::fprintf(f, "__cal\t%s\t%zu\t0\n", kSized[i], g_sizes[i]);
    }
    for (const auto& [name, slot] : slots) {
        for (int p = 0; p < kParts; ++p) {
            if (slot->n[p] == 0 && slot->v[p] == 0) continue;
            const double ns = p == kInnerCpu ? static_cast<double>(slot->v[p])
                                             : static_cast<double>(slot->v[p]) * ns_per_tick;
            std::fprintf(f, "%s\t%s\t%.0f\t%llu\n", name.c_str(), kNames[p], ns,
                         static_cast<unsigned long long>(slot->n[p]));
            if (g_bytes && slot->gross[p] != 0) {
                std::fprintf(f, "%s\t%s.bytes\t%lld\t%llu\n", name.c_str(), kNames[p],
                             static_cast<long long>(slot->net[p]),
                             static_cast<unsigned long long>(slot->gross[p]));
            }
        }
    }
    std::fclose(f);
}

}  // namespace kds::gb_spike
