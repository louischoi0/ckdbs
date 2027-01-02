// BR-S4..S7 - the WAL archive, the fenced base copy, the restore's layout and
// point-in-time recovery (`instructions/v3.0.0/workorder-br-backup-restore.md`,
// `br-s0-census.md`). Real files throughout: an archive, a backup and a
// restore are facts about directories.

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdlib>
#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <memory>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#include <fcntl.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#include <gtest/gtest.h>

#include "kds/base/current_core.hpp"
#include "kds/parser/parser.hpp"
#include "kds/server/backup_chain.hpp"
#include "kds/server/backup_manifest.hpp"
#include "kds/server/expeditor.hpp"
#include "kds/server/restore.hpp"
#include "kds/server/wal_archive.hpp"
#include "kds/storage/file_page_device.hpp"
#include "kds/wal/file_log_device.hpp"
#include "kds/wal/log_scanner.hpp"
#include "kds/wal/payload.hpp"
#include "kds/wal/record.hpp"
#include "view_text.hpp"

namespace kds::server {
namespace {

namespace fs = std::filesystem;

bool StartsWith(const std::string& s, const std::string& prefix) {
    return s.rfind(prefix, 0) == 0;
}

struct TempDir {
    fs::path path;
    TempDir() {
        static int counter = 0;
        path = fs::temp_directory_path() /
               ("kds_bra_" + std::to_string(::getpid()) + "_" + std::to_string(counter++));
        fs::create_directories(path);
    }
    ~TempDir() {
        std::error_code ec;
        fs::remove_all(path, ec);
    }
    TempDir(const TempDir&) = delete;
    TempDir& operator=(const TempDir&) = delete;
};

StatusOr<std::unique_ptr<Expeditor>> Mount(const fs::path& dir, const fs::path& archive = {},
                                           std::uint32_t cores = 1) {
    Expeditor::Config config;
    config.buffer_pool_frames = 4096;
    config.data_file = (dir / "kds.db").string();
    config.wal_dir = (dir / "wal").string();
    config.log_file = {};
    config.cores = cores;
    config.debug_text_port = 0;
    config.checkpoint_interval_ns = 0;
    config.archive.archive_dir = archive.string();
    return Expeditor::Open(config, /*now_unix_seconds=*/1000);
}

std::string Reply(Expeditor& db, const std::string& sql) {
    return db.dispatcher().Dispatch(sql).response;
}

void Ok(Expeditor& db, const std::string& sql) {
    const std::string reply = Reply(db, sql);
    ASSERT_FALSE(StartsWith(reply, "ERR")) << sql << " -> " << reply;
}

std::vector<std::uint64_t> Ids(Expeditor& db, const std::string& sql) {
    std::vector<std::uint64_t> out;
    const std::string reply = Reply(db, sql);
    EXPECT_FALSE(StartsWith(reply, "ERR")) << sql << " -> " << reply;
    std::size_t at = reply.find("\\n");
    while (at != std::string::npos) {
        const std::size_t next = reply.find("\\n", at + 2);
        out.push_back(std::stoull(reply.substr(
            at + 2, next == std::string::npos ? std::string::npos : next - at - 2)));
        at = next;
    }
    return out;
}

std::vector<std::uint64_t> Range(std::uint64_t first, std::uint64_t last) {
    std::vector<std::uint64_t> out;
    for (std::uint64_t id = first; id <= last; ++id) out.push_back(id);
    return out;
}

void Insert(Expeditor& db, const std::string& table, std::uint64_t first, std::uint64_t last) {
    for (std::uint64_t id = first; id <= last; ++id) {
        Ok(db, "INSERT INTO " + table + " VALUES (" + std::to_string(id) + ", " +
                   std::to_string(id) + ")");
    }
}

void CleanCheckpoint(Expeditor& db) {
    ASSERT_TRUE(db.store().Sync().ok());
    ASSERT_TRUE(db.Checkpoint().ok());
}

std::string Field(const std::string& reply, const std::string& key) {
    const std::string tag = " " + key + "=";
    std::size_t at = reply.find(tag);
    if (at == std::string::npos) return {};
    at += tag.size();
    return reply.substr(at, reply.find(' ', at) - at);
}

std::uint64_t U64(const std::string& reply, const std::string& key) {
    return std::strtoull(Field(reply, key).c_str(), nullptr, 10);
}

// Polls `done` for up to 30 s.
template <typename F>
bool WaitFor(F done) {
    for (int i = 0; i < 3000; ++i) {
        if (done()) return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    return done();
}

// ---- The fence (BR-R5 replaced) ----------------------------------------------

// Three writers rewrite one page with a uniform byte each, as fast as they
// can, while a reader reads it through the armed fence: every read is one
// writer's whole page, never two halves. The cell the fence is for.
TEST(PageWriteFenceTest, AFencedReadNeverSeesATornPage) {
    TempDir dir;
    auto device = storage::FilePageDevice::Open((dir.path / "kds.db").string());
    ASSERT_TRUE(device.ok()) << device.status().message();
    ASSERT_TRUE(device.value()->EnsureCapacity(8).ok());
    storage::FilePageDevice& d = *device.value();
    std::atomic<bool> stop{false};
    std::vector<std::thread> writers;
    for (int w = 0; w < 3; ++w) {
        writers.emplace_back([&, w] {
            std::array<std::byte, kPageSize> page{};
            page.fill(std::byte{static_cast<unsigned char>(0x11 * (w + 1))});
            while (!stop.load(std::memory_order_relaxed)) {
                ASSERT_TRUE(d.WritePage(3, page).ok());
            }
        });
    }
    d.write_fence().Arm();
    int torn = 0;
    std::array<std::byte, kPageSize> read{};
    for (int i = 0; i < 20000; ++i) {
        ASSERT_TRUE(d.ReadPageRunFenced(3, 1, read).ok());
        for (const std::byte b : read) {
            if (b != read[0]) {
                ++torn;
                break;
            }
        }
    }
    d.write_fence().Disarm();
    stop.store(true);
    for (std::thread& t : writers) t.join();
    EXPECT_EQ(torn, 0);
}

// ---- The archive (BR-S4) ----------------------------------------------------

// A fake log: `count` segment files of `size` bytes, each filled with its
// own number, as `FileLogDevice` names them.
void FakeSegments(const fs::path& wal, std::uint64_t count, std::uint64_t size) {
    fs::create_directories(wal);
    for (std::uint64_t s = 0; s < count; ++s) {
        std::ofstream f(wal / SegmentFileName(s), std::ios::binary);
        const std::string body(size, static_cast<char>('a' + s));
        f.write(body.data(), static_cast<std::streamsize>(body.size()));
    }
}

// Every sealed segment - every one below the durable LSN's - lands under its
// lineage, in order, and the floor follows; the segment holding the durable
// point waits. A restart re-finds what it archived and skips it; a different
// body under one name stops the archive, counted and named, never written
// over.
TEST(WalArchiverTest, ArchivesEverySealedSegmentUnderItsLineageAndNeverOverwrites) {
    TempDir dir;
    const fs::path wal = dir.path / "wal", archive = dir.path / "archive";
    fs::create_directories(archive);
    constexpr std::uint64_t kSize = 4096;
    FakeSegments(wal, 3, kSize);
    std::atomic<wal::Lsn> durable{2 * kSize + 100};  // segment 2 holds it
    const auto wiring = [&](std::uint64_t first) {
        return WalArchiver::Wiring{{archive.string(), {}}, wal.string(), 0xabcULL, kSize, first,
                                   [&] { return durable.load(); }, {}, nullptr};
    };
    {
        WalArchiver archiver(wiring(0));
        EXPECT_EQ(archiver.floor(), 0u);
        archiver.Start();
        ASSERT_TRUE(WaitFor([&] { return archiver.next_segment() == 2; }));
        EXPECT_EQ(archiver.floor(), 2 * kSize);
        EXPECT_TRUE(fs::exists(archive / ArchiveName(0xabc, 0)));
        EXPECT_TRUE(fs::exists(archive / ArchiveName(0xabc, 1)));
        EXPECT_FALSE(fs::exists(archive / ArchiveName(0xabc, 2)));
        EXPECT_EQ(ArchiveName(0xabc, 1), "kds-0000000000000abc-1.log");
    }
    {
        // A restart from segment 0 again: the same bodies are skipped.
        WalArchiver archiver(wiring(0));
        archiver.Start();
        ASSERT_TRUE(WaitFor([&] { return archiver.next_segment() == 2; }));
        std::ostringstream meta;
        archiver.AppendMeta(meta);
        EXPECT_NE(meta.str().find("wal_archive_failures=0"), std::string::npos) << meta.str();
    }
    {
        // Segment 1's archived body differs from the log's: refused, kept.
        std::ofstream(archive / ArchiveName(0xabc, 1), std::ios::binary | std::ios::trunc)
            << "not this segment";
        WalArchiver archiver(wiring(0));
        archiver.Start();
        ASSERT_TRUE(WaitFor([&] {
            std::ostringstream meta;
            archiver.AppendMeta(meta);
            return meta.str().find("wal_archive_failures=0") == std::string::npos;
        }));
        EXPECT_EQ(archiver.next_segment(), 1u);
        EXPECT_NE(archiver.last_error().find("different body"), std::string::npos)
            << archiver.last_error();
        std::ifstream kept(archive / ArchiveName(0xabc, 1));
        std::string body((std::istreambuf_iterator<char>(kept)), std::istreambuf_iterator<char>());
        EXPECT_EQ(body, "not this segment");
    }
}

TEST(WalArchiverTest, AnArchiveCommandIsHandedThePathAndTheName) {
    TempDir dir;
    const fs::path wal = dir.path / "wal", out = dir.path / "out";
    fs::create_directories(out);
    constexpr std::uint64_t kSize = 4096;
    FakeSegments(wal, 2, kSize);
    WalArchiver archiver(WalArchiver::Wiring{{{}, "cp %p " + out.string() + "/%f"},
                                             wal.string(), 7, kSize, 0,
                                             [] { return wal::Lsn{kSize + 1}; }, {}, nullptr});
    archiver.Start();
    ASSERT_TRUE(WaitFor([&] { return archiver.next_segment() == 1; }));
    EXPECT_TRUE(fs::exists(out / ArchiveName(7, 0)));

    WalArchiver failing(WalArchiver::Wiring{{{}, "false"}, wal.string(), 7, kSize, 0,
                                            [] { return wal::Lsn{kSize + 1}; }, {}, nullptr});
    failing.Start();
    ASSERT_TRUE(WaitFor([&] { return !failing.last_error().empty(); }));
    EXPECT_EQ(failing.next_segment(), 0u);
    EXPECT_EQ(failing.floor(), 0u);
}

// ED-S4 (ED-Q4 (b), manual section 4a): compression is a pipe through the
// operator's own tool in `archive_command`; what it wrote decompresses to
// the segment's bytes. The server holds no codec and no key.
TEST(WalArchiverTest, AnArchiveCommandMayPipeASegmentThroughTheOperatorsCompressor) {
    if (std::system("command -v gzip >/dev/null 2>&1") != 0) GTEST_SKIP() << "no gzip";
    TempDir dir;
    const fs::path wal = dir.path / "wal", out = dir.path / "out";
    fs::create_directories(out);
    constexpr std::uint64_t kSize = 4096;
    FakeSegments(wal, 2, kSize);
    WalArchiver archiver(WalArchiver::Wiring{{{}, "gzip -c %p > " + out.string() + "/%f.gz"},
                                             wal.string(), 7, kSize, 0,
                                             [] { return wal::Lsn{kSize + 1}; }, {}, nullptr});
    archiver.Start();
    ASSERT_TRUE(WaitFor([&] { return archiver.next_segment() == 1; }));
    const fs::path packed = out / (ArchiveName(7, 0) + ".gz");
    ASSERT_TRUE(fs::exists(packed));
    const fs::path unpacked = dir.path / ArchiveName(7, 0);
    ASSERT_EQ(std::system(("gzip -dc " + packed.string() + " > " + unpacked.string()).c_str()), 0);
    std::ifstream a(wal / SegmentFileName(0), std::ios::binary), b(unpacked, std::ios::binary);
    const std::string original((std::istreambuf_iterator<char>(a)), {}),
        restored((std::istreambuf_iterator<char>(b)), {});
    EXPECT_EQ(original, restored);
}

// The audit's G42. With SIGCHLD ignored the kernel reaps the command itself
// and `waitpid` answers `ECHILD`; the status word was still the 0 it was
// initialised to, which read as a clean exit, so a command that failed -
// or whose outcome nobody learned - counted its segment as archived and
// released it to the recycler. An ignored SIGCHLD is inherited across
// `execve`, so a launcher decides it, not the server.
TEST(WalArchiverTest, ACommandWhoseExitCannotBeReadIsNotCountedAsArchived) {
    struct RestoreSigchld {
        ~RestoreSigchld() { ::signal(SIGCHLD, SIG_DFL); }
    } restore;
    TempDir dir;
    const fs::path wal = dir.path / "wal", out = dir.path / "out";
    fs::create_directories(out);
    constexpr std::uint64_t kSize = 4096;
    FakeSegments(wal, 2, kSize);
    const auto wiring = [&](std::string command) {
        return WalArchiver::Wiring{{{}, std::move(command)}, wal.string(), 7, kSize, 0,
                                   [kSize] { return wal::Lsn{kSize + 1}; }, {}, nullptr};
    };

    // Inherited: ignored before the archiver starts. `Start` puts the
    // default back, so the command's exit is read and the archive works.
    ::signal(SIGCHLD, SIG_IGN);
    {
        WalArchiver archiver(wiring("cp %p " + out.string() + "/%f"));
        archiver.Start();
        ASSERT_TRUE(WaitFor([&] { return archiver.next_segment() == 1; }))
            << archiver.last_error();
        EXPECT_TRUE(fs::exists(out / ArchiveName(7, 0)));
    }

    // Ignored while a command runs, which `Start` cannot rule out: the
    // command fails, its exit is unreadable, and the segment stays owed.
    // The command waits for a file made after the disposition is set, so
    // the order is the cell's and not the scheduler's.
    {
        const fs::path go = dir.path / "go";
        WalArchiver archiver(
            wiring("while [ ! -e " + go.string() + " ]; do sleep 0.01; done; false"));
        archiver.Start();
        ::signal(SIGCHLD, SIG_IGN);
        std::ofstream(go) << "go";
        ASSERT_TRUE(WaitFor([&] { return !archiver.last_error().empty(); }));
        EXPECT_NE(archiver.last_error().find("could not be read"), std::string::npos)
            << archiver.last_error();
        EXPECT_EQ(archiver.next_segment(), 0u);
        EXPECT_EQ(archiver.floor(), 0u);
    }
}

// A process that has ended: gone, or a zombie nobody has reaped yet - a
// command's orphaned child is reparented, and in a container whose pid 1
// reaps nothing it stays a zombie for good.
bool Ended(pid_t pid) {
    if (::kill(pid, 0) != 0) return true;
    std::ifstream stat("/proc/" + std::to_string(pid) + "/stat");
    std::string line;
    std::getline(stat, line);
    const std::size_t paren = line.rfind(')');  // the state follows the name
    return paren != std::string::npos && paren + 2 < line.size() && line[paren + 2] == 'Z';
}

// The pid a command wrote to `path`, once the whole line is there.
pid_t PidIn(const fs::path& path) {
    pid_t pid = 0;
    WaitFor([&] {
        std::ifstream in(path);
        std::string line;
        if (!std::getline(in, line) || in.eof()) return false;  // no newline yet
        pid = static_cast<pid_t>(std::stol(line));
        return pid > 0;
    });
    return pid;
}

// DS-S2. A command still running at `archive_command_timeout_s` is ended
// with everything it started, the attempt is a failure that names the bound,
// the segment stays owed - and the next attempt, which the cell lets
// succeed, archives it. Before the key a command that never exited held the
// archive, and with it the log's recycling, until a restart.
TEST(WalArchiverTest, ACommandPastItsBoundIsEndedWithItsChildrenAndTheSegmentStaysOwed) {
    TempDir dir;
    const fs::path wal = dir.path / "wal", out = dir.path / "out";
    const fs::path go = dir.path / "go", child = dir.path / "child";
    fs::create_directories(out);
    constexpr std::uint64_t kSize = 4096;
    FakeSegments(wal, 2, kSize);
    // Hangs in a child of the shell until `go` exists: ending the shell
    // alone would leave the `sleep` running.
    const std::string command = "if [ -e " + go.string() + " ]; then cp %p " + out.string() +
                                "/%f; else sleep 600 & echo $! > " + child.string() +
                                "; wait; fi";
    WalArchiver archiver(WalArchiver::Wiring{{{}, command, 1}, wal.string(), 7, kSize, 0,
                                             [] { return wal::Lsn{kSize + 1}; }, {}, nullptr});
    archiver.Start();
    ASSERT_TRUE(WaitFor([&] { return !archiver.last_error().empty(); }));
    EXPECT_NE(archiver.last_error().find("archive_command_timeout_s = 1"), std::string::npos)
        << archiver.last_error();
    EXPECT_EQ(archiver.next_segment(), 0u);
    EXPECT_EQ(archiver.floor(), 0u);
    EXPECT_FALSE(fs::exists(out / ArchiveName(7, 0)));

    const pid_t sleeper = PidIn(child);
    ASSERT_GT(sleeper, 0);
    EXPECT_TRUE(WaitFor([&] { return Ended(sleeper); }))
        << "the command's child outlived the bound";

    std::ofstream(go) << "go";
    archiver.Kick();
    ASSERT_TRUE(WaitFor([&] { return archiver.next_segment() == 1; })) << archiver.last_error();
    EXPECT_TRUE(fs::exists(out / ArchiveName(7, 0)));
    EXPECT_TRUE(archiver.last_error().empty()) << archiver.last_error();
}

// AUDIT_001 08-7: with no bound, the exit 0 of a command the stop signalled
// counted the segment as archived.
TEST(WalArchiverTest, AnUnboundedCommandEndedByAStopArchivedNothing) {
    TempDir dir;
    const fs::path wal = dir.path / "wal", up = dir.path / "up";
    constexpr std::uint64_t kSize = 4096;
    FakeSegments(wal, 2, kSize);
    const std::string command = "trap 'exit 0' TERM; echo $$ > " + up.string() +
                                "; while :; do sleep 0.05; done";
    WalArchiver archiver(WalArchiver::Wiring{{{}, command}, wal.string(), 7, kSize, 0,
                                             [] { return wal::Lsn{kSize + 1}; }, {}, nullptr});
    archiver.Start();
    ASSERT_GT(PidIn(up), 0);
    archiver.Stop();
    EXPECT_EQ(archiver.next_segment(), 0u);
    EXPECT_NE(archiver.last_error().find("ended by the archiver's stop"), std::string::npos)
        << archiver.last_error();
}

// AUDIT_001 08-6: the reserve was looked at once an attempt, so the log could
// fill the filesystem inside a backoff. Here the pool's bodies are the whole
// reserve, and they go while the archiver waits.
TEST(WalArchiverTest, TheReserveIsLookedAtInsideABackoff) {
    TempDir dir;
    constexpr std::uint64_t kSize = std::uint64_t{1} << 58;  // past any filesystem's free space
    std::atomic<std::uint64_t> pooled{8};
    WalArchiver archiver(WalArchiver::Wiring{{{}, "false"}, dir.path.string(), 7, kSize, 0,
                                             [] { return wal::Lsn{kSize + 1}; }, {}, nullptr});
    archiver.CountPooledBodies([&] { return pooled.load(); });
    archiver.Start();
    const auto failures = [&] {
        std::ostringstream os;
        archiver.AppendMeta(os);
        const std::string text = os.str(), key = "wal_archive_failures=";
        return std::stoull(text.substr(text.find(key) + key.size()));
    };
    // The third failure starts a 4 s wait.
    ASSERT_TRUE(WaitFor([&] { return failures() == 3; }));
    EXPECT_FALSE(archiver.blocking());
    pooled.store(0);
    const auto from = std::chrono::steady_clock::now();
    EXPECT_TRUE(WaitFor([&] { return archiver.blocking(); }));
    EXPECT_LT(std::chrono::steady_clock::now() - from, std::chrono::milliseconds(2500));
}

// DS-Q5: a command that ignores `SIGTERM` is killed `kCommandKillGrace`
// later, so the bound holds for a command that will not take the hint.
TEST(WalArchiverTest, ACommandThatIgnoresTheTermSignalIsKilledAfterTheGrace) {
    TempDir dir;
    const fs::path wal = dir.path / "wal";
    constexpr std::uint64_t kSize = 4096;
    FakeSegments(wal, 2, kSize);
    WalArchiver archiver(
        WalArchiver::Wiring{{{}, "trap '' TERM; sleep 600", 1}, wal.string(), 7, kSize, 0,
                            [] { return wal::Lsn{kSize + 1}; }, {}, nullptr});
    const auto started = std::chrono::steady_clock::now();
    archiver.Start();
    ASSERT_TRUE(WaitFor([&] { return !archiver.last_error().empty(); }));
    const auto took = std::chrono::steady_clock::now() - started;
    EXPECT_NE(archiver.last_error().find("archive_command_timeout_s = 1"), std::string::npos)
        << archiver.last_error();
    EXPECT_GE(took, std::chrono::seconds(1) + WalArchiver::kCommandKillGrace);
    EXPECT_EQ(archiver.next_segment(), 0u);
}

// A bound is no failure for a command inside it: the bounded path archives
// as the unbounded one does.
TEST(WalArchiverTest, ACommandInsideItsBoundIsArchived) {
    TempDir dir;
    const fs::path wal = dir.path / "wal", out = dir.path / "out";
    fs::create_directories(out);
    constexpr std::uint64_t kSize = 4096;
    FakeSegments(wal, 3, kSize);
    WalArchiver archiver(
        WalArchiver::Wiring{{{}, "sleep 0.1; cp %p " + out.string() + "/%f", 30}, wal.string(), 7,
                            kSize, 0, [] { return wal::Lsn{2 * kSize + 1}; }, {}, nullptr});
    archiver.Start();
    ASSERT_TRUE(WaitFor([&] { return archiver.next_segment() == 2; })) << archiver.last_error();
    EXPECT_TRUE(fs::exists(out / ArchiveName(7, 0)));
    EXPECT_TRUE(fs::exists(out / ArchiveName(7, 1)));
    EXPECT_TRUE(archiver.last_error().empty()) << archiver.last_error();
}

// A stop does not wait a bounded command out: its group is signalled, as an
// unbounded command's shell is.
TEST(WalArchiverTest, AStopEndsABoundedCommandWithoutWaitingForTheBound) {
    TempDir dir;
    const fs::path wal = dir.path / "wal", child = dir.path / "child";
    constexpr std::uint64_t kSize = 4096;
    FakeSegments(wal, 2, kSize);
    WalArchiver archiver(WalArchiver::Wiring{
        {{}, "sleep 600 & echo $! > " + child.string() + "; wait", 300}, wal.string(), 7, kSize, 0,
        [] { return wal::Lsn{kSize + 1}; }, {}, nullptr});
    archiver.Start();
    const pid_t sleeper = PidIn(child);
    ASSERT_GT(sleeper, 0);
    const auto started = std::chrono::steady_clock::now();
    archiver.Stop();
    EXPECT_LT(std::chrono::steady_clock::now() - started, std::chrono::seconds(10));
    EXPECT_TRUE(WaitFor([&] { return Ended(sleeper); }));
}

// A stop gives a bounded command the grace and no more: one that ignores
// `SIGTERM` is killed, where waiting out its bound would hold a shutdown
// for five minutes here.
TEST(WalArchiverTest, AStopKillsABoundedCommandThatIgnoresTheTermSignal) {
    TempDir dir;
    const fs::path wal = dir.path / "wal", ready = dir.path / "ready";
    constexpr std::uint64_t kSize = 4096;
    FakeSegments(wal, 2, kSize);
    WalArchiver archiver(WalArchiver::Wiring{
        {{}, "trap '' TERM; echo up > " + ready.string() + "; sleep 600", 300}, wal.string(), 7,
        kSize, 0, [] { return wal::Lsn{kSize + 1}; }, {}, nullptr});
    archiver.Start();
    ASSERT_TRUE(WaitFor([&] { return fs::exists(ready) && fs::file_size(ready) > 0; }));
    const auto started = std::chrono::steady_clock::now();
    archiver.Stop();
    const auto took = std::chrono::steady_clock::now() - started;
    EXPECT_GE(took, WalArchiver::kCommandKillGrace);
    EXPECT_LT(took, std::chrono::seconds(60));
    EXPECT_EQ(archiver.next_segment(), 0u);
}

// A signalled command archived nothing, whatever it exits with: a handler
// that cleans up and exits 0 has not made the segment durable.
TEST(WalArchiverTest, AnExitZeroFromACommandEndedAtItsBoundIsNotAnArchive) {
    TempDir dir;
    const fs::path wal = dir.path / "wal";
    constexpr std::uint64_t kSize = 4096;
    FakeSegments(wal, 2, kSize);
    WalArchiver archiver(WalArchiver::Wiring{
        {{}, "trap 'exit 0' TERM; sleep 600 & wait", 1}, wal.string(), 7, kSize, 0,
        [] { return wal::Lsn{kSize + 1}; }, {}, nullptr});
    archiver.Start();
    ASSERT_TRUE(WaitFor([&] { return !archiver.last_error().empty(); }));
    EXPECT_NE(archiver.last_error().find("archive_command_timeout_s = 1"), std::string::npos)
        << archiver.last_error();
    EXPECT_EQ(archiver.next_segment(), 0u);
    EXPECT_EQ(archiver.floor(), 0u);
}

// `0`, the default, is no bound: a command slower than any bound a cell
// here sets is waited for and archived.
TEST(WalArchiverTest, WithNoBoundASlowCommandIsWaitedFor) {
    TempDir dir;
    const fs::path wal = dir.path / "wal", out = dir.path / "out";
    fs::create_directories(out);
    constexpr std::uint64_t kSize = 4096;
    FakeSegments(wal, 2, kSize);
    WalArchiver archiver(
        WalArchiver::Wiring{{{}, "sleep 2; cp %p " + out.string() + "/%f", 0}, wal.string(), 7,
                            kSize, 0, [] { return wal::Lsn{kSize + 1}; }, {}, nullptr});
    archiver.Start();
    ASSERT_TRUE(WaitFor([&] { return archiver.next_segment() == 1; })) << archiver.last_error();
    EXPECT_TRUE(fs::exists(out / ArchiveName(7, 0)));
    EXPECT_TRUE(archiver.last_error().empty()) << archiver.last_error();
}

// BR-Q2 (a), fail-closed: an archive that keeps failing with less than
// `kReserveSegments` segments free on the WAL filesystem blocks, and every
// statement that writes the log is refused by name - through the dispatcher
// and through the insert path the KWP load stream takes - while reads go on.
// A segment size no filesystem has four of stands in for a full disk.
TEST(WalArchiverTest, AFailingArchiveNearAFullDiskRefusesWritesByName) {
    TempDir dir, live;
    const fs::path wal = dir.path / "wal";
    constexpr std::uint64_t kHuge = std::uint64_t{1} << 50;  // 1 PiB a segment
    FakeSegments(wal, 1, 4096);
    WalArchiver archiver(WalArchiver::Wiring{{{}, "false"}, wal.string(), 7, kHuge, 0,
                                             [] { return wal::Lsn{2 * kHuge}; }, {}, nullptr});
    archiver.Start();
    ASSERT_TRUE(WaitFor([&] { return archiver.blocking(); }));
    std::ostringstream meta;
    archiver.AppendMeta(meta);
    EXPECT_NE(meta.str().find("wal_archive_blocking=1"), std::string::npos) << meta.str();

    auto opened = Mount(live.path);
    ASSERT_TRUE(opened.ok()) << opened.status().message();
    Expeditor& db = *opened.value();
    CurrentCoreGuard as(0);
    Ok(db, "CREATE TABLE t (id int64, v int64)");
    Ok(db, "INSERT INTO t VALUES (1, 1)");
    // An admin whose explicit transaction failed, for the gate order below:
    // failed before the archive blocks, so the failure is the named key's.
    Session failed;
    ASSERT_FALSE(StartsWith(db.dispatcher().Dispatch("BEGIN", &failed).response, "ERR"));
    ASSERT_TRUE(StartsWith(db.dispatcher().Dispatch("INSERT INTO t VALUES (1, 9)", &failed).response,
                           "ERR"));
    ASSERT_TRUE(failed.failed()) << "the premise moved: the refusal did not fail it";
    db.dispatcher().set_archiver(&archiver);
    // `WAYSTONE` among them (CF-S1b): an opt-in writes a `sys.patterns` row.
    for (const char* write : {"INSERT INTO t VALUES (2, 2)", "UPDATE t SET v = 3 WHERE id = 1",
                              "DELETE FROM t WHERE id = 1", "CREATE TABLE u (id int64)",
                              "WAYSTONE ON SELECT * FROM t WHERE id = 1", "WAYSTONE OFF 1",
                              "DROP TABLE t"}) {
        const std::string reply = Reply(db, write);
        EXPECT_TRUE(StartsWith(reply, "ERR")) << write << " -> " << reply;
        EXPECT_NE(reply.find("WAL archive is failing"), std::string::npos) << reply;
        EXPECT_NE(reply.find("(byte 0)"), std::string::npos) << reply;
    }
    // **The gate order for `WAYSTONE`** (CF-S1b, §8.5: role, archive,
    // failed-txn, handler): a session below admin is told its role, not the
    // archive's state; an admin in a failed transaction is told the
    // archive's state, not the transaction's.
    {
        Session writer;
        writer.set_role(Role::kReadWrite);
        const std::string reply =
            db.dispatcher().Dispatch("WAYSTONE ON SELECT * FROM t WHERE id = 1", &writer).response;
        EXPECT_TRUE(StartsWith(reply, "ERR permission:")) << reply;
        EXPECT_EQ(reply.find("WAL archive is failing"), std::string::npos) << reply;
    }
    for (const char* line : {"WAYSTONE ON SELECT * FROM t WHERE id = 1", "WAYSTONE OFF 1"}) {
        const DispatchOutcome out = db.dispatcher().Dispatch(line, &failed);
        EXPECT_NE(out.response.find("WAL archive is failing"), std::string::npos)
            << line << " -> " << out.response;
        EXPECT_EQ(out.status.code(), StatusCode::kResourceExhausted) << out.response;
        EXPECT_NE(out.response.find("(byte 0)"), std::string::npos) << out.response;
    }
    // The KWP load stream's door, past the dispatcher's statement gate.
    auto parsed = parser::Parse("INSERT INTO t VALUES (3, 3)");
    ASSERT_TRUE(parsed.ok());
    Session session;
    const std::string loaded =
        db.dispatcher().ExecuteInsert(std::get<parser::InsertStmt>(parsed.value()), session).response;
    EXPECT_NE(loaded.find("WAL archive is failing"), std::string::npos) << loaded;
    EXPECT_EQ(Ids(db, "SELECT id FROM t"), Range(1, 1));
    db.dispatcher().set_archiver(nullptr);
    EXPECT_FALSE(StartsWith(db.dispatcher().Dispatch("ROLLBACK", &failed).response, "ERR"));
    Ok(db, "INSERT INTO t VALUES (2, 2)");
}

// Failing with room to spare is not blocking: the gate closes only near a
// full filesystem (four ordinary segments fit any real disk).
TEST(WalArchiverTest, AFailingArchiveWithRoomDoesNotBlock) {
    TempDir dir;
    const fs::path wal = dir.path / "wal";
    constexpr std::uint64_t kSize = 4096;
    FakeSegments(wal, 2, kSize);
    WalArchiver archiver(WalArchiver::Wiring{{{}, "false"}, wal.string(), 7, kSize, 0,
                                             [] { return wal::Lsn{kSize + 1}; }, {}, nullptr});
    archiver.Start();
    ASSERT_TRUE(WaitFor([&] { return !archiver.last_error().empty(); }));
    EXPECT_FALSE(archiver.blocking());
}

// ---- Path B, restore, PITR (BR-S5..S7) ---------------------------------------

// The records the log directory of volume `volume` holds from `from` on that
// `counts` admits. The identity is the caller's to name - the manifest's for
// a backup's log, the superblock's for a live one - since a scan refuses a
// segment of any other (wal.md §4.1).
template <typename Pred>
std::size_t RecordsInLog(std::uint64_t volume, const fs::path& wal_dir, wal::Lsn from,
                         Pred counts) {
    // Read-only: the PITR cell reads its source's live log.
    auto log = wal::FileLogDevice::OpenReadOnly(volume, wal_dir.string(), 0,
                                                wal::kDefaultSegmentSize,
                                                from / wal::kDefaultSegmentSize);
    EXPECT_TRUE(log.ok()) << log.status().message();
    if (!log.ok()) return 0;
    std::size_t n = 0;
    const auto scanned = wal::ScanLog(*log.value(), 0, from, [&](const wal::DecodedRecord& r) {
        n += counts(r.type()) ? 1 : 0;
        return Status::OK();
    });
    EXPECT_TRUE(scanned.ok()) << scanned.status().message();
    return n;
}

// The PACKED_BTREE_SPLITs (FY).
std::size_t PackedSplitsInLog(std::uint64_t volume, const fs::path& wal_dir, wal::Lsn from) {
    return RecordsInLog(volume, wal_dir, from, [](wal::RecordType t) {
        return t == wal::RecordType::kPackedBtreeSplit;
    });
}

// The packed row records and undo appends, kinds 38 to 41 (GA).
std::size_t PackedRowRecordsInLog(std::uint64_t volume, const fs::path& wal_dir,
                                  wal::Lsn from) {
    return RecordsInLog(volume, wal_dir, from, wal::IsPackedRowRecord);
}

struct BaseBackup {
    std::uint64_t id = 0;
    wal::Lsn start = 0;
    wal::Lsn stop = 0;
};

// START, COPY, wait for the copy, `between()`, STOP, wait for the finish.
template <typename F>
BaseBackup TakeBaseBackup(Expeditor& db, const fs::path& dir, F between) {
    BaseBackup b;
    const std::string started = Reply(db, "BACKUP START 'base'");
    EXPECT_TRUE(StartsWith(started, "OK ")) << started;
    b.id = U64(started, "backup_id");
    b.start = U64(started, "start_lsn");
    const std::string copying = Reply(db, "BACKUP COPY TO '" + dir.string() + "'");
    EXPECT_TRUE(StartsWith(copying, "OK ")) << copying;
    // Writes and writebacks while the copier reads: the fence's work.
    between();
    EXPECT_TRUE(WaitFor([&] { return Field(Reply(db, "BACKUP STATUS"), "copying") == "0"; }));
    const std::string stopped = Reply(db, "BACKUP STOP TO '" + dir.string() + "'");
    EXPECT_TRUE(StartsWith(stopped, "OK ")) << stopped;
    EXPECT_EQ(Field(stopped, "path"), "B");
    b.stop = U64(stopped, "stop_lsn");
    db.backup().WaitIdle();
    const std::string status = Reply(db, "BACKUP STATUS");
    EXPECT_NE(status.find("last_outcome=done"), std::string::npos) << status;
    // Any whitespace ends a word, as it does for the verb's routing.
    EXPECT_NE(Reply(db, "BACKUP\nSTATUS\r\n").find("last_outcome=done"), std::string::npos);
    return b;
}

// BR-S5's exit and BR-S6's: a base backup taken while rows land and pages
// are written back restores - laid out by `LayOutRestore`, recovered by the
// mount - to exactly the rows committed before its stop, verified by its
// manifest, under a fresh lineage.
TEST(BaseBackupTest, ABaseBackupTakenUnderWritesRestoresToItsStop) {
    TempDir live, backups, target;
    const fs::path dir = backups.path / "b";
    BaseBackup b;
    std::uint64_t source_lineage = 0;
    {
        auto opened = Mount(live.path);
        ASSERT_TRUE(opened.ok()) << opened.status().message();
        Expeditor& db = *opened.value();
        CurrentCoreGuard as(0);
        source_lineage = db.superblock().lineage_id();
        Ok(db, "CREATE TABLE t (id int64, v int64)");
        Insert(db, "t", 1, 200);
        CleanCheckpoint(db);
        b = TakeBaseBackup(db, dir, [&] {
            for (std::uint64_t id = 201; id <= 400; id += 50) {
                Insert(db, "t", id, id + 49);
                ASSERT_TRUE(db.store().Sync().ok());  // writebacks during the copy
            }
        });
        Insert(db, "t", 401, 450);  // past the stop
    }
    auto manifest = ReadManifest(dir.string());
    ASSERT_TRUE(manifest.ok()) << manifest.status().message();
    EXPECT_EQ(manifest.value().path, 'B');
    EXPECT_EQ(manifest.value().lineage_id, source_lineage);
    // FY: rows 201 to 400 split leaves inside the window, each a
    // PACKED_BTREE_SPLIT the backup's own log carries and the restore reads.
    const std::uint64_t volume = manifest.value().volume_id;
    EXPECT_GT(PackedSplitsInLog(volume, dir / kBackupWalDirName, b.start), 0u);
    // GA: and every row between two splits is a packed row record with its
    // packed undo append, which the restore's redo and analysis read.
    EXPECT_GT(PackedRowRecordsInLog(volume, dir / kBackupWalDirName, b.start), 0u);

    RestoreLayout layout;
    ASSERT_TRUE(LayOutRestore({dir.string(), (target.path / "kds.db").string(),
                               (target.path / "wal").string()},
                              &layout)
                    .ok());
    EXPECT_EQ(layout.backup_id, b.id);
    EXPECT_NE(layout.lineage_id, source_lineage);
    auto restored = Mount(target.path);
    ASSERT_TRUE(restored.ok()) << restored.status().message();
    CurrentCoreGuard as(0);
    EXPECT_EQ(Ids(*restored.value(), "SELECT id FROM t"), Range(1, 400));
    EXPECT_EQ(restored.value()->recovery().restore_backup_id, b.id);
}

// BR-R8 and BR-S8 cases 4, 5, 7: a restore lays out onto nothing, and a
// backup whose files do not match its manifest - a flipped bit, a segment
// another backup holds, a missing one - is refused by name before anything
// is written.
TEST(BaseBackupTest, ARestoreRefusesATargetThatHoldsDataAndFilesTheManifestDoesNotName) {
    TempDir live, backups, target;
    const fs::path dir = backups.path / "b";
    {
        auto opened = Mount(live.path);
        ASSERT_TRUE(opened.ok()) << opened.status().message();
        Expeditor& db = *opened.value();
        CurrentCoreGuard as(0);
        Ok(db, "CREATE TABLE t (id int64, v int64)");
        Insert(db, "t", 1, 20);
        CleanCheckpoint(db);
        (void)TakeBaseBackup(db, dir, [] {});
    }
    const std::string data = (target.path / "kds.db").string();
    const std::string wal = (target.path / "wal").string();

    {
        std::ofstream(data) << "occupied";
        const Status s = LayOutRestore({dir.string(), data, wal});
        EXPECT_EQ(s.code(), StatusCode::kAlreadyExists) << s.message();
        fs::remove(data);
    }
    const fs::path segment = dir / kBackupWalDirName / SegmentFileName(0);
    {
        std::fstream f(segment, std::ios::binary | std::ios::in | std::ios::out);
        f.seekp(4096 + 64);
        f.put('\x7f');
    }
    {
        const Status s = LayOutRestore({dir.string(), data, wal});
        EXPECT_EQ(s.code(), StatusCode::kCorruption) << s.message();
        EXPECT_NE(s.message().find(SegmentFileName(0)), std::string::npos) << s.message();
        EXPECT_FALSE(fs::exists(data));
    }
    fs::remove(segment);
    {
        const Status s = LayOutRestore({dir.string(), data, wal});
        EXPECT_FALSE(s.ok());
        EXPECT_NE(s.message().find(SegmentFileName(0)), std::string::npos) << s.message();
    }
    {
        // An unknown manifest format is refused, never guessed at (BR-R7).
        std::string text;
        {
            std::ifstream in(dir / kBackupManifestName);
            text.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
        }
        text.replace(0, text.find('\n'), "kds-backup-manifest 99");
        std::ofstream(dir / kBackupManifestName, std::ios::trunc) << text;
        EXPECT_FALSE(ReadManifest(dir.string()).ok());
    }
}

// BR-S7's exit, BR-R10 and BR-Q5 (b): restore to an LSN past the stop through
// the archive. The table dropped after the target is there with every row
// committed before it, nothing committed after it is, a target below the
// stop or past the archive is refused by name, and the restored instance's
// archive lands under its own lineage beside the original's, untouched.
TEST(PointInTimeTest, ARestoreToAnLsnPastTheStopEndsJustBeforeIt) {
    TempDir live, archive, backups, target, early, late;
    const fs::path dir = backups.path / "b";
    BaseBackup b;
    wal::Lsn target_lsn = 0;
    std::uint64_t source_lineage = 0;
    {
        auto opened = Mount(live.path, archive.path);
        ASSERT_TRUE(opened.ok()) << opened.status().message();
        Expeditor& db = *opened.value();
        CurrentCoreGuard as(0);
        source_lineage = db.superblock().lineage_id();
        Ok(db, "CREATE TABLE t (id int64, v int64)");
        Ok(db, "CREATE TABLE u (id int64, v int64)");
        Insert(db, "t", 1, 20);
        CleanCheckpoint(db);
        b = TakeBaseBackup(db, dir, [] {});
        // Past the stop, in the next segment: rows 21 to 430 split leaves,
        // each a PACKED_BTREE_SPLIT the point in time replays from the
        // archive (FY). The stop's segment is sealed, so the scan from the
        // stop crosses its PAD into the next.
        Insert(db, "t", 21, 430);
        ASSERT_TRUE(db.Sync().ok());
        target_lsn = db.wal().durable_lsn();
        const std::uint64_t volume = db.superblock().volume_id();
        EXPECT_GT(PackedSplitsInLog(volume, live.path / "wal", b.stop), 0u);
        EXPECT_GT(PackedRowRecordsInLog(volume, live.path / "wal", b.stop), 0u);  // GA
        Ok(db, "DROP TABLE t");
        Insert(db, "u", 1, 5);
        // A second backup's STOP seals this segment, and one more write past
        // it lets the archiver take it.
        ASSERT_TRUE(StartsWith(Reply(db, "BACKUP START 'seal'"), "OK "));
        ASSERT_TRUE(StartsWith(
            Reply(db, "BACKUP STOP TO '" + (backups.path / "seal").string() + "'"), "OK "));
        db.backup().WaitIdle();
        Insert(db, "u", 6, 6);
        ASSERT_TRUE(db.Sync().ok());
        const std::uint64_t sealed_end = db.wal().durable_lsn() / wal::kDefaultSegmentSize;
        db.archiver()->Kick();
        ASSERT_TRUE(WaitFor([&] { return db.archiver()->next_segment() >= sealed_end; }));
        EXPECT_GT(target_lsn, b.stop);
    }

    const std::string data = (target.path / "kds.db").string();
    const std::string wal = (target.path / "wal").string();
    RestoreRequest below{dir.string(), data, wal, {}, archive.path.string(), b.stop - 1, false};
    EXPECT_EQ(LayOutRestore(below).code(), StatusCode::kInvalidArgument);
    RestoreRequest beyond{dir.string(),
                          (late.path / "kds.db").string(),
                          (late.path / "wal").string(),
                          {},
                          archive.path.string(),
                          100 * wal::kDefaultSegmentSize,
                          false};
    const Status past = LayOutRestore(beyond);
    EXPECT_EQ(past.code(), StatusCode::kNotFound) << past.message();
    EXPECT_NE(past.message().find("missing"), std::string::npos) << past.message();

    RestoreLayout layout;
    RestoreRequest to_t{dir.string(), data, wal, {}, archive.path.string(), target_lsn, false};
    ASSERT_TRUE(LayOutRestore(to_t, &layout).ok());
    EXPECT_GE(layout.cut_lsn, target_lsn);
    std::uint64_t restored_lineage = 0;
    {
        auto restored = Mount(target.path, archive.path);
        ASSERT_TRUE(restored.ok()) << restored.status().message();
        Expeditor& db = *restored.value();
        CurrentCoreGuard as(0);
        restored_lineage = db.superblock().lineage_id();
        EXPECT_NE(restored_lineage, source_lineage);
        EXPECT_EQ(Ids(db, "SELECT id FROM t"), Range(1, 430));
        EXPECT_TRUE(Ids(db, "SELECT id FROM u").empty());
        // The restored history archives under its own name.
        Insert(db, "t", 431, 431);
        ASSERT_TRUE(StartsWith(Reply(db, "BACKUP START 'x'"), "OK "));
        ASSERT_TRUE(StartsWith(
            Reply(db, "BACKUP STOP TO '" + (backups.path / "x").string() + "'"), "OK "));
        db.backup().WaitIdle();
        Insert(db, "t", 432, 432);
        ASSERT_TRUE(db.Sync().ok());
        const std::uint64_t sealed_end = db.wal().durable_lsn() / wal::kDefaultSegmentSize;
        db.archiver()->Kick();
        ASSERT_TRUE(WaitFor([&] { return db.archiver()->next_segment() >= sealed_end; }));
    }
    int source_files = 0, restored_files = 0;
    for (const auto& entry : fs::directory_iterator(archive.path)) {
        const std::string name = entry.path().filename().string();
        source_files += name.rfind(ArchiveName(source_lineage, 0).substr(0, 21), 0) == 0;
        restored_files += name.rfind(ArchiveName(restored_lineage, 0).substr(0, 21), 0) == 0;
    }
    EXPECT_GE(source_files, 2);
    EXPECT_GE(restored_files, 1);

    // `latest`: every archived segment of the backup's lineage.
    RestoreRequest latest{dir.string(), (early.path / "kds.db").string(),
                          (early.path / "wal").string(), {}, archive.path.string(), 0, true};
    ASSERT_TRUE(LayOutRestore(latest).ok());
    {
        auto all = Mount(early.path);
        ASSERT_TRUE(all.ok()) << all.status().message();
        CurrentCoreGuard as(0);
        EXPECT_EQ(Ids(*all.value(), "SELECT id FROM u"), Range(1, 5));
    }

    // **An archive that is not there is refused, never read as an empty
    // one** (the audit's G41). Before, `latest` over a mistyped or unmounted
    // archive found no segment past the stop, laid the backup out to its
    // stop and answered OK - every commit after the stop dropped, under the
    // word "latest". Nothing is laid out by the refusal.
    TempDir nowhere;
    RestoreRequest absent{dir.string(),
                          (nowhere.path / "kds.db").string(),
                          (nowhere.path / "wal").string(),
                          {},
                          (archive.path / "no-such-archive").string(),
                          0,
                          true};
    const Status missing = LayOutRestore(absent);
    EXPECT_EQ(missing.code(), StatusCode::kNotFound) << missing.message();
    EXPECT_NE(missing.message().find("no-such-archive"), std::string::npos) << missing.message();
    EXPECT_FALSE(fs::exists(nowhere.path / "kds.db"));
    EXPECT_FALSE(fs::exists(nowhere.path / "wal"));
    // An archive that exists and holds nothing newer is still the stop.
    TempDir empty_archive, at_stop;
    RestoreRequest nothing_newer{dir.string(),
                                 (at_stop.path / "kds.db").string(),
                                 (at_stop.path / "wal").string(),
                                 {},
                                 empty_archive.path.string(),
                                 0,
                                 true};
    const Status stop = LayOutRestore(nothing_newer);
    EXPECT_TRUE(stop.ok()) << stop.message();
}

// ---- Incremental backups (ED-S3, backup.md B15-B17) -----------------------------

void SealAndArchive(Expeditor& db, const fs::path& scratch);  // below, with the time cells

// START, COPY [INCREMENTAL FROM], STOP, wait for the finish; `between` runs
// while the copier reads.
template <typename F>
BaseBackup TakeChainMember(Expeditor& db, const fs::path& dir, const fs::path& parent,
                           F between) {
    BaseBackup b;
    const std::string started = Reply(db, "BACKUP START 'chain'");
    EXPECT_TRUE(StartsWith(started, "OK ")) << started;
    b.id = U64(started, "backup_id");
    b.start = U64(started, "start_lsn");
    std::string copy = "BACKUP COPY TO '" + dir.string() + "'";
    if (!parent.empty()) copy += " INCREMENTAL FROM '" + parent.string() + "'";
    const std::string copying = Reply(db, copy);
    EXPECT_TRUE(StartsWith(copying, "OK ")) << copying;
    between();
    EXPECT_TRUE(WaitFor([&] { return Field(Reply(db, "BACKUP STATUS"), "copying") == "0"; }));
    const std::string stopped = Reply(db, "BACKUP STOP TO '" + dir.string() + "'");
    EXPECT_TRUE(StartsWith(stopped, "OK ")) << stopped;
    b.stop = U64(stopped, "stop_lsn");
    db.backup().WaitIdle();
    const std::string status = Reply(db, "BACKUP STATUS");
    EXPECT_NE(status.find("last_outcome=done"), std::string::npos) << status;
    return b;
}

// ED-S3's cells: a full backup and two incrementals, each taken while rows
// land in a btree, a heap with an index, and spilled values change; the
// chain restores to exactly the rows committed before the last stop (and
// the last member's page table checks every assembled page); an
// incremental copies far fewer pages than its full backup; a chain short a
// member, reordered, or headed by an incremental is refused before
// anything is laid out; PITR runs over a chain as over one backup.
TEST(IncrementalBackupTest, AChainOfThreeRestoresToTheLastStopAndARogueChainIsRefused) {
    TempDir live, archive, backups, target, pitr, bad;
    const fs::path full = backups.path / "full", inc1 = backups.path / "inc1",
                   inc2 = backups.path / "inc2", snap = backups.path / "snap";
    const std::string wide(600, 'w');  // a value that spills to the var-heap
    BaseBackup last;
    {
        auto opened = Mount(live.path, archive.path);
        ASSERT_TRUE(opened.ok()) << opened.status().message();
        Expeditor& db = *opened.value();
        CurrentCoreGuard as(0);
        Ok(db, "CREATE TABLE t (id int64, v int64)");
        Ok(db, "CREATE TABLE h (id int64, k int64, s varchar) HEAP");
        Ok(db, "CREATE INDEX h_k ON h (k)");
        Insert(db, "t", 1, 2000);
        for (int i = 1; i <= 40; ++i) {
            Ok(db, "INSERT INTO h VALUES (" + std::to_string(i) + ", " + std::to_string(i) +
                       ", '" + wide + "')");
        }
        CleanCheckpoint(db);
        TakeChainMember(db, full, {}, [&] { Insert(db, "t", 2001, 2100); });
        Ok(db, "UPDATE t SET v = 5555 WHERE id = 7");
        Ok(db, "UPDATE h SET k = 1000, s = 'short' WHERE id = 3");  // index, heap, var-heap
        CleanCheckpoint(db);
        TakeChainMember(db, inc1, full, [&] { Insert(db, "t", 2101, 2200); });
        Ok(db, "DELETE FROM t WHERE id = 9");
        Ok(db, "DELETE FROM h WHERE id = 4");
        Ok(db, "CREATE TABLE late (id int64, v int64)");  // pages past the parent's capacity
        Insert(db, "late", 1, 300);
        last = TakeChainMember(db, inc2, inc1, [&] { Insert(db, "t", 2201, 2300); });
        // A path D backup after an incremental names no chain: the parent
        // ends with the backup that read it.
        EXPECT_TRUE(StartsWith(Reply(db, "BACKUP START 'snap'"), "OK "));
        const std::string snap_stop = Reply(db, "BACKUP STOP TO '" + snap.string() + "'");
        EXPECT_TRUE(StartsWith(snap_stop, "OK ")) << snap_stop;
        db.backup().WaitIdle();
        auto snap_manifest = ReadManifest(snap.string());
        ASSERT_TRUE(snap_manifest.ok()) << snap_manifest.status().message();
        EXPECT_EQ(snap_manifest.value().path, 'D');
        EXPECT_EQ(snap_manifest.value().chain_depth, 0u);
        Insert(db, "t", 2301, 2310);  // past the last stop, for PITR
        SealAndArchive(db, backups.path / "seal");
    }
    auto m1 = ReadManifest(inc1.string());
    ASSERT_TRUE(m1.ok()) << m1.status().message();
    auto copied = ReadU32File((inc1 / kBackupPageListName).string());
    ASSERT_TRUE(copied.ok());
    EXPECT_LT(copied.value().size() * 4, m1.value().data_pages)
        << "an incremental copies what changed: " << copied.value().size() << " of "
        << m1.value().data_pages;
    auto m2 = ReadManifest(inc2.string());
    ASSERT_TRUE(m2.ok()) << m2.status().message();
    EXPECT_EQ(m2.value().chain_depth, 2u);
    EXPECT_EQ(m2.value().format_version, kIncrementalManifestVersion);

    const auto expect_rows = [&](const fs::path& at, std::uint64_t last_t) {
        auto restored = Mount(at);
        ASSERT_TRUE(restored.ok()) << restored.status().message();
        Expeditor& db = *restored.value();
        CurrentCoreGuard as(0);
        std::vector<std::uint64_t> t = Range(1, last_t);
        t.erase(std::find(t.begin(), t.end(), 9));
        EXPECT_EQ(Ids(db, "SELECT id FROM t"), t);
        EXPECT_EQ(Ids(db, "SELECT id FROM t WHERE v = 5555"), Range(7, 7));
        std::vector<std::uint64_t> h = Range(1, 40);
        h.erase(std::find(h.begin(), h.end(), 4));
        EXPECT_EQ(Ids(db, "SELECT id FROM h"), h);
        EXPECT_EQ(Ids(db, "SELECT id FROM h WHERE k = 1000"), Range(3, 3));
        EXPECT_EQ(Ids(db, "SELECT id FROM h WHERE s = 'short'"), Range(3, 3));
        EXPECT_EQ(Ids(db, "SELECT id FROM h WHERE k = 40"), Range(40, 40));
        EXPECT_EQ(Ids(db, "SELECT id FROM late").size(), 300u);
    };

    RestoreRequest chain{full.string(), (target.path / "kds.db").string(),
                         (target.path / "wal").string()};
    chain.incremental_dirs = {inc1.string(), inc2.string()};
    RestoreLayout layout;
    ASSERT_TRUE(LayOutRestore(chain, &layout).ok());
    EXPECT_EQ(layout.backup_id, last.id);
    EXPECT_EQ(layout.stop_lsn, last.stop);
    expect_rows(target.path, 2300);

    RestoreRequest to_latest = chain;
    to_latest.data_file = (pitr.path / "kds.db").string();
    to_latest.wal_dir = (pitr.path / "wal").string();
    to_latest.archive_dir = archive.path.string();
    to_latest.target_latest = true;
    ASSERT_TRUE(LayOutRestore(to_latest).ok());
    expect_rows(pitr.path, 2310);

    RestoreRequest rogue{full.string(), (bad.path / "kds.db").string(),
                         (bad.path / "wal").string()};
    for (const std::vector<std::string>& members :
         {std::vector<std::string>{inc2.string()},                  // inc1 missing
          std::vector<std::string>{inc2.string(), inc1.string()}}) {  // reordered
        rogue.incremental_dirs = members;
        const Status s = LayOutRestore(rogue);
        EXPECT_EQ(s.code(), StatusCode::kInvalidArgument) << s.message();
        EXPECT_NE(s.message().find("names parent"), std::string::npos) << s.message();
    }
    rogue.backup_dir = inc1.string();  // headed by an incremental
    rogue.incremental_dirs = {inc2.string()};
    EXPECT_EQ(LayOutRestore(rogue).code(), StatusCode::kInvalidArgument);
    EXPECT_FALSE(fs::exists(bad.path / "kds.db"));

    // AUDIT_001 08-10: every link's build, before a file of any is read - the
    // base's, which a chain never asked, ahead of a damaged member's bytes.
    fs::resize_file(inc1 / kBackupPageListName, 4);
    BackupManifest older = ReadManifest(full.string()).value();
    older.superblock_version = kSuperBlockVersion - 1;
    ASSERT_TRUE(WriteManifest(full.string(), older).ok());
    rogue.backup_dir = full.string();
    rogue.incremental_dirs = {inc1.string(), inc2.string()};
    const Status s = LayOutRestore(rogue);
    EXPECT_EQ(s.code(), StatusCode::kUnsupported) << s.message();
    EXPECT_FALSE(fs::exists(bad.path / "kds.db"));
}

// ED-S4 (ED-R5, ED-Q5 (b)): a backup decrypted with a wrong key, or
// damaged in the operator's pipe, is refused before anything is laid out -
// a garbage manifest by its own checksum, a garbage data file by the
// manifest's - whatever the tool let through.
TEST(BaseBackupTest, ABackupGarbledInTheOperatorsPipeIsRefusedBeforeAnythingIsLaidOut) {
    TempDir live, backups, target;
    const fs::path dir = backups.path / "b";
    {
        auto opened = Mount(live.path);
        ASSERT_TRUE(opened.ok()) << opened.status().message();
        Expeditor& db = *opened.value();
        CurrentCoreGuard as(0);
        Ok(db, "CREATE TABLE t (id int64, v int64)");
        Insert(db, "t", 1, 20);
        CleanCheckpoint(db);
        TakeBaseBackup(db, dir, [] {});
    }
    const auto garble = [](const fs::path& file) {
        const auto size = fs::file_size(file);
        std::ofstream f(file, std::ios::binary | std::ios::trunc);
        for (std::uintmax_t i = 0; i < size; ++i) f.put(static_cast<char>((i * 131 + 7) & 0xff));
    };
    const std::string data = (target.path / "kds.db").string();
    const std::string wal = (target.path / "wal").string();
    garble(dir / kBackupDataFileName);
    const Status data_refused = LayOutRestore({dir.string(), data, wal});
    EXPECT_EQ(data_refused.code(), StatusCode::kCorruption) << data_refused.message();
    garble(dir / kBackupManifestName);
    const Status manifest_refused = LayOutRestore({dir.string(), data, wal});
    EXPECT_NE(manifest_refused.code(), StatusCode::kOk);
    EXPECT_FALSE(fs::exists(data));
    EXPECT_TRUE(!fs::exists(target.path / "wal") || fs::is_empty(target.path / "wal"));
}

// ---- Recovery to a time (ED-S1, backup.md B14a) -------------------------------

std::uint64_t NowUs() {
    return static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::microseconds>(
                                          std::chrono::system_clock::now().time_since_epoch())
                                          .count());
}

// Seals the live segment with a throwaway backup, writes past it and waits
// until the archiver holds every sealed segment (the LSN test's recipe).
void SealAndArchive(Expeditor& db, const fs::path& scratch) {
    ASSERT_TRUE(StartsWith(Reply(db, "BACKUP START 'seal'"), "OK "));
    ASSERT_TRUE(StartsWith(Reply(db, "BACKUP STOP TO '" + scratch.string() + "'"), "OK "));
    db.backup().WaitIdle();
    Ok(db, "CREATE TABLE seal_pad (id int64)");
    ASSERT_TRUE(db.Sync().ok());
    const std::uint64_t sealed_end = db.wal().durable_lsn() / wal::kDefaultSegmentSize;
    db.archiver()->Kick();
    ASSERT_TRUE(WaitFor([&] { return db.archiver()->next_segment() >= sealed_end; }));
}

// ED-S1's cells: a time between two checkpoint marks restores to the
// earlier mark's begin - what was committed before it, nothing after - and
// the layout names that LSN and the mark's time; a time whose mark lies
// below the stop, a time before every mark and two targets at once are
// refused before anything is laid out.
TEST(PointInTimeTest, ARestoreToATimeEndsAtTheLastMarkAtOrBeforeIt) {
    TempDir live, archive, backups, target, below, none;
    const fs::path dir = backups.path / "b";
    BaseBackup b;
    std::uint64_t inside_window = 0, between = 0, before_first = 0;
    {
        auto opened = Mount(live.path, archive.path);
        ASSERT_TRUE(opened.ok()) << opened.status().message();
        Expeditor& db = *opened.value();
        CurrentCoreGuard as(0);
        Ok(db, "CREATE TABLE t (id int64, v int64)");
        Insert(db, "t", 1, 10);
        CleanCheckpoint(db);
        b = TakeBaseBackup(db, dir, [&] {
            CleanCheckpoint(db);  // a mark inside [start, stop]
            inside_window = NowUs();
        });
        Insert(db, "t", 11, 20);  // past the stop, before the first mark past it
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
        CleanCheckpoint(db);  // mark 1: its begin is above every row to 20
        between = NowUs();
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
        Insert(db, "t", 21, 30);  // after the time asked
        CleanCheckpoint(db);      // mark 2, later than the time asked
        SealAndArchive(db, backups.path / "seal");
    }
    before_first = 1'000'000;  // 1970: before every mark

    RestoreLayout layout;
    RestoreRequest to_time{dir.string(), (target.path / "kds.db").string(),
                           (target.path / "wal").string(), {}, archive.path.string()};
    to_time.target_time_us = between;
    ASSERT_TRUE(LayOutRestore(to_time, &layout).ok());
    EXPECT_GT(layout.cut_lsn, b.stop);  // the reply's LSN: past the stop
    EXPECT_GT(layout.mark_time_us, inside_window);
    EXPECT_LE(layout.mark_time_us, between);
    {
        auto restored = Mount(target.path);
        ASSERT_TRUE(restored.ok()) << restored.status().message();
        CurrentCoreGuard as(0);
        EXPECT_EQ(Ids(*restored.value(), "SELECT id FROM t"), Range(1, 20));
    }

    RestoreRequest under{dir.string(), (below.path / "kds.db").string(),
                         (below.path / "wal").string(), {}, archive.path.string()};
    under.target_time_us = inside_window;
    const Status refused = LayOutRestore(under);
    EXPECT_EQ(refused.code(), StatusCode::kInvalidArgument) << refused.message();
    EXPECT_NE(refused.message().find("below backup"), std::string::npos) << refused.message();
    EXPECT_FALSE(fs::exists(below.path / "kds.db"));

    RestoreRequest early{dir.string(), (none.path / "kds.db").string(),
                         (none.path / "wal").string(), {}, archive.path.string()};
    early.target_time_us = before_first;
    EXPECT_EQ(LayOutRestore(early).code(), StatusCode::kNotFound);
    early.target_latest = true;
    EXPECT_EQ(LayOutRestore(early).code(), StatusCode::kInvalidArgument);
    EXPECT_FALSE(fs::exists(none.path / "kds.db"));
}

TEST(PointInTimeTest, ATargetTimeParsesUtcAndUnixSecondsAndRefusesTheRest) {
    EXPECT_EQ(ParseTargetTime("1796083912").value(), 1796083912ull * 1'000'000);
    EXPECT_EQ(ParseTargetTime("1970-01-01T00:00:01Z").value(), 1'000'000ull);
    EXPECT_EQ(ParseTargetTime("2026-12-01T00:00:00.5Z").value(),
              ParseTargetTime("2026-12-01T00:00:00Z").value() + 500'000);
    EXPECT_EQ(ParseTargetTime("2026-12-01T00:00:00.000001Z").value(),
              ParseTargetTime("2026-12-01T00:00:00Z").value() + 1);
    for (const char* bad : {"", "yesterday", "2026-12-01 00:00:00Z", "2026-12-01T00:00:00",
                            "2026-02-30T00:00:00Z", "2026-12-01T24:00:00Z",
                            "2026-12-01T00:00:00.1234567Z", "2026-12-01T00:00:00+09:00",
                            "12345678901234", "0", "1970-01-01T00:00:00Z"}) {
        EXPECT_EQ(ParseTargetTime(bad).status().code(), StatusCode::kInvalidArgument) << bad;
    }
}

// The audit's G30: `data_file`'s default is the bare `kds.db`, a path with
// no directory component. Its parent is the empty string, which the copy's
// directory sync opened as given - ENOENT - so a restore run from the data
// directory, with the default, was refused whatever the backup held.
TEST(BaseBackupTest, ARestoreToADataFileWithNoDirectoryComponentLaysItOut) {
    TempDir live, backups, target;
    const fs::path dir = backups.path / "b";
    {
        auto opened = Mount(live.path);
        ASSERT_TRUE(opened.ok()) << opened.status().message();
        Expeditor& db = *opened.value();
        CurrentCoreGuard as(0);
        Ok(db, "CREATE TABLE t (id int64, v int64)");
        Insert(db, "t", 1, 5);
        CleanCheckpoint(db);
        (void)TakeBaseBackup(db, dir, [] {});
    }

    // The working directory is the process's, so it is put back whatever
    // the layout answers.
    const fs::path before = fs::current_path();
    fs::current_path(target.path);
    const Status laid = LayOutRestore(RestoreRequest{dir.string(), "kds.db", "wal"});
    fs::current_path(before);
    ASSERT_TRUE(laid.ok()) << laid.message();
    EXPECT_TRUE(fs::exists(target.path / "kds.db"));

    auto restored = Mount(target.path);
    ASSERT_TRUE(restored.ok()) << restored.status().message();
    CurrentCoreGuard as(0);
    EXPECT_EQ(Ids(*restored.value(), "SELECT id FROM t"), Range(1, 5));
}


// ---- Every page by its own CRC32C ---------------------------------------------

// The relation's `sys.tables` column `key`, as a number.
std::uint64_t Described(Expeditor& db, const std::string& table, const std::string& key) {
    const std::string shown =
        Reply(db, "SELECT name, " + key + " FROM sys.tables WHERE name = '" + table + "'");
    const auto value = testing_view::ReadViewText(shown).Find("name", table, key);
    EXPECT_TRUE(value.has_value()) << shown;
    return value.has_value() ? std::strtoull(value->c_str(), nullptr, 10) : 0;
}

// Half a page overwritten from another write: what a snapshot that did not
// freeze its filesystem can hold.
void TearPage(const fs::path& file, PageId id) {
    std::fstream f(file, std::ios::binary | std::ios::in | std::ios::out);
    f.seekp(static_cast<std::streamoff>(id) * kPageSize + kPageSize / 2);
    const std::string garbage(kPageSize / 2, '\x5a');
    f.write(garbage.data(), static_cast<std::streamsize>(garbage.size()));
    ASSERT_TRUE(f.good());
}

// A snapshot's data file put into the backup with a torn page: STOP's worker
// checks every page against its own CRC32C and fails the backup naming the
// page, and writes no manifest - so it is no backup.
TEST(PageChecksumTest, ASnapshotWithATornPageFailsTheBackupByName) {
    TempDir live, backups;
    const fs::path dir = backups.path / "torn";
    auto opened = Mount(live.path);
    ASSERT_TRUE(opened.ok()) << opened.status().message();
    Expeditor& db = *opened.value();
    CurrentCoreGuard as(0);
    Ok(db, "CREATE TABLE t (id int64, v int64)");
    Insert(db, "t", 1, 50);
    CleanCheckpoint(db);
    const PageId leaf = static_cast<PageId>(Described(db, "t", "root_page_id"));
    ASSERT_TRUE(StartsWith(Reply(db, "BACKUP START 'torn'"), "OK "));
    fs::create_directories(dir);
    fs::copy_file(live.path / "kds.db", dir / kBackupDataFileName);  // the snapshot
    TearPage(dir / kBackupDataFileName, leaf);
    ASSERT_TRUE(StartsWith(Reply(db, "BACKUP STOP TO '" + dir.string() + "'"), "OK "));
    db.backup().WaitIdle();
    const std::string status = Reply(db, "BACKUP STATUS");
    EXPECT_NE(status.find("last_outcome=failed"), std::string::npos) << status;
    EXPECT_NE(status.find("fail their checksum"), std::string::npos) << status;
    EXPECT_NE(status.find(std::to_string(leaf)), std::string::npos) << status;
    EXPECT_FALSE(fs::exists(dir / kBackupManifestName));
}

// Path D with the snapshot kept outside the backup: the restore checks the
// file it is handed page by page, refuses a torn one naming the page, and
// leaves the target as empty as it found it. Untorn, the same file restores.
TEST(PageChecksumTest, AnExternalSnapshotWithATornPageIsRefusedAtRestore) {
    TempDir live, backups, target, snapshots;
    const fs::path dir = backups.path / "d";
    const fs::path snapshot = snapshots.path / "kds.db";
    PageId leaf = 0;
    {
        auto opened = Mount(live.path);
        ASSERT_TRUE(opened.ok()) << opened.status().message();
        Expeditor& db = *opened.value();
        CurrentCoreGuard as(0);
        Ok(db, "CREATE TABLE t (id int64, v int64)");
        Insert(db, "t", 1, 50);
        CleanCheckpoint(db);
        leaf = static_cast<PageId>(Described(db, "t", "root_page_id"));
        ASSERT_TRUE(StartsWith(Reply(db, "BACKUP START 'd'"), "OK "));
        fs::copy_file(live.path / "kds.db", snapshot);  // kept outside the backup
        ASSERT_TRUE(StartsWith(Reply(db, "BACKUP STOP TO '" + dir.string() + "'"), "OK "));
        db.backup().WaitIdle();
    }
    auto manifest = ReadManifest(dir.string());
    ASSERT_TRUE(manifest.ok()) << manifest.status().message();
    EXPECT_EQ(manifest.value().path, 'D');
    ASSERT_TRUE(VerifyBackupLog(dir.string(), manifest.value()).ok());
    DataFileCheck clean;
    ASSERT_TRUE(VerifyDataFilePages(snapshot.string(), &clean).ok());
    EXPECT_GT(clean.pages_checked, 0u);

    const fs::path torn = snapshots.path / "torn.db";
    fs::copy_file(snapshot, torn);
    TearPage(torn, leaf);
    const std::string data = (target.path / "kds.db").string();
    const std::string wal = (target.path / "wal").string();
    const Status refused = LayOutRestore({dir.string(), data, wal, torn.string()});
    EXPECT_EQ(refused.code(), StatusCode::kCorruption) << refused.message();
    EXPECT_NE(refused.message().find(std::to_string(leaf)), std::string::npos)
        << refused.message();
    EXPECT_FALSE(fs::exists(data));
    EXPECT_TRUE(!fs::exists(target.path / "wal") || fs::is_empty(target.path / "wal"));

    ASSERT_TRUE(LayOutRestore({dir.string(), data, wal, snapshot.string()}).ok());
    auto restored = Mount(target.path);
    ASSERT_TRUE(restored.ok()) << restored.status().message();
    CurrentCoreGuard as(0);
    EXPECT_EQ(Ids(*restored.value(), "SELECT id FROM t"), Range(1, 50));
}

// ED-S2 (B9b): a snapshot torn on a page whose whole-page record lies in the
// backup's own log is passed by all three checks - STOP's (the snapshot in
// the backup), `verify` and the layout - named in the manifest and the
// layout, healed by the restore's mount, and checked whole after it. The
// same tear on a page the log does not rebuild is still refused at each.
TEST(PageChecksumTest, ASnapshotTornOnAPageItsLogRebuildsIsHealedByTheRestore) {
    TempDir live, backups, target;
    const fs::path dir = backups.path / "healed";
    PageId leaf = 0, other = 0;
    {
        auto opened = Mount(live.path);
        ASSERT_TRUE(opened.ok()) << opened.status().message();
        Expeditor& db = *opened.value();
        CurrentCoreGuard as(0);
        Ok(db, "CREATE TABLE t (id int64, v int64)");
        Ok(db, "CREATE TABLE u (id int64, v int64)");
        Insert(db, "t", 1, 50);
        Insert(db, "u", 1, 5);
        CleanCheckpoint(db);  // every page written back: the next write owes an image
        leaf = static_cast<PageId>(Described(db, "t", "root_page_id"));
        other = static_cast<PageId>(Described(db, "u", "root_page_id"));
        ASSERT_TRUE(StartsWith(Reply(db, "BACKUP START 'healed'"), "OK "));
        Ok(db, "UPDATE t SET v = 7000 WHERE id = 3");  // t's leaf: an image in [start, stop]
        ASSERT_TRUE(db.store().Sync().ok());
        fs::create_directories(dir);
        fs::copy_file(live.path / "kds.db", dir / kBackupDataFileName);  // the snapshot
        TearPage(dir / kBackupDataFileName, leaf);
        ASSERT_TRUE(StartsWith(Reply(db, "BACKUP STOP TO '" + dir.string() + "'"), "OK "));
        db.backup().WaitIdle();
        const std::string status = Reply(db, "BACKUP STATUS");
        ASSERT_NE(status.find("last_outcome=done"), std::string::npos) << status;
    }
    auto manifest = ReadManifest(dir.string());
    ASSERT_TRUE(manifest.ok()) << manifest.status().message();
    EXPECT_EQ(manifest.value().torn_pages, std::vector<std::uint32_t>{leaf});
    std::vector<PageId> whole;
    ASSERT_TRUE(VerifyBackupLog(dir.string(), manifest.value(), &whole).ok());
    EXPECT_TRUE(std::binary_search(whole.begin(), whole.end(), leaf));
    EXPECT_FALSE(std::binary_search(whole.begin(), whole.end(), other));
    DataFileCheck check;
    const std::string copied = (dir / kBackupDataFileName).string();
    ASSERT_TRUE(VerifyDataFilePages(copied, &check, &whole).ok());  // `verify`'s check
    EXPECT_EQ(check.torn_pages, std::vector<PageId>{leaf});
    EXPECT_EQ(VerifyDataFilePages(copied).code(), StatusCode::kCorruption);  // no log, no pass

    RestoreLayout layout;
    ASSERT_TRUE(LayOutRestore({dir.string(), (target.path / "kds.db").string(),
                               (target.path / "wal").string()},
                              &layout)
                    .ok());
    EXPECT_EQ(layout.torn_pages, std::vector<PageId>{leaf});
    {
        auto restored = Mount(target.path);
        ASSERT_TRUE(restored.ok()) << restored.status().message();
        CurrentCoreGuard as(0);
        EXPECT_EQ(Ids(*restored.value(), "SELECT id FROM t"), Range(1, 50));
        EXPECT_EQ(Ids(*restored.value(), "SELECT id FROM t WHERE v = 7000"), Range(3, 3));
    }
    EXPECT_TRUE(CheckTornPagesHealed((target.path / "kds.db").string(), layout.torn_pages).ok());

    // `u`'s root has no whole-page record in the window: the same tear there
    // is refused by the layout, naming it, and nothing is left laid out.
    TempDir refused_target, snapshots;
    const fs::path torn = snapshots.path / "torn.db";
    fs::copy_file(copied, torn);
    TearPage(torn, other);
    const Status refused = LayOutRestore({dir.string(), (refused_target.path / "kds.db").string(),
                                          (refused_target.path / "wal").string(), torn.string()});
    EXPECT_EQ(refused.code(), StatusCode::kCorruption) << refused.message();
    EXPECT_NE(refused.message().find(std::to_string(other)), std::string::npos)
        << refused.message();
    EXPECT_FALSE(fs::exists(refused_target.path / "kds.db"));
}

// ED-R2's last line: a page passed torn that the mount did not heal is
// named, and the restored volume is not served.
TEST(PageChecksumTest, APassedTornPageStillTornAfterTheMountIsRefused) {
    TempDir dir;
    const fs::path file = dir.path / "kds.db";
    {
        std::ofstream f(file, std::ios::binary);
        const std::string zeros(4 * kPageSize, '\0');
        f.write(zeros.data(), static_cast<std::streamsize>(zeros.size()));
    }
    TearPage(file, 2);
    EXPECT_TRUE(CheckTornPagesHealed(file.string(), {}).ok());
    const Status s = CheckTornPagesHealed(file.string(), {2});
    EXPECT_EQ(s.code(), StatusCode::kCorruption) << s.message();
    EXPECT_NE(s.message().find("page 2"), std::string::npos) << s.message();
}

// The log too, record by record: a manifest whose stop lies past where the
// backup's log decodes is refused, naming both points.
TEST(PageChecksumTest, ABackupsLogMustDecodeToItsStop) {
    TempDir live, backups;
    const fs::path dir = backups.path / "b";
    {
        auto opened = Mount(live.path);
        ASSERT_TRUE(opened.ok()) << opened.status().message();
        Expeditor& db = *opened.value();
        CurrentCoreGuard as(0);
        Ok(db, "CREATE TABLE t (id int64, v int64)");
        Insert(db, "t", 1, 20);
        CleanCheckpoint(db);
        (void)TakeBaseBackup(db, dir, [] {});
    }
    auto manifest = ReadManifest(dir.string());
    ASSERT_TRUE(manifest.ok()) << manifest.status().message();
    ASSERT_TRUE(VerifyBackupLog(dir.string(), manifest.value()).ok());
    DataFileCheck pages;
    ASSERT_TRUE(VerifyDataFilePages((dir / kBackupDataFileName).string(), &pages).ok());
    EXPECT_GT(pages.pages_checked, 0u);

    BackupManifest beyond = manifest.value();
    beyond.stop_lsn = (beyond.stop_segment + 1) * beyond.segment_size + 4096;
    const Status s = VerifyBackupLog(dir.string(), beyond);
    EXPECT_EQ(s.code(), StatusCode::kCorruption) << s.message();
    EXPECT_NE(s.message().find(std::to_string(beyond.stop_lsn)), std::string::npos) << s.message();

    // On read-only media every check still runs: nothing is opened to write.
    const auto lock = [&](fs::perms perms) {
        for (const auto& entry : fs::recursive_directory_iterator(dir)) {
            fs::permissions(entry.path(), perms, fs::perm_options::remove);
        }
        fs::permissions(dir, perms, fs::perm_options::remove);
    };
    const auto unlock = [&] {
        const auto all = fs::perms::owner_write;
        fs::permissions(dir, all, fs::perm_options::add);
        for (const auto& entry : fs::recursive_directory_iterator(dir)) {
            fs::permissions(entry.path(), all, fs::perm_options::add);
        }
    };
    lock(fs::perms::owner_write | fs::perms::group_write | fs::perms::others_write);
    EXPECT_TRUE(VerifyBackupFiles(dir.string(), manifest.value()).ok());
    const Status read_only_log = VerifyBackupLog(dir.string(), manifest.value());
    EXPECT_TRUE(read_only_log.ok()) << read_only_log.message();
    const Status read_only_pages = VerifyDataFilePages((dir / kBackupDataFileName).string());
    EXPECT_TRUE(read_only_pages.ok()) << read_only_pages.message();
    unlock();

    // A flipped byte inside a record: the scan stops at its CRC32C, short of
    // the stop.
    {
        std::fstream f(dir / kBackupWalDirName / SegmentFileName(manifest.value().start_segment),
                       std::ios::binary | std::ios::in | std::ios::out);
        f.seekp(static_cast<std::streamoff>(manifest.value().start_lsn %
                                            manifest.value().segment_size) + 40);
        f.put('\x7f');
    }
    EXPECT_EQ(VerifyBackupLog(dir.string(), manifest.value()).code(), StatusCode::kCorruption);

    // A torn catalog page - a system page, checked whatever its map bit says.
    constexpr PageId kCatalogPage = 7;
    TearPage(dir / kBackupDataFileName, kCatalogPage);
    const Status torn = VerifyDataFilePages((dir / kBackupDataFileName).string());
    EXPECT_EQ(torn.code(), StatusCode::kCorruption) << torn.message();
    EXPECT_NE(torn.message().find("page 7"), std::string::npos) << torn.message();
}

// ---- AUDIT_001: a history short of what was asked ------------------------------

// Seals the segment being written with a throwaway backup's stop.
void Seal(Expeditor& db, const fs::path& scratch) {
    ASSERT_TRUE(StartsWith(Reply(db, "BACKUP START 'seal'"), "OK "));
    ASSERT_TRUE(StartsWith(Reply(db, "BACKUP STOP TO '" + scratch.string() + "'"), "OK "));
    db.backup().WaitIdle();
}

// A backup holding rows 1 to 10 and three archived segments past its stop,
// each ten more rows and then a checkpoint's mark.
struct ArchivedHistory {
    static constexpr std::uint64_t kSegments = 3;
    TempDir live, archive, backups;
    fs::path dir = backups.path / "b";
    BaseBackup b;
    std::uint64_t lineage = 0, volume = 0, stop_segment = 0;
    std::uint64_t after_mark[kSegments] = {};  // a time past segment i's mark
    wal::Lsn rows_end[kSegments] = {};         // past segment i's rows, below its mark

    fs::path Archived(std::uint64_t i) const {
        return archive.path / ArchiveName(lineage, stop_segment + 1 + i);
    }

    void Build() {
        auto opened = Mount(live.path, archive.path);
        ASSERT_TRUE(opened.ok()) << opened.status().message();
        Expeditor& db = *opened.value();
        CurrentCoreGuard as(0);
        lineage = db.superblock().lineage_id();
        volume = db.superblock().volume_id();
        Ok(db, "CREATE TABLE t (id int64, v int64)");
        Insert(db, "t", 1, 10);
        CleanCheckpoint(db);
        b = TakeBaseBackup(db, dir, [] {});
        stop_segment = ReadManifest(dir.string()).value().stop_segment;
        for (std::uint64_t i = 0; i < kSegments; ++i) {
            Insert(db, "t", 11 + 10 * i, 20 + 10 * i);
            ASSERT_TRUE(db.Sync().ok());
            rows_end[i] = db.wal().durable_lsn();
            ASSERT_EQ(rows_end[i] / wal::kDefaultSegmentSize, stop_segment + 1 + i);
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
            CleanCheckpoint(db);
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
            after_mark[i] = NowUs();
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
            Seal(db, backups.path / ("seal" + std::to_string(i)));
        }
        Ok(db, "CREATE TABLE pad (id int64)");
        ASSERT_TRUE(db.Sync().ok());
        db.archiver()->Kick();
        ASSERT_TRUE(WaitFor(
            [&] { return db.archiver()->next_segment() > stop_segment + kSegments; }));
        for (std::uint64_t i = 0; i < kSegments; ++i) ASSERT_TRUE(fs::exists(Archived(i)));
    }

    RestoreRequest To(const TempDir& target) const {
        RestoreRequest r{dir.string(), (target.path / "kds.db").string(),
                         (target.path / "wal").string()};
        r.archive_dir = archive.path.string();
        return r;
    }

    // Archived segment `i`'s first record of `type` at or past `from`.
    wal::Lsn FirstRecord(std::uint64_t i, wal::RecordType type, wal::Lsn from) const {
        TempDir one;
        const std::uint64_t segment = stop_segment + 1 + i;
        fs::copy_file(Archived(i), one.path / SegmentFileName(segment));
        auto log = wal::FileLogDevice::OpenReadOnly(volume, one.path.string(), 0,
                                                    wal::kDefaultSegmentSize, segment);
        EXPECT_TRUE(log.ok()) << log.status().message();
        wal::Lsn found = 0;
        (void)wal::ScanLog(*log.value(), 0,
                           segment * wal::kDefaultSegmentSize + wal::kSegmentHeaderSize,
                           [&](const wal::DecodedRecord& r) {
                               if (found == 0 && r.type() == type && r.header.lsn >= from) {
                                   found = r.header.lsn;
                               }
                               return Status::OK();
                           });
        EXPECT_NE(found, 0u);
        return found;
    }

    // Archived segment `i` with one more record, in the place of its PAD, that
    // leaves a tail too short for one: the seal that has no marker.
    void FillToAnUnmarkedSeal(std::uint64_t i) const {
        constexpr std::size_t kTail = 8;
        std::fstream f(Archived(i), std::ios::binary | std::ios::in | std::ios::out);
        std::vector<std::byte> bytes(wal::kDefaultSegmentSize);
        f.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        auto header = wal::DecodeSegmentHeader(
            std::span<const std::byte>(bytes).first(wal::kSegmentHeaderSize));
        ASSERT_TRUE(header.ok()) << header.status().message();
        const wal::Lsn start = (stop_segment + 1 + i) * wal::kDefaultSegmentSize;
        wal::RecordReader records(header.value().record_key,
                                  std::span(bytes).subspan(wal::kSegmentHeaderSize),
                                  start + wal::kSegmentHeaderSize);
        wal::Lsn pad = 0;
        while (auto r = records.Next()) {
            pad = r->header.lsn;
            if (r->type() == wal::RecordType::kPad) break;
        }
        const std::span<std::byte> room =
            std::span(bytes).subspan(pad - start, wal::kDefaultSegmentSize - kTail - (pad - start));
        const std::vector<std::byte> payload(room.size() - wal::kRecordHeaderSize);
        auto written = wal::EncodeRecord(
            header.value().record_key, room,
            {wal::RecordType::kBackupBegin, wal::kNoTxnId, kInvalidPageId, 0}, pad, payload);
        ASSERT_TRUE(written.ok()) << written.status().message();
        ASSERT_EQ(written.value(), room.size());
        f.seekp(0);
        f.write(reinterpret_cast<const char*>(bytes.data()),
                static_cast<std::streamsize>(bytes.size()));
        ASSERT_TRUE(f.good());
    }

    // Archived segment `i` with its bytes from `lsn` on gone to zeroes: what a
    // copy that was cut short leaves.
    void ZeroFrom(std::uint64_t i, wal::Lsn lsn) const {
        std::fstream f(Archived(i), std::ios::binary | std::ios::in | std::ios::out);
        f.seekp(static_cast<std::streamoff>(lsn % wal::kDefaultSegmentSize));
        const std::string zeros(wal::kDefaultSegmentSize - lsn % wal::kDefaultSegmentSize, '\0');
        f.write(zeros.data(), static_cast<std::streamsize>(zeros.size()));
        ASSERT_TRUE(f.good());
    }
};

void ExpectNothingLaidOut(const TempDir& target) {
    EXPECT_FALSE(fs::exists(target.path / "kds.db"));
    EXPECT_FALSE(fs::exists(target.path / "kds.db.restoring"));
    EXPECT_FALSE(fs::exists(target.path / "wal"));
}

// 08-1: a segment missing below ones the archive holds is a hole, not the
// archive's end: `latest` and a time it may hide are refused naming it, and a
// target the log below it reaches restores.
TEST(PointInTimeTest, AHoleInTheArchiveIsRefusedByNameAndATargetBelowItRestores) {
    ArchivedHistory h;
    h.Build();
    if (HasFatalFailure()) return;
    ASSERT_TRUE(fs::remove(h.Archived(1)));
    const std::string missing = "segment " + std::to_string(h.stop_segment + 2);

    TempDir to_latest, past, lsn_past, reached, to_lsn;
    RestoreRequest latest = h.To(to_latest);
    latest.target_latest = true;
    const Status refused = LayOutRestore(latest);
    EXPECT_EQ(refused.code(), StatusCode::kNotFound) << refused.message();
    EXPECT_NE(refused.message().find(missing), std::string::npos) << refused.message();
    ExpectNothingLaidOut(to_latest);

    RestoreRequest later = h.To(past);
    later.target_time_us = h.after_mark[2];
    const Status hidden = LayOutRestore(later);
    EXPECT_EQ(hidden.code(), StatusCode::kNotFound) << hidden.message();
    EXPECT_NE(hidden.message().find(missing), std::string::npos) << hidden.message();
    ExpectNothingLaidOut(past);

    RestoreRequest beyond = h.To(lsn_past);
    beyond.target_lsn = h.rows_end[2];
    EXPECT_EQ(LayOutRestore(beyond).code(), StatusCode::kNotFound);

    RestoreRequest below = h.To(to_lsn);
    below.target_lsn = h.rows_end[0];
    const Status laid = LayOutRestore(below);
    ASSERT_TRUE(laid.ok()) << laid.message();
    auto restored = Mount(to_lsn.path);
    ASSERT_TRUE(restored.ok()) << restored.status().message();
    CurrentCoreGuard as(0);
    EXPECT_EQ(Ids(*restored.value(), "SELECT id FROM t"), Range(1, 20));
}

// The highest target the refusal of a hole offers is the start of the missing
// segment, and it restores however the one before it was sealed.
TEST(PointInTimeTest, ATargetAtTheStartOfTheMissingSegmentRestores) {
    ArchivedHistory h;
    h.Build();
    if (HasFatalFailure()) return;
    ASSERT_TRUE(fs::remove(h.Archived(1)));
    const wal::Lsn offered = (h.stop_segment + 2) * wal::kDefaultSegmentSize;
    for (const bool marked : {true, false}) {
        SCOPED_TRACE(marked ? "sealed by a PAD" : "sealed by a tail too short for one");
        if (!marked) h.FillToAnUnmarkedSeal(0);
        if (HasFatalFailure()) return;
        TempDir to_latest, target;
        RestoreRequest latest = h.To(to_latest);
        latest.target_latest = true;
        const Status refused = LayOutRestore(latest);
        EXPECT_NE(refused.message().find("at or below " + std::to_string(offered)),
                  std::string::npos)
            << refused.message();
        RestoreRequest request = h.To(target);
        request.target_lsn = offered;
        RestoreLayout layout;
        const Status laid = LayOutRestore(request, &layout);
        EXPECT_TRUE(laid.ok()) << laid.message();
        EXPECT_EQ(layout.last_segment, h.stop_segment + 1);
    }
}

// The same of a time: one a later mark below the hole settles is restored.
TEST(PointInTimeTest, ATimeSettledBelowAHoleInTheArchiveRestores) {
    ArchivedHistory h;
    h.Build();
    if (HasFatalFailure()) return;
    ASSERT_TRUE(fs::remove(h.Archived(2)));
    // A later segment past the hole, so that the third is one.
    fs::copy_file(h.Archived(1), h.Archived(3));
    TempDir target;
    RestoreRequest request = h.To(target);
    request.target_time_us = h.after_mark[0];
    RestoreLayout layout;
    const Status laid = LayOutRestore(request, &layout);
    ASSERT_TRUE(laid.ok()) << laid.message();
    EXPECT_TRUE(layout.time_notice.empty()) << layout.time_notice;
    auto restored = Mount(target.path);
    ASSERT_TRUE(restored.ok()) << restored.status().message();
    CurrentCoreGuard as(0);
    EXPECT_EQ(Ids(*restored.value(), "SELECT id FROM t"), Range(1, 20));
}

// 08-5: a time the archive ends before is restored to the last mark, and the
// layout says so: the time asked, the mark reached, and where the log ends.
TEST(PointInTimeTest, ATimePastTheArchivesEndSaysWhatPointWasReached) {
    ArchivedHistory h;
    h.Build();
    if (HasFatalFailure()) return;
    TempDir target;
    RestoreRequest request = h.To(target);
    request.target_time_us =
        ParseTargetTime("2099-01-02T03:04:05Z").value();
    RestoreLayout layout;
    const Status laid = LayOutRestore(request, &layout);
    ASSERT_TRUE(laid.ok()) << laid.message();
    EXPECT_GT(layout.mark_time_us, h.after_mark[1]);
    EXPECT_LE(layout.mark_time_us, h.after_mark[2]);
    EXPECT_NE(layout.time_notice.find("2099-01-02T03:04:05"), std::string::npos)
        << layout.time_notice;
    EXPECT_NE(layout.time_notice.find("ends before the time asked"), std::string::npos)
        << layout.time_notice;
    EXPECT_NE(layout.time_notice.find("lsn " + std::to_string(layout.cut_lsn)), std::string::npos)
        << layout.time_notice;
    EXPECT_NE(
        layout.time_notice.find("segment " + std::to_string(h.stop_segment + h.kSegments)),
        std::string::npos)
        << layout.time_notice;
}

// 18-2 in an archive: a middle segment that reads as zeroes from a record on
// ended the scan as a log's end does, with the segments after it unread.
TEST(PointInTimeTest, AnArchivedSegmentZeroedInTheMiddleIsRefusedForLatest) {
    ArchivedHistory h;
    h.Build();
    if (HasFatalFailure()) return;
    h.ZeroFrom(0, h.FirstRecord(0, wal::RecordType::kCheckpointEnd, 0));
    TempDir target;
    RestoreRequest request = h.To(target);
    request.target_latest = true;
    const Status refused = LayOutRestore(request);
    EXPECT_EQ(refused.code(), StatusCode::kCorruption) << refused.message();
    EXPECT_NE(refused.message().find("segment " + std::to_string(h.stop_segment + 1)),
              std::string::npos)
        << refused.message();
    ExpectNothingLaidOut(target);
}

// 18-3: the last archived segment. An archive holds sealed segments only, so
// one that ends with no seal is damaged, though its end reads as zeroes.
TEST(PointInTimeTest, TheLastArchivedSegmentZeroedIsRefusedNotRestoredToAnEarlierMark) {
    ArchivedHistory h;
    h.Build();
    if (HasFatalFailure()) return;
    h.ZeroFrom(2, h.FirstRecord(2, wal::RecordType::kCheckpointEnd, 0));
    const std::string damaged = "segment " + std::to_string(h.stop_segment + 3);
    for (const int which : {0, 1, 2}) {
        SCOPED_TRACE(which == 0 ? "a time" : which == 1 ? "latest" : "an lsn past the damage");
        TempDir target;
        RestoreRequest request = h.To(target);
        if (which == 0) request.target_time_us = h.after_mark[2];
        if (which == 1) request.target_latest = true;
        if (which == 2) {
            request.target_lsn = (h.stop_segment + 4) * wal::kDefaultSegmentSize - 8;
        }
        const Status refused = LayOutRestore(request);
        EXPECT_EQ(refused.code(), StatusCode::kCorruption) << refused.message();
        EXPECT_NE(refused.message().find(damaged), std::string::npos) << refused.message();
        ExpectNothingLaidOut(target);
    }
}

// 18-2 at a mount: the log of a crash image damaged in a segment that a later
// one follows. It opened, with every transaction past the damage gone.
TEST(MountLogDamageTest, AnEarlierSegmentDamagedRefusesTheMount) {
    TempDir live, backups, crash;
    wal::Lsn from = 0;
    std::uint64_t volume = 0;
    {
        auto opened = Mount(live.path);
        ASSERT_TRUE(opened.ok()) << opened.status().message();
        Expeditor& db = *opened.value();
        CurrentCoreGuard as(0);
        volume = db.superblock().volume_id();
        Ok(db, "CREATE TABLE t (id int64, v int64)");
        Insert(db, "t", 1, 10);
        CleanCheckpoint(db);
        from = db.wal().durable_lsn();  // past the anchor's durable point
        Insert(db, "t", 11, 20);
        Seal(db, backups.path / "seal");
        Insert(db, "t", 21, 30);
        ASSERT_TRUE(db.Sync().ok());
        ASSERT_EQ(db.wal().durable_lsn() / wal::kDefaultSegmentSize, 1u);
        fs::copy(live.path, crash.path, fs::copy_options::recursive);
    }
    TempDir damaged;
    fs::copy(crash.path, damaged.path, fs::copy_options::recursive);
    {
        // The control: the crash image as it is mounts whole.
        auto whole = Mount(crash.path);
        ASSERT_TRUE(whole.ok()) << whole.status().message();
        CurrentCoreGuard as(0);
        EXPECT_EQ(Ids(*whole.value(), "SELECT id FROM t"), Range(1, 30));
    }
    ASSERT_LT(from, wal::kDefaultSegmentSize);
    wal::Lsn commit = 0;
    {
        auto log = wal::FileLogDevice::OpenReadOnly(volume, (damaged.path / "wal").string(), 0,
                                                    wal::kDefaultSegmentSize, 0);
        ASSERT_TRUE(log.ok()) << log.status().message();
        ASSERT_TRUE(wal::ScanLog(*log.value(), 0, 0, [&](const wal::DecodedRecord& r) {
                        if (commit == 0 && r.header.lsn >= from &&
                            r.type() == wal::RecordType::kTxnCommit) {
                            commit = r.header.lsn;
                        }
                        return Status::OK();
                    }).ok());
    }
    ASSERT_NE(commit, 0u);
    {
        std::fstream f(damaged.path / "wal" / SegmentFileName(0),
                       std::ios::binary | std::ios::in | std::ios::out);
        f.seekp(static_cast<std::streamoff>(commit) + 8);
        f.put('\x7f');
        ASSERT_TRUE(f.good());
    }
    auto refused = Mount(damaged.path);
    if (refused.ok()) {
        CurrentCoreGuard as(0);
        FAIL() << "the damaged log mounted with "
               << Ids(*refused.value(), "SELECT id FROM t").size() << " of 30 rows";
    }
    EXPECT_EQ(refused.status().code(), StatusCode::kCorruption) << refused.status().message();
    EXPECT_NE(refused.status().message().find("segment 0"), std::string::npos)
        << refused.status().message();
}

// ---- AUDIT_001 08-3: a restore cut short ---------------------------------------

// Runs the layout in a child process and kills it as it opens `fifo`, which
// stands for an archived segment: a crash at that point of the layout.
void KillTheLayoutAt(const RestoreRequest& request, const fs::path& fifo) {
    const ::pid_t child = ::fork();
    ASSERT_GE(child, 0);
    if (child == 0) {
        (void)LayOutRestore(request);
        ::_exit(0);
    }
    // A writer opens once the child has the pipe open to read.
    int fd = -1;
    bool ended = false;
    WaitFor([&] {
        fd = ::open(fifo.c_str(), O_WRONLY | O_NONBLOCK | O_CLOEXEC);
        ended = fd < 0 && ::waitpid(child, nullptr, WNOHANG) == child;
        return fd >= 0 || ended;
    });
    if (!ended) {
        ::kill(child, SIGKILL);
        ::waitpid(child, nullptr, 0);
    }
    if (fd >= 0) ::close(fd);
    ASSERT_GE(fd, 0) << "the layout never reached " << fifo;
}

// Cut with two archived segments laid out and the log not yet cut, the layout
// leaves a volume no plain start opens - it opened past the time asked - and
// the same restore run again clears what the first left and completes. What
// is not that restore's is never cleared.
TEST(PointInTimeTest, ARestoreCutShortIsNotOpenedByAPlainStartAndRunsAgain) {
    ArchivedHistory h;
    h.Build();
    if (HasFatalFailure()) return;
    const fs::path held = h.backups.path / "held.log";
    fs::rename(h.Archived(2), held);
    ASSERT_EQ(::mkfifo(h.Archived(2).c_str(), 0600), 0);
    TempDir target;
    RestoreRequest request = h.To(target);
    request.target_time_us = h.after_mark[0];
    KillTheLayoutAt(request, h.Archived(2));
    if (HasFatalFailure()) return;
    fs::remove(h.Archived(2));
    fs::rename(held, h.Archived(2));
    ASSERT_TRUE(fs::exists(target.path / "wal" / SegmentFileName(h.stop_segment + 2)))
        << "the cut is not where the cell puts it";

    {
        auto opened = Mount(target.path);
        if (opened.ok()) {
            CurrentCoreGuard as(0);
            ADD_FAILURE() << "a plain start opened it with "
                          << Ids(*opened.value(), "SELECT id FROM t").size()
                          << " rows; the time asked has 20";
            return;
        }
        EXPECT_NE(opened.status().message().find("restore"), std::string::npos)
            << opened.status().message();
        EXPECT_FALSE(fs::exists(target.path / "kds.db"));
    }

    // Another log directory holding something is not this restore's to clear.
    TempDir other;
    std::ofstream(other.path / SegmentFileName(7)) << "another volume's";
    RestoreRequest elsewhere = request;
    elsewhere.wal_dir = other.path.string();
    EXPECT_EQ(LayOutRestore(elsewhere).code(), StatusCode::kAlreadyExists);
    EXPECT_TRUE(fs::exists(other.path / SegmentFileName(7)));

    const Status again = LayOutRestore(request);
    ASSERT_TRUE(again.ok()) << again.message();
    EXPECT_FALSE(fs::exists(target.path / "kds.db.restoring"));
    for (const auto& entry : fs::directory_iterator(target.path / "wal")) {
        EXPECT_TRUE(StartsWith(entry.path().filename().string(), "wal-0-")) << entry.path();
    }
    auto restored = Mount(target.path);
    ASSERT_TRUE(restored.ok()) << restored.status().message();
    CurrentCoreGuard as(0);
    EXPECT_EQ(Ids(*restored.value(), "SELECT id FROM t"), Range(1, 20));
}

// Cut inside the data file's own copy: no fresh volume is made in its place.
TEST(BaseBackupTest, ARestoreCutInItsDataCopyIsNotStartedAsAFreshVolume) {
    for (const char* left : {"kds.db.restoring.tmp", "kds.db.restoring"}) {
        TempDir target;
        std::ofstream(target.path / left) << "a part of a volume";
        auto opened = Mount(target.path);
        ASSERT_FALSE(opened.ok()) << left;
        EXPECT_NE(opened.status().message().find(left), std::string::npos)
            << opened.status().message();
        EXPECT_FALSE(fs::exists(target.path / "kds.db"));
    }
}

// ---- AUDIT_001 08-2: a snapshot from outside the backup's window ----------------

// A path D backup restored over a snapshot older than its start, newer than
// its stop, and the two a snapshot is taken at. The older one's pages lack
// changes no record of the backup's log holds; the newer one's carry changes
// redo does not undo. `u` shows both: nothing inside the window touches it.
TEST(PageChecksumTest, ASnapshotFromOutsideTheWindowIsRefusedInBothDirections) {
    TempDir live, archive, backups, snapshots;
    const fs::path dir = backups.path / "d";
    const fs::path old = snapshots.path / "old.db", at_start = snapshots.path / "start.db",
                   inside = snapshots.path / "inside.db", late = snapshots.path / "late.db";
    wal::Lsn past_late = 0;
    {
        auto opened = Mount(live.path, archive.path);
        ASSERT_TRUE(opened.ok()) << opened.status().message();
        Expeditor& db = *opened.value();
        CurrentCoreGuard as(0);
        Ok(db, "CREATE TABLE t (id int64, v int64)");
        Ok(db, "CREATE TABLE u (id int64, v int64)");
        Insert(db, "t", 1, 20);
        Insert(db, "u", 1, 5);
        CleanCheckpoint(db);
        fs::copy_file(live.path / "kds.db", old);
        Insert(db, "t", 21, 40);
        Insert(db, "u", 6, 10);
        CleanCheckpoint(db);
        // Before START, over the same redo start: recovery from that start
        // replays all it lacks, so it is a snapshot the backup restores.
        fs::copy_file(live.path / "kds.db", at_start);
        ASSERT_TRUE(StartsWith(Reply(db, "BACKUP START 'd'"), "OK "));
        Insert(db, "t", 41, 50);
        ASSERT_TRUE(db.store().Sync().ok());
        fs::copy_file(live.path / "kds.db", inside);
        ASSERT_TRUE(StartsWith(Reply(db, "BACKUP STOP TO '" + dir.string() + "'"), "OK "));
        db.backup().WaitIdle();
        Insert(db, "u", 11, 15);
        ASSERT_TRUE(db.store().Sync().ok());
        fs::copy_file(live.path / "kds.db", late);
        ASSERT_TRUE(db.Sync().ok());
        past_late = db.wal().durable_lsn();
        Insert(db, "t", 61, 61);
        SealAndArchive(db, backups.path / "seal");
    }
    const auto restore = [&](const fs::path& snapshot, const TempDir& target, wal::Lsn lsn) {
        RestoreRequest r{dir.string(), (target.path / "kds.db").string(),
                         (target.path / "wal").string(), snapshot.string()};
        r.archive_dir = archive.path.string();
        r.target_lsn = lsn;
        return LayOutRestore(r);
    };
    const auto expect_rows = [](const TempDir& target, std::uint64_t last_u) {
        auto restored = Mount(target.path);
        ASSERT_TRUE(restored.ok()) << restored.status().message();
        CurrentCoreGuard as(0);
        EXPECT_EQ(Ids(*restored.value(), "SELECT id FROM t"), Range(1, 50));
        EXPECT_EQ(Ids(*restored.value(), "SELECT id FROM u"), Range(1, last_u));
    };
    for (const bool older : {true, false}) {
        SCOPED_TRACE(older ? "older than the start" : "newer than the stop");
        const fs::path& snapshot = older ? old : late;
        TempDir target;
        const Status s = restore(snapshot, target, 0);
        EXPECT_EQ(s.code(), StatusCode::kInvalidArgument) << s.message();
        EXPECT_NE(s.message().find(older ? "taken before" : "taken after"), std::string::npos)
            << s.message();
        EXPECT_NE(s.message().find(snapshot.string()), std::string::npos) << s.message();
        if (s.ok()) {
            expect_rows(target, 10);  // what the accepted snapshot serves
        } else {
            ExpectNothingLaidOut(target);
        }
    }
    for (const fs::path& good : {at_start, inside}) {
        SCOPED_TRACE(good);
        TempDir target;
        const Status s = restore(good, target, 0);
        ASSERT_TRUE(s.ok()) << s.message();
        expect_rows(target, 10);
    }
    // The newer one is inside the history a target past it replays.
    TempDir target;
    const Status s = restore(late, target, past_late);
    ASSERT_TRUE(s.ok()) << s.message();
    expect_rows(target, 15);
}

}  // namespace
}  // namespace kds::server
