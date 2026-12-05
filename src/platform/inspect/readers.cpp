// ReadDeviceFacts and ReadHostFacts (TOOL-AA-001 §1, §3), keeping the S0
// census's rules (instructions/v3.6.0/tool-aa-001-s0-census.md §4):
//   F1 an ENOENT is `absent` only under a directory that lists; under one
//      that refused, the fact is refused with that directory's errno;
//   F2 a refused listing is one refused fact for the whole set;
//   F3 a fact with two sources is printed once per source, never merged;
//   F4 core type is three facts (CPU part, cpu_capacity, types/);
//   F5 a 0 the C library returns for "unknown" is `absent`;
//   F6 statx's mask decides each field, and a set bit with zero values is
//      "not supported", never a size of 0.
// Nothing here judges a value (R4); every fact names its source (R3).
//
// Concurrency: none; each call reads through its source on the calling
// thread and keeps nothing.

#include <cerrno>
#include <charconv>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <sstream>

#include "kds/platform/inspect/fact_table.hpp"
#include "kds/platform/inspect/readers.hpp"
#include "text.hpp"

namespace kds::platform::inspect {

namespace {

std::string Parent(const std::string& path) {
    const std::size_t slash = path.find_last_of('/');
    if (slash == std::string::npos || slash == 0) return "/";
    return path.substr(0, slash);
}

std::string Basename(const std::string& path) {
    const std::size_t slash = path.find_last_of('/');
    return slash == std::string::npos ? path : path.substr(slash + 1);
}

std::string Join(const std::vector<std::string>& items, std::string_view sep) {
    std::string out;
    for (const std::string& s : items) {
        if (!out.empty()) out += sep;
        out += s;
    }
    return out;
}

// `Key:<spaces>value` lines (/proc/meminfo, /proc/self/status); a value's
// trailing " kB" is the unit the table already names.
std::optional<std::string> FieldOf(std::string_view text, std::string_view key) {
    std::istringstream in{std::string(text)};
    for (std::string line; std::getline(in, line);) {
        const std::size_t colon = line.find(':');
        if (colon == std::string::npos || Trim(std::string_view(line).substr(0, colon)) != key) continue;
        std::string_view value = Trim(std::string_view(line).substr(colon + 1));
        if (value.ends_with(" kB")) value.remove_suffix(3);
        return std::string(value);
    }
    return std::nullopt;
}

class Builder {
public:
    Builder(FactSource& source, std::vector<Fact>& out) : source_(source), out_(out) {}

    FactSource& source() { return source_; }

    Fact& Add(std::string name, std::string layer, std::string source) {
        Fact& f = out_.emplace_back();
        if (const FactRow* row = FindFactRow(name); row != nullptr) {
            f.kind = row->kind;
            f.unit = std::string(row->unit);
        }
        f.name = std::move(name);
        f.layer = std::move(layer);
        f.source = std::move(source);
        return f;
    }

    static void SetStatus(Fact& f, FactStatus status, std::string note = {}) {
        f.status = status;
        f.err = 0;
        f.value.clear();
        f.note = std::move(note);
    }

    // F1: a refusal is printed with its errno; an ENOENT is absent only
    // where the nearest existing ancestor lists.
    void SetFailure(Fact& f, int err, const std::string& path) {
        f.value.clear();
        if (err != ENOENT) {
            f.status = FactStatus::kRefused;
            f.err = err;
            // HostSource's own bound, not the host's refusal: said so (R3).
            if (err == EFBIG) f.note = "larger than the tool's 4 MiB read bound";
            return;
        }
        if (path.empty() || path.front() != '/') {  // a call: ENOENT is "no value"
            SetStatus(f, FactStatus::kAbsent, f.note);
            return;
        }
        for (std::string dir = Parent(path);; dir = Parent(dir)) {
            const int dir_err = ListErr(dir);
            if (dir_err == 0) {
                SetStatus(f, FactStatus::kAbsent);
                return;
            }
            if (dir_err != ENOENT) {
                f.status = FactStatus::kRefused;
                f.err = dir_err;
                f.note = "ENOENT under " + dir + ", which refused its listing";
                return;
            }
            if (dir == "/") {
                SetStatus(f, FactStatus::kAbsent);
                return;
            }
        }
    }

