#include "kds/server/kwp_load_server.hpp"

#include <arpa/inet.h>
#include <limits>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/socket.h>
#include <unistd.h>

#include <algorithm>
#include <chrono>
#include <optional>
#include <string>
#include <thread>

#include <gtest/gtest.h>

#include "descriptor_shortage.hpp"
#include "kds/bootstrap/bootstrap.hpp"
#include "kds/sched/epoll_io_backend.hpp"
#include "kds/server/tcp_server.hpp"
#include "kds/stats/relation_stats.hpp"
#include "kds/storage/in_memory_page_store.hpp"
#include "kds/txn/manager.hpp"
#include "kds/wire/handshake.hpp"
#include "kds/wire/row_codec.hpp"

// KL06 - the KWP v0 load endpoint, end to end over real sockets
// (docs/inflight/in-progress/workplan-kwp-load.md). The text listener rides beside it in every
// test for two reasons: verification reads go through the surface a client
// would use, and its STOP verb is what ends the reactor - KWP v0 has no
// stop of its own, deliberately.

namespace kds::server {
namespace {

int ConnectToLoopback(std::uint16_t port) {
    int fd = ::socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return -1;
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = htons(port);
    for (int attempt = 0; attempt < 50; ++attempt) {
        if (::connect(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == 0) return fd;
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    ::close(fd);
    return -1;
}

std::string SendAndReceiveLine(int fd, const std::string& line);

// Ends the reactor whatever the client thread did: a gtest ASSERT aborts
// the thread's function, and without this the missing STOP would hang the
// whole suite - the failure mode becomes a clean red instead.
struct StopGuard {
    std::uint16_t text_port;
    ~StopGuard() {
        int fd = ConnectToLoopback(text_port);
        if (fd < 0) return;
        SendAndReceiveLine(fd, "STOP");
        ::close(fd);
    }
};

std::string SendAndReceiveLine(int fd, const std::string& line) {
    std::string out = line + "\n";
    ::write(fd, out.data(), out.size());
    std::string response;
    char buf[256];
    while (response.find('\n') == std::string::npos) {
        ssize_t n = ::read(fd, buf, sizeof(buf));
        if (n <= 0) break;
        response.append(buf, static_cast<std::size_t>(n));
    }
    if (!response.empty() && response.back() == '\n') response.pop_back();
    return response;
}

void SendFrame(int fd, wire::ClientFrameType type, std::span<const std::byte> payload) {
    const auto bytes = wire::EncodeFrame(static_cast<std::uint8_t>(type), 0, payload);
    ::write(fd, bytes.data(), bytes.size());
}

// Blocking read until one complete frame closes. Test-side only.
std::optional<wire::DecodedFrame> ReadFrame(int fd, wire::FrameDecoder& decoder) {
    for (;;) {
        if (auto frame = decoder.PopFrame()) return frame;
        std::byte buf[4096];
        ssize_t n = ::read(fd, buf, sizeof(buf));
        if (n <= 0) return std::nullopt;
        if (!decoder.Feed(std::span(buf, static_cast<std::size_t>(n))).ok()) {
            return std::nullopt;
        }
    }
}

class KwpLoadServerTest : public ::testing::Test {
protected:
    void SetUp() override {
        auto boot = bootstrap::BootstrapDatabase(store_, 1000);
        ASSERT_TRUE(boot.ok());
        boot_.emplace(std::move(boot.value()));
        ids_.emplace(boot_->superblock);
        undo_.emplace(store_, /*wal=*/nullptr);
        mgr_.emplace(*ids_, *undo_, store_, /*wal=*/nullptr);
        dispatcher_.emplace(boot_->superblock, boot_->catalog, store_, /*log=*/nullptr,
                            /*clock=*/nullptr, /*wal=*/nullptr, wal::DurabilityClass::kGroup,
                            exec::Budget(), /*recorder=*/nullptr, /*replay_enabled=*/false,
                            /*access_statistics=*/true, /*cabins=*/nullptr, &*mgr_);
    }

    // Both listeners on one reactor - Expeditor::Serve()'s shape - run on
    // the calling thread until the text port's STOP ends it.
    void RunReactor(TcpServer& text, KwpLoadServer& kwp) {
        auto io_backend = sched::EpollIoBackend::Create();
        ASSERT_TRUE(io_backend.ok());
        sched::Scheduler scheduler(clock_, io_backend.value());
        // The load endpoint's tests drive STOP over the newline surface,
        // which since KW-D6's cut-over is `debug_text_port`'s rather than
        // the default: named here so the fixture says which protocol it is
        // speaking rather than relying on a default that has moved.
        text.set_protocol(Protocol::kText);
        ASSERT_TRUE(text.Attach(scheduler, *dispatcher_).ok());
        ASSERT_TRUE(kwp.Attach(scheduler, *dispatcher_).ok());
        scheduler.Run();
        kwp.Detach();
        text.Detach();
    }

    // The client's half of the handshake, shared by every test.
    bool Handshake(int fd, wire::FrameDecoder& decoder) {
        wire::ClientHello hello;
        hello.capabilities = wire::kCapBulkLoad;
        const auto payload = wire::EncodeClientHello(hello);
        SendFrame(fd, wire::ClientFrameType::kHello, payload);
        auto reply = ReadFrame(fd, decoder);
        if (!reply.has_value() ||
            reply->type != static_cast<std::uint8_t>(wire::ServerFrameType::kHello)) {
            return false;
        }
        wire::PayloadReader r(reply->payload);
        return r.U16().value_or(0) == wire::kKwpVersion &&
               (r.U64().value_or(0) & wire::kCapBulkLoad) != 0;
    }

    // Encodes one chunk of `rows` against `schema` - every column, the tuple key
    // first - through the same codec the server decodes with.
    static std::vector<std::byte> Chunk(std::uint64_t load_id, std::uint32_t seq,
                                        const catalog::Schema& schema,
                                        const std::vector<std::vector<parser::AstValue>>& rows) {
        // The codec reads a column's position (column 0 is the Keystone,
        // u64 on the wire), and `Col` leaves it 0, so the copy numbers them.
        catalog::Schema positioned = schema;
        for (std::uint32_t i = 0; i < positioned.columns.size(); ++i) {
            positioned.columns[i].pos = i;
        }
        wire::RowBatchWriter writer;
        for (const auto& row : rows) EXPECT_TRUE(writer.AppendRow(positioned, row).ok());
        wire::PayloadWriter w;
        w.U64(load_id);
        w.U32(seq);
        w.U16(static_cast<std::uint16_t>(rows.size()));
        auto out = w.Take();
        const auto batch = writer.Finish();
        out.insert(out.end(), batch.begin(), batch.end());
        return out;
    }

    // One chunk of int-only rows for `t (id, a, b)`, every tuple key NULL - the
    // engine issues each.
    static std::vector<std::byte> Chunk(
        std::uint64_t load_id, std::uint32_t seq,
        std::span<const std::pair<std::int64_t, std::int64_t>> rows) {
        catalog::Schema schema;
        for (int i = 0; i < 3; ++i) schema.columns.push_back(Col(catalog::kTypeValInt64));
        std::vector<std::vector<parser::AstValue>> values;
        for (const auto& [a, b] : rows) values.push_back({Null(), Int(a), Int(b)});
        return Chunk(load_id, seq, schema, values);
    }

    static catalog::SysColumnRow Col(std::uint32_t type_val, std::uint32_t len = 0) {
        catalog::SysColumnRow col{};
        col.type_val = type_val;
        col.len = len;
        return col;
    }
    static parser::AstValue Null() { return parser::AstValue{}; }
    static parser::AstValue Int(std::int64_t i) {
        parser::AstValue v;
        v.type = parser::ValueType::kInt;
        v.int_val = i;
        return v;
    }
    static parser::AstValue Str(std::string s) {
        parser::AstValue v;
        v.type = parser::ValueType::kStr;
        v.str_val = std::move(s);
        return v;
    }
    static parser::AstValue Dec(std::int64_t unscaled, std::uint8_t scale) {
        parser::AstValue v;
        v.type = parser::ValueType::kDecimal;
        v.int_val = unscaled;
        v.scale = scale;
        return v;
    }
    static parser::AstValue DecWide(std::int64_t hi, std::int64_t lo, std::uint8_t scale) {
        parser::AstValue v;
        v.type = parser::ValueType::kDecimalWide;
        v.dec_hi = hi;
        v.int_val = lo;
        v.scale = scale;
        return v;
    }

    // BEGIN on `relation`; the load id from S_LOAD_READY and its field
    // count, or nullopt when the server answered anything else.
    static std::optional<std::pair<std::uint64_t, std::uint16_t>> Begin(
        int fd, wire::FrameDecoder& decoder, const std::string& relation) {
        wire::LoadBegin begin;
        begin.relation = relation;
        const auto payload = wire::EncodeLoadBegin(begin);
        SendFrame(fd, wire::ClientFrameType::kLoadBegin, payload);
        auto ready = ReadFrame(fd, decoder);
        if (!ready.has_value() ||
            ready->type != static_cast<std::uint8_t>(wire::ServerFrameType::kLoadReady)) {
            return std::nullopt;
        }
        wire::PayloadReader r(ready->payload);
        const std::uint64_t load_id = r.U64().value_or(0);
        (void)r.U16();
        (void)r.U32();
        return std::pair{load_id, r.U16().value_or(0)};
    }

    sched::SystemClock clock_;
    storage::InMemoryPageStore store_{kFirstUserPageId};
    std::optional<bootstrap::BootstrapResult> boot_;
    std::optional<txn::TrxIdSequence> ids_;
    std::optional<txn::UndoLog> undo_;
    std::optional<txn::TransactionManager> mgr_;
    std::optional<CommandDispatcher> dispatcher_;
};

TEST_F(KwpLoadServerTest, ALoadLandsRowsThroughTheOneWritePath) {
    stats::RelationStats::ResetForTest();
    constexpr std::uint16_t kTextPort = 25711;
    constexpr std::uint16_t kKwpPort = 25712;
    ASSERT_EQ(dispatcher_->Dispatch("CREATE TABLE t (id int64, a int64, b int64)")
                  .response.substr(0, 7),
              "CREATED");

    auto text = TcpServer::Listen(kTextPort);
    auto kwp = KwpLoadServer::Listen(kKwpPort);
    ASSERT_TRUE(text.ok());
    ASSERT_TRUE(kwp.ok());

    std::thread client([&] {
        StopGuard stop{kTextPort};
        int fd = ConnectToLoopback(kKwpPort);
        ASSERT_GE(fd, 0);
        wire::FrameDecoder decoder;
        ASSERT_TRUE(Handshake(fd, decoder));

        wire::LoadBegin begin;
        begin.relation = "t";
        const auto begin_payload = wire::EncodeLoadBegin(begin);
        SendFrame(fd, wire::ClientFrameType::kLoadBegin, begin_payload);
        auto ready = ReadFrame(fd, decoder);
        ASSERT_TRUE(ready.has_value());
        ASSERT_EQ(ready->type, static_cast<std::uint8_t>(wire::ServerFrameType::kLoadReady))
            << "payload size " << ready->payload.size();
        wire::PayloadReader r(ready->payload);
        const std::uint64_t load_id = r.U64().value_or(0);
        EXPECT_EQ(r.U16().value_or(0), kKwpLoadWindow);
        EXPECT_EQ(r.U32().value_or(0), kKwpMaxChunkBytes);
        EXPECT_EQ(r.U16().value_or(0), 3u);  // every column, the tuple key first (BI15)

        // Two chunks: three rows, then two, every key issued.
        const std::pair<std::int64_t, std::int64_t> first[] = {{10, 1}, {20, 2}, {30, 3}};
        const std::pair<std::int64_t, std::int64_t> second[] = {{40, 4}, {50, 5}};
        const auto chunk0 = Chunk(load_id, 0, first);
        SendFrame(fd, wire::ClientFrameType::kLoadChunk, chunk0);
        auto ack0 = ReadFrame(fd, decoder);
        ASSERT_TRUE(ack0.has_value());
        ASSERT_EQ(ack0->type, static_cast<std::uint8_t>(wire::ServerFrameType::kLoadAck));
        wire::PayloadReader a0(ack0->payload);
        EXPECT_EQ(a0.U64().value_or(0), load_id);
        EXPECT_EQ(a0.U32().value_or(9), 0u);
        EXPECT_EQ(a0.U64().value_or(0), 3u);

        const auto chunk1 = Chunk(load_id, 1, second);
        SendFrame(fd, wire::ClientFrameType::kLoadChunk, chunk1);
        auto ack1 = ReadFrame(fd, decoder);
        ASSERT_TRUE(ack1.has_value());
        ASSERT_EQ(ack1->type, static_cast<std::uint8_t>(wire::ServerFrameType::kLoadAck));

        SendFrame(fd, wire::ClientFrameType::kLoadEnd, {});
        auto done = ReadFrame(fd, decoder);
        ASSERT_TRUE(done.has_value());
        ASSERT_EQ(done->type, static_cast<std::uint8_t>(wire::ServerFrameType::kComplete));
        wire::PayloadReader d(done->payload);
        // `Text`: the completion tag is the query surface's payload since
        // the two endpoints were unified on one frame registry.
        EXPECT_EQ(d.Text().value_or(std::optional<std::string>{}).value_or(""), "LOAD");
        EXPECT_EQ(d.U64().value_or(0), 5u);
        ::close(fd);

        // Verification through the surface a client would use, then STOP.
        int text_fd = ConnectToLoopback(kTextPort);
        ASSERT_GE(text_fd, 0);
        EXPECT_EQ(SendAndReceiveLine(text_fd, "SELECT COUNT(*) FROM t"), "count(*)\\n5");
        EXPECT_EQ(SendAndReceiveLine(text_fd, "SELECT b FROM t WHERE id = 4"), "b\\n4");
        // A load chunk's rows are the relation's inserts (BO-S6).
        EXPECT_EQ(SendAndReceiveLine(text_fd,
                                     "SELECT inserts FROM sys.relation_stats WHERE name = 't'"),
                  "inserts\\n5");
        ::close(text_fd);
    });

    RunReactor(text.value(), kwp.value());
    client.join();
}

TEST_F(KwpLoadServerTest, AnAbortUnwindsAndAProtocolErrorKillsTheLoad) {
    constexpr std::uint16_t kTextPort = 25713;
    constexpr std::uint16_t kKwpPort = 25714;
    ASSERT_EQ(dispatcher_->Dispatch("CREATE TABLE t (id int64, a int64, b int64)")
                  .response.substr(0, 7),
              "CREATED");

    auto text = TcpServer::Listen(kTextPort);
    auto kwp = KwpLoadServer::Listen(kKwpPort);
    ASSERT_TRUE(text.ok());
    ASSERT_TRUE(kwp.ok());

    std::thread client([&] {
        StopGuard stop{kTextPort};
        int fd = ConnectToLoopback(kKwpPort);
        ASSERT_GE(fd, 0);
        wire::FrameDecoder decoder;
        ASSERT_TRUE(Handshake(fd, decoder));

        // Abort after an accepted chunk: BI11 - nothing survives.
        wire::LoadBegin begin;
        begin.relation = "t";
        const auto begin_payload = wire::EncodeLoadBegin(begin);
        SendFrame(fd, wire::ClientFrameType::kLoadBegin, begin_payload);
        auto ready = ReadFrame(fd, decoder);
        ASSERT_TRUE(ready.has_value());
        wire::PayloadReader r(ready->payload);
        const std::uint64_t load_id = r.U64().value_or(0);

        const std::pair<std::int64_t, std::int64_t> rows[] = {{7, 1}, {8, 2}};
        const auto chunk0 = Chunk(load_id, 0, rows);
        SendFrame(fd, wire::ClientFrameType::kLoadChunk, chunk0);
        ASSERT_TRUE(ReadFrame(fd, decoder).has_value());  // the ack
        SendFrame(fd, wire::ClientFrameType::kLoadAbort, {});
        auto done = ReadFrame(fd, decoder);
        ASSERT_TRUE(done.has_value());
        ASSERT_EQ(done->type, static_cast<std::uint8_t>(wire::ServerFrameType::kComplete));
        wire::PayloadReader d(done->payload);
        EXPECT_EQ(d.Text().value_or(std::optional<std::string>{}).value_or(""), "ABORT");

        // A second load whose chunk skips a sequence number: the load dies
        // with S_ERROR and its rows unwind (KW4's modality).
        SendFrame(fd, wire::ClientFrameType::kLoadBegin, begin_payload);
        auto ready2 = ReadFrame(fd, decoder);
        ASSERT_TRUE(ready2.has_value());
        wire::PayloadReader r2(ready2->payload);
        const std::uint64_t load2 = r2.U64().value_or(0);
        const auto chunk_skip = Chunk(load2, 5, rows);
        SendFrame(fd, wire::ClientFrameType::kLoadChunk, chunk_skip);
        auto err = ReadFrame(fd, decoder);
        ASSERT_TRUE(err.has_value());
        EXPECT_EQ(err->type, static_cast<std::uint8_t>(wire::ServerFrameType::kError));
        ::close(fd);

        int text_fd = ConnectToLoopback(kTextPort);
        ASSERT_GE(text_fd, 0);
        EXPECT_EQ(SendAndReceiveLine(text_fd, "SELECT COUNT(*) FROM t"), "count(*)\\n0");
        ::close(text_fd);
    });

    RunReactor(text.value(), kwp.value());
    client.join();
}

// KEY-AB-001-R3 `[quiet-wrong]`: a load places no row outside a key column's
// `BITS`, and the chunk that names one dies whole.
TEST_F(KwpLoadServerTest, ALoadPlacesNoRowOutsideAKeysBound) {
    constexpr std::uint16_t kTextPort = 25731;
    constexpr std::uint16_t kKwpPort = 25732;
    ASSERT_EQ(dispatcher_
                  ->Dispatch("CREATE TABLE t (a int64, b int64, PRIMARY KEY (a BITS 4, b BITS 4))")
                  .response.substr(0, 7),
              "CREATED");

    auto text = TcpServer::Listen(kTextPort);
    auto kwp = KwpLoadServer::Listen(kKwpPort);
    ASSERT_TRUE(text.ok());
    ASSERT_TRUE(kwp.ok());

    std::thread client([&] {
        StopGuard stop{kTextPort};
        int fd = ConnectToLoopback(kKwpPort);
        ASSERT_GE(fd, 0);
        wire::FrameDecoder decoder;
        ASSERT_TRUE(Handshake(fd, decoder));

        const std::pair<std::int64_t, std::int64_t> inside[] = {{15, 15}, {0, 1}};
        const std::pair<std::int64_t, std::int64_t> outside[] = {{1, 1}, {2, 16}};
        const auto good = Begin(fd, decoder, "t");
        ASSERT_TRUE(good.has_value());
        SendFrame(fd, wire::ClientFrameType::kLoadChunk, Chunk(good->first, 0, inside));
        auto ack = ReadFrame(fd, decoder);
        ASSERT_TRUE(ack.has_value());
        ASSERT_EQ(ack->type, static_cast<std::uint8_t>(wire::ServerFrameType::kLoadAck));
        SendFrame(fd, wire::ClientFrameType::kLoadEnd, {});
        ASSERT_TRUE(ReadFrame(fd, decoder).has_value());

        const auto bad = Begin(fd, decoder, "t");
        ASSERT_TRUE(bad.has_value());
        SendFrame(fd, wire::ClientFrameType::kLoadChunk, Chunk(bad->first, 0, outside));
        auto err = ReadFrame(fd, decoder);
        ASSERT_TRUE(err.has_value());
        ASSERT_EQ(err->type, static_cast<std::uint8_t>(wire::ServerFrameType::kError));
        const std::string said(reinterpret_cast<const char*>(err->payload.data()),
                               err->payload.size());
        EXPECT_NE(said.find("primary key column 'b' is BITS 4"), std::string::npos) << said;
        ::close(fd);

        int text_fd = ConnectToLoopback(kTextPort);
        ASSERT_GE(text_fd, 0);
        EXPECT_EQ(SendAndReceiveLine(text_fd, "SELECT a, b FROM t"), "a,b\\n0,1\\n15,15");
        ::close(text_fd);
    });

    RunReactor(text.value(), kwp.value());
    client.join();
}

TEST_F(KwpLoadServerTest, AChunkTakesItsOwnBoundaryWhateverTheCoreRanBefore) {
    // The boundary's latch is the core's: another session's statement leaves
    // it set, and a chunk that trusted it ran under the view of the chunk
    // before.
    const auto ok = [&](Session* session, const std::string& sql) {
        const std::string reply = dispatcher_->Dispatch(sql, session).response;
        ASSERT_NE(reply.rfind("ERR", 0), 0u) << sql << ": " << reply;
    };
    Session load, other;
    const auto chunk = [&](std::int64_t id) {
        parser::InsertStmt stmt;
        stmt.table_name = "c";
        stmt.rows.push_back({Int(id), Int(1)});
        const std::string reply = dispatcher_->ExecuteInsert(stmt, load).response;
        EXPECT_EQ(reply.rfind("INSERTED", 0), 0u) << reply;
        return load.transaction()->view_lsn();
    };
    ok(nullptr, "CREATE TABLE c (id int64, v int64)");
    ok(&load, "BEGIN");
    const auto first = chunk(6);
    ok(nullptr, "INSERT INTO c VALUES (5, 0)");
    ok(&other, "BEGIN");
    ok(&other, "SELECT v FROM c");
    EXPECT_GT(chunk(7), first) << "the chunk ran under the view of the one before";
    ok(&load, "COMMIT");
    ok(&other, "COMMIT");
}

TEST_F(KwpLoadServerTest, AFrameBeforeHelloIsRefusedAndClosed) {
    constexpr std::uint16_t kTextPort = 25715;
    constexpr std::uint16_t kKwpPort = 25716;

    auto text = TcpServer::Listen(kTextPort);
    auto kwp = KwpLoadServer::Listen(kKwpPort);
    ASSERT_TRUE(text.ok());
    ASSERT_TRUE(kwp.ok());

    std::thread client([&] {
        StopGuard stop{kTextPort};
        int fd = ConnectToLoopback(kKwpPort);
        ASSERT_GE(fd, 0);
        wire::FrameDecoder decoder;
        wire::LoadBegin begin;
        begin.relation = "t";
        const auto payload = wire::EncodeLoadBegin(begin);
        SendFrame(fd, wire::ClientFrameType::kLoadBegin, payload);
        auto err = ReadFrame(fd, decoder);
        ASSERT_TRUE(err.has_value());
        EXPECT_EQ(err->type, static_cast<std::uint8_t>(wire::ServerFrameType::kError));
        // The server closes after the refusal: the next read is EOF.
        std::byte buf[16];
        EXPECT_LE(::read(fd, buf, sizeof(buf)), 0);
        ::close(fd);

        int text_fd = ConnectToLoopback(kTextPort);
        ASSERT_GE(text_fd, 0);
        ::close(text_fd);
    });

    RunReactor(text.value(), kwp.value());
    client.join();
}

TEST_F(KwpLoadServerTest, ATlsDemandIsRefusedAndTheAnswerIsTheIntersection) {
    // AUDIT_001 07-8: the port serves plaintext and answered `S_HELLO` to a
    // client that had refused to be served in the clear.
    constexpr std::uint16_t kTextPort = 25751;
    constexpr std::uint16_t kKwpPort = 25752;
    auto text = TcpServer::Listen(kTextPort);
    auto kwp = KwpLoadServer::Listen(kKwpPort);
    ASSERT_TRUE(text.ok());
    ASSERT_TRUE(kwp.ok());

    std::thread client([&] {
        StopGuard stop{kTextPort};
        const auto answer = [&](std::uint64_t capabilities) {
            const int fd = ConnectToLoopback(kKwpPort);
            wire::FrameDecoder decoder;
            wire::ClientHello hello;
            hello.capabilities = capabilities;
            SendFrame(fd, wire::ClientFrameType::kHello, wire::EncodeClientHello(hello));
            auto reply = ReadFrame(fd, decoder);
            ::close(fd);
            return reply;
        };
        auto refused = answer(wire::kCapBulkLoad |
                              static_cast<std::uint64_t>(wire::Capability::kTlsRequired));
        ASSERT_TRUE(refused.has_value());
        EXPECT_EQ(refused->type, static_cast<std::uint8_t>(wire::ServerFrameType::kError));
        auto plain = answer(0);
        ASSERT_TRUE(plain.has_value());
        ASSERT_EQ(plain->type, static_cast<std::uint8_t>(wire::ServerFrameType::kHello));
        auto hello = wire::DecodeServerHello(plain->payload);
        ASSERT_TRUE(hello.ok());
        EXPECT_EQ(hello.value().capabilities, 0u);
    });
    RunReactor(text.value(), kwp.value());
    client.join();
}

TEST_F(KwpLoadServerTest, ALoadConnectionCarriesTheConfiguredKeepalive) {
    // A vanished loader holds its load's open transaction, which is the
    // connection keepalive exists to end - so `kwp_port` takes
    // `tcp_keepalive_s` like every listener (`ConfigureAcceptedSocket`).
    // The server runs in this process, so its accepted socket is one of our
    // fds: found by the address pair, then asked for its options.
    constexpr std::uint16_t kTextPort = 25717;
    constexpr std::uint16_t kKwpPort = 25718;
    constexpr std::uint32_t kIdle = 45;

    auto text = TcpServer::Listen(kTextPort);
    auto kwp = KwpLoadServer::Listen(kKwpPort, kIdle);
    ASSERT_TRUE(text.ok());
    ASSERT_TRUE(kwp.ok());

    std::thread client([&] {
        StopGuard stop{kTextPort};
        int fd = ConnectToLoopback(kKwpPort);
        ASSERT_GE(fd, 0);
        sockaddr_in mine{};
        socklen_t len = sizeof(mine);
        ASSERT_EQ(::getsockname(fd, reinterpret_cast<sockaddr*>(&mine), &len), 0);

        // The server configures the socket after `accept` returns it, so a
        // scan can meet the fd before its options are set (the host's
        // default idle, 7200 here): polled until the configured value reads.
        int idle = -1;
        for (int attempt = 0; attempt < 200 && idle != static_cast<int>(kIdle); ++attempt) {
            for (int other = 3; other < 4096; ++other) {
                sockaddr_in local{};
                sockaddr_in peer{};
                socklen_t l1 = sizeof(local);
                socklen_t l2 = sizeof(peer);
                if (other == fd ||
                    ::getsockname(other, reinterpret_cast<sockaddr*>(&local), &l1) != 0 ||
                    ::getpeername(other, reinterpret_cast<sockaddr*>(&peer), &l2) != 0 ||
                    ntohs(local.sin_port) != kKwpPort || peer.sin_port != mine.sin_port) {
                    continue;
                }
                socklen_t vlen = sizeof(idle);
                ::getsockopt(other, IPPROTO_TCP, TCP_KEEPIDLE, &idle, &vlen);
                break;
            }
            if (idle != static_cast<int>(kIdle)) {
                std::this_thread::sleep_for(std::chrono::milliseconds(10));
            }
        }
        EXPECT_EQ(idle, static_cast<int>(kIdle)) << "the load endpoint's accepted socket";
        ::close(fd);

        int text_fd = ConnectToLoopback(kTextPort);
        ASSERT_GE(text_fd, 0);
        ::close(text_fd);
    });

    RunReactor(text.value(), kwp.value());
    client.join();
}

// AUDIT_001 07-1, the load endpoint's half of `tcp_server_test.cpp`'s cell of
// the same name.
TEST_F(KwpLoadServerTest, AListenerOutOfDescriptorsBacksOffAndComesBack) {
    constexpr std::uint16_t kTextPort = 25745;
    constexpr std::uint16_t kKwpPort = 25746;
    auto text = TcpServer::Listen(kTextPort);
    auto kwp = KwpLoadServer::Listen(kKwpPort);
    ASSERT_TRUE(text.ok());
    ASSERT_TRUE(kwp.ok());
    text.value().set_protocol(Protocol::kText);
    MemoryLogSink sink;
    ManualWallClock wall;
    Logger log(&sink, wall, LogLevel::kWarn);
    auto epoll = sched::EpollIoBackend::Create();
    ASSERT_TRUE(epoll.ok());
    testing_descriptors::CountingIoBackend backend(epoll.value());
    std::thread server_thread([&] {
        sched::Scheduler scheduler(clock_, backend);
        EXPECT_TRUE(text.value().Attach(scheduler, *dispatcher_).ok());
        EXPECT_TRUE(kwp.value().Attach(scheduler, *dispatcher_, &log).ok());
        scheduler.Run();
        kwp.value().Detach();
        text.value().Detach();
    });

    const int control = ConnectToLoopback(kTextPort);
    ASSERT_GE(control, 0);
    EXPECT_EQ(SendAndReceiveLine(control, "PING"), "PONG");
    const int waiting = ::socket(AF_INET, SOCK_STREAM, 0);  // before the shortage
    ASSERT_GE(waiting, 0);

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = htons(kKwpPort);
    {
        testing_descriptors::Shortage shortage;
        EXPECT_EQ(::connect(waiting, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)), 0);
        const std::uint64_t before = backend.polls();
        std::this_thread::sleep_for(std::chrono::milliseconds(500));
        EXPECT_LT(backend.polls() - before, 200u) << "the reactor spun on its listener";
    }
    wire::FrameDecoder decoder;
    EXPECT_TRUE(Handshake(waiting, decoder)) << "the listener was re-armed";

    EXPECT_EQ(SendAndReceiveLine(control, "STOP"), "OK bye");
    server_thread.join();
    ::close(control);
    ::close(waiting);
    EXPECT_EQ(std::count_if(sink.lines.begin(), sink.lines.end(),
                            [](const std::string& line) {
                                return line.find("accept failed") != std::string::npos;
                            }),
              1)
        << sink.lines.size() << " lines";
}

// BI15 and BI16: every storable type loads, NULL included, and the tuple key field
// decides each row - NULL takes an issued id, a value names one - so one
// chunk mixes the two exactly as one T1 statement does.
TEST_F(KwpLoadServerTest, EveryTypeLoadsAndOneChunkMixesNamedAndIssuedKeys) {
    constexpr std::uint16_t kTextPort = 25719;
    constexpr std::uint16_t kKwpPort = 25720;
    const std::string created =
        dispatcher_
            ->Dispatch("CREATE TABLE t (id int64, a int8, b int16, c int32, d uint64, "
                       "e bool, f date, g timestamp, h decimal(10,2), i decimal(30,4), "
                       "j char(4), k varchar, l uuid, m float64, o interval, p bytea(16), q vector(2) IN ROW, r vector(5) OUT OF ROW, n int64 NULL)")
            .response;
    ASSERT_EQ(created.rfind("CREATED", 0), 0u) << created;
    auto access = boot_->catalog.InitTableAccess(boot_->catalog.FindTableOidByName(::kds::catalog::kNamespacePublic, "t").value());
    ASSERT_TRUE(access.ok());
    const catalog::Schema schema = access.value()->schema;

    auto text = TcpServer::Listen(kTextPort);
    auto kwp = KwpLoadServer::Listen(kKwpPort);
    ASSERT_TRUE(text.ok());
    ASSERT_TRUE(kwp.ok());

    std::thread client([&] {
        StopGuard stop{kTextPort};
        int fd = ConnectToLoopback(kKwpPort);
        ASSERT_GE(fd, 0);
        wire::FrameDecoder decoder;
        ASSERT_TRUE(Handshake(fd, decoder));
        const auto ready = Begin(fd, decoder, "t");
        ASSERT_TRUE(ready.has_value());
        EXPECT_EQ(ready->second, 19u);

        // Row 1 takes an issued id, row 2 names 500, row 3 takes the next
        // issued one - above the named key, which moved the mark - and row 4
        // names 300, below the mark, which a btree places where it sorts
        // (BD). `d` is a uint64 above INT64_MAX on every row.
        parser::AstValue big = Int(-1);
        big.raw_int_text = "18446744073709551615";
        parser::AstValue uuid;
        uuid.type = parser::ValueType::kUuid;
        uuid.dec_hi = 0x0011223344556677;
        uuid.int_val = static_cast<std::int64_t>(0x8899AABBCCDDEEFFULL);
        parser::AstValue zero;  // a client's negative zero is stored as zero
        zero.type = parser::ValueType::kFloat;
        zero.int_val = std::numeric_limits<std::int64_t>::min();
        parser::AstValue interval;
        interval.type = parser::ValueType::kInterval;
        interval.dec_hi = -14;
        interval.int_val = 1'500'000;
        parser::AstValue bytea;
        bytea.type = parser::ValueType::kBytes;
        bytea.str_val = std::string("\0'\xff", 3) + std::string(20, '\x01');  // past its cell
        parser::AstValue pair;  // 1.5, and a negative zero, stored as zero
        pair.type = parser::ValueType::kVector;
        pair.str_val = std::string("\x00\x00\xc0\x3f\x00\x00\x00\x80", 8);
        parser::AstValue five = pair;
        five.str_val = pair.str_val + pair.str_val + pair.str_val.substr(0, 4);
        const auto row = [&](parser::AstValue tuple_key, std::int64_t tag) {
            return std::vector<parser::AstValue>{
                std::move(tuple_key),       Int(-7),     Int(-300),       Int(70000),
                big,                 Int(1),      Int(20454),      Int(1767225600000000),
                Dec(-12345, 2),      DecWide(-1, -123456789, 4),
                Str("ab"),           Str(std::string(100, 'x')),
                uuid,                zero,       interval,         bytea,
                pair,                five,
                tag == 0 ? Null() : Int(tag)};
        };
        const auto chunk = Chunk(ready->first, 0, schema,
                                 {row(Null(), 0), row(Int(500), 2), row(Null(), 3), row(Int(300), 4)});
        SendFrame(fd, wire::ClientFrameType::kLoadChunk, chunk);
        auto ack = ReadFrame(fd, decoder);
        ASSERT_TRUE(ack.has_value());
        ASSERT_EQ(ack->type, static_cast<std::uint8_t>(wire::ServerFrameType::kLoadAck))
            << (ack->type == static_cast<std::uint8_t>(wire::ServerFrameType::kError)
                    ? wire::DecodeError(ack->payload).value().message
                    : std::string());
        SendFrame(fd, wire::ClientFrameType::kLoadEnd, {});
        auto done = ReadFrame(fd, decoder);
        ASSERT_TRUE(done.has_value());
        ASSERT_EQ(done->type, static_cast<std::uint8_t>(wire::ServerFrameType::kComplete));
        ::close(fd);

        int text_fd = ConnectToLoopback(kTextPort);
        ASSERT_GE(text_fd, 0);
        EXPECT_EQ(SendAndReceiveLine(text_fd, "SELECT id, n FROM t"),
                  "id,n\\n1,NULL\\n300,4\\n500,2\\n501,3");
        EXPECT_EQ(SendAndReceiveLine(text_fd,
                                     "SELECT a, b, c, d, e, f, g, h, i, j, l, m, o, p, q, r FROM t WHERE id = 500"),
                  "a,b,c,d,e,f,g,h,i,j,l,m,o,p,q,r\\n-7,-300,70000,18446744073709551615,1,2026-01-01,2026-01-01 "
                  "00:00:00,-123.45,-12345.6789,ab,"
                  "00112233-4455-6677-8899-aabbccddeeff,0,-1 year -2 months 1.5 seconds,0027ff"
                  "0101010101010101010101010101010101010101,[1.5,0],[1.5,0,1.5,0,1.5]");
        EXPECT_EQ(SendAndReceiveLine(text_fd, "SELECT COUNT(*) FROM t WHERE k = '" +
                                                  std::string(100, 'x') + "'"),
                  "count(*)\\n4");
        ::close(text_fd);
    });

    RunReactor(text.value(), kwp.value());
    client.join();
}

// A relation that is its tuple key alone: a NULL tuple key row is a row of no values,
// T1's omitted-tuple key arity at width zero, and takes an issued id.
TEST_F(KwpLoadServerTest, ATupleKeyOnlyRelationLoadsIssuedAndNamedKeys) {
    constexpr std::uint16_t kTextPort = 25723;
    constexpr std::uint16_t kKwpPort = 25724;
    ASSERT_EQ(dispatcher_->Dispatch("CREATE TABLE t (id int64)").response.substr(0, 7), "CREATED");
    catalog::Schema schema;
    schema.columns = {Col(catalog::kTypeValInt64)};

    auto text = TcpServer::Listen(kTextPort);
    auto kwp = KwpLoadServer::Listen(kKwpPort);
    ASSERT_TRUE(text.ok());
    ASSERT_TRUE(kwp.ok());

    std::thread client([&] {
        StopGuard stop{kTextPort};
        int fd = ConnectToLoopback(kKwpPort);
        ASSERT_GE(fd, 0);
        wire::FrameDecoder decoder;
        ASSERT_TRUE(Handshake(fd, decoder));
        const auto ready = Begin(fd, decoder, "t");
        ASSERT_TRUE(ready.has_value());
        EXPECT_EQ(ready->second, 1u);
        const auto chunk = Chunk(ready->first, 0, schema, {{Null()}, {Int(7)}, {Null()}});
        SendFrame(fd, wire::ClientFrameType::kLoadChunk, chunk);
        auto ack = ReadFrame(fd, decoder);
        ASSERT_TRUE(ack.has_value());
        ASSERT_EQ(ack->type, static_cast<std::uint8_t>(wire::ServerFrameType::kLoadAck));
        SendFrame(fd, wire::ClientFrameType::kLoadEnd, {});
        ASSERT_TRUE(ReadFrame(fd, decoder).has_value());
        ::close(fd);

        int text_fd = ConnectToLoopback(kTextPort);
        ASSERT_GE(text_fd, 0);
        EXPECT_EQ(SendAndReceiveLine(text_fd, "SELECT id FROM t"), "id\\n1\\n7\\n8");
        ::close(text_fd);
    });

    RunReactor(text.value(), kwp.value());
    client.join();
}

// **A heap's hidden key is the load's field 0** (BZ-R3's exemption, BZ-R4,
// W2 of `instructions/v3.4.0/workorder-bz-heap-hidden-key.md`): `S_LOAD_READY`
// describes it and a NULL takes an issued id. **A named key below the mark -
// 3 after 50 and 51 were placed - is refused** (DN-Q14 (a), marked
// 2026-11-21): a hidden-Keystone heap names keys only above every key it
// placed, so a deleted key is never named again. The rows before it stay.
TEST_F(KwpLoadServerTest, AHeapLoadNamesItsHiddenKeyBelowTheMark) {
    constexpr std::uint16_t kTextPort = 25741;
    constexpr std::uint16_t kKwpPort = 25742;
    ASSERT_EQ(dispatcher_->Dispatch("CREATE TABLE h (v int64) HEAP").response.substr(0, 7),
              "CREATED");
    catalog::Schema schema;
    schema.columns = {Col(catalog::kTypeValInt64), Col(catalog::kTypeValInt64)};

    auto text = TcpServer::Listen(kTextPort);
    auto kwp = KwpLoadServer::Listen(kKwpPort);
    ASSERT_TRUE(text.ok());
    ASSERT_TRUE(kwp.ok());

    std::thread client([&] {
        StopGuard stop{kTextPort};
        int fd = ConnectToLoopback(kKwpPort);
        ASSERT_GE(fd, 0);
        wire::FrameDecoder decoder;
        ASSERT_TRUE(Handshake(fd, decoder));
        const auto ready = Begin(fd, decoder, "h");
        ASSERT_TRUE(ready.has_value());
        EXPECT_EQ(ready->second, 2u);
        const auto chunk = Chunk(ready->first, 0, schema,
                                 {{Int(50), Int(1)}, {Null(), Int(2)}, {Int(60), Int(3)}});
        SendFrame(fd, wire::ClientFrameType::kLoadChunk, chunk);
        auto ack = ReadFrame(fd, decoder);
        ASSERT_TRUE(ack.has_value());
        ASSERT_EQ(ack->type, static_cast<std::uint8_t>(wire::ServerFrameType::kLoadAck));
        SendFrame(fd, wire::ClientFrameType::kLoadEnd, {});
        ASSERT_TRUE(ReadFrame(fd, decoder).has_value());
        ::close(fd);

        int text_fd = ConnectToLoopback(kTextPort);
        ASSERT_GE(text_fd, 0);
        EXPECT_EQ(SendAndReceiveLine(text_fd, "SELECT v FROM h ORDER BY keyidentity"),
                  "v\\n1\\n2\\n3");
        EXPECT_EQ(SendAndReceiveLine(text_fd, "SELECT keyidentity FROM h ORDER BY keyidentity"),
                  "keyidentity\\n50\\n51\\n60");
        // 3 is below the mark: refused, and nothing placed.
        const std::string below =
            SendAndReceiveLine(text_fd, "INSERT INTO h (keyidentity, v) VALUES (3, 4)");
        EXPECT_EQ(below.rfind("ERR", 0), 0u) << below;
        EXPECT_NE(below.find("issue mark"), std::string::npos) << below;
        EXPECT_EQ(SendAndReceiveLine(text_fd, "SELECT v FROM h WHERE v = 4"), "v");
        ::close(text_fd);
    });

    RunReactor(text.value(), kwp.value());
    client.join();
}

// A load session has no `USE`: `ns.t` names a relation outside `public`, and a
// bare name means `public`'s (namespace.md NS5).
TEST_F(KwpLoadServerTest, ALoadNamesARelationOutsidePublicByItsQualifier) {
    constexpr std::uint16_t kTextPort = 25727;
    constexpr std::uint16_t kKwpPort = 25728;
    ASSERT_EQ(dispatcher_->Dispatch("CREATE NAMESPACE ns").response.substr(0, 7), "CREATED");
    ASSERT_EQ(dispatcher_->Dispatch("CREATE TABLE ns.t (id int64)").response.substr(0, 7),
              "CREATED");
    catalog::Schema schema;
    schema.columns = {Col(catalog::kTypeValInt64)};

    auto text = TcpServer::Listen(kTextPort);
    auto kwp = KwpLoadServer::Listen(kKwpPort);
    ASSERT_TRUE(text.ok());
    ASSERT_TRUE(kwp.ok());

    std::thread client([&] {
        StopGuard stop{kTextPort};
        {
            int fd = ConnectToLoopback(kKwpPort);
            ASSERT_GE(fd, 0);
            wire::FrameDecoder decoder;
            ASSERT_TRUE(Handshake(fd, decoder));
            EXPECT_FALSE(Begin(fd, decoder, "t").has_value()) << "a bare `t` is public's";
            ::close(fd);
        }
        int fd = ConnectToLoopback(kKwpPort);
        ASSERT_GE(fd, 0);
        wire::FrameDecoder decoder;
        ASSERT_TRUE(Handshake(fd, decoder));
        const auto ready = Begin(fd, decoder, "ns.t");
        ASSERT_TRUE(ready.has_value());
        const auto chunk = Chunk(ready->first, 0, schema, {{Int(3)}});
        SendFrame(fd, wire::ClientFrameType::kLoadChunk, chunk);
        auto ack = ReadFrame(fd, decoder);
        ASSERT_TRUE(ack.has_value());
        ASSERT_EQ(ack->type, static_cast<std::uint8_t>(wire::ServerFrameType::kLoadAck));
        SendFrame(fd, wire::ClientFrameType::kLoadEnd, {});
        ASSERT_TRUE(ReadFrame(fd, decoder).has_value());
        ::close(fd);

        int text_fd = ConnectToLoopback(kTextPort);
        ASSERT_GE(text_fd, 0);
        EXPECT_EQ(SendAndReceiveLine(text_fd, "SELECT id FROM ns.t"), "id\\n3");
        ::close(text_fd);
    });

    RunReactor(text.value(), kwp.value());
    client.join();
}

// A narrow tuple key travels as u64 in a load chunk as in a result (protocol.md
// §6): 8 bytes past the declared width land whole, and the declared width's
// 4 bytes are refused, because S_LOAD_READY described the field as 8.
TEST_F(KwpLoadServerTest, ANarrowTupleKeyLoadsAsEightBytesPastItsDeclaredWidth) {
    constexpr std::uint16_t kTextPort = 25725;
    constexpr std::uint16_t kKwpPort = 25726;
    ASSERT_EQ(dispatcher_->Dispatch("CREATE TABLE t (id int32, a int64)").response.substr(0, 7),
              "CREATED");
    catalog::Schema schema;
    schema.columns = {Col(catalog::kTypeValInt32), Col(catalog::kTypeValInt64)};
    const std::int64_t id = (std::int64_t{1} << 31) + 5;

    auto text = TcpServer::Listen(kTextPort);
    auto kwp = KwpLoadServer::Listen(kKwpPort);
    ASSERT_TRUE(text.ok());
    ASSERT_TRUE(kwp.ok());

    std::thread client([&] {
        StopGuard stop{kTextPort};
        int fd = ConnectToLoopback(kKwpPort);
        ASSERT_GE(fd, 0);
        wire::FrameDecoder decoder;
        ASSERT_TRUE(Handshake(fd, decoder));

        auto ready = Begin(fd, decoder, "t");
        ASSERT_TRUE(ready.has_value());
        SendFrame(fd, wire::ClientFrameType::kLoadChunk,
                  Chunk(ready->first, 0, schema, {{Int(id), Int(1)}}));
        auto ack = ReadFrame(fd, decoder);
        ASSERT_TRUE(ack.has_value());
        ASSERT_EQ(ack->type, static_cast<std::uint8_t>(wire::ServerFrameType::kLoadAck));
        SendFrame(fd, wire::ClientFrameType::kLoadEnd, {});
        ASSERT_TRUE(ReadFrame(fd, decoder).has_value());

        // The declared width's four bytes, spelled by a schema whose
        // column 0 is not numbered 0, so the codec does not widen it.
        ready = Begin(fd, decoder, "t");
        ASSERT_TRUE(ready.has_value());
        catalog::Schema unnumbered = schema;
        for (auto& col : unnumbered.columns) col.pos = 1;
        wire::RowBatchWriter writer;
        ASSERT_TRUE(
            writer.AppendRow(unnumbered, std::vector<parser::AstValue>{Int(9), Int(1)}).ok());
        wire::PayloadWriter w;
        w.U64(ready->first);
        w.U32(0);
        w.U16(1);
        auto chunk = w.Take();
        const auto batch = writer.Finish();
        chunk.insert(chunk.end(), batch.begin(), batch.end());
        SendFrame(fd, wire::ClientFrameType::kLoadChunk, chunk);
        auto err = ReadFrame(fd, decoder);
        ASSERT_TRUE(err.has_value());
        ASSERT_EQ(err->type, static_cast<std::uint8_t>(wire::ServerFrameType::kError));
        const std::string message = wire::DecodeError(err->payload).value().message;
        EXPECT_NE(message.find("carries 4 bytes where its width is 8"), std::string::npos)
            << message;
        ::close(fd);

        int text_fd = ConnectToLoopback(kTextPort);
        ASSERT_GE(text_fd, 0);
        EXPECT_EQ(SendAndReceiveLine(text_fd, "SELECT id FROM t"), "id\\n" + std::to_string(id));
        ::close(text_fd);
    });

    RunReactor(text.value(), kwp.value());
    client.join();
}

// A row the storage gate refuses kills the load whole (BI4), and the
// refusal keeps its code: a named key already present is `AlreadyExists`, a
// decimal past its precision and a NULL in a `NOT NULL` column are the
// gate's own answers - the same ones a T1 statement gets for the same row.
TEST_F(KwpLoadServerTest, ARefusedRowKillsTheLoadWithTheGatesOwnCode) {
    constexpr std::uint16_t kTextPort = 25721;
    constexpr std::uint16_t kKwpPort = 25722;
    ASSERT_EQ(dispatcher_->Dispatch("CREATE TABLE t (id int64, h decimal(5,2), e bool)")
                  .response.substr(0, 7),
              "CREATED");
    ASSERT_EQ(dispatcher_->Dispatch("INSERT INTO t VALUES (100, '1.00', 0)").response.substr(0, 8),
              "INSERTED");
    // BX: the load writes through `ExecuteInsert`, so a unique index refuses
    // a chunk's duplicate as a statement's row would - and changes none of
    // the other refusals' codes below, its check leaving a key that does not
    // encode to the row's own encode.
    ASSERT_EQ(dispatcher_->Dispatch("CREATE UNIQUE INDEX by_h ON t (h)").response.substr(0, 7),
              "CREATED");
    catalog::Schema schema;
    schema.columns = {Col(catalog::kTypeValInt64),
                      Col(catalog::kTypeValDecimal, catalog::PackDecimalLen(5, 2)),
                      Col(catalog::kTypeValBool)};

    auto text = TcpServer::Listen(kTextPort);
    auto kwp = KwpLoadServer::Listen(kKwpPort);
    ASSERT_TRUE(text.ok());
    ASSERT_TRUE(kwp.ok());

    std::thread client([&] {
        StopGuard stop{kTextPort};
        int fd = ConnectToLoopback(kKwpPort);
        ASSERT_GE(fd, 0);
        wire::FrameDecoder decoder;
        ASSERT_TRUE(Handshake(fd, decoder));

        // Each load: one good row first, so the unwind is observable, then
        // the refused one as row 2.
        // `bool_byte`, when set, overwrites row 2's last field - its bool -
        // after the encode: the client codec refuses a bool that is not 0
        // or 1, so a wire value it cannot produce is spelled by hand.
        const auto refused = [&](std::vector<parser::AstValue> bad, StatusCode code,
                                 const std::string& what,
                                 std::optional<std::uint8_t> bool_byte = std::nullopt) {
            const auto ready = Begin(fd, decoder, "t");
            ASSERT_TRUE(ready.has_value()) << what;
            auto chunk = Chunk(ready->first, 0, schema,
                               {{Null(), Dec(250, 2), Int(1)}, std::move(bad)});
            if (bool_byte.has_value()) chunk.back() = static_cast<std::byte>(*bool_byte);
            SendFrame(fd, wire::ClientFrameType::kLoadChunk, chunk);
            auto err = ReadFrame(fd, decoder);
            ASSERT_TRUE(err.has_value()) << what;
            ASSERT_EQ(err->type, static_cast<std::uint8_t>(wire::ServerFrameType::kError)) << what;
            auto decoded = wire::DecodeError(err->payload);
            ASSERT_TRUE(decoded.ok()) << what;
            EXPECT_EQ(decoded.value().code,
                      wire::ErrorFromStatus(
                          Status::FromWire(static_cast<std::uint32_t>(code), "x")).code)
                << what << ": " << decoded.value().message;
            EXPECT_NE(decoded.value().message.find("chunk 0"), std::string::npos)
                << what << ": " << decoded.value().message;
            EXPECT_NE(decoded.value().message.find("row 2"), std::string::npos)
                << what << ": " << decoded.value().message;
        };
        refused({Int(100), Dec(1, 2), Int(0)}, StatusCode::kAlreadyExists, "duplicate key");
        refused({Null(), Dec(250, 2), Int(0)}, StatusCode::kAlreadyExists, "unique");
        refused({Null(), Dec(1000000, 2), Int(0)}, StatusCode::kOutOfRange, "precision");
        refused({Null(), Null(), Int(0)}, StatusCode::kInvalidArgument, "NOT NULL");
        refused({Null(), Dec(1, 2), Int(1)}, StatusCode::kInvalidArgument, "bool", 2);

        // A fixed-width field of the wrong length - the decimal sent as 4
        // bytes - is refused before any reading of it, naming the column.
        {
            const auto ready = Begin(fd, decoder, "t");
            ASSERT_TRUE(ready.has_value());
            catalog::Schema narrow = schema;
            narrow.columns[1] = Col(catalog::kTypeValInt32);
            SendFrame(fd, wire::ClientFrameType::kLoadChunk,
                      Chunk(ready->first, 0, narrow, {{Null(), Int(1), Int(0)}}));
            auto err = ReadFrame(fd, decoder);
            ASSERT_TRUE(err.has_value());
            ASSERT_EQ(err->type, static_cast<std::uint8_t>(wire::ServerFrameType::kError));
            const std::string message = wire::DecodeError(err->payload).value().message;
            EXPECT_NE(message.find("chunk 0, row 1: column 'h' carries 4 bytes"),
                      std::string::npos)
                << message;
        }
        ::close(fd);

        int text_fd = ConnectToLoopback(kTextPort);
        ASSERT_GE(text_fd, 0);
        EXPECT_EQ(SendAndReceiveLine(text_fd, "SELECT id FROM t"), "id\\n100");
        ::close(text_fd);
    });

    RunReactor(text.value(), kwp.value());
    client.join();
}

TEST_F(KwpLoadServerTest, ALoadSessionOutlivesTheLifetimeCeilingThatEndsATextTransaction) {
    // `txn.md` §1, exemption 4 (the operator's ruling of 2026-10-12): a
    // load session is one explicit transaction and is never swept, however
    // long it runs. The text transaction on the same reactor is the
    // control - without it the cell would pass on a listener whose sweep
    // never ran. 200 ms, and the load idles five ceilings mid-stream.
    // Ports of its own: ctest runs cells in parallel, and the narrow-key
    // cell above listens on 25725 and 25726.
    constexpr std::uint16_t kTextPort = 25729;
    constexpr std::uint16_t kKwpPort = 25730;
    constexpr sched::MonoTimeNs kCeilingNs = 200ULL * 1'000'000ULL;
    ASSERT_EQ(dispatcher_->Dispatch("CREATE TABLE t (id int64, a int64, b int64)")
                  .response.substr(0, 7),
              "CREATED");

    auto text = TcpServer::Listen(kTextPort);
    auto kwp = KwpLoadServer::Listen(kKwpPort);
    ASSERT_TRUE(text.ok());
    ASSERT_TRUE(kwp.ok());
    TcpServer::ClientSetup setup;
    setup.protocol = Protocol::kText;
    setup.txn_lifetime_ceiling_ns = kCeilingNs;
    text.value().Configure(setup);

    std::thread client([&] {
        StopGuard stop{kTextPort};
        int text_fd = ConnectToLoopback(kTextPort);
        ASSERT_GE(text_fd, 0);
        ASSERT_EQ(SendAndReceiveLine(text_fd, "BEGIN").rfind("BEGIN", 0), 0u);

        int fd = ConnectToLoopback(kKwpPort);
        ASSERT_GE(fd, 0);
        wire::FrameDecoder decoder;
        ASSERT_TRUE(Handshake(fd, decoder));
        const auto begun = Begin(fd, decoder, "t");
        ASSERT_TRUE(begun.has_value());

        std::this_thread::sleep_for(std::chrono::milliseconds(1000));

        const std::string swept = SendAndReceiveLine(text_fd, "SELECT * FROM t");
        EXPECT_NE(swept.find("lifetime ceiling"), std::string::npos)
            << "the control did not fire, so the load's survival proves nothing: " << swept;
        EXPECT_EQ(SendAndReceiveLine(text_fd, "ROLLBACK").rfind("ROLLBACK", 0), 0u);

        const std::pair<std::int64_t, std::int64_t> rows[] = {{10, 1}, {20, 2}};
        const auto chunk = Chunk(begun->first, 0, rows);
        SendFrame(fd, wire::ClientFrameType::kLoadChunk, chunk);
        auto ack = ReadFrame(fd, decoder);
        ASSERT_TRUE(ack.has_value());
        EXPECT_EQ(ack->type, static_cast<std::uint8_t>(wire::ServerFrameType::kLoadAck))
            << "a load idle past the ceiling was not served";
        SendFrame(fd, wire::ClientFrameType::kLoadEnd, {});
        auto done = ReadFrame(fd, decoder);
        ASSERT_TRUE(done.has_value());
        EXPECT_EQ(done->type, static_cast<std::uint8_t>(wire::ServerFrameType::kComplete));
        ::close(fd);

        EXPECT_EQ(SendAndReceiveLine(text_fd, "SELECT COUNT(*) FROM t"), "count(*)\\n2");
        ::close(text_fd);
    });

    RunReactor(text.value(), kwp.value());
    client.join();
}

}  // namespace
}  // namespace kds::server
