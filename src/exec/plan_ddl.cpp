#include "kds/exec/plan_ddl.hpp"

#include <algorithm>
#include <utility>

#include "kds/exec/admin_plans.hpp"
#include "kds/parser/lexer.hpp"

namespace kds::exec {

namespace {

using parser::Token;
using parser::TokenType;

bool IsIdent(const Token& tok, std::string_view word) noexcept {
    return tok.type == TokenType::kIdent && SameName(tok.text, word);
}

std::string At(std::size_t byte) { return " (byte " + std::to_string(byte) + ")"; }
std::string At(const Token& tok) { return At(tok.byte_offset); }

// `<verb> PLAN <name>`, the head both statements share.
Status ParseHead(parser::Lexer& lexer, std::string_view verb, std::string& name,
                 std::size_t& name_at) {
    lexer.Next();  // the verb, which routed the statement here
    lexer.Next();  // PLAN
    const Token tok = lexer.Next();
    if (tok.type != TokenType::kIdent) {
        return Status::InvalidArgument(std::string(verb) + " PLAN takes a plan's name" + At(tok));
    }
    name = std::string(tok.text);
    name_at = tok.byte_offset;
    return Status::OK();
}

// `VARIANT <name> (WHEN <rule> | ELSE) ORDER (<binding>, ...)`, the lexer
// standing on `VARIANT`.
StatusOr<PlanVariantSpec> ParseVariant(parser::Lexer& lexer) {
    PlanVariantSpec variant;
    if (const Token head = lexer.Next(); !IsIdent(head, "VARIANT")) {
        return Status::InvalidArgument("expected VARIANT <name> WHEN <rule> | ELSE" + At(head));
    }
    const Token name = lexer.Next();
    if (name.type != TokenType::kIdent) {
        return Status::InvalidArgument("VARIANT takes a variant's name" + At(name));
    }
    variant.name = std::string(name.text);
    variant.name_at = name.byte_offset;
    const Token kind = lexer.Next();
    if (IsIdent(kind, "WHEN")) {
        auto rule = ParsePlanRule(lexer);
        if (!rule.ok()) return rule.status();
        variant.rule = std::move(rule.value());
    } else if (!IsIdent(kind, "ELSE")) {
        return Status::InvalidArgument("a variant is chosen by WHEN <rule> or by ELSE" + At(kind));
    }
    // The body is the plan grammar's one production (FO-R4), its join
    // order stated first.
    if (const Token& order = lexer.Peek(); !IsIdent(order, "ORDER")) {
        return Status::InvalidArgument("a variant states its join order: ORDER (<relation>, "
                                       "...)" + At(order));
    }
    parser::PlanItems items;
    if (Status s = parser::ParsePlanItems(lexer, items); !s.ok()) return s;
    // A variant's row holds its whole order and no trail (FO-S3): a stored
    // plan that dropped a word would enforce something other than what was
    // written. Its pins' forms it holds.
    if (items.order_rest) {
        return Status::NotImplemented("a variant states its whole join order: no '*'" +
                                      At(items.order_at));
    }
    if (items.trail != parser::PlanTrail::kDefault) {
        return Status::NotImplemented("a variant takes no TRAIL item" + At(items.trail_at));
    }
    SpecFromItems(items, variant);
    return variant;
}

// Every token of `line`, an unreadable character refused at its byte.
StatusOr<std::vector<Token>> LexAll(std::string_view line) {
    std::vector<Token> tokens;
    parser::Lexer lexer(line);
    for (Token tok = lexer.Next(); tok.type != TokenType::kEof; tok = lexer.Next()) {
        if (tok.type == TokenType::kError) {
            return Status::InvalidArgument("unreadable character" + At(tok));
        }
        tokens.push_back(tok);
    }
    return tokens;
}

// What may follow a statement's last clause: one `;`, then nothing.
Status ExpectEnd(parser::Lexer& lexer, std::string_view what) {
    Token tok = lexer.Next();
    if (tok.type == TokenType::kSemicolon) tok = lexer.Next();
    if (tok.type != TokenType::kEof) {
        return Status::InvalidArgument("nothing follows " + std::string(what) + At(tok));
    }
    return Status::OK();
}

}  // namespace

void SpecFromItems(const parser::PlanItems& items, PlanVariantSpec& out) {
    out.order = items.order;
    out.order_at = items.order_at;
    out.access.clear();
    for (const parser::PlanItems::Access& written : items.access) {
        PlanVariantSpec::Access access;
        access.binding = written.binding;
        access.binding_at = written.binding_at;
        access.pin.arm = static_cast<ArmPin::Arm>(written.arm);
        access.pin.forbid = written.forbid;
        access.pin.name = written.name;
        access.pin.form = static_cast<ArmPin::Form>(written.form);
        access.pin.cap = written.cap;
        access.name_at = written.name_at;
        access.cap_at = written.cap_at;
        out.access.push_back(std::move(access));
    }
    out.builds.clear();
    for (const parser::PlanItems::Build& written : items.builds) {
        out.builds.push_back({written.binding, written.binding_at,
                              static_cast<ArmPin::Build>(written.build)});
    }
}

Status CheckPinNames(const catalog::TableAccess& ta, const PlanVariantSpec::Access& access) {
    const ArmPin& pin = access.pin;
    if (pin.name.empty()) return Status::OK();
    const auto missing = [&](std::string_view what) {
        return Status::InvalidArgument("PLAN: relation '" + access.binding + "' has no " +
                                       std::string(what) + " '" + pin.name + "'" +
                                       At(access.name_at));
    };
    if (pin.arm == ArmPin::Arm::kIndex &&
        std::none_of(ta.indexes.begin(), ta.indexes.end(),
                     [&](const auto& ix) { return SameName(ix.name, pin.name); })) {
        return missing("index");
    }
    if (pin.arm == ArmPin::Arm::kCabin) {
        auto column = ta.schema.FindColumn(pin.name, static_cast<std::uint32_t>(access.name_at));
        if (!column.ok()) return column.status();
        if (column.value() == nullptr) return missing("column");
    }
    return Status::OK();
}

StatusOr<AdvisePlanStmt> ParseAdvisePlan(std::string_view line) {
    auto lexed = LexAll(line);
    if (!lexed.ok()) return lexed.status();
    const std::vector<Token>& tokens = lexed.value();
    // ADVISE PLAN FOR: tokens 0..2, the routing having read the first two.
    if (tokens.size() < 3 || !IsIdent(tokens[2], "FOR")) {
        return Status::InvalidArgument(
            "ADVISE PLAN is followed by FOR <select>" +
            At(tokens.size() > 2 ? tokens[2].byte_offset : line.size()));
    }
    std::size_t last = tokens.size();
    if (tokens.back().type == TokenType::kSemicolon) --last;
    if (last == 3) {
        return Status::InvalidArgument("ADVISE PLAN FOR takes a SELECT" + At(line.size()));
    }
    AdvisePlanStmt stmt;
    stmt.statement_at = tokens[3].byte_offset;
    stmt.statement_size =
        tokens[last - 1].byte_offset + tokens[last - 1].length - stmt.statement_at;
    return stmt;
}

StatusOr<CreatePlanStmt> ParseCreatePlan(std::string_view line) {
    CreatePlanStmt stmt;
    // Every token, so the statement's end can be found before anything
    // parses it.
    auto lexed = LexAll(line);
    if (!lexed.ok()) return lexed.status();
    const std::vector<Token>& tokens = lexed.value();
    {
        parser::Lexer head(line);
        if (Status s = ParseHead(head, "CREATE", stmt.name, stmt.name_at); !s.ok()) return s;
    }
    // CREATE PLAN <name> FOR: tokens 0..3.
    if (tokens.size() < 4 || !IsIdent(tokens[3], "FOR")) {
        return Status::InvalidArgument(
            "CREATE PLAN <name> is followed by FOR <select>" +
            At(tokens.size() > 3 ? tokens[3].byte_offset : line.size()));
    }
    std::size_t last = tokens.size();
    if (tokens.back().type == TokenType::kSemicolon) --last;
    // The statement's end: `AS SEARCHED` closing the command, or the first
    // variant head at depth 0.
    std::size_t clause = last;  // index of the first token past the statement
    if (last >= 6 && tokens[last - 2].type == TokenType::kKeyword &&
        tokens[last - 2].kw == parser::Keyword::kAs && IsIdent(tokens[last - 1], "SEARCHED")) {
        stmt.searched = true;
        clause = last - 2;
    } else {
        std::size_t depth = 0;
        for (std::size_t i = 4; i + 2 < last; ++i) {
            if (tokens[i].type == TokenType::kLParen) ++depth;
            if (tokens[i].type == TokenType::kRParen && depth > 0) --depth;
            if (depth == 0 && IsIdent(tokens[i], "VARIANT") &&
                tokens[i + 1].type == TokenType::kIdent &&
                (IsIdent(tokens[i + 2], "WHEN") || IsIdent(tokens[i + 2], "ELSE"))) {
                clause = i;
                break;
            }
        }
        if (clause == last) {
            return Status::InvalidArgument(
                "CREATE PLAN ... FOR <select> is followed by VARIANT <name> WHEN <rule> | "
                "ELSE ORDER (...), or by AS SEARCHED" + At(line.size()));
        }
    }
    if (clause == 4) {
        return Status::InvalidArgument("CREATE PLAN ... FOR takes a SELECT" +
                                       At(tokens[4].byte_offset));
    }
    stmt.statement_at = tokens[4].byte_offset;
    stmt.statement_size = tokens[clause - 1].byte_offset + tokens[clause - 1].length -
                          stmt.statement_at;
    if (stmt.searched) return stmt;

    // The variants, read from the command with everything before them
    // blanked, so every byte a refusal names is the command's own.
    std::string clauses(line);
    std::fill(clauses.begin(),
              clauses.begin() + static_cast<std::ptrdiff_t>(tokens[clause].byte_offset), ' ');
    parser::Lexer lexer(clauses);
    while (true) {
        auto variant = ParseVariant(lexer);
        if (!variant.ok()) return variant.status();
        for (const PlanVariantSpec& earlier : stmt.variants) {
            if (SameName(earlier.name, variant.value().name)) {
                return Status::InvalidArgument("the plan already has a variant named '" +
                                               variant.value().name + "'" +
                                               At(variant.value().name_at));
            }
        }
        const bool is_else = variant.value().rule.is_else();
        stmt.variants.push_back(std::move(variant.value()));
        if (is_else) break;
        if (stmt.variants.size() == kMaxPlanVariants) {
            return Status::Unsupported("a plan holds at most " +
                                       std::to_string(kMaxPlanVariants) +
                                       " variants, its ELSE among them" +
                                       At(lexer.Peek().byte_offset));
        }
        // CX-R4: the list ends in `ELSE`, so a statement no rule holds for
        // has a variant.
        if (const Token& next = lexer.Peek(); !IsIdent(next, "VARIANT")) {
            return Status::InvalidArgument(
                "a plan's last variant is VARIANT <name> ELSE ORDER (...): every statement "
                "must have one" + At(next));
        }
    }
    if (Status s = ExpectEnd(lexer, "a plan's ELSE variant"); !s.ok()) return s;
    return stmt;
}

std::size_t BindingPosition(const std::vector<std::string>& bindings, std::string_view binding) {
    for (std::size_t w = 0; w < bindings.size(); ++w) {
        if (SameName(bindings[w], binding)) return w;
    }
    return bindings.size();
}

std::string PlanWho(const PlanVariantSpec& spec) {
    return spec.name.empty() ? std::string("PLAN") : "variant '" + spec.name + "'";
}

StatusOr<CapturedOrder> ResolvePlanOrder(const std::vector<std::string>& bindings,
                                         const PlanVariantSpec& variant) {
    const auto refuse = [&](const std::string& what) {
        return Status::InvalidArgument(PlanWho(variant) + ": " + what + At(variant.order_at));
    };
    CapturedOrder order{};
    std::vector<bool> placed(bindings.size(), false);
    for (std::size_t k = 0; k < variant.order.size(); ++k) {
        const std::size_t position = BindingPosition(bindings, variant.order[k]);
        if (position == bindings.size()) {
            return refuse("ORDER names '" + variant.order[k] +
                          "', which the statement does not bind");
        }
        if (placed[position]) return refuse("ORDER names '" + variant.order[k] + "' twice");
        placed[position] = true;
        order[k] = static_cast<std::uint8_t>(position);
    }
    if (variant.order.size() != bindings.size()) {
        return refuse("ORDER names " + std::to_string(variant.order.size()) + " of the statement's " +
                      std::to_string(bindings.size()) + " relations; it must name each once");
    }
    return order;
}

StatusOr<PlanVariant> ResolvePlanVariant(const std::vector<std::string>& bindings,
                                         std::uint32_t arguments, const PlanVariantSpec& spec) {
    if (spec.rule.max_arg() > arguments) {
        return Status::InvalidArgument(
            "variant '" + spec.name + "' reads ARG(" + std::to_string(spec.rule.max_arg()) +
            "), and the statement has " + std::to_string(arguments) + " value position(s)" +
            At(spec.name_at));
    }
    auto order = ResolvePlanOrder(bindings, spec);
    if (!order.ok()) return order.status();
    PlanVariant variant{spec.name, spec.rule, order.value(), {}};
    if (!spec.access.empty() || !spec.builds.empty()) variant.access.resize(bindings.size());
    const auto unbound = [&](std::string_view clause, const std::string& binding,
                             std::size_t at) {
        return Status::InvalidArgument(PlanWho(spec) + ": " + std::string(clause) +
                                       " names '" + binding +
                                       "', which the statement does not bind" + At(at));
    };
    for (const PlanVariantSpec::Access& access : spec.access) {
        const std::size_t position = BindingPosition(bindings, access.binding);
        if (position == bindings.size()) {
            return unbound("ACCESS", access.binding, access.binding_at);
        }
        if (variant.access[position].arm != ArmPin::Arm::kLadder) {
            return Status::InvalidArgument(PlanWho(spec) + ": ACCESS pins '" +
                                           access.binding + "' twice" + At(access.binding_at));
        }
        variant.access[position] = access.pin;
    }
    for (const PlanVariantSpec::Build& build : spec.builds) {
        const std::size_t position = BindingPosition(bindings, build.binding);
        if (position == bindings.size()) return unbound("BUILD", build.binding, build.binding_at);
        ArmPin& pin = variant.access[position];
        if (pin.build != ArmPin::Build::kLadder) {
            return Status::InvalidArgument(PlanWho(spec) + ": BUILD pins '" +
                                           build.binding + "' twice" + At(build.binding_at));
        }
        // The build is a walk's annotation: a pin holding the step to a
        // keyed class leaves it none to take.
        if (build.build == ArmPin::Build::kOn && pin.keyed()) {
            return Status::InvalidArgument(
                PlanWho(spec) + ": BUILD " + build.binding + " ON is the walk's, and '" +
                build.binding + "' is pinned to " + std::string(ArmName(pin.arm)) +
                At(build.binding_at));
        }
        pin.build = build.build;
    }
    return variant;
}

std::string PlanAccessText(const std::vector<ArmPin>& access,
                           const std::vector<std::string>& bindings) {
    std::string out;
    for (std::size_t w = 0; w < access.size() && w < bindings.size(); ++w) {
        const ArmPin& pin = access[w];
        if (pin.arm == ArmPin::Arm::kLadder) continue;
        out.append(out.empty() ? " ACCESS " : ", ").append(bindings[w]);
        out.append(pin.forbid ? " NOT " : " ").append(ArmName(pin.arm));
        if (!pin.name.empty()) {
            if (pin.arm == ArmPin::Arm::kCabin) {
                out.append(" (").append(pin.name).append(")");
            } else {
                out.append(" ").append(pin.name);
            }
        }
        if (const std::string_view form =
                parser::PlanFormName(static_cast<parser::PlanForm>(pin.form));
            !form.empty()) {
            out.append(" (").append(form).append(")");
        }
        if (pin.cap != 0) out.append(" CAP ").append(std::to_string(pin.cap));
    }
    bool first_build = true;
    for (std::size_t w = 0; w < access.size() && w < bindings.size(); ++w) {
        if (access[w].build == ArmPin::Build::kLadder) continue;
        out.append(first_build ? " BUILD " : ", ").append(bindings[w]);
        out.append(" ").append(BuildName(access[w].build));
        first_build = false;
    }
    return out;
}

StatusOr<AlterPlanStmt> ParseAlterPlan(std::string_view line) {
    AlterPlanStmt stmt;
    parser::Lexer lexer(line);
    if (Status s = ParseHead(lexer, "ALTER", stmt.name, stmt.name_at); !s.ok()) return s;
    const Token action = lexer.Next();
    if (IsIdent(action, "ENABLE") || IsIdent(action, "DISABLE")) {
        stmt.action = IsIdent(action, "ENABLE") ? AlterPlanStmt::Action::kEnable
                                                : AlterPlanStmt::Action::kDisable;
        if (Status s = ExpectEnd(lexer, "ALTER PLAN's " + std::string(action.text)); !s.ok()) {
            return s;
        }
        return stmt;
    }
    if (!IsIdent(action, "REPLACE")) {
        return Status::InvalidArgument(
            "ALTER PLAN takes ENABLE, DISABLE or REPLACE VARIANT" + At(action));
    }
    stmt.action = AlterPlanStmt::Action::kReplaceVariant;
    auto variant = ParseVariant(lexer);
    if (!variant.ok()) return variant.status();
    stmt.variant = std::move(variant.value());
    if (Status s = ExpectEnd(lexer, "the replaced variant"); !s.ok()) return s;
    return stmt;
}

}  // namespace kds::exec
