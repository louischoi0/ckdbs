#pragma once

#include <cstdint>
#include <unordered_map>
#include <vector>

#include "kds/base/log.hpp"
#include "kds/base/status.hpp"
#include "kds/sched/scheduler.hpp"
#include "kds/server/accept_backoff.hpp"
#include "kds/server/command_dispatcher.hpp"
#include "kds/server/tcp_server.hpp"
#include "kds/wire/error_registry.hpp"
#include "kds/wire/kwp.hpp"
#include "kds/wire/kwp_types.hpp"
#include "kds/wire/row_codec.hpp"

// KWP v0: the load endpoint (`workplan-kwp-load.md` KW1-KW7, at 1769487). A
// second listener, on `kwp_port`, speaking exactly the subset T2 needs - the
// handshake and the modal load session - while the query surface is the
// default port's KWP/1. TcpServer's shape deliberately: a reactor participant with
// fd-keyed connections, as thin as possible around the syscalls; the
// engine-facing work all happens through CommandDispatcher's public
// surface (ExecuteInsert and the session statements), so a load and a T1
// statement are indistinguishable from the write pipeline's side (BI2).
//
// The transaction story is KW5's: C_LOAD_BEGIN opens the implicit
// transaction with the same BEGIN the text protocol runs, every applied
// chunk is one ExecuteInsert under that session, C_LOAD_END commits and
// C_LOAD_ABORT - or the connection dying mid-load - rolls back. Zero new
// transaction code; every semantics (poisoning, unwind, first-updater-
// wins) is the session's own.

namespace kds::server {

// `[PROPOSED]` per BI7; parameters of the READY frame, never promises.
inline constexpr std::uint16_t kKwpLoadWindow = 4;
inline constexpr std::uint32_t kKwpMaxChunkBytes = 256u * 1024u;

class KwpLoadServer {
public:
    // `keepalive_s` is `tcp_keepalive_s` (`ConfigureAcceptedSocket`): a
    // vanished loader holds its load's open transaction, which is the
    // connection keepalive exists to end.
    static StatusOr<KwpLoadServer> Listen(std::uint16_t port,
                                          std::uint32_t keepalive_s = kDefaultTcpKeepaliveS);

    KwpLoadServer(KwpLoadServer&& other) noexcept;
    KwpLoadServer& operator=(KwpLoadServer&& other) noexcept;
    KwpLoadServer(const KwpLoadServer&) = delete;
    KwpLoadServer& operator=(const KwpLoadServer&) = delete;
    ~KwpLoadServer();

    Status Attach(sched::Scheduler& scheduler, CommandDispatcher& dispatcher,
                  Logger* log = nullptr);
    void Detach() noexcept;

    std::size_t open_connections() const noexcept { return clients_.size(); }

private:
    // The connection's modality (KW4): frames legal in one phase are
    // protocol errors in another, and the answer to an illegal frame is
    // S_ERROR followed by the load's death - v0's collapse of §5's
    // discard-to-sync, honest because a load client has nothing to resync.
    enum class Phase : std::uint8_t { kAwaitHello, kIdle, kLoading };

    struct LoadState {
        std::uint64_t load_id = 0;
        std::string qualifier;  // the namespace written, empty for none
        std::string relation;
        std::uint32_t next_seq = 0;      // strictly increasing from 0
        std::uint64_t rows_accepted = 0; // cumulative, echoed in every ACK
        // What S_LOAD_READY announced: every column, the tuple key as field 0.
        std::vector<wire::FieldDescription> fields;
        // The relation and column shape `fields` describes (BW-Q10).
        parser::DescribedShape shape;
    };

    struct Connection {
        wire::FrameDecoder decoder;
        std::vector<std::byte> outbox;
        bool want_writable = false;
        bool closing = false;
        Phase phase = Phase::kAwaitHello;
        LoadState load;
        // Braced: `Session`'s constructor is `explicit`, so aggregate-
        // initializing a Connection would have to copy-list-initialize this
        // member through it. Direct-list-initialization here is what makes
        // `Connection{}` legal without loosening the constructor.
        Session session{};
    };

    KwpLoadServer(int fd, std::uint32_t keepalive_s) noexcept
        : listen_fd_(fd), keepalive_s_(keepalive_s) {}
    void CloseIfOpen() noexcept;

    void OnListenerReadable();
    void OnClientEvent(int client_fd, const sched::IoEvent& event);
    void OnClientReadable(int client_fd);
    // Handles every complete frame the decoder holds. Returns false when
    // the connection was closed and must not be touched again.
    bool DrainFrames(int client_fd, Connection& conn);
    bool HandleFrame(int client_fd, Connection& conn, const wire::DecodedFrame& frame);

    // The load session's three verbs (KW4/KW5).
    void HandleLoadBegin(Connection& conn, std::span<const std::byte> payload);
    void HandleLoadChunk(Connection& conn, const wire::DecodedFrame& frame);
    void HandleLoadEnd(Connection& conn, bool abort);

    // Frame writers. Send() appends to the outbox and flushes what the
    // socket will take.
    void Send(Connection& conn, wire::ServerFrameType type, std::span<const std::byte> payload);
    // One `S_ERROR` payload with the query surface's (`wire::EncodeError`).
    // The protocol-shaped overload names a `ProtocolDetail`; the other
    // carries an engine `Status`, whose category and `retryable` bit reach
    // the client unchanged.
    void SendError(Connection& conn, wire::ProtocolDetail detail, std::string_view message);
    void SendError(Connection& conn, const Status& status);
    bool FlushOutbox(int client_fd, Connection& conn);
    void SyncWriteInterest(int client_fd, Connection& conn);
    void CloseClient(int client_fd);

    bool logging(LogLevel level) const noexcept {
        return log_ != nullptr && log_->enabled(level);
    }

    int listen_fd_;
    std::uint32_t keepalive_s_ = kDefaultTcpKeepaliveS;
    sched::Scheduler* scheduler_ = nullptr;
    CommandDispatcher* dispatcher_ = nullptr;
    Logger* log_ = nullptr;
    AcceptBackoff accept_backoff_;  // the listener's, cancelled by `Detach`
    std::uint64_t next_load_id_ = 1;
    std::unordered_map<int, Connection> clients_;
};

}  // namespace kds::server