    // A file fact; returns the trimmed text when read.
    std::optional<std::string> File(std::string name, std::string layer, const std::string& path) {
        Fact& f = Add(std::move(name), std::move(layer), path);
        const SourceRead r = source_.ReadFile(path);
        if (r.err != 0) {
            SetFailure(f, r.err, path);
            return std::nullopt;
        }
        SetReadValue(f, r.text);
        return std::string(Trim(r.text));
    }

    // F2: a listing is a fact of its own, its entries space-separated.
    std::optional<std::vector<std::string>> List(std::string name, std::string layer,
                                                 const std::string& path) {
        Fact& f = Add(std::move(name), std::move(layer), path + " (listing)");
        const SourceListing l = source_.ListDir(path);
        const int err = Refine(path, l.err);
        listed_[path] = err;
        if (err != 0) {
            SetFailure(f, err, path);
            return std::nullopt;
        }
        SetReadValue(f, Join(l.entries, " "));
        return l.entries;
    }

    // A call fact; ENOENT from a call is "no value" (F5, F6).
    std::optional<std::string> Call(std::string name, std::string layer, std::string_view call,
                                    const std::string& arg) {
        Fact& f = Add(std::move(name), std::move(layer), std::string(call));
        const SourceRead r = source_.Call(call, arg);
        if (r.err != 0) {
            SetFailure(f, r.err, {});
            return std::nullopt;
        }
        SetReadValue(f, r.text);
        return std::string(Trim(r.text));
    }

    // A `Key: value` line of a file read once per reader; when the file was
    // not read, the fact takes the file's status.
    void Field(std::string name, std::string layer, const std::string& path, std::string_view key,
               const SourceRead& file) {
        Fact& f = Add(std::move(name), std::move(layer), path + " " + std::string(key));
        if (file.err != 0) {
            SetFailure(f, file.err, path);
            return;
        }
        if (const std::optional<std::string> v = FieldOf(file.text, key)) {
            SetReadValue(f, *v);
        } else {
            SetStatus(f, FactStatus::kAbsent, "the file has no " + std::string(key) + " line");
        }
    }

    // Every fact of `names` printed with one status: a set whose source
    // could not be reached (R3: never left out).
    void Each(std::initializer_list<std::string_view> names, const std::string& layer,
              const std::string& source, FactStatus status, const std::string& note) {
        for (std::string_view n : names) SetStatus(Add(std::string(n), layer, source), status, note);
    }

private:
    // A directory's listing errno. An ENOENT listing is checked once more by
    // resolving the path: under procfs `hidepid`, `/proc/1` lists ENOENT but
    // stats EACCES (census §0.2), and that is a refusal, not an absence.
    int Refine(const std::string& dir, int err) {
        if (err != ENOENT) return err;
        const int resolve_err = source_.Resolve(dir).err;
        return resolve_err != 0 && resolve_err != ENOENT ? resolve_err : err;
    }

    int ListErr(const std::string& dir) {
        if (const auto it = listed_.find(dir); it != listed_.end()) return it->second;
        const int err = Refine(dir, source_.ListDir(dir).err);
        listed_.emplace(dir, err);
        return err;
    }

