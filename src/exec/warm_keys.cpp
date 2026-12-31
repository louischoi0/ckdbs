#include "kds/exec/warm_keys.hpp"

#include <algorithm>
#include <optional>
#include <string>

#include "kds/exec/step_compiler.hpp"
#include "kds/storage/keystone.hpp"

namespace kds::exec {

namespace {

std::uint32_t ByteOf(const parser::Condition& cond) {
    return cond.kind == parser::PredicateKind::kBoolTree ? cond.tree->byte_offset
                                                         : cond.col.byte_offset;
}

Status NotTheKey(std::uint32_t byte) {
    return Status::NotImplemented(
        "WARM takes the tuple key with '=', a list of tuple keys, or every column of a primary "
        "key that is the row's id, and nothing beside it (byte " +
        std::to_string(byte) + ")");
}

const parser::Condition* SubqueryIn(const parser::BoolExpr& node) {
    if (node.op == parser::BoolExpr::Op::kLeaf) {
        return node.leaf.has_subquery() ? &node.leaf : nullptr;
    }
    for (const parser::BoolExpr& child : node.children) {
        if (const parser::Condition* found = SubqueryIn(child)) return found;
    }
    return nullptr;
}

// The column of `<column> = <literal>`, or nullopt for any other condition.
std::optional<std::uint16_t> EqualityColumn(const catalog::Schema& schema,
                                            const parser::Condition& cond) {
    if (cond.kind != parser::PredicateKind::kCompareValue || cond.op != parser::CompareOp::kEq ||
        cond.rhs_kind != parser::RhsKind::kLiteral) {
        return std::nullopt;
    }
    const auto column = schema.FindColumn(cond.col.name, cond.col.byte_offset);
    if (!column.ok() || column.value() == nullptr) return std::nullopt;
    return column.value()->pos;
}

}  // namespace

Status RefuseWarmSubquery(const std::vector<parser::Condition>& where) {
    for (const parser::Condition& cond : where) {
        if (cond.has_subquery()) return NotTheKey(ByteOf(cond));
        if (cond.kind == parser::PredicateKind::kBoolTree && SubqueryIn(*cond.tree) != nullptr) {
            return NotTheKey(ByteOf(cond));
        }
    }
    return Status::OK();
}

StatusOr<std::vector<std::uint64_t>> WarmKeysOf(const catalog::TableAccess& access,
                                                const std::vector<parser::Condition>& where,
                                                const Step& compiled, std::uint32_t where_byte) {
    const catalog::Schema& schema = access.schema;
    const auto on_tuple_key = [&schema](const parser::Condition& cond) {
        return EqualityColumn(schema, cond) == std::optional<std::uint16_t>{0};
    };

    // ---- The shape, asked of what was written ----------------------------
    //
    // Not of the compiled step: what every branch of an `OR` holds is drawn
    // out beside it there, so `(id = 1 AND a = 2) OR (id = 1 AND a = 3)`
    // would read as `id = 1`.
    if (where.empty()) return NotTheKey(where_byte);
    const parser::Condition& first = where.front();
    const bool list = first.kind == parser::PredicateKind::kBoolTree &&
                      first.tree->op == parser::BoolExpr::Op::kOr &&
                      std::all_of(first.tree->children.begin(), first.tree->children.end(),
                                  [&](const parser::BoolExpr& leaf) {
                                      return leaf.op == parser::BoolExpr::Op::kLeaf &&
                                             on_tuple_key(leaf.leaf);
                                  });
    if (list || on_tuple_key(first)) {
        if (where.size() > 1) return NotTheKey(ByteOf(where[1]));
    } else {
        const catalog::EmbeddedKeyColumns& key = schema.embedded_key;
        std::vector<std::uint16_t> named;
        for (const parser::Condition& cond : where) {
            const std::optional<std::uint16_t> column = EqualityColumn(schema, cond);
            if (!column.has_value() ||
                std::find(key.begin(), key.end(), *column) == key.end() ||
                std::find(named.begin(), named.end(), *column) != named.end()) {
                return NotTheKey(ByteOf(cond));
            }
            named.push_back(*column);
        }
        if (named.size() != static_cast<std::size_t>(std::distance(key.begin(), key.end()))) {
            return NotTheKey(where_byte);
        }
    }

    // ---- The keys, by the rules a write's step is keyed by ----------------
    std::vector<std::uint64_t> keys;
    if (const auto set = WriteKeySetOf(compiled); set.has_value()) {
        for (const KeySet::Item& item : set->items) keys.push_back(item.key);
    } else if (const auto key = WriteKeyOf(access, compiled); key.has_value()) {
        keys.push_back(*key);
    }
    // An id no row can have, 0 among them (an embedded key's "no row").
    std::erase_if(keys, [](std::uint64_t key) {
        return key < catalog::kFirstRowId || key > kMaxKeystoneId;
    });
    return keys;
}

}  // namespace kds::exec
