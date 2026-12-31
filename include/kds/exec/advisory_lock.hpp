#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

#include "kds/base/status.hpp"

// `LOCK ADVISORY <class>, <id> [SHARED | EXCLUSIVE] [WAIT <n> MS | IF
// AVAILABLE] [;]` (`docs/spec/txn.md` §5a): the syntax alone. A dispatcher
// verb beside `LOCK STATISTICS`: its words are matched as identifiers by text,
// nothing is reserved and no fingerprint moves.
//
// Read by the lexer's tokens, so `1001,42` is two numbers and an id keeps its
// sign down to `INT64_MIN`. Every refusal carries the byte of the offending
// token in `line`.

namespace kds::exec {

struct AdvisoryLockStmt {
    std::int32_t cls = 0;
    std::int64_t id = 0;
    bool shared = false;
    bool if_available = false;
    // `WAIT <n> MS`, at least 1; `wait_at` is the byte of `WAIT`.
    std::optional<std::int64_t> wait_ms;
    std::size_t wait_at = 0;
};

StatusOr<AdvisoryLockStmt> ParseAdvisoryLock(std::string_view line);

}  // namespace kds::exec
