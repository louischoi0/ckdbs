#pragma once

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
    std::optional<std::uint64_t> wait_ms;  // `WAIT <n> MS`
};

// `WAIT` takes `[1, max_wait_ms]`: a wait of nothing is `IF AVAILABLE`, and the
// lifetime sweep passes over a waiting statement, so this bound is the only
// limit it has.
StatusOr<AdvisoryLockStmt> ParseAdvisoryLock(std::string_view line, std::uint64_t max_wait_ms);

}  // namespace kds::exec
