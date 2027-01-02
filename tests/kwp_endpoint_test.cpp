#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

#include <atomic>
#include <cerrno>
#include <chrono>
#include <optional>
#include <string>
#include <thread>
#include <vector>

#include <gtest/gtest.h>

#include "kds/bootstrap/bootstrap.hpp"
#include "kds/sched/epoll_io_backend.hpp"
#include "kds/server/command_dispatcher.hpp"
#include "kds/server/tcp_server.hpp"
#include "kds/storage/in_memory_page_store.hpp"
#include "kds/wire/error_registry.hpp"
#include "kds/wire/handshake.hpp"
#include "kds/wire/kwp.hpp"
#include "kds/wire/kwp_types.hpp"
#include "kds/wire/row_codec.hpp"
#include "kwp_test_client.hpp"

// **KWP/1 over a real socket** (protocol-wp.md P13). `tcp_server_test.cpp`
// is the same listener's newline surface; this is the framed one, and the
// two exist together because §12 keeps both.
//
// What P13 asks for and what is here: golden byte sessions end to end
// against the real dispatcher, malformed-stream behaviour at the socket
// layer (a frame split across reads, a hostile `length`), and the debug
// port off by default - which here is the *protocol* default, since that is
// what a deployment gets when it configures nothing.

namespace kds::server {
namespace {

using wire::ClientFrameType;
using wire::ServerFrameType;

// The system clock plus a jump the test thread makes while the reactor
// thread reads it - `ManualClock` is not safe across the two. At offset 0
// it is the system clock, so every other test here is unchanged.
class JumpableClock final : public sched::Clock {
public:
    sched::MonoTimeNs Now() const override {
        return base_.Now() + offset_.load(std::memory_order_acquire);
    }
    void Jump(sched::MonoTimeNs delta_ns) noexcept {
        offset_.fetch_add(delta_ns, std::memory_order_release);
    }

private:
    sched::SystemClock base_;
    std::atomic<sched::MonoTimeNs> offset_{0};
};

class KwpEndpointTest : public ::testing::Test {
protected:
    void SetUp() override {
        auto boot = bootstrap::BootstrapDatabase(store_, 1000);
        ASSERT_TRUE(boot.ok());
        boot_.emplace(std::move(boot.value()));
        dispatcher_.emplace(boot_->superblock, boot_->catalog, store_);
        ASSERT_EQ(dispatcher_->Dispatch("CREATE TABLE t (id int64, v int32)").response.substr(0, 7),
                  "CREATED");
        ASSERT_EQ(dispatcher_->Dispatch("INSERT INTO t VALUES (7)").response.substr(0, 8),
                  "INSERTED");
    }

    void RunReactor(TcpServer& listener) {
        auto io_backend = sched::EpollIoBackend::Create();
        ASSERT_TRUE(io_backend.ok()) << io_backend.status().message();
        sched::Scheduler scheduler(clock_, io_backend.value());
        ASSERT_TRUE(listener.Attach(scheduler, *dispatcher_).ok());
        scheduler.Run();
        listener.Detach();
    }

