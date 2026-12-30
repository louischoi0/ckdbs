#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "kds/catalog/schema.hpp"
#include "kds/exec/budget.hpp"
#include "kds/exec/sort.hpp"
#include "kds/exec/step_chain.hpp"
#include "kds/parser/plan_clause.hpp"
#include "kds/stats/plan_stats.hpp"

// The join order's cost model (instructions/v3.3.0/workorder-cb-join-planner.md
// §3.2; instructions/v3.3.0/workorder-cc-plan-statistics.md §3).
//
// A cost is a function of a compiled chain - its kinds, its residual's
// literals (a range's span read as its half-octave band), its build
// annotations, its sort and LIMIT - of the catalog's identifier bounds (a
// unique index, a Transition's states), of the statement's limits and,
// since CC-S3, of the published plan statistics (docs/spec/plan-stats.md):
// a relation's prior rows, a block's observed join-subset cardinalities and
// its decline facts, each read as its band, and a column's statistic, read as
// it stands. One statement over one catalog and one statistics generation
// compiles to one plan. The constants below are the model where no
// statistic is published, not measurements: each says what it stands for, and
// none is a setting.
//
// The unit is one row visited by a walk.

namespace kds::parser {
struct StatementArgument;  // `parser/lexer.hpp`
}  // namespace kds::parser

