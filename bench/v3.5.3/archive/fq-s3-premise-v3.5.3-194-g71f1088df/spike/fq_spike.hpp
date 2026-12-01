#pragma once
// FQ-S3's premise spike: never committed to the engine (EU-R4's rule). Times
// what a templated transaction's call pays per body statement, inside the
// server, attributed to the template being called.
//
// A slot per template name, chosen by `HandleCall`'s `CallScope`; a `Timer`
// adds to the current slot and to nothing when no call is running, so a
// statement outside a call costs two loads. Outermost entries only (a nested
// parse or compile is inside its outer one). Dumped to `$FQ_SPIKE_OUT` at
// process exit: `<template> <part> <ns> <count>`.

#include <time.h>

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>

namespace kds::fq_spike {

enum Part {
    kCallCpu,       // HandleCall's span, thread CPU time
    kCallWall,      // HandleCall's span, steady clock
    kCallParse,     // ParseTemplateCall
    kBind,          // BindTemplateStatement, every statement of the body
    kParse,         // parser::Parser::Parse
    kCompile,       // exec::Compile
    kCompileWhere,  // exec::CompileWhere
    kCompileSet,    // exec::CompileAssignments
    kParts
};
inline const char* const kNames[kParts] = {"call_cpu", "call_wall", "call_parse", "bind",
                                           "parse",    "compile",   "compile_where", "compile_set"};

struct Slot {
    std::uint64_t ns[kParts] = {};
    std::uint64_t n[kParts] = {};
};

inline std::uint64_t NowNs() {
    return static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(
                                          std::chrono::steady_clock::now().time_since_epoch())
                                          .count());
}
inline std::uint64_t ThreadCpuNs() {
    timespec ts;
    clock_gettime(CLOCK_THREAD_CPUTIME_ID, &ts);
    return static_cast<std::uint64_t>(ts.tv_sec) * 1000000000ull +
           static_cast<std::uint64_t>(ts.tv_nsec);
}

struct Registry {
    std::mutex mu;
    std::map<std::string, std::unique_ptr<Slot>> slots;
    ~Registry() {
        const char* path = std::getenv("FQ_SPIKE_OUT");
        if (path == nullptr) return;
        std::FILE* f = std::fopen(path, "w");
        if (f == nullptr) return;
        for (const auto& [name, slot] : slots) {
            for (int p = 0; p < kParts; ++p) {
                std::fprintf(f, "%s %s %llu %llu\n", name.c_str(), kNames[p],
                             static_cast<unsigned long long>(slot->ns[p]),
                             static_cast<unsigned long long>(slot->n[p]));
            }
        }
        std::fclose(f);
    }
    Slot* For(std::string_view line) {
        // "CALL name(...)": the name is the text up to the parenthesis.
        const std::size_t paren = line.find('(');
        std::string key(line.substr(0, paren == std::string_view::npos ? line.size() : paren));
        const std::lock_guard<std::mutex> hold(mu);
        auto& slot = slots[key];
        if (slot == nullptr) slot = std::make_unique<Slot>();
        return slot.get();
    }
};
inline Registry g_registry;
inline thread_local Slot* g_slot = nullptr;
inline thread_local int g_depth[kParts] = {};

struct Timer {
    explicit Timer(Part part) : part_(part) {
        if (g_slot != nullptr && g_depth[part_]++ == 0) start_ = NowNs();
    }
    ~Timer() {
        if (g_slot != nullptr && --g_depth[part_] == 0) {
            g_slot->ns[part_] += NowNs() - start_;
            ++g_slot->n[part_];
        }
    }
    Timer(const Timer&) = delete;
    Timer& operator=(const Timer&) = delete;

private:
    Part part_;
    std::uint64_t start_ = 0;
};

// One entry of `HandleCall`. A call that waits is entered again; its spans add.
struct CallScope {
    explicit CallScope(std::string_view line)
        : slot_(g_registry.For(line)), wall_(NowNs()), cpu_(ThreadCpuNs()) {
        g_slot = slot_;
    }
    ~CallScope() {
        slot_->ns[kCallCpu] += ThreadCpuNs() - cpu_;
        slot_->ns[kCallWall] += NowNs() - wall_;
        ++slot_->n[kCallCpu];
        ++slot_->n[kCallWall];
        g_slot = nullptr;
    }

private:
    Slot* slot_;
    std::uint64_t wall_;
    std::uint64_t cpu_;
};

}  // namespace kds::fq_spike
