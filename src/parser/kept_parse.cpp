#include "kds/parser/kept_parse.hpp"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <utility>
#include <variant>

#include "kds/exec/type_literals.hpp"
#include "kds/parser/parser.hpp"

// The header argues every rule; this file is the walk and the checks.

namespace kds::parser {

namespace {

// Whether a substituted literal against `c` could lex into another token
// than the literal and its neighbour: the header's delimiting rule.
bool Fuses(char c) noexcept {
    return std::isalnum(static_cast<unsigned char>(c)) || c == '_' || c == '.' || c == '\'' ||
           c == '-' || c == '$' || c == '?';
}

// Every `?` in `sql` delimited. The lexer's own scan decides what a `?` is
// (`ArgumentsOf`'s `kUnbound`, which a `$name` also gives and the grammar
// refuses before this is asked); only the bytes around each are read here.
// A `?` right after the word `CASE` is not kept either: the grammar reads
// `CASE -5 WHEN` as the column `case` minus 5 (`case_is_a_column`, a signed
// literal after it), and `CASE ? WHEN` as a simple CASE, so a negative bind
// would answer what its text refuses.
bool IsCaseWord(const Token& tok) noexcept {
    if (tok.type != TokenType::kIdent || tok.text.size() != 4) return false;
    for (std::size_t i = 0; i < 4; ++i) {
        if ((tok.text[i] | 0x20) != "case"[i]) return false;
    }
    return true;
}

bool HolesDelimited(std::string_view sql) {
    Lexer lexer(sql);
    Token prev;
    for (Token tok = lexer.Next(); tok.type != TokenType::kEof && tok.type != TokenType::kError;
         prev = tok, tok = lexer.Next()) {
        if (tok.type != TokenType::kParam) continue;
        if (IsCaseWord(prev)) return false;
        const std::size_t at = tok.byte_offset;
        if (at > 0 && Fuses(sql[at - 1])) return false;
        if (at + 1 < sql.size() && Fuses(sql[at + 1])) return false;
    }
    return true;
}

// The count a `LIMIT`'s or an `OFFSET`'s value spells - `ParsePaginationCount`'s
// answer for its token, from the digits - or nullopt where that refuses it.
std::optional<std::uint64_t> CountOf(const HoleValue& v) {
    const std::string& digits = v.value.raw_int_text;
    if (v.value.type != ValueType::kInt || digits.empty()) return std::nullopt;
    std::uint64_t count = 0;
    const char* const end = digits.data() + digits.size();
    const auto read = std::from_chars(digits.data(), end, count);
    if (read.ec != std::errc() || read.ptr != end) return std::nullopt;
    return count;
}

// The walk over every value position `kept_parse.hpp` names. With `values`
// null it fills nothing and only marks what it reaches; with values it fills
// each hole of the statement it is handed, which is the caller's copy - every
// node shared with the kept parse is copied before it is written.
class HoleWalk {
public:
    HoleWalk(const std::vector<HoleValue>* values, std::uint32_t holes,
             std::vector<std::uint32_t>* offsets = nullptr, bool leave_set_expressions = false,
             std::vector<std::pair<AstValue*, std::uint32_t>>* filled_at = nullptr)
        : values_(values),
          offsets_(offsets),
          leave_set_expressions_(leave_set_expressions),
          filled_at_(filled_at),
          reached_(holes, false) {}

    bool all_reached() const {
        for (const bool r : reached_) {
            if (!r) return false;
        }
        return true;
    }

    void Walk(parser::Statement& stmt) {
        std::visit([this](auto& s) { Body(s); }, stmt);
    }

private:
    template <typename T>
    void Body(T&) {}  // a statement `KeptParse::Of` does not keep

    void Body(SelectStmt& s) { Select(s); }
    void Body(InsertStmt& s) {
        for (auto& row : s.rows) {
            for (AstValue& v : row) Value(v);
        }
        for (InsertStmt::ValueExpr& ve : s.value_exprs) FillExpr(ve.expr);
        for (Assignment& a : s.conflict_assignments) Assign(a);
    }
    void Body(UpdateStmt& s) {
        for (Assignment& a : s.assignments) {
            if (leave_set_expressions_) {
                Value(a.val);
            } else {
                Assign(a);
            }
        }
        Where(s.where);
    }
    void Body(DeleteStmt& s) { Where(s.where); }

