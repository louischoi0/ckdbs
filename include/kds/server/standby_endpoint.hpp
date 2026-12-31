#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>

#include "kds/base/status.hpp"
#include "kds/server/client_security.hpp"
#include "kds/server/standby.hpp"

// **What a standby answers** (HA-AA-001-S3): the default port, speaking KWP/1
// under the same TLS and SCRAM keys as a server's, with four statements:
// `SHOW STANDBY`, `PROMOTE`, `STOP` and `PING`. Every other is refused by name,
// and none reaches a dispatcher: this process has none, so no statement can
// read a page the replay holds undecided writes on `[quiet-wrong]`. The first
// three need the `admin` rank where `auth = scram`.
//
// One thread of its own over blocking `poll`, since a follower applying a
// segment does not look up for seconds. It reads `StandbyControl` and the
// archive's directory and nothing else of the standby's.
//
// `PROMOTE` is answered when the promotion ends: refused and the session goes
// on, or done - the new server listens by then, on the port this endpoint let
// go of (`StopAccepting`) - and the session is closed.
namespace kds::server {

class StandbyEndpoint {
public:
    struct Config {
        std::uint16_t port = 0;
        std::string listen_address;
        ClientSecurity security;
        std::uint32_t tcp_keepalive_s = 0;
        bool promotable = true;  // `standby_promotable`
        std::string archive_dir;
        std::string server_info;
    };

    // Sessions held at once, and what one may take to finish its handshake:
    // the port may not be held closed to the operator by peers that never do.
    static constexpr std::size_t kMaxSessions = 64;
    static constexpr int kHandshakeMs = 10'000;

    // Binds, and answers from its own thread until `Close`. `control` must
    // outlive this object.
    static StatusOr<std::unique_ptr<StandbyEndpoint>> Open(Config config, StandbyControl& control);
    ~StandbyEndpoint();
    StandbyEndpoint(const StandbyEndpoint&) = delete;
    StandbyEndpoint& operator=(const StandbyEndpoint&) = delete;

    // Closes the listening socket, returning once it is; the sessions stay.
    void StopAccepting();
    // Sends what is owed - a promotion's answer (`StandbyControl::Answer`)
    // before all - then closes every session and ends the thread. Idempotent.
    void Close();

private:
    struct Impl;
    explicit StandbyEndpoint(std::unique_ptr<Impl> impl);
    std::unique_ptr<Impl> impl_;
};

}  // namespace kds::server