    FactSource& source_;
    std::vector<Fact>& out_;
    std::map<std::string, int> listed_;
};

// ---- device ---------------------------------------------------------------

constexpr std::string_view kQueueFiles[] = {
    "fua",           "write_cache",     "logical_block_size", "physical_block_size", "minimum_io_size",
    "optimal_io_size", "rotational",    "nr_requests",        "discard_granularity", "zoned",
};

// A mountinfo field decodes `\040` and the other octal escapes.
std::string Unescape(std::string_view s) {
    std::string out;
    for (std::size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '\\' && i + 3 < s.size() && s[i + 1] >= '0' && s[i + 1] <= '3') {
            out += static_cast<char>((s[i + 1] - '0') * 64 + (s[i + 2] - '0') * 8 + (s[i + 3] - '0'));
            i += 3;
        } else {
            out += s[i];
        }
    }
    return out;
}

// `dev` is stat(2)'s `st_dev` of the target when it was read. A mount line
// whose `major:minor` is not it (a bind the mount table does not show, as
// PRoot's `/tmp`) is still the line the path names, and each fact says so:
// the reader reports both and chooses neither (R3, R4).
void ReadMount(Builder& b, const std::string& target, const std::optional<std::string>& dev) {
    constexpr std::string_view kPath = "/proc/self/mountinfo";
    static constexpr std::string_view kNames[] = {
        "device.fs.type", "device.fs.source", "device.fs.mount_point", "device.fs.mount_options",
        "device.fs.super_options"};
    const SourceRead r = b.source().ReadFile(std::string(kPath));
    if (r.err != 0) {
        for (std::string_view n : kNames) b.SetFailure(b.Add(std::string(n), "fs", std::string(kPath)), r.err, std::string(kPath));
        return;
    }
    // The longest mount point the target lies under; a later line on the
    // same point shadows an earlier one.
    std::vector<std::string> best;
    std::size_t best_len = 0;
    std::istringstream in(r.text);
    for (std::string line; std::getline(in, line);) {
        std::vector<std::string> p;
        std::istringstream words(line);
        for (std::string w; words >> w;) p.push_back(w);
        if (p.size() < 10) continue;
        const std::string mp = Unescape(p[4]);
        const bool under = target == mp || mp == "/" ||
                           (target.size() > mp.size() && target.starts_with(mp) && target[mp.size()] == '/');
        if (under && mp.size() >= best_len) {
            best = std::move(p);
            best_len = mp.size();
        }
    }
    std::size_t sep = 0;
    while (sep < best.size() && best[sep] != "-") ++sep;
    if (best.empty() || sep + 3 >= best.size()) {
        for (std::string_view n : kNames) {
            Builder::SetStatus(b.Add(std::string(n), "fs", std::string(kPath)), FactStatus::kAbsent,
                               "no mount line holds the target");
        }
        return;
    }
    const std::string values[] = {best[sep + 1], Unescape(best[sep + 2]), Unescape(best[4]), best[5],
                                  best[sep + 3]};
    const std::string disagree = dev && *dev != best[2]
        ? "this line's device " + best[2] + " is not stat(2)'s st_dev " + *dev : std::string();
    std::size_t i = 0;
    for (std::string_view n : kNames) {
        Fact& f = b.Add(std::string(n), "fs", std::string(kPath));
        SetReadValue(f, values[i++]);
        f.note = disagree;  // a kString value carries no parse note
    }
}

// F6, for one statx bit and its two fields.
void ReadStatxPair(Builder& b, const std::string& target, std::uint64_t mask, int mask_err,
                   std::uint64_t bit, std::string_view bit_name,
                   std::pair<std::string_view, std::string_view> names,
                   std::pair<std::string_view, std::string_view> calls, const char* unsupported) {
    const std::string source = "statx(2) " + std::string(bit_name);
    if (mask_err != 0 || (mask & bit) == 0) {
        for (std::string_view n : {names.first, names.second}) {
            Fact& f = b.Add(std::string(n), "fs", source);
            if (mask_err != 0) {
                b.SetFailure(f, mask_err, {});
            } else {
                Builder::SetStatus(f, FactStatus::kAbsent, "stx_mask lacks " + std::string(bit_name));
            }
        }
        return;
    }
    const SourceRead first = b.source().Call(calls.first, target);
    const SourceRead second = b.source().Call(calls.second, target);
    const bool none = first.err == 0 && second.err == 0 && Trim(first.text) == "0" && Trim(second.text) == "0";
    const std::pair<std::string_view, const SourceRead*> both[] = {{names.first, &first},
                                                                    {names.second, &second}};
    for (const auto& [n, r] : both) {
        Fact& f = b.Add(std::string(n), "fs", source);
        if (none) {
            Builder::SetStatus(f, FactStatus::kNotApplicable, unsupported);
        } else if (r->err != 0) {
            b.SetFailure(f, r->err, {});
        } else {
            SetReadValue(f, r->text);
        }
    }
}

void ReadIrqs(Builder& b, const std::string& layer, const std::string& node) {
    const SourceRead dev = b.source().Resolve(node + "/device");
    if (dev.err != 0) {
        b.SetFailure(b.Add("device.irqs", layer, node + "/device/msi_irqs (listing)"), dev.err, node + "/device");
        return;
    }
    // nvme: the controller's PCI device is one below; virtio: one above.
    const std::string candidates[] = {dev.text + "/msi_irqs", dev.text + "/device/msi_irqs",
                                      Parent(dev.text) + "/msi_irqs"};
    std::string chosen = candidates[0];
    // The first candidate that exists: a refused one is the set's answer
    // (F1, F2), never passed over for an ENOENT one.
    for (const std::string& c : candidates) {
        if (b.source().ListDir(c).err != ENOENT) {
            chosen = c;
            break;
        }
    }
    const auto irqs = b.List("device.irqs", layer, chosen);
    if (!irqs) return;
    for (const std::string& irq : *irqs) {
        b.File("device.irq." + irq + ".affinity", layer, "/proc/irq/" + irq + "/smp_affinity_list");
    }
}

void ReadLayer(Builder& b, const std::string& node, const std::string& node_source,
               std::set<std::string>& seen, int depth) {
    // A chain deeper than any stack of dm, md and partitions is a sysfs loop.
    constexpr int kMaxChainDepth = 16;
    if (!seen.insert(node).second || depth > kMaxChainDepth) return;
    const std::string layer = Basename(node);
    SetReadValue(b.Add("device.node", layer, node_source), node);

    const bool partition = b.File("device.partition", layer, node + "/partition").has_value();
    b.File("device.dm.name", layer, node + "/dm/name");
    if (partition) {
        // A partition has no queue or device of its own; its disk is the
        // next layer, the directory above it.
        const std::string why = "a partition: its disk is the next layer";
        for (std::string_view q : kQueueFiles) {
            Builder::SetStatus(b.Add("device.queue." + std::string(q), layer, node + "/queue/" + std::string(q)),
                               FactStatus::kNotApplicable, why);
        }
        b.Each({"device.numa_node", "device.model", "device.vendor", "device.driver", "device.mq",
                "device.irqs", "device.slaves"},
               layer, node, FactStatus::kNotApplicable, why);
        ReadLayer(b, Parent(node), "parent of " + node, seen, depth + 1);
        return;
    }
    for (std::string_view q : kQueueFiles) {
        b.File("device.queue." + std::string(q), layer, node + "/queue/" + std::string(q));
    }
    b.File("device.numa_node", layer, node + "/device/numa_node");
    b.File("device.model", layer, node + "/device/model");
    b.File("device.vendor", layer, node + "/device/vendor");
    {
        Fact& f = b.Add("device.driver", layer, node + "/device/driver");
        const SourceRead r = b.source().Resolve(node + "/device/driver");
        if (r.err != 0) {
            b.SetFailure(f, r.err, node + "/device/driver");
        } else {
            SetReadValue(f, Basename(r.text));
        }
    }
    if (const auto queues = b.List("device.mq", layer, node + "/mq")) {
        for (const std::string& q : *queues) {
            b.File("device.mq." + q + ".cpu_list", layer, node + "/mq/" + q + "/cpu_list");
        }
    }
    ReadIrqs(b, layer, node);
    if (const auto slaves = b.List("device.slaves", layer, node + "/slaves")) {
        for (const std::string& s : *slaves) {
            const std::string link = "/sys/class/block/" + s;
            const SourceRead r = b.source().Resolve(link);
            if (r.err != 0) {
                b.SetFailure(b.Add("device.node", s, link), r.err, link);
                continue;
            }
            ReadLayer(b, r.text, link, seen, depth + 1);
        }
    }
}

// ---- host -----------------------------------------------------------------

constexpr std::string_view kCpuDir = "/sys/devices/system/cpu";

struct CpuInfo {
    std::string implementer;
    std::string part;
};

// /proc/cpuinfo's blocks by `processor`, and whether any block carries an
// x86 `flags` line (and whether it names `hypervisor`).
std::map<int, CpuInfo> ParseCpuInfo(std::string_view text, std::optional<bool>* hypervisor_flag) {
    std::map<int, CpuInfo> cpus;
    int current = -1;
    std::istringstream in{std::string(text)};
    for (std::string line; std::getline(in, line);) {
        const std::size_t colon = line.find(':');
        if (colon == std::string::npos) continue;
        const std::string_view key = Trim(std::string_view(line).substr(0, colon));
        const std::string_view value = Trim(std::string_view(line).substr(colon + 1));
        std::int64_t n = 0;
        if (key == "processor" && ParseInt64(value, &n)) {
            current = static_cast<int>(n);
            cpus[current];
        } else if (current >= 0 && key == "CPU implementer") {
            cpus[current].implementer = value;
        } else if (current >= 0 && key == "CPU part") {
            cpus[current].part = value;
        } else if (key == "flags" && !hypervisor_flag->has_value()) {
            std::istringstream words{std::string(value)};
            bool found = false;
            for (std::string w; words >> w;) found = found || w == "hypervisor";
            *hypervisor_flag = found;
        }
    }
    return cpus;
}

void ReadCpus(Builder& b) {
    const std::string dir(kCpuDir);
    b.Call("host.cpu.affinity", "host", call::kSchedGetaffinity, {});
    const SourceRead status = b.source().ReadFile("/proc/self/status");
    b.Field("host.cpu.affinity", "host", "/proc/self/status", "Cpus_allowed_list", status);
    std::optional<std::string> possible;
    for (std::string_view f : {"online", "possible", "present", "offline", "isolated"}) {
        auto v = b.File("host.cpu." + std::string(f), "host", dir + "/" + std::string(f));
        if (f == "possible") possible = std::move(v);
    }
    b.File("host.cpu.smt.control", "host", dir + "/smt/control");
    b.File("host.cpu.smt.active", "host", dir + "/smt/active");
    if (const auto types = b.List("host.cpu.types", "host", dir + "/types")) {
        for (const std::string& t : *types) {
            b.File("host.cpu.types." + t + ".cpus", "host", dir + "/types/" + t + "/cpulist");
        }
    }

    std::optional<bool> hypervisor_flag;
    const SourceRead cpuinfo = b.source().ReadFile("/proc/cpuinfo");
    const std::map<int, CpuInfo> info =
        cpuinfo.err == 0 ? ParseCpuInfo(cpuinfo.text, &hypervisor_flag) : std::map<int, CpuInfo>{};

    // Every possible CPU; where `possible` is unreadable, the CPUs the
    // directory lists.
    std::vector<int> cpus;
    if (!possible || !ParseCpuList(*possible, &cpus) || cpus.empty()) {
        cpus.clear();
        if (const SourceListing l = b.source().ListDir(dir); l.err == 0) {
            for (const std::string& e : l.entries) {
                std::int64_t n = 0;
                if (e.starts_with("cpu") && ParseInt64(std::string_view(e).substr(3), &n)) {
                    cpus.push_back(static_cast<int>(n));
                }
            }
        }
    }
    for (const int c : cpus) {
        const std::string n = std::to_string(c);
        const std::string base = dir + "/cpu" + n;
        const std::string prefix = "host.cpu." + n + ".";
        b.File(prefix + "smt_siblings", "host", base + "/topology/thread_siblings_list");
        b.File(prefix + "core_cpus", "host", base + "/topology/core_cpus_list");
        b.File(prefix + "cluster", "host", base + "/topology/cluster_cpus_list");
        b.File(prefix + "core_id", "host", base + "/topology/core_id");
        b.File(prefix + "package", "host", base + "/topology/physical_package_id");
        b.File(prefix + "capacity", "host", base + "/cpu_capacity");
        b.File(prefix + "online", "host", base + "/online");
        for (const auto& [field, key] : {std::pair<std::string_view, std::string_view>{"implementer", "CPU implementer"},
                                         {"part", "CPU part"}}) {
            Fact& f = b.Add(prefix + std::string(field), "host", "/proc/cpuinfo " + std::string(key));
            if (cpuinfo.err != 0) {
                b.SetFailure(f, cpuinfo.err, "/proc/cpuinfo");
                continue;
            }
            const auto it = info.find(c);
            const std::string& v = it == info.end() ? std::string() : field == "part" ? it->second.part
                                                                                      : it->second.implementer;
            if (v.empty()) {
                Builder::SetStatus(f, FactStatus::kAbsent, "no " + std::string(key) + " line for this CPU");
            } else {
                SetReadValue(f, v);
            }
        }
        b.File(prefix + "of_node.compatible", "host", base + "/of_node/compatible");
        if (const auto caches = b.List(prefix + "caches", "host", base + "/cache")) {
            for (const std::string& index : *caches) {
                if (!index.starts_with("index")) continue;
                const std::string cache = base + "/cache/" + index;
                const std::string cp = prefix + "cache." + index.substr(5) + ".";
                b.File(cp + "level", "host", cache + "/level");
                b.File(cp + "type", "host", cache + "/type");
                b.File(cp + "size", "host", cache + "/size");
                b.File(cp + "line_size", "host", cache + "/coherency_line_size");
                b.File(cp + "shared_cpus", "host", cache + "/shared_cpu_list");
            }
        }
    }
    b.Call("host.cache.l1d.size", "host", call::kL1dSize, {});
    b.Call("host.cache.l1d.line_size", "host", call::kL1dLine, {});
    b.Call("host.cache.l2.size", "host", call::kL2Size, {});
    b.Call("host.cache.l3.size", "host", call::kL3Size, {});

    Fact& hv = b.Add("host.hypervisor.cpu_flag", "host", "/proc/cpuinfo flags");
    if (cpuinfo.err != 0) {
        b.SetFailure(hv, cpuinfo.err, "/proc/cpuinfo");
    } else if (!hypervisor_flag) {
        Builder::SetStatus(hv, FactStatus::kAbsent, "the file has no flags line");
    } else {
        SetReadValue(hv, *hypervisor_flag ? "1" : "0");
    }

    b.Field("host.numa.mems_allowed", "host", "/proc/self/status", "Mems_allowed_list", status);
    b.Field("host.tracer", "host", "/proc/self/status", "TracerPid", status);
}

void ReadMemory(Builder& b) {
    const std::string node_dir = "/sys/devices/system/node";
    if (const auto nodes = b.List("host.numa.nodes", "host", node_dir)) {
        for (const std::string& node : *nodes) {
            if (!node.starts_with("node") || node.size() == 4) continue;
            const std::string n = node.substr(4);
            b.File("host.numa." + n + ".cpus", "host", node_dir + "/" + node + "/cpulist");
            const std::string meminfo = node_dir + "/" + node + "/meminfo";
            const SourceRead r = b.source().ReadFile(meminfo);
            // A node's meminfo lines read "Node <n> MemTotal: ...".
            b.Field("host.numa." + n + ".mem_total", "host", meminfo, "Node " + n + " MemTotal", r);
        }
    }
    const SourceRead meminfo = b.source().ReadFile("/proc/meminfo");
    b.Field("host.memory.total", "host", "/proc/meminfo", "MemTotal", meminfo);
    b.Field("host.hugepages.free", "host", "/proc/meminfo", "HugePages_Free", meminfo);
    const std::string huge = "/sys/kernel/mm/hugepages";
    if (const auto sizes = b.List("host.hugepages.sizes", "host", huge)) {
        for (const std::string& s : *sizes) b.File("host.hugepages." + s + ".free", "host", huge + "/" + s + "/free_hugepages");
    }
    b.Call("host.page_size", "host", call::kPageSize, {});
    {
        Fact& f = b.Add("host.thp.mode", "host", "/sys/kernel/mm/transparent_hugepage/enabled");
        const SourceRead r = b.source().ReadFile(f.source);
        if (r.err != 0) {
            b.SetFailure(f, r.err, f.source);
        } else {
            // "always [madvise] never": the bracketed word is the mode.
            const std::size_t open = r.text.find('[');
            const std::size_t close = r.text.find(']', open);
            SetReadValue(f, open == std::string::npos || close == std::string::npos
                                     ? std::string_view(r.text)
                                     : std::string_view(r.text).substr(open + 1, close - open - 1));
        }
    }
    {
        const SourceRead r = b.source().Call(call::kRlimitMemlock, {});
        std::vector<std::string> limits;
        if (r.err == 0) {
            std::string text = r.text;  // tolerates the capture's "(soft, hard)"
            for (char& ch : text) {
                if (ch == '(' || ch == ')' || ch == ',') ch = ' ';
            }
            std::istringstream in(text);
            for (std::string w; in >> w;) limits.push_back(w);
        }
        const char* names[] = {"host.rlimit.memlock.soft", "host.rlimit.memlock.hard"};
        for (std::size_t i = 0; i < 2; ++i) {
            Fact& f = b.Add(names[i], "host", std::string(call::kRlimitMemlock));
            if (r.err != 0) {
                b.SetFailure(f, r.err, {});
            } else if (limits.size() != 2) {
                Builder::SetStatus(f, FactStatus::kAbsent, "the call's answer is not <soft> <hard>");
            } else {
                SetReadValue(f, limits[i]);  // "unlimited" stays text, with its note
            }
        }
    }
}

void ReadCgroups(Builder& b) {
    const std::string path = "/proc/self/cgroup";
    const SourceRead r = b.source().ReadFile(path);
    std::optional<std::string> v2;
    std::optional<std::string> v1_cpuset;
    if (r.err == 0) {
        std::istringstream in(r.text);
        for (std::string line; std::getline(in, line);) {
            const std::size_t a = line.find(':');
            const std::size_t c = a == std::string::npos ? a : line.find(':', a + 1);
            if (c == std::string::npos) continue;
            const std::string controllers = line.substr(a + 1, c - a - 1);
            const std::string p = line.substr(c + 1);
            if (line.starts_with("0::")) v2 = p;
            std::istringstream cs(controllers);
            for (std::string ctl; std::getline(cs, ctl, ',');) {
                if (ctl == "cpuset") v1_cpuset = p;
            }
        }
    }
    const auto path_fact = [&](const char* name, const std::optional<std::string>& value, const char* line) {
        Fact& f = b.Add(name, "host", path);
        if (r.err != 0) {
            b.SetFailure(f, r.err, path);
        } else if (!value) {
            Builder::SetStatus(f, FactStatus::kAbsent, std::string("no ") + line + " line");
        } else {
            SetReadValue(f, *value);
        }
    };
    path_fact("host.cgroup.path", v2, "0::");
    path_fact("host.cgroup.v1.cpuset_path", v1_cpuset, "cpuset");

    const auto under = [](const std::string& root, const std::string& p) {
        return p == "/" ? root : root + p;
    };
    constexpr std::pair<std::string_view, std::string_view> kV2Files[] = {
        {"host.cgroup.cpuset.cpus.effective", "cpuset.cpus.effective"},
        {"host.cgroup.cpuset.mems.effective", "cpuset.mems.effective"},
        {"host.cgroup.cpu.max", "cpu.max"},
        {"host.cgroup.memory.max", "memory.max"}};
    for (const auto& [name, file] : kV2Files) {
        if (v2) {
            b.File(std::string(name), "host", under("/sys/fs/cgroup", *v2) + "/" + std::string(file));
        } else {
            Builder::SetStatus(b.Add(std::string(name), "host", "/sys/fs/cgroup/<path>/" + std::string(file)),
                               FactStatus::kNotApplicable, "no cgroup v2 membership read from " + path);
        }
    }
    if (v1_cpuset) {
        b.File("host.cgroup.v1.cpuset.cpus", "host", under("/sys/fs/cgroup/cpuset", *v1_cpuset) + "/cpuset.effective_cpus");
        b.File("host.cgroup.v1.cpuset.cpus", "host", under("/dev/cpuset", *v1_cpuset) + "/effective_cpus");
    } else {
        Builder::SetStatus(b.Add("host.cgroup.v1.cpuset.cpus", "host", "/sys/fs/cgroup/cpuset/<path>/cpuset.effective_cpus"),
                           FactStatus::kNotApplicable, "no cgroup v1 cpuset membership read from " + path);
    }
}

void ReadEnvironment(Builder& b) {
    for (const char* marker : {"/.dockerenv", "/run/.containerenv"}) {
        Fact& f = b.Add("host.container.marker", "host", marker);
        const SourceRead r = b.source().ReadFile(marker);
        if (r.err != 0) {
            b.SetFailure(f, r.err, marker);
        } else {
            SetReadValue(f, "1");
        }
    }
    {
        Fact& f = b.Add("host.container.pid1_cgroup", "host", "/proc/1/cgroup");
        const SourceRead r = b.source().ReadFile(f.source);
        if (r.err != 0) {
            b.SetFailure(f, r.err, f.source);
        } else {
            std::string text(Trim(r.text));
            for (char& ch : text) {
                if (ch == '\n') ch = ';';
            }
            SetReadValue(f, text);
        }
    }
    b.File("host.hypervisor.type", "host", "/sys/hypervisor/type");
    b.File("host.dmi.sys_vendor", "host", "/sys/class/dmi/id/sys_vendor");
    {
        Fact& f = b.Add("host.devicetree.compatible", "host", "/sys/firmware/devicetree/base/compatible");
        const SourceRead r = b.source().ReadFile(f.source);
        if (r.err != 0) {
            b.SetFailure(f, r.err, f.source);
        } else {
            std::string text(Trim(r.text));  // NUL-separated strings
            for (char& ch : text) {
                if (ch == '\0') ch = ',';
            }
            SetReadValue(f, text);
        }
    }
}

void ReadKernel(Builder& b, const HostOptions& options) {
    b.Call("kernel.release", "host", call::kUnameRelease, {});
    b.File("kernel.release", "host", "/proc/sys/kernel/osrelease");
    b.File("kernel.version", "host", "/proc/version");
    b.File("kernel.io_uring.disabled", "host", "/proc/sys/kernel/io_uring_disabled");
    b.File("kernel.io_uring.group", "host", "/proc/sys/kernel/io_uring_group");
    if (options.io_uring_setup) {
        Fact& f = b.Add("kernel.io_uring.setup", "host", std::string(call::kIoUringSetup));
        const SourceRead r = b.source().Call(call::kIoUringSetup, {});
        if (r.err != 0) {
            // A refused setup is the answer this fact asks for; ENOENT here
            // is the fixture's "not captured".
            b.SetFailure(f, r.err, {});
        } else {
            SetReadValue(f, "1");
        }
    } else {
        Builder::SetStatus(b.Add("kernel.io_uring.setup", "host", std::string(call::kIoUringSetup)),
                           FactStatus::kNotApplicable, "--no-setup");
    }
}

}  // namespace

