#pragma once

#include <cstdint>
#include <string>
#include <string_view>

#include "kds/base/status.hpp"

// The authorization model (docs/spec/protocol.md §14, decided 2026-08-13):
// three roles ordered by inclusion, held per authenticated user, checked
// once per statement against the class the dispatcher routes on.
//
//   readonly   SELECT/SHOW/DESCRIBE/ANALYZE, PING, transaction control,
//              and the session's own SET ISOLATION
//   readwrite  everything readonly may, plus INSERT/UPDATE/DELETE and
//              LOCK ADVISORY
//   admin      everything, including DDL, STOP, SYNC and server-wide SET
//
// Ranks, not grant sets, on purpose: v1's question is "how much may this
// connection do", and a total order answers it in one comparison with no
// storage beyond a word in the users file. Per-relation grants remain
// the future refinement (same §14) and slot in *under* this check - a
// rank decides whether the statement class is admissible at all, a grant
// would then decide it for the named relation - so nothing here is
// foreclosed.
//
// With `auth = off` every session holds kAdmin (session.hpp): an
// unauthenticated instance is the operator's own process, and refusing
// it anything would be authorization theater.
//
// **A capability beside the rank** (FR-S1, FR-Q1 (a);
// instructions/v3.6.0/workorder-fr-agent-role.md): a user's grant is a rank
// and, optionally, capabilities. A capability admits a closed list of
// statements whatever the rank and nothing else, so a session may hold the
// plan surface without holding what destroys - `readonly+plan` adopts a
// plan and can drop no table. The check stays one function a statement:
// `Admits` is the rank's comparison or one bit test. `plan` is the one
// capability (FR-Q7 (a): named for what it holds); its statements are
// `CREATE PLAN`, `ALTER PLAN`, `DROP PLAN` and `ADVISE PLAN`
// (`RequiredRole`, command_dispatcher.cpp). No statement gives, takes or
// widens a grant (FR-R7): a grant is a word in the users file.

namespace kds::server {

enum class Role : std::uint8_t {
    kReadOnly = 0,
    kReadWrite = 1,
    kAdmin = 2,
};

// The one comparison the model reduces to. Written as a named function
// rather than a bare `>=` at call sites, because the *ordering* is the
// design decision and this is its single home.
constexpr bool RoleCovers(Role held, Role required) noexcept {
    return static_cast<std::uint8_t>(held) >= static_cast<std::uint8_t>(required);
}

constexpr std::string_view RoleName(Role role) noexcept {
    switch (role) {
        case Role::kReadOnly: return "readonly";
        case Role::kReadWrite: return "readwrite";
        case Role::kAdmin: return "admin";
    }
    return "?";
}

// Exact, lowercase spellings only - a users file is security state, and
// "ReadOnly" silently meaning readonly is a lenience nobody audits.
inline StatusOr<Role> ParseRole(std::string_view text) {
    if (text == "readonly") return Role::kReadOnly;
    if (text == "readwrite") return Role::kReadWrite;
    if (text == "admin") return Role::kAdmin;
    return Status::InvalidArgument("role must be readonly, readwrite or admin, got '" +
                                   std::string(text) + "'");
}

// One bit a capability, in `Grant::capabilities`.
enum class Capability : std::uint8_t {
    kNone = 0,
    kPlan = 1u << 0,
};

// What a user holds: the users file's role column, `<rank>[+plan]`.
struct Grant {
    Role role = Role::kReadOnly;
    std::uint8_t capabilities = 0;

    constexpr bool Holds(Capability capability) const noexcept {
        return (capabilities & static_cast<std::uint8_t>(capability)) != 0;
    }
};

// What a statement asks: a rank, and the capability that admits it beside
// the rank (`kNone` for every statement but a capability's own).
struct Requirement {
    Role rank = Role::kAdmin;
    Capability capability = Capability::kNone;
};

// The whole check: the rank covers it, or the capability is held.
// `Holds(kNone)` is false, so a statement no capability names is the rank's
// comparison alone.
constexpr bool Admits(Grant held, Requirement required) noexcept {
    return RoleCovers(held.role, required.rank) || held.Holds(required.capability);
}

// The column as written: `readonly`, `readonly+plan`.
inline std::string GrantName(Grant grant) {
    std::string name(RoleName(grant.role));
    if (grant.Holds(Capability::kPlan)) name += "+plan";
    return name;
}

// Exact spellings, as `ParseRole`'s. **`admin+plan` is refused**: admin
// holds every statement, and a capability that changes nothing would be a
// spelling that enforces nothing.
inline StatusOr<Grant> ParseGrant(std::string_view text) {
    const std::size_t plus = text.find('+');
    auto role = ParseRole(text.substr(0, plus));
    if (!role.ok()) return role.status();
    Grant grant{role.value(), 0};
    if (plus == std::string_view::npos) return grant;
    const std::string_view capability = text.substr(plus + 1);
    if (capability != "plan") {
        return Status::InvalidArgument("capability must be plan, got '" +
                                       std::string(capability) + "'");
    }
    if (grant.role == Role::kAdmin) {
        return Status::InvalidArgument(
            "admin+plan: admin holds every statement, a capability adds nothing to it");
    }
    grant.capabilities = static_cast<std::uint8_t>(Capability::kPlan);
    return grant;
}

}  // namespace kds::server
