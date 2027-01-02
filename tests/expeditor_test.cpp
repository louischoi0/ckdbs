#include "kds/base/contention.hpp"
#include "kds/server/expeditor.hpp"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <thread>
#include <vector>

#include <gtest/gtest.h>

#include "kds/storage/memory_page_device.hpp"

#include "kds/bootstrap/bootstrap.hpp"
#include "kds/catalog/oid.hpp"
#include "kds/catalog/rows.hpp"
#include "kds/catalog/well_known.hpp"
#include "kds/parser/fingerprint.hpp"
#include "kds/server/superblock.hpp"
#include "kds/storage/device_page_store.hpp"
#include "kds/storage/file_page_device.hpp"
#include "kds/storage/heap/heap_chain.hpp"
#include "kds/server/load_placer.hpp"
#include "kds/server/transaction_placement.hpp"
#include "kds/txn/instance_visibility.hpp"
#include "kds/wire/error_registry.hpp"
#include "kds/wire/kwp.hpp"
#include "kds/wire/kwp_types.hpp"
#include "kds/wire/row_codec.hpp"
#include "view_text.hpp"
#include "pattern_rows.hpp"
#include "reclaim_census.hpp"

// **The multi-core assembly, run rather than modelled** (AM-S0(a)).
//
// Every other server-level test hand-builds the shape `Expeditor::Serve`
// uses: a scheduler here, a ring there, a `CoreRuntime` opened with a config
// the test filled in itself. Those approximations can agree with each other
// while all of them disagree with the real thing, and until this file
// nothing in the tree constructed an `Expeditor` at all - production's
// `src/server/main.cpp` was the only caller of `Open`, and `Serve` blocked
// for the life of the process, so there was no moment at which a test could
// look at an assembled instance. `Start()` / `RunUntilStopped()` is that
// moment (`expeditor.hpp`), and this is what it is for.
//
// **What the gap cost is on the record.** M0's cutover shipped three defects
// on the default multi-core path, every one found by review rather than by a
// test (`instructions/v3.0.0/workorder-al-m0-single-wal.md` AL-7c). Two of
// them are reproduced here, each verified by reverting its fix:
//
//   - **the null `log_device_`**: a peer dereferenced it when resuming
//     assertions, and the cutover made it null on the attached branch. A
//     `cores > 1` volume holding one assertion segfaults at mount,
//     deterministically. `APeerThatOwnsAnAssertionMountsAndComesUpEnforcingIt`
//     dumps core with the fix reverted; the other three cells pass, because
//     the resume short-circuits on an *empty* assertion list, which is
//     exactly why nothing caught it.
//   - **`cores = 1` arming the stream latch**: the volume's topology is
//     true of every database this build creates, so arming on it alone put
//     a mutex on every logged page mutation for a section no second thread
//     can reach. The core count is the whole predicate since AM-S4(d).
//     `AtOneCoreTheStreamsLatchIsNeverArmed` fails with the fix reverted,
//     naming what it costs.
//
// **The third is not reproduced here**: the assertion scan's floor, which
// stays green in every cell with its fix reverted. A cleanly stopped
// instance cannot reach the state that exposes it, and an `Expeditor` cell
// is the wrong shape for the state that can - `docs/inflight/known-gaps.md`
// carries the argument and names the harness that would.

