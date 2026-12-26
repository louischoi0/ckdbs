#include "kds/exec/kept_write.hpp"

#include <deque>
#include <span>
#include <utility>

#include "kds/catalog/well_known.hpp"

// The header argues every rule.

namespace kds::exec {

struct KeptWrite::Slot final : parser::KeptExtension {
    bool held = false;
    // The `TableAccess::fill` the trees below were typed against; 0 for none.
    std::uint64_t fill = 0;
    std::vector<HoleLeaf> leaves;
    // What the trees' equal constants share, computed anew by each run.
    std::deque<SharedConstant> shared;
    // The `RETURNING` list, and the fill it was typed against.
    std::uint64_t returning_fill = 0;
    std::unique_ptr<parser::KeptExtension> returning;
    // An `UPDATE`'s WHERE, the fill it was compiled over (0 for none), and
    // each comparison a hole fills with the hole's ordinal.
    std::uint64_t where_fill = 0;
    Step where;
    std::vector<std::pair<std::size_t, std::size_t>> where_holes;
    // An `UPDATE`'s.
    parser::FilledUpdate update;
    std::vector<CompiledAssignment> assignments;
    RowRoom room;
    std::optional<std::uint32_t> key_at;
    std::shared_ptr<const AdminPlan> plan;  // resolved over `fill`; null for none
    // An `INSERT`'s, and each value of its rows a hole fills with the hole's
    // ordinal, in place.
    std::optional<parser::InsertStmt> insert;
    std::vector<std::pair<parser::AstValue*, std::size_t>> insert_holes;
    Trees values;

