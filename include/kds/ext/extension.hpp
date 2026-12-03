#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "kds/exec/functions.hpp"
#include "kds/parser/ast.hpp"

// The extension interface (FP-S2, `instructions/v3.6.0/workorder-fp-
// extension-interface.md`, `docs/spec/extension.md`): the one header an
// extension module includes. A module is C++ under `contrib/<id>/`, linked
// into the binary by the build's `KDS_EXTENSIONS`, inactive until an
// administrator runs `CREATE EXTENSION <name>`, and supplied by a supplier
// the operator trusts (FP-R10).
//
// ---- The contract a module is written to --------------------------------
//
// - **FP-R2: the engine's proofs are not extension points.** A function
//   holds no page, pin, latch or lock; appends no log record; reads or
//   writes no tuple, catalog row or file; starts no thread; and sees no
//   session, transaction or other statement. It is handed values and
//   returns a value.
// - **FP-R3: purity is declared, and the default is the conservative end.**
//   A `Function` that declares nothing is `kVolatileRow`. `kImmutable` is a
//   claim the engine cannot check: a Cabin keyed by the function would
//   serve rows its predicate no longer selects if the claim is false.
// - **FP-R4: a function is reactor code.** No exception leaves it, it
//   blocks on nothing, it reads no clock and no random source but the
//   `StatementContext`, and its work is bounded by its arguments' size. A
//   NULL argument yields NULL before it is called, so it never sees one.
// - **FP-R10: trusted suppliers only.** `Extension::supplier` is shown in
//   `sys.extensions` and `kds_server --version`.
//
// A function is always written qualified, `<extension>.<function>(...)`
// (FP-R5); the engine qualifies the name a module declares unqualified.

namespace kds::ext {

// Bumped when this header changes meaning for a module already written. A
// module declaring another value is kept out of the registry and reported
// by `sys.extensions` as `invalid`.
inline constexpr std::uint32_t kInterfaceVersion = 1;

// The engine's own value type behind a stable alias. **A module reads only
// `type`, `int_val`, `str_val` and the decimal fields** - never
// `byte_offset`, `raw_int_text`, nor `str_val` of a `kParam`, which are the
// parser's, not a value's.
using Value = parser::AstValue;

struct Function {
    std::string_view name;  // unqualified; the engine qualifies it
    exec::Purity purity = exec::Purity::kVolatileRow;  // FP-R3
    std::uint8_t arity = 0;  // at most exec::kMaxFunctionArgs
    // `exec`'s catalog type tags (`kTypeVal*`): one type for every argument,
    // and the result's.
    std::uint32_t arg_type_val = 0;
    std::uint32_t result_type_val = 0;
    Value (*evaluate)(std::span<const Value* const> args,
                      const exec::StatementContext& context) = nullptr;
    // Optional (`exec::FunctionEntry::cover`): the closed interval of
    // integer results `f` maps a closed argument interval to.
    void (*cover)(std::int64_t low, std::int64_t high, std::int64_t& first,
                  std::int64_t& last) = nullptr;
};

struct Extension {
    std::string_view name;      // the SQL name, an identifier with no dot
    std::string_view version;   // the author's word; not checked (FP §8)
    std::string_view supplier;  // who supplied it (FP-R10)
    std::uint32_t interface_version = kInterfaceVersion;
    std::span<const Function> functions;
    std::string_view install_sql;  // a package (FP-S5); empty for none
};

}  // namespace kds::ext

// A module's one registration: a function the build's generated list calls.
#define KDS_EXTENSION(id) ::kds::ext::Extension KdsExtension_##id()
