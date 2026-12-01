#include "kds/exec/template_catalog.hpp"

#include <algorithm>
#include <cctype>

#include "kds/exec/declaration_relation.hpp"
#include "kds/ext/registry.hpp"
#include "kds/parser/lexer.hpp"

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
    for (std::string_view text : {"char", "varchar", "date", "timestamp"}) {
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
    if (IsWord(first, "CHECK")) {
        return Status::NotImplemented("CHECK in a template's body is not built" +
                                      At(first.byte_offset));
    }
    if (IsWord(first, "WITH")) {
        return Status::NotImplemented("a WITH statement in a template's body is not built" +
                                      At(first.byte_offset));
    }
    return Status::InvalidArgument(
        "a template's body statement is an INSERT, an UPDATE, a DELETE or a SELECT" +
        At(first.byte_offset));
}

// The head line's first word (`template_catalog.hpp`). A `CREATE TEMPLATE`
// statement begins with `CREATE`, so no stored source begins with it.
constexpr std::string_view kHeadMark = "v1 oids=";
constexpr std::string_view kHeadUnbound = " unbound=";

std::string HeadLine(const TemplateBinding& binding) {
    std::string head(kHeadMark);
    for (std::size_t i = 0; i < binding.oids.size(); ++i) {
        if (i != 0) head += ',';
        head += std::to_string(binding.oids[i]);
    }
    head += kHeadUnbound;
    head += std::to_string(binding.unbound);
    head += '\n';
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

// The head line of `text`, read into `out`; false where it does not read.
bool ReadHead(std::string_view line, TemplateBinding* out) {
    line.remove_prefix(kHeadMark.size());
    const std::size_t split = line.find(kHeadUnbound);
    if (split == std::string_view::npos) return false;
    std::string_view oids = line.substr(0, split);
    const auto unbound = HeadNumber(line.substr(split + kHeadUnbound.size()));
    if (!unbound.has_value()) return false;
    out->unbound = *unbound;
    while (!oids.empty()) {
        const std::size_t comma = oids.find(',');
        const auto oid = HeadNumber(oids.substr(0, comma));
        if (!oid.has_value()) return false;
        out->oids.push_back(static_cast<catalog::Oid>(*oid));
        if (comma == std::string_view::npos) break;
        oids.remove_prefix(comma + 1);
        if (oids.empty()) return false;  // a trailing comma
    }
    return true;
}

TemplateRow ToRow(DeclarationRow&& row) {
    TemplateRow out;
    out.id = row.id;
    out.name = std::move(row.name);
    out.namespace_oid = static_cast<catalog::Oid>(row.aux);
    out.source = std::move(row.source_text);
    if (std::string_view(out.source).substr(0, kHeadMark.size()) != kHeadMark) return out;
    const std::size_t end = out.source.find('\n');
    TemplateBinding binding;
    if (end == std::string::npos ||
        !ReadHead(std::string_view(out.source).substr(0, end), &binding)) {
        // Kept whole, so the source does not parse either and every reader
        // refuses the row; the head is never guessed at.
        out.head_problem = "the row's head line does not read";
        return out;
    }
    out.binding = std::move(binding);
    out.source.erase(0, end + 1);
    return out;
}

}  // namespace