std::vector<Fact> ReadDeviceFacts(FactSource& source, const std::string& path) {
    std::vector<Fact> facts;
    Builder b(source, facts);
    std::string target = path;
    {
        Fact& f = b.Add("device.path", "fs", "realpath(3) " + path);
        const SourceRead r = source.Resolve(path);
        if (r.err != 0) {
            b.SetFailure(f, r.err, path);
            // Nothing below an unresolved target is its own: a relative or
            // refused path would otherwise match the root mount.
            b.Each({"device.st_dev", "device.fs.type", "device.fs.source", "device.fs.mount_point",
                    "device.fs.mount_options", "device.fs.super_options", "device.dio.mem_align",
                    "device.dio.offset_align", "device.atomic_write.unit_min", "device.atomic_write.unit_max",
                    "device.node"},
                   "fs", path, FactStatus::kNotApplicable, "the target was not resolved");
            return facts;
        }
        target = r.text;
        SetReadValue(f, target);
    }
    const std::optional<std::string> dev = b.Call("device.st_dev", "fs", call::kStatDev, target);
    ReadMount(b, target, dev);

    const SourceRead mask_read = source.Call(call::kStatxMask, target);
    std::uint64_t mask = 0;
    int mask_err = mask_read.err;
    if (mask_err == 0) {
        const std::string_view m = Trim(mask_read.text);
        const bool hex = m.starts_with("0x");
        const auto [end, ec] = std::from_chars(m.data() + (hex ? 2 : 0), m.data() + m.size(), mask, hex ? 16 : 10);
        if (ec != std::errc() || end != m.data() + m.size()) mask_err = ENOENT;
    }
    ReadStatxPair(b, target, mask, mask_err, 0x2000, "STATX_DIOALIGN",
                  {"device.dio.mem_align", "device.dio.offset_align"},
                  {call::kStatxDioMemAlign, call::kStatxDioOffsetAlign},
                  "direct I/O not supported on this file (STATX_DIOALIGN set, both alignments 0)");
    ReadStatxPair(b, target, mask, mask_err, 0x10000, "STATX_WRITE_ATOMIC",
                  {"device.atomic_write.unit_min", "device.atomic_write.unit_max"},
                  {call::kStatxAtomicMin, call::kStatxAtomicMax},
                  "atomic writes not supported on this file (STATX_WRITE_ATOMIC set, both units 0)");

    if (!dev) {
        Builder::SetStatus(b.Add("device.node", "device", "/sys/dev/block/<major>:<minor>"),
                           FactStatus::kNotApplicable, "st_dev not read");
        return facts;
    }
    const std::string link = "/sys/dev/block/" + *dev;
    const SourceRead node = source.Resolve(link);
    if (node.err != 0) {
        b.SetFailure(b.Add("device.node", "device", link), node.err, link);
        return facts;
    }
    std::set<std::string> seen;
    ReadLayer(b, node.text, link, seen, 0);
    return facts;
}

std::vector<Fact> ReadHostFacts(FactSource& source, const HostOptions& options) {
    std::vector<Fact> facts;
    Builder b(source, facts);
    ReadKernel(b, options);
    ReadCpus(b);
    ReadMemory(b);
    ReadCgroups(b);
    ReadEnvironment(b);
    return facts;
}

}  // namespace kds::platform::inspect