    JumpableClock clock_;
    storage::InMemoryPageStore store_{kFirstUserPageId};
    std::optional<bootstrap::BootstrapResult> boot_;
    std::optional<CommandDispatcher> dispatcher_;
};

using namespace kwp_test;

// Sends STOP as an ordinary statement, which ends the reactor exactly as
// the newline protocol's STOP line does - one stop path, two framings.
void StopServer(int fd, wire::FrameDecoder& decoder) {
    SendFrame(fd, ClientFrameType::kParse, ParsePayload("stop", "STOP"));
    SendFrame(fd, ClientFrameType::kBind, BindPayload("sp", "stop"));
    SendFrame(fd, ClientFrameType::kExecute, ExecutePayload("sp", 0));
    (void)ReadFrame(fd, decoder);
}

TEST_F(KwpEndpointTest, TheDefaultProtocolIsKwp) {
    // The cut-over as a property rather than as a comment: a listener that
    // was configured with nothing speaks the framed protocol, and the
    // newline one is reachable only where a deployment asked for it.
    auto listener = TcpServer::Listen(25451);
    ASSERT_TRUE(listener.ok()) << listener.status().message();
    EXPECT_EQ(listener.value().protocol(), Protocol::kKwp);
}

TEST_F(KwpEndpointTest, AListenerBindsTheAddressItIsGivenAndRefusesOneThatIsNotIPv4) {
    // `listen_address`: loopback by default, any IPv4 address when set -
    // what a container needs to publish the port - and a name or a typo is
    // refused rather than bound to something else.
    auto wildcard = TcpServer::Listen(25476, /*reuse_port=*/false, "0.0.0.0");
    ASSERT_TRUE(wildcard.ok()) << wildcard.status().message();
    const int fd = Connect(25476);
    EXPECT_GE(fd, 0);
    if (fd >= 0) ::close(fd);

    auto named = TcpServer::Listen(25477, /*reuse_port=*/false, "localhost");
    ASSERT_FALSE(named.ok());
    EXPECT_EQ(named.status().code(), StatusCode::kInvalidArgument);
}

TEST_F(KwpEndpointTest, ConfigurationSurvivesTheMoveThatOwnsTheListener) {
    // **A listener is configured and then moved** into whatever owns it -
    // `Expeditor::Serve` does exactly this for the debug port. A setting
    // left out of the move constructor is silently dropped, which is not a
    // hypothetical: the first cut of P13 dropped `protocol_`, so the
    // configured *text* port came up speaking KWP and the two ports were
    // indistinguishable. Pinned here because the failure is invisible from
    // inside either endpoint.
    auto listener = TcpServer::Listen(25456);
    ASSERT_TRUE(listener.ok()) << listener.status().message();
    listener.value().set_protocol(Protocol::kText);
    TcpServer moved(std::move(listener.value()));
    EXPECT_EQ(moved.protocol(), Protocol::kText);

    auto other = TcpServer::Listen(25457);
    ASSERT_TRUE(other.ok());
    other.value().set_protocol(Protocol::kText);
    TcpServer assigned = std::move(other.value());
    EXPECT_EQ(assigned.protocol(), Protocol::kText);
}

TEST_F(KwpEndpointTest, AWholeSessionRoundTripsOverARealSocket) {
    constexpr std::uint16_t kPort = 25452;
    auto listener = TcpServer::Listen(kPort);
    ASSERT_TRUE(listener.ok()) << listener.status().message();
    std::thread server([&] { RunReactor(listener.value()); });

    int fd = Connect(kPort);
    ASSERT_GE(fd, 0);
    wire::FrameDecoder decoder;
    ASSERT_TRUE(Handshake(fd, decoder));

    SendFrame(fd, ClientFrameType::kParse, ParsePayload("s", "SELECT id, v FROM t"));
    SendFrame(fd, ClientFrameType::kBind, BindPayload("p", "s"));
    SendFrame(fd, ClientFrameType::kExecute, ExecutePayload("p", 0));

    auto parse_ok = ReadFrame(fd, decoder);
    ASSERT_TRUE(parse_ok.has_value());
    EXPECT_EQ(parse_ok->type, static_cast<std::uint8_t>(ServerFrameType::kParseOk));
    auto bind_ok = ReadFrame(fd, decoder);
    ASSERT_TRUE(bind_ok.has_value());
    EXPECT_EQ(bind_ok->type, static_cast<std::uint8_t>(ServerFrameType::kBindOk));

    auto desc = ReadFrame(fd, decoder);
    ASSERT_TRUE(desc.has_value());
    ASSERT_EQ(desc->type, static_cast<std::uint8_t>(ServerFrameType::kRowDesc));
    auto fields = wire::DecodeRowDescription(desc->payload);
    ASSERT_TRUE(fields.ok());
    ASSERT_EQ(fields.value().size(), 2u);

    auto batch = ReadFrame(fd, decoder);
    ASSERT_TRUE(batch.has_value());
    ASSERT_EQ(batch->type, static_cast<std::uint8_t>(ServerFrameType::kRowBatch));
    auto rows = wire::DecodeRowBatch(batch->payload, 2);
    ASSERT_TRUE(rows.ok());
    ASSERT_EQ(rows.value().size(), 1u);
    ASSERT_EQ(rows.value()[0][1].bytes.size(), 4u);
    EXPECT_EQ(std::to_integer<std::uint8_t>(rows.value()[0][1].bytes[0]), 7);

    auto complete = ReadFrame(fd, decoder);
    ASSERT_TRUE(complete.has_value());
    EXPECT_EQ(complete->type, static_cast<std::uint8_t>(ServerFrameType::kComplete));

    StopServer(fd, decoder);
    ::close(fd);
    server.join();
}

TEST_F(KwpEndpointTest, AFrameSplitAcrossReadsIsReassembled) {
    // TCP has no message boundaries, and the decoder's whole job is that a
    // chunk may split a frame anywhere - including mid-header. Sent one
    // byte at a time, which is the worst case and the only one worth
    // testing at this layer.
    constexpr std::uint16_t kPort = 25453;
    auto listener = TcpServer::Listen(kPort);
    ASSERT_TRUE(listener.ok());
    std::thread server([&] { RunReactor(listener.value()); });

    int fd = Connect(kPort);
    ASSERT_GE(fd, 0);
    wire::FrameDecoder decoder;

    wire::ClientHello hello;
    hello.client_name = "dribble";
    const auto frame = wire::EncodeFrame(static_cast<std::uint8_t>(ClientFrameType::kHello), 0,
                                         wire::EncodeClientHello(hello));
    for (const std::byte b : frame) {
        ASSERT_EQ(::write(fd, &b, 1), 1);
        std::this_thread::sleep_for(std::chrono::microseconds(200));
    }
    auto s_hello = ReadFrame(fd, decoder);
    ASSERT_TRUE(s_hello.has_value());
    EXPECT_EQ(s_hello->type, static_cast<std::uint8_t>(ServerFrameType::kHello));
    ASSERT_TRUE(ReadFrame(fd, decoder).has_value());  // S_READY

    StopServer(fd, decoder);
    ::close(fd);
    server.join();
}

TEST_F(KwpEndpointTest, AHostileLengthIsRefusedAndTheConnectionCloses) {
    // §2: a `length` above `kMaxFrame` is framing-level corruption where
    // resync is impossible, so the server answers and closes rather than
    // buffering against a number the peer chose. The *other* connection
    // keeps working, which is the property that matters - one bad client
    // must not be a denial of service.
    constexpr std::uint16_t kPort = 25454;
    auto listener = TcpServer::Listen(kPort);
    ASSERT_TRUE(listener.ok());
    std::thread server([&] { RunReactor(listener.value()); });

    int good = Connect(kPort);
    ASSERT_GE(good, 0);
    wire::FrameDecoder good_decoder;
    ASSERT_TRUE(Handshake(good, good_decoder));

    int hostile = Connect(kPort);
    ASSERT_GE(hostile, 0);
    // A header claiming a payload far above the ceiling, and nothing else.
    std::byte header[8];
    const std::uint32_t length = wire::kMaxFrame + 1;
    for (int i = 0; i < 4; ++i) {
        header[i] = static_cast<std::byte>((length >> (8 * i)) & 0xFF);
    }
    header[4] = static_cast<std::byte>(ClientFrameType::kPing);
    header[5] = std::byte{0};
    header[6] = std::byte{0};
    header[7] = std::byte{0};
    ASSERT_EQ(::write(hostile, header, sizeof(header)), 8);

    wire::FrameDecoder hostile_decoder;
    auto refusal = ReadFrame(hostile, hostile_decoder);
    ASSERT_TRUE(refusal.has_value());
    ASSERT_EQ(refusal->type, static_cast<std::uint8_t>(ServerFrameType::kError));
    auto err = wire::DecodeError(refusal->payload);
    ASSERT_TRUE(err.ok());
    EXPECT_EQ(err.value().category(), wire::ErrorCategory::kProtocol);
    EXPECT_EQ(err.value().detail_code(),
              static_cast<std::uint16_t>(wire::ProtocolDetail::kMalformedFrame));
    EXPECT_EQ(err.value().severity, wire::Severity::kFatal);
    ::close(hostile);

    // The good connection is untouched.
    SendFrame(good, ClientFrameType::kPing, {});
    auto pong = ReadFrame(good, good_decoder);
    ASSERT_TRUE(pong.has_value());
    EXPECT_EQ(pong->type, static_cast<std::uint8_t>(ServerFrameType::kPong));

    StopServer(good, good_decoder);
    ::close(good);
    server.join();
}

TEST_F(KwpEndpointTest, AMalformedFrameBehindAGoodOneIsRefusedAndTheConnectionCloses) {
    // AUDIT_001 07-6: the decoder met the second header while popping, and
    // the connection waited for bytes that were never owed.
    constexpr std::uint16_t kPort = 25463;
    auto listener = TcpServer::Listen(kPort);
    ASSERT_TRUE(listener.ok()) << listener.status().message();
    std::thread server([&] { RunReactor(listener.value()); });

    int fd = Connect(kPort);
    ASSERT_GE(fd, 0);
    const timeval bound{5, 0};
    ::setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &bound, sizeof(bound));
    wire::FrameDecoder decoder;
    ASSERT_TRUE(Handshake(fd, decoder));
    auto bytes = wire::EncodeFrame(static_cast<std::uint8_t>(ClientFrameType::kPing), 0, {});
    bytes.insert(bytes.end(), wire::kFrameHeaderSize, std::byte{0xFF});
    ASSERT_EQ(::write(fd, bytes.data(), bytes.size()), static_cast<ssize_t>(bytes.size()));
    auto pong = ReadFrame(fd, decoder);
    ASSERT_TRUE(pong.has_value());
    EXPECT_EQ(pong->type, static_cast<std::uint8_t>(ServerFrameType::kPong));
    auto error = ReadFrame(fd, decoder);
    EXPECT_TRUE(error.has_value() &&
                error->type == static_cast<std::uint8_t>(ServerFrameType::kError));
    std::byte rest[8];
    EXPECT_EQ(::read(fd, rest, sizeof(rest)), 0) << "the connection is still open";
    ::close(fd);