    void Select(SelectStmt& s) {
        Where(s.where);
        for (HavingCondition& h : s.having) Value(h.val);
        if (const HoleValue* v = TakeCount(s.limit_hole); v != nullptr) s.limit = CountOf(*v);
        if (const HoleValue* v = TakeCount(s.offset_hole); v != nullptr) s.offset = *CountOf(*v);
    }

    const HoleValue* TakeCount(const std::optional<CountHole>& hole) {
        return hole.has_value() ? Take(hole->ordinal, hole->byte_offset) : nullptr;
    }

    void Where(std::vector<Condition>& where) {
        for (Condition& c : where) Cond(c);
    }

    void Cond(Condition& c) {
        Value(c.val);
        Value(c.val_high);
        // The probe walk's alone: `ArithmeticLift` leaves no `val_expr`.
        FillExpr(c.val_expr);
        FillExpr(c.kind_expr);
        if (c.subquery != nullptr) {
            auto copy = std::make_shared<SelectStmt>(*c.subquery);
            const std::uint32_t before = filled_;
            Select(*copy);
            if (filled_ != before) c.subquery = std::move(copy);
        }
        if (c.tree != nullptr) {
            auto copy = std::make_shared<BoolExpr>(*c.tree);
            const std::uint32_t before = filled_;
            Tree(*copy);
            if (filled_ != before) c.tree = std::move(copy);
        }
    }

    void Tree(BoolExpr& t) {
        Cond(t.leaf);
        for (BoolExpr& child : t.children) Tree(child);
    }

    void Assign(Assignment& a) {
        Value(a.val);
        FillExpr(a.expr);
    }

    void FillExpr(std::shared_ptr<const parser::Expr>& e) {
        if (e == nullptr) return;
        if (auto filled = FilledCopyOf(*e); filled != nullptr) e = std::move(filled);
    }

    // A copy of `e` with the holes beneath it filled, or null where it has
    // none: an unchanged node costs no reference count. A scalar subquery's
    // and a query-grammar node's holes are not reached (the header): both are
    // read again from their text.
    std::shared_ptr<const parser::Expr> FilledCopyOf(const parser::Expr& e) {
        std::shared_ptr<parser::Expr> copy;
        auto edit = [&]() -> parser::Expr& {
            if (copy == nullptr) copy = std::make_shared<parser::Expr>(e);
            return *copy;
        };
        if (e.kind == parser::Expr::Kind::kLiteral && e.literal.type == ValueType::kParam) {
            if (const HoleValue* v = Take(e.literal); v != nullptr) {
                parser::Expr& out = edit();
                const std::uint32_t at = out.literal.byte_offset;
                out.literal = v->value;
                out.literal.byte_offset = at;
                out.bare_numeric = v->bare_numeric;
            }
        }
        const auto child = [&](const std::shared_ptr<const parser::Expr>& c) {
            return c != nullptr ? FilledCopyOf(*c) : nullptr;
        };
        if (auto lhs = child(e.lhs); lhs != nullptr) edit().lhs = std::move(lhs);
        if (auto rhs = child(e.rhs); rhs != nullptr) edit().rhs = std::move(rhs);
        for (std::size_t i = 0; i < e.args.size(); ++i) {
            if (auto arg = child(e.args[i]); arg != nullptr) edit().args[i] = std::move(arg);
        }
        return copy;
    }

    void Value(AstValue& v) {
        if (v.type != ValueType::kParam) return;
        if (Take(v) == nullptr) return;
        if (filled_at_ != nullptr) {
            filled_at_->emplace_back(&v, static_cast<std::uint32_t>(v.int_val));
        }
        v = ValueOfHole(v, *values_);
    }

