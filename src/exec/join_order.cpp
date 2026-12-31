#include "kds/exec/join_order.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "kds/exec/admin_plans.hpp"
#include "kds/exec/column_estimate.hpp"
#include "kds/exec/row_codec.hpp"
#include "kds/exec/transition.hpp"

namespace kds::exec {

namespace {

bool IsOwn(const ColumnRef& ref, std::size_t slot) {
    return ref.up == 0 && ref.rel_slot == slot;
}

// A reference this step can read before it runs: an earlier step's column,
// or an enclosing chain's.
bool IsEarlier(const ColumnRef& ref, std::size_t slot) {
    return ref.up > 0 || ref.rel_slot < slot;
}

bool IsRangeEnd(parser::CompareOp op) {
    return op == parser::CompareOp::kGt || op == parser::CompareOp::kGte ||
           op == parser::CompareOp::kLt || op == parser::CompareOp::kLte;
}

// What an equality on `col_pos` keeps: `assumed`, raised to `1 / states`
// where a Transition closes the column's values (CC-Q11). An upper bound on
// the distinct count only ever raises a selectivity - for a literal and for
// a join key alike, since either side's average match is at least one
// row in `states`.
// `priced` gains the one that spoke.
double EqualitySelectivity(const catalog::TableAccess* access, std::uint16_t col_pos,
                           double assumed, std::uint8_t& priced) {
    const catalog::TransitionRef* t = access != nullptr ? access->TransitionOn(col_pos) : nullptr;
    const double bound = t != nullptr ? 1.0 / static_cast<double>(StateCount(*t)) : 0;
    priced |= bound > assumed ? kPricedByBound : kPricedByConst;
    return std::max(assumed, bound);
}

// The window literal range ends leave on the tuple key.
struct KeyWindow {
    std::optional<double> low;
    std::optional<double> high;

    static bool Takes(const StepPredicate& pred, std::size_t slot) {
        return IsRangeEnd(pred.op) && pred.rhs.kind == OperandKind::kLiteral &&
               pred.rhs.literal.type == parser::ValueType::kInt && IsOwn(pred.lhs, slot) &&
               pred.lhs.col_pos == 0;
    }
    void Add(const StepPredicate& pred, std::size_t slot) {
        if (!Takes(pred, slot)) return;
        const auto end = static_cast<double>(pred.rhs.literal.int_val);
        if (pred.op == parser::CompareOp::kGt || pred.op == parser::CompareOp::kGte) {
            low = low.has_value() ? std::max(*low, end) : end;
        } else {
            high = high.has_value() ? std::min(*high, end) : end;
        }
    }
    // Its keys, assumed dense; nullopt where an end is open.
    std::optional<double> width() const {
        if (!low.has_value() || !high.has_value()) return std::nullopt;
        return std::max(*high - *low + 1.0, 1.0);
    }
};

// The width of the tuple key window `step`'s literal bounds leave on a heap,
// or nullopt where one end is open. A heap's window is a range of its Keystone
// index or a residual of its walk, never a `kRange`, and its keys are as dense
// as a btree's: priced by its width as that is, not by two range ends.
std::optional<double> HeapKeyWindow(const catalog::TableAccess* access, const Step& step,
                                    std::size_t slot) {
    if (access == nullptr || !access->heap()) return std::nullopt;
    KeyWindow window;
    for (const StepPredicate& pred : step.residual) window.Add(pred, slot);
    return window.width();
}

// Whether an index or Cabin step's key takes a value from an outer row.
bool KeyedByOuterRow(const Step& step) {
    return IndexKeyFromOf(step) != nullptr ||
           (step.cabin.has_value() && step.cabin->key_from.has_value());
}

// The block-wide reads a step's estimate needs: which written position each
// executed slot holds, and each written position's relation and rows.
struct Block {
    const StepChain& chain;
    const CostInputs& in;