bool TemplateDef::writes() const noexcept {
    return std::any_of(statements.begin(), statements.end(), [](const TemplateStatement& s) {
        return s.kind != TemplateStatementKind::kSelect || s.locking;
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
        tok = lexer.Next();
        if (tok.type == TokenType::kLParen) {
            // The type's arguments, kept as written: `(18,2)`.
            for (tok = lexer.Next(); tok.type != TokenType::kRParen; tok = lexer.Next()) {
                if (tok.type != TokenType::kIntLit && tok.type != TokenType::kComma) {
                    return Status::InvalidArgument("expected the arguments of type '" +
                                                   std::string(type.text) + "'" +
                                                   At(tok.byte_offset));
                }
            }
            type_end = EndOf(tok);
            tok = lexer.Next();
        }
        parameter.type = std::string(source.substr(type.byte_offset, type_end - type.byte_offset));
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
            def.statements.back().kind == TemplateStatementKind::kSelect) {
            return Status::NotImplemented(
                "a SELECT in a template's body is its last statement: the rows of any other "
                "would reach nobody" + At(def.statements.back().byte_offset));
        }
        if (def.statements.size() == kMaxTemplateStatements) {
            return Status::InvalidArgument(
                "a template's body holds at most " + std::to_string(kMaxTemplateStatements) +
                " statements" + At(first.byte_offset));
        }

        TemplateStatement statement;
        statement.kind = kind.value();
        statement.byte_offset = first.byte_offset;
        std::uint32_t end = EndOf(first);
        bool after_for = false;
        std::uint32_t depth = 0;
        for (tok = lexer.Next();; tok = lexer.Next()) {
            if (tok.type == TokenType::kEof) {
                return Status::InvalidArgument(
                    "a template's body statement ends with ';', and the body with END" +
                    At(tok.byte_offset));
            }
            if (tok.type == TokenType::kError) {
                return Status::InvalidArgument("unrecognized character" + At(tok.byte_offset));
            }
            if (tok.type == TokenType::kSemicolon && depth == 0) break;
            if (tok.type == TokenType::kLParen) ++depth;
            if (tok.type == TokenType::kRParen && depth > 0) --depth;
            if (tok.type == TokenType::kParam) {
                return Status::InvalidArgument(
                    "a template's body names its parameters ($name); '?' is a client's bind" +
                    At(tok.byte_offset));
            }
            if (tok.type == TokenType::kNamedParam) {
                const auto found =
                    std::find_if(def.parameters.begin(), def.parameters.end(),
                                 [&](const TemplateParameter& p) { return IEquals(p.name, tok.text); });
                if (found == def.parameters.end()) {
                    return Status::InvalidArgument("the template has no parameter named '" +
                                                   std::string(tok.text) + "'" +
                                                   At(tok.byte_offset));
                }
                statement.holes.push_back(TemplateStatement::Hole{
                    tok.byte_offset - statement.byte_offset, tok.length,
                    static_cast<std::uint16_t>(found - def.parameters.begin())});
            }
            if (depth == 0 && after_for && IsWord(tok, "UPDATE")) statement.locking = true;
            after_for = depth == 0 && IsWord(tok, "FOR");
            end = EndOf(tok);
        }
        statement.text =
            std::string(source.substr(statement.byte_offset, end - statement.byte_offset));
        def.statements.push_back(std::move(statement));
    }
    if (def.statements.empty()) {
        return Status::InvalidArgument("a template's body holds at least one statement" +
                                       At(static_cast<std::uint32_t>(source.size())));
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

std::vector<TemplateArgument> TemplateHoleMarks(std::size_t parameters) {
    TemplateArgument mark;
    mark.text = "?";
    return std::vector<TemplateArgument>(parameters, mark);
}

std::uint32_t TemplateSourceByte(const TemplateStatement& statement,
                                 std::span<const TemplateArgument> arguments,
                                 std::uint32_t bound_byte) {
    // Walks the holes as `BindTemplateStatement` does: `shift` is how far the
    // bound text has run ahead of the stored one.
    std::int64_t shift = 0;
    for (const TemplateStatement::Hole& hole : statement.holes) {
        const std::int64_t bound_at = static_cast<std::int64_t>(hole.at) + shift;
        // The literal and the space on each side of it.
        const std::int64_t literal =
            static_cast<std::int64_t>(arguments[hole.parameter].text.size()) + 2;
        if (bound_byte < bound_at) break;
        if (bound_byte < bound_at + literal) return statement.byte_offset + hole.at;
        shift += literal - static_cast<std::int64_t>(hole.length);
    }
    const std::int64_t stored = static_cast<std::int64_t>(bound_byte) - shift;
    const std::int64_t last = static_cast<std::int64_t>(statement.text.size());
    return statement.byte_offset + static_cast<std::uint32_t>(std::clamp<std::int64_t>(stored, 0, last));
}

std::string TemplateRefusalMessage(std::string_view message, const TemplateStatement& statement,
                                   std::span<const TemplateArgument> arguments,
                                   std::string_view of_what) {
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
        const std::uint32_t source =
            TemplateSourceByte(statement, arguments, static_cast<std::uint32_t>(byte));
        out.replace(digits, end - digits, std::to_string(source) + std::string(of_what));
        break;
    }
    return out;
}

StatusOr<std::vector<TemplateRow>> ListTemplates(catalog::Catalog& catalog,
                                                 storage::PageStore& store) {
    auto rows = ScanDeclarations(catalog, store, catalog::kSysTemplatesTable);
    if (!rows.ok()) return rows.status();
    std::vector<TemplateRow> out;
    out.reserve(rows.value().size());
    for (DeclarationRow& row : rows.value()) out.push_back(ToRow(std::move(row)));
    return out;
}

StatusOr<std::optional<TemplateRow>> FindTemplate(catalog::Catalog& catalog,
                                                  storage::PageStore& store,
                                                  std::string_view name) {
    auto found = FindDeclarationByName(catalog, store, catalog::kSysTemplatesTable, name);
    if (!found.ok()) return found.status();
    if (!found.value().has_value()) return std::optional<TemplateRow>();
    return std::optional<TemplateRow>(ToRow(std::move(*found.value())));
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
    auto dropped =
        DeleteDeclaration(catalog, store, wal, catalog::kSysTemplatesTable, kKind, name);
    return dropped.ok() ? Status::OK() : dropped.status();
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