    // Marks the hole reached and answers its value, or null when probing.
    const HoleValue* Take(const AstValue& hole) {
        return Take(static_cast<std::size_t>(hole.int_val), hole.byte_offset);
    }
    const HoleValue* Take(std::size_t index, std::uint32_t byte_offset) {
        if (index >= reached_.size()) return nullptr;
        reached_[index] = true;
        if (offsets_ != nullptr) (*offsets_)[index] = byte_offset;
        if (values_ == nullptr) return nullptr;
        ++filled_;
        return &(*values_)[index];
    }

    const std::vector<HoleValue>* values_;
    std::vector<std::uint32_t>* offsets_;  // the probe walk's, else null
    const bool leave_set_expressions_;     // `MaterializeWrite`'s
    std::vector<std::pair<AstValue*, std::uint32_t>>* const filled_at_;  // `FillUpdate`'s
    std::vector<bool> reached_;
    std::uint32_t filled_ = 0;
};

// Marks each hole that is a whole value a write gives a column
// (`KeptParse::TakesBytes`).
void MarkWholeValues(const Statement& stmt, std::vector<bool>* out) {
    const auto mark = [&](const AstValue& v) {
        if (v.type == ValueType::kParam) (*out)[static_cast<std::size_t>(v.int_val)] = true;
    };
    if (const auto* insert = std::get_if<InsertStmt>(&stmt)) {
        if (insert->on_conflict_do_update) return;
        for (const auto& row : insert->rows) std::ranges::for_each(row, mark);
    } else if (const auto* update = std::get_if<UpdateStmt>(&stmt)) {
        for (const Assignment& a : update->assignments) {
            if (a.expr == nullptr) mark(a.val);
        }
    }
}

// Moves each compared value's arithmetic (`Condition::val_expr`, a BETWEEN's
// `kind_expr`) out of a fresh parse, in the order a fold of it would meet a
// refusal, and leaves a hole at its operator's byte in its place.
class ArithmeticLift {
public:
    ArithmeticLift(std::uint32_t holes, std::vector<std::shared_ptr<const Expr>>* out)
        : holes_(holes), out_(*out) {}

    void Where(std::vector<Condition>& where) {
        for (Condition& c : where) Cond(c);
    }

private:
    void Lift(std::shared_ptr<const Expr>& expr, AstValue& into) {
        if (expr == nullptr) return;
        into = AstValue{};
        into.type = ValueType::kParam;
        into.str_val = "?";
        into.int_val = holes_ + static_cast<std::int64_t>(out_.size());
        into.byte_offset = expr->op_byte_offset;
        out_.push_back(std::move(expr));
    }
    void Cond(Condition& c) {
        Lift(c.val_expr, c.val);
        if (c.kind == PredicateKind::kBetween) Lift(c.kind_expr, c.val_high);
        if (c.subquery != nullptr) {
            auto copy = std::make_shared<SelectStmt>(*c.subquery);
            Where(copy->where);
            c.subquery = std::move(copy);
        }
        if (c.tree != nullptr) {
            auto copy = std::make_shared<BoolExpr>(*c.tree);
            Tree(*copy);
            c.tree = std::move(copy);
        }
    }
    void Tree(BoolExpr& t) {
        Cond(t.leaf);
        for (BoolExpr& child : t.children) Tree(child);
    }

