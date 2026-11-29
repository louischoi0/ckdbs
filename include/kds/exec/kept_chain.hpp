#pragma once

#include <cstdint>
#include <optional>
#include <vector>

#include "kds/catalog/catalog.hpp"
#include "kds/exec/step_chain.hpp"
#include "kds/exec/step_compiler.hpp"
#include "kds/parser/kept_parse.hpp"

// **A prepared statement's key-descent chain, compiled once and rebound**
// (EU P3-K, `instructions/v3.2.0/workorder-eu-prepared-chain-reuse.md`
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
// **Protocol**: no lock and no atomic of its own. The slot belongs to one
// named statement of one session, which runs one statement at a time on one
// core (`kept_parse.hpp`); the schema word is read with the catalog's own
// acquire load.

namespace kds::exec::kept_chain {

// Records each declaration a compile makes and forwards it.
class Recorder final : public PositionSink {
public:
    explicit Recorder(PositionSink* inner) noexcept : inner_(inner) {}
    void Position(catalog::Oid rel, catalog::Oid unqualified_in) override;

    struct Declaration {
        catalog::Oid rel = 0;
        catalog::Oid unqualified_in = 0;
    };
    const std::vector<Declaration>& declarations() const noexcept { return declarations_; }

private:
    PositionSink* inner_;
    std::vector<Declaration> declarations_;
};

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

// `key` with the catalog's two counters as they read now.
void ReadCatalogState(const catalog::Catalog& catalog, Key& key) noexcept;

// Keeps `chain`, compiled from `bound` under `key` with `recorder`'s
// declarations, where its shape admits it; else clears the slot.
void Keep(const parser::BoundStatement& bound, catalog::Catalog& catalog, const Key& key,
          const StepChain& chain, const Recorder& recorder);

// This execution's chain from the kept one, its declarations made into
// `declare` first; nullopt where none is kept, a value does not fit its
// slot, or `key` (its catalog state read after the declarations) differs -
// the last clears the slot. A nullopt may follow the declarations, whose
// binding the caller then discards.
std::optional<StepChain> Serve(const parser::BoundStatement& bound, catalog::Catalog& catalog,
                               Key key, PositionSink& declare);

}  // namespace kds::exec::kept_chain
