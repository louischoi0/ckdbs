#include "kds/server/standby_endpoint.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cerrno>
#include <chrono>
#include <condition_variable>
#include <cstring>
#include <list>
#include <mutex>
#include <optional>
#include <span>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include <fcntl.h>
#include <poll.h>
#include <sys/eventfd.h>
#include <sys/socket.h>
#include <unistd.h>

#include "kds/catalog/well_known.hpp"
#include "kds/server/accept_backoff.hpp"
#include "kds/server/command_dispatcher.hpp"
#include "kds/server/kwp_session.hpp"
#include "kds/server/session.hpp"
#include "kds/server/tcp_server.hpp"
#include "kds/server/wal_archive.hpp"
#include "kds/wire/handshake.hpp"
#include "kds/wire/kwp.hpp"

namespace kds::server {

namespace {

using Clock = std::chrono::steady_clock;

// What an unfinished handshake may hold, as a server's listener bounds it.
constexpr std::size_t kPreAuthBytes = 4096;
// What a client may leave unread, or send behind a `PROMOTE` not yet answered,
// before it is read no further.
constexpr std::size_t kPendingBytes = 64 * 1024;
// How long `Close` waits on a client that does not take its last bytes.
constexpr auto kCloseGrace = std::chrono::seconds(2);

// ---- A statement's words ------------------------------------------------------

struct Words {
    std::vector<std::string> upper;
    std::vector<std::size_t> at;  // each word's byte in the statement
};

Words Split(std::string_view sql) {
    Words out;
    while (!sql.empty() && (std::isspace(static_cast<unsigned char>(sql.back())) != 0 ||
                            sql.back() == ';')) {
        sql.remove_suffix(1);
    }
    for (std::size_t i = 0; i < sql.size();) {
        if (std::isspace(static_cast<unsigned char>(sql[i])) != 0) {
            ++i;
            continue;
        }
        out.at.push_back(i);
        std::string word;
        for (; i < sql.size() && std::isspace(static_cast<unsigned char>(sql[i])) == 0; ++i) {
            word += static_cast<char>(std::toupper(static_cast<unsigned char>(sql[i])));
        }
        out.upper.push_back(std::move(word));
    }
    return out;
}

// ---- A reply's one row ----------------------------------------------------------

class Row {
public:
    Row& Text(const char* name, std::optional<std::string> value) {
        parser::AstValue v;
        if (value.has_value()) {
            v.type = parser::ValueType::kStr;
            v.str_val = std::move(*value);
        }
        return Add(name, catalog::kTypeValVarchar, std::move(v));
    }
    Row& Int(const char* name, std::uint32_t type, std::optional<std::uint64_t> value) {
        parser::AstValue v;
        if (value.has_value()) {
            v.type = parser::ValueType::kInt;
            v.int_val = static_cast<std::int64_t>(*value);
        }
        return Add(name, type, std::move(v));
    }
    DispatchOutcome Into(ResultSink& sink) && {
        std::string bytes;
        Status s = sink.Describe(std::move(fields_));
        if (s.ok()) s = sink.EncodeValueRow(types_, values_, bytes);
        if (s.ok()) s = sink.Emit(bytes);
        DispatchOutcome outcome;
        outcome.status = s;
        outcome.response = s.ok() ? "SELECT" : "ERR " + s.message();
        return outcome;
    }

private:
    Row& Add(const char* name, std::uint32_t type, parser::AstValue value) {
        wire::FieldDescription field;
        field.name = name;
        field.type_oid = type;
        field.type_len = wire::WireTypeLen(type);
        fields_.push_back(std::move(field));
        types_.push_back(type);
        values_.push_back(std::move(value));
        return *this;
    }
    std::vector<wire::FieldDescription> fields_;
    std::vector<std::uint32_t> types_;
    std::vector<parser::AstValue> values_;
};

// The fields `SHOW STANDBY` and a promotion's reply share.
Row Position(const StandbyStatus& at, const char* state, std::uint64_t lineage,
             std::optional<std::string> unapplied) {
    const auto nonzero = [](std::uint64_t v) {
        return v == 0 ? std::nullopt : std::optional<std::uint64_t>(v);
    };
    Row row;
    row.Text("state", state)
        .Text("lineage", lineage == 0 ? std::nullopt
                                      : std::optional<std::string>(LineageText(lineage)))
        .Int("applied_lsn", catalog::kTypeValInt64, nonzero(at.applied_lsn))
        .Int("last_mark_time", catalog::kTypeValTimestamp, nonzero(at.mark_time_us))
        .Int("restart_lsn", catalog::kTypeValInt64, nonzero(at.restart_lsn))
        .Int("next_segment", catalog::kTypeValInt64,
             lineage == 0 ? std::nullopt : std::optional<std::uint64_t>(at.next_segment))
        .Text("segments_not_applied", std::move(unapplied))
        .Text("problem", at.problem.empty() ? std::nullopt
                                            : std::optional<std::string>(at.problem));
    return row;
}

DispatchOutcome Said(const char* text) {
    DispatchOutcome outcome;
    outcome.response = text;
    return outcome;
}

DispatchOutcome Refused(Status status) {
    DispatchOutcome outcome;
    outcome.response = "ERR " + status.message();
    outcome.status = std::move(status);
    return outcome;
}

struct Client {
    Client(int socket, const ClientSecurity& security, const std::string& server_info)
        : fd(socket),
          channel(security.channel ? security.channel() : nullptr),
          kwp(session, Handshake(server_info, channel != nullptr)),
          deadline(Clock::now() + std::chrono::milliseconds(StandbyEndpoint::kHandshakeMs)) {
        if (security.gate) {
            session.set_role(Role::kReadOnly);  // the floor, until the gate says more
            kwp.set_auth_gate(security.gate());
        }
        // No cancel is offered, so the identity is a name and no secret.
        kwp.set_identity(static_cast<std::uint64_t>(socket), 0);
    }
    ~Client() { ::close(fd); }
    Client(const Client&) = delete;
    Client& operator=(const Client&) = delete;

