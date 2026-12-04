// The fact record's helpers (TOOL-AA-001 §1). Concurrency: none; pure
// functions over their arguments.

#include "kds/platform/inspect/fact.hpp"

#include <cerrno>

#include "kds/platform/inspect/fact_table.hpp"
#include "text.hpp"

namespace kds::platform::inspect {

namespace {

constexpr std::string_view kStatusNames[] = {"read", "refused", "absent", "not_applicable"};
constexpr std::string_view kKindNames[] = {"bool", "int", "string", "cpu_list"};

struct ErrnoEntry {
    int err;
    std::string_view name;
};
// The errnos a read of /sys, /proc or a call is seen to return; another
// prints as E<n>.
constexpr ErrnoEntry kErrnos[] = {
    {EPERM, "EPERM"},     {ENOENT, "ENOENT"},   {EIO, "EIO"},         {ENXIO, "ENXIO"},
    {EBADF, "EBADF"},     {ENOMEM, "ENOMEM"},   {EACCES, "EACCES"},   {EFAULT, "EFAULT"},
    {EBUSY, "EBUSY"},     {ENODEV, "ENODEV"},   {ENOTDIR, "ENOTDIR"}, {EISDIR, "EISDIR"},
    {EINVAL, "EINVAL"},   {EMFILE, "EMFILE"},   {ENOSPC, "ENOSPC"},   {ERANGE, "ERANGE"},
    {ENOSYS, "ENOSYS"},   {ELOOP, "ELOOP"},     {ENODATA, "ENODATA"}, {EOPNOTSUPP, "EOPNOTSUPP"},
    {ENAMETOOLONG, "ENAMETOOLONG"}, {EFBIG, "EFBIG"},
};

// One dotted component of `pattern` against `name`: `<n>` matches any one
// non-empty component.
bool MatchesPattern(std::string_view pattern, std::string_view name) {
    for (;;) {
        const std::size_t pd = pattern.find('.');
        const std::size_t nd = name.find('.');
        const std::string_view pc = pattern.substr(0, pd);
        const std::string_view nc = name.substr(0, nd);
        if (pc == "<n>" ? nc.empty() : pc != nc) return false;
        if (pd == std::string_view::npos || nd == std::string_view::npos) {
            return pd == std::string_view::npos && nd == std::string_view::npos;
        }
        pattern.remove_prefix(pd + 1);
        name.remove_prefix(nd + 1);
    }
}

}  // namespace

std::string_view StatusName(FactStatus status) { return kStatusNames[static_cast<int>(status)]; }

bool ParseStatusName(std::string_view text, FactStatus* out) {
    for (std::size_t i = 0; i < std::size(kStatusNames); ++i) {
        if (kStatusNames[i] == text) {
            *out = static_cast<FactStatus>(i);
            return true;
        }
    }
    return false;
}

std::string_view KindName(ValueKind kind) { return kKindNames[static_cast<int>(kind)]; }

bool ParseKindName(std::string_view text, ValueKind* out) {
    for (std::size_t i = 0; i < std::size(kKindNames); ++i) {
        if (kKindNames[i] == text) {
            *out = static_cast<ValueKind>(i);
            return true;
        }
    }
    return false;
}

std::string ErrnoName(int err) {
    for (const ErrnoEntry& e : kErrnos) {
        if (e.err == err) return std::string(e.name);
    }
    return "E" + std::to_string(err);
}

bool ParseErrnoName(std::string_view name, int* out) {
    for (const ErrnoEntry& e : kErrnos) {
        if (e.name == name) {
            *out = e.err;
            return true;
        }
    }
    std::int64_t n = 0;
    if (name.size() > 1 && name[0] == 'E' && ParseInt64(name.substr(1), &n) && n > 0 && n < (1 << 16)) {
        *out = static_cast<int>(n);
        return true;
    }
    return false;
}

bool ParseCpuList(std::string_view text, std::vector<int>* out) {
    // A kernel list spans at most CONFIG_NR_CPUS (8192 on the largest
    // distribution kernels); a CPU number past 2^16 is not a CPU list.
    constexpr std::int64_t kMaxCpu = 1 << 16;
    std::vector<bool> seen;
    text = Trim(text);
    while (!text.empty()) {
        const std::size_t comma = text.find(',');
        const std::string_view item = Trim(text.substr(0, comma));
        text = comma == std::string_view::npos ? std::string_view{} : text.substr(comma + 1);
        if (item.empty()) continue;
        const std::size_t dash = item.find('-');
        std::int64_t lo = 0;
        std::int64_t hi = 0;
        if (!ParseInt64(item.substr(0, dash), &lo)) return false;
        hi = lo;
        if (dash != std::string_view::npos && !ParseInt64(item.substr(dash + 1), &hi)) return false;
        if (lo < 0 || hi < lo || hi > kMaxCpu) return false;
        if (seen.size() <= static_cast<std::size_t>(hi)) seen.resize(static_cast<std::size_t>(hi) + 1);
        for (std::int64_t c = lo; c <= hi; ++c) seen[static_cast<std::size_t>(c)] = true;
    }
    out->clear();
    for (std::size_t c = 0; c < seen.size(); ++c) {
        if (seen[c]) out->push_back(static_cast<int>(c));
    }
    return true;
}

bool CanonicalCpuList(std::string_view text, std::string* out) {
    std::vector<int> cpus;
    if (!ParseCpuList(text, &cpus)) return false;
    std::string result;
    for (std::size_t i = 0; i < cpus.size();) {
        const int lo = cpus[i];
        int hi = lo;
        for (++i; i < cpus.size() && cpus[i] == hi + 1; ++i) hi = cpus[i];
        if (!result.empty()) result += ',';
        result += std::to_string(lo);
        if (hi != lo) result += '-' + std::to_string(hi);
    }
    *out = std::move(result);
    return true;
}

void SetReadValue(Fact& f, std::string_view text) {
    text = Trim(text);
    f.status = FactStatus::kRead;
    f.err = 0;
    switch (f.kind) {
        case ValueKind::kBool:
            if (text == "1" || text == "Y") {
                f.value = "true";
                return;
            }
            if (text == "0" || text == "N") {
                f.value = "false";
                return;
            }
            break;
        case ValueKind::kInt: {
            std::int64_t v = 0;
            if (ParseInt64(text, &v)) {
                f.value = std::to_string(v);
                return;
            }
            // sysfs cache sizes read "48K"; the table's unit is bytes.
            constexpr std::int64_t kKiB = 1024;
            if (f.unit == "bytes" && text.size() > 1 && ParseInt64(text.substr(0, text.size() - 1), &v)) {
                const char suffix = text.back();
                if (suffix == 'K' || suffix == 'M' || suffix == 'G') {
                    const int shift = suffix == 'K' ? 1 : suffix == 'M' ? 2 : 3;
                    for (int i = 0; i < shift; ++i) v *= kKiB;
                    f.value = std::to_string(v);
                    return;
                }
            }
            break;
        }
        case ValueKind::kCpuList:
            if (CanonicalCpuList(text, &f.value)) return;
            break;
        case ValueKind::kString:
            f.value = std::string(text);
            return;
    }
    f.note = "read as text; not of kind " + std::string(KindName(f.kind));
    f.kind = ValueKind::kString;
    f.unit.clear();  // "unlimited" is not a count of bytes
    f.value = std::string(text);
}

bool AnyRefused(const std::vector<Fact>& facts) {
    for (const Fact& f : facts) {
        if (f.status == FactStatus::kRefused) return true;
    }
    return false;
}

const FactRow* FindFactRow(std::string_view name) {
    for (const FactRow& row : kFactTable) {
        if (MatchesPattern(row.name, name)) return &row;
    }
    return nullptr;
}

}  // namespace kds::platform::inspect
