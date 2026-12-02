#include "kds/server/template_forms.hpp"

#include <utility>

#include "kds/exec/row_codec.hpp"

namespace kds::server {

namespace {

// The hole a value written at `byte` came from, or -1: a filled value keeps
// its `?` marker's byte (EA-R3), and a value no parse produced carries 0.
int HoleAt(const std::vector<std::uint32_t>& offsets, std::uint32_t byte) noexcept {
    if (byte == 0) return -1;
    for (std::size_t h = 0; h < offsets.size(); ++h) {
        if (offsets[h] == byte) return static_cast<int>(h);
    }
    return -1;
}

// A hole's value as the kept parse's fill writes it into a statement
// (`parser::HoleWalk`): the bound value, at the marker's byte.
parser::AstValue FilledValue(const parser::BoundStatement& bound, std::uint32_t hole) {
    parser::AstValue v = bound.values[hole].value;
    v.byte_offset = bound.kept->hole_offsets()[hole];
    return v;
}

bool Arithmetic(parser::ExprOp op) noexcept {
    return op == parser::ExprOp::kAdd || op == parser::ExprOp::kSub ||
           op == parser::ExprOp::kMul || op == parser::ExprOp::kDiv ||
           op == parser::ExprOp::kMod;
}

// Collects the slots of one SET value's tree. `plain` says every ancestor of
// `n` is `+ - * / %` or a sign, the positions in which the typer reads a
// literal's kind and never its value (`Typer::Settle`, `UntypedResult`,
// `DateArithmetic`): only there is a hole's literal a slot. False where the
// tree holds a hole anywhere else, or a node whose value is a call's.
bool SetSlotsOf(exec::TypedSetExpr& n, bool plain, const parser::BoundStatement& bound,
                std::vector<KeptUpdateForm::SetSlot>& slots, std::vector<bool>& covered) {
    using Kind = parser::Expr::Kind;
    switch (n.kind) {
        case Kind::kColumn: return true;
        case Kind::kLiteral: {
            const int hole = HoleAt(bound.kept->hole_offsets(), n.literal.byte_offset);
            if (hole < 0) return true;  // the statement's own text
            if (!plain || !n.type.concrete()) return false;
            const parser::HoleValue& value = bound.values[static_cast<std::size_t>(hole)];
            const exec::SetType::Kind as = exec::SetLiteralKindOf(value.value, value.bare_numeric);
            if (as == exec::SetType::Kind::kNull) return false;
            slots.push_back({&n, static_cast<std::uint32_t>(hole), n.type, as});
            covered[static_cast<std::size_t>(hole)] = true;
            return true;
        }
        case Kind::kUnary: {
            const bool sign = n.op == parser::ExprOp::kNeg || n.op == parser::ExprOp::kPos;
            return n.lhs == nullptr || SetSlotsOf(*n.lhs, plain && sign, bound, slots, covered);
        }
        case Kind::kBinary: {
            const bool keeps = plain && Arithmetic(n.op);
            return (n.lhs == nullptr || SetSlotsOf(*n.lhs, keeps, bound, slots, covered)) &&
                   (n.rhs == nullptr || SetSlotsOf(*n.rhs, keeps, bound, slots, covered));
        }
        case Kind::kCall: {
            for (const std::unique_ptr<exec::TypedSetExpr>& arg : n.args) {
                if (arg != nullptr && !SetSlotsOf(*arg, false, bound, slots, covered)) return false;
            }
            return (n.lhs == nullptr || SetSlotsOf(*n.lhs, false, bound, slots, covered)) &&
                   (n.rhs == nullptr || SetSlotsOf(*n.rhs, false, bound, slots, covered));
        }
        case Kind::kSubquery:
        case Kind::kAggregate: return false;
    }
    return false;
}

}  // namespace

bool AdmitUpdateForm(KeptUpdateForm& form, const catalog::TableAccess& access,
                     const parser::UpdateStmt& stmt, const parser::BoundStatement& bound) {
    form.where_slots.clear();
    form.set_slots.clear();
    const exec::Step& where = form.where;
    // `CompileWhere` gives a walk's step and its conjuncts; a hint on it, or
    // a conjunct that is not a plain comparison, is not this form's.
    if (where.kind != exec::AccessKind::kScan || where.key.has_value() ||
        where.range.has_value() || where.cabin.has_value() || where.index.has_value() ||
        where.build.has_value() || where.key_set.has_value() || !where.sub_chains.empty() ||
        !where.fn_residual.empty() || !where.bool_residual.empty()) {
        return false;
    }
    const std::vector<std::uint32_t>& offsets = bound.kept->hole_offsets();
    if (bound.values.size() != offsets.size()) return false;
    std::vector<bool> covered(offsets.size(), false);

    for (std::size_t r = 0; r < where.residual.size(); ++r) {
        const exec::StepPredicate& p = where.residual[r];
        if (p.rhs.kind != exec::OperandKind::kLiteral) continue;
        const int hole = HoleAt(offsets, p.rhs.literal.byte_offset);
        if (hole < 0) continue;  // the statement's own text
        // A pattern is not a value of its column and is not coerced to it.
        if (p.op == parser::CompareOp::kLike) return false;
        if (p.lhs.up != 0 || p.lhs.rel_slot != 0 || p.lhs.col_pos >= access.schema.columns.size()) {
            return false;
        }
        form.where_slots.push_back(
            {static_cast<std::uint32_t>(r), static_cast<std::uint32_t>(hole)});
        covered[static_cast<std::size_t>(hole)] = true;
    }

    if (form.assignments.size() != stmt.assignments.size()) return false;
    for (std::size_t i = 0; i < form.assignments.size(); ++i) {
        const exec::CompiledAssignment& compiled = form.assignments[i];
        // A foreign key column's value is folded into `constant` at the
        // compile, the bare literal's copy included.
        if (compiled.constant.has_value()) return false;
        if (compiled.expr == nullptr) {
            // A bare literal: the statement's own parse holds it at every
            // execution, and no form does.
            if (const int hole = HoleAt(offsets, stmt.assignments[i].val.byte_offset); hole >= 0) {
                covered[static_cast<std::size_t>(hole)] = true;
            }
            continue;
        }
        // The form owns the tree; the list's pointer is to const for the
        // statement that reads it.
        if (!SetSlotsOf(const_cast<exec::TypedSetExpr&>(*compiled.expr), /*plain=*/true, bound,
                        form.set_slots, covered)) {
            return false;
        }
    }
    // A hole found in none of these places is somewhere this check does not
    // read, where its value may be shape (`exec/kept_chain.hpp`'s rule).
    for (const bool c : covered) {
        if (!c) return false;
    }
    return true;
}

bool PatchUpdateForm(KeptUpdateForm& form, const catalog::TableAccess& access,
                     const parser::BoundStatement& bound) {
    if (bound.values.size() != bound.kept->hole_offsets().size()) return false;
    for (const KeptUpdateForm::WhereSlot& slot : form.where_slots) {
        if (slot.hole >= bound.values.size() || slot.residual >= form.where.residual.size()) {
            return false;
        }
        exec::StepPredicate& p = form.where.residual[slot.residual];
        if (p.lhs.col_pos >= access.schema.columns.size()) return false;
        parser::AstValue value = FilledValue(bound, slot.hole);
        if (!exec::CoerceLiteralToColumn(access.schema.columns[p.lhs.col_pos], value).ok()) {
            return false;
        }
        p.rhs.literal = std::move(value);
    }
    for (const KeptUpdateForm::SetSlot& slot : form.set_slots) {
        if (slot.hole >= bound.values.size()) return false;
        const parser::HoleValue& hole = bound.values[slot.hole];
        if (exec::SetLiteralKindOf(hole.value, hole.bare_numeric) != slot.as) return false;
        if (!exec::RetypeSetLiteral(*slot.node, FilledValue(bound, slot.hole), slot.as, slot.want)
                 .ok()) {
            return false;
        }
    }
    return true;
}

}  // namespace kds::server