    static wire::HandshakeConfig Handshake(const std::string& info, bool tls) {
        wire::HandshakeConfig config;
        config.capabilities = wire::kServerCapabilities;
        config.server_info = info;
        config.tls_active = tls;
        return config;
    }

    const int fd;
    std::unique_ptr<WireChannel> channel;
    Session session;
    KwpSession kwp;  // borrows `session`
    wire::FrameDecoder decoder;
    std::string outbox;  // wire bytes
    const Clock::time_point deadline;
    ResultSink* promoting = nullptr;  // its `PROMOTE` waits for its answer here
    bool closing = false;             // closed once `outbox` is out
};

}  // namespace

struct StandbyEndpoint::Impl {
    Impl(Config c, StandbyControl& standby) : config(std::move(c)), control(standby) {}
    ~Impl() {
        if (listen_fd >= 0) ::close(listen_fd);
        if (wake_fd >= 0) ::close(wake_fd);
    }

    const Config config;
    StandbyControl& control;
    int listen_fd = -1;  // the thread's once it runs
    int wake_fd = -1;
    std::list<Client> clients;
    // A listener out of descriptors stays readable (`accept_backoff.hpp`): it
    // is left out of the poll until then.
    Clock::time_point accept_again{};
    std::thread thread;

    std::mutex mu;
    std::condition_variable accepting_ended;
    bool stop_accepting = false;
    bool accepting = true;
    bool quit = false;

    void Wake() {
        const std::uint64_t one = 1;
        (void)!::write(wake_fd, &one, sizeof(one));
    }

