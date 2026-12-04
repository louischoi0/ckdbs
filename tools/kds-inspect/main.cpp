// kds-inspect: prints what the host and a volume's devices report, read-only
// (TOOL-AA-001 §2; manual/server/kds-inspect.md).
//
//   kds-inspect host [--no-setup]
//   kds-inspect device <path>
//   kds-inspect config <kds.conf> [--no-setup]
//   kds-inspect diff <a.json> <b.json>
//
// Every command takes --format=text|json; host, device and config take
// --fixture=<dir> to read a fixture tree instead of this host. Exit: 0 when
// every fact was read, absent or not applicable; 2 when any was refused;
// for diff, 0 when the records agree and 1 when they differ; 3 on a usage
// or input error.
//
// Concurrency: one thread, no state beyond main's locals.

#include <cerrno>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "kds/platform/inspect/fact_table.hpp"
#include "kds/platform/inspect/readers.hpp"
#include "kds/server/config_file.hpp"

namespace inspect = kds::platform::inspect;

namespace {

constexpr int kExitRefused = 2;
constexpr int kExitDiffers = 1;
constexpr int kExitUsage = 3;

int Usage(const std::string& why) {
    std::cerr << "kds-inspect: " << why << "\n"
              << "usage: kds-inspect host [--no-setup]\n"
              << "       kds-inspect device <path>\n"
              << "       kds-inspect config <kds.conf> [--no-setup]\n"
              << "       kds-inspect diff <a.json> <b.json>\n"
              << "options: --format=text|json  --fixture=<dir> (host, device, config)\n";
    return kExitUsage;
}

bool ReadWholeFile(const std::string& path, std::string* out) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    std::ostringstream text;
    text << in.rdbuf();
    *out = text.str();
    return true;
}

// Facts of the config itself: each value with the file it came from.
inspect::Fact ConfigFact(const std::string& name, const std::string& source) {
    inspect::Fact f;
    f.name = name;
    f.layer = "config";
    f.source = source;
    if (const inspect::FactRow* row = inspect::FindFactRow(name)) {
        f.kind = row->kind;
        f.unit = std::string(row->unit);
    }
    return f;
}

// The device facts of a configured path, each layer named "<key>/<layer>"
// so two paths on one device stay two sets. A path that does not exist yet
// is read through the directory that would hold it.
void AppendPathFacts(inspect::FactSource& source, const std::string& key, const std::string& path,
                     std::vector<inspect::Fact>& out) {
    std::string target = path;
    if (source.Resolve(target).err == ENOENT) {
        const std::size_t slash = target.find_last_of('/');
        target = slash == std::string::npos ? "." : slash == 0 ? "/" : target.substr(0, slash);
    }
    for (inspect::Fact& f : inspect::ReadDeviceFacts(source, target)) {
        f.layer = key + "/" + f.layer;
        if (target != path && f.name == "device.path") f.note = "the path does not exist; its directory is read";
        out.push_back(std::move(f));
    }
}

bool Config(inspect::FactSource& source, const std::string& conf, const inspect::HostOptions& options,
           std::vector<inspect::Fact>& out, std::string* error) {
    kds::StatusOr<kds::server::ConfigFile> file = kds::server::ConfigFile::Load(conf);
    if (!file.ok()) {
        *error = file.status().message();
        return false;
    }
    const kds::server::ConfigFile& cfg = file.value();
    {
        inspect::Fact f = ConfigFact("config.file", conf);
        inspect::SetReadValue(f, conf);
        out.push_back(std::move(f));
    }
    // A relative path is read against this process's directory; the server
    // resolves it against its own.
    std::string data_file;
    for (const char* key : {"data_file", "wal_dir", "cores", "reactor_cpus"}) {
        inspect::Fact f = ConfigFact(std::string("config.") + key, conf + " " + key);
        if (cfg.Has(key)) {
            kds::StatusOr<std::string> v = cfg.GetString(key);
            if (!v.ok()) {
                *error = v.status().message();
                return false;
            }
            inspect::SetReadValue(f, v.value());
        } else if (std::string(key) == "wal_dir" && !data_file.empty()) {
            inspect::SetReadValue(f, data_file + ".wal");
            f.note = "unset: <data_file>.wal";
        } else {
            f.status = inspect::FactStatus::kAbsent;
            f.note = "unset in the file";
        }
        if (std::string(key) == "data_file" && f.status == inspect::FactStatus::kRead) data_file = f.value;
        const bool is_path = std::string(key) == "data_file" || std::string(key) == "wal_dir";
        const std::string path = f.value;
        const bool read = f.status == inspect::FactStatus::kRead;
        out.push_back(std::move(f));
        if (is_path && read) AppendPathFacts(source, key, path, out);
    }
    // cores and reactor_cpus touch the CPUs: the host facts follow them.
    for (inspect::Fact& f : inspect::ReadHostFacts(source, options)) out.push_back(std::move(f));
    return true;
}

}  // namespace

int main(int argc, char** argv) {
    std::vector<std::string> args;
    std::string format = "text";
    std::string fixture;
    inspect::HostOptions options;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        if (a.starts_with("--format=")) {
            format = a.substr(9);
            if (format != "text" && format != "json") return Usage("--format is text or json");
        } else if (a.starts_with("--fixture=")) {
            fixture = a.substr(10);
        } else if (a == "--no-setup") {
            options.io_uring_setup = false;
        } else if (a.starts_with("--")) {
            return Usage("unknown option " + a);
        } else {
            args.push_back(a);
        }
    }
    if (args.empty()) return Usage("no command");
    const std::string& command = args[0];

    if (command == "diff") {
        if (args.size() != 3) return Usage("diff takes two saved JSON records");
        std::vector<inspect::Fact> records[2];
        for (int i = 0; i < 2; ++i) {
            std::string text;
            std::string error;
            if (!ReadWholeFile(args[1 + i], &text)) return Usage(args[1 + i] + ": cannot be read");
            if (!inspect::ParseJson(text, &records[i], &error)) return Usage(args[1 + i] + ": " + error);
        }
        const std::vector<std::string> lines = inspect::DiffFacts(records[0], records[1]);
        if (format == "json") {
            std::cout << inspect::FormatDiffJson(lines);
        } else {
            for (const std::string& line : lines) std::cout << line << '\n';
        }
        return lines.empty() ? 0 : kExitDiffers;
    }

    std::unique_ptr<inspect::FactSource> source;
    if (fixture.empty()) {
        source = inspect::MakeHostSource();
    } else {
        std::string error;
        source = inspect::FixtureSource::Open(fixture, &error);
        if (source == nullptr) return Usage(error);
    }

    std::vector<inspect::Fact> facts;
    if (command == "host") {
        if (args.size() != 1) return Usage("host takes no argument");
        facts = inspect::ReadHostFacts(*source, options);
    } else if (command == "device") {
        if (args.size() != 2) return Usage("device takes one path");
        facts = inspect::ReadDeviceFacts(*source, args[1]);
    } else if (command == "config") {
        if (args.size() != 2) return Usage("config takes one kds.conf");
        std::string error;
        if (!Config(*source, args[1], options, facts, &error)) return Usage(error);
    } else {
        return Usage("unknown command " + command);
    }
    std::cout << (format == "json" ? inspect::FormatJson(command, facts) : inspect::FormatText(facts));
    return inspect::AnyRefused(facts) ? kExitRefused : 0;
}