    wire::FrameDecoder stop_decoder;
    int stop = Connect(kPort);
    ASSERT_TRUE(Handshake(stop, stop_decoder));
    StopServer(stop, stop_decoder);
    ::close(stop);
    server.join();
}

TEST_F(KwpEndpointTest, AnUnfinishedHandshakeFrameOverThePreAuthCapClosesTheConnection) {
    // §3: with no pre-auth deadline, the pre-auth inbox is capped at 4 KiB.
    // On this path the bytes of a half-sent frame live in the decoder, not
    // the inbox, and the cap counts them: a `C_HELLO` declaring 64 KiB and
    // dripping its payload is closed once it holds more than 4 KiB, while a
    // finished handshake's connection takes a frame of that size.
    constexpr std::uint16_t kPort = 25460;
    auto listener = TcpServer::Listen(kPort);
    ASSERT_TRUE(listener.ok());
    std::thread server([&] { RunReactor(listener.value()); });

    int good = Connect(kPort);
    ASSERT_GE(good, 0);
    wire::FrameDecoder good_decoder;
    ASSERT_TRUE(Handshake(good, good_decoder));

    int hostile = Connect(kPort);
    ASSERT_GE(hostile, 0);
    const timeval timeout{5, 0};
    ASSERT_EQ(::setsockopt(hostile, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)), 0);
    constexpr std::uint32_t kDeclared = 64 * 1024;
    std::vector<std::byte> header(wire::kFrameHeaderSize);
    for (int i = 0; i < 4; ++i) {
        header[i] = static_cast<std::byte>((kDeclared >> (8 * i)) & 0xFF);
    }
    header[4] = static_cast<std::byte>(ClientFrameType::kHello);
    ASSERT_EQ(::send(hostile, header.data(), header.size(), MSG_NOSIGNAL),
              static_cast<ssize_t>(header.size()));
    // Dripped a kilobyte at a time, so each server read is one chunk well
    // under the cap: only the decoder's held bytes can trip it.
    const std::vector<std::byte> chunk(1024, std::byte{0x41});
    bool closed = false;
    for (int i = 0; i < 16 && !closed; ++i) {
        if (::send(hostile, chunk.data(), chunk.size(), MSG_NOSIGNAL) < 0) closed = true;
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    if (!closed) {
        std::byte buf[256];
        const ssize_t n = ::read(hostile, buf, sizeof(buf));
        EXPECT_FALSE(n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK))
            << "the server held 16 KiB of an unfinished C_HELLO without closing";
        closed = n <= 0;
    }
    EXPECT_TRUE(closed) << "the server answered an unfinished C_HELLO";
    ::close(hostile);

