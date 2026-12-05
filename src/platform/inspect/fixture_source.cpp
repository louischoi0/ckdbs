// FixtureSource: a FactSource answered from a fixture directory
// (fact_source.hpp). Concurrency: none; one reader on one thread.

#include <dirent.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <fstream>
#include <sstream>

#include "kds/platform/inspect/fact.hpp"
#include "kds/platform/inspect/fact_source.hpp"

namespace kds::platform::inspect {

namespace {

// "refused(EACCES)" -> EACCES; "absent" -> ENOENT; "read" -> 0.
bool ParseManifestStatus(std::string_view text, int* err) {
    if (text == "read") {
        *err = 0;
        return true;
    }
    if (text == "absent") {
        *err = ENOENT;
        return true;
    }
    constexpr std::string_view kRefused = "refused(";
    if (text.starts_with(kRefused) && text.ends_with(")")) {
        return ParseErrnoName(text.substr(kRefused.size(), text.size() - kRefused.size() - 1), err);
    }
    return false;
}

std::vector<std::string> SplitSpaces(std::string_view text) {
    std::vector<std::string> out;
    std::istringstream in{std::string(text)};
    for (std::string word; in >> word;) out.push_back(word);
    std::sort(out.begin(), out.end());
    return out;
}

}  // namespace

std::unique_ptr<FixtureSource> FixtureSource::Open(const std::string& dir, std::string* error) {
    std::ifstream in(dir + "/manifest.tsv");
    if (!in) {
        *error = dir + "/manifest.tsv: cannot be read";
        return nullptr;
    }
    auto source = std::make_unique<FixtureSource>(dir + "/root");
    std::string line;
    for (int line_no = 1; std::getline(in, line); ++line_no) {
        if (line.empty() || line.front() == '#') continue;
        std::vector<std::string> fields;
        std::size_t start = 0;
        for (std::size_t tab; (tab = line.find('\t', start)) != std::string::npos; start = tab + 1) {
            fields.push_back(line.substr(start, tab - start));
        }
        fields.push_back(line.substr(start));
        Row row;
        if (fields.size() < 3 || !ParseManifestStatus(fields[2], &row.err)) {
            *error = dir + "/manifest.tsv:" + std::to_string(line_no) + ": not kind<TAB>source<TAB>status";
            return nullptr;
        }
        row.kind = fields[0];
        if (fields.size() > 3) row.value = fields[3];
        // A source the capture recorded twice keeps its first row, as a
        // reader on the host would have met it first.
        source->rows_.emplace(fields[1], std::move(row));
    }
    return source;
}

const FixtureSource::Row* FixtureSource::Find(const std::string& source) const {
    const auto it = rows_.find(source);
    return it == rows_.end() ? nullptr : &it->second;
}

SourceRead FixtureSource::ReadFile(const std::string& path) {
    if (const Row* row = Find(path); row != nullptr && row->err != 0) return {row->err, {}};
    struct ::stat st {};
    if (::stat((root_ + path).c_str(), &st) != 0 || !S_ISREG(st.st_mode)) return {ENOENT, {}};
    std::ifstream in(root_ + path, std::ios::binary);
    if (!in) return {ENOENT, {}};
    std::ostringstream text;
    text << in.rdbuf();
    return {0, text.str()};
}

SourceListing FixtureSource::ListDir(const std::string& path) {
    if (const Row* row = Find(path); row != nullptr) {
        if (row->err != 0) return {row->err, {}};
        if (row->kind == "dir") return {0, SplitSpaces(row->value)};
    }
    SourceListing listing = ListDirectory(root_ + path);
    if (listing.err != 0) listing.err = ENOENT;  // a fixture's own tree: what it lacks is absent
    return listing;
}

SourceRead FixtureSource::Resolve(const std::string& path) {
    if (const Row* row = Find(path); row != nullptr) {
        if (row->err != 0) return {row->err, {}};
        if (row->kind == "call") return {0, row->value};
    }
    struct ::stat st {};
    if (::stat((root_ + path).c_str(), &st) != 0) return {ENOENT, {}};
    return {0, path};
}

SourceRead FixtureSource::Call(std::string_view name, const std::string& /*arg*/) {
    const auto it = rows_.find(name);
    if (it == rows_.end()) return {ENOENT, {}};
    return {it->second.err, it->second.err == 0 ? it->second.value : std::string()};
}

}  // namespace kds::platform::inspect