    std::size_t WrittenOf(std::size_t slot) const {
        return chain.steps[slot].step_id - in.base_step_id;
    }
    const catalog::TableAccess* AccessAt(std::size_t written) const {
        return written < in.written_access.size() ? in.written_access[written] : nullptr;
    }
    double RowsAt(std::size_t written) const {
        return written < in.written_rows.size() ? in.written_rows[written] : kAssumedRelationRows;
    }
    // The rows of the relation an earlier column belongs to - the constant
    // for an enclosing chain's, which a planned block never has.
    double RowsOfColumn(const ColumnRef& ref) const {
        if (ref.up > 0 || ref.rel_slot >= chain.steps.size()) return kAssumedRelationRows;
        return RowsAt(WrittenOf(ref.rel_slot));
    }
    PricedBy RowsSource(std::size_t written) const {
        return written < 64 && ((in.known_rows >> written) & 1) != 0 ? kPricedByPrior
                                                                      : kPricedByConst;
    }
    // The published statistic of a column, by its slot in the relation. The
    // tuple key takes none: it is unique, and its ranges are priced by their
    // span.
    const stats::ColumnStatistic* StatisticOf(const ColumnRef& ref) const {
        if (in.columns == nullptr || ref.col_pos == 0) return nullptr;
        if (ref.up > 0 || ref.rel_slot >= chain.steps.size()) return nullptr;
        const catalog::TableAccess* access = AccessAt(WrittenOf(ref.rel_slot));
        if (access == nullptr || ref.col_pos >= access->schema.columns.size()) return nullptr;
        return in.columns->Column(access->oid, access->schema.columns[ref.col_pos]);
    }
    // Whether `ref`'s comparisons are priced for its average binding.
    bool Averaged(const ColumnRef& ref) const {
        if (!in.average_binding || in.literal_columns.empty()) return in.average_binding;
        return ref.up > 0 || ref.rel_slot >= chain.steps.size() ||
               std::find(in.literal_columns.begin(), in.literal_columns.end(),
                         std::pair{WrittenOf(ref.rel_slot), ref.col_pos}) ==
                   in.literal_columns.end();
    }
    // Whether `end`, a literal range end, and one on `other`, an earlier
    // column it is joined to, are one fact: the same bound, whether equality
    // propagation or the statement wrote the second, so the rows that reach
    // this step satisfy it already.
    bool Crossed(const StepPredicate& end, const ColumnRef& other) const {
        const catalog::TableAccess* access = AccessAt(WrittenOf(end.lhs.rel_slot));
        if (access == nullptr || end.lhs.col_pos >= access->schema.columns.size()) return false;
        const std::uint32_t type_val = access->schema.columns[end.lhs.col_pos].type_val;
        const std::vector<StepPredicate>& earlier = chain.steps[other.rel_slot].residual;
        return std::any_of(earlier.begin(), earlier.end(), [&](const StepPredicate& pred) {
            return pred.lhs == other && pred.op == end.op &&
                   pred.rhs.kind == OperandKind::kLiteral &&
                   CompareValues(type_val, pred.rhs.literal, end.rhs.literal,
                                 parser::CompareOp::kEq);
        });
    }
    // The NULL share of an earlier step's column among the rows that reach
    // `slot`: none where a comparison before it has left them out already.
    double NullsLeft(const ColumnRef& ref, std::size_t slot) const {
        const stats::ColumnStatistic* s = StatisticOf(ref);
        if (s == nullptr || s->rows_read == 0) return 0;
        for (std::size_t before = ref.rel_slot; before < slot; ++before) {
            for (const StepPredicate& pred : chain.steps[before].residual) {
                if (pred.op != parser::CompareOp::kIsNull &&
                    (pred.lhs == ref ||
                     (pred.rhs.kind == OperandKind::kColumn && pred.rhs.column == ref))) {
                    return 0;
                }
            }
        }
        return NullShare(*s);
    }
};

// `column <op> literal` by the column's statistic, or nullopt.
std::optional<TruthShare> StatisticShare(const Block& block, const StepPredicate& pred) {
    if (pred.rhs.kind != OperandKind::kLiteral) return std::nullopt;
    const stats::ColumnStatistic* s = block.StatisticOf(pred.lhs);
    if (s == nullptr) return std::nullopt;
    return CompareShare(*s, pred.op, pred.rhs.literal, block.Averaged(pred.lhs));
}

// A conjunct holding `OR` or `NOT`, priced only where a statistic prices every
// leaf of it. The leaves of an `OR` are taken as disjoint, which a value
// list's are and which is otherwise too many rows, the cheap direction; an
// `AND`'s as independent among the rows that are not NULL. An `OR` is TRUE of
// a row one leaf is NULL for where another is not: `c IS NULL OR c = 3`.
std::optional<TruthShare> StatisticShare(const Block& block, const BoolPredicate& pred) {
    using Op = BoolPredicate::Op;
    if (pred.op == Op::kCompare) {
        // Drawn into the flat list and priced there: this prices the rest.
        if (pred.compare.drawn) return TruthShare{1.0, 0};
        return StatisticShare(block, pred.compare);
    }
    if (pred.op == Op::kFunction || pred.op == Op::kSubChain || pred.children.empty()) {
        return std::nullopt;
    }
    TruthShare all{pred.op == Op::kAnd ? 1.0 : 0.0, 0};
    double every_null = 1;  // at most: the rows no leaf is TRUE of
    for (const BoolPredicate& child : pred.children) {
        const std::optional<TruthShare> one = StatisticShare(block, child);
        if (!one.has_value()) return std::nullopt;
        all.null = std::max(all.null, one->null);
        every_null = std::min(every_null, one->null);
        if (pred.op == Op::kAnd) {
            all.matched *= one->null < 1 ? std::min(one->matched / (1 - one->null), 1.0) : 0.0;
        } else {
            all.matched += one->matched;
        }
    }
    if (pred.op == Op::kAnd) all.matched *= 1 - all.null;
    if (pred.op == Op::kOr) {
        all.matched = std::min(all.matched, 1 - every_null);
        all.null = std::min(all.null, 1 - all.matched);
    }
    if (pred.op == Op::kNot) all.matched = 1 - all.null - all.matched;
    return all;
}

// Whether `pred` is `<own column> = <literal>`.
bool IsLiteralEquality(const BoolPredicate& pred, std::size_t slot) {
    return pred.op == BoolPredicate::Op::kCompare &&
           pred.compare.op == parser::CompareOp::kEq &&
           pred.compare.rhs.kind == OperandKind::kLiteral && IsOwn(pred.compare.lhs, slot);
}

// **What an `OR` keeps where no statistic prices it whole** (PLAN-AD-001-S0
// §4.3): the sum of its branches, each by a statistic where one speaks and by
// a comparison's own constant where none does - or nullopt where a branch has
// no comparison to price, and the caller's constant stands for the tree.
// Without it `v = 5 OR id = 7` keeps half its relation, and a join gives up
// the driver a union reads two rows of. Asked wherever such an `OR` stands,
// so one join has one size whichever step it falls to.
std::optional<double> BranchShare(const Block& block, std::size_t slot, const BoolPredicate& pred,
                                  double relation_rows, std::uint8_t& priced) {
    using Op = BoolPredicate::Op;
    if (const auto share = StatisticShare(block, pred)) {
        priced |= kPricedByStat;
        return share->matched;
    }
    if (pred.op == Op::kCompare) {
        const StepPredicate& cmp = pred.compare;
        if (cmp.rhs.kind != OperandKind::kLiteral || !IsOwn(cmp.lhs, slot)) return std::nullopt;
        if (cmp.op == parser::CompareOp::kEq) {
            if (cmp.lhs.col_pos == 0) {
                priced |= kPricedByBound;
                return 1.0 / relation_rows;
            }
            return EqualitySelectivity(block.AccessAt(block.WrittenOf(slot)), cmp.lhs.col_pos,
                                       kEqualitySelectivity, priced);
        }
        if (!IsRangeEnd(cmp.op)) return std::nullopt;
        priced |= kPricedByConst;
        return kRangeEndSelectivity;
    }
    if (pred.op == Op::kOr && !pred.children.empty()) {
        double sum = 0;
        for (const BoolPredicate& child : pred.children) {
            const auto one = BranchShare(block, slot, child, relation_rows, priced);
            if (!one.has_value()) return std::nullopt;
            sum += *one;
        }
        return std::min(sum, 1.0);
    }
    if (pred.op != Op::kAnd) return std::nullopt;
    // An `AND`: its priced conjuncts' product, the others keeping every row;
    // two ends on the tuple key are its window's width, as a `kRange`'s are.
    std::optional<double> all;
    KeyWindow window;
    for (const BoolPredicate& child : pred.children) {
        if (child.op == Op::kCompare) window.Add(child.compare, slot);
    }
    const std::optional<double> width = window.width();
    if (width.has_value()) {
        priced |= kPricedByBound;
        all = std::min(1.0, *width / relation_rows);
    }
    for (const BoolPredicate& child : pred.children) {
        if (width.has_value() && child.op == Op::kCompare &&
            KeyWindow::Takes(child.compare, slot)) {
            continue;
        }
        std::uint8_t by = 0;
        if (const auto one = BranchShare(block, slot, child, relation_rows, by)) {
            all = all.value_or(1.0) * *one;
            priced |= by;
        }
    }
    return all;
}

// The literal range ends a step puts on one column that has a statistic: the
// tightest of each side.
struct Window {
    std::uint16_t col = 0;
    const stats::ColumnStatistic* statistic = nullptr;
    const StepPredicate* low = nullptr;
    const StepPredicate* high = nullptr;
};

void AddEnd(std::vector<Window>& windows, const stats::ColumnStatistic* statistic,
            const StepPredicate& pred) {
    const auto at = std::find_if(windows.begin(), windows.end(), [&](const Window& w) {
        return w.col == pred.lhs.col_pos;
    });
    Window& w = at != windows.end() ? *at : windows.emplace_back();
    w.col = pred.lhs.col_pos;
    w.statistic = statistic;
    const bool low = pred.op == parser::CompareOp::kGt || pred.op == parser::CompareOp::kGte;
    const StepPredicate*& end = low ? w.low : w.high;
    if (end == nullptr || CompareValues(statistic->type_val, pred.rhs.literal, end->rhs.literal,
                                        low ? parser::CompareOp::kGt : parser::CompareOp::kLt)) {
        end = &pred;
    }
}

// What a window keeps. An end the statistic cannot price takes the constant,
// alone (CY-Q17).
double WindowSelectivity(const Block& block, const Window& w, std::uint8_t& priced) {
    const bool average = block.Averaged((w.low != nullptr ? w.low : w.high)->lhs);
    if (w.low != nullptr && w.high != nullptr) {
        if (const auto both = WindowShare(*w.statistic, *w.low, *w.high, average)) {
            priced |= kPricedByStat;
            return *both;
        }
    }
    double keeps = 1;
    for (const StepPredicate* end : {w.low, w.high}) {
        if (end == nullptr) continue;
        const auto one = CompareShare(*w.statistic, end->op, end->rhs.literal, average);
        priced |= one.has_value() ? kPricedByStat : kPricedByConst;
        keeps *= one.has_value() ? one->matched : kRangeEndSelectivity;
    }
    return keeps;
}

// What an equality of two columns keeps of this step's rows for one earlier
// row, where both sides' distinct values are known, by a statistic or for
// being a tuple key: one in the larger count, less each side's NULLs (the
// containment estimate). A spilled value was counted and not read, so a column
// that holds one has no distinct count to go by.
std::optional<double> JoinShare(const Block& block, std::size_t slot, const ColumnRef& own,
                                const ColumnRef& other) {
    const stats::ColumnStatistic* mine = block.StatisticOf(own);
    const stats::ColumnStatistic* theirs = block.StatisticOf(other);
    const bool key = other.up == 0 && other.col_pos == 0;
    const auto counted = [](const stats::ColumnStatistic* s) {
        return s != nullptr && s->rows_read != 0 && s->spilled == 0;
    };
    if (!counted(mine) || (!key && !counted(theirs))) return std::nullopt;
    const double other_distinct = key ? block.RowsOfColumn(other) : theirs->distinct;
    const double other_known = key ? 1.0 : 1.0 - block.NullsLeft(other, slot);
    return (1.0 - NullShare(*mine)) * other_known /
           std::max({mine->distinct, other_distinct, 1.0});
}

// What one step is estimated to do, per execution and once.
struct StepEstimate {
    double per_execution = 0;  // cost each time an outer row reaches the step
    double once = 0;           // cost paid on the first execution alone
    double matches = 0;        // rows it passes on per execution
    std::uint8_t priced = 0;   // a set of `PricedBy`: what `matches` was made of
};

StepEstimate Estimate(const Block& block, std::size_t slot) {
    const Step& step = block.chain.steps[slot];
    const CostInputs& in = block.in;
    const std::size_t written = block.WrittenOf(slot);
    const catalog::TableAccess* access = block.AccessAt(written);
    double relation_rows = block.RowsAt(written);

    // The step's own rows after its literal conjuncts, and how one outer
    // row's join-key equalities narrow them.
    double own = relation_rows;
    bool key_equality = false;  // tuple key = literal
    bool key_join = false;      // tuple key = an earlier column
    // Each other column equal to an earlier one, by what it keeps.
    std::vector<double> join_selectivity;
    // What the relation's rows, its own conjuncts and its join keys were
    // priced by.
    std::uint8_t rows_priced = block.RowsSource(written);
    std::uint8_t own_priced = 0;
    std::uint8_t join_priced = 0;
    std::vector<Window> windows;
    // The own columns joined where a statistic spoke of either side, each with
    // its first earlier column.
    std::vector<std::pair<std::uint16_t, ColumnRef>> joined;
    const auto joined_to = [&joined](std::uint16_t col) -> const ColumnRef* {
        for (const auto& [own_col, other] : joined) {
            if (own_col == col) return &other;
        }
        return nullptr;
    };
    double key_window = 1;  // what the ends on the tuple key kept
    // A share a statistic gave, never under one row of the relation's (R8).
    const auto keep = [&](double share) {
        own_priced |= kPricedByStat;
        own *= std::clamp(share, 1.0 / relation_rows, 1.0);
    };
    // **A column's NULLs are left out once**, however many conjuncts leave them
    // out: `c <> 1 AND c <> 2`, a `NOT IN`'s lowering, would else count them
    // twice. Each column a statistic priced a comparison of, and how often.
    struct NullsOut {
        std::uint16_t col;
        double null;
        int times;
    };
    std::vector<NullsOut> nulls_out;
    const auto leaves_nulls_out = [&](std::uint16_t col, double null) {
        for (NullsOut& n : nulls_out) {
            if (n.col == col) {
                ++n.times;
                return;
            }
        }
        nulls_out.push_back({col, null, 1});
    };
    const auto keep_constant = [&](double share) {
        own_priced |= kPricedByConst;
        own *= share;
    };

    // A column already equal to a literal keeps no fewer rows for also
    // equalling an earlier column: propagation makes the two conjuncts one
    // fact, and counting both would price the step as matching almost
    // nothing.
    std::vector<std::uint16_t> pinned;
    // Every own column bound by an equality to a literal or an earlier
    // column - what a unique index's bound asks (CC-Q11).
    std::vector<std::uint16_t> bound;
    for (const StepPredicate& pred : step.residual) {
        if (pred.op == parser::CompareOp::kEq && pred.rhs.kind == OperandKind::kLiteral &&
            IsOwn(pred.lhs, slot)) {
            pinned.push_back(pred.lhs.col_pos);
            bound.push_back(pred.lhs.col_pos);
        }
    }
    const auto is_pinned = [&pinned](std::uint16_t col) {
        return std::find(pinned.begin(), pinned.end(), col) != pinned.end();
    };

    const std::optional<double> heap_window = HeapKeyWindow(access, step, slot);
    for (const StepPredicate& pred : step.residual) {
        if (pred.rhs.kind == OperandKind::kColumn) {
            // A join key: this step's column equal to an earlier one, in
            // either orientation - placement puts a conjunct on the latest
            // step it reads, so the other side is always earlier.
            const ColumnRef* own_side = nullptr;
            const ColumnRef* other = nullptr;
            if (IsOwn(pred.lhs, slot) && IsEarlier(pred.rhs.column, slot)) {
                own_side = &pred.lhs;
                other = &pred.rhs.column;
            } else if (IsOwn(pred.rhs.column, slot) && IsEarlier(pred.lhs, slot)) {
                own_side = &pred.rhs.column;
                other = &pred.lhs;
            }
            if (pred.op != parser::CompareOp::kEq || own_side == nullptr) {
                keep_constant(kOtherSelectivity);
                continue;
            }
            bound.push_back(own_side->col_pos);
            if (is_pinned(own_side->col_pos)) {
                // the literal's selectivity already counts it
            } else if (own_side->col_pos == 0) {
                key_join = true;
                if (block.StatisticOf(*other) != nullptr) joined.emplace_back(0, *other);
                // An earlier row whose reference is NULL finds none.
                if (const double null = block.NullsLeft(*other, slot); null > 0) {
                    join_priced |= kPricedByStat;
                    join_selectivity.push_back(1.0 - null);
                }
            } else if (const auto share = JoinShare(block, slot, *own_side, *other)) {
                join_priced |= kPricedByStat;
                join_selectivity.push_back(std::min(*share, 1.0));
                if (joined_to(own_side->col_pos) == nullptr) {
                    joined.emplace_back(own_side->col_pos, *other);
                }
            } else {
                // A non-key column against an earlier one keeps a row in the
                // key side's rows when the earlier column is its relation's
                // tuple key - the parent's - and otherwise one in the larger
                // relation's, the textbook 1 / max(distinct) bound with
                // distinct <= rows. Either way the join's size is the same
                // from both sides: a key join prices own / rows(own) the
                // other way round.
                const double other_rows = block.RowsOfColumn(*other);
                const double keeps = other->col_pos == 0
                                         ? 1.0 / other_rows
                                         : 1.0 / std::max(relation_rows, other_rows);
                join_selectivity.push_back(
                    EqualitySelectivity(access, own_side->col_pos, keeps, join_priced));
            }
            continue;
        }
        if (!IsOwn(pred.lhs, slot)) {
            keep_constant(kOtherSelectivity);  // unreachable by placement; costed, not trusted
            continue;
        }
        if (step.kind == AccessKind::kRange && step.range.has_value() && !step.range_open &&
            pred.lhs.col_pos == 0 && IsRangeEnd(pred.op)) {
            continue;  // the walked span below is this bound's estimate
        }
        if (heap_window.has_value() && pred.lhs.col_pos == 0 && IsRangeEnd(pred.op)) {
            continue;  // the window's width below is
        }
        if (pred.op == parser::CompareOp::kEq) {
            if (pred.lhs.col_pos == 0) {
                key_equality = true;
                continue;
            }
            if (const auto share = StatisticShare(block, pred)) {
                keep(share->matched);
                leaves_nulls_out(pred.lhs.col_pos, share->null);
            } else {
                own *= EqualitySelectivity(access, pred.lhs.col_pos, kEqualitySelectivity,
                                           own_priced);
            }
        } else if (IsRangeEnd(pred.op)) {
            const stats::ColumnStatistic* s = block.StatisticOf(pred.lhs);
            if (s != nullptr && pred.rhs.kind == OperandKind::kLiteral) {
                AddEnd(windows, s, pred);
            } else {
                keep_constant(kRangeEndSelectivity);
                if (pred.lhs.col_pos == 0) key_window *= kRangeEndSelectivity;
            }
        } else if (const auto share = StatisticShare(block, pred)) {
            keep(share->matched);
            if (pred.op != parser::CompareOp::kIsNull) {
                leaves_nulls_out(pred.lhs.col_pos, NullShare(*block.StatisticOf(pred.lhs)));
            }
        } else {
            keep_constant(kOtherSelectivity);
        }
    }
    for (const Window& w : windows) {
        const std::uint8_t before = std::exchange(own_priced, 0);
        own *= std::clamp(WindowSelectivity(block, w, own_priced),
                          1.0 / relation_rows, 1.0);
        if ((own_priced & kPricedByStat) != 0) {
            leaves_nulls_out(w.col, NullShare(*w.statistic));
        }
        own_priced |= before;
    }
    // A key set's own conjunct is priced by its values, below (CU).
    // A boolean conjunct over one column of this step leaves that column's
    // NULLs out as a comparison does.
    const auto note_conjunct = [&](const BoolPredicate& conjunct, double null) {
        std::optional<std::uint16_t> col;
        bool one = true;
        ForEachColumn(conjunct, [&](const ColumnRef& ref) {
            one = one && IsOwn(ref, slot) && (!col.has_value() || *col == ref.col_pos);
            col = ref.col_pos;
        });
        if (one && col.has_value()) leaves_nulls_out(*col, null);
    };
    // A value list keeps its constant here: one a structure serves is priced
    // by its values, below.
    const auto or_share = [&](const BoolPredicate& pred, std::uint8_t& by) -> std::optional<double> {
        const auto same_column = [&](const BoolPredicate& leaf) {
            return IsLiteralEquality(leaf, slot) &&
                   leaf.compare.lhs == pred.children.front().compare.lhs;
        };
        if (pred.op != BoolPredicate::Op::kOr ||
            std::all_of(pred.children.begin(), pred.children.end(), same_column)) {
            return std::nullopt;
        }
        return BranchShare(block, slot, pred, relation_rows, by);
    };
    for (std::size_t i = 0; i < step.fn_residual.size(); ++i) keep_constant(kOtherSelectivity);
    for (std::size_t i = 0; i < step.bool_residual.size(); ++i) {
        if (step.key_set.has_value() && step.key_set->conjunct == i) continue;
        if (const auto share = StatisticShare(block, step.bool_residual[i])) {
            keep(share->matched);
            note_conjunct(step.bool_residual[i], share->null);
        } else if (std::uint8_t by = 0; const auto sum = or_share(step.bool_residual[i], by)) {
            own_priced |= by;
            own *= std::clamp(*sum, 1.0 / relation_rows, 1.0);
        } else {
            keep_constant(kOtherSelectivity);
        }
    }
    // One descent per value. On the tuple key each finds at most one row,
    // so the set keeps the values over the relation's rows, as a range's
    // span does; on another column each value keeps what an equality does.
    const double set_values =
        step.key_set.has_value() ? static_cast<double>(step.key_set->items.size()) : 1.0;
    if (step.key_set.has_value()) {
        const std::uint16_t col = step.key_set->col_pos;
        if (col == 0) {
            own_priced |= kPricedByBound;
            own *= std::min(1.0, set_values / relation_rows);
        } else if (const auto share =
                       StatisticShare(block, step.bool_residual[step.key_set->conjunct])) {
            keep(share->matched);
            note_conjunct(step.bool_residual[step.key_set->conjunct], share->null);
        } else {
            own *= std::min(1.0, set_values * EqualitySelectivity(access, col,
                                                                  kEqualitySelectivity,
                                                                  own_priced));
        }
    }

    double span = relation_rows;  // what a kRange walks
    if (step.kind == AccessKind::kRange && step.range.has_value() && step.range_open) {
        // An open end (EB-S1): the window's width is the key space's, so the
        // walk is priced as its bound keeps, which the conjunct loop applied.
        span = relation_rows * kRangeEndSelectivity;
    } else if (step.kind == AccessKind::kRange && step.range.has_value()) {
        // The span's half-octave band (CC-Q12), dense keys assumed: exact
        // for issued keys before deletes.
        const double width = static_cast<double>(step.range->high - step.range->low) + 1.0;
        span = std::min(relation_rows, stats::BandCentre(stats::BandOf(width)));
        own *= span / relation_rows;
        own_priced |= kPricedByBound;
    }
    if (heap_window.has_value()) {
        key_window = std::min(1.0, stats::BandCentre(stats::BandOf(*heap_window)) / relation_rows);
        own *= key_window;
        own_priced |= kPricedByBound;
    }
    for (const NullsOut& n : nulls_out) {
        if (n.null >= 1) continue;
        for (int i = 1; i < n.times; ++i) own /= 1 - n.null;
        if (joined_to(n.col) != nullptr) join_selectivity.push_back(1 / (1 - n.null));
    }
    // **A range written on one side of a join narrows both sides and the join
    // once**: `a.x = b.y AND a.x < 9` puts `b.y < 9` here too, which narrows
    // what this step reads and none of what an earlier row finds.
    std::vector<Window> crossed;
    for (const StepPredicate& pred : step.residual) {
        if (!IsRangeEnd(pred.op) || pred.rhs.kind != OperandKind::kLiteral ||
            !IsOwn(pred.lhs, slot)) {
            continue;
        }
        const ColumnRef* other = joined_to(pred.lhs.col_pos);
        if (other == nullptr || !block.Crossed(pred, *other)) continue;
        if (pred.lhs.col_pos != 0) {
            AddEnd(crossed, block.StatisticOf(pred.lhs), pred);
        } else {
            join_selectivity.push_back(1 / key_window);
            key_window = 1;
        }
    }
    for (const Window& w : crossed) {
        std::uint8_t by = 0;
        double kept = std::max(WindowSelectivity(block, w, by), 1.0 / relation_rows);
        // The NULLs it leaves out are given back above.
        if ((by & kPricedByStat) != 0) kept /= std::max(1 - NullShare(*w.statistic), kept);
        join_selectivity.push_back(1 / std::min(kept, 1.0));
    }
    // Two shares together may leave less than a row, and the NULLs given back
    // more than the relation holds; a statistic never does.
    if ((own_priced & kPricedByStat) != 0) own = std::clamp(own, 1.0, relation_rows);
    if (key_equality) {
        own = std::min(own, 1.0);
        rows_priced = 0;
        own_priced = kPricedByBound;
    }

    // The relation's observed rows under its own conjuncts, where a run had
    // it drive (card({w}), CC-S3): what a build would bucket, and a floor
    // under the relation's rows.
    const bool posterior_slot = in.posterior != nullptr && written < stats::kMaxPosteriorRelations;
    if (posterior_slot) {
        const std::size_t alone = std::size_t{1} << written;
        if ((in.posterior->present & (1u << alone)) != 0) {
            own = std::max(stats::BandCentre(in.posterior->band[alone]), 1.0);
            relation_rows = std::max(relation_rows, own);
            rows_priced = 0;
            own_priced = kPricedByObs;
        }
    }

    double matches = own;
    if (key_join) {  // at most one row, and the relation's count cancels
        matches = std::min(own / relation_rows, 1.0);
        rows_priced = 0;
        join_priced |= kPricedByBound;
    }
    for (const double selectivity : join_selectivity) matches *= selectivity;

    // A unique index whose every key column is bound holds at most one row
    // per binding - never on its leading column alone (CC-Q11).
    if (access != nullptr) {
        const auto is_bound = [&bound](std::uint16_t col) {
            return std::find(bound.begin(), bound.end(), col) != bound.end();
        };
        for (const catalog::TableAccess::IndexRef& ix : access->indexes) {
            if (!ix.unique || ix.nkeys == 0) continue;
            if (!std::all_of(ix.keys().begin(), ix.keys().end(), is_bound)) continue;
            if (std::all_of(ix.keys().begin(), ix.keys().end(), is_pinned)) {
                own = std::min(own, 1.0);
            }
            if (matches > 1.0) rows_priced = own_priced = join_priced = kPricedByBound;
            matches = std::min(matches, 1.0);
            break;
        }
        // So does an embedded primary key bound whole (EB-S2): it is the
        // Keystone id, unique as an id is.
        const catalog::EmbeddedKeyColumns& embedded = access->schema.embedded_key;
        if (!embedded.empty() && std::all_of(embedded.begin(), embedded.end(), is_bound)) {
            if (std::all_of(embedded.begin(), embedded.end(), is_pinned)) own = std::min(own, 1.0);
            if (matches > 1.0) rows_priced = own_priced = join_priced = kPricedByBound;
            matches = std::min(matches, 1.0);
        }
    }

    StepEstimate e;
    e.matches = matches;
    e.priced = rows_priced | own_priced | join_priced;
    switch (step.kind) {
        case AccessKind::kLookup:
        case AccessKind::kProbe:
            e.per_execution = set_values * kDescentCost;
            break;
        case AccessKind::kRange:
            e.per_execution = kDescentCost + span;
            break;
        case AccessKind::kIndexProbe:
        case AccessKind::kIndexRange:
        case AccessKind::kCabinProbe:
            // Each entry resolved through the clustered tree; a key set
            // enters the structure once per value. **A step keyed by literals
            // reads the same entries for every outer row**: a join key on it
            // is a residual, which narrows what it passes on and nothing it
            // reads.
            e.per_execution = set_values * kDescentCost +
                              (KeyedByOuterRow(step) ? matches : own) * (1.0 + kDescentCost);
            break;
        case AccessKind::kIndexUnion:
            // The branches' entries, near enough: what the step's conjuncts
            // together keep. Past its cap it is a walk and what it read.
            e.per_execution =
                own <= static_cast<double>(kMaxUnionReads)
                    ? static_cast<double>(UnionBranchesOf(step).size()) * kDescentCost +
                          own * (1.0 + kDescentCost)
                    : relation_rows + static_cast<double>(kMaxUnionReads);
            break;
        case AccessKind::kFilterScan:
        case AccessKind::kScan: {
            // A build over the cap is declined at its walk, and the step
            // walks per outer row. Where statistics price the block a build
            // is taken only under a quarter of the cap, and never where one
            // declined (CC-Q9).
            const double cap = static_cast<double>(in.limits.join_build_max_rows) /
                               (in.informed ? kBuildCapMargin : 1.0);
            const bool declined =
                posterior_slot && (in.posterior->declines & (1u << written)) != 0;
            if (step.build.has_value() && !declined && own <= cap) {
                // One walk buckets the rows passing the non-correlated
                // conjuncts; every execution probes the map.
                e.once = relation_rows + own * kBuildInsertCost;
                e.per_execution = kBuildProbeCost + matches;
            } else {
                e.per_execution = relation_rows;
            }
            break;
        }
    }
    return e;
}

// The rows a LIMIT lets out, `offset + limit`; none without one. In double:
// `LIMIT` and `OFFSET` each reach 2^64-1, so their sum may wrap as integers.
std::optional<double> Wanted(const StepChain& chain) noexcept {
    if (!chain.limit.has_value()) return std::nullopt;
    return static_cast<double>(*chain.limit) + static_cast<double>(chain.offset);
}

// A sort under LIMIT is a top-N heap of `Wanted` rows that cannot refuse when
// the cap covers it (`OutputSort`, sort.cpp); any other sort holds the reply.
bool HeapBounded(const StepChain& chain, std::size_t sort_max_rows) noexcept {
    const std::optional<double> wanted = Wanted(chain);
    return wanted.has_value() && *wanted <= static_cast<double>(sort_max_rows);
}

}  // namespace

ChainEstimate EstimateChain(const StepChain& chain, const CostInputs& in) {
    const Block block{chain, in};
    double once = 0;     // paid once whatever the reply's length
    double per_row = 0;  // paid in proportion to the rows the driver feeds
    double rows = 1;     // rows reaching the next step; the driver runs once
    std::uint16_t mask = 0;  // the written positions of the slots so far
    if (in.step_rows != nullptr) in.step_rows->clear();
    if (in.step_sources != nullptr) in.step_sources->clear();
    for (std::size_t slot = 0; slot < chain.steps.size(); ++slot) {
        const std::size_t written = block.WrittenOf(slot);
        StepEstimate e = Estimate(block, slot);
        once += e.once;
        per_row += rows * e.per_execution;
        rows *= e.matches;
        // At least 1 (PS9): a statistic's share may be none of them.
        if ((e.priced & kPricedByStat) != 0) rows = std::max(rows, 1.0);
        // The observed rows of the prefix's join, where a run measured it
        // (card(T), CC-S3): order-independent, so any order's run prices
        // this one's prefix. At least 1 (PS9).
        if (in.posterior != nullptr && written < stats::kMaxPosteriorRelations) {
            mask = static_cast<std::uint16_t>(mask | (1u << written));
            if ((in.posterior->present & (1u << mask)) != 0) {
                rows = std::max(stats::BandCentre(in.posterior->band[mask]), 1.0);
                e.priced = kPricedByObs;
            }
        }
        if (in.step_rows != nullptr) in.step_rows->push_back(rows);
        if (in.step_sources != nullptr) in.step_sources->push_back(e.priced);
    }

    ChainEstimate out;
    out.rows = std::max(rows, 1.0);
    const std::optional<double> wanted = Wanted(chain);
    if (chain.sorted()) {
        if (!AddedSortCannotRefuse(chain, in.written_sorted, in.limits.sort_max_rows)) {
            out.cost = std::numeric_limits<double>::infinity();
            return out;
        }
        const bool bounded = HeapBounded(chain, in.limits.sort_max_rows);
        const double held = bounded ? std::min(out.rows, *wanted) : out.rows;
        out.cost = once + per_row + out.rows * std::log2(std::max(held, 2.0));
        return out;
    }
    // Without a sort, LIMIT stops the walk once its rows are out: the per-row
    // part is paid for that fraction of the reply.
    const double fraction = wanted.has_value() ? std::min(1.0, *wanted / out.rows) : 1.0;
    out.cost = once + per_row * fraction;
    return out;
}

std::optional<ArmPrice> PriceArm(const StepChain& chain, const CostInputs& in) {
    if (chain.steps.size() != 1 || in.written_access.empty() || in.written_rows.empty()) {
        return std::nullopt;
    }
    const Step& step = chain.steps.front();
    std::vector<std::uint8_t> sources;
    CostInputs priced = in;
    priced.step_sources = &sources;
    const double returned = EstimateChain(chain, priced).rows * kReturnedRowPrice;
    if (ArmClassOf(step.kind) == ArmPin::Arm::kScan) {
        const Block block{chain, in};
        return ArmPrice{std::string(ArmName(ArmPin::Arm::kScan)), in.written_rows.front(),
                        kWalkFixedPrice + in.written_rows.front() * kWalkedRowPrice + returned,
                        block.RowsSource(0)};
    }
    if (ArmClassOf(step.kind) != ArmPin::Arm::kIndex || !step.index.has_value() ||
        KeyedByOuterRow(step) || step.index->skip_width != 0) {
        return std::nullopt;
    }
    // The entries are the rows its key's own conjuncts keep: the same chain
    // with no other conjunct.
    const IndexProbe& index = *step.index;
    const auto entered = std::span(index.key_cols)
                             .first(std::min<std::size_t>(index.eq_prefix + (index.ranged ? 1 : 0),
                                                          index.key_cols.size()));
    StepChain keyed = chain;
    Step& key = keyed.steps.front();
    std::erase_if(key.residual, [&](const StepPredicate& pred) {
        return pred.rhs.kind != OperandKind::kLiteral ||
               (pred.op != parser::CompareOp::kEq && !IsRangeEnd(pred.op)) ||
               std::find(entered.begin(), entered.end(), pred.lhs.col_pos) == entered.end();
    });
    key.fn_residual.clear();
    if (key.key_set.has_value()) {
        key.bool_residual = {step.bool_residual[step.key_set->conjunct]};
        key.key_set->conjunct = 0;
    } else {
        key.bool_residual.clear();
    }
    const double entries = EstimateChain(keyed, priced).rows;
    ArmPrice out;
    out.name = ArmName(ArmPin::Arm::kIndex);
    for (const catalog::TableAccess::IndexRef& ix : in.written_access.front()->indexes) {
        if (ix.index_oid == index.index_oid) out.name += " " + ix.name;
    }
    out.rows = entries;
    out.price = kIndexFixedPrice + entries * kIndexEntryPrice + returned;
    out.priced = sources.front();
    return out;
}

bool ComparesAStatisticsColumn(const StepChain& chain, const CostInputs& in) {
    const Block block{chain, in};
    bool any = false;
    const auto see = [&](const ColumnRef& ref) {
        const stats::ColumnStatistic* s = block.StatisticOf(ref);
        any = any || (s != nullptr && s->rows_read != 0);
    };
    for (const Step& step : chain.steps) {
        for (const StepPredicate& pred : step.residual) {
            see(pred.lhs);
            if (pred.rhs.kind == OperandKind::kColumn) see(pred.rhs.column);
        }
        for (const BoolPredicate& conjunct : step.bool_residual) ForEachColumn(conjunct, see);
    }
    return any;
}

bool AddedSortCannotRefuse(const StepChain& chain, bool written_sorted,
                           std::size_t sort_max_rows) noexcept {
    return !chain.sorted() || written_sorted || HeapBounded(chain, sort_max_rows);
}

}  // namespace kds::exec
