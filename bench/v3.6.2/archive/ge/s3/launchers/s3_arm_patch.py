#!/usr/bin/env python3
"""GE-S3's arm: patch src/wal/file_log_device.cpp (read first, then written)."""
import sys
p = sys.argv[1]
s = open(p).read()

def sub(old, new):
    global s
    assert s.count(old) == 1, (s.count(old), old[:60])
    s = s.replace(old, new)

sub('#include <algorithm>\n', '#include <algorithm>\n#include <atomic>\n')
sub('#include <cstdint>\n', '#include <cstdint>\n#include <cstdlib>\n')
sub('''    return FileDescriptor(raw_fd);
}

}  // namespace
''', '''    return FileDescriptor(raw_fd);
}

// ---------------------------------------------------------------------------
// GE-S3's MEASUREMENT ARM. No form of G and never merged (GE-R5;
// instructions/v3.2.0/workorder-ge-commit-wait-two-syncs.md section 5a).
// With KDS_GE_BODY_POOL=<n> in the environment the first writable open
// reserves, zeroes and fsyncs <n> segment bodies - by the same `Reserve` and
// `Prewrite` a body is built with - under names `Open` never adopts, and
// `BuildBody` takes one by a rename in place of building it: no body is
// written inside a cell's window. Not crash-safe (the rename is durable only
// with a later directory sync) and nothing it wrote is mounted again. Every
// body is noted in the file KDS_GE_BODY_LOG names, "<unix ns> pool|built
// <temporary name>"; a "built" line is a body built as the base builds it.
struct GePool {
    std::string dir;
    int size = 0;
    std::atomic<int> next{0};
};

GePool& ge_pool() {
    static GePool pool;
    return pool;
}

std::string GePoolPath(const std::string& dir, int i) {
    return dir + "/ge-pool-" + std::to_string(i) + ".body";
}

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

Status GeBuildPool(const std::string& dir, std::uint64_t segment_size) {
    GePool& pool = ge_pool();
    const char* n = std::getenv("KDS_GE_BODY_POOL");
    if (n == nullptr || pool.size != 0) return Status::OK();
    const int want = std::atoi(n);
    GeNote("pool-begin", std::to_string(want));
    for (int i = 0; i < want; ++i) {
        const std::string path = GePoolPath(dir, i);
        ::unlink(path.c_str());
        auto fd = OpenSegmentFile(path, /*create_exclusive=*/true);
        if (!fd.ok()) return fd.status();
        if (Status s = Reserve(fd.value().get(), segment_size, path); !s.ok()) return s;
        if (Status s = Prewrite(fd.value().get(), segment_size); !s.ok()) return s;
    }
    pool.dir = dir;
    pool.size = want;
    GeNote("pool-ready", std::to_string(want));
    return Status::OK();
}

}  // namespace
''')
sub('''    device->read_only_ = read_only;
''', '''    device->read_only_ = read_only;
    // GE-S3's arm: the pool, before anything of the log is written.
    if (!read_only) {
        if (Status s = GeBuildPool(dir, segment_size); !s.ok()) return s;
    }
''')
sub('''        return ErrnoStatus("FileLogDevice: remove leftover " + temp, errno);
    }
''', '''        return ErrnoStatus("FileLogDevice: remove leftover " + temp, errno);
    }
    // GE-S3's arm: a pooled body, taken by a rename; the base's build once
    // the pool is empty, noted so a cell that built one is known.
    if (GePool& pool = ge_pool(); pool.size != 0 && pool.dir == dir_) {
        if (const int k = pool.next.fetch_add(1); k < pool.size) {
            const std::string from = GePoolPath(dir_, k);
            if (::rename(from.c_str(), temp.c_str()) != 0) {
                return ErrnoStatus("FileLogDevice: take pooled body " + from, errno);
            }
            GeNote("pool", temp);
            return OpenSegmentFile(temp, /*create_exclusive=*/false);
        }
    }
    GeNote("built", temp);
''')
open(p, 'w').write(s)
