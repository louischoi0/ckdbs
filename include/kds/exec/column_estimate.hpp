#pragma once

#include <optional>

#include "kds/exec/step_chain.hpp"
#include "kds/parser/ast.hpp"
#include "kds/stats/column_statistics.hpp"

// **What share of a relation's rows a comparison keeps, off a column's
// statistic** (PLAN-AE-002-S3; `docs/spec/plan-stats.md` §11). Arithmetic over
// one immutable version: no page, no latch, no catalog. `exec::EstimateChain`
// is its one caller, and it chooses an order by the answer and nothing else
// (R8): a share is never a row's fate.
//
// **nullopt is "the statistic does not say"**, and the caller then takes the
// constant it took before statistics (CY-R4, CY-Q17).

namespace kds::exec {

// A comparison's truth over the relation: the shares it is TRUE and NULL for.
struct TruthShare {
    double matched = 0;
    double null = 0;
};

double NullShare(const stats::ColumnStatistic& s) noexcept;

// `column <op> literal`. **`average`** prices the column's average binding and
// not this literal's (CY-Q18): a compile whose order every binding will run.
// A `?` still unbound is priced so too.
std::optional<TruthShare> CompareShare(const stats::ColumnStatistic& s, parser::CompareOp op,
                                       const parser::AstValue& literal, bool average);

// Two range ends on one column, together: the rows between them, not the
// product of two ends. `low` holds a `>` or `>=`, `high` a `<` or `<=`, each
// against a literal.
std::optional<double> WindowShare(const stats::ColumnStatistic& s, const StepPredicate& low,
                                  const StepPredicate& high, bool average);

}  // namespace kds::exec
