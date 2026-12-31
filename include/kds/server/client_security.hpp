#pragma once

#include <functional>
#include <memory>
#include <string>

#include "kds/base/status.hpp"
#include "kds/server/auth.hpp"
#include "kds/server/wire_channel.hpp"

// What a client connection has to pass before a statement of it is read: the
// TLS channel and the SCRAM gate, built from the boot keys. One loader for
// every process that opens the port - a server (`expeditor.cpp`) and a standby
// (`standby_endpoint.hpp`) - so neither can serve in the clear what the other
// secures.
//
// Built before the port binds: a bad certificate or users file refuses to
// serve rather than failing per connection.
namespace kds::server {

struct ClientSecurityKeys {
    bool tls = false;
    std::string tls_cert_file;
    std::string tls_key_file;
    bool auth_scram = false;
    std::string users_file;
};

struct ClientSecurity {
    // Unset where the key is off. Each keeps what it needs alive and may be
    // called from any thread.
    std::function<std::unique_ptr<WireChannel>()> channel;
    std::function<std::unique_ptr<AuthGate>()> gate;
    std::size_t users = 0;
};

// `NotImplemented` for a key this build was made without.
StatusOr<ClientSecurity> LoadClientSecurity(const ClientSecurityKeys& keys);

}  // namespace kds::server