namespace kds::server {
namespace {

// `Start()`'s status, printed when it fails (AZ-S4): a bare `.ok()` lost the
// cause of a one-off failure under `-j8` (`known-gaps.md`, Testing).
::testing::AssertionResult Started(const Status& s) {
    if (s.ok()) return ::testing::AssertionSuccess();
    return ::testing::AssertionFailure() << "Start() failed: code " << static_cast<int>(s.code())
                                         << ": " << s.message();
}

// **Two free ports, held open together.** Hard-coding them races every other
// cell in a `ctest -j8` run and every other instance on the box (`kds_server`
// has been seen holding 15432 for hours). Taken as a pair rather than one at
// a time because the kernel may reissue an ephemeral port the moment it is
// closed, and two calls would then hand the same number to the main port and
// the debug one - a bind failure inside `Start()` that has nothing to say
// about the engine.
//
// The window between closing these and `Start()` binding them stays open and
// is not worth closing: at one core nothing passes `SO_REUSEPORT`, so losing
// that race is a clean `EADDRINUSE` out of `Start()` rather than a wrong
// answer. Above one core the default port is bound with it (AT-S8), and a
// clash with another such listener of the same user binds rather than
// failing.
struct FreePorts {
    std::uint16_t first = 0;
    std::uint16_t second = 0;
};

FreePorts TwoFreeLoopbackPorts() {
    FreePorts ports;
    int fds[2] = {-1, -1};
    std::uint16_t* out[2] = {&ports.first, &ports.second};
    for (int i = 0; i < 2; ++i) {
        fds[i] = ::socket(AF_INET, SOCK_STREAM, 0);
        if (fds[i] < 0) break;
        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        addr.sin_port = 0;
        if (::bind(fds[i], reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0) break;
        socklen_t len = sizeof(addr);
        if (::getsockname(fds[i], reinterpret_cast<sockaddr*>(&addr), &len) != 0) break;
        *out[i] = ntohs(addr.sin_port);
    }
    for (const int fd : fds) {
        if (fd >= 0) ::close(fd);
    }
    return ports;
}

// One attempt per socket: after a refused `connect()` the socket's state is
// unspecified, so retrying on the same fd is a Linux-only accident rather
// than a technique. The port is already bound and listening when this runs
// (`Start()` did that), so the backlog accepts whether or not core 0's
// reactor has been entered - which is why one attempt is enough and the
// caller connects *before* it spawns the reactor thread.
int ConnectToLoopback(std::uint16_t port) {
    const int fd = ::socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return -1;
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = htons(port);
    if (::connect(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == 0) return fd;
    ::close(fd);
    return -1;
}

std::string SendLine(int fd, const std::string& line) {
    const std::string out = line + "\n";
    if (::write(fd, out.data(), out.size()) < 0) return "ERR write failed";
    std::string response;
    char buf[512];
    while (response.find('\n') == std::string::npos) {
        const ssize_t n = ::read(fd, buf, sizeof(buf));
        if (n <= 0) break;
        response.append(buf, static_cast<std::size_t>(n));
    }
    if (!response.empty() && response.back() == '\n') response.pop_back();
    return response;
}

class ExpeditorTest : public ::testing::Test {
protected:
    void SetUp() override {
        dir_ = std::filesystem::temp_directory_path() /
               ("kds_expeditor_" + std::to_string(::getpid()) + "_" + std::to_string(counter_++));
        std::filesystem::create_directories(dir_);
    }

    void TearDown() override {
        std::error_code ec;
        std::filesystem::remove_all(dir_, ec);
    }

    // The config production builds from a file, with the two things a test
    // must control: a data file of its own and a port nobody else holds.
    // The cadences are left at their defaults - a test that turned the
    // checkpoint and drain timers off would be asserting about an instance
    // no operator runs.
    Expeditor::Config ConfigAt(std::uint32_t cores) {
        Expeditor::Config config;
        config.data_file = (dir_ / "kds.db").string();
        config.wal_dir = (dir_ / "wal").string();
        config.log_file = {};  // no log file: the suite's output is the test's
        config.buffer_pool_frames = 4096;  // required (BE-R3)
        config.cores = cores;
        const FreePorts ports = TwoFreeLoopbackPorts();
        // Checked, because `debug_text_port = 0` means *no text listener*
        // rather than an error - a cell would then fail on a connect that
        // could never succeed, saying nothing about what it tests.
        EXPECT_NE(ports.first, 0);
        EXPECT_NE(ports.second, 0);
        config.port = ports.first;
        // The newline surface, because `STOP` is reachable only there
        // (`protocol.md` §12) and `STOP` is how this test stops an instance
        // the way an operator does rather than by tearing one down.
        config.debug_text_port = ports.second;
        return config;
    }

    std::filesystem::path dir_;
    static inline int counter_ = 0;
};

// Runs an instance to completion on a thread and hands the caller the text
// port while it serves: `Start()` first, so the caller may look at the
// assembled instance *before* core 0's reactor is entered, then
// `RunUntilStopped()` until a `STOP` arrives.
class RunningInstance {
public:
    RunningInstance(Expeditor& db, std::uint16_t text_port) : db_(db), text_port_(text_port) {}

    // The safety net for a cell that asserts its way out before stopping:
    // an unjoined reactor thread would outlive the `Expeditor` it holds.
    // The status is dropped here on purpose - a cell that cares asserts on
    // `Stop()`'s own return.
    ~RunningInstance() { (void)Stop(); }

    // The reactor, on its own thread. Called after the caller has finished
    // asserting on what `Start()` produced.
    //
    // **The client connects first, and the thread is spawned only if it
    // did.** The other order hangs the suite instead of failing a cell: a
    // connect that never succeeds leaves a reactor nothing will ever send
    // `STOP` to, and the join below then waits forever - with the cell's own
    // `ASSERT` never reached to say why. Connecting first is also simply
    // correct, because `Start()` has already bound and listened, so the
    // backlog accepts before core 0's reactor is entered.
    bool Run() {
        client_ = ConnectToLoopback(text_port_);
        if (client_ < 0) return false;
        thread_ = std::thread([this] { status_ = db_.RunUntilStopped(); });
        return true;
    }

    int client() const noexcept { return client_; }

    Status Stop() {
        if (!thread_.joinable()) return status_;
        if (client_ >= 0) {
            (void)SendLine(client_, "STOP");
            ::close(client_);
            client_ = -1;
        }
        thread_.join();
        return status_;
    }

private:
    Expeditor& db_;
    std::uint16_t text_port_;
    std::thread thread_;
    int client_ = -1;
    Status status_ = Status::OK();
};

std::string FileBytes(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

// `bytes` over the file's page `page`.
void PutPage(const std::string& path, PageId page, const std::string& bytes) {
    std::fstream f(path, std::ios::binary | std::ios::in | std::ios::out);
    f.seekp(static_cast<std::streamoff>(page) * static_cast<std::streamoff>(kPageSize));
    f.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    ASSERT_TRUE(f.good()) << path;
}

// AUDIT_001 16-1, `[quiet-wrong]`: a free map that reads back zero says "no
// page is allocated", which a start took for a first start - and wrote a new
// catalog over the volume.
TEST_F(ExpeditorTest, AVolumeWhoseFreeMapReadsZeroIsRefusedAndNotRebuilt) {
    const Expeditor::Config config = ConfigAt(1);
    const std::string zeros(kPageSize, '\0');
    for (const bool user_rows : {true, false}) {
        SCOPED_TRACE(user_rows ? "a table with a row" : "the catalog alone");
        std::filesystem::remove_all(dir_);
        std::filesystem::create_directories(dir_);
        {
            auto opened = Expeditor::Open(config, /*now_unix_seconds=*/1000);
            ASSERT_TRUE(opened.ok()) << opened.status().message();
            if (user_rows) {
                CommandDispatcher& d = opened.value()->dispatcher();
                ASSERT_EQ(d.Dispatch("CREATE TABLE t (id int64, v int64)").response.substr(0, 7),
                          "CREATED");
                ASSERT_EQ(d.Dispatch("INSERT INTO t VALUES (7)").response.substr(0, 8),
                          "INSERTED");
            }
            reclaim_census::CleanShutdownCheckpoint(*opened.value());
        }
        const std::string whole = FileBytes(config.data_file);
        const std::string map = whole.substr(storage::kFreeMapPageId * kPageSize, kPageSize);
        ASSERT_NE(map, zeros);
        PutPage(config.data_file, storage::kFreeMapPageId, zeros);
        const std::string damaged = FileBytes(config.data_file);

        {
            auto refused = Expeditor::Open(config, /*now_unix_seconds=*/2000);
            EXPECT_FALSE(refused.ok()) << "a new database was made over the volume";
            if (!refused.ok()) {
                EXPECT_EQ(refused.status().code(), StatusCode::kCorruption);
                EXPECT_NE(refused.status().message().find("page 1"), std::string::npos)
                    << refused.status().message();
            }
        }
        EXPECT_TRUE(FileBytes(config.data_file) == damaged) << "the refused start wrote";

        // Page 0 lost as well: what is left to read is the rows' own pages.
        if (user_rows) {
            PutPage(config.data_file, kSuperBlockPageId, zeros);
            EXPECT_EQ(Expeditor::Open(config, /*now_unix_seconds=*/2000).status().code(),
                      StatusCode::kCorruption);
            PutPage(config.data_file, kSuperBlockPageId,
                    whole.substr(kSuperBlockPageId * kPageSize, kPageSize));
        }

        // The file cut off after page 0: no page 1 to read at all.
        std::filesystem::resize_file(config.data_file, kPageSize);
        EXPECT_EQ(Expeditor::Open(config, /*now_unix_seconds=*/2000).status().code(),
                  StatusCode::kCorruption);
        EXPECT_TRUE(FileBytes(config.data_file) == whole.substr(0, kPageSize))
            << "the refused start wrote";
        std::ofstream(config.data_file, std::ios::binary | std::ios::trunc) << damaged;

        // The map put back, the volume is whole.
        PutPage(config.data_file, storage::kFreeMapPageId, map);
        auto again = Expeditor::Open(config, /*now_unix_seconds=*/3000);
        ASSERT_TRUE(again.ok()) << again.status().message();
        if (user_rows) {
            EXPECT_EQ(again.value()->dispatcher().Dispatch("SELECT v FROM t").response, "v\\n7");
        }
    }
}

// The case the reading exists for (`page.md` §10): a first start that ended
// before its one sync leaves any part of the bootstrap's pages, and no log.
TEST_F(ExpeditorTest, AFirstStartCutBeforeItsFreeMapLandedStartsAgain) {
    const Expeditor::Config config = ConfigAt(1);
    {
        auto device = storage::FilePageDevice::Open(config.data_file);
        ASSERT_TRUE(device.ok()) << device.status().message();
        auto store = storage::DevicePageStore::Open(
            *device.value(), storage::FrameCapacity{4096}, kFirstUserPageId);
        ASSERT_TRUE(store.ok()) << store.status().message();
        ASSERT_TRUE(bootstrap::BootstrapDatabase(*store.value(), 1000).ok());
        ASSERT_TRUE(store.value()->Sync().ok());
    }
    PutPage(config.data_file, storage::kFreeMapPageId, std::string(kPageSize, '\0'));
    auto opened = Expeditor::Open(config, /*now_unix_seconds=*/2000);
    ASSERT_TRUE(opened.ok()) << opened.status().message();
    CommandDispatcher& d = opened.value()->dispatcher();
    EXPECT_EQ(d.Dispatch("CREATE TABLE t (id int64, v int64)").response.substr(0, 7), "CREATED");
    EXPECT_EQ(d.Dispatch("INSERT INTO t VALUES (7)").response.substr(0, 8), "INSERTED");
}

TEST_F(ExpeditorTest, TwoCoresComeUpOnOneLogAndEachHoldsTheVolumesOwnImage) {
    // The assembly, asserted at the one moment it is whole and still: every
    // core built, the peer's thread running, the ports bound, and core 0's
    // reactor not yet entered.
    Expeditor::Config config = ConfigAt(/*cores=*/2);
    auto opened = Expeditor::Open(config, /*now_unix_seconds=*/1000);
    ASSERT_TRUE(opened.ok()) << opened.status().message();
    Expeditor& db = *opened.value();

    ASSERT_TRUE(db.cores().empty()) << "no core is built until Start()";
    ASSERT_TRUE(Started(db.Start()));

    // **One peer, and core 0 is not in the list**: core 0's runtime is the
    // `Expeditor` itself, which is why `cores()` is one short of `cores`.
    ASSERT_EQ(db.cores().size(), 1u);
    CoreRuntime& peer = *db.cores().front();
    EXPECT_EQ(peer.core_id(), 1u);

    // **The log.** One stream for the instance (AR0 M0): the peer attached
    // to core 0's rather than opening a `wal-1-*` of its own, and the object
    // it holds is the same object.
    EXPECT_TRUE(peer.wal().attached()) << "the peer opened a stream of its own";
    EXPECT_EQ(peer.wal().stream(), db.wal().stream());
    EXPECT_EQ(peer.wal().writer(), db.wal().writer());
    // And the latch is armed, because this volume has a second thread that
    // can reach the stream. `AtOneCoreTheStreamsLatchIsNeverArmed` is the
    // other half.
    EXPECT_TRUE(db.wal().stream()->shared());
    // **The page latch arms on the same count** (AM-S1): core 0's store and
    // the peer's, each from the superblock's `core_count`, each naming its
    // own core in the word. `AtOneCoreThePageLatchIsNeverArmed` is the
    // other half.
    EXPECT_TRUE(db.store().latch_armed()) << "core 0's store did not arm its page latch";
    EXPECT_TRUE(peer.store().latch_armed()) << "the peer's store did not arm its page latch";

    // **EV3's floor, installed or not** (AM-S2). Everything below
    // `kFirstUserPageId` is a fixed system structure and is never an
    // eviction candidate - a protection every *peer* got from the call that
    // installed its lease, and core 0 got nowhere, so it depended on
    // whether a lease was installed. Asserted here because its absence changes no
    // result: the catalog pages would simply be re-read after a sweep
    // reclaimed them, which is slower and never wrong.
    EXPECT_EQ(db.store().first_evictable_page_id(), kFirstUserPageId)
        << "core 0's store came up without the resident-by-class floor";

    // **One buffer pool for the instance** (AM-S2 step 3), which is the
    // stage's own definition of done: a page faulted on core 1 is served
    // from the frame core 0 loaded.
    //
    // **This one line is the whole claim, and two that stood beside it were
    // not.** A first version also compared `frame_budget()` and watched
    // `resident_pages()` across a peer dispatch; the review measured both as
    // vacuous - the budgets are equal under either arrangement, and the
    // count was core 0's own on both sides of a *peer* read, which two
    // tables do not move either. Naming the same object is not a weaker
    // statement than a behavioural one here, it is the same statement
    // earlier: one object is one frame table, and there is no second table
    // for a page to be missing from.
    EXPECT_EQ(&peer.store(), &db.store())
        << "the peer opened a frame table of its own over the shared device";

    // **The wake wiring, which fails silently or not at all** (AU-S1b).
    // `Kick` returns without a sound for a core outside the table, so a
    // table built smaller than the instance would disable every wake to the
    // high cores and change no result - every destination would wait out its
    // 10 ms block. This is the only place in the tree that would notice. It
    // compared against the ring transport's core count until AT-S10d retired
    // the transport.
    ASSERT_NE(db.wakers(), nullptr) << "a two-core instance built no waker table";
    EXPECT_EQ(db.wakers()->core_count(), config.cores)
        << "the waker table is not sized for every core the instance runs";
    // **And the lock table kicks through the same registry** (AO-S5,
    // AU-S2) - the third object with the same silent failure: a table
    // handed no registry flips a waiter's slot and kicks nobody, and the
    // waiter's reactor sleeps out its block. The same statement one level
    // down: the peer's manager releases into *this* table, or a decide on
    // core 1 wakes a waiter core 0 queued in some other one.
    ASSERT_NE(db.locks(), nullptr) << "a two-core instance built no lock table";
    EXPECT_EQ(db.locks()->wake_registry(), db.wakers())
        << "the lock table kicks through a registry that is not this instance's";
    EXPECT_EQ(db.locks()->partition_count(), 64u)
        << "the lock table's partition count is fixed at every core count (BP-S6)";
    // **And every dispatcher records its edges in it** (AO-S4b): a
    // dispatcher handed no table keeps the narrow admission and records
    // no edge, and a cross-core cycle through it is one the detector never
    // sees - ended by the fault net, eleven seconds later.
    EXPECT_EQ(db.dispatcher().locks(), db.locks())
        << "core 0's dispatcher records its edges in some other table, or none";
    EXPECT_EQ(peer.dispatcher().locks(), db.locks())
        << "the peer's dispatcher records its edges in some other table, or none";

    // **The recovery report.** A fresh volume's log holds nothing, and under
    // one stream a peer runs no pass of its own in any case - core 0's is
    // the instance's. Both readings are "nothing was replayed here", and the
    // marker is what says which: a core that ran its own pass does not carry
    // it. The report is read here because `Open` fills it before any worker
    // exists and nothing writes it again; the marker, like everything else
    // the peer answers, is asked of the peer (`APeerAnswersWithTheVolumesOwnImage`).
    EXPECT_EQ(peer.recovery().records, 0u);
    EXPECT_EQ(peer.recovery().redo_applied, 0u);

    // **Core 0's own `SHOW META` carries the scheduler block**, which is
    // the borrow this file nearly lost. `set_scheduler` installs it
    // and the reactor-borrow guard withdraws it; a guard built as a
    // temporary - the shape `optional::emplace(T{...})` produces for an
    // aggregate with a destructor - copies in and then destroys the
    // temporary at the semicolon, withdrawing what the line above had just
    // installed. The block then goes missing for the life of every
    // instance, with no error anywhere, which is why it is asserted here
    // rather than trusted: `sched.md` §4 is one of the three blocks
    // `SHOW META` is required to carry.
    const std::string core0_meta = db.dispatcher().Dispatch("SHOW META").response;
    EXPECT_NE(testing_view::MetaField(core0_meta, "sched_iterations"), std::nullopt) << core0_meta;
    EXPECT_NE(testing_view::MetaField(core0_meta, "sched_foreground_polls"), std::nullopt) << core0_meta;
    EXPECT_EQ(testing_view::MetaField(core0_meta, "core"), "0") << core0_meta;

    // **And the WAL writer kicks through it** (BA-R4 part 1): a parked
    // `group` committer's core is woken when the watermark passes it.
    EXPECT_TRUE(db.wal().KicksDurableWaiters())
        << "a two-core instance's WAL writer kicks no parked committer";

    // And then it serves, and stops the way an operator stops it.
    RunningInstance running(db, config.debug_text_port);
    ASSERT_TRUE(running.Run()) << "the debug text port never accepted";
    EXPECT_EQ(SendLine(running.client(), "PING"), "PONG");
    EXPECT_TRUE(running.Stop().ok());
    // The shutdown tail cleared them, so a caller that asks afterwards sees
    // an instance with no cores rather than dangling ones.
    EXPECT_TRUE(db.cores().empty());
    // **And the writer stopped kicking before they went** (`sched.md` §5):
    // red if the tail drops `StopKicking`. It pins the call, not its place -
    // a call moved below `cores_.clear()` passes here, and only a sanitizer
    // that hits the one-kick window would show it.
    EXPECT_FALSE(db.wal().KicksDurableWaiters())
        << "the shutdown tail left the WAL writer kicking through the waker table";
}

// **FA-S4: what a one-core instance wires for its commits.** Until FA-S4 a
// one-core instance gave its WAL writer no wake registry, so the drain made
// every `group` batch's sync itself, on the reactor, however long the device
// took. It now gives the writer the one-entry table the page reader uses,
// keeps a `group` batch's sync while the device is fast and hands a run of
// them over once one was slow (`GroupSyncPolicyTest` pins that rule), and
// keeps a `strict` commit on its statement's stack
// (`WalManager::KeepStrictCommitsInline`). Pinned here: the registry set and
// quiesced, no `strict` deferral, a `group` batch synced inline before
// anything has been slow, and a `strict` commit synced inline.
TEST_F(ExpeditorTest, AOneCoreInstanceWiresItsWriterAndKeepsItsCommitSyncsInlineWhileFast) {
    Expeditor::Config config = ConfigAt(1);
    auto opened = Expeditor::Open(config, /*now_unix_seconds=*/1000);
    ASSERT_TRUE(opened.ok()) << opened.status().message();
    Expeditor& db = *opened.value();
    EXPECT_FALSE(db.wal().KicksDurableWaiters()) << "the registry was set before Start";
    ASSERT_TRUE(db.Start().ok());
    EXPECT_TRUE(db.wal().KicksDurableWaiters())
        << "a one-core instance's WAL writer kicks no parked committer";
    EXPECT_FALSE(db.wal().DefersStrictCommits())
        << "a one-core instance defers its strict commits";

    RunningInstance running(db, config.debug_text_port);
    ASSERT_TRUE(running.Run()) << "the debug text port never accepted";
    const int c = running.client();
    // The DDL first: its commit syncs on its statement's stack at any
    // durability, and is not what is counted below.
    ASSERT_NE(SendLine(c, "CREATE TABLE fa (id int64, v int64)").rfind("ERR", 0), 0u);

    const auto syncs = [&](const char* field) -> std::uint64_t {
        const auto text = testing_view::MetaField(SendLine(c, "SHOW META"), field);
        EXPECT_TRUE(text.has_value()) << field;
        return text.has_value() ? std::stoull(*text) : 0;
    };

    ASSERT_EQ(SendLine(c, "SET DURABILITY GROUP"), "SET durability=group");
    const std::uint64_t inline_before = syncs("contention_syncs_inline");
    const std::uint64_t writer_before = syncs("contention_syncs_writer");
    for (int i = 1; i <= 3; ++i) {
        // Answered: the drain made the sync and said so to its hook, or the
        // writer made it and kicked this core.
        ASSERT_EQ(SendLine(c, "INSERT INTO fa VALUES (" + std::to_string(i) + ", 1)")
                      .rfind("INSERTED", 0),
                  0u);
    }
    // **The first batch is the drain's own**: nothing has been slow yet,
    // whatever the device, so a one-core instance that syncs none of three
    // batches inline never asked for the policy
    // (`WalManager::SyncGroupInlineWhileFast`). Whose the later ones are is
    // the device's speed.
    EXPECT_GE(syncs("contention_syncs_inline"), inline_before + 1)
        << "a one-core instance's first group batch was not synced by its drain";
    EXPECT_GE(syncs("contention_syncs_inline") + syncs("contention_syncs_writer"),
              inline_before + writer_before + 1);

    ASSERT_EQ(SendLine(c, "SET DURABILITY STRICT"), "SET durability=strict");
    const std::uint64_t strict_before = syncs("contention_syncs_inline");
    ASSERT_EQ(SendLine(c, "INSERT INTO fa VALUES (4, 1)").rfind("INSERTED", 0), 0u);
    EXPECT_EQ(syncs("contention_syncs_inline"), strict_before + 1)
        << "a one-core strict commit did not sync on its statement's stack";

    EXPECT_TRUE(running.Stop().ok());
    // **And the writer stopped kicking before the reactor and the table
    // went**, as above one core: red if the tail's `StopKicking` is made
    // conditional on the multi-core registry.
    EXPECT_FALSE(db.wal().KicksDurableWaiters())
        << "the shutdown tail left the WAL writer kicking through the one-core table";
}

// **GE-S1: a served instance's data syncer stamps its syncs on the log's
// span clock** (`wal/commit_span_log.hpp`). Red if `Start` no longer gives
// the syncer the log: the simulator's and a tool's never do, so no other
// cell reads a `data_sync` above 0.
TEST_F(ExpeditorTest, AServedInstancesDataFileSyncsAreOnTheLogsSpanClock) {
    Expeditor::Config config = ConfigAt(1);
    auto opened = Expeditor::Open(config, /*now_unix_seconds=*/1000);
    ASSERT_TRUE(opened.ok()) << opened.status().message();
    Expeditor& db = *opened.value();
    ASSERT_TRUE(db.Start().ok());
    RunningInstance running(db, config.debug_text_port);
    ASSERT_TRUE(running.Run()) << "the debug text port never accepted";
    const int c = running.client();

    const auto data_syncs = [&]() -> std::int64_t {
        const std::string reply =
            SendLine(c, "SELECT count FROM sys.commit_wait_spans WHERE span = 'data_sync'");
        const testing_view::ViewText view = testing_view::ReadViewText(reply);
        EXPECT_EQ(view.rows.size(), 1u) << reply;
        return view.rows.size() == 1 ? std::stoll(view.rows[0][0]) : -1;
    };
    const std::int64_t before = data_syncs();
    ASSERT_GE(before, 0);
    const std::string synced = SendLine(c, "SYNC");
    ASSERT_NE(synced.rfind("ERR", 0), 0u) << synced;
    EXPECT_GE(data_syncs(), before + 1) << "a SYNC's data-file sync was stamped nowhere";

    EXPECT_TRUE(running.Stop().ok());
}

// **FA-S4: a `BEGIN` that drains its window persists nothing.** Until FA-S4
// every 4,096th transaction of a core carved a block - a superblock write
// and a data-file sync on that `BEGIN`'s own path wherever the early
// carve's sync had not landed yet. A served instance's windows are now cut
// from a lead whose ceiling core 0's tick keeps durable ahead of them
// (`txn/trx_id.hpp`).
TEST_F(ExpeditorTest, ABeginThatDrainsItsWindowPersistsNothing) {
    Expeditor::Config config = ConfigAt(1);
    auto opened = Expeditor::Open(config, /*now_unix_seconds=*/1000);
    ASSERT_TRUE(opened.ok()) << opened.status().message();
    Expeditor& db = *opened.value();
    ASSERT_TRUE(db.Start().ok());
    RunningInstance running(db, config.debug_text_port);
    ASSERT_TRUE(running.Run()) << "the debug text port never accepted";
    const int c = running.client();
    ASSERT_NE(SendLine(c, "CREATE TABLE fa (id int64, v int64)").rfind("ERR", 0), 0u);
    ASSERT_EQ(SendLine(c, "SET DURABILITY RELAXED"), "SET durability=relaxed");
    // Two windows and a little: every autocommit statement takes one id.
    constexpr int kStatements = 2 * 4096 + 64;
    for (int i = 1; i <= kStatements; ++i) {
        ASSERT_EQ(SendLine(c, "INSERT INTO fa VALUES (" + std::to_string(i) + ", 1)")
                      .rfind("INSERTED", 0),
                  0u)
            << i;
    }
    EXPECT_TRUE(running.Stop().ok());

    // Read with the reactor joined.
    const txn::TrxIdLead& lead = db.trx_id_lead();
    EXPECT_GE(lead.taken, 3u * txn::kTrxIdBlockSize) << "three windows were not cut from the lead";
    // Whose the first raise was is a race this cell does not pin: the
    // tick's, or the instance's first id where that came before the first
    // tick. What it pins is that the second and third windows cost none.
    EXPECT_GE(lead.raises_ahead + lead.raises_inline, 1u) << "no ceiling was ever raised";
    EXPECT_LE(lead.raises_inline, 1u)
        << "a BEGIN that drained its window persisted the ceiling on its own path";
    EXPECT_EQ(lead.stretch, 1u);
}

// BP-S4 (BP-H11): core 0's `system` tick runs the delete-mark purge, so a
// drop's marks are retired on a serving instance with no further DDL.
TEST_F(ExpeditorTest, TheTickRetiresADropsMarksWithNoFurtherDdl) {
    Expeditor::Config config = ConfigAt(1);
    auto opened = Expeditor::Open(config, /*now_unix_seconds=*/1000);
    ASSERT_TRUE(opened.ok()) << opened.status().message();
    Expeditor& db = *opened.value();
    ASSERT_TRUE(db.Start().ok());
    RunningInstance running(db, config.debug_text_port);
    ASSERT_TRUE(running.Run()) << "the debug text port never accepted";
    const int c = running.client();
    ASSERT_NE(SendLine(c, "CREATE TABLE gone (id int64, v int64)").rfind("ERR", 0), 0u);
    ASSERT_NE(SendLine(c, "DROP TABLE gone").rfind("ERR", 0), 0u);

    std::uint64_t purged = 0;
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    while (purged == 0 && std::chrono::steady_clock::now() < deadline) {
        const auto field = testing_view::MetaField(SendLine(c, "SHOW META"), "catalog_marks_purged");
        if (field.has_value()) purged = std::stoull(*field);
        if (purged == 0) std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    EXPECT_GE(purged, 1u) << "no tick retired the drop's marks within 5 s";
    EXPECT_TRUE(running.Stop().ok());
}

// VHEAP-AA-001: core 0's tick releases the value an `UPDATE` replaced, both
// reactors publishing their own words, one of them idle.
TEST_F(ExpeditorTest, TheTickReleasesASupersededValueWithAnIdlePeer) {
    Expeditor::Config config = ConfigAt(2);
    auto opened = Expeditor::Open(config, /*now_unix_seconds=*/1000);
    ASSERT_TRUE(opened.ok()) << opened.status().message();
    Expeditor& db = *opened.value();
    ASSERT_TRUE(db.Start().ok());
    RunningInstance running(db, config.debug_text_port);
    ASSERT_TRUE(running.Run()) << "the debug text port never accepted";
    const int c = running.client();
    const std::string text(100, 'x');
    ASSERT_NE(SendLine(c, "CREATE TABLE t (id int64, s varchar(16)) BTREE").rfind("ERR", 0), 0u);
    ASSERT_NE(SendLine(c, "INSERT INTO t VALUES (1, '" + text + "')").rfind("ERR", 0), 0u);
    ASSERT_NE(SendLine(c, "UPDATE t SET s = 'in' WHERE id = 1").rfind("ERR", 0), 0u);

    std::uint64_t released = 0;
    const auto began = std::chrono::steady_clock::now();
    while (released == 0 && std::chrono::steady_clock::now() < began + std::chrono::seconds(5)) {
        const auto field = testing_view::MetaField(SendLine(c, "SHOW META"), "owed_values_released");
        if (field.has_value()) released = std::stoull(*field);
        if (released == 0) std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    EXPECT_EQ(released, 1u) << "no tick released the value within 5 s";
    ::testing::Test::RecordProperty(
        "release_ms", static_cast<int>(std::chrono::duration_cast<std::chrono::milliseconds>(
                                           std::chrono::steady_clock::now() - began)
                                           .count()));
    EXPECT_TRUE(running.Stop().ok());
}

// VHEAP-AA-001, Q7: under `varheap_reuse = off` nothing is owed, released or
// offered again, a rolled-back append's slot included, and no answer changes.
TEST_F(ExpeditorTest, VarHeapReuseOffKeepsEverySupersededValue) {
    for (const bool on : {true, false}) {
        Expeditor::Config config = ConfigAt(1);
        config.data_file = (dir_ / (on ? "on.db" : "off.db")).string();
        config.wal_dir = (dir_ / (on ? "on.wal" : "off.wal")).string();
        config.varheap_reuse = on;
        auto opened = Expeditor::Open(config, /*now_unix_seconds=*/1000);
        ASSERT_TRUE(opened.ok()) << opened.status().message();
        Expeditor& db = *opened.value();
        ASSERT_TRUE(db.Start().ok());
        RunningInstance running(db, config.debug_text_port);
        ASSERT_TRUE(running.Run()) << "the debug text port never accepted";
        const int c = running.client();
        const auto value = [](char x) { return "'" + std::string(100, x) + "'"; };
        const auto count = [&](const char* field) {
            return std::stoull(testing_view::MetaField(SendLine(c, "SHOW META"), field).value());
        };
        for (const std::string& sql :
             {std::string("CREATE TABLE t (id int64, s varchar(16)) BTREE"),
              "INSERT INTO t VALUES (1, " + value('a') + "), (2, " + value('b') + ")",
              std::string("BEGIN"), "INSERT INTO t VALUES (3, " + value('c') + ")",
              std::string("ROLLBACK"), "UPDATE t SET s = " + value('d') + " WHERE id = 1"}) {
            ASSERT_NE(SendLine(c, sql).rfind("ERR", 0), 0u) << sql;
        }
        // On, until the rolled-back slot and the superseded one are offered or
        // filled; off, for as long as thirty ticks.
        const auto done = [&] { return count("varheap_slots_noted") == 2; };
        const auto until = std::chrono::steady_clock::now() +
                           (on ? std::chrono::milliseconds(5000) : std::chrono::milliseconds(300));
        while (!done() && std::chrono::steady_clock::now() < until) {
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        EXPECT_EQ(count("varheap_slots_noted"), on ? 2u : 0u);
        EXPECT_EQ(count("owed_values_noted"), on ? 1u : 0u);
        EXPECT_EQ(count("owed_values_released"), on ? 1u : 0u);
        const std::string rows = SendLine(c, "SELECT s FROM t WHERE id = 1");
        EXPECT_NE(rows.find(std::string(100, 'd')), std::string::npos) << rows;
        EXPECT_TRUE(running.Stop().ok());
    }
}

// DW-S1, DW-R3: with `index_purge_driver` on, core 0's ticks offer and step
// the unasked index purge on a serving instance; with it off no driver is
// built, so `Start` submits no tick and `sys.meta` shows no section.
TEST_F(ExpeditorTest, TheTickPurgesABtreesIndexOnlyWhereTheKeyIsOn) {
    for (const bool on : {false, true}) {
        Expeditor::Config config = ConfigAt(1);
        config.data_file = (dir_ / (on ? "on.db" : "off.db")).string();
        config.wal_dir = (dir_ / (on ? "on.wal" : "off.wal")).string();
        config.index_purge_driver = on;
        auto opened = Expeditor::Open(config, /*now_unix_seconds=*/1000);
        ASSERT_TRUE(opened.ok()) << opened.status().message();
        Expeditor& db = *opened.value();
        ASSERT_TRUE(db.Start().ok());
        RunningInstance running(db, config.debug_text_port);
        ASSERT_TRUE(running.Run()) << "the debug text port never accepted";
        const int c = running.client();
        ASSERT_NE(SendLine(c, "CREATE TABLE t (id int64, k int64) BTREE").rfind("ERR", 0), 0u);
        ASSERT_NE(SendLine(c, "CREATE INDEX by_k ON t (k)").rfind("ERR", 0), 0u);
        for (int at = 1; at <= 5000; at += 250) {
            std::string sql = "INSERT INTO t VALUES ";
            for (int i = at; i < at + 250; ++i) {
                if (i != at) sql += ", ";
                sql += "(" + std::to_string(i) + ", " + std::to_string(i % 8) + ")";
            }
            ASSERT_NE(SendLine(c, sql).rfind("ERR", 0), 0u);
        }
        // 4,500 deletes: over the driver's floor of 4,096.
        ASSERT_NE(SendLine(c, "DELETE FROM t WHERE id > 500").rfind("ERR", 0), 0u);

        if (!on) {
            EXPECT_EQ(db.dispatcher().index_purge_driver(), nullptr);
            EXPECT_FALSE(
                testing_view::MetaField(SendLine(c, "SHOW META"), "index_purge_passes").has_value());
            EXPECT_TRUE(running.Stop().ok());
            continue;
        }
        std::uint64_t removed = 0;
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
        while (removed < 4000 && std::chrono::steady_clock::now() < deadline) {
            const auto field =
                testing_view::MetaField(SendLine(c, "SHOW META"), "index_purge_entries_removed");
            if (field.has_value()) removed = std::stoull(*field);
            if (removed < 4000) std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
        EXPECT_GE(removed, 4000u) << "no tick purged the deleted rows' entries within 10 s";
        EXPECT_TRUE(running.Stop().ok());
    }
}

// DW-Q7 (b), DW-R3: the driver is core 0's, and its signal is counted where
// a row is written - on every core's dispatcher of an instance that runs the
// driver, and on none of an instance that does not.
TEST_F(ExpeditorTest, EveryCoreCountsKeyUpdatesOnlyWhereTheDriverIsOn) {
    for (const bool on : {false, true}) {
        Expeditor::Config config = ConfigAt(/*cores=*/2);
        config.data_file = (dir_ / (on ? "on2.db" : "off2.db")).string();
        config.wal_dir = (dir_ / (on ? "on2.wal" : "off2.wal")).string();
        config.index_purge_driver = on;
        auto opened = Expeditor::Open(config, /*now_unix_seconds=*/1000);
        ASSERT_TRUE(opened.ok()) << opened.status().message();
        Expeditor& db = *opened.value();
        ASSERT_TRUE(Started(db.Start()));
        ASSERT_EQ(db.cores().size(), 1u);
        EXPECT_EQ(db.dispatcher().counts_key_updates(), on);
        EXPECT_EQ(db.cores().front()->dispatcher().counts_key_updates(), on);
        EXPECT_EQ(db.dispatcher().index_purge_driver() != nullptr, on);
        EXPECT_EQ(db.cores().front()->dispatcher().index_purge_driver(), nullptr)
            << "one driver for the instance, on core 0";
        RunningInstance running(db, config.debug_text_port);
        ASSERT_TRUE(running.Run()) << "the debug text port never accepted";
        EXPECT_TRUE(running.Stop().ok());
    }
}

// BP-R1's arming cells (BP-H1, H2, H3): each structure the instance shares
// latches or fences above one core and not at one, where its every caller
// runs on the reactor thread (the census is in each header).
TEST_F(ExpeditorTest, TheSharedStructuresAreArmedAboveOneCoreOnly) {
    for (const std::uint32_t cores : {1u, 2u}) {
        Expeditor::Config config = ConfigAt(cores);
        auto opened = Expeditor::Open(config, /*now_unix_seconds=*/1000);
        ASSERT_TRUE(opened.ok()) << opened.status().message();
        const Expeditor& db = *opened.value();
        const bool shared = cores > 1;
        EXPECT_EQ(db.statement_epochs().shared(), shared) << "cores = " << cores;
        EXPECT_EQ(db.visibility().WindowLatchForTest() != nullptr, shared) << "cores = " << cores;
        ASSERT_NE(db.cabin_store(), nullptr);
        EXPECT_EQ(db.cabin_store()->shared(), shared) << "cores = " << cores;
    }
}

// BP-S1's census: a synchronous checkpoint's step counts the pages it wrote
// back, and its publish's data-file sync is counted at the syncer.
TEST_F(ExpeditorTest, ACheckpointsPagesAndDataSyncsAreCounted) {
    Expeditor::Config config = ConfigAt(1);
    config.checkpoint_interval_ns = 0;
    auto opened = Expeditor::Open(config, /*now_unix_seconds=*/1000);
    ASSERT_TRUE(opened.ok()) << opened.status().message();
    Expeditor& db = *opened.value();
    const std::string created =
        db.dispatcher().Dispatch("CREATE TABLE census_ck (id int64, v int64)").response;
    ASSERT_EQ(created.rfind("ERR", 0), std::string::npos) << created;

    const Contention::Snapshot before = Contention::Read();
    ASSERT_TRUE(db.Checkpoint().ok());
    const Contention::Snapshot after = Contention::Read();
    EXPECT_GT(after.of(Tally::kCheckpointPagesWritten), before.of(Tally::kCheckpointPagesWritten));
    EXPECT_GT(after.of(Tally::kDataSyncs), before.of(Tally::kDataSyncs));
}

// Every mount discards the Waystone it finds, a clean stop's included: a
// crash can leave a directory page on the device naming a child whose
// allocation bit is not, the cursor would hand that id to a logged page, and
// the next Waystone write would overwrite it with no record. A mount cannot
// tell the two stops apart (invariant 8 allows the discard).
// Every mount discards the trails it finds and **renews** an opted
// pattern's directory (CF-S1b): a fresh, empty root, so the trail recorded
// last run is gone and the opt-in is not.
TEST_F(ExpeditorTest, EveryMountRenewsTheWaystoneDirectoryItFinds) {
    Expeditor::Config config = ConfigAt(1);
    const std::string sql = "SELECT * FROM ws WHERE id = 1";
    const auto root_of = [&](Expeditor& db) {
        auto fp = parser::FingerprintOf(sql);
        EXPECT_TRUE(fp.has_value());
        auto row = kds::testing_patterns::PatternRowOf(db.catalog(), fp->fetch_id);
        EXPECT_TRUE(row.ok()) << row.status().message();
        EXPECT_TRUE(row.ok() && (row.value().flags & catalog::kPatternWaystone) != 0)
            << "the opt-in did not survive";
        return row.ok() && catalog::HasWaystoneDirectory(row.value()) ? row.value().waystone_root
                                                                      : kInvalidPageId;
    };
    PageId first_root = kInvalidPageId;
    {
        auto opened = Expeditor::Open(config, /*now_unix_seconds=*/1000);
        ASSERT_TRUE(opened.ok()) << opened.status().message();
        Expeditor& db = *opened.value();
        for (const std::string& line :
             {std::string("CREATE TABLE ws (id int64, v int64)"),
              std::string("INSERT INTO ws VALUES (5)"), "WAYSTONE ON " + sql, sql, sql}) {
            const std::string reply = db.dispatcher().Dispatch(line).response;
            ASSERT_EQ(reply.rfind("ERR", 0), std::string::npos) << line << ": " << reply;
        }
        const std::string analyzed = db.dispatcher().Dispatch("ANALYZE " + sql).response;
        ASSERT_NE(analyzed.find("replays=1"), std::string::npos)
            << "nothing was recorded; the cell proves nothing: " << analyzed;
        first_root = root_of(db);
        ASSERT_NE(first_root, kInvalidPageId);
        ASSERT_TRUE(db.Checkpoint().ok());
    }

    auto reopened = Expeditor::Open(config, /*now_unix_seconds=*/2000);
    ASSERT_TRUE(reopened.ok()) << reopened.status().message();
    Expeditor& db = *reopened.value();
    const PageId renewed = root_of(db);
    EXPECT_NE(renewed, kInvalidPageId) << "the opted row was given no directory";
    // The id may be the previous root's own, reused empty (DV-S2): what the
    // mount owes is a directory that names no child of the previous run's.
    (void)first_root;
    EXPECT_EQ(kds::testing_patterns::DirChildren(db.store(), renewed), 0)
        << "the mount kept the previous run's directory";
    const std::string analyzed = db.dispatcher().Dispatch("ANALYZE " + sql).response;
    EXPECT_EQ(analyzed.find("replays="), std::string::npos)
        << "a trail survived the mount: " << analyzed;
}

TEST_F(ExpeditorTest, APoolBelowTheVolumesFloorIsRefusedAtMountNamingBothNumbers) {
    // BE-Q6: the floor is the volume's 128 system pages plus a working
    // minimum of 256 frames. A pool below it would refuse every statement, so
    // the mount refuses it while the operator is still at the config; a pool
    // at the floor mounts. And a server with no `buffer_pool_frames` at all -
    // the 0 a `Config` is built with - is refused before anything opens.
    const std::size_t floor = kFirstUserPageId + storage::DevicePageStore::kWorkingMinimumFrames;
    {
        Expeditor::Config config = ConfigAt(/*cores=*/1);
        config.buffer_pool_frames = floor - 1;
        auto opened = Expeditor::Open(config, /*now_unix_seconds=*/1000);
        ASSERT_FALSE(opened.ok());
        EXPECT_EQ(opened.status().code(), StatusCode::kInvalidArgument);
        EXPECT_NE(opened.status().message().find(std::to_string(floor - 1)), std::string::npos)
            << opened.status().message();
        EXPECT_NE(opened.status().message().find(std::to_string(floor)), std::string::npos)
            << opened.status().message();
    }
    {
        Expeditor::Config config = ConfigAt(/*cores=*/1);
        config.buffer_pool_frames = 0;
        auto opened = Expeditor::Open(config, /*now_unix_seconds=*/1000);
        ASSERT_FALSE(opened.ok());
        EXPECT_NE(opened.status().message().find("buffer_pool_frames"), std::string::npos)
            << opened.status().message();
    }
    Expeditor::Config config = ConfigAt(/*cores=*/1);
    config.buffer_pool_frames = floor;
    auto opened = Expeditor::Open(config, /*now_unix_seconds=*/1000);
    ASSERT_TRUE(opened.ok()) << opened.status().message();
}

TEST_F(ExpeditorTest, AtOneCoreTheDispatcherHoldsTheInstancesLockTable) {
    // AO-S4b, and the finding AO-S5(a) recorded on the way: no server had a
    // lock table before it - `CoreRuntime` built one at `core_count == 1`,
    // and a server's core 0 is the `Expeditor` - so AO-S4a's detector ran
    // in every fixture and in no instance. A single-core server builds
    // one now, latchless, with no wake registry to kick through (there is
    // no peer to kick), and its dispatcher records its edges in it: the
    // first time a server admits a holding waiter under AO-S4a's rule.
    Expeditor::Config config = ConfigAt(/*cores=*/1);
    auto opened = Expeditor::Open(config, /*now_unix_seconds=*/1000);
    ASSERT_TRUE(opened.ok()) << opened.status().message();
    Expeditor& db = *opened.value();
    ASSERT_TRUE(Started(db.Start()));

    ASSERT_NE(db.locks(), nullptr) << "a single-core server built no lock table";
    EXPECT_FALSE(db.locks()->latched()) << "a single-core table constructed latches";
    EXPECT_EQ(db.locks()->partition_count(), 64u);
    EXPECT_EQ(db.locks()->wake_registry(), nullptr) << "no peer exists to be kicked";
    EXPECT_EQ(db.dispatcher().locks(), db.locks())
        << "core 0's dispatcher records its edges in some other table, or none";
}

TEST_F(ExpeditorTest, TheDiskQueueRunsAtEveryCoreCountAndEveryDispatcherHoldsIt) {
    // DE-Q14. At one core the instance builds no wake registry, so a read
    // that left the reactor would have nothing to end its idle block with:
    // `Start` builds the reader, starts its threads, and hands core 0 a wake
    // table of its own - while the lock table still kicks nobody and no
    // load word is published, as before (BL-R9).
    for (const std::uint32_t cores : {1U, 2U}) {
        Expeditor::Config config = ConfigAt(cores);
        auto opened = Expeditor::Open(config, /*now_unix_seconds=*/1000);
        ASSERT_TRUE(opened.ok()) << opened.status().message();
        Expeditor& db = *opened.value();
        EXPECT_EQ(db.disk_queue(), nullptr) << "built before `Start`";
        ASSERT_TRUE(Started(db.Start()));

        ASSERT_NE(db.disk_queue(), nullptr) << cores << " core(s)";
        EXPECT_TRUE(db.disk_queue()->completes_later()) << cores << " core(s)";
        EXPECT_EQ(db.dispatcher().disk_queue(), db.disk_queue());
        if (cores == 1) {
            EXPECT_EQ(db.wakers(), nullptr) << "the instance's registry is still not built";
            EXPECT_EQ(db.locks()->wake_registry(), nullptr);
            EXPECT_EQ(sched::CoreLoad::Cores(), 0u);
        } else {
            ASSERT_NE(db.wakers(), nullptr);
        }
    }
}

// IO-AA-001-S3, R4: the backend is chosen once at `Start` and named in
// `sys.meta`. `thread` by default; `ring` where the kernel creates the queue;
// and, where it refuses one - here forced by a depth past the kernel's
// ceiling - the thread backend, the refusal said at `info`.
TEST_F(ExpeditorTest, TheDiskQueueInForceIsChosenAtStartAndNamedInSysMeta) {
    struct Case {
        const char* name;
        bool ring;
        unsigned depth;
    };
    for (const Case& k : {Case{"thread", false, storage::RingDiskQueue::kRingDepth},
                          Case{"ring", true, storage::RingDiskQueue::kRingDepth},
                          Case{"refused", true, 1U << 20}}) {
        for (const std::uint32_t cores : {1U, 2U}) {
            Expeditor::Config config = ConfigAt(cores);
            const std::string tag = std::string(k.name) + "-" + std::to_string(cores);
            config.data_file = (dir_ / (tag + ".db")).string();
            config.wal_dir = (dir_ / (tag + ".wal")).string();
            config.disk_queue_ring = k.ring;
            config.disk_queue_ring_depth = k.depth;
            auto opened = Expeditor::Open(config, /*now_unix_seconds=*/1000);
            ASSERT_TRUE(opened.ok()) << opened.status().message();
            Expeditor& db = *opened.value();
            ASSERT_TRUE(Started(db.Start()));
            ASSERT_NE(db.disk_queue(), nullptr) << tag;
            std::string want = "thread";
            if (k.ring && k.depth == storage::RingDiskQueue::kRingDepth) {
                // Where the kernel refuses every queue (a container), the
                // ring case reads as the refused one.
                auto scratch = storage::MemoryPageDevice::Create(1, 1);
                ASSERT_TRUE(scratch.ok());
                if (storage::RingDiskQueue::Create(*scratch.value(), 1).ok()) want = "ring";
            }
            EXPECT_STREQ(db.disk_queue()->backend(), want.c_str()) << tag;
            EXPECT_TRUE(db.disk_queue()->completes_later()) << tag;
            EXPECT_EQ(db.dispatcher().disk_queue(), db.disk_queue()) << tag;
            RunningInstance running(db, config.debug_text_port);
            ASSERT_TRUE(running.Run()) << "the debug text port never accepted";
            const int c = running.client();
            EXPECT_EQ(testing_view::MetaField(SendLine(c, "SHOW META"), "disk_queue"),
                      std::optional<std::string>(want))
                << tag;
            ASSERT_NE(SendLine(c, "CREATE TABLE t (id int64, k int64)").rfind("ERR", 0), 0u);
            ASSERT_NE(SendLine(c, "INSERT INTO t VALUES (1, 2), (3, 4)").rfind("ERR", 0), 0u);
            EXPECT_NE(SendLine(c, "SELECT k FROM t WHERE id = 3").find('4'), std::string::npos)
                << tag;
            EXPECT_TRUE(running.Stop().ok()) << tag;
        }
    }
}

// IO-AE-001-S6: a `WARM` runs on either backend at the rate the key names, and
// at 0, the default, is accepted and let go.
TEST_F(ExpeditorTest, AWarmsRateIsTheKeysOnEitherBackendAndOffByDefault) {
    for (const bool ring : {false, true}) {
        for (const std::uint32_t rate : {0U, 500U}) {
            Expeditor::Config config = ConfigAt(/*cores=*/1);
            ASSERT_EQ(config.warm_keys_per_second, 0U);
            const std::string tag =
                std::string(ring ? "ring" : "thread") + "-" + std::to_string(rate);
            config.data_file = (dir_ / (tag + ".db")).string();
            config.wal_dir = (dir_ / (tag + ".wal")).string();
            config.disk_queue_ring = ring;
            config.warm_keys_per_second = rate;
            auto opened = Expeditor::Open(config, /*now_unix_seconds=*/1000);
            ASSERT_TRUE(opened.ok()) << opened.status().message();
            Expeditor& db = *opened.value();
            ASSERT_TRUE(Started(db.Start()));
            RunningInstance running(db, config.debug_text_port);
            ASSERT_TRUE(running.Run()) << "the debug text port never accepted";
            const int c = running.client();
            ASSERT_NE(SendLine(c, "CREATE TABLE t (id int64 PRIMARY KEY, k int64)").rfind("ERR", 0),
                      0u);
            EXPECT_EQ(SendLine(c, "WARM t WHERE id IN (1, 3)").rfind("WARM", 0), 0u) << tag;
            const std::string meta = SendLine(c, "SHOW META");
            EXPECT_EQ(testing_view::MetaField(meta, "warm_keys_per_second"),
                      std::optional<std::string>(std::to_string(rate)))
                << tag;
            EXPECT_EQ(testing_view::MetaField(meta, "warm_dropped_off"),
                      std::optional<std::string>(rate == 0 ? "2" : "0"))
                << tag;
            EXPECT_TRUE(running.Stop().ok()) << tag;
        }
    }
}

// **A switched-off consumer collects nothing** (`docs/rules/rules.md` §3a;
// DL-S1): the Cabin controller's collector is folded by the controller's
// tick and by nothing else, so where no tick can run - no Cabin store, or no
// cadence - there is no collector, and no core is handed one, whatever the
// switch says. With both, every core is handed the instance's one.
TEST_F(ExpeditorTest, WhereNoTickCanRunNoCoreIsHandedACollector) {
    const auto handed = [&](bool cabins, std::uint64_t interval_ms) {
        Expeditor::Config config = ConfigAt(/*cores=*/2);
        config.cabins = cabins;
        config.cabin_optimizer = true;
        config.cabin_optimizer_snapshot_interval_ms = interval_ms;
        auto opened = Expeditor::Open(config, /*now_unix_seconds=*/1000);
        EXPECT_TRUE(opened.ok()) << opened.status().message();
        if (!opened.ok()) return false;
        Expeditor& db = *opened.value();
        EXPECT_TRUE(Started(db.Start()));
        if (db.cores().empty()) return false;
        return db.cores().front()->config().optimizer.signals != nullptr;
    };
    EXPECT_TRUE(handed(/*cabins=*/true, /*interval_ms=*/10000));
    EXPECT_FALSE(handed(/*cabins=*/true, /*interval_ms=*/0)) << "a collector nothing folds";
    EXPECT_FALSE(handed(/*cabins=*/false, /*interval_ms=*/10000)) << "a collector nothing folds";
}

// ---- AT-S8: a session runs where it was accepted --------------------------
//
// Every core listens on the port, so what a peer is handed decides what a
// session accepted there gets. Two halves, both read at the one moment the
// assembly is whole and still: the peer holds a listener with no config key
// asking for it, and its dispatcher was handed core 0's statement limits
// rather than the dispatcher's own defaults.
TEST_F(ExpeditorTest, EveryPeerListensAndCarriesCoreZerosStatementLimits) {
    Expeditor::Config config = ConfigAt(/*cores=*/2);
    config.indexes = false;
    config.max_insert_rows = 9;
    config.aggregate_max_groups = 11;
    config.aggregate_max_distinct = 13;
    config.sort_max_rows = 7;
    config.join_build_max_rows = 17;
    config.advisory_lock_wait_ns = 19'000'000;
    config.txn_lifetime_ceiling_ns = 23'000'000'000;
    auto opened = Expeditor::Open(config, /*now_unix_seconds=*/1000);
    ASSERT_TRUE(opened.ok()) << opened.status().message();
    Expeditor& db = *opened.value();
    ASSERT_TRUE(Started(db.Start()));
    ASSERT_EQ(db.cores().size(), 1u);
    const CoreRuntime& peer = *db.cores().front();

    EXPECT_TRUE(peer.listening()) << "the peer accepts nothing on the instance's port";

    const StatementLimits& handed = peer.config().statement_limits;
    EXPECT_FALSE(handed.indexes);
    EXPECT_EQ(handed.max_insert_rows, 9u);
    EXPECT_EQ(handed.aggregate.max_groups, 11u);
    EXPECT_EQ(handed.aggregate.max_distinct, 13u);
    EXPECT_EQ(handed.sort_max_rows, 7u);
    EXPECT_EQ(handed.join_build_max_rows, 17u);
    EXPECT_EQ(handed.advisory_lock_wait_ns, 19'000'000u);
    EXPECT_EQ(handed.txn_lifetime_ceiling_ns, 23'000'000'000u);

    // And the optimizer's switch is one flag (AT-S8, `OptimizerSurface`): a
    // flip on core 0 reads on the peer, and the peer holds the instance's
    // collector rather than none.
    const OptimizerSurface& surface = peer.config().optimizer;
    ASSERT_NE(surface.cabin_optimizer_on, nullptr) << "the peer was handed no switch";
    db.dispatcher().set_cabin_optimizer_enabled(true);
    EXPECT_TRUE(surface.cabin_optimizer_on->load()) << "core 0 and the peer hold two switches";
    EXPECT_NE(surface.signals, nullptr) << "the peer's reads feed no optimizer signal";
    EXPECT_NE(surface.view_board, nullptr) << "the peer's views read no published copy";
}

// CX-R10: the configured `join_order` is the instance's one value - core 0
// and a peer read the same word and capture into the same table, and a `SET`
// on one is what the other's next compile reads. Red if `Open` stops seeding
// the instance's value from the config: it would then read its own default.
TEST_F(ExpeditorTest, TheConfiguredJoinOrderIsTheOneValueEveryCoreReads) {
    EXPECT_EQ(Expeditor::Config().join_order, exec::JoinOrder::kFixed);
    for (const exec::JoinOrder configured :
         {exec::JoinOrder::kWritten, exec::JoinOrder::kPlanned, exec::JoinOrder::kFixed}) {
        Expeditor::Config config = ConfigAt(/*cores=*/2);
        config.join_order = configured;
        auto opened = Expeditor::Open(config, /*now_unix_seconds=*/1000);
        ASSERT_TRUE(opened.ok()) << opened.status().message();
        Expeditor& db = *opened.value();
        ASSERT_TRUE(Started(db.Start()));
        ASSERT_EQ(db.cores().size(), 1u);
        EXPECT_EQ(db.dispatcher().join_order(), configured);

        const OptimizerSurface& surface = db.cores().front()->config().optimizer;
        ASSERT_NE(surface.join_order, nullptr) << "the peer was handed no value";
        EXPECT_EQ(surface.join_order->load(), configured);
        EXPECT_EQ(surface.captured_plans, &db.dispatcher().captured_plans())
            << "core 0 and the peer hold two tables";
        db.dispatcher().set_join_order(exec::JoinOrder::kPlanned);
        EXPECT_EQ(surface.join_order->load(), exec::JoinOrder::kPlanned)
            << "core 0 and the peer hold two values";
    }
}

// ---- D19's fallback (AT-S10c): core 0 accepts and hands off ------------
//
// Where the platform refuses `SO_REUSEPORT`, core 0 binds the port alone
// and hands each connection to the core it places it on, through the
// destination's inbox and a kick (`connection_handoff.hpp`). Linux never
// refuses, so `force_listener_handoff` takes the arm.
//
// Two raw connections, made before core 0's reactor runs so the backlog
// holds them in order: the first is core 0's, the second core 1's. Each
// sends eight bytes - a whole frame header - declaring a length past
// `kMaxFrame`, and a server that runs the
// connection answers with a fatal error frame. **The second answer can come
// only from core 1**: core 0 offered that socket and holds no connection
// for it, and an inbox nobody took keeps its socket open and silent until
// the instance stops.
//
// **The mutations**: make `TcpServer::Host` return before it submits its
// task and the second read times out; drop core 0's `set_handoff` and the
// placement count reads 0.
namespace {
// Bytes back within `ms`, or -1 on a timeout.
ssize_t ReadWithin(int fd, int ms) {
    pollfd p{fd, POLLIN, 0};
    if (::poll(&p, 1, ms) <= 0) return -1;
    char buf[256];
    return ::read(fd, buf, sizeof(buf));
}
}  // namespace

TEST_F(ExpeditorTest, UnderTheHandoffFallbackAConnectionCoreZeroAcceptedIsServedByCoreOne) {
    Expeditor::Config config = ConfigAt(/*cores=*/2);
    config.force_listener_handoff = true;
    auto opened = Expeditor::Open(config, /*now_unix_seconds=*/1000);
    ASSERT_TRUE(opened.ok()) << opened.status().message();
    Expeditor& db = *opened.value();
    ASSERT_TRUE(Started(db.Start()));
    ASSERT_NE(db.connection_handoff(), nullptr) << "the fallback was forced and not taken";
    ASSERT_EQ(db.cores().size(), 1u);
    EXPECT_TRUE(db.cores().front()->listening()) << "the peer hosts nothing";

    const int to_core0 = ConnectToLoopback(config.port);
    const int to_core1 = ConnectToLoopback(config.port);
    ASSERT_GE(to_core0, 0);
    ASSERT_GE(to_core1, 0);

    RunningInstance running(db, config.debug_text_port);
    ASSERT_TRUE(running.Run()) << "the debug text port never accepted";
    for (const int fd : {to_core0, to_core1}) {
        ASSERT_EQ(::write(fd, "PINGPING", 8), 8);
    }
    EXPECT_GT(ReadWithin(to_core0, 5000), 0) << "core 0 did not answer the connection it kept";
    EXPECT_GT(ReadWithin(to_core1, 5000), 0)
        << "nobody answered the connection core 0 handed to core 1";
    // And core 0 routed both: without the routing it would adopt both
    // itself and both reads above would still answer.
    EXPECT_EQ(db.connection_handoff()->placed(), 2u) << "core 0 placed no connection";
    ::close(to_core0);
    ::close(to_core1);
    EXPECT_TRUE(running.Stop().ok());
}

// ---- AT-0 item 7: the fault net's key sets the fault net ----------------
//
// `in_doubt_ceiling_ms` was re-scoped and renamed to
// `lock_wait_fault_net_ms` rather than deleted, which is only worth doing
// if the key reaches the wait. **The AT-S6 review found it did not**: the
// value was parsed, range-checked and threaded to every dispatcher while
// the four wait sites read the `constexpr`, so a file setting it changed
// nothing and three documents said otherwise. This cell is what makes the
// key's promise checkable from outside.
//
// **The mutation**: point a wait site back at `txn::kLockWaitFaultNetNs`
// and the second expectation reads 1000.
TEST_F(ExpeditorTest, TheFaultNetsKeyReachesTheDispatcherThatWaits) {
    Expeditor::Config config = ConfigAt(/*cores=*/1);
    // Unset, every dispatcher carries the constant - which is what keeps a
    // fixture behaving as it did when the sites read it directly.
    {
        auto opened = Expeditor::Open(config, /*now_unix_seconds=*/1000);
        ASSERT_TRUE(opened.ok()) << opened.status().message();
        ASSERT_TRUE(Started(opened.value()->Start()));
        EXPECT_EQ(opened.value()->dispatcher().LockWaitFaultNetNs(), txn::kLockWaitFaultNetNs);
    }
    // Set, the dispatcher waits by it. Milliseconds in, nanoseconds held.
    config.lock_wait_fault_net_ns = 250ULL * 1'000'000ULL;
    {
        auto opened = Expeditor::Open(config, /*now_unix_seconds=*/1000);
        ASSERT_TRUE(opened.ok()) << opened.status().message();
        ASSERT_TRUE(Started(opened.value()->Start()));
        EXPECT_EQ(opened.value()->dispatcher().LockWaitFaultNetNs(), 250ULL * 1'000'000ULL)
            << "the key was threaded to the dispatcher and not read by the wait";
    }
    // **And 0 is a value, not an absence** - the other policy, which the
    // key's documentation promises: refuse at once instead of waiting.
    config.lock_wait_fault_net_ns = 0;
    {
        auto opened = Expeditor::Open(config, /*now_unix_seconds=*/1000);
        ASSERT_TRUE(opened.ok()) << opened.status().message();
        ASSERT_TRUE(Started(opened.value()->Start()));
        EXPECT_EQ(opened.value()->dispatcher().LockWaitFaultNetNs(), 0u)
            << "0 was read as 'nobody configured one' and replaced by the default";
    }
}

TEST_F(ExpeditorTest, AtOneCoreThereIsNoWakeRegistry) {
    // The other half of the two-core wiring cell, and G2 read literally: a
    // single-core instance has no peer to kick, so no registry is built.
    // Asserted rather than assumed because the cheap way to make the
    // two-core cell pass is to build it unconditionally. Renamed at AT-S10d,
    // which retired the ring transport the old name also asserted absent.
    Expeditor::Config config = ConfigAt(/*cores=*/1);
    auto opened = Expeditor::Open(config, /*now_unix_seconds=*/1000);
    ASSERT_TRUE(opened.ok()) << opened.status().message();
    Expeditor& db = *opened.value();
    ASSERT_TRUE(Started(db.Start()));

    EXPECT_EQ(db.wakers(), nullptr);
    // BL-R9: nor any inbox for a move, so no transaction is placed.
    EXPECT_EQ(db.connection_handoff(), nullptr);
    // And core 0's own reactor reports the counter honestly rather than
    // omitting it: `sched_wakes_sent` is 0 because nothing can be woken,
    // which is a different statement from "the block is missing".
    const std::string meta = db.dispatcher().Dispatch("SHOW META").response;
    EXPECT_EQ(testing_view::MetaField(meta, "sched_wakes_sent"), "0") << meta;
}

TEST_F(ExpeditorTest, AtOneCoreTheStreamsLatchIsNeverArmed) {
    // **AR0's G2, and it is a property of the code rather than of a build
    // flag** (`base/latch.hpp`). The volume's topology is the same on every
    // database this build creates, the single-core default included, so
    // arming on that alone put a mutex on every logged page mutation for a
    // section no second thread can reach. Caught by review at AL-7c and
    // invisible to every test in the tree, because the decision is
    // `Expeditor`'s and nothing constructed one. Since AM-S4(d) the count
    // is the only test left, which is what this cell now pins.
    Expeditor::Config config = ConfigAt(/*cores=*/1);
    auto opened = Expeditor::Open(config, /*now_unix_seconds=*/1000);
    ASSERT_TRUE(opened.ok()) << opened.status().message();
    Expeditor& db = *opened.value();
    ASSERT_TRUE(Started(db.Start()));

    EXPECT_FALSE(db.wal().stream()->shared())
        << "a one-core instance armed the stream latch, which is G2's overhead on every append";
    EXPECT_TRUE(db.cores().empty()) << "one core builds no peer and spawns no thread";

    // Dropped without ever entering the reactor, which `~Expeditor` has to
    // survive: it is the shape a failed start leaves behind, and the shape
    // this file's other cells use to look at an instance.
}

TEST_F(ExpeditorTest, AtOneCoreThePageLatchIsNeverArmed) {
    // AM-S1's half of G2: the page latch word exists in every frame, and at
    // one core the store never reads or writes it (AM-R3's run-time branch,
    // `device_page_store.hpp` "The page latch"). Asserted on the assembly
    // rather than on a hand-built store, because the decision is
    // `Expeditor::Open`'s - a hand-built store is unarmed by default and
    // would pass this cell whatever the assembly did.
    Expeditor::Config config = ConfigAt(/*cores=*/1);
    auto opened = Expeditor::Open(config, /*now_unix_seconds=*/1000);
    ASSERT_TRUE(opened.ok()) << opened.status().message();
    Expeditor& db = *opened.value();
    ASSERT_TRUE(Started(db.Start()));

    if (std::getenv("KDS_TEST_PAGE_LATCH") != nullptr) {
        GTEST_SKIP() << "the census override arms every store and wins over the assembly's "
                        "decision, which is what this cell asserts";
    }
    EXPECT_FALSE(db.store().latch_armed())
        << "a one-core instance armed the page latch, which is a CAS on every pin";
}

TEST_F(ExpeditorTest, StartIsRefusedTwiceAndTheRunHalfIsRefusedWithoutIt) {
    Expeditor::Config config = ConfigAt(/*cores=*/1);
    auto opened = Expeditor::Open(config, /*now_unix_seconds=*/1000);
    ASSERT_TRUE(opened.ok()) << opened.status().message();
    Expeditor& db = *opened.value();

    // The run half alone has no reactor to run, and answering "stopped
    // cleanly" for an instance that never started is the one wrong answer
    // available here.
    const Status without_start = db.RunUntilStopped();
    EXPECT_EQ(without_start.code(), StatusCode::kInvalidArgument);
    EXPECT_NE(without_start.message().find("Start() has not run"), std::string::npos)
        << without_start.message();

    ASSERT_TRUE(Started(db.Start()));
    const Status again = db.Start();
    EXPECT_EQ(again.code(), StatusCode::kInvalidArgument);
    EXPECT_NE(again.message().find("already started"), std::string::npos) << again.message();
}

// `Start()` promises a refused start leaves nothing running. The data-sync
// thread is started ahead of every refusal past the already-started check,
// so it is the one thread a refusal has to take back. Refused here by the
// text listener's port, which the default listener has just bound.
TEST_F(ExpeditorTest, ARefusedStartLeavesNoDataSyncThread) {
    Expeditor::Config config = ConfigAt(/*cores=*/1);
    config.debug_text_port = config.port;
    auto opened = Expeditor::Open(config, /*now_unix_seconds=*/1000);
    ASSERT_TRUE(opened.ok()) << opened.status().message();
    Expeditor& db = *opened.value();
    ASSERT_FALSE(db.store().data_sync().running());

    const Status refused = db.Start();
    ASSERT_FALSE(refused.ok()) << "two listeners bound one port";
    EXPECT_FALSE(db.store().data_sync().running()) << refused.message();
}

TEST_F(ExpeditorTest, APeerThatOwnsAnAssertionMountsAndComesUpEnforcingIt) {
    // **M0's segfault, reproduced through the assembly it lives in**
    // (AL-7c). The first run leaves a peer-owned relation with an assertion
    // on it; the second mounts that volume.
    //
    // Against the pre-fix engine the second `Start()` **dumps core**: the
    // peer's resume was handed `*log_device_`, which the cutover made null
    // on the attached branch, and it short-circuits only on an *empty*
    // assertion list - so a volume with one assertion is the reproduction
    // and a volume without one is not, which the other three cells passing
    // under the same revert is the demonstration of.
    //
    // The floor defect beside it in AL-7c does **not** reach here; the file
    // comment says what it would take.
    Expeditor::Config config = ConfigAt(/*cores=*/2);

    {
        auto opened = Expeditor::Open(config, /*now_unix_seconds=*/1000);
        ASSERT_TRUE(opened.ok()) << opened.status().message();
        Expeditor& db = *opened.value();
        ASSERT_TRUE(Started(db.Start()));
        ASSERT_EQ(db.cores().size(), 1u);

        RunningInstance running(db, config.debug_text_port);
        ASSERT_TRUE(running.Run());
        const int c = running.client();

        // Placed on core 1 by `kRotate` until AT-S9, which made the assertion
        // the peer's own; no core owns a relation since, and the registry is
        // the instance's (AT-S5d), so the cell now pins the mount of a volume
        // with one assertion on it, whichever core a statement arrives on.
        const std::string made = SendLine(c, "CREATE TABLE cap (id int64, v int64)");
        ASSERT_EQ(made.rfind("ERR", 0), std::string::npos) << made;
        const std::string declared =
            SendLine(c, "CREATE ASSERTION one ON cap GROUP BY (v) CHECK COUNT(*) <= 1");
        ASSERT_EQ(declared.rfind("ERR", 0), std::string::npos) << declared;
        const std::string seeded = SendLine(c, "INSERT INTO cap VALUES (7)");
        ASSERT_EQ(seeded.rfind("ERR", 0), std::string::npos) << seeded;
        EXPECT_TRUE(running.Stop().ok());
    }

    // The mount. Nothing about this call is special - it is what a restart
    // is - and that is the point: the defect was reachable from the ordinary
    // path and from no test.
    auto reopened = Expeditor::Open(config, /*now_unix_seconds=*/2000);
    ASSERT_TRUE(reopened.ok()) << reopened.status().message();
    Expeditor& db = *reopened.value();
    ASSERT_TRUE(Started(db.Start()));
    ASSERT_EQ(db.cores().size(), 1u);
    CoreRuntime& peer = *db.cores().front();

    // **Enforcing, not merely known.** A registry that knows of an assertion
    // it cannot enforce refuses the relation's writes (`assertion.md` §6.1),
    // so `assertions_unrecovered` moving is a relation that stops taking
    // writes rather than a cosmetic count. This is the reading that would
    // catch the floor defect if the anchor were arranged to expose it.
    //
    // **Core 0's count, and the peer's zero** (AT-S5d). The registry is the
    // instance's and core 0's mount resumes it, for every relation; the peer
    // is handed it and resumes nothing. The peer's own resume was what this
    // cell read until then, and it is also what the segfault above was in.
    EXPECT_EQ(db.recovery().assertions_enforcing, 1u);
    EXPECT_EQ(db.recovery().assertions_unrecovered, 0u);
    EXPECT_EQ(peer.recovery().assertions_enforcing, 0u);
    EXPECT_EQ(&peer.dispatcher().assertions(), &db.dispatcher().assertions())
        << "the peer checks a registry of its own";

    // And the enforcement itself, which is the reading that does not depend
    // on a counter being named correctly: the second row in group 7 is
    // refused by the assertion - **arriving on core 0's listener**, which
    // was D1 exactly while the relation was core 1's: until AT-S5d core 0's
    // registry held no directory for it and admitted the row.
    RunningInstance running(db, config.debug_text_port);
    ASSERT_TRUE(running.Run());
    const std::string violating = SendLine(running.client(), "INSERT INTO cap VALUES (7)");
    EXPECT_EQ(violating.rfind("ERR ", 0), 0u) << violating;
    EXPECT_NE(violating.find("ASSERTION_VIOLATION"), std::string::npos) << violating;
    EXPECT_TRUE(running.Stop().ok());
}

// ---- BL-S2: a session placed per transaction ------------------------------
//
// `instructions/v3.4.0/workorder-bl-session-balancer-priority-affinity.md`
// BL-R1, BL-R6. A listener asks its placer at each transaction's head, and
// a core other than its own takes the whole connection. The placer here is
// the test's: it names the core outright, so every cell decides the move
// rather than racing a load signal for it.
namespace {

// Every head on `target`, or where the session is while `target` is -1.
// Asked on both reactors, hence the atomics.
class ScriptedPlacer final : public TransactionPlacer {
public:
    std::uint32_t Place(std::uint32_t core, Session&) override {
        asked.fetch_add(1, std::memory_order_relaxed);
        const int t = target.load(std::memory_order_relaxed);
        return t < 0 ? core : static_cast<std::uint32_t>(t);
    }
    std::atomic<int> target{-1};
    std::atomic<int> asked{0};
};

// A KWP/1 session over a real socket: one statement in, its answer out as
// text - a result set's cells joined by spaces, one row per line; a
// completion's tag; `ERR` and the message for an error frame.
class KwpClient {
public:
    explicit KwpClient(std::uint16_t port) : fd_(ConnectToLoopback(port)) {}
    ~KwpClient() {
        if (fd_ >= 0) ::close(fd_);
    }
    KwpClient(const KwpClient&) = delete;
    KwpClient& operator=(const KwpClient&) = delete;

    bool Hello() {
        if (fd_ < 0) return false;
        wire::ClientHello hello;
        hello.client_name = "bl-s2";
        Send(wire::ClientFrameType::kHello, wire::EncodeClientHello(hello));
        auto s_hello = Read();
        auto ready = Read();
        return s_hello.has_value() && ready.has_value() &&
               ready->type == static_cast<std::uint8_t>(wire::ServerFrameType::kReady);
    }

    // PARSE, BIND and EXECUTE of the unnamed statement and portal, sent in
    // one write - a pipeline the server reads in one go.
    std::string Run(std::string_view sql) {
        SendRaw(Pipeline(sql));
        return Answer();
    }

    // PARSE alone, of statement `name`: no dispatch, so no head, and the
    // statement is session state from here on.
    bool Prepare(std::string_view name, std::string_view sql) {
        Send(wire::ClientFrameType::kParse, ParseOf(name, sql));
        auto f = Read();
        return f.has_value() && f->type == static_cast<std::uint8_t>(wire::ServerFrameType::kParseOk);
    }

    // BIND and EXECUTE of the prepared statement `name`.
    std::string Execute(std::string_view name) {
        std::vector<std::byte> out = Frame(wire::ClientFrameType::kBind, BindOf(name));
        const std::vector<std::byte> exec = Frame(wire::ClientFrameType::kExecute, ExecuteOf());
        out.insert(out.end(), exec.begin(), exec.end());
        SendRaw(out);
        return Answer(/*parsed=*/false);
    }

    // Two statements in one write: the second's frames wait in the
    // connection's decoder while the first runs - and travel with it.
    std::pair<std::string, std::string> RunTwo(std::string_view a, std::string_view b) {
        std::vector<std::byte> both = Pipeline(a);
        const std::vector<std::byte> second = Pipeline(b);
        both.insert(both.end(), second.begin(), second.end());
        SendRaw(both);
        std::string first = Answer();
        return {first, Answer()};
    }

    // `C_TXN_BEGIN` (session default durability), `C_TXN_COMMIT`.
    std::string Txn(wire::ClientFrameType type) {
        std::vector<std::byte> payload;
        if (type == wire::ClientFrameType::kTxnBegin) payload.push_back(std::byte{0});
        Send(type, payload);
        auto f = Read();
        if (!f.has_value()) return "ERR hung up";
        return f->type == static_cast<std::uint8_t>(wire::ServerFrameType::kTxnOk) ? "TXN_OK"
                                                                                   : "ERR txn";
    }

    // The core `sys.meta` says this session runs on, or -1.
    int Core() {
        const std::string core = Run("SELECT value FROM sys.meta WHERE field = 'core'");
        return core.empty() || core.rfind("ERR", 0) == 0 ? -1 : std::atoi(core.c_str());
    }

    // What the server says unasked before it closes this connection: reads
    // to the hangup and answers the last error frame's message, `ERR` first,
    // or nothing where it closed with none. Nothing is written, so no reset
    // can take the frame from the socket's buffer.
    std::string Goodbye() {
        std::string last;
        for (auto f = Read(); f.has_value(); f = Read()) {
            if (f->type != static_cast<std::uint8_t>(wire::ServerFrameType::kError)) continue;
            auto e = wire::DecodeError(f->payload);
            last = "ERR " + (e.ok() ? e.value().message : std::string("undecodable"));
        }
        return last;
    }

    // One `sys.meta` field over KWP, as its text; empty when absent.
    std::string Meta(std::string_view field) {
        std::string value =
            Run("SELECT value FROM sys.meta WHERE field = '" + std::string(field) + "'");
        // A row is its value and a separating space, then a newline.
        while (!value.empty() && (value.back() == '\n' || value.back() == ' ')) value.pop_back();
        return value;
    }

private:
    static std::vector<std::byte> Frame(wire::ClientFrameType type,
                                        std::span<const std::byte> payload) {
        return wire::EncodeFrame(static_cast<std::uint8_t>(type), 0, payload);
    }
    static std::vector<std::byte> ParseOf(std::string_view name, std::string_view sql) {
        wire::PayloadWriter w;
        w.Str(name);
        w.Text(sql);
        return w.Take();
    }
    // The unnamed portal over statement `name`.
    static std::vector<std::byte> BindOf(std::string_view name) {
        wire::PayloadWriter w;
        w.Str("");
        w.Str(name);
        std::vector<std::byte> out = w.Take();
        (void)wire::EncodeBindParams({}, out);
        return out;
    }
    static std::vector<std::byte> ExecuteOf() {
        wire::PayloadWriter w;
        w.Str("");
        w.U32(0);
        return w.Take();
    }
    static std::vector<std::byte> Pipeline(std::string_view sql) {
        std::vector<std::byte> out;
        for (const auto& f : {Frame(wire::ClientFrameType::kParse, ParseOf("", sql)),
                              Frame(wire::ClientFrameType::kBind, BindOf("")),
                              Frame(wire::ClientFrameType::kExecute, ExecuteOf())}) {
            out.insert(out.end(), f.begin(), f.end());
        }
        return out;
    }
    void Send(wire::ClientFrameType type, std::span<const std::byte> payload) {
        SendRaw(Frame(type, payload));
    }
    void SendRaw(const std::vector<std::byte>& bytes) {
        ASSERT_EQ(::write(fd_, bytes.data(), bytes.size()), static_cast<ssize_t>(bytes.size()));
    }
    std::optional<wire::DecodedFrame> Read() {
        while (true) {
            if (auto frame = decoder_.PopFrame()) return frame;
            pollfd p{fd_, POLLIN, 0};
            if (::poll(&p, 1, 10'000) <= 0) return std::nullopt;
            std::byte buf[4096];
            const ssize_t n = ::read(fd_, buf, sizeof(buf));
            if (n <= 0) return std::nullopt;
            if (!decoder_.Feed(std::span<const std::byte>(buf, static_cast<std::size_t>(n))).ok()) {
                return std::nullopt;
            }
        }
    }
    // One statement's frames, from `S_PARSE_OK` (when `parsed`) and
    // `S_BIND_OK` to its completion - both of which a move must deliver too,
    // since they were in the source's reply tail. An error frame is read
    // through to the `S_READY` its `C_SYNC` asks for, so the next call starts
    // clean (§5's skip-to-sync).
    std::string Answer(bool parsed = true) {
        std::string text;
        std::vector<wire::FieldDescription> fields;
        bool parse_ok = !parsed;
        bool bind_ok = false;
        while (true) {
            auto f = Read();
            if (!f.has_value()) return "ERR hung up";
            const auto type = static_cast<wire::ServerFrameType>(f->type);
            if (type == wire::ServerFrameType::kError) {
                auto e = wire::DecodeError(f->payload);
                Send(wire::ClientFrameType::kSync, {});
                for (auto r = Read(); r.has_value(); r = Read()) {
                    if (r->type == static_cast<std::uint8_t>(wire::ServerFrameType::kReady)) break;
                }
                return "ERR " + (e.ok() ? e.value().message : std::string("undecodable"));
            }
            if (type == wire::ServerFrameType::kParseOk) {
                parse_ok = true;
            } else if (type == wire::ServerFrameType::kBindOk) {
                bind_ok = true;
            } else if (type == wire::ServerFrameType::kRowDesc) {
                auto described = wire::DecodeRowDescription(f->payload);
                if (!described.ok()) return "ERR row description";
                fields = std::move(described.value());
            } else if (type == wire::ServerFrameType::kRowBatch) {
                auto rows = wire::DecodeRowBatch(f->payload, fields.size());
                if (!rows.ok()) return "ERR row batch";
                for (const auto& row : rows.value()) {
                    for (std::size_t i = 0; i < row.size(); ++i) {
                        // A variable-width column is text; every other one
                        // these cells select is an integer.
                        if (fields[i].type_len == -1) {
                            text += wire::DecodeText(row[i].bytes);
                        } else if (auto v = wire::DecodeInt(row[i].bytes); v.ok()) {
                            text += std::to_string(v.value());
                        }
                        text += ' ';
                    }
                    text += '\n';
                }
            } else if (type == wire::ServerFrameType::kComplete) {
                if (!parse_ok || !bind_ok) return "ERR completed without its S_PARSE_OK/S_BIND_OK";
                // A one-line answer (a write's) is the tag
                // itself, carried in this frame's payload.
                if (text.empty()) {
                    wire::PayloadReader r(f->payload);
                    auto tag = r.Text();
                    if (tag.has_value() && tag->has_value()) text = **tag;
                }
                return text;
            }
        }
    }

    int fd_;
    wire::FrameDecoder decoder_;
};

}  // namespace

// **A peer answers with the volume's own image**, asked of the peer on its
// own reactor: a dispatcher is its core's reactor's alone
// (`sched/scheduler.hpp`'s threading block), so once `Start()` has put the
// peer on a thread of its own the test thread reaches it only over a
// session, which the placer puts on core 1.
TEST_F(ExpeditorTest, APeerAnswersWithTheVolumesOwnImage) {
    Expeditor::Config config = ConfigAt(/*cores=*/2);
    ScriptedPlacer placer;
    placer.target = 1;
    config.transaction_placer = &placer;
    auto opened = Expeditor::Open(config, /*now_unix_seconds=*/1000);
    ASSERT_TRUE(opened.ok()) << opened.status().message();
    Expeditor& db = *opened.value();
    ASSERT_TRUE(Started(db.Start()));
    KwpClient client(config.port);
    RunningInstance running(db, config.debug_text_port);
    ASSERT_TRUE(running.Run());
    ASSERT_TRUE(client.Hello());

    // **The superblock image.** A peer used to hold a default-constructed
    // copy, and zero is a legal value of most of its fields - so it reported
    // `wal_topology=per-core` on a single-stream volume and `version=0`
    // beside it (AL-S9). Read through `sys.meta`, the answering core's
    // `SHOW META` field by field; `core` first, because every other field
    // is the peer's only if the session is on it.
    ASSERT_EQ(client.Core(), 1) << "the placer did not put the session on the peer";
    EXPECT_EQ(client.Meta("wal_topology"), "single");
    const std::string version = client.Meta("version");
    EXPECT_FALSE(version.empty() || version == "0") << version;
    const std::string create_time = client.Meta("create_time");
    EXPECT_FALSE(create_time.empty() || create_time == "0") << create_time;
    // The recovery marker: core 0 ran the instance's pass, not this core.
    EXPECT_EQ(client.Meta("recovery_by"), "core0");

    // **The catalog cache.** The peer reads the same catalog through its own
    // cache, and a peer that came up with an empty one answers `NotFound`
    // for relations that exist.
    const std::string tables = client.Run("SHOW TABLES");
    EXPECT_EQ(tables.rfind("ERR", 0), std::string::npos) << tables;
    EXPECT_TRUE(running.Stop().ok());
}

// **Above one core the instance places every transaction with its balancer**
// (BL-S3), unless a test seam is set; at one core nothing is placed.
//
// **The mutation**: wire `placer_` to the seam alone and the two-core half
// reads no `LoadPlacer`.
TEST_F(ExpeditorTest, AboveOneCoreTheBalancerPlacesEveryTransaction) {
    for (const std::uint32_t cores : {2u, 1u}) {
        auto opened = Expeditor::Open(ConfigAt(cores), /*now_unix_seconds=*/1000);
        ASSERT_TRUE(opened.ok()) << opened.status().message();
        ASSERT_TRUE(Started(opened.value()->Start()));
        const TransactionPlacer* placer = opened.value()->transaction_placer();
        if (cores == 1) {
            EXPECT_EQ(placer, nullptr) << "a placer at one core";
        } else {
            EXPECT_NE(dynamic_cast<const LoadPlacer*>(placer), nullptr)
                << "no balancer places the transactions";
        }
    }
}

// Where the port is shared the kernel places each accept, and the handoff
// carries only BL's moves (BL-S3): it exists above one core, and core 0
// routes no accepted socket through it.
TEST_F(ExpeditorTest, WhereThePortIsSharedTheHandoffRoutesNoAccept) {
    Expeditor::Config config = ConfigAt(/*cores=*/2);
    auto opened = Expeditor::Open(config, /*now_unix_seconds=*/1000);
    ASSERT_TRUE(opened.ok()) << opened.status().message();
    Expeditor& db = *opened.value();
    ASSERT_TRUE(Started(db.Start()));
    ASSERT_NE(db.connection_handoff(), nullptr) << "no inbox for a move to cross";
    KwpClient client(config.port);
    RunningInstance running(db, config.debug_text_port);
    ASSERT_TRUE(running.Run());
    ASSERT_TRUE(client.Hello());
    EXPECT_GE(client.Core(), 0);
    EXPECT_EQ(db.connection_handoff()->placed(), 0u) << "core 0 routed an accept it did not need to";
    EXPECT_TRUE(running.Stop().ok());
}

// The head of each autocommit statement is placed, so a session's
// statements run where the placer says, one move per head - and a row
// written on one core is read on the other, since a move carries nothing
// a core owns.
//
// **The mutation**: make `DrainFrames` skip the placer and every core read
// is the accepting one.
TEST_F(ExpeditorTest, EachTransactionsHeadRunsOnTheCoreThePlacerNames) {
    Expeditor::Config config = ConfigAt(/*cores=*/2);
    ScriptedPlacer placer;
    config.transaction_placer = &placer;
    auto opened = Expeditor::Open(config, /*now_unix_seconds=*/1000);
    ASSERT_TRUE(opened.ok()) << opened.status().message();
    Expeditor& db = *opened.value();
    ASSERT_TRUE(Started(db.Start()));
    KwpClient client(config.port);
    RunningInstance running(db, config.debug_text_port);
    ASSERT_TRUE(running.Run());
    ASSERT_TRUE(client.Hello());

    const int accepted = client.Core();
    ASSERT_TRUE(accepted == 0 || accepted == 1) << "SHOW META named no core";
    const int other = 1 - accepted;
    placer.target = other;
    EXPECT_EQ(client.Core(), other) << "the head did not move the session";
    EXPECT_EQ(client.Run("CREATE TABLE bl (id int64, v int64)").substr(0, 7), "CREATED");
    placer.target = accepted;
    EXPECT_EQ(client.Run("INSERT INTO bl VALUES (41)").substr(0, 8), "INSERTED");
    placer.target = other;
    EXPECT_NE(client.Run("SELECT v FROM bl WHERE id = 1").find("41"), std::string::npos)
        << "the row written on the other core is not read here";
    EXPECT_EQ(client.Core(), other);
    EXPECT_TRUE(running.Stop().ok());
}

// **A transaction stays on the core it began on** (BL-R1): the placer is
// asked at `BEGIN`, and not again until a statement finds no transaction
// open. The `[quiet-wrong]` clause - a move inside a transaction runs its
// next statement on a core whose in-flight table does not hold it.
//
// **The mutation**: drop the `in_explicit_txn()` test in `DrainFrames` and
// the statements inside the transaction follow the placer to the other core.
TEST_F(ExpeditorTest, ATransactionStaysOnTheCoreItBeganOn) {
    Expeditor::Config config = ConfigAt(/*cores=*/2);
    ScriptedPlacer placer;
    config.transaction_placer = &placer;
    auto opened = Expeditor::Open(config, /*now_unix_seconds=*/1000);
    ASSERT_TRUE(opened.ok()) << opened.status().message();
    Expeditor& db = *opened.value();
    ASSERT_TRUE(Started(db.Start()));
    KwpClient client(config.port);
    RunningInstance running(db, config.debug_text_port);
    ASSERT_TRUE(running.Run());
    ASSERT_TRUE(client.Hello());
    ASSERT_EQ(client.Run("CREATE TABLE bl (id int64, v int64)").substr(0, 7), "CREATED");

    // `BEGIN` is the head, so it moves the session - and the transaction
    // begins, and stays, on the core it moved to.
    const int accepted_on = client.Core();
    const int began_on = 1 - accepted_on;
    placer.target = began_on;
    ASSERT_EQ(client.Txn(wire::ClientFrameType::kTxnBegin), "TXN_OK");
    const int asked_at_begin = placer.asked.load();
    placer.target = accepted_on;  // every head from here would move
    EXPECT_EQ(client.Core(), began_on) << "a statement inside the transaction moved";
    EXPECT_EQ(client.Run("INSERT INTO bl VALUES (7)").substr(0, 8), "INSERTED");
    EXPECT_EQ(client.Core(), began_on);
    EXPECT_EQ(placer.asked.load(), asked_at_begin) << "the placer was asked inside a transaction";
    ASSERT_EQ(client.Txn(wire::ClientFrameType::kTxnCommit), "TXN_OK");
    // The transaction has ended: the next statement is a head.
    EXPECT_EQ(client.Core(), accepted_on);
    EXPECT_NE(client.Run("SELECT v FROM bl WHERE id = 1").find("7"), std::string::npos)
        << "the committed row is not read on the core the next head moved to";
    EXPECT_TRUE(running.Stop().ok());
}

// **Every core's load is read from any core, and nowhere at one core**
// (BL-S1, BL-R9, `sched/core_load.hpp`): above one core `SHOW META` prints a
// `load_c<k>_*` block for each core, the asking core's counting this
// session and its statements; at one core nothing writes one.
//
// **The mutation**: drop `SetCores` and the two-core half reads no block.
TEST_F(ExpeditorTest, EveryCoresLoadIsReadFromAnyCoreAndNoneAtOneCore) {
    for (const std::uint32_t cores : {2u, 1u}) {
        Expeditor::Config config = ConfigAt(cores);
        ScriptedPlacer stay;  // the session's core is read, so it must not move
        config.transaction_placer = &stay;
        auto opened = Expeditor::Open(config, /*now_unix_seconds=*/1000);
        ASSERT_TRUE(opened.ok()) << opened.status().message();
        Expeditor& db = *opened.value();
        ASSERT_TRUE(Started(db.Start()));
        KwpClient client(config.port);
        RunningInstance running(db, config.debug_text_port);
        ASSERT_TRUE(running.Run());
        ASSERT_TRUE(client.Hello());
        const int core = client.Core();
        if (cores == 1) {
            const std::string load = client.Run("SELECT field FROM sys.meta WHERE section = 'load'");
            ASSERT_EQ(load.rfind("ERR", 0), std::string::npos) << load;
            EXPECT_EQ(load.find("load_c"), std::string::npos) << "a load word at one core";
        } else {
            const std::string mine = "load_c" + std::to_string(core) + "_";
            // Read first: this statement is the session's second head.
            const std::string heads = client.Meta(mine + "heads");
            ASSERT_FALSE(heads.empty());
            EXPECT_GE(std::atoi(heads.c_str()), 2)
                << "the session's two statements were not counted as heads";
            const std::string sessions = client.Meta(mine + "sessions");
            ASSERT_FALSE(sessions.empty());
            EXPECT_GE(std::atoi(sessions.c_str()), 1);
            for (int k = 0; k < 2; ++k) {
                EXPECT_FALSE(client.Meta("load_c" + std::to_string(k) + "_busy_ppm").empty())
                    << "no load block for core " << k;
            }
        }
        EXPECT_TRUE(running.Stop().ok());
    }
}

// **A level runs its transactions on its side of the partition** (BL-S4,
// BL-R2, BL-R4), through the shipped balancer at two cores, where core 0 is
// the batch core: a session that declares `analytic` runs its next
// transaction there, a `normal` one never does while a batch-level session
// lives, a batch session that declares `normal` again returns to the
// interactive core, and the partition lapses with the last batch session.
//
// **The mutation**: read the partition as never active in `Place` and the
// `normal` session may stay on core 0 - the cell then fails whenever the
// kernel accepted it there, so it is repeated over three sessions.
TEST_F(ExpeditorTest, ALevelRunsItsTransactionsOnItsSideOfThePartition) {
    Expeditor::Config config = ConfigAt(/*cores=*/2);
    auto opened = Expeditor::Open(config, /*now_unix_seconds=*/1000);
    ASSERT_TRUE(opened.ok()) << opened.status().message();
    Expeditor& db = *opened.value();
    ASSERT_TRUE(Started(db.Start()));
    RunningInstance running(db, config.debug_text_port);
    ASSERT_TRUE(running.Run());
    KwpClient analyst(config.port);
    KwpClient loader(config.port);
    ASSERT_TRUE(analyst.Hello());
    ASSERT_TRUE(loader.Hello());
    std::vector<std::unique_ptr<KwpClient>> plain;
    for (int i = 0; i < 3; ++i) {
        plain.push_back(std::make_unique<KwpClient>(config.port));
        ASSERT_TRUE(plain.back()->Hello());
    }

    EXPECT_EQ(analyst.Run("SET PRIORITY analytic").rfind("SET priority=analytic", 0), 0u);
    EXPECT_EQ(analyst.Core(), 0) << "an analytic session ran off the batch core";
    EXPECT_EQ(analyst.Meta("batch_sessions"), "1");
    for (auto& p : plain) EXPECT_EQ(p->Core(), 1) << "a normal session ran on the batch core";

    EXPECT_EQ(loader.Run("SET PRIORITY background").rfind("SET priority=background", 0), 0u);
    EXPECT_EQ(loader.Core(), 0);
    EXPECT_EQ(analyst.Run("SET PRIORITY normal").rfind("SET priority=normal", 0), 0u);
    EXPECT_EQ(analyst.Core(), 1) << "a session that declared normal stayed on the batch core";
    EXPECT_EQ(analyst.Meta("batch_cores"), "0");

    EXPECT_EQ(loader.Run("SET PRIORITY normal").rfind("SET priority=normal", 0), 0u);
    EXPECT_EQ(loader.Meta("batch_sessions"), "0") << "the partition outlived its last batch session";
    std::uint64_t partition_moves = 0;
    for (int k = 0; k < 2; ++k) {
        partition_moves += std::strtoull(
            analyst.Meta("load_c" + std::to_string(k) + "_partition_moves_out").c_str(), nullptr,
            10);
    }
    EXPECT_GE(partition_moves, 2u) << "the analyst's move back was not counted as the partition's";
    EXPECT_TRUE(running.Stop().ok());
}

// **At one core a level changes only the slice** (BL-R9): `SET PRIORITY` is
// taken, nothing places the session, and no partition is printed.
TEST_F(ExpeditorTest, AtOneCoreALevelIsTakenAndNoPartitionExists) {
    Expeditor::Config config = ConfigAt(/*cores=*/1);
    auto opened = Expeditor::Open(config, /*now_unix_seconds=*/1000);
    ASSERT_TRUE(opened.ok()) << opened.status().message();
    Expeditor& db = *opened.value();
    ASSERT_TRUE(Started(db.Start()));
    RunningInstance running(db, config.debug_text_port);
    ASSERT_TRUE(running.Run());
    KwpClient client(config.port);
    ASSERT_TRUE(client.Hello());
    EXPECT_EQ(client.Run("SET PRIORITY analytic").rfind("SET priority=analytic", 0), 0u);
    EXPECT_EQ(client.Core(), 0);
    const std::string load = client.Run("SELECT field FROM sys.meta WHERE section = 'load'");
    ASSERT_EQ(load.rfind("ERR", 0), std::string::npos) << load;
    EXPECT_EQ(load.find("batch_"), std::string::npos) << "a partition at one core: " << load;
    EXPECT_EQ(client.Run("SET PRIORITY normal").rfind("SET priority=normal", 0), 0u);
    EXPECT_TRUE(running.Stop().ok());
}

// **A prepared statement is session state, and travels with it** (BL §1.2):
// parsed on one core, bound and executed on the other, with the result it
// gives where it was parsed.
TEST_F(ExpeditorTest, AStatementPreparedOnOneCoreExecutesOnTheOther) {
    Expeditor::Config config = ConfigAt(/*cores=*/2);
    ScriptedPlacer placer;
    config.transaction_placer = &placer;
    auto opened = Expeditor::Open(config, /*now_unix_seconds=*/1000);
    ASSERT_TRUE(opened.ok()) << opened.status().message();
    Expeditor& db = *opened.value();
    ASSERT_TRUE(Started(db.Start()));
    KwpClient client(config.port);
    RunningInstance running(db, config.debug_text_port);
    ASSERT_TRUE(running.Run());
    ASSERT_TRUE(client.Hello());
    ASSERT_EQ(client.Run("CREATE TABLE bl (id int64, v int64)").substr(0, 7), "CREATED");
    ASSERT_EQ(client.Run("INSERT INTO bl VALUES (5)").substr(0, 8), "INSERTED");

    const int parsed_on = client.Core();
    ASSERT_TRUE(client.Prepare("q", "SELECT v FROM bl WHERE id = 1"));
    const std::string here = client.Execute("q");
    EXPECT_NE(here.find('5'), std::string::npos) << here;
    placer.target = 1 - parsed_on;
    EXPECT_EQ(client.Execute("q"), here) << "the statement parsed on the other core answers otherwise";
    EXPECT_EQ(client.Core(), 1 - parsed_on);
    EXPECT_TRUE(running.Stop().ok());
}

// **Bytes the source already read travel with the connection**: two
// statements in one write, the first moving the session - its frames and
// the second statement's are in the source's decoder by then. Both are
// answered, in order, the second where the first moved it.
//
// **The mutation**: clear `decoder` in `MoveConnection` and the second
// answer never comes.
TEST_F(ExpeditorTest, APipelinedStatementTravelsWithTheConnectionThatMoved) {
    Expeditor::Config config = ConfigAt(/*cores=*/2);
    ScriptedPlacer placer;
    config.transaction_placer = &placer;
    auto opened = Expeditor::Open(config, /*now_unix_seconds=*/1000);
    ASSERT_TRUE(opened.ok()) << opened.status().message();
    Expeditor& db = *opened.value();
    ASSERT_TRUE(Started(db.Start()));
    KwpClient client(config.port);
    RunningInstance running(db, config.debug_text_port);
    ASSERT_TRUE(running.Run());
    ASSERT_TRUE(client.Hello());

    const int other = 1 - client.Core();
    placer.target = other;
    const std::string core = "SELECT value FROM sys.meta WHERE field = 'core'";
    const auto [first, second] = client.RunTwo(core, core);
    EXPECT_EQ(first, std::to_string(other) + " \n") << first;
    EXPECT_EQ(second, std::to_string(other) + " \n") << second;
    EXPECT_TRUE(running.Stop().ok());
}

// ---- AN-R14: the transaction lifetime ceiling, instance-wide ---------------
//
// `docs/spec/txn.md` §1. An explicit transaction older than
// `txn_lifetime_ceiling_ms`, counted from its `BEGIN`, is rolled back by
// the listener's sweep, and the client learns it at its next statement. Run
// on a real instance over the debug text port because the sweep is the
// listener's and the key is the Expeditor's: a dispatcher-level cell would
// test neither.
//
// **Two bounds, and the ceiling is sized for the tighter one.** Each cell's
// setup - at most three statement round trips after its `BEGIN`, in the
// in-flight cell - must finish inside one ceiling, or a setup assertion
// meets the refusal; 1 s is that budget on a loaded `-j8` Debug host. Every
// assertion after it is a lower bound the sweep cannot beat (it never fires
// before the ceiling) or an outcome three ceilings on, where the sweep has
// had eight ticks to act.

constexpr std::uint64_t kCellCeilingMs = 1000;
constexpr auto kWellPastTheCeiling = std::chrono::milliseconds(3 * kCellCeilingMs);

bool Refused(const std::string& reply) {
    return reply.rfind("ERR", 0) == 0 && reply.find("lifetime ceiling") != std::string::npos;
}

TEST_F(ExpeditorTest, AnIdleTransactionPastItsLifetimeIsRolledBackAndItsNextStatementIsTold) {
    Expeditor::Config config = ConfigAt(/*cores=*/1);
    config.txn_lifetime_ceiling_ns = kCellCeilingMs * 1'000'000ULL;
    auto opened = Expeditor::Open(config, /*now_unix_seconds=*/1000);
    ASSERT_TRUE(opened.ok()) << opened.status().message();
    ASSERT_TRUE(Started(opened.value()->Start()));
    RunningInstance running(*opened.value(), config.debug_text_port);
    ASSERT_TRUE(running.Run());
    const int fd = running.client();

    ASSERT_EQ(SendLine(fd, "CREATE TABLE t (id int64, v int64)").rfind("CREATED", 0), 0u);
    ASSERT_EQ(SendLine(fd, "BEGIN").rfind("BEGIN", 0), 0u);
    ASSERT_EQ(SendLine(fd, "INSERT INTO t VALUES (1, 10)").rfind("INSERTED", 0), 0u);
    std::this_thread::sleep_for(kWellPastTheCeiling);

    // Every statement but the way out is refused, and says why.
    const std::string next = SendLine(fd, "SELECT * FROM t");
    EXPECT_TRUE(Refused(next)) << next;
    // **COMMIT above all**: answering it OK over writes the server already
    // undid would be a wrong answer, not a refusal.
    const std::string commit = SendLine(fd, "COMMIT");
    EXPECT_TRUE(Refused(commit)) << commit;
    EXPECT_EQ(SendLine(fd, "ROLLBACK").rfind("ROLLBACK trx_id=", 0), 0u);

    // The insert is gone, and the session is in autocommit again.
    const std::string gone = SendLine(fd, "SELECT * FROM t WHERE id = 1");
    ASSERT_EQ(gone.rfind("ERR", 0), std::string::npos) << gone;
    EXPECT_EQ(gone.find("10"), std::string::npos)
        << "the swept transaction's insert survived its rollback: " << gone;
    EXPECT_EQ(SendLine(fd, "INSERT INTO t VALUES (2, 20)").rfind("INSERTED", 0), 0u);
    EXPECT_TRUE(running.Stop().ok());
}

TEST_F(ExpeditorTest, AReadOnlyTransactionPastItsLifetimeIsEndedAndItsNextStatementIsTold) {
    // CS: a `READ ONLY` transaction has no id to stamp the sweep with, and
    // its lease holds the horizon as a writer's view does. **The
    // mutation**: key the stamp on the transaction's id again, and this
    // transaction is never swept - the SELECT after the sleep answers.
    Expeditor::Config config = ConfigAt(/*cores=*/1);
    config.txn_lifetime_ceiling_ns = kCellCeilingMs * 1'000'000ULL;
    auto opened = Expeditor::Open(config, /*now_unix_seconds=*/1000);
    ASSERT_TRUE(opened.ok()) << opened.status().message();
    ASSERT_TRUE(Started(opened.value()->Start()));
    RunningInstance running(*opened.value(), config.debug_text_port);
    ASSERT_TRUE(running.Run());
    const int fd = running.client();

    ASSERT_EQ(SendLine(fd, "CREATE TABLE t (id int64, v int64)").rfind("CREATED", 0), 0u);
    ASSERT_EQ(SendLine(fd, "BEGIN READ ONLY"),
              "BEGIN trx_id=none isolation=read committed access=read only");
    std::this_thread::sleep_for(kWellPastTheCeiling);

    const std::string next = SendLine(fd, "SELECT * FROM t");
    EXPECT_TRUE(Refused(next)) << next;
    EXPECT_NE(next.find("trx_id=none"), std::string::npos) << next;
    const std::string commit = SendLine(fd, "COMMIT");
    EXPECT_TRUE(Refused(commit)) << commit;
    EXPECT_EQ(SendLine(fd, "ROLLBACK"), "ROLLBACK trx_id=none");
    EXPECT_EQ(SendLine(fd, "INSERT INTO t VALUES (1, 10)").rfind("INSERTED", 0), 0u)
        << "the session did not return to autocommit";
    EXPECT_TRUE(running.Stop().ok());
}

TEST_F(ExpeditorTest, ALockingReadsClaimEndsAtTheLifetimeCeiling) {
    // DC: a claim is the transaction's, held to its decide - and a holder
    // that never decides is decided for at the ceiling, so a row locked by
    // `SELECT ... FOR UPDATE` is not held for good. **The mutation**: a
    // sweep that skips a transaction with an empty trail, and the UPDATE
    // below is refused at the lock family's fault net every time.
    Expeditor::Config config = ConfigAt(/*cores=*/1);
    config.txn_lifetime_ceiling_ns = kCellCeilingMs * 1'000'000ULL;
    auto opened = Expeditor::Open(config, /*now_unix_seconds=*/1000);
    ASSERT_TRUE(opened.ok()) << opened.status().message();
    ASSERT_TRUE(Started(opened.value()->Start()));
    RunningInstance running(*opened.value(), config.debug_text_port);
    ASSERT_TRUE(running.Run());
    const int holder = ConnectToLoopback(config.debug_text_port);
    ASSERT_GE(holder, 0);

    ASSERT_EQ(SendLine(holder, "CREATE TABLE t (id int64, v int64)").rfind("CREATED", 0), 0u);
    ASSERT_EQ(SendLine(holder, "INSERT INTO t VALUES (1, 10)").rfind("INSERTED", 0), 0u);
    ASSERT_EQ(SendLine(holder, "BEGIN").rfind("BEGIN", 0), 0u);
    ASSERT_EQ(SendLine(holder, "SELECT v FROM t WHERE id = 1 FOR UPDATE"), "v\\n10");
    std::this_thread::sleep_for(kWellPastTheCeiling);

    // The holder said nothing more, and the row is writable.
    EXPECT_EQ(SendLine(running.client(), "UPDATE t SET v = 11 WHERE id = 1"), "UPDATED 1");
    const std::string next = SendLine(holder, "SELECT v FROM t WHERE id = 1 FOR UPDATE");
    EXPECT_TRUE(Refused(next)) << next;
    EXPECT_EQ(SendLine(holder, "ROLLBACK").rfind("ROLLBACK", 0), 0u);
    ::close(holder);
    EXPECT_TRUE(running.Stop().ok());
}

TEST_F(ExpeditorTest, ABusyTransactionIsRolledBackAtItsLifetimeNotItsIdleness) {
    // AN-R14's cost, stated in `txn.md` §1: a transaction that keeps
    // issuing statements is still ended at its lifetime. **The mutation**:
    // stamp the connection on every statement completion rather than once
    // per transaction, which is a bound on idleness, and this cell's
    // statements - 30 ms apart - are never refused.
    Expeditor::Config config = ConfigAt(/*cores=*/1);
    config.txn_lifetime_ceiling_ns = kCellCeilingMs * 1'000'000ULL;
    auto opened = Expeditor::Open(config, /*now_unix_seconds=*/1000);
    ASSERT_TRUE(opened.ok()) << opened.status().message();
    ASSERT_TRUE(Started(opened.value()->Start()));
    RunningInstance running(*opened.value(), config.debug_text_port);
    ASSERT_TRUE(running.Run());
    // A second connection for the transaction, closed without a ROLLBACK
    // once it is swept, so the close path meets an expired session; the
    // PING after it shows only that the instance survived, not that the
    // close was handled first.
    const int fd = ConnectToLoopback(config.debug_text_port);
    ASSERT_GE(fd, 0);

    ASSERT_EQ(SendLine(fd, "CREATE TABLE t (id int64, v int64)").rfind("CREATED", 0), 0u);
    const auto began = std::chrono::steady_clock::now();
    ASSERT_EQ(SendLine(fd, "BEGIN").rfind("BEGIN", 0), 0u);
    std::string reply;
    int statements = 0;
    while (std::chrono::steady_clock::now() - began < std::chrono::seconds(10)) {
        reply = SendLine(fd, "SELECT * FROM t");
        if (Refused(reply)) break;
        ASSERT_EQ(reply.rfind("ERR", 0), std::string::npos) << reply;
        ++statements;
        std::this_thread::sleep_for(std::chrono::milliseconds(30));
    }
    const auto refused_after = std::chrono::steady_clock::now() - began;
    ASSERT_TRUE(Refused(reply)) << "a transaction issuing a statement every 30 ms ran for 10 s "
                                   "under a " << kCellCeilingMs << " ms lifetime ceiling ("
                                << statements << " statements): " << reply;
    EXPECT_GE(refused_after, std::chrono::milliseconds(kCellCeilingMs))
        << "the sweep ended the transaction before its lifetime";
    ::close(fd);

    EXPECT_EQ(SendLine(running.client(), "PING"), "PONG");
    EXPECT_TRUE(running.Stop().ok());
}

TEST_F(ExpeditorTest, ADdlInsideAnExplicitTransactionIsRolledBackWithIt) {
    // The operator's ruling of 2026-10-12: AN-R14's DDL exemption does not
    // cover an explicit transaction. Such a transaction holds its relation
    // `X`, so left open it blocks every writer of it, which is the case the
    // ceiling exists for. The relation is gone after the sweep, and its
    // name is free.
    Expeditor::Config config = ConfigAt(/*cores=*/1);
    config.txn_lifetime_ceiling_ns = kCellCeilingMs * 1'000'000ULL;
    auto opened = Expeditor::Open(config, /*now_unix_seconds=*/1000);
    ASSERT_TRUE(opened.ok()) << opened.status().message();
    ASSERT_TRUE(Started(opened.value()->Start()));
    RunningInstance running(*opened.value(), config.debug_text_port);
    ASSERT_TRUE(running.Run());
    const int fd = running.client();

    ASSERT_EQ(SendLine(fd, "BEGIN").rfind("BEGIN", 0), 0u);
    ASSERT_EQ(SendLine(fd, "CREATE TABLE d (id int64, v int64)").rfind("CREATED", 0), 0u);
    std::this_thread::sleep_for(kWellPastTheCeiling);

    const std::string next = SendLine(fd, "INSERT INTO d VALUES (1, 1)");
    EXPECT_TRUE(Refused(next)) << next;
    EXPECT_EQ(SendLine(fd, "ROLLBACK").rfind("ROLLBACK trx_id=", 0), 0u);
    const std::string created = SendLine(fd, "CREATE TABLE d (id int64, v int64)");
    EXPECT_EQ(created.rfind("CREATED", 0), 0u)
        << "the swept transaction's CREATE TABLE still holds its name: " << created;
    EXPECT_TRUE(running.Stop().ok());
}

TEST_F(ExpeditorTest, AClosedConnectionGivesUpItsAdvisoryLockAndItsWaitForOne) {
    // TXN-AC-001 H3: closed while it holds the key, and closed while it waits
    // for it, whose statement must end for its teardown to run at all. The
    // sweep's end is `ALockingReadsClaimEndsAtTheLifetimeCeiling`'s: the same rollback.
    Expeditor::Config config = ConfigAt(/*cores=*/1);
    auto opened = Expeditor::Open(config, /*now_unix_seconds=*/1000);
    ASSERT_TRUE(opened.ok()) << opened.status().message();
    ASSERT_TRUE(Started(opened.value()->Start()));
    RunningInstance running(*opened.value(), config.debug_text_port);
    ASSERT_TRUE(running.Run());
    const int reader = running.client();
    const int holder = ConnectToLoopback(config.debug_text_port);
    const int waiter = ConnectToLoopback(config.debug_text_port);
    ASSERT_GE(holder, 0);
    ASSERT_GE(waiter, 0);
    const auto shows = [&](const std::string& want) {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
        std::string seen;
        do {
            seen = SendLine(reader, "SELECT class, id, waiters FROM sys.advisory_locks");
            if (seen == want) return true;
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        } while (std::chrono::steady_clock::now() < deadline);
        ADD_FAILURE() << "never " << want << "; last " << seen;
        return false;
    };
    ASSERT_EQ(SendLine(holder, "BEGIN").rfind("BEGIN", 0), 0u);
    ASSERT_EQ(SendLine(holder, "LOCK ADVISORY 7, 42"), "LOCK ADVISORY");
    ASSERT_EQ(SendLine(waiter, "BEGIN").rfind("BEGIN", 0), 0u);
    const std::string ask = "LOCK ADVISORY 7, 42 WAIT 60000 MS\n";
    ASSERT_EQ(::send(waiter, ask.data(), ask.size(), 0), static_cast<ssize_t>(ask.size()));
    ASSERT_TRUE(shows("class,id,waiters\\n7,42,1"));

    ::close(waiter);
    EXPECT_TRUE(shows("class,id,waiters\\n7,42,0")) << "a closed connection still waits";
    ::close(holder);
    EXPECT_TRUE(shows("class,id,waiters")) << "a closed connection still holds";
    EXPECT_TRUE(running.Stop().ok());
}

TEST_F(ExpeditorTest, AStatementInFlightPastTheCeilingRunsToItsEnd) {
    // The sweep defers a connection with a statement in flight; it does
    // not interrupt it. B begins first and parks on a row A holds, so B is
    // past its ceiling while in flight; A, past its own a moment later and
    // idle, is swept, which releases the row; B's UPDATE then completes
    // normally, and B is swept at the next tick after it. **The mutation**:
    // drop the `in_flight` skip, and the sweep rolls B back under its
    // parked statement.
    Expeditor::Config config = ConfigAt(/*cores=*/1);
    config.txn_lifetime_ceiling_ns = kCellCeilingMs * 1'000'000ULL;
    // Far past the ceiling, so B's wait ends at A's rollback and never at
    // the lock family's fault net.
    config.lock_wait_fault_net_ns = 30ULL * 1'000'000'000ULL;
    auto opened = Expeditor::Open(config, /*now_unix_seconds=*/1000);
    ASSERT_TRUE(opened.ok()) << opened.status().message();
    ASSERT_TRUE(Started(opened.value()->Start()));
    RunningInstance running(*opened.value(), config.debug_text_port);
    ASSERT_TRUE(running.Run());
    const int a = ConnectToLoopback(config.debug_text_port);
    const int b = ConnectToLoopback(config.debug_text_port);
    ASSERT_GE(a, 0);
    ASSERT_GE(b, 0);

    ASSERT_EQ(SendLine(a, "CREATE TABLE t (id int64, v int64)").rfind("CREATED", 0), 0u);
    ASSERT_EQ(SendLine(a, "INSERT INTO t VALUES (1, 10)").rfind("INSERTED", 0), 0u);
    ASSERT_EQ(SendLine(b, "BEGIN").rfind("BEGIN", 0), 0u);
    ASSERT_EQ(SendLine(a, "BEGIN").rfind("BEGIN", 0), 0u);
    ASSERT_EQ(SendLine(a, "UPDATE t SET v = 11 WHERE id = 1").rfind("UPDATED 1", 0), 0u);

    // Parks on A's row until A is swept, so its reply is the whole proof.
    const std::string parked = SendLine(b, "UPDATE t SET v = 12 WHERE id = 1");
    EXPECT_EQ(parked.rfind("UPDATED 1", 0), 0u)
        << "the sweep interrupted a statement in flight: " << parked;
    std::this_thread::sleep_for(kWellPastTheCeiling);
    const std::string after = SendLine(b, "SELECT * FROM t");
    EXPECT_TRUE(Refused(after)) << "B was not swept once its statement ended: " << after;
    EXPECT_TRUE(Refused(SendLine(a, "SELECT * FROM t")));
    EXPECT_EQ(SendLine(a, "ROLLBACK").rfind("ROLLBACK trx_id=", 0), 0u);
    EXPECT_EQ(SendLine(b, "ROLLBACK").rfind("ROLLBACK trx_id=", 0), 0u);
    // Both rolled back: the row is as it was before either.
    const std::string row = SendLine(a, "SELECT * FROM t WHERE id = 1");
    EXPECT_NE(row.find("10"), std::string::npos) << row;
    ::close(a);
    ::close(b);
    EXPECT_TRUE(running.Stop().ok());
}

TEST_F(ExpeditorTest, TheSweepAClosedConnectionAndTheClientEachCountTheirOwnRollback) {
    // DF-Q13 (a): the listener's sweep and its close path dispatch the
    // client's own `ROLLBACK`, so each names its cause first. **The
    // mutation**: drop either `set_rollback_cause` in `tcp_server.cpp`, and
    // that rollback is counted as the client's.
    Expeditor::Config config = ConfigAt(/*cores=*/1);
    config.txn_lifetime_ceiling_ns = kCellCeilingMs * 1'000'000ULL;
    auto opened = Expeditor::Open(config, /*now_unix_seconds=*/1000);
    ASSERT_TRUE(opened.ok()) << opened.status().message();
    ASSERT_TRUE(Started(opened.value()->Start()));
    RunningInstance running(*opened.value(), config.debug_text_port);
    ASSERT_TRUE(running.Run());
    const int reader = running.client();
    const int swept = ConnectToLoopback(config.debug_text_port);
    const int closed = ConnectToLoopback(config.debug_text_port);
    ASSERT_GE(swept, 0);
    ASSERT_GE(closed, 0);

    const auto count = [&](std::string_view field) {
        const auto value =
            testing_view::MetaField(SendLine(reader, "SELECT * FROM sys.meta"), field);
        EXPECT_TRUE(value.has_value()) << field;
        return std::stoull(value.value_or("0"));
    };
    ASSERT_EQ(SendLine(reader, "CREATE TABLE t (id int64, v int64)").rfind("CREATED", 0), 0u);
    const std::uint64_t rollbacks = count("rollbacks");
    const std::uint64_t ceiling = count("ceiling_rollbacks");
    const std::uint64_t closes = count("close_rollbacks");
    const std::uint64_t aborts = count("aborts");

    // A connection that goes away with a transaction open.
    ASSERT_EQ(SendLine(closed, "BEGIN").rfind("BEGIN", 0), 0u);
    ASSERT_EQ(SendLine(closed, "INSERT INTO t VALUES (1, 10)").rfind("INSERTED", 0), 0u);
    ::close(closed);
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    while (count("close_rollbacks") == closes && std::chrono::steady_clock::now() < deadline) {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    EXPECT_EQ(count("close_rollbacks"), closes + 1);

    // A transaction past its lifetime: the sweep's, and the client's
    // `ROLLBACK` after it ends nothing and is not counted.
    ASSERT_EQ(SendLine(swept, "BEGIN").rfind("BEGIN", 0), 0u);
    ASSERT_EQ(SendLine(swept, "INSERT INTO t VALUES (2, 20)").rfind("INSERTED", 0), 0u);
    std::this_thread::sleep_for(kWellPastTheCeiling);
    EXPECT_EQ(count("ceiling_rollbacks"), ceiling + 1);
    EXPECT_EQ(SendLine(swept, "ROLLBACK").rfind("ROLLBACK trx_id=", 0), 0u);
    EXPECT_EQ(count("ceiling_rollbacks"), ceiling + 1);
    EXPECT_EQ(count("rollbacks"), rollbacks) << "a ROLLBACK that ended nothing was counted";

    // The client's own.
    ASSERT_EQ(SendLine(swept, "BEGIN").rfind("BEGIN", 0), 0u);
    ASSERT_EQ(SendLine(swept, "ROLLBACK").rfind("ROLLBACK trx_id=", 0), 0u);
    EXPECT_EQ(count("rollbacks"), rollbacks + 1);
    EXPECT_EQ(count("close_rollbacks"), closes + 1);
    EXPECT_EQ(count("aborts"), aborts);
    ::close(swept);
    EXPECT_TRUE(running.Stop().ok());
}

// ---- ON CONFLICT DO UPDATE through a whole instance (CG-S1) -----------------

// **Each arm runs every consumer of its write path** (CG-R1): the update arm
// UPDATE's - the Transition's edge, the forward fk check on an assigned
// column, the assertion's departure and arrival, the unique check on a moved
// key, the Cabin witness - and the insert arm INSERT's.
TEST_F(ExpeditorTest, OnConflictDoUpdateRunsEveryConsumerOfItsArm) {
    Expeditor::Config config = ConfigAt(/*cores=*/1);
    auto opened = Expeditor::Open(config, /*now_unix_seconds=*/1000);
    ASSERT_TRUE(opened.ok()) << opened.status().message();
    Expeditor& db = *opened.value();
    ASSERT_TRUE(Started(db.Start()));
    RunningInstance running(db, config.debug_text_port);
    ASSERT_TRUE(running.Run());
    KwpClient c(config.port);
    ASSERT_TRUE(c.Hello());
    const auto ok = [&](const std::string& sql) {
        const std::string r = c.Run(sql);
        EXPECT_NE(r.rfind("ERR", 0), 0u) << sql << " -> " << r;
    };
    const auto refused = [&](const std::string& sql, const std::string& needle) {
        const std::string r = c.Run(sql);
        EXPECT_EQ(r.rfind("ERR", 0), 0u) << sql << " -> " << r;
        EXPECT_NE(r.find(needle), std::string::npos) << sql << " -> " << r;
    };
    ok("CREATE TABLE acct (id int64, name varchar(16), bal int64) BTREE");
    ok("CREATE UNIQUE INDEX acct_name ON acct (name)");
    ok("INSERT INTO acct VALUES (1, 'alice', 10), (2, 'bob', 20)");
    ok("CREATE TABLE ord (id int64, acct int64 REFERENCES acct, status varchar(16), amt int64) "
       "BTREE");
    ok("CREATE TRANSITION ord_status ON ord(status) ON INSERT ('NEW') "
       "ON UPDATE ('NEW' => 'CHECKED', 'CHECKED' => 'FINALIZED')");
    ok("INSERT INTO ord VALUES (10, 1, 'NEW', 5), (11, 1, 'NEW', 6), (12, 2, 'NEW', 7)");
    ok("CREATE ASSERTION two_per_acct ON ord GROUP BY (acct) CHECK COUNT(*) <= 2");
    ok("CREATE CABIN ON ord(status)");

    // The Transition: NEW => FINALIZED is no edge; NEW => CHECKED is. The
    // insert arm takes ON INSERT's initial set.
    refused("INSERT INTO ord VALUES (10, 1, 'FINALIZED', 5) ON CONFLICT (id) DO UPDATE "
            "SET status = EXCLUDED.status",
            "'NEW' => 'FINALIZED' is not a declared edge");
    ok("INSERT INTO ord VALUES (11, 1, 'CHECKED', 6) ON CONFLICT (id) DO UPDATE "
       "SET status = EXCLUDED.status");
    refused("INSERT INTO ord VALUES (13, 2, 'CHECKED', 1) ON CONFLICT (id) DO UPDATE "
            "SET status = EXCLUDED.status",
            "may not be inserted in state 'CHECKED'");
    // The fk on the column the arm assigns.
    refused("INSERT INTO ord VALUES (12, 99, 'NEW', 7) ON CONFLICT (id) DO UPDATE "
            "SET acct = EXCLUDED.acct",
            "references row id=99 of 'acct', which does not exist");
    // The assertion: acct 1 holds two rows, so moving a third in is refused.
    refused("INSERT INTO ord VALUES (12, 1, 'NEW', 7) ON CONFLICT (id) DO UPDATE "
            "SET acct = EXCLUDED.acct",
            "COUNT(*) would exceed bound 2");
    EXPECT_NE(c.Run("SELECT acct FROM ord WHERE id = 12").find('2'), std::string::npos);
    // The unique check on the key the arm moves.
    refused("INSERT INTO acct VALUES (2, 'alice', 0) ON CONFLICT (id) DO UPDATE "
            "SET name = EXCLUDED.name",
            "alice");
    // The Cabin witnessed the arm's write: the set for CHECKED holds 11.
    const std::string checked = c.Run("SELECT id FROM ord WHERE status = 'CHECKED'");
    EXPECT_NE(checked.find("11"), std::string::npos) << checked;
    EXPECT_EQ(checked.find("10"), std::string::npos) << checked;
    // Rows written by the arms stand; refused ones changed nothing.
    const std::string all = c.Run("SELECT id, acct, status FROM ord ORDER BY id");
    EXPECT_NE(all.find("10 1 NEW"), std::string::npos) << all;
    EXPECT_NE(all.find("11 1 CHECKED"), std::string::npos) << all;
    EXPECT_NE(all.find("12 2 NEW"), std::string::npos) << all;
    EXPECT_EQ(all.find("13"), std::string::npos) << all;
    EXPECT_TRUE(running.Stop().ok());
}

// **A live row the statement's view does not see is neither inserted nor
// updated silently** (CG-S0 reading 1, `[quiet-wrong]`): under REPEATABLE
// READ the view is the transaction's, a key another session inserts and
// commits after it is placed - so the insert arm may not take it - and
// invisible - so the update arm writes nothing. The statement is refused,
// retryably, and the row is as the other session left it.
//
// **The mutation**: drop the `rows_affected == 0` refusal in
// `InsertOnConflict` and the statement answers `rows=1` having written
// nothing.
TEST_F(ExpeditorTest, OnConflictDoUpdateRefusesARowItsViewCannotSee) {
    Expeditor::Config config = ConfigAt(/*cores=*/1);
    auto opened = Expeditor::Open(config, /*now_unix_seconds=*/1000);
    ASSERT_TRUE(opened.ok()) << opened.status().message();
    Expeditor& db = *opened.value();
    ASSERT_TRUE(Started(db.Start()));
    RunningInstance running(db, config.debug_text_port);
    ASSERT_TRUE(running.Run());
    KwpClient a(config.port);
    KwpClient b(config.port);
    ASSERT_TRUE(a.Hello());
    ASSERT_TRUE(b.Hello());
    ASSERT_EQ(a.Run("CREATE TABLE w (id int64, v int64) BTREE").rfind("CREATED", 0), 0u);
    ASSERT_EQ(a.Run("SET ISOLATION LEVEL REPEATABLE READ").rfind("ERR", 0), std::string::npos);
    ASSERT_EQ(a.Txn(wire::ClientFrameType::kTxnBegin), "TXN_OK");
    ASSERT_EQ(a.Run("SELECT COUNT(*) FROM w").rfind("ERR", 0), std::string::npos);
    ASSERT_EQ(b.Run("INSERT INTO w VALUES (50, 1)").rfind("INSERTED", 0), 0u);
    const std::string upsert =
        a.Run("INSERT INTO w VALUES (50, 9) ON CONFLICT (id) DO UPDATE SET v = EXCLUDED.v");
    EXPECT_EQ(upsert.rfind("ERR", 0), 0u) << upsert;
    EXPECT_NE(upsert.find("this statement's view does not see"), std::string::npos) << upsert;
    a.Txn(wire::ClientFrameType::kTxnAbort);
    const std::string row = b.Run("SELECT v FROM w WHERE id = 50");
    EXPECT_NE(row.find('1'), std::string::npos) << row;
    EXPECT_EQ(row.find('9'), std::string::npos) << row;
    EXPECT_TRUE(running.Stop().ok());
}

// **A writer of the same key on another core is waited for** (CG §5): the
// arm takes the key's row unit as an UPDATE would, so an upsert meeting an
// open writer on core 1 waits for its commit and then updates the row that
// writer left - its write is not lost and the upsert is not refused.
//
// **The mutation**: give the tuple key arm `TupleKeyPlaced`'s pre-wait
// verdict and the upsert is answered a duplicate instead of waiting.
TEST_F(ExpeditorTest, OnConflictDoUpdateWaitsForAWriterOfItsKeyOnAnotherCore) {
    Expeditor::Config config = ConfigAt(/*cores=*/2);
    ScriptedPlacer placer;
    config.transaction_placer = &placer;
    auto opened = Expeditor::Open(config, /*now_unix_seconds=*/1000);
    ASSERT_TRUE(opened.ok()) << opened.status().message();
    Expeditor& db = *opened.value();
    ASSERT_TRUE(Started(db.Start()));
    RunningInstance running(db, config.debug_text_port);
    ASSERT_TRUE(running.Run());
    KwpClient holder(config.port);
    KwpClient upserter(config.port);
    ASSERT_TRUE(holder.Hello());
    ASSERT_TRUE(upserter.Hello());
    ASSERT_EQ(holder.Run("CREATE TABLE acct (id int64, bal int64) BTREE").rfind("CREATED", 0), 0u);
    ASSERT_EQ(holder.Run("INSERT INTO acct VALUES (1, 100)").rfind("INSERTED", 0), 0u);

    placer.target = 1;
    ASSERT_EQ(holder.Txn(wire::ClientFrameType::kTxnBegin), "TXN_OK");
    ASSERT_EQ(holder.Run("UPDATE acct SET bal = bal + 1 WHERE id = 1").rfind("UPDATED 1", 0), 0u);
    ASSERT_EQ(holder.Core(), 1);
    placer.target = 0;
    std::string upserted;
    std::thread t([&] {
        upserted = upserter.Run(
            "INSERT INTO acct VALUES (1, 10) ON CONFLICT (id) DO UPDATE "
            "SET bal = bal + EXCLUDED.bal");
    });
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    ASSERT_EQ(holder.Txn(wire::ClientFrameType::kTxnCommit), "TXN_OK");
    t.join();
    EXPECT_EQ(upserted.rfind("INSERTED oid=", 0), 0u) << upserted;
    EXPECT_NE(upserted.find(" rows=1"), std::string::npos) << upserted;
    const std::string bal = holder.Run("SELECT bal FROM acct WHERE id = 1");
    EXPECT_NE(bal.find("111"), std::string::npos) << bal;
    EXPECT_TRUE(running.Stop().ok());
}

// **The update arm holds its row, not the relation**: its UPDATE has no
// WHERE, and a WHERE-less UPDATE declares the whole id space - which, held
// to the arm's decide, would make every other writer of the relation wait
// on one open upsert. Another session writes another key while it is open.
//
// **The mutation**: let `UpdateParsed` declare `DeclaredWriteBorrow` for an
// arm and the other session's UPDATE waits out the fault net, refused.
TEST_F(ExpeditorTest, OnConflictDoUpdateHoldsItsRowNotTheRelation) {
    Expeditor::Config config = ConfigAt(/*cores=*/1);
    auto opened = Expeditor::Open(config, /*now_unix_seconds=*/1000);
    ASSERT_TRUE(opened.ok()) << opened.status().message();
    Expeditor& db = *opened.value();
    ASSERT_TRUE(Started(db.Start()));
    RunningInstance running(db, config.debug_text_port);
    ASSERT_TRUE(running.Run());
    KwpClient a(config.port);
    KwpClient b(config.port);
    ASSERT_TRUE(a.Hello());
    ASSERT_TRUE(b.Hello());
    ASSERT_EQ(a.Run("CREATE TABLE acct (id int64, bal int64) BTREE").rfind("CREATED", 0), 0u);
    ASSERT_EQ(a.Run("INSERT INTO acct VALUES (1, 100), (2, 200)").rfind("INSERTED", 0), 0u);
    ASSERT_EQ(a.Txn(wire::ClientFrameType::kTxnBegin), "TXN_OK");
    const std::string upsert =
        a.Run("INSERT INTO acct VALUES (1, 5) ON CONFLICT (id) DO UPDATE SET bal = EXCLUDED.bal");
    ASSERT_EQ(upsert.rfind("INSERTED", 0), 0u) << upsert;
    const std::string other = b.Run("UPDATE acct SET bal = 0 WHERE id = 2");
    EXPECT_EQ(other.rfind("UPDATED 1", 0), 0u) << other;
    ASSERT_EQ(a.Txn(wire::ClientFrameType::kTxnCommit), "TXN_OK");
    EXPECT_TRUE(running.Stop().ok());
}

// ---- DJ-S1: the connection cap and the idle-session timeout, instance-wide --
//
// `docs/spec/protocol.md` §10. `connection_limits_test.cpp` holds the cap and
// the sweep on one listener; these are the halves only an instance has: one
// count for every core's listener, a session that changes core with its seat,
// and the sweep beside a transaction and a statement in flight.

// One `connections` field of `sys.meta`, read over the debug text port -
// whose sessions the cap does not count (DJ-Q2), so the reader is not in
// the number it reads.
std::string ConnectionsField(int text_fd, std::string_view field) {
    return testing_view::MetaField(SendLine(text_fd, "SHOW META"), field).value_or("absent");
}

// Asks until the instance's count of seated sessions reads `want`: a close
// is the reactor's to see, at its next read of that socket.
bool SessionsBecome(int text_fd, std::string_view want) {
    for (int i = 0; i < 400; ++i) {
        if (ConnectionsField(text_fd, "connection_sessions") == want) return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    return false;
}

TEST_F(ExpeditorTest, TheConnectionCapIsOneCountForEveryCore) {
    Expeditor::Config config = ConfigAt(/*cores=*/2);
    config.max_connections = 4;
    ScriptedPlacer placer;
    config.transaction_placer = &placer;
    auto opened = Expeditor::Open(config, /*now_unix_seconds=*/1000);
    ASSERT_TRUE(opened.ok()) << opened.status().message();
    ASSERT_TRUE(Started(opened.value()->Start()));
    RunningInstance running(*opened.value(), config.debug_text_port);
    ASSERT_TRUE(running.Run());
    const int text = running.client();
    EXPECT_EQ(ConnectionsField(text, "max_connections"), "4");
    EXPECT_EQ(ConnectionsField(text, "connection_sessions"), "0")
        << "a debug text session holds no seat";

    // Four sessions, accepted by whichever core the kernel chose for each.
    std::vector<std::unique_ptr<KwpClient>> sessions;
    for (int i = 0; i < 4; ++i) {
        sessions.push_back(std::make_unique<KwpClient>(config.port));
        ASSERT_TRUE(sessions.back()->Hello()) << "session " << i;
    }
    EXPECT_EQ(ConnectionsField(text, "connection_sessions"), "4");

    // **The cap is the instance's**, so the fifth is refused whichever core
    // accepts it - and several are tried, so both cores' listeners are asked.
    for (int i = 0; i < 8; ++i) {
        KwpClient late(config.port);
        EXPECT_FALSE(late.Hello()) << "a session past the cap was served, attempt " << i;
    }
    EXPECT_EQ(ConnectionsField(text, "connection_refusals"), "8");
    EXPECT_EQ(ConnectionsField(text, "connection_sessions"), "4");

    // **A session that changes core keeps its seat**: moved to core 1 and
    // back to core 0, the count does not move, and each core's own
    // `sys.meta` reads the one number.
    for (const int core : {1, 0}) {
        placer.target = core;
        ASSERT_EQ(sessions[0]->Core(), core);
        EXPECT_EQ(sessions[0]->Meta("connection_sessions"), "4") << "asked on core " << core;
    }
    placer.target = -1;

    // A seat given back is a seat again, and the count reaches zero when
    // every session has gone.
    sessions.pop_back();
    ASSERT_TRUE(SessionsBecome(text, "3"));
    KwpClient next(config.port);
    EXPECT_TRUE(next.Hello());
    sessions.clear();
    EXPECT_TRUE(SessionsBecome(text, "1"));
    EXPECT_TRUE(running.Stop().ok());
}

TEST_F(ExpeditorTest, AClientsStopLeavesAWarnLineNamingItsSessionAndPeer) {
    // FN-Q2 (a). A server run at `log_level = warn` that stops says why: a
    // KWP `STOP` logged nothing on core 0 and at `Info` alone on a peer, so
    // the log of a stopped instance named no cause
    // (`docs/inflight/bugs/server-drops-every-connection-mid-mix.md`). Two
    // cores, so the connection's core is the kernel's choice and either
    // listener must leave the line. **The mutation**: log either `STOP` site
    // of `tcp_server.cpp` at `Info`.
    Expeditor::Config config = ConfigAt(/*cores=*/2);
    config.log_level = LogLevel::kWarn;
    config.log_file = "stop.log";  // beside the data file
    auto opened = Expeditor::Open(config, /*now_unix_seconds=*/1000);
    ASSERT_TRUE(opened.ok()) << opened.status().message();
    ASSERT_TRUE(Started(opened.value()->Start()));
    RunningInstance running(*opened.value(), config.debug_text_port);
    ASSERT_TRUE(running.Run());
    {
        KwpClient stopper(config.port);
        ASSERT_TRUE(stopper.Hello());
        (void)stopper.Run("STOP");
    }
    ASSERT_TRUE(running.Stop().ok());
    opened.value().reset();

    std::ifstream in(config.LogPath());
    ASSERT_TRUE(in.is_open()) << config.LogPath();
    const std::string log((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    const std::size_t at = log.find("STOP from fd=");
    ASSERT_NE(at, std::string::npos) << log;
    const std::string line = log.substr(at, log.find('\n', at) - at);
    EXPECT_NE(line.find(" session="), std::string::npos) << line;
    EXPECT_NE(line.find(" peer=127.0.0.1:"), std::string::npos) << line;
    // The stop was named, so the shutdown tail adds no line of its own.
    EXPECT_EQ(log.find("stopped by no signal"), std::string::npos) << log;
}

TEST_F(ExpeditorTest, TheIdleTimeoutLeavesAnOpenTransactionAndARunningStatementAlone) {
    // DJ-R3. A second of idleness - under what the file admits, so that a
    // cell can wait it out - beside a lock wait of three: the waiter is in
    // flight for three timeouts and the holder inside its transaction for
    // as long, and neither is the sweep's. **The mutation**: drop
    // `in_flight` or the transaction from `CloseIdleSessions`' test, and the
    // waiter's answer or the holder's COMMIT is a hangup.
    constexpr std::uint64_t kIdleNs = 1'000'000'000ULL;
    Expeditor::Config config = ConfigAt(/*cores=*/1);
    config.idle_session_timeout_ns = kIdleNs;
    config.lock_wait_fault_net_ns = 3 * kIdleNs;
    auto opened = Expeditor::Open(config, /*now_unix_seconds=*/1000);
    ASSERT_TRUE(opened.ok()) << opened.status().message();
    ASSERT_TRUE(Started(opened.value()->Start()));
    RunningInstance running(*opened.value(), config.debug_text_port);
    ASSERT_TRUE(running.Run());

    KwpClient holder(config.port);
    ASSERT_TRUE(holder.Hello());
    ASSERT_EQ(holder.Run("CREATE TABLE acct (id int64, bal int64) BTREE").rfind("CREATED", 0), 0u);
    ASSERT_EQ(holder.Run("INSERT INTO acct VALUES (1, 100)").rfind("INSERTED", 0), 0u);
    ASSERT_EQ(holder.Txn(wire::ClientFrameType::kTxnBegin), "TXN_OK");
    ASSERT_EQ(holder.Run("UPDATE acct SET bal = 1 WHERE id = 1").rfind("UPDATED 1", 0), 0u);

    // Idle from here on: it says hello and runs nothing.
    KwpClient bystander(config.port);
    ASSERT_TRUE(bystander.Hello());

    // Parks on the holder's row until the fault net refuses it.
    KwpClient waiter(config.port);
    ASSERT_TRUE(waiter.Hello());
    const std::string waited = waiter.Run("UPDATE acct SET bal = 2 WHERE id = 1");
    ASSERT_EQ(waited.rfind("ERR", 0), 0u) << waited;
    EXPECT_NE(waited, "ERR hung up") << "a statement in flight was closed as idle";
    EXPECT_EQ(waited.find("idle_session_timeout_s"), std::string::npos) << waited;

    // The holder sat three timeouts inside its transaction and is served.
    EXPECT_EQ(holder.Txn(wire::ClientFrameType::kTxnCommit), "TXN_OK");

    // The bystander held nothing for as long: told why, and closed.
    const std::string told = bystander.Goodbye();
    EXPECT_NE(told.find("idle_session_timeout_s = 1"), std::string::npos) << told;

    // And the other two go the same way once they too hold nothing.
    EXPECT_NE(holder.Goodbye().find("idle_session_timeout_s"), std::string::npos);
    EXPECT_NE(waiter.Goodbye().find("idle_session_timeout_s"), std::string::npos);
    const int text = ConnectToLoopback(config.debug_text_port);
    ASSERT_GE(text, 0);
    EXPECT_EQ(ConnectionsField(text, "idle_session_closes"), "3")
        << "the default port's three; the text port's closes are counted nowhere";
    ::close(text);
    // The text client `Run()` opened is closed by the sweep as well: stop
    // through a fresh one.
    const int stopper = ConnectToLoopback(config.debug_text_port);
    ASSERT_GE(stopper, 0);
    (void)SendLine(stopper, "STOP");
    ::close(stopper);
}

// ---- DJ-S3: a transaction's head waits for an in-flight slot --------------
//
// `docs/spec/txn.md` §4.1 (the in-flight tables). A core publishes 1,024
// open transactions; the 1,025th `BEGIN`, or an autocommit write, waits for
// a slot under `res.txn_slot` and runs again when one frees, and is refused
// at the fault net as before when none does. **The mutation**: drop the
// park in `DispatchAsync`, and the late `BEGIN` is refused at once.

TEST_F(ExpeditorTest, ABeginPastTheCoresSlotsWaitsForOneAndIsAdmittedWhenOneFrees) {
    Expeditor::Config config = ConfigAt(/*cores=*/1);
    config.lock_wait_fault_net_ns = 5ULL * 1'000'000'000ULL;
    auto opened = Expeditor::Open(config, /*now_unix_seconds=*/1000);
    ASSERT_TRUE(opened.ok()) << opened.status().message();
    ASSERT_TRUE(Started(opened.value()->Start()));
    RunningInstance running(*opened.value(), config.debug_text_port);
    ASSERT_TRUE(running.Run());

    KwpClient setup(config.port);
    ASSERT_TRUE(setup.Hello());
    ASSERT_EQ(setup.Run("CREATE TABLE s (id int64, v int64) BTREE").rfind("CREATED", 0), 0u);

    // Every slot of the one core held.
    std::vector<std::unique_ptr<KwpClient>> holders;
    for (std::uint32_t i = 0; i < txn::kInFlightSlotsPerCore; ++i) {
        holders.push_back(std::make_unique<KwpClient>(config.port));
        ASSERT_TRUE(holders.back()->Hello()) << "holder " << i;
        ASSERT_EQ(holders.back()->Txn(wire::ClientFrameType::kTxnBegin), "TXN_OK") << "holder " << i;
    }

    // A `BEGIN` and an autocommit write past them, each on a thread of its
    // own: both wait.
    KwpClient late_begin(config.port), late_write(config.port);
    ASSERT_TRUE(late_begin.Hello());
    ASSERT_TRUE(late_write.Hello());
    std::string begun, written;
    std::thread a([&] { begun = late_begin.Txn(wire::ClientFrameType::kTxnBegin); });
    std::thread b([&] { written = late_write.Run("INSERT INTO s VALUES (1, 1)"); });
    std::this_thread::sleep_for(std::chrono::milliseconds(300));
    EXPECT_TRUE(begun.empty()) << "the late BEGIN was answered without a slot: " << begun;
    EXPECT_TRUE(written.empty()) << "the late write was answered without a slot: " << written;

    // Two holders end; each slot admits one of the two waiters.
    ASSERT_EQ(holders[0]->Txn(wire::ClientFrameType::kTxnCommit), "TXN_OK");
    ASSERT_EQ(holders[1]->Txn(wire::ClientFrameType::kTxnAbort), "TXN_OK");
    a.join();
    b.join();
    EXPECT_EQ(begun, "TXN_OK");
    EXPECT_EQ(written.rfind("INSERTED", 0), 0u) << written;
    EXPECT_EQ(late_begin.Txn(wire::ClientFrameType::kTxnCommit), "TXN_OK");
    // The waiting write ran once: its re-run is the statement, not a second
    // one.
    EXPECT_EQ(setup.Run("SELECT id FROM s"), "1 \n");

    for (auto& h : holders) (void)h->Txn(wire::ClientFrameType::kTxnAbort);
    EXPECT_TRUE(running.Stop().ok());
}

TEST_F(ExpeditorTest, ABeginThatNoSlotReachesIsRefusedAtTheFaultNet) {
    Expeditor::Config config = ConfigAt(/*cores=*/1);
    config.lock_wait_fault_net_ns = 300ULL * 1'000'000ULL;
    auto opened = Expeditor::Open(config, /*now_unix_seconds=*/1000);
    ASSERT_TRUE(opened.ok()) << opened.status().message();
    ASSERT_TRUE(Started(opened.value()->Start()));
    RunningInstance running(*opened.value(), config.debug_text_port);
    ASSERT_TRUE(running.Run());

    std::vector<std::unique_ptr<KwpClient>> holders;
    for (std::uint32_t i = 0; i < txn::kInFlightSlotsPerCore; ++i) {
        holders.push_back(std::make_unique<KwpClient>(config.port));
        ASSERT_TRUE(holders.back()->Hello()) << "holder " << i;
        ASSERT_EQ(holders.back()->Txn(wire::ClientFrameType::kTxnBegin), "TXN_OK") << "holder " << i;
    }
    KwpClient late(config.port);
    ASSERT_TRUE(late.Hello());
    const auto t0 = std::chrono::steady_clock::now();
    const std::string refused = late.Run("BEGIN");
    const auto waited = std::chrono::steady_clock::now() - t0;
    // The refusal it always was, `RESOURCE_EXHAUSTED` naming the cap.
    EXPECT_NE(refused.find("kInFlightSlotsPerCore"), std::string::npos) << refused;
    EXPECT_GE(waited, std::chrono::milliseconds(250)) << "refused without waiting";

    for (auto& h : holders) (void)h->Txn(wire::ClientFrameType::kTxnAbort);
    EXPECT_TRUE(running.Stop().ok());
}

// PLAN-AE-002-S1 through an assembled instance: each core's own tick drives a
// gather, the engine asks for one by itself, and a stop with a gather running
// and 60 queued waits for none of them.
TEST_F(ExpeditorTest, AColumnGatherRunsOnTheCoresTicksAndAStopWaitsForNone) {
    for (const std::uint32_t cores : {1u, 2u}) {
        Expeditor::Config config = ConfigAt(cores);
        config.data_file += std::to_string(cores);
        config.wal_dir += std::to_string(cores);
        auto opened = Expeditor::Open(config, /*now_unix_seconds=*/1000);
        ASSERT_TRUE(opened.ok()) << opened.status().message();
        ASSERT_TRUE(Started(opened.value()->Start()));
        RunningInstance running(*opened.value(), config.debug_text_port);
        ASSERT_TRUE(running.Run());
        const int fd = running.client();
        const auto published = [&](const std::string& who) {
            const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(60);
            std::string view;
            while (std::chrono::steady_clock::now() < deadline) {
                view = SendLine(fd, "SELECT state, requested_by, core FROM sys.statistics_gathers");
                if (view.find("published," + who) != std::string::npos) return view;
                std::this_thread::sleep_for(std::chrono::milliseconds(200));
            }
            return "none by " + who + ": " + view;
        };
        ASSERT_EQ(SendLine(fd, "CREATE TABLE t (id int64, k int64, v int64)").rfind("CREATED", 0),
                  0u);
        ASSERT_EQ(SendLine(fd, "CREATE INDEX t_k ON t (k)").rfind("ERR", 0), std::string::npos);
        std::string rows = "INSERT INTO t VALUES (1, 1, 1)";
        for (int i = 2; i <= 500; ++i) {
            rows += ", (" + std::to_string(i) + ", " + std::to_string(i % 5) + ", 1)";
        }
        ASSERT_EQ(SendLine(fd, rows).rfind("ERR", 0), std::string::npos);
        const std::string by_engine = published("engine");
        // Never core 0's where another core is (Q6).
        EXPECT_NE(by_engine.find("published,engine," + std::to_string(cores - 1)),
                  std::string::npos)
            << by_engine;
        ASSERT_EQ(SendLine(fd, "GATHER STATISTICS ON t (v)").rfind("QUEUED GATHER", 0), 0u);
        EXPECT_NE(published("user").find("published,user"), std::string::npos);
        for (int i = 0; i < 60; ++i) {
            ASSERT_EQ(SendLine(fd, "GATHER STATISTICS ON t ALL COLUMNS").rfind("QUEUED", 0), 0u);
        }
        EXPECT_NE(SendLine(fd, "SELECT state FROM sys.statistics_gathers").find("queued"),
                  std::string::npos)
            << "nothing waited, so the stop left nothing";
        EXPECT_TRUE(running.Stop().ok());
    }
}

// HA-AA-001-S2. `SHOW META`'s field as a number.
std::uint64_t MetaCount(int client, const std::string& field) {
    const auto text = testing_view::MetaField(SendLine(client, "SHOW META"), field);
    return text ? std::strtoull(text->c_str(), nullptr, 10) : ~std::uint64_t{0};
}

template <typename F>
bool WithinSeconds(int seconds, F done) {
    for (int i = 0; i < seconds * 50; ++i) {
        if (done()) return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    return done();
}

TEST_F(ExpeditorTest, ACommitReachesTheArchiveAtTheSealIntervalWithNoWriteAfterIt) {
    for (const std::uint32_t cores : {1u, 2u}) {
        SCOPED_TRACE(cores);
        const std::filesystem::path run = dir_ / std::to_string(cores);
        const std::filesystem::path archive = run / "archive";
        std::filesystem::create_directories(archive);
        Expeditor::Config config = ConfigAt(cores);
        config.data_file = (run / "kds.db").string();
        config.wal_dir = (run / "wal").string();
        config.archive.archive_dir = archive.string();
        config.wal_seal_interval_ns = 1'000'000'000;
        // Every period taken, so a checkpoint's records follow each seal.
        config.checkpoint_interval_ns = 200'000'000;
        auto opened = Expeditor::Open(config, /*now_unix_seconds=*/1000);
        ASSERT_TRUE(opened.ok()) << opened.status().message();
        Expeditor& db = *opened.value();
        ASSERT_TRUE(Started(db.Start()));
        RunningInstance running(db, config.debug_text_port);
        ASSERT_TRUE(running.Run());
        const int c = running.client();

        ASSERT_NE(SendLine(c, "CREATE TABLE t (id int64, v int64)").rfind("ERR", 0), 0u);
        ASSERT_NE(SendLine(c, "INSERT INTO t VALUES (1, 10)").rfind("ERR", 0), 0u);
        const std::uint64_t held = db.visibility().CommitCeiling() / wal::kDefaultSegmentSize;
        ASSERT_TRUE(WithinSeconds(20, [&] { return db.archiver()->next_segment() > held; }))
            << SendLine(c, "SHOW META");

        // **And then nothing**: a checkpoint's own records are not sealed for,
        // so an instance nobody writes to stops archiving.
        const std::uint64_t seals = MetaCount(c, "wal_archive_age_seals");
        EXPECT_GE(seals, 1u);
        ASSERT_TRUE(WithinSeconds(20, [&] {
            return db.wal().appended_lsn() % wal::kDefaultSegmentSize > wal::kSegmentHeaderSize;
        })) << "no checkpoint followed the seal, so the cell tests nothing";
        std::this_thread::sleep_for(std::chrono::seconds(3));
        EXPECT_EQ(MetaCount(c, "wal_archive_age_seals"), seals);
        EXPECT_TRUE(running.Stop().ok());
    }
}

TEST_F(ExpeditorTest, TheSealIntervalIsCountedFromTheCommitAndNotFromTheStart) {
    const std::filesystem::path archive = dir_ / "archive";
    std::filesystem::create_directories(archive);
    Expeditor::Config config = ConfigAt(/*cores=*/1);
    config.archive.archive_dir = archive.string();
    config.wal_seal_interval_ns = 2'000'000'000;
    auto opened = Expeditor::Open(config, /*now_unix_seconds=*/1000);
    ASSERT_TRUE(opened.ok()) << opened.status().message();
    Expeditor& db = *opened.value();
    ASSERT_TRUE(Started(db.Start()));
    RunningInstance running(db, config.debug_text_port);
    ASSERT_TRUE(running.Run());
    const int c = running.client();
    ASSERT_TRUE(WithinSeconds(20, [&] { return db.archiver()->next_segment() == 1; }));
    // Longer than the interval with no commit in the segment.
    std::this_thread::sleep_for(std::chrono::milliseconds(2'500));
    const std::uint64_t seals = MetaCount(c, "wal_archive_age_seals");
    const auto committed = std::chrono::steady_clock::now();
    ASSERT_NE(SendLine(c, "CREATE TABLE t (id int64, v int64)").rfind("ERR", 0), 0u);
    ASSERT_TRUE(WithinSeconds(
        20, [&] { return MetaCount(c, "wal_archive_age_seals") == seals + 1; }));
    EXPECT_GE(std::chrono::steady_clock::now() - committed, std::chrono::milliseconds(1'500));
    EXPECT_TRUE(running.Stop().ok());
}

TEST_F(ExpeditorTest, AnArchiveThatIsDownIsOwedOneSegmentAndNotOneAnInterval) {
    Expeditor::Config config = ConfigAt(/*cores=*/1);
    config.archive.archive_command = "false";
    config.wal_seal_interval_ns = 1'000'000'000;
    auto opened = Expeditor::Open(config, /*now_unix_seconds=*/1000);
    ASSERT_TRUE(opened.ok()) << opened.status().message();
    Expeditor& db = *opened.value();
    ASSERT_TRUE(Started(db.Start()));
    RunningInstance running(db, config.debug_text_port);
    ASSERT_TRUE(running.Run());
    const int c = running.client();
    ASSERT_NE(SendLine(c, "CREATE TABLE t (id int64, v int64)").rfind("ERR", 0), 0u);
    ASSERT_TRUE(WithinSeconds(20, [&] { return MetaCount(c, "wal_archive_age_seals") == 1; }));
    for (int id = 1; id <= 30; ++id) {
        ASSERT_NE(SendLine(c, "INSERT INTO t VALUES (" + std::to_string(id) + ", 1)")
                      .rfind("ERR", 0),
                  0u);
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    EXPECT_EQ(MetaCount(c, "wal_archive_age_seals"), 1u);
    EXPECT_TRUE(running.Stop().ok());
}

}  // namespace
}  // namespace kds::server
