#include "kds/exec/template_catalog.hpp"

#include <algorithm>
#include <cctype>


#include "kds/exec/declaration_relation.hpp"
#include "kds/ext/registry.hpp"
#include "kds/parser/lexer.hpp"
#include "kds/parser/plan_clause.hpp"

namespace kds::exec {

namespace {

using ext::IEquals;
using parser::Token;
using parser::TokenType;

constexpr std::string_view kKind = "template";

std::string At(std::uint32_t byte) { return " (byte " + std::to_string(byte) + ")"; }

std::uint32_t EndOf(const Token& tok) { return tok.byte_offset + tok.length; }

// A word a token may be compared with: an identifier or a reserved word.
bool IsWord(const Token& tok, std::string_view word) {
    return (tok.type == TokenType::kIdent || tok.type == TokenType::kKeyword) &&
           IEquals(tok.text, word);
}

// The class of a parameter's type, by its name; nullopt for a name no
// parameter takes.
std::optional<TemplateValueClass> ValueClassOf(std::string_view type_name) {
    for (std::string_view integer : {"int8", "int16", "int32", "int64"}) {
        if (IEquals(type_name, integer)) return TemplateValueClass::kInteger;
    }
    if (IEquals(type_name, "decimal") || IEquals(type_name, "decimal128")) {
        return TemplateValueClass::kDecimal;
    }
    if (IEquals(type_name, "float64")) return TemplateValueClass::kFloat;
    for (std::string_view text : {"char", "varchar", "date", "timestamp", "uuid", "interval",
                                  "bytea", "vector"}) {
        if (IEquals(type_name, text)) return TemplateValueClass::kString;
    }
    if (IEquals(type_name, "bool")) return TemplateValueClass::kBool;
    return std::nullopt;
}

// The kind of a body statement by its first word, or the refusal.
StatusOr<TemplateStatementKind> KindOf(const Token& first) {
    if (IsWord(first, "INSERT")) return TemplateStatementKind::kInsert;
    if (IsWord(first, "UPDATE")) return TemplateStatementKind::kUpdate;
    if (IsWord(first, "DELETE")) return TemplateStatementKind::kDelete;
    if (IsWord(first, "SELECT")) return TemplateStatementKind::kSelect;
    // CN-11 §3: a body is DML and `SELECT`s in a straight line, one
    // transaction the call begins and ends.
    for (std::string_view refused :
         {"BEGIN", "START", "COMMIT", "ROLLBACK", "ABORT", "SAVEPOINT", "RELEASE", "SET", "USE",
          "RESET", "CREATE", "DROP", "ALTER", "REINDEX", "PURGE", "CALL"}) {
        if (IsWord(first, refused)) {
            return Status::Unsupported(
                std::string(first.text) +
                " is not admitted in a template's body: a body is INSERT, UPDATE, DELETE and "
                "SELECT statements, one transaction the call begins and commits" +
                At(first.byte_offset));
        }
    }
    if (IsWord(first, "CHECK")) return TemplateStatementKind::kCheck;
    if (IsWord(first, "WITH")) {
        return Status::NotImplemented("a WITH statement in a template's body is not built" +
                                      At(first.byte_offset));
    }
    return Status::InvalidArgument(
        "a template's body statement is an INSERT, an UPDATE, a DELETE, a SELECT or a CHECK" +
        At(first.byte_offset));
}

// The head line's first word (`template_catalog.hpp`). A `CREATE TEMPLATE`
// statement begins with `CREATE`, so no stored source begins with it.
constexpr std::string_view kHeadMark = "v1 oids=";
constexpr std::string_view kHeadMark2 = "v2 oids=";
constexpr std::string_view kHeadUnbound = " unbound=";
constexpr std::string_view kHeadRevision = " rev=";
constexpr std::string_view kHeadPlans = " plans=";
constexpr std::string_view kHeadIndexes = " indexes=";

// The head as GB-S3 writes it: its line, then a line a stored plan.
std::string HeadLine(const TemplateBinding& binding) {
    std::string head(kHeadMark2);
    for (std::size_t i = 0; i < binding.oids.size(); ++i) {
        if (i != 0) head += ',';
        head += std::to_string(binding.oids[i]);
    }
    head += kHeadUnbound;
    head += std::to_string(binding.unbound);
    head += kHeadRevision;
    head += std::to_string(binding.revision);
    head += kHeadPlans;
    head += std::to_string(binding.plans.size());
    head += kHeadIndexes;
    for (std::size_t i = 0; i < binding.indexes.size(); ++i) {
        if (i != 0) head += ',';
        head += binding.indexes[i];
    }
    head += '\n';
    for (const TemplatePlan& plan : binding.plans) {
        head += std::to_string(plan.statement);
        head += ' ';
        head += plan.by;
        head += ' ';
        head += plan.clause;
        head += '\n';
    }
    return head;
}

// `digits` as a number below 2^32, or nullopt.
std::optional<std::uint32_t> HeadNumber(std::string_view digits) {
    if (digits.empty() || digits.size() > 10) return std::nullopt;
    std::uint64_t value = 0;
    for (const char c : digits) {
        if (c < '0' || c > '9') return std::nullopt;
        value = value * 10 + static_cast<std::uint64_t>(c - '0');
    }
    if (value > 0xFFFFFFFFull) return std::nullopt;
    return static_cast<std::uint32_t>(value);
}

// Each item of a head's comma list handed to `item`, which answers whether
// it reads; false where one does not, or the list ends in a comma. An empty
// list has no item.
template <typename Item>
bool EachHeadItem(std::string_view list, Item&& item) {
    while (!list.empty()) {
        const std::size_t comma = list.find(',');
        if (!item(list.substr(0, comma))) return false;
        if (comma == std::string_view::npos) break;
        list.remove_prefix(comma + 1);
        if (list.empty()) return false;  // a trailing comma
    }
    return true;
}

bool ReadHeadOids(std::string_view oids, TemplateBinding* out) {
    return EachHeadItem(oids, [&](std::string_view digits) {
        const auto oid = HeadNumber(digits);
        if (oid.has_value()) out->oids.push_back(static_cast<catalog::Oid>(*oid));
        return oid.has_value();
    });
}

// The head line of `text`, read into `out`; false where it does not read.
bool ReadHead(std::string_view line, TemplateBinding* out) {
    line.remove_prefix(kHeadMark.size());
    const std::size_t split = line.find(kHeadUnbound);
    if (split == std::string_view::npos) return false;
    const auto unbound = HeadNumber(line.substr(split + kHeadUnbound.size()));
    if (!unbound.has_value()) return false;
    out->unbound = *unbound;
    return ReadHeadOids(line.substr(0, split), out);
}

// The `v2` head at the front of `text` - its line and its plans' lines -
// read into `out`; the bytes it takes, or 0 where it does not read.
std::size_t ReadHead2(std::string_view text, TemplateBinding* out) {
    const std::size_t end = text.find('\n');
    if (end == std::string_view::npos) return 0;
    std::string_view line = text.substr(0, end);
    // The fields in the order `HeadLine` writes them, each to the next's mark.
    const auto field = [&](std::string_view mark, std::string_view next,
                           std::string_view* value) {
        if (line.substr(0, mark.size()) != mark) return false;
        line.remove_prefix(mark.size());
        const std::size_t stop = next.empty() ? line.size() : line.find(next);
        if (stop == std::string_view::npos) return false;
        *value = line.substr(0, stop);
        line.remove_prefix(stop);
        return true;
    };
    std::string_view oids, unbound, revision, plans, indexes;
    if (!field(kHeadMark2, kHeadUnbound, &oids) || !field(kHeadUnbound, kHeadRevision, &unbound) ||
        !field(kHeadRevision, kHeadPlans, &revision) || !field(kHeadPlans, kHeadIndexes, &plans) ||
        !field(kHeadIndexes, {}, &indexes)) {
        return 0;
    }
    const auto unbound_n = HeadNumber(unbound);
    const auto revision_n = HeadNumber(revision);
    const auto plans_n = HeadNumber(plans);
    if (!unbound_n.has_value() || !revision_n.has_value() || !plans_n.has_value() ||
        *plans_n > kMaxTemplateStatements) {
        return 0;
    }
    out->unbound = *unbound_n;
    out->revision = *revision_n;
    if (!ReadHeadOids(oids, out) || !EachHeadItem(indexes, [&](std::string_view name) {
            if (!name.empty()) out->indexes.emplace_back(name);
            return !name.empty();
        })) {
        return 0;
    }
    std::size_t taken = end + 1;
    for (std::uint32_t i = 0; i < *plans_n; ++i) {
        const std::size_t stop = text.find('\n', taken);
        if (stop == std::string_view::npos) return 0;
        std::string_view plan = text.substr(taken, stop - taken);
        const std::size_t first = plan.find(' ');
        const std::size_t second =
            first == std::string_view::npos ? first : plan.find(' ', first + 1);
        if (second == std::string_view::npos) return 0;
        const auto ordinal = HeadNumber(plan.substr(0, first));
        if (!ordinal.has_value() || *ordinal == 0 || *ordinal > kMaxTemplateStatements ||
            second == first + 1 || second + 1 >= plan.size()) {
            return 0;
        }
        out->plans.push_back(TemplatePlan{static_cast<std::uint16_t>(*ordinal),
                                          std::string(plan.substr(first + 1, second - first - 1)),
                                          std::string(plan.substr(second + 1))});
        taken = stop + 1;
    }
    return taken;
}

TemplateRow ToRow(DeclarationRow&& row) {
    TemplateRow out;
    out.id = row.id;
    out.name = std::move(row.name);
    out.namespace_oid = static_cast<catalog::Oid>(row.aux);
    out.source = std::move(row.source_text);
    const std::string_view mark = std::string_view(out.source).substr(0, kHeadMark.size());
    if (mark != kHeadMark && mark != kHeadMark2) return out;
    TemplateBinding binding;
    std::size_t taken = 0;
    if (mark == kHeadMark2) {
        taken = ReadHead2(out.source, &binding);
    } else if (const std::size_t end = out.source.find('\n');
               end != std::string::npos &&
               ReadHead(std::string_view(out.source).substr(0, end), &binding)) {
        taken = end + 1;
    }
    if (taken == 0) {
        // Kept whole, so the source does not parse either and every reader
        // refuses the row; the head is never guessed at.
        out.head_problem = "the row's head does not read";
        return out;
    }
    out.binding = std::move(binding);
    out.source.erase(0, taken);
    return out;
}

// A clause as one line: a stored plan is a line of the row's head. What
// stands between two tokens becomes spaces, a `--` comment one: on one line
// it would run to the clause's end and take the closing `)` with it.
std::string OneLine(std::string_view clause) {
    std::string out;
    parser::Lexer lexer(clause);
    std::size_t end = 0;
    for (Token tok = lexer.Next(); tok.type != TokenType::kEof && tok.type != TokenType::kError;
         tok = lexer.Next()) {
        const std::string_view gap = clause.substr(end, tok.byte_offset - end);
        out.append(gap.find("--") == std::string_view::npos ? gap.size() : 1, ' ');
        out.append(clause.substr(tok.byte_offset, tok.length));
        end = EndOf(tok);
    }
    return out;
}

}  // namespace

bool TemplateDef::writes() const noexcept {
    return std::any_of(statements.begin(), statements.end(), [](const TemplateStatement& s) {
        return s.row_write() || s.locking;
    });
}

StatusOr<TemplateDef> ParseTemplate(std::string_view source) {
    parser::Lexer lexer(source);
    TemplateDef def;

    Token tok = lexer.Next();
    if (!IsWord(tok, "CREATE")) {
        return Status::InvalidArgument("expected CREATE TEMPLATE" + At(tok.byte_offset));
    }
    tok = lexer.Next();
    if (!IsWord(tok, "TEMPLATE")) {
        return Status::InvalidArgument("expected CREATE TEMPLATE" + At(tok.byte_offset));
    }
    tok = lexer.Next();
    if (tok.type != TokenType::kIdent) {
        return Status::InvalidArgument("CREATE TEMPLATE takes the template's name" +
                                       At(tok.byte_offset));
    }
    def.name = std::string(tok.text);
    def.name_byte = tok.byte_offset;

    // ---- The parameter list ---------------------------------------------
    tok = lexer.Next();
    if (tok.type != TokenType::kLParen) {
        return Status::InvalidArgument(
            "a template's name is followed by its parameter list, which may be empty: " +
            def.name + " ()" + At(tok.byte_offset));
    }
    tok = lexer.Next();
    while (tok.type != TokenType::kRParen) {
        if (tok.type != TokenType::kIdent) {
            return Status::InvalidArgument("expected a parameter's name" + At(tok.byte_offset));
        }
        TemplateParameter parameter;
        parameter.name = std::string(tok.text);
        parameter.byte_offset = tok.byte_offset;
        for (const TemplateParameter& earlier : def.parameters) {
            if (IEquals(earlier.name, parameter.name)) {
                return Status::InvalidArgument("the template has two parameters named '" +
                                               parameter.name + "'" + At(tok.byte_offset));
            }
        }
        const Token type = lexer.Next();
        if (type.type != TokenType::kIdent) {
            return Status::InvalidArgument("expected the type of parameter '" + parameter.name +
                                           "'" + At(type.byte_offset));
        }
        const std::optional<TemplateValueClass> value_class = ValueClassOf(type.text);
        if (!value_class.has_value()) {
            return Status::NotImplemented("no template parameter takes the type '" +
                                          std::string(type.text) + "'" + At(type.byte_offset));
        }
        parameter.value_class = *value_class;
        std::uint32_t type_end = EndOf(type);
        std::uint64_t only_argument = 0;  // the type's, where it has one and no comma
        std::size_t tokens = 0;
        tok = lexer.Next();
        if (tok.type == TokenType::kLParen) {
            if (parameter.value_class == TemplateValueClass::kFloat) {
                return Status::InvalidArgument("float64 takes no argument" + At(tok.byte_offset));
            }
            // The type's arguments, kept as written: `(18,2)`.
            for (tok = lexer.Next(); tok.type != TokenType::kRParen; tok = lexer.Next()) {
                if (tok.type != TokenType::kIntLit && tok.type != TokenType::kComma) {
                    return Status::InvalidArgument("expected the arguments of type '" +
                                                   std::string(type.text) + "'" +
                                                   At(tok.byte_offset));
                }
                // Five digits hold every bound here; `int_val` wraps past its own.
                const bool only = ++tokens == 1 && tok.type == TokenType::kIntLit;
                only_argument = only && tok.text.size() <= 5 ? static_cast<std::uint64_t>(tok.int_val) : 0;
            }
            type_end = EndOf(tok);
            tok = lexer.Next();
        }
        parameter.type = std::string(source.substr(type.byte_offset, type_end - type.byte_offset));
        if (IEquals(type.text, "vector")) {
            // Its N is its type (TYPE-AC-001): with none no call could be typed.
            if (!catalog::IsVectorDimensions(only_argument)) {
                return Status::InvalidArgument(
                    "parameter '" + parameter.name + "' needs its dimensions, vector(N) of 1 to " +
                    std::to_string(catalog::kMaxVectorDimensions) + At(type.byte_offset));
            }
            parameter.dimensions = static_cast<std::uint32_t>(only_argument);
        }
        def.parameters.push_back(std::move(parameter));
        if (def.parameters.size() > kMaxTemplateParameters) {
            return Status::InvalidArgument(
                "a template takes at most " + std::to_string(kMaxTemplateParameters) +
                " parameters" + At(def.parameters.back().byte_offset));
        }
        if (tok.type == TokenType::kComma) {
            tok = lexer.Next();
            if (tok.type == TokenType::kRParen) {
                return Status::InvalidArgument("expected a parameter's name" +
                                               At(tok.byte_offset));
            }
        } else if (tok.type != TokenType::kRParen) {
            return Status::InvalidArgument("expected ',' or ')' in the parameter list" +
                                           At(tok.byte_offset));
        }
    }

    tok = lexer.Next();
    if (!IsWord(tok, "AS")) {
        return Status::InvalidArgument("expected AS and the template's body" +
                                       At(tok.byte_offset));
    }

    // ---- The body: statements ended by ';', then END ----------------------
    for (;;) {
        const Token first = lexer.Next();
        if (first.type == TokenType::kEof) {
            return Status::InvalidArgument("a template's body ends with END" +
                                           At(first.byte_offset));
        }
        if (IsWord(first, "END")) {
            Token after = lexer.Next();
            if (after.type == TokenType::kSemicolon) after = lexer.Next();
            if (after.type != TokenType::kEof) {
                return Status::InvalidArgument("nothing follows a template's END" +
                                               At(after.byte_offset));
            }
            break;
        }
        auto kind = KindOf(first);
        if (!kind.ok()) return kind.status();
        if (!def.statements.empty() &&
            def.statements.back().kind == TemplateStatementKind::kSelect &&
            def.statements.back().into.empty()) {
            return Status::NotImplemented(
                "a SELECT in a template's body is its last statement unless it carries its "
                "row's values (INTO $name ... FOR UPDATE): the rows of any other would reach "
                "nobody" + At(def.statements.back().byte_offset));
        }
        if (def.statements.size() == kMaxTemplateStatements) {
            return Status::InvalidArgument(
                "a template's body holds at most " + std::to_string(kMaxTemplateStatements) +
                " statements" + At(first.byte_offset));
        }

        TemplateStatement statement;
        statement.kind = kind.value();
        statement.byte_offset = first.byte_offset;
        const auto this_statement = static_cast<std::uint16_t>(def.statements.size());
        const bool check = statement.kind == TemplateStatementKind::kCheck;
        std::uint32_t end = EndOf(first);
        bool after_for = false;
        std::uint32_t depth = 0;
        // Where a carrying `INTO` may stand (GB-Q2): in a `SELECT`, after
        // its list and before its `FROM`; in a write, after its `RETURNING`
        // list, ending the statement. An `INSERT INTO t` is neither.
        bool seen_from = false;
        bool seen_returning = false;
        // The `INTO` clause's bytes in the source, blanked out of `text`.
        std::uint32_t into_begin = 0;
        std::uint32_t into_end = 0;
        // A carried sum's `SUM(` and `)`, blanked as the clause is.
        std::pair<std::uint32_t, std::uint32_t> sum_blanks[2] = {};
        // A `CHECK` is `CHECK ( <predicate> )` and nothing else: the tokens
        // read, and how often the parentheses closed to the statement's level.
        std::uint32_t tokens = 0;
        std::uint32_t closed = 0;
        bool last_closes = false;
        // The statement's own `PLAN [STRICT] (...)` (GB-S3), and where a
        // write's `RETURNING` begins: a stored plan's clause stands in the
        // first's place, or before the second.
        std::uint32_t plan_begin = 0;
        std::uint32_t plan_end = 0;
        std::uint32_t returning_at = 0;
        tok = lexer.Next();
        for (;;) {
            if (tok.type == TokenType::kEof) {
                return Status::InvalidArgument(
                    "a template's body statement ends with ';', and the body with END" +
                    At(tok.byte_offset));
            }
            if (tok.type == TokenType::kError) {
                return Status::InvalidArgument("unrecognized character" + At(tok.byte_offset));
            }
            if (tok.type == TokenType::kSemicolon && depth == 0) break;
            if (check && tokens == 0 && tok.type != TokenType::kLParen) {
                return Status::InvalidArgument(
                    "CHECK takes one predicate in parentheses: CHECK (<predicate>)" +
                    At(tok.byte_offset));
            }
            if (check && IsWord(tok, "SELECT")) {
                // GB-R3: the predicate is over the call's own values.
                return Status::Unsupported(
                    "a CHECK reads no row, so its predicate holds no subquery" +
                    At(tok.byte_offset));
            }
            ++tokens;
            last_closes = false;
            if (tok.type == TokenType::kLParen) ++depth;
            if (tok.type == TokenType::kRParen && depth > 0) {
                --depth;
                if (depth == 0) {
                    ++closed;
                    last_closes = true;
                    if (plan_begin != 0 && plan_end == 0) plan_end = EndOf(tok);
                }
            }
            // `PLAN` opens a clause only before `(` or `STRICT`
            // (`parser::AtPlanClause`): an alias or a column of that name
            // keeps its meaning.
            if (depth == 0 && plan_begin == 0 && !check &&
                statement.kind != TemplateStatementKind::kInsert && IsWord(tok, "PLAN") &&
                (lexer.Peek().type == TokenType::kLParen || IsWord(lexer.Peek(), "STRICT"))) {
                plan_begin = tok.byte_offset;
            }
            if (depth == 0 && returning_at == 0 && IsWord(tok, "RETURNING")) {
                returning_at = tok.byte_offset;
            }
            if (tok.type == TokenType::kParam) {
                return Status::InvalidArgument(
                    "a template's body names its parameters ($name); '?' is a client's bind" +
                    At(tok.byte_offset));
            }
            if (tok.type == TokenType::kNamedParam && plan_begin != 0 && plan_end == 0) {
                // FO-R7: a clause holds no argument, its `CAP` included, and a
                // stored plan that took its place would leave the hole
                // pointing into another clause.
                return Status::InvalidArgument(
                    "a PLAN clause names relations, arms and indexes, and no parameter" +
                    At(tok.byte_offset));
            }
            if (tok.type == TokenType::kNamedParam) {
                // One name space (GB-Q2): the parameters, then the names
                // earlier statements bound.
                std::size_t index = def.names();
                for (std::size_t i = 0; i < def.parameters.size(); ++i) {
                    if (IEquals(def.parameters[i].name, tok.text)) index = i;
                }
                for (std::size_t i = 0; i < def.carried.size(); ++i) {
                    if (!IEquals(def.carried[i].name, tok.text)) continue;
                    if (def.carried[i].statement == this_statement) {
                        return Status::InvalidArgument(
                            "'" + std::string(tok.text) +
                            "' is bound by this statement and is read by a later one only" +
                            At(tok.byte_offset));
                    }
                    index = def.parameters.size() + i;
                }
                if (index == def.names()) {
                    return Status::InvalidArgument(
                        "the template has no parameter and no carried name named '" +
                        std::string(tok.text) + "' before this statement" + At(tok.byte_offset));
                }
                statement.reads_carried = statement.reads_carried || index >= def.parameters.size();
                statement.holes.push_back(TemplateStatement::Hole{
                    tok.byte_offset - statement.byte_offset, tok.length,
                    static_cast<std::uint16_t>(index)});
            }
            if (depth == 0 && IsWord(tok, "FROM")) seen_from = true;
            if (depth == 0 && IsWord(tok, "RETURNING")) seen_returning = true;
            // `RETURNING SUM(<column>) INTO $x` (TMPL-AA-001-S4): an
            // `UPDATE`'s, the whole list, carried as one name.
            if (depth == 0 && IsWord(tok, "RETURNING") &&
                statement.kind == TemplateStatementKind::kUpdate &&
                IsWord(lexer.Peek(), "SUM")) {
                const Token sum = lexer.Next();
                if (lexer.Peek().type != TokenType::kLParen) {
                    // `RETURNING sum`: a column of that name, read on as any
                    // token after `RETURNING` is.
                    end = EndOf(tok);
                    after_for = false;
                    tok = sum;
                    continue;
                }
                const Token open = lexer.Next();
                const Token column = lexer.Next();
                const Token close = lexer.Next();
                if (open.type != TokenType::kLParen || column.type != TokenType::kIdent ||
                    close.type != TokenType::kRParen) {
                    return Status::NotImplemented(
                        "a carried sum is RETURNING SUM(<column>) INTO $name, a column of the "
                        "written relation by name" + At(sum.byte_offset));
                }
                tok = lexer.Next();
                if (!IsWord(tok, "INTO")) {
                    return Status::NotImplemented(
                        "SUM in RETURNING is carried only: RETURNING SUM(<column>) INTO $name, "
                        "the whole list" + At(tok.byte_offset));
                }
                statement.into_sum = true;
                sum_blanks[0] = {sum.byte_offset, EndOf(open)};
                sum_blanks[1] = {close.byte_offset, EndOf(close)};
                end = EndOf(close);
                after_for = false;
                continue;  // `tok` is the INTO
            }
            const bool carries =
                depth == 0 && IsWord(tok, "INTO") &&
                (statement.kind == TemplateStatementKind::kSelect ? !seen_from
                                                                  : !check && seen_returning);
            if (carries) {
                if (statement.into_byte != 0) {
                    return Status::InvalidArgument("a statement carries with one INTO" +
                                                   At(tok.byte_offset));
                }
                statement.into_byte = tok.byte_offset;
                into_begin = tok.byte_offset;
                // `$a, $b, ...`: each a new name, bound here and nowhere else
                // (GB-R3).
                for (;;) {
                    const Token name = lexer.Next();
                    if (name.type != TokenType::kNamedParam) {
                        return Status::InvalidArgument(
                            "INTO takes the names it binds ($name, ...)" + At(name.byte_offset));
                    }
                    for (const TemplateParameter& parameter : def.parameters) {
                        if (IEquals(parameter.name, name.text)) {
                            return Status::InvalidArgument(
                                "'" + std::string(name.text) +
                                "' is a parameter of the template; a carried name is a new name" +
                                At(name.byte_offset));
                        }
                    }
                    for (const TemplateCarried& earlier : def.carried) {
                        if (IEquals(earlier.name, name.text)) {
                            return Status::InvalidArgument(
                                "'" + std::string(name.text) +
                                "' is bound already; a carried name is bound once" +
                                At(name.byte_offset));
                        }
                    }
                    if (def.carried.size() == kMaxTemplateCarried) {
                        return Status::InvalidArgument(
                            "a template's body binds at most " +
                            std::to_string(kMaxTemplateCarried) + " carried names" +
                            At(name.byte_offset));
                    }
                    statement.into.push_back(static_cast<std::uint16_t>(def.carried.size()));
                    def.carried.push_back(TemplateCarried{std::string(name.text), this_statement});
                    into_end = EndOf(name);
                    tok = lexer.Next();
                    if (tok.type != TokenType::kComma) break;
                    into_end = EndOf(tok);
                }
                // `OPTIONAL` (TMPL-AA-001-S2): part of the clause, blanked
                // with it. An `INSERT` always writes its row.
                if (IsWord(tok, "OPTIONAL")) {
                    if (statement.kind == TemplateStatementKind::kInsert) {
                        return Status::InvalidArgument(
                            "an INSERT writes its one row, so what it carries is never "
                            "missing: OPTIONAL is for a locking read or an UPDATE" +
                            At(tok.byte_offset));
                    }
                    statement.into_optional = true;
                    into_end = EndOf(tok);
                    tok = lexer.Next();
                }
                if (statement.into_sum && statement.into.size() != 1) {
                    return Status::InvalidArgument(
                        "RETURNING SUM(<column>) binds one name" + At(statement.into_byte));
                }
                // What follows the list: a `SELECT`'s `FROM`, a write's end.
                const bool placed = statement.kind == TemplateStatementKind::kSelect
                                        ? IsWord(tok, "FROM")
                                        : tok.type == TokenType::kSemicolon;
                if (!placed) {
                    return Status::InvalidArgument(
                        statement.kind == TemplateStatementKind::kSelect
                            ? "a SELECT's INTO list is followed by its FROM" + At(tok.byte_offset)
                            : "RETURNING ... INTO ends its statement" + At(tok.byte_offset));
                }
                after_for = false;
                continue;  // `tok` is the token after the list
            }
            if (depth == 0 && after_for && IsWord(tok, "UPDATE")) statement.locking = true;
            after_for = depth == 0 && IsWord(tok, "FOR");
            end = EndOf(tok);
            tok = lexer.Next();
        }
        if (check && (tokens < 3 || closed != 1 || !last_closes)) {
            return Status::InvalidArgument(
                "CHECK takes one predicate in parentheses: CHECK (<predicate>)" +
                At(statement.byte_offset));
        }
        statement.text =
            std::string(source.substr(statement.byte_offset, end - statement.byte_offset));
        // The clause blanked, byte for byte: what is left is the statement
        // its own grammar reads, each byte at its place in the source.
        for (std::uint32_t at = into_begin; at < std::min(into_end, end); ++at) {
            statement.text[at - statement.byte_offset] = ' ';
        }
        for (const auto& [from, to] : sum_blanks) {
            for (std::uint32_t at = from; at < std::min(to, end); ++at) {
                statement.text[at - statement.byte_offset] = ' ';
            }
        }
        statement.takes_plan =
            statement.kind == TemplateStatementKind::kUpdate ||
            statement.kind == TemplateStatementKind::kDelete ||
            (statement.kind == TemplateStatementKind::kSelect && !statement.locking &&
             statement.into.empty());
        if (plan_begin != 0) {
            statement.plan_at = plan_begin - statement.byte_offset;
            statement.plan_length = (plan_end != 0 ? plan_end : end) - plan_begin;
            statement.plan_by = "written";
        } else {
            // A `SELECT`'s clause stands at its end: a column of its list
            // named `returning` is no write's `RETURNING`.
            const bool write = statement.kind == TemplateStatementKind::kUpdate ||
                               statement.kind == TemplateStatementKind::kDelete;
            statement.plan_at = write && returning_at != 0
                                    ? returning_at - statement.byte_offset
                                    : static_cast<std::uint32_t>(statement.text.size());
        }
        def.statements.push_back(std::move(statement));
    }
    if (def.statements.empty()) {
        return Status::InvalidArgument("a template's body holds at least one statement" +
                                       At(static_cast<std::uint32_t>(source.size())));
    }
    // **What a missing row may leave unbound** (TMPL-AA-001-S2, R2): a name
    // an `OPTIONAL` statement binds, and every name a statement binds that
    // reads one of those - the closure the call's skips follow, fixed by the
    // text. Neither a `CHECK` nor a body's answering `SELECT` is among the
    // statements a call may skip.
    std::vector<bool> may_be_unbound(def.carried.size(), false);
    for (const TemplateStatement& statement : def.statements) {
        bool reads_unbound = false;
        for (const TemplateStatement::Hole& hole : statement.holes) {
            if (hole.parameter >= def.parameters.size() &&
                may_be_unbound[hole.parameter - def.parameters.size()]) {
                reads_unbound = true;
                // A guard skipped would let the writes after it that read no
                // such name run unguarded, where a call with the row missing
                // is refused today (GB-Q6).
                if (statement.kind == TemplateStatementKind::kCheck) {
                    return Status::NotImplemented(
                        "a CHECK guards the statements after it, and '$" +
                        def.name_of(hole.parameter) +
                        "' may be unbound by an OPTIONAL statement before it, which would "
                        "skip the guard" + At(statement.byte_offset + hole.at));
                }
                if (&statement == &def.statements.back() &&
                    statement.kind == TemplateStatementKind::kSelect && statement.into.empty()) {
                    return Status::NotImplemented(
                        "a body's last SELECT answers the call, and '$" +
                        def.name_of(hole.parameter) +
                        "' may be unbound by an OPTIONAL statement before it" +
                        At(statement.byte_offset + hole.at));
                }
            }
        }
        if (!statement.into_optional && !reads_unbound) continue;
        for (const std::uint16_t name : statement.into) may_be_unbound[name] = true;
    }
    return def;
}

StatusOr<TemplateCall> ParseTemplateCall(std::string_view line) {
    parser::Lexer lexer(line);
    TemplateCall call;
    Token tok = lexer.Next();
    if (!IsWord(tok, "CALL")) {
        return Status::InvalidArgument("expected CALL" + At(tok.byte_offset));
    }
    tok = lexer.Next();
    if (tok.type != TokenType::kIdent) {
        return Status::InvalidArgument("CALL takes a template's name" + At(tok.byte_offset));
    }
    call.name = std::string(tok.text);
    call.name_byte = tok.byte_offset;
    tok = lexer.Next();
    if (tok.type != TokenType::kLParen) {
        return Status::InvalidArgument(
            "a template's name is followed by its arguments, which may be none: CALL " +
            call.name + "()" + At(tok.byte_offset));
    }
    call.arguments_byte = tok.byte_offset;
    tok = lexer.Next();
    while (tok.type != TokenType::kRParen) {
        const bool literal = tok.type == TokenType::kIntLit || tok.type == TokenType::kNumLit ||
                             tok.type == TokenType::kStrLit || tok.type == TokenType::kNullLit ||
                             IsWord(tok, "TRUE") || IsWord(tok, "FALSE");
        if (!literal) {
            return Status::InvalidArgument(
                tok.type == TokenType::kParam || tok.type == TokenType::kNamedParam
                    ? "a CALL's argument is a literal; an unbound parameter reached the server" +
                          At(tok.byte_offset)
                    : "a CALL's argument is a literal" + At(tok.byte_offset));
        }
        call.arguments.push_back(TemplateArgument{
            std::string(line.substr(tok.byte_offset, tok.length)), tok.type, tok.byte_offset});
        tok = lexer.Next();
        if (tok.type == TokenType::kComma) {
            tok = lexer.Next();
            if (tok.type == TokenType::kRParen) {
                return Status::InvalidArgument("expected an argument" + At(tok.byte_offset));
            }
        } else if (tok.type != TokenType::kRParen) {
            return Status::InvalidArgument("expected ',' or ')' in a CALL's arguments" +
                                           At(tok.byte_offset));
        }
    }
    tok = lexer.Next();
    if (tok.type == TokenType::kSemicolon) tok = lexer.Next();
    if (tok.type != TokenType::kEof) {
        return Status::InvalidArgument("nothing follows a CALL's arguments" +
                                       At(tok.byte_offset));
    }
    return call;
}

Status CheckTemplateArgument(const TemplateParameter& parameter,
                             const TemplateArgument& argument) {
    if (argument.type == TokenType::kNullLit) return Status::OK();
    bool admitted = false;
    std::string_view wanted;
    switch (parameter.value_class) {
        case TemplateValueClass::kInteger:
            admitted = argument.type == TokenType::kIntLit;
            wanted = "an integer literal";
            break;
        case TemplateValueClass::kDecimal:
            admitted = argument.type == TokenType::kIntLit || argument.type == TokenType::kNumLit;
            wanted = "a numeric literal";
            break;
        case TemplateValueClass::kFloat:
            admitted = argument.type == TokenType::kIntLit ||
                       argument.type == TokenType::kNumLit || argument.type == TokenType::kStrLit;
            wanted = "a numeric literal or its string";
            break;
        case TemplateValueClass::kString:
            admitted = argument.type == TokenType::kStrLit;
            wanted = "a string literal";
            break;
        case TemplateValueClass::kBool:
            admitted = argument.type == TokenType::kIdent;
            wanted = "TRUE or FALSE";
            break;
    }
    if (admitted) return Status::OK();
    return Status::InvalidArgument("parameter '" + parameter.name + "' is " + parameter.type +
                                   " and takes " + std::string(wanted) +
                                   At(argument.byte_offset));
}

std::string BindTemplateStatement(const TemplateStatement& statement,
                                  std::span<const TemplateArgument> arguments) {
    // **A literal stands between two spaces** (`[quiet-wrong]`): pasted bare,
    // `v -$d` with -5 is `v --5`, a comment that takes the statement's WHERE
    // with it, and `$a$b` or `1$a` is one longer literal. Registration parses
    // every write bound the same way, so what the spaces break is refused
    // there.
    std::string out;
    std::uint32_t copied = 0;
    for (const TemplateStatement::Hole& hole : statement.holes) {
        out.append(statement.text, copied, hole.at - copied);
        out.push_back(' ');
        out.append(arguments[hole.parameter].text);
        out.push_back(' ');
        copied = hole.at + hole.length;
    }
    out.append(statement.text, copied, std::string::npos);
    return out;
}

std::vector<TemplateArgument> TemplateHoleMarks(std::size_t names) {
    TemplateArgument mark;
    mark.text = "?";
    return std::vector<TemplateArgument>(names, mark);
}

std::uint32_t TemplateTextByte(const TemplateStatement& statement,
                               std::span<const TemplateArgument> arguments,
                               std::uint32_t bound_byte) {
    // Walks the holes as `BindTemplateStatement` does: `shift` is how far the
    // bound text has run ahead of the statement's.
    std::int64_t shift = 0;
    for (const TemplateStatement::Hole& hole : statement.holes) {
        const std::int64_t bound_at = static_cast<std::int64_t>(hole.at) + shift;
        // The literal and the space on each side of it.
        const std::int64_t literal =
            static_cast<std::int64_t>(arguments[hole.parameter].text.size()) + 2;
        if (bound_byte < bound_at) break;
        if (bound_byte < bound_at + literal) return hole.at;
        shift += literal - static_cast<std::int64_t>(hole.length);
    }
    const std::int64_t stored = static_cast<std::int64_t>(bound_byte) - shift;
    const std::int64_t last = static_cast<std::int64_t>(statement.text.size());
    return static_cast<std::uint32_t>(std::clamp<std::int64_t>(stored, 0, last));
}

std::uint32_t TemplateSourceByte(const TemplateStatement& statement,
                                 std::span<const TemplateArgument> arguments,
                                 std::uint32_t bound_byte) {
    return statement.byte_offset +
           statement.source_at(TemplateTextByte(statement, arguments, bound_byte));
}

std::uint32_t TemplateBoundByte(const TemplateStatement& statement,
                                std::span<const TemplateArgument> arguments,
                                std::uint32_t source_byte) {
    return TemplateBoundByteOfText(
        statement, arguments,
        statement.text_at(source_byte > statement.byte_offset
                              ? source_byte - statement.byte_offset
                              : 0));
}

std::uint32_t TemplateBoundByteOfText(const TemplateStatement& statement,
                                      std::span<const TemplateArgument> arguments,
                                      std::uint32_t text_byte) {
    const std::int64_t stored = text_byte;
    std::int64_t shift = 0;
    for (const TemplateStatement::Hole& hole : statement.holes) {
        if (static_cast<std::int64_t>(hole.at) >= stored) break;
        shift += static_cast<std::int64_t>(arguments[hole.parameter].text.size()) + 2 -
                 static_cast<std::int64_t>(hole.length);
    }
    return static_cast<std::uint32_t>(std::max<std::int64_t>(stored + shift, 0));
}

std::string TemplateRefusalMessage(std::string_view message, const TemplateStatement& statement,
                                   std::span<const TemplateArgument> arguments,
                                   std::string_view of_what) {
    return RewriteRefusalByte(message, [&](std::uint32_t byte) {
        return std::to_string(TemplateSourceByte(statement, arguments, byte)) +
               std::string(of_what);
    });
}

std::string RewriteRefusalByte(std::string_view message,
                               const std::function<std::string(std::uint32_t)>& to) {
    // The engine writes a refusal's position two ways, `(byte N)` and `at
    // byte N`; both are the word, a space and the digits.
    std::string out(message);
    constexpr std::string_view kMark = "byte ";
    for (std::size_t at = out.rfind(kMark); at != std::string::npos;
         at = at == 0 ? std::string::npos : out.rfind(kMark, at - 1)) {
        const std::size_t digits = at + kMark.size();
        std::size_t end = digits;
        std::uint64_t byte = 0;
        while (end < out.size() && end - digits < 10 &&
               std::isdigit(static_cast<unsigned char>(out[end])) != 0) {
            byte = byte * 10 + static_cast<std::uint64_t>(out[end] - '0');
            ++end;
        }
        if (end == digits) continue;  // the word with no number after it
        out.replace(digits, end - digits, to(static_cast<std::uint32_t>(byte)));
        break;
    }
    return out;
}

StatusOr<std::vector<TemplateRow>> ListTemplates(catalog::Catalog& catalog,
                                                 storage::PageStore& store) {
    auto rows = ScanDeclarations(catalog, store, catalog::kSysTemplatesTable);
    if (!rows.ok()) return rows.status();
    // **The newest row of a name is the template**: an `ALTER TEMPLATE` a
    // crash cut short left its old row beside the new one
    // (`ReplaceTemplateRow`).
    // Newest first, so the first row of a name met is the template; names
    // compare as every declaration's do (`IEquals`). Answered oldest first.
    std::sort(rows.value().begin(), rows.value().end(),
              [](const DeclarationRow& a, const DeclarationRow& b) { return a.id > b.id; });
    std::vector<TemplateRow> out;
    out.reserve(rows.value().size());
    for (DeclarationRow& row : rows.value()) {
        const bool older = std::any_of(out.begin(), out.end(), [&](const TemplateRow& kept) {
            return IEquals(kept.name, row.name);
        });
        if (!older) out.push_back(ToRow(std::move(row)));
    }
    std::reverse(out.begin(), out.end());
    return out;
}

StatusOr<std::optional<TemplateRow>> FindTemplate(catalog::Catalog& catalog,
                                                  storage::PageStore& store,
                                                  std::string_view name) {
    auto rows = ScanDeclarations(catalog, store, catalog::kSysTemplatesTable);
    if (!rows.ok()) return rows.status();
    // The newest row of the name (`ListTemplates`), and only its head read.
    DeclarationRow* newest = nullptr;
    for (DeclarationRow& row : rows.value()) {
        if (IEquals(row.name, name) && (newest == nullptr || row.id > newest->id)) newest = &row;
    }
    if (newest == nullptr) return std::optional<TemplateRow>();
    return std::optional<TemplateRow>(ToRow(std::move(*newest)));
}

namespace {

// The id of every row named `name`.
StatusOr<std::vector<std::uint64_t>> RowIdsNamed(catalog::Catalog& catalog,
                                                 storage::PageStore& store,
                                                 std::string_view name) {
    auto rows = ScanDeclarations(catalog, store, catalog::kSysTemplatesTable);
    if (!rows.ok()) return rows.status();
    std::vector<std::uint64_t> ids;
    for (const DeclarationRow& row : rows.value()) {
        if (IEquals(row.name, name)) ids.push_back(row.id);
    }
    return ids;
}

}  // namespace

Status ReplaceTemplateRow(catalog::Catalog& catalog, storage::PageStore& store,
                          wal::WalManager* wal, std::string_view name,
                          catalog::Oid namespace_oid, std::string_view source,
                          const TemplateBinding& binding, std::uint64_t replaces) {
    auto older = RowIdsNamed(catalog, store, name);
    if (!older.ok()) return older.status();
    // The row the caller read and proved against must still be the
    // template: a `DROP TEMPLATE`, or a drop and a `CREATE TEMPLATE`, since
    // then would otherwise be undone by this insert.
    if (older.value().empty() ||
        *std::max_element(older.value().begin(), older.value().end()) != replaces) {
        return Status::TxnConflict("template '" + std::string(name) +
                                   "' was dropped or changed while it was replanned; retry");
    }
    auto id = catalog.AllocateRowId(catalog::kSysTemplatesTable);
    if (!id.ok()) return id.status();
    DeclarationRow row;
    row.id = id.value();
    row.aux = static_cast<std::int64_t>(namespace_oid);
    row.name = std::string(name);
    row.source_text = HeadLine(binding);
    row.source_text += source;
    // The name is the old row's, which is still there; from this insert on
    // the new row is the template, having the higher id.
    if (Status s = InsertDeclaration(catalog, store, wal, catalog::kSysTemplatesTable, kKind, row,
                                     DeclarationName::kUniqueByConstruction);
        !s.ok()) {
        return s;
    }
    auto removed =
        DeleteDeclarationsById(catalog, store, wal, catalog::kSysTemplatesTable, older.value());
    return removed.ok() ? Status::OK() : removed.status();
}

Status CreateTemplateRow(catalog::Catalog& catalog, storage::PageStore& store,
                         wal::WalManager* wal, std::string_view name,
                         catalog::Oid namespace_oid, std::string_view source,
                         const TemplateBinding* binding) {
    auto id = catalog.AllocateRowId(catalog::kSysTemplatesTable);
    if (!id.ok()) return id.status();
    DeclarationRow row;
    row.id = id.value();
    row.aux = static_cast<std::int64_t>(namespace_oid);
    row.name = std::string(name);
    row.source_text = binding != nullptr ? HeadLine(*binding) : std::string();
    row.source_text += source;
    return InsertDeclaration(catalog, store, wal, catalog::kSysTemplatesTable, kKind, row);
}

Status DropTemplateRow(catalog::Catalog& catalog, storage::PageStore& store,
                       wal::WalManager* wal, std::string_view name) {
    auto ids = RowIdsNamed(catalog, store, name);
    if (!ids.ok()) return ids.status();
    if (ids.value().empty()) {
        return Status::NotFound("no template named '" + std::string(name) + "'");
    }
    auto removed =
        DeleteDeclarationsById(catalog, store, wal, catalog::kSysTemplatesTable, ids.value());
    return removed.ok() ? Status::OK() : removed.status();
}

StatusOr<std::optional<std::string>> TemplateHoldingIndex(catalog::Catalog& catalog,
                                                          storage::PageStore& store,
                                                          catalog::Oid relation,
                                                          std::string_view index) {
    auto rows = ListTemplates(catalog, store);
    if (!rows.ok()) return rows.status();
    for (const TemplateRow& row : rows.value()) {
        if (!row.binding.has_value()) continue;
        const TemplateBinding& binding = *row.binding;
        if (std::find(binding.oids.begin(), binding.oids.end(), relation) == binding.oids.end()) {
            continue;
        }
        for (const std::string& held : binding.indexes) {
            if (IEquals(held, index)) return std::optional<std::string>(row.name);
        }
    }
    return std::optional<std::string>();
}

Status ApplyTemplatePlans(TemplateDef& def, std::span<const TemplatePlan> plans) {
    for (const TemplatePlan& plan : plans) {
        if (plan.statement == 0 || plan.statement > def.statements.size() ||
            !def.statements[plan.statement - 1].takes_plan ||
            def.statements[plan.statement - 1].plan_stored) {
            return Status::Corruption("template '" + def.name + "' holds a plan for statement " +
                                      std::to_string(plan.statement) +
                                      ", which takes none (byte 0)");
        }
        TemplateStatement& statement = def.statements[plan.statement - 1];
        // Between two spaces, as a literal stands (`BindTemplateStatement`).
        const std::string clause = " " + plan.clause + " ";
        const std::uint32_t was = statement.plan_length;
        statement.text.replace(statement.plan_at, was, clause);
        const auto now = static_cast<std::uint32_t>(clause.size());
        for (TemplateStatement::Hole& hole : statement.holes) {
            if (hole.at >= statement.plan_at + was) hole.at = hole.at - was + now;
        }
        statement.plan_stored = true;
        statement.plan_source_length = was;
        statement.plan_length = now;
        statement.plan_by = plan.by;
    }
    return Status::OK();
}

std::vector<std::string> PinnedIndexNames(std::string_view clause) {
    std::vector<std::string> names;
    parser::Lexer lexer(clause);
    if (!parser::AtPlanClause(lexer)) return names;
    auto parsed = parser::ParsePlanClause(lexer);
    if (!parsed.ok()) return names;
    for (const parser::PlanItems::Access& access : parsed.value().items.access) {
        if (access.arm == parser::PlanArm::kIndex && !access.forbid && !access.name.empty()) {
            names.push_back(access.name);
        }
    }
    return names;
}

StatusOr<TemplateReplan> ParseAlterTemplate(std::string_view line) {
    parser::Lexer lexer(line);
    TemplateReplan out;
    Token tok = lexer.Next();
    if (!IsWord(tok, "ALTER")) return Status::InvalidArgument("expected ALTER" + At(tok.byte_offset));
    tok = lexer.Next();
    if (!IsWord(tok, "TEMPLATE")) {
        return Status::InvalidArgument("expected TEMPLATE" + At(tok.byte_offset));
    }
    tok = lexer.Next();
    if (tok.type != TokenType::kIdent) {
        return Status::InvalidArgument("ALTER TEMPLATE takes a template's name" +
                                       At(tok.byte_offset));
    }
    out.name = std::string(tok.text);
    out.name_byte = tok.byte_offset;
    tok = lexer.Next();
    if (!IsWord(tok, "REPLAN")) {
        return Status::InvalidArgument(
            "ALTER TEMPLATE changes a template's plans and nothing else: ALTER TEMPLATE <name> "
            "REPLAN [STATEMENT <n>] [PLAN (...)]" + At(tok.byte_offset));
    }
    if (IsWord(lexer.Peek(), "STATEMENT")) {
        lexer.Next();
        tok = lexer.Next();
        std::optional<std::uint32_t> ordinal;
        if (tok.type == TokenType::kIntLit) ordinal = HeadNumber(tok.text);
        if (!ordinal.has_value() || *ordinal == 0 || *ordinal > kMaxTemplateStatements) {
            return Status::InvalidArgument(
                "STATEMENT takes a body statement's ordinal, from 1" + At(tok.byte_offset));
        }
        out.statement = static_cast<std::uint16_t>(*ordinal);
        out.statement_byte = tok.byte_offset;
    }
    if (parser::AtPlanClause(lexer)) {
        out.clause_byte = lexer.Peek().byte_offset;
        if (auto clause = parser::ParsePlanClause(lexer); !clause.ok()) return clause.status();
        if (out.statement == 0) {
            return Status::InvalidArgument(
                "a PLAN clause is one statement's: name it with STATEMENT <n>" +
                At(out.clause_byte));
        }
        // To the `)` that closes it, not to the next token: a `--` comment
        // after the clause would otherwise be stored with it and, spliced
        // before a write's `RETURNING`, comment that out.
        std::uint32_t end = out.clause_byte;
        parser::Lexer closing(line.substr(out.clause_byte));
        for (std::uint32_t depth = 0;;) {
            const Token t = closing.Next();
            if (t.type == TokenType::kEof || t.type == TokenType::kError) break;
            if (t.type == TokenType::kLParen) ++depth;
            if (t.type == TokenType::kRParen && depth > 0 && --depth == 0) {
                end = out.clause_byte + EndOf(t);
                break;
            }
        }
        out.clause = OneLine(line.substr(out.clause_byte, end - out.clause_byte));
    }
    tok = lexer.Next();
    if (tok.type == TokenType::kSemicolon) tok = lexer.Next();
    if (tok.type != TokenType::kEof) {
        return Status::InvalidArgument("unexpected text after ALTER TEMPLATE ... REPLAN" +
                                       At(tok.byte_offset));
    }
    return out;
}

StatusOr<std::optional<std::string>> TemplateNaming(catalog::Catalog& catalog,
                                                    storage::PageStore& store,
                                                    catalog::Oid oid,
                                                    std::string_view relation_name,
                                                    catalog::Oid namespace_oid,
                                                    std::string_view namespace_name) {
    auto rows = ListTemplates(catalog, store);
    if (!rows.ok()) return rows.status();
    for (const TemplateRow& row : rows.value()) {
        if (row.binding.has_value()) {
            const std::vector<catalog::Oid>& oids = row.binding->oids;
            if (std::find(oids.begin(), oids.end(), oid) != oids.end()) {
                return std::optional<std::string>("template '" + row.name +
                                                  "' is bound to it; DROP TEMPLATE first");
            }
            // Every statement bound: the oids are the whole dependency.
            if (row.binding->unbound == 0) continue;
        }
        auto def = ParseTemplate(row.source);
        // A row this build cannot read names what it names: refuse the DDL
        // rather than let it pass under a body nobody could check.
        if (!def.ok()) {
            return Status::Corruption("template '" + row.name + "' does not parse: " +
                                      def.status().message());
        }
        bool relation = false;
        bool qualifier = row.namespace_oid == namespace_oid;
        for (const TemplateStatement& statement : def.value().statements) {
            parser::Lexer lexer(statement.text);
            for (Token tok = lexer.Next(); tok.type != TokenType::kEof; tok = lexer.Next()) {
                if (tok.type != TokenType::kIdent) continue;
                relation = relation || IEquals(tok.text, relation_name);
                qualifier = qualifier || IEquals(tok.text, namespace_name);
            }
        }
        if (relation && qualifier) {
            return std::optional<std::string>("template '" + row.name +
                                              "' names it; DROP TEMPLATE first");
        }
    }
    return std::optional<std::string>();
}

}  // namespace kds::exec
