#pragma once

// FactSource: the one seam every file read and system call of the readers
// goes through (TOOL-AA-001 §1, R6). HostSource asks the running host;
// FixtureSource answers from a captured or hand-written tree laid out like
// `/sys` and `/proc` plus a manifest of statuses and call results, so every
// reader runs in the suite on hosts the suite does not run on.
//
// Concurrency: none. A source is used by one reader on one thread.

#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace kds::platform::inspect {

// err 0: answered. ENOENT: the path does not exist, or a call succeeded
// without the value (an unset statx bit, a sysconf 0). Anything else: the
// errno the host refused with.
struct SourceRead {
    int err = 0;
    std::string text;
};

struct SourceListing {
    int err = 0;
    std::vector<std::string> entries;  // sorted, without "." and ".."
};

// The calls a reader makes, by the names the S0 manifest records them under.
// `arg` is the target path for the path calls and empty otherwise.
namespace call {
inline constexpr std::string_view kStatDev = "stat(2)";                      // "<major>:<minor>"
inline constexpr std::string_view kStatxMask = "statx(2) stx_mask";          // "0x<hex>"
inline constexpr std::string_view kStatxDioMemAlign = "statx(2) stx_dio_mem_align";
inline constexpr std::string_view kStatxDioOffsetAlign = "statx(2) stx_dio_offset_align";
inline constexpr std::string_view kStatxAtomicMin = "statx(2) stx_atomic_write_unit_min";
inline constexpr std::string_view kStatxAtomicMax = "statx(2) stx_atomic_write_unit_max";
inline constexpr std::string_view kUnameRelease = "uname(2)";
inline constexpr std::string_view kIoUringSetup = "io_uring_setup(2), 8 entries";  // "ok"
inline constexpr std::string_view kSchedGetaffinity = "sched_getaffinity(2)";      // a CPU list
inline constexpr std::string_view kPageSize = "sysconf(_SC_PAGESIZE)";
inline constexpr std::string_view kL1dSize = "sysconf(_SC_LEVEL1_DCACHE_SIZE)";
inline constexpr std::string_view kL1dLine = "sysconf(_SC_LEVEL1_DCACHE_LINESIZE)";
inline constexpr std::string_view kL2Size = "sysconf(_SC_LEVEL2_CACHE_SIZE)";
inline constexpr std::string_view kL3Size = "sysconf(_SC_LEVEL3_CACHE_SIZE)";
inline constexpr std::string_view kRlimitMemlock = "getrlimit(RLIMIT_MEMLOCK)";    // "<soft> <hard>"
}  // namespace call

// A directory's entries through opendir(3), sorted; the errno on failure.
// The one directory walk both sources use.
SourceListing ListDirectory(const std::string& path);

class FactSource {
public:
    virtual ~FactSource() = default;
    virtual SourceRead ReadFile(const std::string& path) = 0;
    virtual SourceListing ListDir(const std::string& path) = 0;
    // The path with every symlink resolved (realpath(3)).
    virtual SourceRead Resolve(const std::string& path) = 0;
    virtual SourceRead Call(std::string_view name, const std::string& arg) = 0;
};

// The running host. Reads only; the one call that is more than a read is
// kIoUringSetup, which makes a ring and closes it at once (the order's Q3).
std::unique_ptr<FactSource> MakeHostSource();

// A fixture directory: `<dir>/root/<path>` holds each file read, and
// `<dir>/manifest.tsv` holds lines `kind<TAB>source<TAB>status<TAB>value`
// (tests/fixtures/inspect/capture.py). A manifest row decides its path's
// answer for every operation: `refused(EACCES)` refuses, `absent` is
// ENOENT, a `dir` row read lists its space-separated value, a `call` row
// answers a call of that name or resolves a path of that name. A path with
// no row is answered from `root/`. A fixture captures one target, so a path
// call ignores its argument.
class FixtureSource final : public FactSource {
public:
    // Returns null and sets *error when the manifest cannot be read.
    static std::unique_ptr<FixtureSource> Open(const std::string& dir, std::string* error);

    // An empty fixture rooted at `root`; Open fills its rows.
    explicit FixtureSource(std::string root) : root_(std::move(root)) {}

    SourceRead ReadFile(const std::string& path) override;
    SourceListing ListDir(const std::string& path) override;
    SourceRead Resolve(const std::string& path) override;
    SourceRead Call(std::string_view name, const std::string& arg) override;

private:
    struct Row {
        std::string kind;
        int err = 0;
        std::string value;
    };
    const Row* Find(const std::string& source) const;

    std::string root_;
    std::map<std::string, Row, std::less<>> rows_;
};

}  // namespace kds::platform::inspect
