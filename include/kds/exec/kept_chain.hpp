#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>

#include "kds/base/function_ref.hpp"
#include "kds/catalog/catalog.hpp"
#include "kds/exec/step_chain.hpp"
#include "kds/exec/step_compiler.hpp"
#include "kds/parser/kept_parse.hpp"

// **A prepared statement's key-descent chain, compiled once and rebound**
// (EU P3-K, `instructions/v3.5.0/workorder-eu-prepared-chain-reuse.md`
// EU-Q10 (a)).
//
// A named statement's `SELECT` whose chain is tuple key descents alone -
// every step a `kLookup` or `kProbe`, with no key set, range, index, Cabin,
// build, sub-chain, function or boolean residual and no outer-row key, over
// relations whose Keystone is issued - keeps its chain on its kept parse
// (`parser::KeptParse::kept_chain`). A later execution with other values
// takes a copy with each hole's literal replaced, instead of a compile.
//
// **Why the copy answers what a compile would** `[quiet-wrong]` (EU-R1):
//
// - **Nothing a compile reads differs.** Such a chain is the written order's
//   whatever `join_order` and the statistics say: a one-relation block
//   returns before the plan tables (`step_compiler.cpp` `CompileBlock`'s
//   `single` path), a block of descents alone before the captured table and
//   the statistics (the descent skip). The administrator's plan is asked
//   first only while one is enabled, and a chain is neither kept nor served
//   then. The catalog is the schema word's and this core's catalog
//   version's (`Key`): every DDL moves the word before its `X` is released
//   (`catalog.md` CT2) and the version at its own catalog write, the one a
//   catalog with no instance words moves; the session's namespace and the
//   budgets are in `Key`, and no chain is kept or served under a minted
//   view, while a view exists in the instance, or for `ANALYZE`.
// - **A value is argument, never shape, in this chain.** Each hole's value
//   is found by its `?` byte (`AstValue::byte_offset`, EA-R3) in the steps'
//   key operands and their residuals' literals, every occurrence (equality
//   propagation copies one into several steps); a hole found nowhere else
//   than those, an integer bound to the tuple key or to an `int64` column,
//   and equal there to its bound value, so the compile did not transform
//   it. A key literal with no byte (an embedded key's code) or a value
//   outside its slot's class - a tuple key outside `[1, 2^48 - 1]`, a
//   non-integer, an integer past int64 that wrapped in the lexer (a
//   `uint64` value, which a compile refuses `OutOfRange`) - is not rebound: that execution compiles, as every
//   execution did before.
// - **The borrow is declared before the word is read** (EU-R2): a served
//   execution replays the compile's declarations, which take the relation
//   `IS` and record the statement's binding, then compares the word. A
//   mismatch drops the chain and the statement compiles.
//
// **A call's point read keeps its chain too** (TMPL-AB-001-S4,
// `docs/spec/template.md` §6): a templated transaction's `SELECT` over one
// relation, in a slot its core's dispatcher owns per definition and statement
// (`CommandDispatcher::KeptForms`) - a template's kept parse is every core's.
// The rules above are that chain's, with one input more `[quiet-wrong]`: it
// compiles under **its stored `PLAN` clause** (`template.md` §4b), where a
// named statement with a clause keeps no chain. For one relation the clause's
// compile (`step_compiler.cpp` `CompileBlock`, 1a0) reads the clause, which
// is the definition's as the slot is; the catalog and `sort_max_rows`, which
// are in `Key`; and an administrator's plan only while one is enabled, when
// nothing is kept or served. A join keeps none there: under a clause its
// order can be the search's, which reads the statistics.
//
// **Protocol**: no lock and no atomic of its own. A slot belongs to one
// named statement of one session, which runs one statement at a time on one
// core (`kept_parse.hpp`), or to one core's dispatcher, which runs one
// statement at a time; the schema word is read with the catalog's own
// acquire load.

namespace kds::exec::kept_chain {

// Everything besides the chain's own shape a compile of such a chain reads.
// The catalog's state is two counters (`CatalogState`): the instance's
// schema word, which every core's DDL moves, and this core's catalog
// version, which its own DDL moves - the only one a catalog with no
// instance words wired moves (`Catalog::BumpVersion`). A session that moved
// cores meets another core's version and compiles.
struct Key {
    std::uint64_t schema_word = 0;
    std::uint64_t catalog_version = 0;
    catalog::Oid default_namespace = 0;
    std::uint8_t join_order = 0;
    std::uint64_t join_build_max_rows = 0;
    std::uint64_t sort_max_rows = 0;
    bool operator==(const Key&) const = default;
};

// **The compile site's whole sequence**, out of line so the dispatcher's
// `SELECT` path carries one call (EU-Sz: inlined there, the sequence slowed
// a 201-row range read the cache never serves by 28 % to 31 % and a
// 1,260-row scan by 9 % to 13 %, on the text path too). With `keepable`
// false (or no `bound`) it is `compile(&declare)` and nothing else.
// Otherwise it serves a kept chain (counting it in `served`), or - on any
// decline, which may follow declarations - calls `discard_binding`, compiles
// through a recorder, and keeps what it compiled if the catalog's state did
// not move under the compile. The chain is kept in `owned`, or with none
// given in `bound`'s parse's own slot (a named statement's).
StatusOr<StepChain> CompileOrServe(catalog::Catalog& catalog, const parser::BoundStatement* bound,
                                   bool keepable, Key key, PositionSink& declare,
                                   FunctionRef<void()> discard_binding,
                                   FunctionRef<StatusOr<StepChain>(PositionSink*)> compile,
                                   std::uint64_t& served,
                                   std::shared_ptr<parser::KeptExtension>* owned = nullptr);

// What a slot `CompileOrServe` filled holds, for an owner that bounds its
// slots' memory: whether a chain (and not nothing, or a shape's declines),
// and its bytes - the chain's steps, their names, columns and residuals, its
// projection, its places and its declarations. Not counted: a plan note's
// strings.
bool HoldsChain(const parser::KeptExtension* slot) noexcept;
std::size_t KeptBytes(const parser::KeptExtension* slot) noexcept;

}  // namespace kds::exec::kept_chain
