#pragma once

// The two readers of TOOL-AA-001 §1 and the record they print (§2).
//
// Concurrency: none; each call reads through the source it is handed and
// returns its facts.

#include <map>
#include <string>
#include <vector>

#include "kds/platform/inspect/fact.hpp"
#include "kds/platform/inspect/fact_source.hpp"

namespace kds::platform::inspect {

// The file system `path` sits on and every block device under it, layer by
// layer from the top (`device.*`, layers "fs" and each device's name).
std::vector<Fact> ReadDeviceFacts(FactSource& source, const std::string& path);

struct HostOptions {
    // The order's Q3: the io_uring setup is the one call that is more than
    // a read; false prints `kernel.io_uring.setup` not_applicable.
    bool io_uring_setup = true;
};

// The CPUs this process may run on, their topology, caches, NUMA nodes,
// cgroup limits, page sizes, memlock, the kernel and any container,
// hypervisor or tracer as reported (`host.*`, `kernel.*`).
std::vector<Fact> ReadHostFacts(FactSource& source, const HostOptions& options);

// ---- The record ---------------------------------------------------------

// The JSON schema version (R5): a renamed fact or field moves it.
inline constexpr int kSchemaVersion = 1;

std::string FormatText(const std::vector<Fact>& facts);
std::string FormatJson(std::string_view command, const std::vector<Fact>& facts);

// Parses a record FormatJson wrote. False with *error on any other text or
// another schema version.
bool ParseJson(std::string_view text, std::vector<Fact>* facts, std::string* error);

// The facts that differ between two records, keyed by (name, layer,
// source): one line each, "- " only in a, "+ " only in b, "~ " in both with
// another status, errno or value. Empty when the records agree.
std::vector<std::string> DiffFacts(const std::vector<Fact>& a, const std::vector<Fact>& b);

// {"schema": 1, "command": "diff", "differences": ["<line>", ...]}
std::string FormatDiffJson(const std::vector<std::string>& lines);

}  // namespace kds::platform::inspect