    // Null for a statement whose answer comes later.
    std::optional<DispatchOutcome> Answer(Client& client, std::string_view sql, ResultSink* sink) {
        const Words words = Split(sql);
        const auto is = [&](std::initializer_list<std::string_view> want) {
            return std::equal(want.begin(), want.end(), words.upper.begin(), words.upper.end());
        };
        if (is({"PING"})) return Said("PONG");
        const bool show = is({"SHOW", "STANDBY"});
        const bool promote = is({"PROMOTE"});
        if (!show && !promote && !is({"STOP"})) {
            return Refused(Status::Unsupported(
                (words.upper.empty() ? "an empty statement" : words.upper.front()) + " (byte " +
                std::to_string(words.at.empty() ? 0 : words.at.front()) +
                "): this instance is a standby and answers SHOW STANDBY, PROMOTE, STOP and PING "
                "alone; it reads no relation until it is promoted"));
        }
        if (client.session.role() != Role::kAdmin) {
            return Refused(Status::InvalidArgument(
                "permission: " + words.upper.front() + " (byte " +
                std::to_string(words.at.front()) + ") needs admin on a standby; this connection is " +
                GrantName(client.session.grant())));
        }
        if (show) return Show(*sink);
        if (promote) {
            if (!config.promotable) {
                return Refused(Status::Unsupported(
                    "PROMOTE (byte " + std::to_string(words.at.front()) +
                    "): standby_promotable = off, so this standby is never promoted; start it "
                    "again with the key on to allow it"));
            }
            if (!control.AskPromote()) {
                return Refused(Status::InvalidArgument(
                    "PROMOTE (byte " + std::to_string(words.at.front()) +
                    "): a promotion or a stop is under way already"));
            }
            client.promoting = sink;
            return std::nullopt;
        }
        if (!control.AskStop()) {
            return Refused(Status::InvalidArgument(
                "STOP (byte " + std::to_string(words.at.front()) +
                "): this standby is promoted and its server is starting; ask that server"));
        }
        return Said("OK bye");
    }

    DispatchOutcome Show(ResultSink& sink) {
        StandbyStatus at = control.status();
        std::optional<std::string> unapplied;
        if (at.lineage_id != 0) {
            auto held = ArchivedSegments(config.archive_dir, at.lineage_id, at.next_segment);
            if (held.ok()) {
                unapplied = SegmentRanges(held.value());
            } else if (at.problem.empty()) {
                at.problem = held.status().message();
            }
        }
        Row row = Position(at, StandbyStateName(at.state), at.lineage_id, std::move(unapplied));
        row.Int("promotable", catalog::kTypeValBool, config.promotable ? 1 : 0);
        return std::move(row).Into(sink);
    }

    // Runs `client`'s whole frames until one waits, and puts what they
    // answer in its outbox.
    void Serve(Client& client) {
        std::vector<std::byte> frames;
        while (client.promoting == nullptr && !client.closing) {
            auto frame = client.decoder.PopFrame();
            if (!frame.has_value()) break;
            const FrameAction action = client.kwp.OnFrame(*frame, frames);
            if (action.close) client.closing = true;
            if (!action.dispatch) continue;
            // A transaction frame has no sink, and none of the four has one.
            if (auto outcome = Answer(client, action.sql, action.sink); outcome.has_value()) {
                client.kwp.OnStatementComplete(*outcome, frames);
            }
        }
        Put(client, frames);
    }

    void Put(Client& client, const std::vector<std::byte>& frames) {
        if (frames.empty()) return;
        const std::string_view bytes(reinterpret_cast<const char*>(frames.data()), frames.size());
        if (client.channel == nullptr) {
            client.outbox.append(bytes);
        } else if (!client.channel->Send(bytes, client.outbox).ok()) {
            client.closing = true;
        }
    }