namespace kds::exec {

struct ArmPin;  // admin_plans.hpp
struct ArmAdvice;

// **Which binding a statement is priced for** (`ADVISE PLAN`, PLAN-AE-002-S4),
// where a compared column has a statistic: the literals as written, or each
// column's average one, `but` for these columns, each of a written position, whose
// literals stand. Set, the block's posterior is not read: it is keyed by the
// shape and holds the count of whichever value ran last (plan-stats.md PS2),
// so it would price every value alike.
struct PricedBinding {
    bool average = false;
    std::vector<std::pair<std::size_t, std::uint16_t>> but;
};

// The rows a relation is assumed to hold. Only its size against the other
// constants matters: a walk must cost far more than a descent.
inline constexpr double kAssumedRelationRows = 100000.0;

// One tuple key or index descent, in walked rows: a root-to-leaf path of a
// few pages, each a binary search.
inline constexpr double kDescentCost = 20.0;

// The fraction of a relation a conjunct to a literal keeps: an equality on a
// non-tuple-key column, one end of a range (a two-sided range keeps the
// square), and any other comparison or a boolean or function conjunct.
inline constexpr double kEqualitySelectivity = 0.01;
inline constexpr double kRangeEndSelectivity = 0.3;
inline constexpr double kOtherSelectivity = 0.5;

// The inner build's per-row costs: bucketing one row once, and probing the
// map once per outer row.
inline constexpr double kBuildInsertCost = 2.0;
inline constexpr double kBuildProbeCost = 1.0;

// **`join_order`, the instance's one switch over who may change a plan**
// (CX-S0, instructions/v3.4.0/workorder-cx-managed-plans.md CX-R1, CX-R10):
//   - `written`: every block runs the order the statement wrote;
//   - `fixed`: a shape's first priced search is captured and every later
//     compile of the shape runs it, whatever the statistics do after
//     (`captured_plans.hpp`);
//   - `planned`: the search runs at every compile, so a plan moves when the
//     statistics move (CB-S2, CC).
// The boot key and `SET JOIN_ORDER` set it; a server's default is `fixed`.
enum class JoinOrder : std::uint8_t { kWritten, kFixed, kPlanned };

constexpr std::string_view JoinOrderName(JoinOrder value) noexcept {
    switch (value) {
        case JoinOrder::kWritten: return "written";
        case JoinOrder::kFixed: return "fixed";
        case JoinOrder::kPlanned: return "planned";
    }
    return "?";
}

// The value `text` names, in lower case as the config file and the manual
// write it, or nullopt.
constexpr std::optional<JoinOrder> ParseJoinOrder(std::string_view text) noexcept {
    for (const JoinOrder value : {JoinOrder::kWritten, JoinOrder::kFixed, JoinOrder::kPlanned}) {
        if (text == JoinOrderName(value)) return value;
    }
    return std::nullopt;
}

// The statement limits the planner prices against, handed to `Compile` by a
// client's SELECT under `join_order = planned` or `fixed` (CB-S2, CC-S1,
// CX-S0); under `written` they are handed only while an administrator's
// plan is enabled, with `search` off (CX-S1b).
struct PlanOptions {
    // The instance's administrator's plans (`admin_plans.hpp`), or null:
    // the first source of a block's order under every `join_order` (CX-R1).
    class AdminPlans* admin = nullptr;
    // Whether a block with no administrator's plan is searched. False under
    // `join_order = written`: such a block compiles as it would with no
    // options at all - the written order, unstamped and with no note.
    bool search = true;
    // The core's view of the published statistics (CC-S3), or null: the
    // compile pins it only for a block it searches, so a point read and a
    // tuple key chain never touch it.
    stats::PlanStatsSource* statistics = nullptr;
    // The core's order memo (CC-S4, plan_memo.hpp), or null: every searched
    // block searches.
    class PlanMemo* memo = nullptr;
    // The instance's captured plans, set under `join_order = fixed` and
    // only there (CX-R7): a searched block runs its shape's captured order
    // where one is held, and its search's answer is captured otherwise.
    class CapturedPlans* captured = nullptr;
    // The statement's text: for the row a capture is persisted as
    // (`plan_catalog.hpp`), read only where a capture is made, and for the
    // arguments an administrator's plan's rules read, lexed only where a
    // plan with more than one variant matches.
    std::string_view statement;
    // The statement's arguments where its kept parse bound them (EA-S2,
    // `parser/kept_parse.hpp`): a plan's rules read these, and `statement`
    // is lexed for them only where they are absent.
    const std::vector<parser::StatementArgument>* arguments = nullptr;
    // `join_build_max_rows`: a build the model expects to bucket more rows
    // is priced as the per-row walk the executor falls back to; 0, no build.
    std::size_t join_build_max_rows = kDefaultJoinBuildMaxRows;
    // `sort_max_rows`: whether a sort an order adds is bounded by LIMIT
    // (CC-Q10).
    std::size_t sort_max_rows = kDefaultSortMaxRows;
    // The statement's fetch id, 0 when it has none: a planned block's key
    // (docs/spec/plan-stats.md PS2). With 0 no key is set.
    std::uint64_t fetch_id = 0;
    // The statement's literals, hashed (`Fingerprint::arg_hash`), and
    // whether the hash covers them all - no `?` bound later. The memo keys
    // on them (CC-S4); without them it is not read.
    std::uint64_t arg_hash = 0;
    bool literals_known = false;
    // `ADVISE PLAN` (CX-S7, CX-Q32): the order - and the pins, or null - of
    // the plan in force for this statement. Set, a searched block's answer
    // is also priced against it, compiled through the ladder under the same
    // cost inputs, into `PlanNote::in_force_ratio`. The caller hands no
    // administrator's plans, captured map or memo, so the advice searches
    // and records nothing.
    const std::array<std::uint8_t, kMaxPlannedRelations>* advise_against = nullptr;
    const std::vector<ArmPin>* advise_pins = nullptr;
    std::optional<PricedBinding> advise_binding;
    // Set for a statement over one relation: filled with its arms' prices, and
    // the chain returned is the ladder's own (PLAN-AE-002-S4).
    ArmAdvice* arms = nullptr;
    // **The statement's own `PLAN (...)` clause** (FO-S1, FO-Q3 (a)), or
    // null: the first source of the top-level block's plan, above an
    // administrator's. What it leaves unstated - the order where it wrote no
    // `ORDER`, a relation it pins nothing on - comes from the other sources,
    // asked with `capture` off, so a clause's statement captures nothing and
    // stores nothing in the memo.
    const parser::PlanClause* clause = nullptr;
    // Whether a search's answer may be captured or remembered. Off only for
    // the sources a clause's statement asks.
    bool capture = true;
};

// What the model reads besides the chain itself (CC-S1).
struct CostInputs {
    PlanOptions limits;
    // Whether the written order's chain sorts. An order that adds a sort the
    // written order elides is never taken unless LIMIT bounds the sort to a
    // top-N heap, which cannot refuse (CC-Q10): a reply's size is a fact no
    // estimate here knows, so an unbounded added sort could meet
    // `sort_max_rows` where the written order streams.
    bool written_sorted = false;
    // The block's relations in **written** order, and the block's first step
    // id: step k's relation is `written_access[steps[k].step_id -
    // base_step_id]` (CB-Q3) - for its identifier bounds, a unique index and
    // a Transition's states (CC-Q11). Empty, no bound is read.
    std::uint32_t base_step_id = 0;
    std::span<const catalog::TableAccess* const> written_access;
    // Each written position's rows: its published prior, at least 1, or
    // `kAssumedRelationRows` (CC-S3). Resolved once a compile, not per order.
    // Empty, every relation is the constant.
    std::span<const double> written_rows;
    // Which written positions' rows are a published prior, a bit each.
    std::uint64_t known_rows = 0;
    // The snapshot the compile pinned, for its columns' statistics
    // (PLAN-AE-002-S3; `column_estimate.hpp`), or null.
    const stats::PlanStatsSnapshot* columns = nullptr;
    // Whether a column's statistic is read for its average binding (CY-Q18):
    // set where the order will serve every binding of the shape.
    bool average_binding = false;
    // The columns it is not averaged for (`PricedBinding::but`).
    std::span<const std::pair<std::size_t, std::uint16_t>> literal_columns;
    // The block's posterior, found by its exact key in the snapshot the
    // compile pinned, or null (CC-S3). A fact is read only here and through
    // `written_rows` (plan-stats.md PS9).
    const stats::PlanStatsSnapshot::Posterior* posterior = nullptr;
    // Whether a published fact prices this block - a prior for one of its
    // relations, its posterior, or a statistic of a column it compares. It,
    // and nothing broader, turns on the statistics' margins: the build's
    // quarter cap here and the 10 % switch margin in the compile (CC-Q8,
    // CC-Q9), so a snapshot that knows nothing of a block prices it exactly as
    // no snapshot does.
    bool informed = false;
    // Out: the rows each executed slot is estimated to pass on, filled when
    // set - for ANALYZE, on the chain the compile keeps.
    std::vector<double>* step_rows = nullptr;
    // And what priced each, a set of `PricedBy`.
    std::vector<std::uint8_t>* step_sources = nullptr;
};

struct ChainEstimate {
    double cost = 0;  // in walked rows; +inf for an order the planner must not take
    double rows = 0;  // the reply's rows before LIMIT, at least 1
};

// A build the statistics price is taken only with this margin under the
// cap (CC-Q9): an estimate too low is the costly direction - the executor
// declines the build into a per-row walk - and a band is +-30 % wide.
inline constexpr double kBuildCapMargin = 4.0;

// The estimated cost of running `chain`'s top-level steps in their order,
// with its sort or its LIMIT (CC-Q10). Sub-chains are not costed: a planned
// block carries none.
ChainEstimate EstimateChain(const StepChain& chain, const CostInputs& in);

// **How one relation is read: the ladder's index against the walk**
// (PLAN-AE-002-S4; `docs/spec/plan-stats.md` §12). The ladder takes an index
// by rank, however many rows its value has (KG-209); this prices the two for
// `ADVISE PLAN` and for nothing else, and no compile that runs reads it.
//
// The prices are PLAN-AE-001-S1's fit, in microseconds of one host's
// 100,000-row relation held in memory: a fixed part, a row the walk passes, an
// entry collected and descended for, a row returned. They rank and do not
// predict: the crossing they give is 4.8 % of the rows, and the measured one lay
// between 3.5 % (1,000,000 rows) and 7.7 % (a heap)
// (bench/v3.7.9/results-plan-ae-001-s1-v3.7.9-54-g6fbb56436.md).
inline constexpr double kWalkFixedPrice = 15.5;
inline constexpr double kWalkedRowPrice = 0.012;
inline constexpr double kIndexFixedPrice = 14.4;
inline constexpr double kIndexEntryPrice = 0.252;
inline constexpr double kReturnedRowPrice = 0.066;
// The walk is proposed only this many times under the index: past 6.4 % of the
// rows, clear of where narrow rows were measured to cross.
inline constexpr double kWalkAdviceMargin = 1.25;

struct ArmPrice {
    std::string name;    // `INDEX t_st`, `SCAN`: as an `ACCESS` pin spells it
    double rows = 0;     // index entries entered, or rows walked
    double price = 0;
    std::uint8_t priced = 0;  // a set of `PricedBy`: what `rows` was made of
};

struct ArmAdvice {
    std::optional<ArmPrice> index;     // the ladder's arm, where it is an index's
    std::optional<ArmPrice> walk;
    std::optional<ArmPrice> in_force;  // under `PlanOptions::advise_pins`
    // The column the index is entered by, where one equality to one literal is
    // all it is entered by: the one a rule of values can speak of.
    std::optional<std::uint16_t> entry_column;
    std::uint64_t generation = 0;
    // The walk is cheaper by the margin, and a statistic says so (R12).
    bool walk_wins = false;
    // Why the arms were not compared; empty where they were.
    std::string why;
};

// The price of `chain`, one step over `in`'s one relation: nullopt for an arm
// that is neither a literal-keyed index nor the walk.
std::optional<ArmPrice> PriceArm(const StepChain& chain, const CostInputs& in);

// Whether a comparison of the block names a column with a statistic, in any
// order the block runs in (CY-Q19: what makes it `informed`).
bool ComparesAStatisticsColumn(const StepChain& chain, const CostInputs& in);

// CC-Q10's rule, which is the statement's and reads no statistic: whether an
// order's chain may run where the written order's would - it sorts no more
// than the written one does, or its added sort is a top-N heap of `offset +
// limit` rows that `sort_max_rows` covers and so cannot refuse. LIMIT and
// OFFSET are literals, so a captured order (`join_order = fixed`) is asked
// again for every binding (CX-Q26 (a)).
bool AddedSortCannotRefuse(const StepChain& chain, bool written_sorted,
                           std::size_t sort_max_rows) noexcept;

}  // namespace kds::exec
