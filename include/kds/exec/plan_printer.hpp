#pragma once

#include <string>
#include <vector>

#include "kds/exec/step_chain.hpp"
#include "kds/exec/step_vm.hpp"

// Renders a compiled StepChain, and optionally what executing it cost, as
// text a person reads. For `ANALYZE <statement>` (command_dispatcher.hpp)
// and for tests that want to assert on a plan rather than on the rows it
// produced.
//
// ---- Why this is only a printer -----------------------------------------
//
// The chain is the plan (docs/spec/parser-v2.md I12): the written order, or
// the join planner's for a planned block, marked `reordered=1`. A plan is
// the statement restated with what the compiler decided made visible - the
// order and each step's `AccessKind`. This file describes; it does not
// justify, and prints no cost estimate.
//
// ---- Names ---------------------------------------------------------------
//
// A compiled chain carries no identifiers on any execute path (spec I11).
// The two exceptions are display-only and filled at compile time -
// `StepChain::column_names` and `Step::rel_name` - and this file reads
// exactly those. Columns *inside* a plan are printed structurally, as
// `<up>:<rel_slot>.<col_pos>`, because a ColumnRef is what the executor
// actually holds and inventing a name for it here would mean resolving one
// against a catalog, which is the thing the rule forbids.
//
// ---- Concurrency ---------------------------------------------------------
//
// Pure functions over caller-owned values. No store, no catalog, no I/O.

namespace kds::exec {

// The plan alone: one line per step, plus its sub-chains, indented.
//
// Sections are joined with '\n'. The dispatcher's one-line wire contract
// is *not* applied here - escaping is the caller's job, because the same
// text goes to a test's assertion unescaped and to a client escaped.
std::string FormatPlan(const StepChain& chain);

// The per-step counters an execution left behind, one line per step that
// did anything.
//
// `stats` is indexed by step_id (step_vm.hpp), and so is the chain's own
// numbering, so the two line up without any lookup. A step with no
// counters is omitted rather than printed as zeros: for a chain with
// sub-chains the interesting fact is usually which steps ran at all - a
// false hoisted EXISTS leaves the outer steps untouched, and a row of
// zeros would bury that.
std::string FormatStepStats(const StepChain& chain, const ExecStats& stats);

// ` empty=<byte>[,<byte>]`: the conjuncts that left a block no row (`EmptyBy`),
// or nothing.
std::string FormatEmpty(const std::optional<EmptyConjuncts>& empty);

// A window's counts (`page.md` §12.1) as `ANALYZE` prints them, empty where it
// looked at no page.
std::string FormatAhead(const AheadCounts& ahead);

// Human names for the two enums, so a plan does not print integers.
const char* AccessKindName(AccessKind kind) noexcept;

// `prior+stat`: what an estimate was made of, a set of `PricedBy`.
std::string PricedByNames(std::uint8_t priced);
const char* StatementClassName(StatementClass klass) noexcept;

}  // namespace kds::exec