    const std::uint32_t holes_;
    std::vector<std::shared_ptr<const Expr>>& out_;
};

}  // namespace

StatusOr<HoleValue> HoleValueOfLiteral(std::string_view literal) {
    // Read by the lexer itself, and taken as `ParseValue` takes the token.
    Lexer lexer(literal);
    const Token tok = lexer.Next();
    if (lexer.Next().type != TokenType::kEof ||
        (tok.type != TokenType::kIntLit && tok.type != TokenType::kNumLit &&
         tok.type != TokenType::kStrLit)) {
        return Status::InvalidArgument("not one value literal: '" + std::string(literal) + "'");
    }
    HoleValue out;
    if (tok.type == TokenType::kIntLit) {
        out.value.type = ValueType::kInt;
        out.value.int_val = tok.int_val;
        out.value.raw_int_text = std::string(tok.text);
    } else {
        out.value.type = ValueType::kStr;
        out.value.str_val = std::string(tok.text);
        out.bare_numeric = tok.type == TokenType::kNumLit;
    }
    return out;
}

HoleValue HoleValueOfInteger(std::int64_t value, std::string digits) {
    HoleValue out;
    out.value.type = ValueType::kInt;
    out.value.int_val = value;
    out.value.raw_int_text = std::move(digits);
    return out;
}

HoleValue HoleValueOfString(std::string value) {
    HoleValue out;
    out.value.type = ValueType::kStr;
    out.value.str_val = std::move(value);
    return out;
}

AstValue ValueOfHole(const AstValue& hole, const std::vector<HoleValue>& values) {
    AstValue out = values[static_cast<std::size_t>(hole.int_val)].value;
    out.byte_offset = hole.byte_offset;
    return out;
}

std::optional<KeptParse> KeptParse::Of(std::string_view sql) {
    if (sql.size() > kMaxText || !HolesDelimited(sql)) return std::nullopt;
    Parser parser(sql);
    parser.AdmitHoles();
    auto parsed = parser.Parse();
    if (!parsed.ok()) return std::nullopt;
    const Statement& stmt = parsed.value();
    if (!std::holds_alternative<SelectStmt>(stmt) && !std::holds_alternative<InsertStmt>(stmt) &&
        !std::holds_alternative<UpdateStmt>(stmt) && !std::holds_alternative<DeleteStmt>(stmt)) {
        return std::nullopt;
    }
    const auto fingerprint = parser.fingerprint();
    if (!fingerprint.has_value() || fingerprint->param_count != parser.holes_read()) {
        return std::nullopt;  // a `?` some production read other than as a value
    }

    KeptParse kept;
    kept.statement_ = std::move(parsed.value());
    kept.holes_ = parser.holes_read();
    kept.fingerprint_ = *fingerprint;
    for (const StatementArgument& arg : ArgumentsOf(sql)) {
        kept.arguments_.emplace_back(arg.kind, std::string(arg.text));
    }
    // The probe walk: every hole reached, and each one's byte recorded.
    kept.hole_offsets_.assign(kept.holes_, 0);
    HoleWalk probe(nullptr, kept.holes_, &kept.hole_offsets_);
    probe.Walk(kept.statement_);
    if (!probe.all_reached()) return std::nullopt;
    // A compared value's arithmetic becomes a value `Bind` computes, and a
    // second probe records where each value then stands.
    ArithmeticLift lift(kept.holes_, &kept.computed_);
    std::visit(
        [&](auto& s) {
            if constexpr (requires { s.where; }) lift.Where(s.where);
        },
        kept.statement_);
    kept.value_offsets_.assign(kept.holes_ + kept.computed_.size(), 0);
    HoleWalk standing(nullptr, kept.values(), &kept.value_offsets_);
    standing.Walk(kept.statement_);
    kept.takes_ = parser.hole_takes();
    kept.takes_bytes_.assign(kept.holes_, false);
    MarkWholeValues(kept.statement_, &kept.takes_bytes_);
    return kept;
}

bool KeptParse::Fill(Statement& stmt, const std::vector<HoleValue>* values,
                     bool leave_set_expressions) const {
    HoleWalk walk(values, this->values(), nullptr, leave_set_expressions);
    walk.Walk(stmt);
    return walk.all_reached();
}

StatusOr<std::shared_ptr<const BoundStatement>> Bind(std::shared_ptr<const KeptParse> kept,
                                                     std::vector<HoleValue> values,
                                                     std::string text) {
    if (values.size() != kept->holes_) {
        return Status::InvalidArgument(std::to_string(values.size()) +
                                       " values were bound to a statement with " +
                                       std::to_string(kept->holes_) + " '?' placeholders");
    }
    // A count's and a pattern's hole takes what the grammar takes there.
    for (std::size_t i = 0; i < values.size(); ++i) {
        const HoleValue& v = values[i];
        const Parser::HoleTakes takes = kept->takes_[i];
        if ((takes == Parser::HoleTakes::kCount && !CountOf(v).has_value()) ||
            (takes == Parser::HoleTakes::kPattern &&
             (v.value.type != ValueType::kStr || v.bare_numeric))) {
            return Status::InvalidArgument(
                std::string(takes == Parser::HoleTakes::kCount
                                ? "LIMIT and OFFSET take a non-negative integer"
                                : "LIKE takes a string literal pattern") +
                " (byte " + std::to_string(kept->hole_offsets_[i]) + ")");
        }
    }
    // Built in place and never moved: `arguments()` views `values`.
    auto bound = std::make_shared<BoundStatement>(BoundStatement::Key{});
    bound->text = std::move(text);
    // **A compared value's arithmetic is computed here, once**
    // (TMPL-AA-001-S3), and is a bound value from here on - what `Parse()` of
    // the substituted text answers, which folds at the parse (EA-R1). A
    // fold's refusal is the bind's, as it is that text's parse's.
    values.reserve(kept->values());
    for (const std::shared_ptr<const Expr>& expr : kept->computed_) {
        auto value = FoldValueArithmetic(*expr, &values);
        if (!value.ok()) return value.status();
        values.push_back({std::move(value.value()), false});
    }
    bound->values = std::move(values);
    bound->kept = std::move(kept);
    return std::shared_ptr<const BoundStatement>(std::move(bound));
}

const std::vector<StatementArgument>& BoundStatement::arguments() const {
    if (arguments_.size() == kept->arguments_.size()) return arguments_;
    arguments_.reserve(kept->arguments_.size());
    std::size_t next = 0;
    for (const auto& [kind, text] : kept->arguments_) {
        if (kind == StatementArgument::Kind::kUnbound && next < values.size()) {
            // The token the literal lexes to: an integer's digits, a string's
            // or a numeric's text (`ArgumentsOf`'s kinds).
            const AstValue& v = values[next++].value;
            if (v.type == ValueType::kInt) {
                arguments_.push_back({StatementArgument::Kind::kInt, v.raw_int_text});
            } else if (v.type == ValueType::kVector) {
                arguments_.push_back({StatementArgument::Kind::kStr,
                                      vector_texts_.emplace_back(exec::FormatVector(v.str_val))});
            } else {
                arguments_.push_back({StatementArgument::Kind::kStr, v.str_val});
            }
        } else {
            arguments_.push_back({kind, text});
        }
    }
    return arguments_;
}

Fingerprint BoundStatement::fingerprint() const {
    Fingerprint out = kept->fingerprint_;
    out.arg_hash = ArgumentHashOf(arguments(), out.list_arg_hash);
    out.literal_count += out.param_count;
    out.param_count = 0;
    return out;
}

Statement BoundStatement::Materialize() const {
    Statement stmt = kept->statement_;
    // Every hole was reached when the parse was kept, and the walk is the
    // same walk, so this fill cannot miss one.
    (void)kept->Fill(stmt, &values);
    return stmt;
}

Statement BoundStatement::MaterializeWrite() const {
    Statement stmt = kept->statement_;
    (void)kept->Fill(stmt, &values, /*leave_set_expressions=*/true);
    if (auto* update = std::get_if<UpdateStmt>(&stmt)) update->expr_holes = &values;
    return stmt;
}

const UpdateStmt* BoundStatement::FillUpdate(FilledUpdate& into) const {
    if (into.stmt.has_value()) {
        for (const auto& [value, hole] : into.holes) {
            const std::uint32_t at = value->byte_offset;
            *value = values[hole].value;
            value->byte_offset = at;
        }
    } else {
        const auto* written = std::get_if<UpdateStmt>(&kept->statement_);
        if (written == nullptr) return nullptr;
        for (const Condition& c : written->where) {
            // `[quiet-wrong]` Nor one whose value is an expression: `holes`
            // names values, and a tree's would keep the first bind's.
            if (c.tree != nullptr || c.subquery != nullptr || c.rhs_expr() != nullptr) {
                return nullptr;
            }
        }
        into.stmt.emplace(kept->statement_);
        HoleWalk walk(&values, kept->values(), nullptr, /*leave_set_expressions=*/true,
                      &into.holes);
        walk.Walk(*into.stmt);
    }
    UpdateStmt& update = std::get<UpdateStmt>(*into.stmt);
    update.expr_holes = &values;
    return &update;
}

}  // namespace kds::parser
