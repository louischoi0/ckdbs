#!/usr/bin/env python3
"""GE-S3's arm, second form: the pool is a directory of bodies made once, outside any cell, and a
body is taken by a hard link - the arm writes nothing before a cell and nothing for a body.
Patches src/wal/file_log_device.cpp as the arm's first commit left it (read first, then written)."""
import re, sys
p = sys.argv[1]
s = open(p).read()

a = s.index("// ---------------------------------------------------------------------------\n// GE-S3's MEASUREMENT ARM.")
b = s.index("}  // namespace\n", a)
s = s[:a] + '''// ---------------------------------------------------------------------------
// GE-S3's MEASUREMENT ARM, second form. No form of G and never merged (GE-R5;
// instructions/v3.2.0/workorder-ge-commit-wait-two-syncs.md section 5a).
// KDS_GE_BODY_POOL_DIR names a directory, on the log's filesystem, of files
// `ge-pool-<k>.body`, each a segment's size and written through (made once,
// outside any cell). `BuildBody` takes the next one by a hard link in place
// of building a body: the arm writes nothing for a body, in a cell's window
// or before it. **A pooled body is not zeroed** - after its first use it
// holds an earlier cell's log bytes - so the arm is good for a cell that
// never mounts what it wrote, and for nothing else. Not crash-safe. Every
// body is noted in the file KDS_GE_BODY_LOG names, "<unix ns> pool|built
// <temporary name>"; a "built" line is a body built as the base builds it
// (no pool named, or the pool used up).
std::atomic<int> ge_pool_next{0};

void GeNote(const char* what, const std::string& name) {
    const char* log = std::getenv("KDS_GE_BODY_LOG");
    if (log == nullptr) return;
    if (std::FILE* f = std::fopen(log, "a"); f != nullptr) {
        const auto ns = std::chrono::duration_cast<std::chrono::nanoseconds>(
                            std::chrono::system_clock::now().time_since_epoch())
                            .count();
        std::fprintf(f, "%lld %s %s\\n", static_cast<long long>(ns), what, name.c_str());
        std::fclose(f);
    }
}

''' + s[b:]

old = '''    // GE-S3's arm: the pool, before anything of the log is written.
    if (!read_only) {
        if (Status s = GeBuildPool(dir, segment_size); !s.ok()) return s;
    }
'''
assert s.count(old) == 1
s = s.replace(old, "")

a = s.index("    // GE-S3's arm: a pooled body, taken by a rename;")
b = s.index('    GeNote("built", temp);\n', a)
s = s[:a] + '''    // GE-S3's arm: a pooled body, taken by a hard link; the base's build
    // where no pool is named or it is used up, noted so that cell is known.
    if (const char* pool = std::getenv("KDS_GE_BODY_POOL_DIR"); pool != nullptr) {
        const std::string from =
            std::string(pool) + "/ge-pool-" + std::to_string(ge_pool_next.fetch_add(1)) + ".body";
        if (::link(from.c_str(), temp.c_str()) == 0) {
            GeNote("pool", temp);
            return OpenSegmentFile(temp, /*create_exclusive=*/false);
        }
        if (errno != ENOENT) return ErrnoStatus("FileLogDevice: take pooled body " + from, errno);
    }
''' + s[b:]
open(p, "w").write(s)