    // False once the client is gone.
    bool Read(Client& client) {
        char chunk[4096];
        const ssize_t n = ::recv(client.fd, chunk, sizeof(chunk), 0);
        if (n < 0) return errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR;
        if (n == 0) return false;
        std::string plain;
        const std::string_view wire(chunk, static_cast<std::size_t>(n));
        if (client.channel == nullptr) {
            plain = wire;
        } else if (!client.channel->OnWireData(wire, plain, client.outbox).ok()) {
            client.closing = true;
            return true;
        }
        const std::size_t held = client.decoder.buffered() + plain.size();
        if (!client.kwp.handshake_done() && held > kPreAuthBytes) return false;
        const auto* bytes = reinterpret_cast<const std::byte*>(plain.data());
        if (Status fed = client.decoder.Feed(std::span<const std::byte>(bytes, plain.size()));
            !fed.ok()) {
            Put(client, wire::EncodeFrame(static_cast<std::uint8_t>(wire::ServerFrameType::kError),
                                          0,
                                          wire::EncodeError(wire::ProtocolError(
                                              wire::ProtocolDetail::kMalformedFrame, fed.message(),
                                              wire::Severity::kFatal))));
            client.closing = true;
            return true;
        }
        Serve(client);
        return true;
    }

    // False once the client is gone, or closed with nothing left to send.
    static bool Write(Client& client) {
        while (!client.outbox.empty()) {
            const ssize_t n =
                ::send(client.fd, client.outbox.data(), client.outbox.size(), MSG_NOSIGNAL);
            if (n < 0) return errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR;
            client.outbox.erase(0, static_cast<std::size_t>(n));
        }
        return !client.closing;
    }

    // Hands the promotion's answer to the session that asked. A promoted
    // volume's session ends with it: what is asked next is the server's.
    void Deliver(const StatusOr<FollowEnd>& answer) {
        for (Client& client : clients) {
            if (client.promoting == nullptr) continue;
            ResultSink& sink = *std::exchange(client.promoting, nullptr);
            std::vector<std::byte> frames;
            if (answer.ok()) {
                const FollowEnd& end = answer.value();
                client.kwp.OnStatementComplete(
                    Position(end.at, "promoted", end.lineage_id, SegmentRanges(end.left)).Into(sink),
                    frames);
            } else {
                client.kwp.OnStatementComplete(Refused(answer.status()), frames);
            }
            Put(client, frames);
            Serve(client);  // the frames that waited behind it, `C_SYNC` the first
        }
    }

    void Accept() {
        const int fd = ::accept4(listen_fd, nullptr, nullptr, SOCK_NONBLOCK | SOCK_CLOEXEC);
        if (fd < 0) {
            if (AcceptBackoff::Short(errno)) {
                accept_again = Clock::now() + std::chrono::nanoseconds(AcceptBackoff::kRetryNs);
            }
            return;
        }
        if (clients.size() >= kMaxSessions ||
            !ConfigureAcceptedSocket(fd, config.tcp_keepalive_s).ok()) {
            ::close(fd);
            return;
        }
        Client& client = clients.emplace_back(fd, config.security, config.server_info);
        // Fail closed, as a server's listener does: a channel that could not be
        // made is never a session in the clear.
        if (config.security.channel && client.channel == nullptr) clients.pop_back();
    }

