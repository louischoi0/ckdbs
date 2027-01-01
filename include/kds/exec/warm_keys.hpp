#pragma once

#include <cstdint>
#include <vector>

#include "kds/base/status.hpp"
#include "kds/catalog/schema.hpp"
#include "kds/exec/step_chain.hpp"
#include "kds/parser/ast.hpp"

// **The keys a `WARM` names** (IO-AE-001 R1; `docs/spec/page.md` §12.3): the
// tuple key with `=`, a value list on it, or an embedded primary key whole.
// Nothing may stand beside them: a warm tests no row, so a conjunct it did
// not enforce would be a spelling accepted and not obeyed.

namespace kds::exec {

// A subquery anywhere in `where`, refused at its byte before anything of it
// is compiled.
Status RefuseWarmSubquery(const std::vector<parser::Condition>& where);

// The keys, ascending and distinct for a list; none where the values name no
// row's key. `where` is what `compiled` was compiled from (`CompileWhere`),
// so every name in it resolves. `NotImplemented` at the byte of the first
// conjunct that is not the key's, or at `where_byte` for a key named in part.
StatusOr<std::vector<std::uint64_t>> WarmKeysOf(const catalog::TableAccess& access,
                                                const std::vector<parser::Condition>& where,
                                                const Step& compiled, std::uint32_t where_byte);

}  // namespace kds::exec
