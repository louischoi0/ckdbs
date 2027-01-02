#include "kds/server/kwp_load_server.hpp"

#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cerrno>
#include <cstring>

#include "kds/base/float64.hpp"
#include "kds/base/interval.hpp"
#include "kds/base/uuid.hpp"
#include "kds/catalog/catalog.hpp"
#include "kds/exec/type_literals.hpp"
#include "kds/server/sys_views.hpp"

// KWP v0's socket half (`workplan-kwp-load.md` KL02/KL03, at 1769487). The syscall
// idioms are tcp_server.cpp's, including the MSG_NOSIGNAL lesson: a client
// hanging up without reading must cost a closed connection, never the
// process. Everything engine-shaped goes through CommandDispatcher's
// public surface - this file frames, sequences and refuses, and that is
// all it does.

namespace kds::server {

namespace {

Status SetNonBlocking(int fd) {
    int flags = ::fcntl(fd, F_GETFL, 0);
    if (flags < 0) {
        return Status::IoError(std::string("fcntl(F_GETFL) failed: ") + std::strerror(errno));
    }
    if (::fcntl(fd, F_SETFL, flags | O_NONBLOCK) < 0) {
        return Status::IoError(std::string("fcntl(F_SETFL) failed: ") + std::strerror(errno));
    }
    return Status::OK();
}

// One loaded field as the value a T1 statement would have carried for it.
//
// **A transliteration into the shape the storage gate already validates**,
// never a coercion and never a second gate (BI2): `exec::EncodeRow` is where
// a value meets its column, and each arm below hands it the form whose checks
// it already runs - an integer's fit, a bool's 0/1, a date's and a
// timestamp's range on their decoded `kInt` form, a char's width, a NULL
// against a `NOT NULL` column.
//
// **A decimal goes over as its literal text**, not as a decoded `kDecimal`:
// the decoded form is what an `UPDATE` carries back for a value already
// stored, so the storage gate trusts its precision, and a wire value has
// never been stored. Rendered through `FormatDecimal`, the inverse the
// literal parser is pinned against, so `decimal(5,2)` refuses an unscaled
// 10^9 exactly as it refuses the literal `'10000000.00'`.
//
// A fixed-width field of any other length is refused, never interpreted -
// which is also what makes every decode below infallible.
StatusOr<parser::AstValue> ValueOf(const wire::DecodedField& field,
                                   const wire::FieldDescription& desc) {
    parser::AstValue v;
    if (field.is_null) return v;  // kNull

    if (desc.type_len >= 0 && field.bytes.size() != static_cast<std::size_t>(desc.type_len)) {
        return Status::InvalidArgument("column '" + desc.name + "' carries " +
                                       std::to_string(field.bytes.size()) +
                                       " bytes where its width is " +
                                       std::to_string(desc.type_len));
    }
    const std::uint8_t scale = catalog::DecimalScaleOf(desc.type_mod);
    switch (desc.type_oid) {
        case catalog::kTypeValInt8:
        case catalog::kTypeValInt16:
        case catalog::kTypeValInt32:
        case catalog::kTypeValInt64:
        case catalog::kTypeValDate:
        case catalog::kTypeValTimestamp:
            v.type = parser::ValueType::kInt;
            v.int_val = wire::DecodeInt(field.bytes).value();
            return v;
        case catalog::kTypeValBool:
            // The byte as sent: anything but 0 or 1 is the storage gate's
            // refusal, not a truth value read into it.
            v.type = parser::ValueType::kInt;
            v.int_val = std::to_integer<std::int64_t>(field.bytes[0]);
            return v;
        case catalog::kTypeValUint64: {
            const std::uint64_t u = wire::DecodeUint64(field.bytes).value();
            v.type = parser::ValueType::kInt;
            v.int_val = static_cast<std::int64_t>(u);
            // The digit text preserves the full unsigned range through
            // the uint64 encode path (ast.hpp's raw_int_text note).
            v.raw_int_text = std::to_string(u);
            return v;
        }
        case catalog::kTypeValDecimal:
            v.type = parser::ValueType::kStr;
            v.str_val = exec::FormatDecimal(wire::DecodeInt(field.bytes).value(), scale);
            return v;
        case catalog::kTypeValDecimalWide:
            v.type = parser::ValueType::kStr;
            v.str_val = exec::FormatDecimalWide(wire::DecodeDecimalWide(field.bytes).value(), scale);
            return v;
        case catalog::kTypeValUuid:
            // Any 16 bytes are a uuid, so there is nothing for a gate to refuse.
            v.type = parser::ValueType::kUuid;
            LoadUuid(std::span<const std::byte>(field.bytes).first<kUuidBytes>(), v.dec_hi,
                     v.int_val);
            return v;
        case catalog::kTypeValInterval: {
            const auto bytes = std::span<const std::byte>(field.bytes).first<kIntervalBytes>();
            if (!IntervalPadIsZero(bytes)) {
                return Status::InvalidArgument("column '" + desc.name +
                                               "': the last four bytes of an interval must be zero");
            }
            v.type = parser::ValueType::kInterval;
            LoadInterval(bytes, v.dec_hi, v.int_val);
            return v;
        }
        case catalog::kTypeValFloat: {
            // Admitted here and not at the gate alone: an index or a group
            // key is made of this value too, and has one form of a number.
            auto bits = exec::AdmitFloat64(Float64Of(wire::DecodeInt(field.bytes).value()));
            if (!bits.ok()) return bits.status().WithContext("column '" + desc.name + "'");
            v.type = parser::ValueType::kFloat;
            v.int_val = bits.value();
            return v;
        }
        case catalog::kTypeValVector: {
            // Admitted here as a float64 is, in its one form of a value.
            auto bytes = exec::AdmitVector(
                std::string(reinterpret_cast<const char*>(field.bytes.data()), field.bytes.size()),
                catalog::VectorDimensionsOf(desc.type_mod));
            if (!bytes.ok()) return bytes.status().WithContext("column '" + desc.name + "'");
            v.type = parser::ValueType::kVector;
            v.str_val = std::move(bytes.value());
            return v;
        }
        case catalog::kTypeValBytea:  // any bytes: nothing for a gate to refuse
        case catalog::kTypeValChar:
        case catalog::kTypeValVarchar:
            v.type = desc.type_oid == catalog::kTypeValBytea ? parser::ValueType::kBytes
                                                             : parser::ValueType::kStr;
            v.str_val.assign(reinterpret_cast<const char*>(field.bytes.data()),
                             field.bytes.size());
            return v;
        default:
            // Unreachable through a catalog-built schema, whose every type
            // is named above.
            return Status::Unsupported("column '" + desc.name + "': no load encoding for type " +
                                       std::to_string(desc.type_oid));
    }
}

}  // namespace

StatusOr<KwpLoadServer> KwpLoadServer::Listen(std::uint16_t port, std::uint32_t keepalive_s) {
    int fd = ::socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (fd < 0) {
        return Status::IoError(std::string("socket() failed: ") + std::strerror(errno));
    }
    int reuse = 1;
    ::setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = htons(port);
    // POSIX's own sockaddr idiom, not a persisted-format cast (rules.md #2
    // is about our formats; tcp_server.cpp states the same).
    if (::bind(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
        Status s = Status::IoError(std::string("bind() failed: ") + std::strerror(errno));
        ::close(fd);
        return s;
    }
    if (::listen(fd, kListenBacklog) < 0) {
        Status s = Status::IoError(std::string("listen() failed: ") + std::strerror(errno));
        ::close(fd);
        return s;
    }
    return KwpLoadServer(fd, keepalive_s);
}

KwpLoadServer::KwpLoadServer(KwpLoadServer&& other) noexcept
    : listen_fd_(other.listen_fd_),
      keepalive_s_(other.keepalive_s_),
      scheduler_(other.scheduler_),
      dispatcher_(other.dispatcher_),
      log_(other.log_),
      next_load_id_(other.next_load_id_),
      clients_(std::move(other.clients_)) {
    other.listen_fd_ = -1;
    other.scheduler_ = nullptr;
}

KwpLoadServer& KwpLoadServer::operator=(KwpLoadServer&& other) noexcept {
    if (this != &other) {
        Detach();
        CloseIfOpen();
        listen_fd_ = other.listen_fd_;
        keepalive_s_ = other.keepalive_s_;
        scheduler_ = other.scheduler_;
        dispatcher_ = other.dispatcher_;
        log_ = other.log_;
        next_load_id_ = other.next_load_id_;
        clients_ = std::move(other.clients_);
        other.listen_fd_ = -1;
        other.scheduler_ = nullptr;
    }
    return *this;
}

KwpLoadServer::~KwpLoadServer() {
    Detach();
    CloseIfOpen();
}

void KwpLoadServer::CloseIfOpen() noexcept {
    if (listen_fd_ >= 0) {
        ::close(listen_fd_);
        listen_fd_ = -1;
    }
}

Status KwpLoadServer::Attach(sched::Scheduler& scheduler, CommandDispatcher& dispatcher,
                             Logger* log) {
    scheduler_ = &scheduler;
    dispatcher_ = &dispatcher;
    log_ = log;
    if (Status s = SetNonBlocking(listen_fd_); !s.ok()) return s;
    return scheduler_->RegisterIoHandler(listen_fd_, sched::IoInterest::kReadable,
                                         [this](const sched::IoEvent&) { OnListenerReadable(); });
}

void KwpLoadServer::Detach() noexcept {
    if (scheduler_ == nullptr) return;
    for (auto& [fd, conn] : clients_) {
        if (conn.phase == Phase::kLoading && dispatcher_ != nullptr) {
            conn.session.set_rollback_cause(stats::TxnEnd::kCloseRollback);
            (void)dispatcher_->DispatchInternal("ROLLBACK", &conn.session);
        }
        (void)scheduler_->UnregisterIoHandler(fd);
        ::close(fd);
    }
    clients_.clear();
    accept_backoff_.Cancel(*scheduler_);
    if (listen_fd_ >= 0) (void)scheduler_->UnregisterIoHandler(listen_fd_);
    scheduler_ = nullptr;
}

void KwpLoadServer::OnListenerReadable() {
    for (;;) {
        int client_fd = ::accept4(listen_fd_, nullptr, nullptr, SOCK_CLOEXEC);
        if (client_fd < 0) {
            // Read before anything else can move it.
            const int err = errno;
            if (AcceptBackoff::Short(err)) {
                accept_backoff_.Pause(*scheduler_, listen_fd_, err, log_, "kwp",
                                      [this](const sched::IoEvent&) { OnListenerReadable(); });
            } else if (err == EAGAIN || err == EWOULDBLOCK) {
                accept_backoff_.CaughtUp();
            }
            return;  // drained, a transient error, or backed off
        }
        if (!SetNonBlocking(client_fd).ok()) {
            ::close(client_fd);
            continue;
        }
        // Fail closed, as the default port does.
        if (Status s = ConfigureAcceptedSocket(client_fd, keepalive_s_); !s.ok()) {
            if (logging(LogLevel::kWarn)) log_->Warn("kwp", s.message());
            ::close(client_fd);
            continue;
        }
        clients_.emplace(client_fd, Connection{});
        Status s = scheduler_->RegisterIoHandler(
            client_fd, sched::IoInterest::kReadable,
            [this, client_fd](const sched::IoEvent& event) { OnClientEvent(client_fd, event); });
        if (!s.ok()) {
            clients_.erase(client_fd);
            ::close(client_fd);
        }
        if (logging(LogLevel::kDebug)) log_->Debug("kwp", "connection accepted");
    }
}

void KwpLoadServer::OnClientEvent(int client_fd, const sched::IoEvent& event) {
    if (event.writable) {
        auto it = clients_.find(client_fd);
        if (it == clients_.end()) return;
        if (!FlushOutbox(client_fd, it->second)) return;
        SyncWriteInterest(client_fd, it->second);
    }
    if (event.readable) OnClientReadable(client_fd);
}

void KwpLoadServer::OnClientReadable(int client_fd) {
    auto it = clients_.find(client_fd);
    if (it == clients_.end()) return;

    std::byte chunk[4096];
    ssize_t n = ::read(client_fd, chunk, sizeof(chunk));
    if (n == 0) {
        CloseClient(client_fd);  // orderly hangup; a mid-load one rolls back
        return;
    }
    if (n < 0) {
        if (errno == EAGAIN || errno == EWOULDBLOCK) return;
        CloseClient(client_fd);
        return;
    }
    if (Status s = it->second.decoder.Feed(std::span(chunk, static_cast<std::size_t>(n)));
        !s.ok()) {
        // Framing corruption has no resync (kwp.hpp): close.
        CloseClient(client_fd);
        return;
    }
    if (!DrainFrames(client_fd, it->second)) return;
    SyncWriteInterest(client_fd, it->second);
}

bool KwpLoadServer::DrainFrames(int client_fd, Connection& conn) {
    while (auto frame = conn.decoder.PopFrame()) {
        if (!HandleFrame(client_fd, conn, frame.value())) return false;
        auto it = clients_.find(client_fd);
        if (it == clients_.end()) return false;
    }
    if (conn.decoder.failed()) {
        // A bad header behind a good frame, which `Feed` does not read.
        CloseClient(client_fd);
        return false;
    }
    return true;
}

bool KwpLoadServer::HandleFrame(int client_fd, Connection& conn,
                                const wire::DecodedFrame& frame) {
    const auto type = static_cast<wire::ClientFrameType>(frame.type);

    // The two frames legal in every phase past the handshake (KW4).
    if (conn.phase != Phase::kAwaitHello && type == wire::ClientFrameType::kPing) {
        Send(conn, wire::ServerFrameType::kPong, {});
        return true;
    }
    if (type == wire::ClientFrameType::kTerminate) {
        CloseClient(client_fd);
        return false;
    }

    switch (conn.phase) {
        case Phase::kAwaitHello: {
            if (type != wire::ClientFrameType::kHello) {
                SendError(conn, wire::ProtocolDetail::kUnexpectedFrame, "expected C_HELLO first");
                CloseClient(client_fd);
                return false;
            }
            auto hello = wire::DecodeClientHello(frame.payload);
            if (!hello.ok()) {
                SendError(conn, wire::ProtocolDetail::kBadMagic, hello.status().message());
                CloseClient(client_fd);
                return false;
            }
            // The default port's own negotiation: a demand this plaintext
            // port cannot meet - `TLS_REQUIRED`, SCRAM - is refused, never
            // passed over. This endpoint mints no session id and no cancel
            // key: it has no cancel connection and no session state to name,
            // so both stay zero.
            wire::HandshakeConfig config;
            config.capabilities = wire::kCapBulkLoad;
            config.server_info = "kds-load";
            const wire::HandshakeOutcome outcome =
                wire::Negotiate(hello.value(), config, /*auth_required=*/false, 0, 0);
            if (!outcome.accepted) {
                Send(conn, wire::ServerFrameType::kError, wire::EncodeError(outcome.error));
                CloseClient(client_fd);
                return false;
            }
            // **The one `S_HELLO` payload** (`wire::EncodeServerHello`):
            // the frame numbers are shared with the default port, so a
            // different payload under the same number would decode as
            // garbage at a client pointed at the wrong endpoint.
            Send(conn, wire::ServerFrameType::kHello, wire::EncodeServerHello(outcome.hello));
            conn.phase = Phase::kIdle;
            return true;
        }

        case Phase::kIdle: {
            if (type == wire::ClientFrameType::kLoadBegin) {
                HandleLoadBegin(conn, frame.payload);
                return true;
            }
            SendError(conn, wire::ProtocolDetail::kUnexpectedFrame, "frame not legal outside a load session");
            return true;
        }

        case Phase::kLoading: {
            switch (type) {
                case wire::ClientFrameType::kLoadChunk:
                    HandleLoadChunk(conn, frame);
                    return true;
                case wire::ClientFrameType::kLoadEnd:
                    HandleLoadEnd(conn, /*abort=*/false);
                    return true;
                case wire::ClientFrameType::kLoadAbort:
                    HandleLoadEnd(conn, /*abort=*/true);
                    return true;
                default:
                    // KW4's modality: the load is dead and the transaction
                    // with it - v0's collapse of §5's discard-to-sync.
                    SendError(conn, wire::ProtocolDetail::kUnexpectedFrame, "frame not legal inside a load session");
                    conn.session.set_rollback_cause(stats::TxnEnd::kAbort);
                    (void)dispatcher_->DispatchInternal("ROLLBACK", &conn.session);
                    conn.phase = Phase::kIdle;
                    conn.load = LoadState{};
                    return true;
            }
        }
    }
    return true;
}

void KwpLoadServer::HandleLoadBegin(Connection& conn, std::span<const std::byte> payload) {
    auto begin = wire::DecodeLoadBegin(payload);
    if (!begin.ok()) {
        SendError(conn, wire::ProtocolDetail::kMalformedPayload, begin.status().message());
        return;
    }
    if (begin.value().flags != 0) {
        SendError(conn, wire::ProtocolDetail::kMalformedPayload, "C_LOAD_BEGIN flags are reserved 0");
        return;
    }

    // A statement head (BF-R9): the load binds outside `DispatchAndStage`,
    // so it publishes this core's epoch and revalidates the catalog itself.
    const CommandDispatcher::StatementEpochScope epoch(*dispatcher_);
    auto& catalog = dispatcher_->catalog();
    // `ns.t` or `t`, a bare name in the load session's namespace - `public`,
    // a load having no `USE` (namespace.md NS5) - as every chunk's insert
    // resolves it, and under the session's view.
    const auto [qualifier, bare] = SplitQualifiedArg(begin.value().relation);
    auto oid = dispatcher_->ResolveRelationName(conn.session, qualifier, bare);
    if (!oid.ok()) {
        SendError(conn, oid.status());
        return;
    }
    auto access = catalog.InitTableAccess(oid.value());
    if (!access.ok()) {
        SendError(conn, access.status());
        return;
    }
    const catalog::Schema& schema = access.value()->schema;

    // **Everything read off `schema` is read here, before the BEGIN.**
    // `Dispatch` is a statement boundary and drops this core's catalog
    // cache when the schema word has moved (AT-S2), which frees the entry
    // `schema` refers into - so what the load needs is copied out first and
    // the borrow is not touched again.
    //
    // **Every column, the tuple key first** (bulkinsert.md BI15): field 0 is the
    // Keystone id, and a row names it or leaves it NULL for the engine to
    // issue - per row, so one chunk may mix the two as one T1 statement may.
    // Every storable type loads (BI16); no column is refused here.
    LoadState load;
    load.qualifier = std::string(qualifier);
    load.relation = std::string(bare);
    // Every chunk's rows are positional against this shape, and each chunk
    // re-resolves the relation by name: a drop and an add of equal net width
    // between here and a chunk's `IX` would land values in other columns,
    // so the chunk is refused unless the relation is still this one in this
    // shape (BW-Q10).
    load.shape = parser::DescribedShape{oid.value(), catalog::ColumnSetDigest(schema)};
    load.fields = wire::DescribeSchema(schema);

    // The implicit transaction (KW5, BI11): the same BEGIN the text
    // protocol runs, so every semantics is the session's own. A session
    // already inside a transaction is refused by BEGIN itself. **Exempt
    // from the transaction lifetime ceiling** (docs/spec/txn.md §1,
    // exemption 4): this listener has no sweep, because a bulk load may
    // honestly outlive `txn_lifetime_ceiling_ms`.
    if (auto out = dispatcher_->DispatchInternal("BEGIN", &conn.session);
        out.response.rfind("ERR", 0) == 0) {
        SendError(conn, OutcomeStatus(out));
        return;
    }

    conn.load = std::move(load);
    conn.load.load_id = next_load_id_++;
    conn.phase = Phase::kLoading;

    // S_LOAD_READY: the numbers, then every column's field descriptor in the
    // S_ROW_DESC encoding - one description format on the wire (CC2's
    // argument), stated by the server so drift is impossible.
    wire::PayloadWriter w;
    w.U64(conn.load.load_id);
    w.U16(kKwpLoadWindow);
    w.U32(kKwpMaxChunkBytes);
    w.U16(static_cast<std::uint16_t>(conn.load.fields.size()));
    auto head = w.Take();
    wire::EncodeRowDescription(conn.load.fields, head);
    Send(conn, wire::ServerFrameType::kLoadReady, head);

    if (logging(LogLevel::kInfo)) {
        log_->Info("kwp", "load " + std::to_string(conn.load.load_id) + " on " +
                              conn.load.relation + " begins");
    }
}

void KwpLoadServer::HandleLoadChunk(Connection& conn, const wire::DecodedFrame& frame) {
    const CommandDispatcher::StatementEpochScope epoch(*dispatcher_);  // BF-R9
    const auto fail_load = [&](const Status& status) {
        SendError(conn, status);
        // The load failed: the engine's rollback, not the client's (DF-Q13 (a)).
        conn.session.set_rollback_cause(stats::TxnEnd::kAbort);
        (void)dispatcher_->DispatchInternal("ROLLBACK", &conn.session);
        conn.phase = Phase::kIdle;
        conn.load = LoadState{};
    };

    if (frame.payload.size() > kKwpMaxChunkBytes) {
        fail_load(Status::InvalidArgument("chunk exceeds the announced max_chunk_bytes"));
        return;
    }
    wire::PayloadReader reader(frame.payload);
    auto header = wire::DecodeLoadChunkHeader(reader);
    if (!header.ok()) {
        fail_load(Status::InvalidArgument(header.status().message()));
        return;
    }
    if (header.value().load_id != conn.load.load_id) {
        fail_load(Status::InvalidArgument("chunk names a load this connection is not running"));
        return;
    }
    if (header.value().chunk_seq != conn.load.next_seq) {
        fail_load(Status::InvalidArgument("chunk_seq " + std::to_string(header.value().chunk_seq) +
                                  ", expected " + std::to_string(conn.load.next_seq) +
                                  " (BI14: no resume, no reorder)"));
        return;
    }

    auto rows = wire::DecodeRowBatch(reader.Rest(), conn.load.fields.size());
    if (!rows.ok()) {
        fail_load(Status::InvalidArgument(rows.status().message()));
        return;
    }
    if (rows.value().size() != header.value().row_count) {
        fail_load(Status::InvalidArgument("row_count disagrees with the rows the chunk holds"));
        return;
    }

    // Wire rows to the parser's value shape - the one conversion in the
    // path, and it is a *transliteration*, not a coercion: the column's
    // type decides at the same gates a T1 statement goes through.
    //
    // **The tuple key field decides the row's arity** (BI15): NULL leaves it out,
    // which is a T1 row that omits its tuple key and takes an issued id; a value
    // keeps it, which is a T1 row that names one. The tuple key is never NULL in
    // a relation, so the NULL has no other reading to collide with.
    const std::string chunk = "chunk " + std::to_string(header.value().chunk_seq);
    parser::InsertStmt stmt;
    stmt.schema = conn.load.qualifier;
    stmt.table_name = conn.load.relation;
    stmt.described = conn.load.shape;
    stmt.rows.reserve(rows.value().size());
    for (std::size_t r = 0; r < rows.value().size(); ++r) {
        const std::vector<wire::DecodedField>& row = rows.value()[r];
        std::vector<parser::AstValue> values;
        values.reserve(row.size());
        // Every field, a NULL tuple key included: the insert path reads a full row
        // with a NULL tuple key as one asking for an issued id, and refuses a
        // row of another width on a relation whose columns were changed by
        // ALTER TABLE since this load described them (BW-Q9).
        for (std::size_t f = 0; f < row.size(); ++f) {
            auto v = ValueOf(row[f], conn.load.fields[f]);
            if (!v.ok()) {
                fail_load(v.status().WithContext(chunk + ", row " + std::to_string(r + 1)));
                return;
            }
            values.push_back(std::move(v.value()));
        }
        stmt.rows.push_back(std::move(values));
    }

    // BI2, through KL04's seam: this IS the T1 path.
    auto out = dispatcher_->ExecuteInsert(stmt, conn.session);
    if (out.response.rfind("ERR", 0) == 0) {
        // The refusal keeps its code - a named key's `AlreadyExists` is what
        // a loader switches on - and the line its row ordinal rides in.
        const Status cause = OutcomeStatus(out);
        fail_load(cause.WithContext(chunk));
        return;
    }

    conn.load.rows_accepted += stmt.rows.size();
    ++conn.load.next_seq;

    wire::PayloadWriter w;
    w.U64(conn.load.load_id);
    w.U32(header.value().chunk_seq);
    w.U64(conn.load.rows_accepted);
    const auto payload = w.Take();
    Send(conn, wire::ServerFrameType::kLoadAck, payload);
}

void KwpLoadServer::HandleLoadEnd(Connection& conn, bool abort) {
    const std::uint64_t rows = abort ? 0 : conn.load.rows_accepted;
    auto out = dispatcher_->DispatchInternal(abort ? "ROLLBACK" : "COMMIT", &conn.session);
    if (!abort && out.response.rfind("ERR", 0) == 0) {
        // The carried code where there is one, as the chunk path reads it.
        SendError(conn, OutcomeStatus(out));
        (void)dispatcher_->DispatchInternal("ROLLBACK", &conn.session);
        conn.phase = Phase::kIdle;
        conn.load = LoadState{};
        return;
    }

    // `Text` and not `Str`, which is the query surface's `S_COMPLETE` shape
    // (§7: `{tag Text, rows_affected u64}`) - one frame number, one payload.
    wire::PayloadWriter w;
    w.Text(abort ? "ABORT" : "LOAD");
    w.U64(rows);
    Send(conn, wire::ServerFrameType::kComplete, w.Take());

    if (logging(LogLevel::kInfo)) {
        log_->Info("kwp", "load " + std::to_string(conn.load.load_id) +
                              (abort ? " aborted" : " committed " + std::to_string(rows) +
                                                        " row(s)"));
    }
    conn.phase = Phase::kIdle;
    conn.load = LoadState{};
}

void KwpLoadServer::Send(Connection& conn, wire::ServerFrameType type,
                         std::span<const std::byte> payload) {
    const auto bytes = wire::EncodeFrame(static_cast<std::uint8_t>(type), 0, payload);
    conn.outbox.insert(conn.outbox.end(), bytes.begin(), bytes.end());
}

void KwpLoadServer::SendError(Connection& conn, wire::ProtocolDetail detail,
                              std::string_view message) {
    // **The one `S_ERROR` payload** (`wire::EncodeError`, §11): a code a
    // client switches on, a `retryable` bit, a severity, and the message.
    // The private `{Str code, Str message}` this replaced was a second
    // shape under a shared frame number, and its "code" was a *word* - so
    // no client could branch on it without matching strings.
    Send(conn, wire::ServerFrameType::kError,
         wire::EncodeError(wire::ProtocolError(detail, std::string(message),
                                               wire::Severity::kError)));
}

void KwpLoadServer::SendError(Connection& conn, const Status& status) {
    Send(conn, wire::ServerFrameType::kError, wire::EncodeError(wire::ErrorFromStatus(status)));
}

bool KwpLoadServer::FlushOutbox(int client_fd, Connection& conn) {
    while (!conn.outbox.empty()) {
        // MSG_NOSIGNAL: a hung-up reader is a closed connection, never a
        // SIGPIPE through the whole server (tcp_server.cpp's lesson).
        ssize_t n = ::send(client_fd, conn.outbox.data(), conn.outbox.size(), MSG_NOSIGNAL);
        if (n < 0) {
            if (errno == EAGAIN || errno == EWOULDBLOCK) return true;
            CloseClient(client_fd);
            return false;
        }
        conn.outbox.erase(conn.outbox.begin(), conn.outbox.begin() + n);
    }
    return true;
}

void KwpLoadServer::SyncWriteInterest(int client_fd, Connection& conn) {
    (void)FlushOutbox(client_fd, conn);
    auto it = clients_.find(client_fd);
    if (it == clients_.end()) return;
    const bool want = !it->second.outbox.empty();
    if (want == it->second.want_writable || scheduler_ == nullptr) return;
    auto interest = want ? static_cast<sched::IoInterest>(
                               static_cast<std::uint8_t>(sched::IoInterest::kReadable) |
                               static_cast<std::uint8_t>(sched::IoInterest::kWritable))
                         : sched::IoInterest::kReadable;
    if (scheduler_->ModifyIoHandler(client_fd, interest).ok()) {
        it->second.want_writable = want;
    }
}

void KwpLoadServer::CloseClient(int client_fd) {
    auto it = clients_.find(client_fd);
    if (it == clients_.end()) return;
    // A refusal that closes must still *say so*: the S_ERROR sits in the
    // outbox, and closing under it would hand the client a bare EOF where
    // the protocol promised a reason. One best-effort send - the socket
    // is nonblocking, so a full buffer loses the message rather than the
    // reactor, which is the right trade for a connection that is dying
    // anyway.
    if (!it->second.outbox.empty()) {
        (void)::send(client_fd, it->second.outbox.data(), it->second.outbox.size(),
                     MSG_NOSIGNAL);
    }
    if (it->second.phase == Phase::kLoading && dispatcher_ != nullptr) {
        // BI11: a connection dying mid-load unwinds its transaction.
        it->second.session.set_rollback_cause(stats::TxnEnd::kCloseRollback);
        (void)dispatcher_->DispatchInternal("ROLLBACK", &it->second.session);
    }
    if (scheduler_ != nullptr) (void)scheduler_->UnregisterIoHandler(client_fd);
    ::close(client_fd);
    clients_.erase(it);
}

}  // namespace kds::server