    // Authenticated, the connection is uncapped: an 8 KiB frame is answered.
    const std::vector<std::byte> big(8 * 1024, std::byte{0x42});
    SendFrame(good, ClientFrameType::kPing, big);
    auto pong = ReadFrame(good, good_decoder);
    ASSERT_TRUE(pong.has_value());
    EXPECT_EQ(pong->type, static_cast<std::uint8_t>(ServerFrameType::kPong));

    StopServer(good, good_decoder);
    ::close(good);
    server.join();
}

TEST_F(KwpEndpointTest, TwoConnectionsHoldSeparateSessions) {
    // The same property the newline protocol has (txn.md §10-8), over the
    // framed one: two clients on one dispatcher must not see each other's
    // transaction, and each holds its own statements and portals.
    constexpr std::uint16_t kPort = 25455;
    auto listener = TcpServer::Listen(kPort);
    ASSERT_TRUE(listener.ok());
    std::thread server([&] { RunReactor(listener.value()); });

    int a = Connect(kPort);
    int b = Connect(kPort);
    ASSERT_GE(a, 0);
    ASSERT_GE(b, 0);
    wire::FrameDecoder da, db;
    ASSERT_TRUE(Handshake(a, da));
    ASSERT_TRUE(Handshake(b, db));

    // `a` names a statement; `b` does not hold it.
    SendFrame(a, ClientFrameType::kParse, ParsePayload("mine", "SELECT id FROM t"));
    ASSERT_TRUE(ReadFrame(a, da).has_value());
    SendFrame(b, ClientFrameType::kBind, BindPayload("p", "mine"));
    auto refused = ReadFrame(b, db);
    ASSERT_TRUE(refused.has_value());
    ASSERT_EQ(refused->type, static_cast<std::uint8_t>(ServerFrameType::kError));
    auto err = wire::DecodeError(refused->payload);
    ASSERT_TRUE(err.ok());
    EXPECT_EQ(err.value().detail_code(),
              static_cast<std::uint16_t>(wire::ProtocolDetail::kUnknownStatement));

    StopServer(a, da);
    ::close(a);
    ::close(b);
    server.join();
}

