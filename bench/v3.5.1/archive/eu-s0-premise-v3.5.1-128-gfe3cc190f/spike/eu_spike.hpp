// EU-S0 spike counters - never committed (EU-R4). Per-thread sums of the
// time spent in parts of a statement's compile, by statement kind, summed
// over every thread when `sys.meta` is read.
#pragma once

#include <atomic>
#include <chrono>
#include <cstdint>
#include <mutex>
#include <string>
#include <string_view>
#include <vector>

namespace kds::eu_spike {

enum Part : int {
    kCompile = 0,       // exec::Compile, top level
    kCompileWhere,      // exec::CompileWhere, top level
    kWrittenFirst,      // CompileBlock's written-order compile, when another order compiled after it
    kResolve,           // catalog.ResolveRelation + InitTableAccess in CompileBlock's bind loop
    kMaterialize,       // a kept parse's Materialize
    kParts
};
enum Kind : int { kSelect = 0, kUpdate, kInsert, kDelete, kOther, kKinds };

struct Slot {
    std::atomic<std::uint64_t> ns[kKinds][kParts]{};
    std::atomic<std::uint64_t> calls[kKinds][kParts]{};
};

inline std::mutex& RegistryMutex() {
    static std::mutex m;
    return m;
}
inline std::vector<Slot*>& Registry() {
    static std::vector<Slot*> r;
    return r;
}
inline Slot& Local() {
    thread_local Slot* slot = [] {
        Slot* s = new Slot();  // spike: never freed
        std::lock_guard<std::mutex> g(RegistryMutex());
        Registry().push_back(s);
        return s;
    }();
    return *slot;
}
inline thread_local int g_kind = kOther;
inline thread_local int g_depth[kParts] = {};

inline std::uint64_t NowNs() {
    return static_cast<std::uint64_t>(
        std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::steady_clock::now().time_since_epoch())
            .count());
}

inline void Add(Part p, std::uint64_t ns) {
    Slot& s = Local();
    const int k = g_kind;
    s.ns[k][p].store(s.ns[k][p].load(std::memory_order_relaxed) + ns, std::memory_order_relaxed);
    s.calls[k][p].store(s.calls[k][p].load(std::memory_order_relaxed) + 1,
                        std::memory_order_relaxed);
}

// Times the outermost entry of a part only.
struct Timer {
    Part p;
    bool top;
    std::uint64_t t0;
    explicit Timer(Part part) : p(part), top(g_depth[part]++ == 0), t0(top ? NowNs() : 0) {}
    ~Timer() {
        --g_depth[p];
        if (top) Add(p, NowNs() - t0);
    }
};

inline void SetKindFromText(std::string_view line) {
    std::size_t i = 0;
    while (i < line.size() && (line[i] == ' ' || line[i] == '\t' || line[i] == '\n' || line[i] == '(')) ++i;
    auto starts = [&](std::string_view w) {
        if (line.size() - i < w.size()) return false;
        for (std::size_t j = 0; j < w.size(); ++j) {
            char c = line[i + j];
            if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 32);
            if (c != w[j]) return false;
        }
        return true;
    };
    g_kind = starts("SELECT") ? kSelect
             : starts("UPDATE") ? kUpdate
             : starts("INSERT") ? kInsert
             : starts("DELETE") ? kDelete
                                : kOther;
}

inline std::string Text() {
    static const char* kPart[kParts] = {"compile", "compile_where", "written_first", "resolve",
                                        "materialize"};
    static const char* kKind[kKinds] = {"select", "update", "insert", "delete", "other"};
    std::uint64_t ns[kKinds][kParts] = {};
    std::uint64_t calls[kKinds][kParts] = {};
    {
        std::lock_guard<std::mutex> g(RegistryMutex());
        for (Slot* s : Registry()) {
            for (int k = 0; k < kKinds; ++k) {
                for (int p = 0; p < kParts; ++p) {
                    ns[k][p] += s->ns[k][p].load(std::memory_order_relaxed);
                    calls[k][p] += s->calls[k][p].load(std::memory_order_relaxed);
                }
            }
        }
    }
    std::string out;
    for (int k = 0; k < kKinds; ++k) {
        for (int p = 0; p < kParts; ++p) {
            out += " eu_";
            out += kKind[k];
            out += "_";
            out += kPart[p];
            out += "_ns=" + std::to_string(ns[k][p]);
            out += " eu_";
            out += kKind[k];
            out += "_";
            out += kPart[p];
            out += "_calls=" + std::to_string(calls[k][p]);
        }
    }
    return out;
}

}  // namespace kds::eu_spike
