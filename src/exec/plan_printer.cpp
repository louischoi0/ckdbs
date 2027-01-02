#include "kds/exec/plan_printer.hpp"

#include "kds/catalog/rows.hpp"

#include <algorithm>
#include <sstream>

#include "kds/exec/cabin_expr.hpp"
#include "kds/exec/row_codec.hpp"

namespace kds::exec {

bool HasReplayableStep(const StepChain& chain) noexcept {
    return !ForEachStep(chain, [](const Step& step) { return !IsTrailReplayable(step); });
}

bool ShapeAdmitsDescent(const StepChain& chain) noexcept {
    // A tuple key is a relation's column 0 (invariant 11), named at its own
    // nesting level. The value side is the compiler's candidate test with
    // the plan taken out: any literal, or any column not of the key's own
    // relation - an earlier step's under one join order, a later one's under
    // another - or an enclosing row's.
    const auto is_key = [](const ColumnRef& ref) { return ref.up == 0 && ref.col_pos == 0; };
    const auto binds = [](const ColumnRef& key, const ColumnRef& other) {
        return other.up > 0 || other.rel_slot != key.rel_slot;
    };
    return !ForEachStep(chain, [&](const Step& step) {
        for (const StepPredicate& pred : step.residual) {
            if (pred.op != parser::CompareOp::kEq) continue;
            const bool literal = pred.rhs.kind == OperandKind::kLiteral;
            if (is_key(pred.lhs) && (literal || binds(pred.lhs, pred.rhs.column))) return false;
            if (!literal && is_key(pred.rhs.column) && binds(pred.rhs.column, pred.lhs)) {
                return false;
            }
        }
        return true;
    });
}

std::uint8_t StoredStatementClass(StatementClass klass) noexcept {
    switch (klass) {
        case StatementClass::kPointSelect: return 1;
        case StatementClass::kRangeSelect: return 2;
        case StatementClass::kJoinSelect: return 3;
        case StatementClass::kUnclassified: break;
    }
    return catalog::kStmtClassUnclassified;
}

namespace {

// parser::CompareOpName, not a local copy: two renderings of one operator
// set would eventually disagree, and the one in a plan is the one a reader
// compares against the statement they typed.
using parser::CompareOpName;

}  // namespace

std::string PricedByNames(std::uint8_t priced) {
    std::string out;
    for (const auto& [bit, name] : {std::pair{kPricedByConst, "const"},
                                    std::pair{kPricedByBound, "bound"},
                                    std::pair{kPricedByPrior, "prior"},
                                    std::pair{kPricedByStat, "stat"},
                                    std::pair{kPricedByObs, "obs"}}) {
        if ((priced & bit) == 0) continue;
        if (!out.empty()) out += '+';
        out += name;
    }
    return out;
}

namespace {

const char* PredicateKindName(parser::PredicateKind kind) noexcept {
    switch (kind) {
        case parser::PredicateKind::kCompareValue: return "compare";
        case parser::PredicateKind::kCompareSubquery: return "scalar";
        case parser::PredicateKind::kInSubquery: return "IN";
        case parser::PredicateKind::kNotInSubquery: return "NOT IN";
        case parser::PredicateKind::kExists: return "EXISTS";
        case parser::PredicateKind::kNotExists: return "NOT EXISTS";
        case parser::PredicateKind::kBetween: return "BETWEEN";
        case parser::PredicateKind::kCompareFunction: return "function";
        case parser::PredicateKind::kBoolTree: return "bool";
        case parser::PredicateKind::kFalse: return "false";
    }
    return "?";
}

// A column as the executor holds it. Structural on purpose - see the
// header: naming it would mean resolving against a catalog on a path that
// must not carry identifiers.
std::string FormatColumnRef(const ColumnRef& ref) {
    std::ostringstream os;
    os << ref.up << ':' << ref.rel_slot << '.' << ref.col_pos;
    return os.str();
}

std::string FormatOperand(const Operand& operand) {
    if (operand.kind == OperandKind::kColumn) return FormatColumnRef(operand.column);
    // Quoted when it is text, so `= 7` and `= '7'` are distinguishable -
    // they compare differently (row_codec.hpp's CompareValues), and a plan
    // that hid the difference would hide the reason for a wrong answer.
    if (operand.literal.type == parser::ValueType::kStr ||
        operand.literal.type == parser::ValueType::kUuid ||
        operand.literal.type == parser::ValueType::kInterval ||
        operand.literal.type == parser::ValueType::kBytes ||
        operand.literal.type == parser::ValueType::kVector) {
        // type_val 0: a plan shows the **compiled** form, and a date
        // literal is an epoch integer by the time a chain exists (TY05).
        // Rendering it back as a date would show something the chain does
        // not contain.
        return "'" + FormatValue(/*type_val=*/0, operand.literal) + "'";
    }
    return FormatValue(/*type_val=*/0, operand.literal);
}

std::string FormatPredicate(const StepPredicate& pred) {
    // `IS [NOT] NULL` is the whole predicate: its `rhs` is the kNull filler
    // the shared carrier needs (ast.hpp), never an operand, so printing it
    // would read `IS NULL NULL` - a plan describing a predicate nobody
    // wrote, on the surface whose whole job is showing what will run.
    const std::string head = FormatColumnRef(pred.lhs) + " " + CompareOpName(pred.op);
    if (parser::IsNullTest(pred.op)) {
        return head;
    }
    return head + " " + FormatOperand(pred.rhs);
}

// A call, its constant by its type and not its text: a vector's runs to
// thousands of numbers.
std::string FormatCall(const FunctionTerm& call) {
    std::vector<std::string> args;
    for (const ColumnRef& ref : call.args) args.push_back(FormatColumnRef(ref));
    if (call.constant != nullptr) {
        args.insert(args.begin() + call.constant_at,
                    "vector(" +
                        std::to_string(call.constant->str_val.size() /
                                       catalog::kVectorElementBytes) +
                        ")");
    }
    std::string out(call.fn->name);
    out += '(';
    for (std::size_t i = 0; i < args.size(); ++i) out += (i > 0 ? ", " : "") + args[i];
    return out + ")";
}

std::string FormatFunctionSide(const FunctionSide& side) {
    return side.call.has_value() ? FormatCall(*side.call) : FormatOperand(side.plain);
}

// What a select list or a sort key reads: a column, or a computed value as the
// call it is.
std::string FormatOutput(const StepChain& chain, const ColumnRef& ref) {
    if (ref.up != 0 || ref.rel_slot != chain.steps.size()) return FormatColumnRef(ref);
    return FormatCall(chain.computed[ref.col_pos].call);
}

// A function conjunct (AP-S4), printed under its own word so a plan never
// shows one where a key or bound could be read off it.
std::string FormatFunctionPredicate(const FunctionPredicate& pred) {
    const std::string head = FormatFunctionSide(pred.lhs) + " " + CompareOpName(pred.op);
    if (parser::IsNullTest(pred.op)) {
        return head;
    }
    return head + " " + FormatFunctionSide(pred.rhs);
}

// A boolean conjunct (BU-S1), fully parenthesized so the printed tree is
// the evaluated one whatever precedence a reader assumes.
std::string FormatBoolPredicate(const BoolPredicate& pred) {
    switch (pred.op) {
        case BoolPredicate::Op::kCompare: return FormatPredicate(pred.compare);
        case BoolPredicate::Op::kFunction: return FormatFunctionPredicate(*pred.fn);
        // The step's sub-chain of that index, printed under it as `sub<i>`.
        case BoolPredicate::Op::kSubChain: return "sub" + std::to_string(pred.sub_chain);
        case BoolPredicate::Op::kNot: return "NOT (" + FormatBoolPredicate(pred.children.front()) + ")";
        case BoolPredicate::Op::kAnd:
        case BoolPredicate::Op::kOr: {
            if (pred.children.empty()) return "false";  // `NamesNoRow`
            const char* word = pred.op == BoolPredicate::Op::kAnd ? " AND " : " OR ";
            std::string out = "(";
            for (std::size_t i = 0; i < pred.children.size(); ++i) {
                if (i > 0) out += word;
                out += FormatBoolPredicate(pred.children[i]);
            }
            return out + ")";
        }
    }
    return "?";
}

std::string Indent(int depth) { return std::string(static_cast<std::size_t>(depth) * 2, ' '); }

void PrintSubChain(std::ostringstream& os, const SubChain& sub, int depth, bool hoisted);

void PrintStep(std::ostringstream& os, const Step& step, int depth) {
    os << Indent(depth) << "step " << step.step_id << ' ' << AccessKindName(step.kind) << ' '
       << (step.rel_name.empty() ? "oid=" + std::to_string(step.rel_oid) : step.rel_name);
    if (step.key.has_value()) os << " key=" << FormatOperand(*step.key);
    // A correlated index probe's key source (docs/spec/index.md §8a),
    // rendered from the probe's own field - the executor's single
    // authority; nothing is mirrored into `Step::key` for it.
    if (const auto* from = IndexKeyFromOf(step)) {
        os << " key=";
        for (std::size_t i = 0; i < from->size(); ++i) {
            os << (i == 0 ? "" : ",") << FormatColumnRef((*from)[i].from);
        }
    }
    // An embedded key's computed probe (EB-S2): its operands in key order.
    if (const auto* key = EmbeddedProbeOf(step)) {
        os << " key=embedded(";
        for (std::size_t i = 0; i < key->size(); ++i) {
            os << (i == 0 ? "" : ",") << FormatOperand((*key)[i]);
        }
        os << ')';
    }
    if (step.range.has_value()) {
        os << " range=[" << step.range->low << ", " << step.range->high << ']';
    }
    // The order an elided `ORDER BY` rests on (CV): visible before
    // execution, as the sort it replaced was.
    if (step.emit_order == EmitOrder::kTupleKeyBackward) os << " order=tuple_key_desc";
    if (step.emit_order == EmitOrder::kIndexKeyForward ||
        step.emit_order == EmitOrder::kIndexKeyStream) {
        os << " order=index_asc";
    }
    if (step.emit_order == EmitOrder::kIndexKeyBackward) os << " order=index_desc";
    // The column an `INDEX (SKIP)` enters the index without.
    if (SkipsLeadingColumn(step)) {
        os << " skip=col" << step.index->key_cols.front();
    }
    if (CapOf(step) != 0) os << " cap=" << CapOf(step);
    if (step.cabin.has_value()) {
        os << " cabin=" << step.cabin->cabin_id;
        if (step.cabin->f != nullptr) {
            os << " on=" << step.cabin->f->text;
        } else {
            os << " on=col" << step.cabin->col_pos;
        }
        // A correlated probe (cabin.md §4a) is keyed per outer row;
        // printing the default-constructed `value` for it would show a
        // key the probe never uses.
        if (step.cabin->cover.has_value()) {
            os << " cover=" << step.cabin->cover->first << ".." << step.cabin->cover->second;
        } else if (step.cabin->key_from.has_value()) {
            os << " key=" << FormatColumnRef(*step.cabin->key_from);
        } else if (!step.key_set.has_value()) {
            // A Cabin set's values are its `filter bool` leaves (CU).
            os << " value=" << FormatValue(/*type_val=*/0, step.cabin->value);
        }
        // PO9: an optimizer-managed Cabin is marked, a declared one is
        // not - the reader needs to know when the structure serving a
        // probe is one the engine may drop on its own judgement.
        if (step.cabin->managed) os << " cabin_optimizer=true";
    }
    // The walked join's build annotation (docs/spec/join-inner-build.md,
    // workplan JB7), rendered in the Cabin line's own vocabulary because
    // it names the same two things: the own column the map is keyed on,
    // and the outer column each key is read from. **Visible before
    // execution** - the annotation is compile-time state, so a reader
    // sees which step *may* build without running the statement, the way
    // `derived` marks a conjunct nobody wrote. Whether it did build is
    // FormatStepStats' `inner_built`.
    if (step.build.has_value()) {
        os << " build on=col" << step.build->col_pos
           << " key=" << FormatColumnRef(step.build->key_from);
    }
    // A key set's distinct values (CU): how many descents the step makes.
    // Its values are the leaves of the `filter bool` line below.
    if (step.key_set.has_value()) os << " key_set=" << step.key_set->items.size();
    // CX-S3a: the arm is the ladder's choice among what an administrator's
    // plan's pin left it. A step with no mark took the ladder's own.
    if (step.arm_pinned) os << " arm=plan";
    os << '\n';

    // An index union's branches (PLAN-AD-001), in written order: what each
    // one's tuple keys are collected from.
    for (std::size_t b = 0; b < UnionBranchesOf(step).size(); ++b) {
        const UnionBranch& branch = UnionBranchesOf(step)[b];
        os << Indent(depth + 1) << "branch " << b;
        if (!branch.keys.empty()) {
            os << " tuple_keys=" << branch.keys.size();
        } else if (branch.range.has_value()) {
            os << " tuple_key_range=[" << branch.range->low << ", " << branch.range->high << ']';
        } else if (branch.index.has_value()) {
            const IndexProbe& index = *branch.index;
            os << (index.ranged ? " index_range" : " index_probe") << " index=" << index.index_oid;
            if (!branch.bounds.empty()) {
                os << " values=" << branch.bounds.size() / (2 * std::size_t{index.entry_width});
            }
        } else {
            os << " empty";  // these values name no row
        }
        os << '\n';
    }

    for (const StepPredicate& pred : step.residual) {
        // `derived` marks a conjunct equality propagation or an `OR`'s common
        // one added (docs/spec/parser-v2.md §5): without it, ANALYZE would print a filter
        // the reader cannot find in the statement they wrote.
        os << Indent(depth + 1) << "filter " << FormatPredicate(pred)
           << (pred.derived ? " derived" : "") << '\n';
    }
    for (const FunctionPredicate& pred : step.fn_residual) {
        os << Indent(depth + 1) << "filter fn " << FormatFunctionPredicate(pred) << '\n';
    }
    for (const BoolPredicate& pred : step.bool_residual) {
        os << Indent(depth + 1) << "filter bool " << FormatBoolPredicate(pred) << '\n';
    }
    // Correlated by placement: a sub-chain attached to a step runs once per
    // row that step accepts, which is the fact worth seeing next to it. One a
    // boolean conjunct reads (BU-S3) is named by the leaf that reads it.
    for (std::size_t i = 0; i < step.sub_chains.size(); ++i) {
        const SubChain& sub = step.sub_chains[i];
        if (sub.in_tree) os << Indent(depth + 1) << "sub" << i << '\n';
        PrintSubChain(os, sub, depth + (sub.in_tree ? 2 : 1), /*hoisted=*/false);
    }
}

void PrintSubChain(std::ostringstream& os, const SubChain& sub, int depth, bool hoisted) {
    os << Indent(depth) << (hoisted ? "hoisted " : "correlated ") << PredicateKindName(sub.kind);
    if (sub.has_value) {
        os << ' ' << FormatColumnRef(sub.lhs);
        if (sub.kind == parser::PredicateKind::kCompareSubquery) {
            os << ' ' << CompareOpName(sub.op);
        }
        os << " <- " << FormatColumnRef(sub.value);
    }
    // Stated rather than implied by the indentation: `hoisted` is the
    // placement and `correlated` is the structural property: an uncorrelated
    // `IN`, a scalar, or a boolean conjunct's leaf (BU-S3) sits under a step
    // and runs per row.
    os << (sub.correlated ? " [correlated]" : " [uncorrelated]");
    if (sub.reads_nothing) os << " reads_nothing=1";  // as the statement's own line
    os << FormatEmpty(sub.empty);
    os << '\n';

    // Hoisted first, the execution order: they run before this sub-chain's
    // steps open, as the top-level chain's do.
    for (const SubChain& nested : sub.hoisted) {
        PrintSubChain(os, nested, depth + 1, /*hoisted=*/true);
    }
    for (const Step& step : sub.steps) PrintStep(os, step, depth + 1);
}

}  // namespace

std::string FormatAhead(const AheadCounts& ahead) {
    if (ahead.asked + ahead.resident == 0) return {};
    return " ahead_asked=" + std::to_string(ahead.asked) +
           " ahead_resident=" + std::to_string(ahead.resident);
}

std::string FormatEmpty(const std::optional<EmptyConjuncts>& empty) {
    if (!empty.has_value()) return {};
    std::string out = " empty=" + std::to_string(empty->first);
    if (empty->second != empty->first) out += "," + std::to_string(empty->second);
    return out;
}

const char* AccessKindName(AccessKind kind) noexcept {
    switch (kind) {
        case AccessKind::kLookup: return "Lookup";
        case AccessKind::kProbe: return "Probe";
        case AccessKind::kRange: return "Range";
        case AccessKind::kFilterScan: return "FilterScan";
        case AccessKind::kScan: return "Scan";
        case AccessKind::kCabinProbe: return "CabinProbe";
        case AccessKind::kIndexProbe: return "IndexProbe";
        case AccessKind::kIndexRange: return "IndexRange";
        case AccessKind::kIndexUnion: return "IndexUnion";
    }
    return "?";
}

const char* StatementClassName(StatementClass klass) noexcept {
    switch (klass) {
        case StatementClass::kPointSelect: return "PointSelect";
        case StatementClass::kRangeSelect: return "RangeSelect";
        case StatementClass::kJoinSelect: return "JoinSelect";
        case StatementClass::kUnclassified: return "Unclassified";
    }
    return "?";
}

std::string FormatPlan(const StepChain& chain) {
    std::ostringstream os;
    os << "class=" << StatementClassName(chain.klass) << " steps=" << chain.steps.size()
       << " hoisted=" << chain.hoisted.size();
    // A step's id is its relation's written position (CB-Q3), so ids out of
    // ascending order are the join planner's reorder, named on this line.
    const bool reordered = std::adjacent_find(chain.steps.begin(), chain.steps.end(),
                                              [](const Step& a, const Step& b) {
                                                  return a.step_id > b.step_id;
                                              }) != chain.steps.end();
    if (reordered) os << " reordered=1";
    // The steps below are described and none is opened (PLAN-AB-001-R5).
    if (chain.reads_nothing) os << " reads_nothing=1";
    os << FormatEmpty(chain.empty);
    os << '\n';
    // A searched block's choice (CC-S3): each executed slot's estimated
    // rows, the statistics generation they read and the chosen cost over
    // the written order's.
    // Each estimate is labelled with its step's id - its written position -
    // in executed order; one past 2^63 prints as that bound.
    //
    // Under `join_order = fixed` (CX-S0) the line also says what became of
    // the capture: `order=captured` for a shape's captured order, which was
    // not priced at this compile and so prints no estimate; `capture=first`
    // on the search whose answer was captured, `capture=deferred` on one
    // that was not; and `order=written capture=unkeyed|over_ceiling|declined`
    // for a block that ran as written without a search.
    //
    // An administrator's plan (CX-S1b) prints `order=plan plan=<name>/
    // <variant>`, under every `join_order`; where its variant was declined
    // for this statement, `order=written plan=<name>/<variant>
    // plan_declined=1`.
    if (chain.plan_note.has_value()) {
        const PlanNote& note = *chain.plan_note;
        os << "planned order=";
        const auto priced = [&](std::string_view capture) {
            os << (note.source == PlanSource::kMemo ? "memo" : reordered ? "planned" : "written")
               << " gen=" << note.generation << " switch=" << note.cost_ratio << " est=";
            for (std::size_t i = 0; i < note.estimated_rows.size() && i < chain.steps.size();
                 ++i) {
                constexpr double kMaxPrinted = 9.2e18;
                const double rows = std::min(std::max(note.estimated_rows[i], 0.0), kMaxPrinted);
                os << (i == 0 ? "" : ",") << chain.steps[i].step_id << ':'
                   << static_cast<std::uint64_t>(rows + 0.5);
            }
            os << " src=";
            for (std::size_t i = 0; i < note.estimate_sources.size() && i < chain.steps.size();
                 ++i) {
                os << (i == 0 ? "" : ",") << chain.steps[i].step_id << ':'
                   << PricedByNames(note.estimate_sources[i]);
            }
            if (!capture.empty()) os << " capture=" << capture;
        };
        switch (note.source) {
            case PlanSource::kSearched:
            case PlanSource::kMemo: priced(""); break;
            case PlanSource::kCapturing: priced("first"); break;
            case PlanSource::kDeferred: priced("deferred"); break;
            case PlanSource::kCaptured: os << "captured"; break;
            case PlanSource::kUnkeyed: os << "written capture=unkeyed"; break;
            case PlanSource::kOverCeiling: os << "written capture=over_ceiling"; break;
            case PlanSource::kDeclined: os << "written capture=declined"; break;
            case PlanSource::kAdmin:
                os << "plan plan=" << note.plan_name << '/' << note.variant;
                break;
            case PlanSource::kAdminDeclined:
                os << "written plan=" << note.plan_name << '/' << note.variant
                   << " plan_declined=1";
                break;
            case PlanSource::kClause: os << "clause"; break;
            case PlanSource::kClauseDeclined: os << "written"; break;
        }
        // FO-S1: a statement's own clause declined for this execution, and
        // why; the line's order is what ran instead (FO-Q2 (a)).
        if (note.clause == PlanNote::Clause::kDeclined) {
            os << " clause_declined=1 because=\"" << note.clause_declined_because << '"';
        }
        os << '\n';
    }

    // Hoisted first, because that is the execution order: an uncorrelated
    // sub-chain runs once *before* the outer chain opens, and a false one
    // answers the statement without opening the outer relation at all.
    for (const SubChain& sub : chain.hoisted) {
        PrintSubChain(os, sub, /*depth=*/0, /*hoisted=*/true);
    }
    for (const Step& step : chain.steps) PrintStep(os, step, /*depth=*/0);

    // ---- The fold (AG08) ------------------------------------------------
    //
    // **One line, after the steps and instead of the projection**, which is
    // where it sits in execution order: the chain produces rows and the
    // fold consumes them. A non-aggregated plan reaches none of this (AG08;
    // a test pins it).
    if (chain.aggregated()) {
        const AggregateSpec& spec = *chain.aggregate;
        os << "aggregate keys=";
        if (spec.group_keys.empty()) {
            // Not "none": the global form is a different shape, not an
            // absent one, and a reader has to be able to tell "one output
            // row whatever the input" from "one per group".
            os << "(global)";
        } else {
            for (std::size_t i = 0; i < spec.group_keys.size(); ++i) {
                if (i > 0) os << ", ";
                os << FormatColumnRef(spec.group_keys[i]);
            }
        }

        os << " items=";
        for (std::size_t i = 0; i < spec.items.size(); ++i) {
            if (i > 0) os << ", ";
            os << (i < chain.column_names.size() ? chain.column_names[i] : std::string("?"));
            if (!spec.items[i].is_aggregate) {
                os << "=key" << FormatColumnRef(spec.items[i].ref);
                continue;
            }
            if (spec.items[i].star_arg) {
                os << "=*";
                continue;
            }
            // The flag as *stored*, not as written: MIN/MAX accept the word
            // and keep no set, so a plan that echoed the spelling would
            // claim work the fold does not do.
            os << '=' << (spec.items[i].distinct ? "distinct " : "")
               << FormatColumnRef(spec.items[i].ref);
        }
        return os.str();
    }

    os << "project ";
    if (chain.star()) {
        os << "* (" << chain.column_names.size() << " column(s) of step 0)";
    } else {
        for (std::size_t i = 0; i < chain.projection.size(); ++i) {
            if (i > 0) os << ", ";
            os << (i < chain.column_names.size() ? chain.column_names[i] : std::string("?")) << '='
               << FormatOutput(chain, chain.projection[i]);
        }
    }

    // ---- The sort (OB6) --------------------------------------------------
    //
    // Between the projection and the quota, which is where it sits in
    // execution order, and absent from an unsorted plan for the reason the
    // quota line is absent from an unlimited one. A plan that prints no
    // `sort` for a statement that wrote `ORDER BY` is not a printer bug: it
    // is the compiler having elided a clause the chain already satisfies
    // (OB3), and seeing that is most of why this line is worth printing.
    if (chain.sorted()) {
        os << "\nsort ";
        for (std::size_t i = 0; i < chain.sort_keys.size(); ++i) {
            if (i > 0) os << ", ";
            os << FormatOutput(chain, chain.sort_keys[i].ref)
               << (chain.sort_keys[i].descending ? " desc" : " asc");
        }
    }

    // ---- The quota (V09) ------------------------------------------------
    //
    // After the projection, which is where it sits in execution order: the
    // dispatcher's emission quota gates formatted rows. `offset` before
    // `limit`, since rows are skipped before they are counted. Absent from
    // an unlimited plan.
    if (chain.limit.has_value() || chain.offset != 0) {
        os << "\nquota";
        if (chain.offset != 0) os << " offset=" << chain.offset;
        if (chain.limit.has_value()) os << " limit=" << chain.limit.value();
    }
    return os.str();
}

std::string FormatStepStats(const StepChain& chain, const ExecStats& stats) {
    // One line per step that recorded anything, in the walk's order.
    // Sub-chain steps appear here too, since step_id is global across the
    // statement - which is exactly why the stats vector needs no parent
    // linkage.
    std::ostringstream os;
    bool first = true;
    ForEachStep(chain, [&](const Step& step) {
        const std::uint32_t id = step.step_id;
        if (id >= stats.steps.size()) return true;
        const StepStats& counters = stats.steps[id];
        // A step that recorded nothing is omitted - see the header: for a
        // chain with sub-chains, "which steps ran at all" is usually the
        // question, and a row of zeros buries the answer.
        if (counters.relation_opens == 0 && counters.rows_examined == 0 &&
            counters.sub_chain_runs == 0 && counters.trail_replays == 0 &&
            counters.trail_misses == 0 && counters.range_pages_pruned == 0 &&
            counters.cabin_hits == 0 && counters.cabin_misses == 0 &&
            counters.index_entries_scanned == 0) {
            return true;
        }

        if (!first) os << '\n';
        first = false;

        os << "step " << id << ' ' << AccessKindName(step.kind) << ' '
           << (!step.rel_name.empty() ? step.rel_name : std::string("?"))
           << " opens=" << counters.relation_opens << " examined=" << counters.rows_examined
           << " matched=" << counters.rows_matched;

        // Selectivity, spelled out rather than left as division. It is the
        // number this whole per-step split exists to make visible.
        if (counters.rows_examined > 0) {
            os << " sel=" << (counters.rows_matched * 100 / counters.rows_examined) << '%';
        }
        // The Cabin controller's S2 currency (cabin-controller.md
        // §II.2): pages this step read - exact for walks, one per keyed
        // access. Printed whenever the step examined anything, because
        // "how many pages did that cost" is the number the cost-benefit
        // model prices and an operator sanity-checks it here.
        if (counters.pages_fetched > 0) os << " pages=" << counters.pages_fetched;
        if (counters.pages_passed > 0) os << " passed=" << counters.pages_passed;
        if (counters.sub_chain_runs > 0) os << " sub_runs=" << counters.sub_chain_runs;
        if (counters.correlated_scans > 0) os << " corr_scans=" << counters.correlated_scans;
        if (counters.probe_memo_hits > 0) os << " memo_hits=" << counters.probe_memo_hits;
        if (counters.spill_fetches > 0) os << " spills=" << counters.spill_fetches;
        if (counters.vector_pages > 0) os << " vector_pages=" << counters.vector_pages;
        // Waystone. `replays` is descents this step skipped because a
        // recorded location validated; `trail_misses` is consultations that
        // found an entry and fell through anyway. Both are printed only
        // when non-zero, and a step that shows `replays` where its kind is
        // a Scan would be a correctness bug, not a fast query - which is
        // exactly why the number is here to be looked at.
        if (counters.trail_replays > 0) os << " replays=" << counters.trail_replays;
        if (counters.trail_misses > 0) os << " trail_misses=" << counters.trail_misses;
        if (counters.range_pages_pruned > 0) os << " range_stopped_early=1";
        // Cabin (docs/spec/cabin.md §7). A hit means the step served an
        // observed value's entry set **authoritatively** and did not walk;
        // the entries/hint pair below says how much of that was the C6
        // location advice and how much needed a tuple key resolution.
        //
        // A hit beside an `examined` count the size of the relation is the
        // shape to look for: it would mean the set was not actually serving.
        if (counters.cabin_hits > 0) os << " cabin_hits=" << counters.cabin_hits;
        if (counters.cabin_misses > 0) os << " cabin_misses=" << counters.cabin_misses;
        if (counters.cabin_entries_served > 0) {
            os << " cabin_entries=" << counters.cabin_entries_served;
        }
        if (counters.cabin_hint_hits > 0) os << " hint_hits=" << counters.cabin_hint_hits;
        if (counters.cabin_hint_misses > 0) os << " hint_misses=" << counters.cabin_hint_misses;
        if (counters.cabin_recordings > 0) os << " cabin_recorded=" << counters.cabin_recordings;

        // The index's three numbers (docs/spec/index.md §7). The gap between
        // `index_scanned` and `index_resolved` is what the layer saved, and
        // `index_filtered` is the entries of it whose own key or covered
        // bytes failed a conjunct.
        if (counters.index_entries_scanned > 0) {
            os << " index_scanned=" << counters.index_entries_scanned;
        }
        if (counters.index_entries_filtered > 0) {
            os << " index_filtered=" << counters.index_entries_filtered;
        }
        if (counters.index_rows_resolved > 0) {
            os << " index_resolved=" << counters.index_rows_resolved;
        }
        os << FormatAhead(counters.ahead);
        // The leading values found, and whether the step's bound was passed and
        // the walk answered (PLAN-AG-001-R7).
        const bool skips = SkipsLeadingColumn(step);
        if (skips) os << " skip_values=" << stats.skip_values;
        if ((skips || CapOf(step) != 0) && stats.cap_declined) os << " cap_declined=1";

        // The statement-local inner build (join-inner-build.md §4's
        // honesty clause). Printed for **every annotated step, including
        // `inner_built=0`**: a walked step carrying the annotation that did
        // not publish paid per-row walks for the statement, and that is
        // precisely what a reader chasing a slow join needs to see - the
        // other counters cannot distinguish it from a step that was never
        // eligible. Keyed off the compiled annotation rather than off a
        // non-zero counter, for that reason. On a Cabin step (DQ, spec
        // §5a) `inner_built=0` with no `build_rows` means no miss reached a
        // map: its set served every key, each miss recorded, or
        // `join_build_max_rows = 0` walked every miss plain.
        //
        // `build_rows` is rows **bucketed**, not rows held: it is the
        // published map's size when `inner_built=1`, and how far a
        // discarded build got when it is 0 - a tripped cap, or a `LIMIT`
        // that stopped the first walk, both of which reset the map and
        // leave the count standing. `build_probes` is the outer rows
        // **served from** the map, k-1 for a k-row outer side because the
        // first row's walk *was* the build - which, with the `Probe` kind
        // printed on the plan line above, is why neither is spelled §4's
        // `probes=k` (workplan JB7 carries the argument).
        if (step.build.has_value()) {
            os << " inner_built=" << counters.inner_builds;
            if (counters.build_rows > 0) os << " build_rows=" << counters.build_rows;
            if (counters.build_probes > 0) os << " build_probes=" << counters.build_probes;
        }
        // An index union (PLAN-AD-001): whether it declined - its reads
        // passed `kMaxUnionReads`, or an index was off or gone - and what
        // each branch read, the reads a decline dropped included.
        if (step.kind == AccessKind::kIndexUnion) {
            if (stats.union_declined) os << " union_declined=1";
            for (std::size_t b = 0; b < stats.union_branches.size(); ++b) {
                const UnionBranchStats& branch = stats.union_branches[b];
                os << "\n  branch " << b << " reads=" << branch.reads
                   << " index_scanned=" << branch.entries_scanned
                   << " resolved=" << branch.rows_resolved;
            }
        }
        return true;
    });
    return os.str();
}

}  // namespace kds::exec
