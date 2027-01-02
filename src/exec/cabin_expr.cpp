#include "kds/exec/cabin_expr.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <charconv>
#include <string>

#include "kds/base/uuid.hpp"
#include "kds/catalog/catalog.hpp"
#include "kds/exec/extension_catalog.hpp"
#include "kds/exec/row_codec.hpp"
#include "kds/exec/type_literals.hpp"

namespace kds::exec {
namespace {

std::string At(std::uint32_t byte_offset) {
    return " (byte " + std::to_string(byte_offset) + ")";
}

// ---- The canonical text -------------------------------------------------
//
//   term      := "$" pos | name "(" "$" pos { "," "$" pos } ")"
//   conjunct  := term " " op [ " " literal ]
//   literal   := "i" int [ "/" digits ]          a kInt, and a uint64's digits
//              | "s" len ":" bytes               a kStr, length-prefixed
//              | "d" scale ":" int               a kDecimal
//              | "w" scale ":" hi ":" lo         a kDecimalWide
//              | "u" uuid-text                   a kUuid, always 36 bytes
//              | "f" int                         a kFloat, its bits
//              | "v" months ":" micros           a kInterval
//              | "b" len ":" hex-digits          a kBytes, `len` digits
//   predicate := conjunct { " AND " conjunct }
//
// Length-prefixed strings keep a literal holding " AND " from splitting a
// conjunct, and the reader never searches - it consumes.

std::string_view OpText(parser::CompareOp op) {
    switch (op) {
        case parser::CompareOp::kEq: return "=";
        case parser::CompareOp::kNeq: return "!=";
        case parser::CompareOp::kLt: return "<";
        case parser::CompareOp::kLte: return "<=";
        case parser::CompareOp::kGt: return ">";
        case parser::CompareOp::kGte: return ">=";
        case parser::CompareOp::kIsNull: return "isnull";
        case parser::CompareOp::kIsNotNull: return "notnull";
        case parser::CompareOp::kLike: return "like";
    }
    return "?";
}

// A uint64 literal's digits, without leading zeros: the text is compared,
// and `01000` and `1000` are one value.
std::string CanonicalDigits(const std::string& raw) {
    const std::size_t first = raw.find_first_not_of('0');
    return first == std::string::npos ? std::string("0") : raw.substr(first);
}

// `masked` folds the literal to its kind, for `expr_id` (AR1 §6: literals as
// shape).
void AppendLiteral(std::string& out, const parser::AstValue& v, bool masked) {
    switch (v.type) {
        case parser::ValueType::kInt:
            out += 'i';
            if (masked) return;
            out += std::to_string(v.int_val);
            // The digits only where they are the value - a literal past int64,
            // which coercion admits on a uint64 column alone - so a literal as
            // a statement wrote it and as a Cabin stored it write one text.
            if (parser::IntLiteralWrapped(v)) out += "/" + CanonicalDigits(v.raw_int_text);
            return;
        case parser::ValueType::kStr:
            out += 's';
            if (masked) return;
            out += std::to_string(v.str_val.size()) + ":" + v.str_val;
            return;
        case parser::ValueType::kDecimal:
            out += 'd';
            if (masked) return;
            out += std::to_string(v.scale) + ":" + std::to_string(v.int_val);
            return;
        case parser::ValueType::kDecimalWide:
            out += 'w';
            if (masked) return;
            out += std::to_string(v.scale) + ":" + std::to_string(v.dec_hi) + ":" +
                   std::to_string(v.int_val);
            return;
        case parser::ValueType::kUuid:
            out += 'u';
            if (masked) return;
            out += FormatUuid(v.dec_hi, v.int_val);
            return;
        case parser::ValueType::kFloat:
            out += 'f';
            if (masked) return;
            out += std::to_string(v.int_val);
            return;
        case parser::ValueType::kInterval:
            out += 'v';
            if (masked) return;
            out += std::to_string(v.dec_hi) + ":" + std::to_string(v.int_val);
            return;
        case parser::ValueType::kBytes: {
            out += 'b';
            if (masked) return;
            const std::string digits = FormatBytes(v.str_val);
            out += std::to_string(digits.size()) + ":" + digits;
            return;
        }
        case parser::ValueType::kVector:
        case parser::ValueType::kNull:
        case parser::ValueType::kParam:
            // Refused at compile; never written.
            out += '?';
            return;
    }
}

std::string ConjunctText(const CabinConjunct& c, bool masked) {
    std::string out = CabinTermText(c.term);
    out += ' ';
    out += OpText(c.op);
    if (TakesLiteral(c.op)) {
        out += ' ';
        AppendLiteral(out, c.literal, masked);
    }
    return out;
}

std::uint64_t Fnv1a(std::string_view text) {
    std::uint64_t h = 14695981039346656037ULL;  // the FNV-1a 64-bit offset basis
    for (const char c : text) {
        h ^= static_cast<unsigned char>(c);
        h *= 1099511628211ULL;  // the FNV-1a 64-bit prime
    }
    return h;
}

// Fills `inputs`, `text` and `expr_id` from the lowered form, sorting and
// de-duplicating a predicate's conjuncts first. The one place both
// compilers end, so a stored text and a freshly compiled one cannot be
// built two ways.
void Finish(CompiledCabinExpr& f) {
    std::vector<std::uint16_t> inputs;
    std::string masked;
    if (f.shape == catalog::kCabinShapeExpression) {
        inputs = f.expr.args;
        f.text = CabinTermText(f.expr);
        masked = f.text;
    } else {
        std::vector<std::pair<std::string, CabinConjunct>> keyed;
        for (CabinConjunct& c : f.conjuncts) {
            keyed.emplace_back(CabinConjunctText(c), std::move(c));
        }
        std::sort(keyed.begin(), keyed.end(),
                  [](const auto& a, const auto& b) { return a.first < b.first; });
        keyed.erase(std::unique(keyed.begin(), keyed.end(),
                                [](const auto& a, const auto& b) { return a.first == b.first; }),
                    keyed.end());
        f.conjuncts.clear();
        f.text.clear();
        for (auto& [text, c] : keyed) {
            if (!f.text.empty()) {
                f.text += " AND ";
                masked += " AND ";
            }
            f.text += text;
            masked += ConjunctText(c, /*masked=*/true);
            inputs.insert(inputs.end(), c.term.args.begin(), c.term.args.end());
            f.conjuncts.push_back(std::move(c));
        }
    }
    std::sort(inputs.begin(), inputs.end());
    inputs.erase(std::unique(inputs.begin(), inputs.end()), inputs.end());
    f.inputs = std::move(inputs);
    f.expr_id = Fnv1a(std::to_string(f.shape) + "|" + masked);
}

// ---- Compiling from the parse --------------------------------------------

StatusOr<std::uint16_t> ResolveColumn(const catalog::Schema& schema,
                                      const parser::ColumnName& name) {
    // `Schema::FindColumn`, every column name's resolver: ignoring case, a
    // dropped column unreachable (BW-R6), two matches refused as ambiguous.
    if (!name.qualifier.empty()) {
        return Status::InvalidArgument("a cabin's columns are its relation's; '" +
                                       name.qualifier + "." + name.name + "' is qualified" +
                                       At(name.byte_offset));
    }
    auto found = schema.FindColumn(name.name, name.byte_offset);
    if (!found.ok()) return found.status();
    if (found.value() == nullptr) {
        return Status::NotFound("no column '" + name.name + "'" + At(name.byte_offset));
    }
    if (!catalog::CabinPolicyPermitsCreation(found.value()->cabin_policy)) {
        return Status::InvalidArgument("column '" + name.name + "' was declared NO CABIN" +
                                       At(name.byte_offset));
    }
    // `[quiet-wrong]` Every column a cabin's key reads comes through here, a
    // call's arguments too: keyed on a distance between two vectors, its
    // maintenance would read two spilled values a write.
    if (found.value()->type_val == catalog::kTypeValVector) {
        return VectorIsNoKey("a cabin's key", At(name.byte_offset));
    }
    return static_cast<std::uint16_t>(found.value()->pos);
}

StatusOr<CabinTerm> CompileCall(const parser::FunctionCall& call, const catalog::Schema& schema,
                                catalog::Catalog* catalog) {
    // An extension function (`ext.fn`, FP-S4) resolves as a WHERE's does; the
    // rules below (row form, immutable, arity, types) then bind it as they
    // bind a built-in.
    const FunctionEntry* fn = nullptr;
    if (call.name.find('.') != std::string::npos) {
        auto resolved = ResolveExtensionCall(catalog, call.name, At(call.byte_offset));
        if (!resolved.ok()) return resolved.status();
        fn = resolved.value();
    } else {
        fn = FindFunction(call.name);
    }
    if (fn == nullptr) {
        return Status::InvalidArgument("unknown function '" + call.name + "'" +
                                       At(call.byte_offset));
    }
    // A Cabin's key runs the entry's row form on the write path; an entry
    // with a value form alone (`UPPER`, FP-M1) has none to run, and one that may
    // refuse its row (`evaluate_or_refuse`) has no statement to refuse there.
    if (fn->evaluate == nullptr) {
        return Status::NotImplemented("function '" + std::string(fn->name) +
                                      "' cannot key a cabin: it has no row form that answers every row" +
                                      At(call.byte_offset));
    }
    // AQ-R4: `F` runs on the write path, once per row, and its value is
    // banked across statements - so it must be a function of its arguments
    // alone, forever.
    if (fn->purity != Purity::kImmutable) {
        return Status::InvalidArgument("function '" + std::string(fn->name) +
                                       "' is not immutable; a cabin's key may call only "
                                       "immutable functions" +
                                       At(call.byte_offset));
    }
    if (call.args.size() != fn->arity) {
        return Status::InvalidArgument("function '" + std::string(fn->name) + "' takes " +
                                       std::to_string(fn->arity) + " argument(s), got " +
                                       std::to_string(call.args.size()) + At(call.byte_offset));
    }
    CabinTerm term;
    term.fn = fn;
    for (const parser::ColumnName& arg : call.args) {
        auto pos = ResolveColumn(schema, arg);
        if (!pos.ok()) return pos.status();
        if (schema.columns[pos.value()].type_val != fn->arg_type_val) {
            return Status::InvalidArgument("function '" + std::string(fn->name) +
                                           "' does not take column '" + arg.name +
                                           "': it is not of the argument's type" +
                                           At(arg.byte_offset));
        }
        term.args.push_back(pos.value());
    }
    return term;
}

// A predicate's literal as the Cabin keeps it, of type `as`.
Status LowerLiteral(const catalog::SysColumnRow& as, parser::AstValue& literal) {
    if (Status s = CoerceLiteralToColumn(as, literal); !s.ok()) {
        return s.WithContext("a cabin predicate's literal" + At(literal.byte_offset));
    }
    // An integer's digit text is kept only where it is the value - a literal
    // past int64, which coercion admits on a uint64 column alone, as unsigned
    // digits - and dropped everywhere else, where `int_val` is (row_codec.hpp's
    // `ValueAsUint64`). Kept as written, `-5`'s text was stored, then refused
    // by the reader, and its relation failed every fill.
    if (literal.type == parser::ValueType::kInt) {
        literal.raw_int_text = parser::IntLiteralWrapped(literal)
                                   ? CanonicalDigits(literal.raw_int_text)
                                   : std::string();
    }
    return Status::OK();
}

StatusOr<CabinConjunct> CompileConjunct(const parser::Condition& cond,
                                        const catalog::Schema& schema,
                                        catalog::Catalog* catalog) {
    const auto not_admitted = [](std::string what, std::uint32_t at) {
        return Status::NotImplemented("a predicate cabin is a conjunction of comparisons "
                                      "of a column or an immutable call with a literal; " +
                                      what + " is not one" + At(at));
    };
    if (cond.has_subquery()) return not_admitted("a subquery", cond.col.byte_offset);

    CabinConjunct out;
    out.op = cond.op;
    std::uint32_t at = cond.col.byte_offset;
    switch (cond.kind) {
        case parser::PredicateKind::kCompareValue: {
            if (cond.rhs_kind != parser::RhsKind::kLiteral) {
                return not_admitted("a comparison of two columns", cond.rhs_col.byte_offset);
            }
            auto pos = ResolveColumn(schema, cond.col);
            if (!pos.ok()) return pos.status();
            out.term.args.push_back(pos.value());
            out.type_val = schema.columns[pos.value()].type_val;
            break;
        }
        case parser::PredicateKind::kCompareFunction: {
            if (!cond.lhs_fn.has_value() || cond.rhs_fn.has_value() || cond.rhs_expr() != nullptr ||
                cond.rhs_kind != parser::RhsKind::kLiteral) {
                const std::uint32_t where = cond.rhs_expr() != nullptr ? cond.rhs_expr()->byte_offset
                                            : cond.rhs_fn.has_value() ? cond.rhs_fn->byte_offset
                                            : cond.lhs_fn.has_value() ? cond.lhs_fn->byte_offset
                                                                      : at;
                return not_admitted("a call compared with anything but a literal", where);
            }
            at = cond.lhs_fn->byte_offset;
            auto term = CompileCall(*cond.lhs_fn, schema, catalog);
            if (!term.ok()) return term.status();
            out.term = std::move(term.value());
            out.type_val = out.term.fn->result_type_val;
            break;
        }
        case parser::PredicateKind::kBetween:
            // AQ-R6 matches conjunct for conjunct with no normalisation, so a
            // BETWEEN would match only a BETWEEN - and lowers to two bounds a
            // statement writes either way. Asked for as the two it means.
            return not_admitted("BETWEEN (write its two bounds as two conjuncts)", at);
        case parser::PredicateKind::kBoolTree:
            return not_admitted("OR or NOT", at);
        default:
            return not_admitted("a subquery", at);
    }

    if (out.op == parser::CompareOp::kLike) return not_admitted("LIKE", at);
    if (!TakesLiteral(out.op)) return out;
    if (OrdersTheUnordered(out.type_val, out.op)) {
        return HasNoOrder(out.type_val, "this comparison", At(at));
    }

    out.literal = cond.val;
    if (out.literal.type == parser::ValueType::kNull) {
        return Status::InvalidArgument(
            "a comparison with NULL holds for no row; write IS NULL" +
            At(out.literal.byte_offset));
    }
    // Coerced as the statement's own conjunct is (step_compiler.cpp's
    // `CoercePredicate`, `LowerFunctionConjunct`): through the shared
    // coercion, against the column - or, for a call, a column of its result
    // type - so the Cabin's literal and a statement's are one value.
    catalog::SysColumnRow as{};
    if (out.term.fn == nullptr) {
        as = schema.columns[out.term.args.front()];
    } else {
        as.type_val = out.type_val;
    }
    if (Status s = LowerLiteral(as, out.literal); !s.ok()) return s;
    return out;
}

// ---- Decoding the stored text --------------------------------------------

struct Reader {
    std::string_view text;
    std::size_t pos = 0;
    // Resolves a qualified key function (FP-S4); null refuses every one.
    catalog::Catalog* catalog = nullptr;
    // Set where a qualified function could not be resolved or no longer
    // meets what a Cabin's key needs: the extension's name (FP-R7).
    std::string blocked_by;
    std::string blocked_why;

