#include "kds/exec/form_sites.hpp"

#include <memory>

#include "kds/catalog/well_known.hpp"

// The header argues every rule; this file is the walks and the checks.

namespace kds::exec {

namespace {

// The largest tuple key (invariant 11: 48 bits).
constexpr std::int64_t kMaxTupleKey = (std::int64_t{1} << 48) - 1;

// Whether `value` is of `klass`: what the compile leaves as written there
// and reads nothing of (the header).
bool OfClass(const parser::HoleValue& value, FormSiteClass klass) noexcept {
    const parser::AstValue& v = value.value;
    const bool integer = v.type == parser::ValueType::kInt && !parser::IntLiteralWrapped(v);
    switch (klass) {
        case FormSiteClass::kAny: return true;
        case FormSiteClass::kTupleKey:
            return integer && v.int_val >= 1 && v.int_val <= kMaxTupleKey;
        case FormSiteClass::kInt64: return integer;
        case FormSiteClass::kString: return v.type == parser::ValueType::kStr;
        // A bare number with a point is a string to the lexer and a numeric
        // to an expression's typer, which refuses it as text.
        case FormSiteClass::kText:
            return v.type == parser::ValueType::kStr && !value.bare_numeric;
    }
    return false;
}

// Whether the compile left `in_products` as the value bound into its hole.
bool AsWritten(const parser::AstValue& in_products, const parser::AstValue& bound) noexcept {
    return in_products.type == bound.type && in_products.int_val == bound.int_val &&
           in_products.str_val == bound.str_val && in_products.raw_int_text == bound.raw_int_text;
}

}  // namespace

bool FormSitesAdmit(const std::vector<FormSite>& sites,
                    const std::vector<parser::HoleValue>& values) noexcept {
    for (const FormSite& site : sites) {
        if (site.hole >= values.size() || !OfClass(values[site.hole], site.klass)) return false;
    }
    return true;
}

void PatchFormSites(const std::vector<FormSite>& sites,
                    const std::vector<parser::HoleValue>& values) {
    for (const FormSite& site : sites) {
        const std::uint32_t at = site.at->byte_offset;
        *site.at = values[site.hole].value;
        site.at->byte_offset = at;  // the marker's byte (EA-R3)
    }
}

FormSiteFinder::FormSiteFinder(const parser::BoundStatement& bound, std::vector<FormSite>& sites)
    : bound_(bound),
      offsets_(bound.kept->hole_offsets()),
      sites_(sites),
      in_statement_(offsets_.size(), 0),
      in_products_(offsets_.size(), 0) {}

int FormSiteFinder::HoleAt(std::uint32_t byte) const noexcept {
    if (byte == 0) return -1;
    for (std::size_t h = 0; h < offsets_.size(); ++h) {
        if (offsets_[h] == byte) return static_cast<int>(h);
    }
    return -1;
}

bool FormSiteFinder::Site(parser::AstValue* at, int hole, FormSiteClass klass) {
    const auto h = static_cast<std::size_t>(hole);
    if (!AsWritten(*at, bound_.values[h].value)) return false;
    sites_.push_back({at, static_cast<std::uint32_t>(h), klass});
    ++in_products_[h];
    return true;
}

void FormSiteFinder::StatementSite(parser::AstValue* at, int hole) {
    sites_.push_back({at, static_cast<std::uint32_t>(hole), FormSiteClass::kAny});
}

bool FormSiteFinder::StatementHoles(const parser::Expr& e) {
    if (e.kind == parser::Expr::Kind::kSubquery || e.kind == parser::Expr::Kind::kAggregate ||
        e.subquery != nullptr || e.query != nullptr) {
        return false;
    }
    if (e.kind == parser::Expr::Kind::kLiteral) {
        if (const int h = HoleAt(e.literal.byte_offset); h >= 0) MetInStatement(h);
    }
    if (e.lhs != nullptr && !StatementHoles(*e.lhs)) return false;
    if (e.rhs != nullptr && !StatementHoles(*e.rhs)) return false;
    for (const auto& arg : e.args) {
        if (arg != nullptr && !StatementHoles(*arg)) return false;
    }
    return true;
}

bool FormSiteFinder::TypedSites(TypedSetExpr& n) {
    if (n.kind == parser::Expr::Kind::kSubquery) return false;
    if (n.kind == parser::Expr::Kind::kLiteral) {
        if (const int h = HoleAt(n.literal.byte_offset); h >= 0) {
            if (!n.type.concrete()) return false;
            FormSiteClass klass;
            if (n.type.type_val == catalog::kTypeValInt64) {
                klass = FormSiteClass::kInt64;
            } else if (n.type.type_val == catalog::kTypeValVarchar) {
                klass = FormSiteClass::kText;
            } else {
                return false;
            }
            if (!Site(&n.literal, h, klass)) return false;
        }
    }
    if (n.lhs != nullptr && !TypedSites(*n.lhs)) return false;
    if (n.rhs != nullptr && !TypedSites(*n.rhs)) return false;
    for (const auto& arg : n.args) {
        if (arg != nullptr && !TypedSites(*arg)) return false;
    }
    return true;
}

bool FormSiteFinder::AllCovered() const noexcept {
    for (std::size_t h = 0; h < offsets_.size(); ++h) {
        if (in_statement_[h] != 1 || in_products_[h] == 0) return false;
    }
    return true;
}

bool FormSiteFinder::BuiltOfItsClasses() const noexcept {
    for (const FormSite& site : sites_) {
        if (!OfClass(bound_.values[site.hole], site.klass)) return false;
    }
    return true;
}

std::size_t FormValueBytes(const parser::AstValue& v) noexcept {
    return v.str_val.capacity() + v.raw_int_text.capacity();
}

std::size_t TypedExpressionBytes(const TypedSetExpr& expr) {
    std::size_t bytes = sizeof(TypedSetExpr) + FormValueBytes(expr.literal) +
                        expr.args.capacity() * sizeof(std::unique_ptr<TypedSetExpr>);
    if (expr.lhs != nullptr) bytes += TypedExpressionBytes(*expr.lhs);
    if (expr.rhs != nullptr) bytes += TypedExpressionBytes(*expr.rhs);
    for (const auto& arg : expr.args) {
        if (arg != nullptr) bytes += TypedExpressionBytes(*arg);
    }
    return bytes;
}

}  // namespace kds::exec