    void Run() {
        std::optional<Clock::time_point> ending;  // `Close`'s bound, once asked
        for (;;) {
            const bool backed_off = listen_fd >= 0 && Clock::now() < accept_again;
            std::vector<::pollfd> fds = {
                {wake_fd, POLLIN, 0},
                {control.answer_fd(), POLLIN, 0},
                {backed_off ? -1 : listen_fd, POLLIN, 0}};  // -1 is passed over
            bool handshaking = false;
            for (const Client& client : clients) {
                handshaking |= !client.kwp.handshake_done();
                const bool full =
                    client.outbox.size() >= kPendingBytes ||
                    (client.promoting != nullptr && client.decoder.buffered() >= kPendingBytes);
                const int events = (client.closing || full ? 0 : POLLIN) |
                                   (client.outbox.empty() ? 0 : POLLOUT);
                fds.push_back({client.fd, static_cast<short>(events), 0});
            }
            const int wait_ms = ending.has_value() ? 50
                                : backed_off       ? 100
                                : handshaking      ? 1000
                                                   : -1;
            (void)::poll(fds.data(), fds.size(), wait_ms);

            if ((fds[0].revents & POLLIN) != 0) {
                std::uint64_t n = 0;
                (void)!::read(wake_fd, &n, sizeof(n));
            }
            bool quitting = false;
            {
                std::lock_guard<std::mutex> hold(mu);
                quitting = quit;
                if ((stop_accepting || quit) && accepting) {
                    ::close(std::exchange(listen_fd, -1));
                    accepting = false;
                    accepting_ended.notify_all();
                }
            }
            std::size_t i = 3;
            for (auto it = clients.begin(); it != clients.end(); ++i) {
                Client& client = *it;
                bool alive = true;
                if ((fds[i].revents & (POLLIN | POLLHUP | POLLERR)) != 0 && !client.closing) {
                    alive = Read(client);
                }
                if (!client.kwp.handshake_done() && Clock::now() >= client.deadline) alive = false;
                it = alive ? std::next(it) : clients.erase(it);
            }
            if (auto answer = control.TakeAnswer(); answer.has_value()) Deliver(*answer);
            if (quitting && !ending.has_value()) {
                ending = Clock::now() + kCloseGrace;
                // One asked for and never answered: whoever ends this
                // endpoint ends the standby.
                Deliver(Status::InvalidArgument(
                    "PROMOTE: the standby stopped before it was promoted"));
                for (Client& client : clients) {
                    if (client.channel != nullptr) client.channel->Close(client.outbox);
                    client.closing = true;
                }
            }
            for (auto it = clients.begin(); it != clients.end();) {
                it = Write(*it) ? std::next(it) : clients.erase(it);
            }
            if (listen_fd >= 0 && (fds[2].revents & POLLIN) != 0) Accept();
            if (ending.has_value() && (clients.empty() || Clock::now() >= *ending)) {
                clients.clear();
                return;
            }
        }
    }
};

StandbyEndpoint::StandbyEndpoint(std::unique_ptr<Impl> impl) : impl_(std::move(impl)) {}
StandbyEndpoint::~StandbyEndpoint() { Close(); }

StatusOr<std::unique_ptr<StandbyEndpoint>> StandbyEndpoint::Open(Config config,
                                                                 StandbyControl& control) {
    auto impl = std::make_unique<Impl>(std::move(config), control);
    impl->wake_fd = ::eventfd(0, EFD_CLOEXEC | EFD_NONBLOCK);
    if (impl->wake_fd < 0) {
        return Status::IoError(std::string("standby: eventfd: ") + std::strerror(errno));
    }
    // Exclusive, unlike a server's sockets above one core: this one alone
    // answers for the volume.
    auto fd = OpenListenSocket(impl->config.port, /*reuse_port=*/false,
                               impl->config.listen_address);
    if (!fd.ok()) return fd.status();
    impl->listen_fd = fd.value();
    if (::fcntl(impl->listen_fd, F_SETFL, O_NONBLOCK) != 0 ||
        ::fcntl(impl->listen_fd, F_SETFD, FD_CLOEXEC) != 0) {
        return Status::IoError(std::string("standby: fcntl: ") + std::strerror(errno));
    }
    Impl* raw = impl.get();
    raw->thread = std::thread([raw] { raw->Run(); });
    return std::unique_ptr<StandbyEndpoint>(new StandbyEndpoint(std::move(impl)));
}

void StandbyEndpoint::StopAccepting() {
    std::unique_lock<std::mutex> hold(impl_->mu);
    impl_->stop_accepting = true;
    impl_->Wake();
    impl_->accepting_ended.wait(hold, [this] { return !impl_->accepting; });
}

void StandbyEndpoint::Close() {
    if (!impl_->thread.joinable()) return;
    {
        std::lock_guard<std::mutex> hold(impl_->mu);
        impl_->quit = true;
    }
    impl_->Wake();
    impl_->thread.join();
}

}  // namespace kds::server