TEST_F(KwpEndpointTest, AServedPortalIdleBeyondTheTimeoutIsReleased) {
    // §10's 60 s bound on the served path, which `kwp_session_test.cpp`
    // cannot reach: that test hands the session its clock, and the server
    // built every session with none, so the sweep ran and released nothing.
    constexpr std::uint16_t kPort = 25458;
    auto listener = TcpServer::Listen(kPort);
    ASSERT_TRUE(listener.ok()) << listener.status().message();
    std::thread server([&] { RunReactor(listener.value()); });

    int fd = Connect(kPort);
    ASSERT_GE(fd, 0);
    wire::FrameDecoder decoder;
    ASSERT_TRUE(Handshake(fd, decoder));
    SendFrame(fd, ClientFrameType::kParse, ParsePayload("s", "SELECT id FROM t"));
    SendFrame(fd, ClientFrameType::kBind, BindPayload("p", "s"));
    ASSERT_TRUE(ReadFrame(fd, decoder).has_value());  // S_PARSE_OK
    ASSERT_TRUE(ReadFrame(fd, decoder).has_value());  // S_BIND_OK

    clock_.Jump(kPortalIdleTimeoutNs + 1);

    // The sweep runs on the reactor's next timer pass, which an idle block
    // bounds; ask until it has, rather than guessing how long that is. A
    // describe does not refresh the portal's idleness, and while the portal
    // lives it is refused as unexecuted - a different category.
    std::optional<wire::WireError> answer;
    for (int attempt = 0; attempt < 250; ++attempt) {
        wire::PayloadWriter w;
        w.U8(2);  // portal
        w.Str("p");
        SendFrame(fd, ClientFrameType::kDescribe, w.Take());
        SendFrame(fd, ClientFrameType::kSync, {});
        auto error = ReadFrame(fd, decoder);
        ASSERT_TRUE(error.has_value());
        ASSERT_EQ(error->type, static_cast<std::uint8_t>(ServerFrameType::kError));
        ASSERT_TRUE(ReadFrame(fd, decoder).has_value());  // S_READY
        auto decoded = wire::DecodeError(error->payload);
        ASSERT_TRUE(decoded.ok());
        if (decoded.value().category() == wire::ErrorCategory::kResourceExhausted) {
            answer = decoded.value();
            break;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    ASSERT_TRUE(answer.has_value()) << "the portal outlived its timeout by 5 s of reactor time";
    EXPECT_EQ(answer->detail_code(),
              static_cast<std::uint16_t>(wire::ResourceDetail::kPortalIdleTimeout));

    StopServer(fd, decoder);
    ::close(fd);
    server.join();
}

TEST_F(KwpEndpointTest, APipelinedStatementRepliesInOneWrite) {
    // BN-R7 (`workorder-bn-opt-read-update-path.md`): the frames a pipelined
    // PARSE/BIND/EXECUTE/SYNC earns leave in one `send()` at the statement's
    // completion. Flushing `S_PARSE_OK`/`S_BIND_OK` when the read submitted
    // the statement was a second write and a second client wake per
    // statement. Every batch below is one client write of under 200 bytes,
    // which loopback hands the server's read whole (a split read would count
    // one more write, and is the one way this cell could flake): the
    // handshake's reply, the statement's and STOP's are one write each - five
    // before BN-R7.
    constexpr std::uint16_t kPort = 25459;
    auto listener = TcpServer::Listen(kPort);
    ASSERT_TRUE(listener.ok()) << listener.status().message();
    std::thread server([&] { RunReactor(listener.value()); });

    int fd = Connect(kPort);
    ASSERT_GE(fd, 0);
    wire::FrameDecoder decoder;
    ASSERT_TRUE(Handshake(fd, decoder));

    const auto batch = [&](std::string_view sql, std::string_view name) {
        std::vector<std::byte> out;
        for (const auto& [type, payload] :
             {std::pair{ClientFrameType::kParse, ParsePayload(name, sql)},
              std::pair{ClientFrameType::kBind, BindPayload(name, name)},
              std::pair{ClientFrameType::kExecute, ExecutePayload(name, 0)},
              std::pair{ClientFrameType::kSync, std::vector<std::byte>{}}}) {
            const auto frame = wire::EncodeFrame(static_cast<std::uint8_t>(type), 0, payload);
            out.insert(out.end(), frame.begin(), frame.end());
        }
        ASSERT_EQ(::write(fd, out.data(), out.size()), static_cast<ssize_t>(out.size()));
    };

    batch("SELECT id, v FROM t", "s");
    for (ServerFrameType want : {ServerFrameType::kParseOk, ServerFrameType::kBindOk,
                                 ServerFrameType::kRowDesc, ServerFrameType::kRowBatch,
                                 ServerFrameType::kComplete, ServerFrameType::kReady}) {
        auto frame = ReadFrame(fd, decoder);
        ASSERT_TRUE(frame.has_value());
        EXPECT_EQ(frame->type, static_cast<std::uint8_t>(want));
    }

    batch("STOP", "stop");
    (void)ReadFrame(fd, decoder);
    ::close(fd);
    server.join();
    EXPECT_EQ(listener.value().reply_writes(), 3u);
}

}  // namespace
}  // namespace kds::server