    bool Eat(std::string_view s) {
        if (text.substr(pos, s.size()) != s) return false;
        pos += s.size();
        return true;
    }
    bool AtEnd() const { return pos >= text.size(); }
    template <typename T>
    bool Number(T& out) {
        const char* first = text.data() + pos;
        const char* last = text.data() + text.size();
        auto [ptr, ec] = std::from_chars(first, last, out);
        if (ec != std::errc() || ptr == first) return false;
        pos += static_cast<std::size_t>(ptr - first);
        return true;
    }
    std::string_view Until(char stop) {
        const std::size_t end = text.find(stop, pos);
        const std::size_t to = end == std::string_view::npos ? text.size() : end;
        std::string_view out = text.substr(pos, to - pos);
        pos = to;
        return out;
    }
};

bool ReadPosition(Reader& r, const catalog::Schema& schema, std::uint16_t& out) {
    if (!r.Eat("$") || !r.Number(out)) return false;
    return out < schema.columns.size() && !schema.columns[out].dropped();
}

bool ReadTerm(Reader& r, const catalog::Schema& schema, CabinTerm& out) {
    if (r.text.substr(r.pos, 1) == "$") {
        std::uint16_t pos = 0;
        if (!ReadPosition(r, schema, pos)) return false;
        out.args.push_back(pos);
        return true;
    }
    const std::string_view name = r.Until('(');
    std::string_view ext_name;
    std::string_view fn_name;
    const bool qualified = ext::SplitQualified(name, ext_name, fn_name);
    if (qualified) {
        // A stored text that names an extension the instance cannot resolve
        // is not corrupt: the Cabin is held unservable and its relation's
        // writes refused until the module returns (FP-R7, FP-Q8).
        const auto block = [&](std::string why) {
            r.blocked_by = std::string(ext_name);
            r.blocked_why = std::move(why);
            return false;
        };
        auto resolved = ResolveExtensionCall(r.catalog, name, "");
        if (!resolved.ok()) return block(resolved.status().message());
        out.fn = resolved.value();
        if (out.fn->evaluate == nullptr || out.fn->purity != Purity::kImmutable) {
            return block("function '" + std::string(name) + "' is no longer immutable");
        }
        if (!r.Eat("(")) return false;
        do {
            std::uint16_t pos = 0;
            if (!ReadPosition(r, schema, pos)) return false;
            if (schema.columns[pos].type_val != out.fn->arg_type_val) {
                return block("function '" + std::string(name) + "' takes another argument type");
            }
            out.args.push_back(pos);
        } while (r.Eat(","));
        if (!r.Eat(")")) return false;
        if (out.args.size() != out.fn->arity) {
            return block("function '" + std::string(name) + "' takes another arity");
        }
        return true;
    }
    out.fn = FindFunction(name);
    if (out.fn == nullptr || out.fn->evaluate == nullptr ||
        out.fn->purity != Purity::kImmutable || !r.Eat("(")) {
        return false;
    }
    do {
        std::uint16_t pos = 0;
        if (!ReadPosition(r, schema, pos)) return false;
        if (schema.columns[pos].type_val != out.fn->arg_type_val) return false;
        out.args.push_back(pos);
    } while (r.Eat(","));
    return r.Eat(")") && out.args.size() == out.fn->arity;
}

bool ReadLiteral(Reader& r, parser::AstValue& out) {
    if (r.Eat("i")) {
        out.type = parser::ValueType::kInt;
        if (!r.Number(out.int_val)) return false;
        if (r.Eat("/")) {
            const std::size_t first = r.pos;
            while (!r.AtEnd() && std::isdigit(static_cast<unsigned char>(r.text[r.pos]))) ++r.pos;
            out.raw_int_text = std::string(r.text.substr(first, r.pos - first));
            if (out.raw_int_text.empty()) return false;
        }
        return true;
    }
    if (r.Eat("s")) {
        out.type = parser::ValueType::kStr;
        std::size_t len = 0;
        if (!r.Number(len) || !r.Eat(":") || r.text.size() - r.pos < len) return false;
        out.str_val = std::string(r.text.substr(r.pos, len));
        r.pos += len;
        return true;
    }
    if (r.Eat("d")) {
        out.type = parser::ValueType::kDecimal;
        unsigned scale = 0;
        if (!r.Number(scale) || !r.Eat(":") || !r.Number(out.int_val)) return false;
        out.scale = static_cast<std::uint8_t>(scale);
        return true;
    }
    if (r.Eat("w")) {
        out.type = parser::ValueType::kDecimalWide;
        unsigned scale = 0;
        if (!r.Number(scale) || !r.Eat(":") || !r.Number(out.dec_hi) || !r.Eat(":") ||
            !r.Number(out.int_val)) {
            return false;
        }
        out.scale = static_cast<std::uint8_t>(scale);
        return true;
    }
    if (r.Eat("u")) {
        out.type = parser::ValueType::kUuid;
        if (!ParseUuidLiteral(r.text.substr(r.pos, kUuidTextSize), out.dec_hi, out.int_val).ok()) {
            return false;
        }
        r.pos += kUuidTextSize;
        return true;
    }
    if (r.Eat("f")) {
        out.type = parser::ValueType::kFloat;
        return r.Number(out.int_val);
    }
    if (r.Eat("v")) {
        out.type = parser::ValueType::kInterval;
        return r.Number(out.dec_hi) && r.Eat(":") && r.Number(out.int_val);
    }
    if (r.Eat("b")) {
        out.type = parser::ValueType::kBytes;
        std::size_t len = 0;
        if (!r.Number(len) || !r.Eat(":") || r.text.size() - r.pos < len) return false;
        auto bytes = ParseBytesLiteral(r.text.substr(r.pos, len));
        if (!bytes.ok()) return false;
        out.str_val = std::move(bytes.value());
        r.pos += len;
        return true;
    }
    return false;
}

bool ReadConjunct(Reader& r, const catalog::Schema& schema, CabinConjunct& out) {
    if (!ReadTerm(r, schema, out.term) || !r.Eat(" ")) return false;
    const std::string_view op = r.Until(' ');
    static constexpr parser::CompareOp kOps[] = {
        parser::CompareOp::kEq,  parser::CompareOp::kNeq, parser::CompareOp::kLt,
        parser::CompareOp::kLte, parser::CompareOp::kGt,  parser::CompareOp::kGte,
        parser::CompareOp::kIsNull, parser::CompareOp::kIsNotNull,
    };
    const auto* found = std::find_if(std::begin(kOps), std::end(kOps),
                                     [&](parser::CompareOp o) { return OpText(o) == op; });
    if (found == std::end(kOps)) return false;
    out.op = *found;
    out.type_val = out.term.fn != nullptr ? out.term.fn->result_type_val
                                          : schema.columns[out.term.args.front()].type_val;
    if (!TakesLiteral(out.op)) return true;
    return r.Eat(" ") && ReadLiteral(r, out.literal);
}

// The value as an operator would write it: the shared renderer, quoted
// where the grammar quotes it.
std::string QuoteLiteral(const parser::AstValue& v, std::uint32_t type_val) {
    const std::string text = FormatValue(type_val, v);
    // A float64 is quoted for its exponent, which no bare number has.
    const bool quoted = v.type == parser::ValueType::kStr || v.type == parser::ValueType::kUuid ||
                        v.type == parser::ValueType::kFloat ||
                        v.type == parser::ValueType::kInterval ||
                        v.type == parser::ValueType::kBytes ||
                        type_val == catalog::kTypeValDate || type_val == catalog::kTypeValTimestamp;
    return quoted ? "'" + text + "'" : text;
}

std::string RenderTerm(const CabinTerm& term, const catalog::Schema& schema) {
    const auto name = [&](std::uint16_t pos) {
        return pos < schema.columns.size() ? std::string(catalog::NameView(schema.columns[pos].name))
                                           : "$" + std::to_string(pos);
    };
    if (term.fn == nullptr) return name(term.args.front());
    std::string out;
    // A built-in is spelled as its SQL name is; an extension's, `ext.fn`, as written.
    const bool qualified = term.fn->name.find('.') != std::string_view::npos;
    for (const char c : term.fn->name) {
        out += qualified ? c : static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    }
    out += '(';
    for (std::size_t i = 0; i < term.args.size(); ++i) {
        if (i > 0) out += ", ";
        out += name(term.args[i]);
    }
    return out + ')';
}

}  // namespace

bool TakesLiteral(parser::CompareOp op) {
    return op != parser::CompareOp::kIsNull && op != parser::CompareOp::kIsNotNull;
}

parser::AstValue PredicateKey() {
    parser::AstValue v;
    v.type = parser::ValueType::kInt;
    v.int_val = 1;
    return v;
}

std::string CabinTermText(const CabinTerm& term) {
    if (term.fn == nullptr) return "$" + std::to_string(term.args.front());
    std::string out(term.fn->name);
    out += '(';
    for (std::size_t i = 0; i < term.args.size(); ++i) {
        if (i > 0) out += ',';
        out += "$" + std::to_string(term.args[i]);
    }
    return out + ')';
}

std::string CabinConjunctText(const CabinConjunct& conjunct) {
    return ConjunctText(conjunct, /*masked=*/false);
}

StatusOr<CompiledCabinExpr> CompileCabinExpr(const parser::CabinStmt& stmt,
                                             const catalog::Schema& schema,
                                             catalog::Catalog* catalog) {
    CompiledCabinExpr f;
    f.shape = stmt.shape;
    if (stmt.shape == catalog::kCabinShapeExpression) {
        auto term = CompileCall(*stmt.expr, schema, catalog);
        if (!term.ok()) return term.status();
        f.expr = std::move(term.value());
    } else if (stmt.shape == catalog::kCabinShapePredicate) {
        for (const parser::Condition& cond : stmt.predicate) {
            auto c = CompileConjunct(cond, schema, catalog);
            if (!c.ok()) return c.status();
            f.conjuncts.push_back(std::move(c.value()));
        }
    } else {
        return Status::Corruption("a column cabin has no compiled key function");
    }
    Finish(f);

    // The tuple key's Cabin is the clustered tree (cabin.md §2), and a key
    // function of the tuple key alone is a function of what the tree already
    // keys on.
    if (f.inputs.size() == 1 && f.inputs.front() == 0) {
        return Status::InvalidArgument(
            "a cabin's key reads only the tuple key, which the clustered tree already keys on" +
            At(stmt.expr_byte_offset));
    }
    // A key no column feeds is one value for every row: no Cabin at all.
    if (f.inputs.empty()) {
        return Status::InvalidArgument("a cabin's key reads no column" +
                                       At(stmt.expr_byte_offset));
    }
    return f;
}

namespace {

bool IsQualified(const parser::FunctionCall& call) {
    return call.name.find('.') != std::string::npos;
}

// `CabinTermText` of a qualified call that is not resolved: lower-cased, over
// the columns' positions. Nullopt where a column does not resolve.
std::optional<std::string> UnresolvedCallText(const parser::FunctionCall& call,
                                              const catalog::Schema& schema) {
    std::string out;
    for (const char c : call.name) {
        out += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    out += '(';
    for (std::size_t i = 0; i < call.args.size(); ++i) {
        auto pos = ResolveColumn(schema, call.args[i]);
        if (!pos.ok()) return std::nullopt;
        if (i > 0) out += ',';
        out += "$" + std::to_string(pos.value());
    }
    return out + ')';
}

// Every text `cond` could have been stored as. One where its term resolves;
// for a qualified call compared with a literal, one a type the function's
// result may have been, since the literal was stored in that type's form.
std::vector<std::string> ConjunctTextsUnresolved(const parser::Condition& cond,
                                                 const catalog::Schema& schema) {
    std::vector<std::string> out;
    if (!cond.lhs_fn.has_value() || !IsQualified(*cond.lhs_fn)) {
        auto c = CompileConjunct(cond, schema, /*catalog=*/nullptr);
        if (c.ok()) out.push_back(CabinConjunctText(c.value()));
        return out;
    }
    if (cond.has_subquery() || cond.rhs_fn.has_value() || cond.rhs_expr() != nullptr ||
        cond.kind != parser::PredicateKind::kCompareFunction ||
        cond.rhs_kind != parser::RhsKind::kLiteral) {
        return out;
    }
    const std::optional<std::string> term = UnresolvedCallText(*cond.lhs_fn, schema);
    if (!term.has_value()) return out;
    const std::string head = *term + ' ' + std::string(OpText(cond.op));
    if (!TakesLiteral(cond.op)) {
        out.push_back(head);
        return out;
    }
    for (std::uint32_t type = catalog::kTypeValInt8; type <= catalog::kTypeValVector; ++type) {
        catalog::SysColumnRow as{};
        as.type_val = type;
        parser::AstValue literal = cond.val;
        if (!LowerLiteral(as, literal).ok()) continue;
        std::string text = head + ' ';
        AppendLiteral(text, literal, /*masked=*/false);
        if (std::find(out.begin(), out.end(), text) == out.end()) out.push_back(std::move(text));
    }
    return out;
}

// A stored predicate's conjuncts, each its own text, no function resolved;
// empty for a text that is not one.
std::vector<std::string_view> StoredConjuncts(std::string_view text) {
    std::vector<std::string_view> out;
    Reader r{text, 0, nullptr, {}, {}};
    do {
        const std::size_t begin = r.pos;
        r.Until(' ');  // the term, which holds no space
        if (!r.Eat(" ")) return {};
        const std::string_view op = r.Until(' ');
        if (op != OpText(parser::CompareOp::kIsNull) &&
            op != OpText(parser::CompareOp::kIsNotNull)) {
            parser::AstValue literal;
            if (!r.Eat(" ") || !ReadLiteral(r, literal)) return {};
        }
        out.push_back(text.substr(begin, r.pos - begin));
    } while (r.Eat(" AND "));
    return r.AtEnd() ? out : std::vector<std::string_view>{};
}

}  // namespace

bool NamesExtensionFunction(const parser::CabinStmt& stmt) {
    if (stmt.expr.has_value()) return IsQualified(*stmt.expr);
    return std::any_of(stmt.predicate.begin(), stmt.predicate.end(), [](const auto& cond) {
        return cond.lhs_fn.has_value() && IsQualified(*cond.lhs_fn);
    });
}

bool StoredKeyIs(const parser::CabinStmt& stmt, const catalog::Schema& schema,
                 std::string_view stored) {
    if (stmt.shape == catalog::kCabinShapeExpression) {
        return stmt.expr.has_value() && UnresolvedCallText(*stmt.expr, schema) == stored;
    }
    // The stored conjuncts are sorted and each once; the statement's are as
    // written. One set where each names one of the other.
    const std::vector<std::string_view> conjuncts = StoredConjuncts(stored);
    std::vector<bool> named(conjuncts.size(), false);
    for (const parser::Condition& cond : stmt.predicate) {
        bool any = false;
        for (const std::string& text : ConjunctTextsUnresolved(cond, schema)) {
            const auto at = std::find(conjuncts.begin(), conjuncts.end(), text);
            if (at == conjuncts.end()) continue;
            named[static_cast<std::size_t>(at - conjuncts.begin())] = true;
            any = true;
        }
        if (!any) return false;
    }
    return !conjuncts.empty() && std::find(named.begin(), named.end(), false) == named.end();
}

StatusOr<CompiledCabinExpr> DecodeCabinExpr(std::uint8_t shape, std::string_view text,
                                             const catalog::Schema& schema,
                                             catalog::Catalog* catalog, std::string* blocked_by) {
    CompiledCabinExpr f;
    f.shape = shape;
    Reader r{text, 0, catalog};
    bool ok = false;
    if (shape == catalog::kCabinShapeExpression) {
        ok = ReadTerm(r, schema, f.expr) && f.expr.fn != nullptr && r.AtEnd();
    } else if (shape == catalog::kCabinShapePredicate) {
        do {
            CabinConjunct c;
            ok = ReadConjunct(r, schema, c);
            if (ok) f.conjuncts.push_back(std::move(c));
        } while (ok && r.Eat(" AND "));
        ok = ok && r.AtEnd();
    }
    if (!ok && !r.blocked_by.empty()) {
        if (blocked_by != nullptr) *blocked_by = r.blocked_by;
        return Status::Unsupported("sys.cabin_exprs: a key function of extension '" +
                                   r.blocked_by + "' cannot be resolved: " + r.blocked_why);
    }
    if (!ok) {
        return Status::Corruption("sys.cabin_exprs: a key function this build cannot read: '" +
                                  std::string(text) + "'");
    }
    Finish(f);
    // What was stored is what this build would write, or the stored identity
    // and the compared one are two strings.
    if (f.text != text) {
        return Status::Corruption("sys.cabin_exprs: a key function not in canonical form: '" +
                                  std::string(text) + "'");
    }
    return f;
}

std::string RenderCabinExpr(const CompiledCabinExpr& f, const catalog::Schema& schema) {
    if (f.shape == catalog::kCabinShapeExpression) return RenderTerm(f.expr, schema);
    std::string out;
    for (const CabinConjunct& c : f.conjuncts) {
        if (!out.empty()) out += " AND ";
        out += RenderTerm(c.term, schema);
        switch (c.op) {
            case parser::CompareOp::kIsNull: out += " IS NULL"; continue;
            case parser::CompareOp::kIsNotNull: out += " IS NOT NULL"; continue;
            default: break;
        }
        out += ' ';
        out += OpText(c.op);
        out += ' ';
        out += QuoteLiteral(c.literal, c.type_val);
    }
    return out;
}

namespace {

// `term`'s value on `row`: the column's, or the call's - NULL when any
// argument is, before the call (functions.hpp's contract).
parser::AstValue TermValue(const CabinTerm& term, std::span<const parser::AstValue> row) {
    if (term.fn == nullptr) return row[term.args.front()];
    std::array<const parser::AstValue*, kMaxFunctionArgs> args{};
    for (std::size_t i = 0; i < term.args.size(); ++i) {
        const parser::AstValue& v = row[term.args[i]];
        if (v.type == parser::ValueType::kNull) return parser::AstValue{};
        args[i] = &v;
    }
    // An immutable call reads no statement constant, so the default context
    // is the one every row gets.
    return term.fn->evaluate(std::span<const parser::AstValue* const>(args.data(), term.args.size()),
                             StatementContext{});
}

}  // namespace

std::optional<parser::AstValue> CabinKeyOf(const CompiledCabinExpr& f,
                                           std::span<const parser::AstValue> row) {
    if (f.shape == catalog::kCabinShapeExpression) {
        parser::AstValue v = TermValue(f.expr, row);
        if (v.type == parser::ValueType::kNull) return std::nullopt;
        return v;
    }
    for (const CabinConjunct& c : f.conjuncts) {
        const parser::AstValue v = TermValue(c.term, row);
        if (!CompareValues(c.type_val, v, c.literal, c.op)) return std::nullopt;
    }
    return PredicateKey();
}

}  // namespace kds::exec
