#include "kds/server/client_security.hpp"

#include <cerrno>
#include <cstring>
#include <fstream>
#include <sstream>
#include <utility>

#if KDS_WITH_TLS
#include "kds/server/tls_channel.hpp"
#endif

namespace kds::server {

#if KDS_WITH_TLS

namespace {

// PEM files are read whole at startup and never again: the TLS context
// keeps its own copy of what it parsed, and a cert rotated on disk takes
// effect at the next start, stated rather than discovered.
StatusOr<std::string> ReadWholeFile(const std::string& path, const char* what) {
    std::ifstream in(path);
    if (!in) {
        return Status::NotFound(std::string(what) + " '" + path +
                                "' cannot be opened: " + std::strerror(errno));
    }
    std::ostringstream buf;
    buf << in.rdbuf();
    return buf.str();
}

}  // namespace

StatusOr<ClientSecurity> LoadClientSecurity(const ClientSecurityKeys& keys) {
    ClientSecurity out;
    if (keys.tls) {
        auto cert_pem = ReadWholeFile(keys.tls_cert_file, "tls_cert_file");
        if (!cert_pem.ok()) return cert_pem.status();
        auto key_pem = ReadWholeFile(keys.tls_key_file, "tls_key_file");
        if (!key_pem.ok()) return key_pem.status();
        auto ctx = TlsContext::NewServer(cert_pem.value(), key_pem.value());
        if (!ctx.ok()) return ctx.status();
        out.channel = [ctx = std::make_shared<const TlsContext>(std::move(ctx.value()))] {
            return ctx->NewChannel();
        };
    }
    if (keys.auth_scram) {
        auto store = FileCredentialStore::Load(keys.users_file);
        if (!store.ok()) return store.status();
        out.users = store.value().size();
        if (out.users == 0) {
            // An empty users file with auth on is a server nobody can
            // reach - almost certainly a provisioning step that never
            // ran, so it refuses loudly rather than starting uselessly.
            return Status::InvalidArgument("auth = scram, but users file '" + keys.users_file +
                                           "' holds no users; provision one with --add-user");
        }
        out.gate = [store = std::make_shared<const FileCredentialStore>(
                        std::move(store.value()))] {
            return std::make_unique<ScramAuthGate>(store.get());
        };
    }
    return out;
}

#else

StatusOr<ClientSecurity> LoadClientSecurity(const ClientSecurityKeys& keys) {
    if (keys.tls || keys.auth_scram) {
        return Status::NotImplemented(
            std::string(keys.tls ? "tls = on" : "auth = scram") +
            ", but this server was built without TLS (KDS_WITH_TLS=OFF); rebuild with OpenSSL or "
            "turn the key off");
    }
    return ClientSecurity{};
}

#endif

}  // namespace kds::server