    void Share(std::span<TypedSetExpr* const> trees) {
        shared.clear();
        ShareConstantNodes(trees, &shared);
    }
};

KeptWrite::KeptWrite(const parser::BoundStatement& bound, std::uint32_t core) : bound_(bound) {
    if (bound.folded.has_value() || core >= bound.kept->core_slots.size()) return;
    std::unique_ptr<parser::KeptExtension>& at = bound.kept->core_slots[core];
    if (at == nullptr) at = std::make_unique<Slot>();
    auto* const slot = static_cast<Slot*>(at.get());  // a slot holds nothing else
    if (slot->held) return;
    slot->held = true;
    slot_ = slot;
}

KeptWrite::~KeptWrite() {
    if (slot_ != nullptr) slot_->held = false;
}

KeptWrite::RowRoom* KeptWrite::Room() noexcept {
    return slot_ != nullptr ? &slot_->room : nullptr;
}

const parser::UpdateStmt* KeptWrite::Update() {
    return slot_ != nullptr ? bound_.FillUpdate(slot_->update) : nullptr;
}

bool KeptWrite::Rebound(const catalog::TableAccess& access) {
    served_ = slot_ != nullptr && slot_->fill != 0 && slot_->fill == access.fill &&
              RebindHoleLeaves(slot_->leaves, bound_.values);
    if (served_) {
        for (SharedConstant& constant : slot_->shared) constant.computed = false;
    }
    return served_;
}

const std::vector<CompiledAssignment>* KeptWrite::Assignments(
    const catalog::TableAccess& access, const std::vector<parser::Assignment>& assignments,
    std::optional<std::uint32_t>* key_at) {
    if (!Rebound(access)) return nullptr;
    for (std::size_t i = 0; i < assignments.size(); ++i) {
        FoldForeignKeyConstant(assignments[i], slot_->assignments[i]);
    }
    *key_at = slot_->key_at;
    return &slot_->assignments;
}

const std::vector<CompiledAssignment>* KeptWrite::Keep(
    const catalog::TableAccess& access, const std::vector<parser::Assignment>& assignments,
    std::vector<CompiledAssignment>& compiled, std::optional<std::uint32_t> key_at) {
    if (slot_ == nullptr) return &compiled;
    slot_->fill = 0;
    slot_->plan.reset();
    slot_->leaves.clear();
    std::vector<TypedSetExpr*> trees;
    for (std::size_t i = 0; i < assignments.size(); ++i) {
        if (assignments[i].expr != nullptr &&
            !CollectHoleLeaves(*assignments[i].expr, *compiled[i].expr, bound_.values,
                               &slot_->leaves)) {
            return &compiled;
        }
        if (compiled[i].expr != nullptr) trees.push_back(compiled[i].expr.get());
    }
    slot_->assignments = std::move(compiled);
    slot_->Share(trees);
    slot_->key_at = key_at;
    slot_->fill = access.fill;
    return &slot_->assignments;
}

namespace {

// An integer an `int64` column's coercion leaves as it is.
bool IsPlainInteger(const parser::AstValue& v) noexcept {
    return v.type == parser::ValueType::kInt && !parser::IntLiteralWrapped(v);
}

}  // namespace

const Step* KeptWrite::Where(const catalog::TableAccess& access) {
    if (slot_ == nullptr || slot_->where_fill == 0 || slot_->where_fill != access.fill) {
        return nullptr;
    }
    for (const auto& [at, hole] : slot_->where_holes) {
        if (!IsPlainInteger(bound_.values[hole].value)) return nullptr;
    }
    for (const auto& [at, hole] : slot_->where_holes) {
        parser::AstValue& literal = slot_->where.residual[at].rhs.literal;
        literal.int_val = bound_.values[hole].value.int_val;
        literal.raw_int_text = bound_.values[hole].value.raw_int_text;
    }
    return &slot_->where;
}

const Step* KeptWrite::KeepWhere(const catalog::TableAccess& access, Step& compiled) {
    if (slot_ == nullptr) return &compiled;
    const auto* const written = std::get_if<parser::UpdateStmt>(&bound_.kept->statement());
    if (written == nullptr || !written->where_dropped.empty() ||
        compiled.residual.size() != written->where.size()) {
        return &compiled;
    }
    // `CompileWhere` lowers each such condition to one comparison, in order.
    std::vector<std::pair<std::size_t, std::size_t>> holes;
    for (std::size_t i = 0; i < written->where.size(); ++i) {
        const parser::Condition& c = written->where[i];
        const StepPredicate& p = compiled.residual[i];
        if (c.kind != parser::PredicateKind::kCompareValue || c.val_expr != nullptr ||
            c.rhs_kind != parser::RhsKind::kLiteral || p.rhs.kind != OperandKind::kLiteral) {
            return &compiled;
        }
        if (c.val.type != parser::ValueType::kParam) continue;
        const auto hole = static_cast<std::size_t>(c.val.int_val);
        const parser::AstValue& value = bound_.values[hole].value;
        if (p.lhs.up != 0 || p.lhs.rel_slot != 0 ||
            p.lhs.col_pos >= access.schema.columns.size() ||
            access.schema.columns[p.lhs.col_pos].type_val != catalog::kTypeValInt64 ||
            !IsPlainInteger(value) || !IsPlainInteger(p.rhs.literal) ||
            p.rhs.literal.int_val != value.int_val) {
            return &compiled;
        }
        holes.emplace_back(i, hole);
    }
    slot_->where = std::move(compiled);
    slot_->where_holes = std::move(holes);
    slot_->where_fill = access.fill;
    return &slot_->where;
}

parser::KeptExtension* KeptWrite::Returning(const catalog::TableAccess& access) const {
    return slot_ != nullptr && slot_->returning_fill == access.fill ? slot_->returning.get()
                                                                    : nullptr;
}

parser::KeptExtension* KeptWrite::KeepReturning(const catalog::TableAccess& access,
                                                std::unique_ptr<parser::KeptExtension>& kept) {
    if (slot_ == nullptr) return kept.get();
    slot_->returning = std::move(kept);
    slot_->returning_fill = access.fill;
    return slot_->returning.get();
}

std::shared_ptr<const AdminPlan> KeptWrite::Plan() const {
    return served_ ? slot_->plan : nullptr;
}

void KeptWrite::KeepPlan(std::shared_ptr<const AdminPlan> plan) {
    if (slot_ != nullptr && slot_->fill != 0) slot_->plan = std::move(plan);
}

parser::InsertStmt* KeptWrite::Insert() {
    if (slot_ == nullptr || !slot_->insert.has_value()) return nullptr;
    for (const auto& [value, hole] : slot_->insert_holes) {
        const std::uint32_t at = value->byte_offset;
        *value = bound_.values[hole].value;
        value->byte_offset = at;
    }
    return &*slot_->insert;
}

parser::InsertStmt* KeptWrite::KeepInsert(const parser::InsertStmt& written,
                                          std::optional<parser::InsertStmt>& rows) {
    if (slot_ == nullptr) return &*rows;
    slot_->insert = std::move(rows);
    slot_->insert_holes.clear();
    for (std::size_t r = 0; r < written.rows.size(); ++r) {
        for (std::size_t c = 0; c < written.rows[r].size(); ++c) {
            const parser::AstValue& v = written.rows[r][c];
            if (v.type != parser::ValueType::kParam) continue;
            slot_->insert_holes.emplace_back(&slot_->insert->rows[r][c],
                                             static_cast<std::size_t>(v.int_val));
        }
    }
    return &*slot_->insert;
}

const KeptWrite::Trees* KeptWrite::Values(const catalog::TableAccess& access) {
    return Rebound(access) ? &slot_->values : nullptr;
}

void KeptWrite::Keep(const catalog::TableAccess& access,
                     const std::vector<parser::InsertStmt::ValueExpr>& exprs, Trees trees) {
    if (slot_ == nullptr) return;
    slot_->fill = 0;
    slot_->leaves.clear();
    // A row whose length reaches no column typed nothing.
    if (trees.size() != exprs.size()) return;
    for (std::size_t i = 0; i < exprs.size(); ++i) {
        if (!CollectHoleLeaves(*exprs[i].expr, *trees[i], bound_.values, &slot_->leaves)) return;
    }
    slot_->values = std::move(trees);
    std::vector<TypedSetExpr*> nodes;
    for (const auto& tree : slot_->values) nodes.push_back(tree.get());
    slot_->Share(nodes);
    slot_->fill = access.fill;
}

}  // namespace kds::exec
