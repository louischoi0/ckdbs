#include <cctype>
#include "kds/parser/ast.hpp"

namespace kds::parser {

const ColumnName* AbsorbedView::Column(std::string_view name) const {
    for (const auto& [view_name, target] : columns) {
        if (view_name.size() != name.size()) continue;
        bool same = true;
        for (std::size_t i = 0; i < name.size() && same; ++i) {
            same = std::tolower(static_cast<unsigned char>(view_name[i])) ==
                   std::tolower(static_cast<unsigned char>(name[i]));
        }
        if (same) return &target;
    }
    return nullptr;
}

std::string_view AggFuncText(AggFunc func) noexcept {
    switch (func) {
        case AggFunc::kCount: return "count";
        case AggFunc::kSum: return "sum";
        case AggFunc::kMin: return "min";
        case AggFunc::kMax: return "max";
        case AggFunc::kAvg: return "avg";
    }
    return "?";
}

const char* CompareOpName(CompareOp op) {
    switch (op) {
        case CompareOp::kEq: return "=";
        case CompareOp::kNeq: return "!=";
        case CompareOp::kLt: return "<";
        case CompareOp::kLte: return "<=";
        case CompareOp::kGt: return ">";
        case CompareOp::kGte: return ">=";
        case CompareOp::kIsNull: return "IS NULL";
        case CompareOp::kIsNotNull: return "IS NOT NULL";
        case CompareOp::kLike: return "LIKE";
    }
    return "?";
}

}  // namespace kds::parser
