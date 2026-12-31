#include "kds/parser/plan_clause.hpp"

#include <array>
#include <cctype>
#include <charconv>

#include "kds/parser/lexer.hpp"

namespace kds::parser {

namespace {

bool SameWord(std::string_view a, std::string_view b) noexcept {
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0; i < a.size(); ++i) {
        if (std::tolower(static_cast<unsigned char>(a[i])) !=
            std::tolower(static_cast<unsigned char>(b[i]))) {
            return false;
        }
    }
    return true;
}

bool IsIdent(const Token& tok, std::string_view word) noexcept {
    return tok.type == TokenType::kIdent && SameWord(tok.text, word);
}

std::string At(std::uint32_t byte) { return " (byte " + std::to_string(byte) + ")"; }

struct ArmWord {
    PlanArm arm;
    std::string_view word;
};
constexpr std::array<ArmWord, 4> kArmWords{{{PlanArm::kTupleKey, "TUPLE_KEY"},
                                            {PlanArm::kIndex, "INDEX"},
                                            {PlanArm::kCabin, "CABIN"},
                                            {PlanArm::kScan, "SCAN"}}};

// The words that begin an item, or end a stored plan's variant: an index
// name is any other identifier after `INDEX`.
bool BeginsItem(const Token& tok) noexcept {
    return IsIdent(tok, "ORDER") || IsIdent(tok, "ACCESS") || IsIdent(tok, "BUILD") ||
           IsIdent(tok, "TRAIL") || IsIdent(tok, "VARIANT");
}

// `(<form>)` after `TUPLE_KEY` or `INDEX [name]` (FO-S2), the lexer standing
// on `(`: one of the arm's own forms.
Status ParseForm(Lexer& lexer, PlanItems::Access& access) {
    const Token open = lexer.Next();
    if (access.forbid) {
        return Status::InvalidArgument("a NOT pin takes no form: it rules out its whole class" +
                                       At(open.byte_offset));
    }
    const Token word = lexer.Next();
    const bool tuple_key = access.arm == PlanArm::kTupleKey;
    PlanForm form = PlanForm::kAny;
    if (IsIdent(word, "RANGE")) {
        form = tuple_key ? PlanForm::kRange : PlanForm::kIndexRange;
    } else if (tuple_key && IsIdent(word, "POINT")) {
        form = PlanForm::kPoint;
    } else if (tuple_key && IsIdent(word, "SET")) {
        form = PlanForm::kSet;
    } else if (!tuple_key && IsIdent(word, "PROBE")) {
        form = PlanForm::kProbe;
    } else if (!tuple_key && IsIdent(word, "ORDERED")) {
        form = PlanForm::kOrdered;
    } else if (!tuple_key && IsIdent(word, "SKIP")) {
        form = PlanForm::kSkip;
    } else if (tuple_key && IsIdent(word, "HOME")) {
        // A hashed key's home is tried by an index probe (DR-S3f), an arm of
        // the index class: no tuple key pin can be met by it (FO-S2's cut).
        return Status::NotImplemented(
            "TUPLE_KEY (HOME) is not implemented: a hashed key's home is tried by its index's "
            "probe" + At(word.byte_offset));
    } else {
        return Status::InvalidArgument(
            std::string(tuple_key ? "TUPLE_KEY's form is POINT, SET or RANGE"
                                  : "INDEX's form is PROBE, RANGE, ORDERED or SKIP") +
            At(word.byte_offset));
    }
    access.form = form;
    access.form_at = word.byte_offset;
    const Token close = lexer.Next();
    if (close.type != TokenType::kRParen) {
        return Status::InvalidArgument("a pin's form is one word in parentheses" +
                                       At(close.byte_offset));
    }
    return Status::OK();
}

// Whether `CAP` and its bound stand next. `cap` is an index's name anywhere
// but before a value: a placeholder there is a bound too, for `ParseCap` to
// refuse as one.
bool AtCap(Lexer& lexer) {
    if (!IsIdent(lexer.Peek(), "CAP")) return false;
    Lexer probe = lexer;  // as `AtPlanClause`
    probe.Next();
    switch (probe.Peek().type) {
        case TokenType::kIntLit:
        case TokenType::kNumLit:
        case TokenType::kStrLit:
        case TokenType::kParam:
        case TokenType::kNamedParam: return true;
        default: return false;
    }
}

Status NoSuchCap(const Token& bound) {
    return Status::InvalidArgument("CAP takes an integer from 1 to 4294967295, written in the plan" +
                                   At(bound.byte_offset));
}

// `CAP n` (PLAN-AG-001), the lexer standing on `CAP`.
Status ParseCap(Lexer& lexer, PlanItems::Access& access) {
    access.cap_at = lexer.Next().byte_offset;
    if (access.arm != PlanArm::kIndex || access.forbid) {
        return Status::InvalidArgument("CAP bounds what a pinned INDEX reads, and no other pin" +
                                       At(access.cap_at));
    }
    const Token bound = lexer.Next();
    const char* const end = bound.text.data() + bound.text.size();
    if (bound.type != TokenType::kIntLit ||
        std::from_chars(bound.text.data(), end, access.cap).ptr != end || access.cap == 0) {
        return NoSuchCap(bound);
    }
    return Status::OK();
}

// A relation's binding as a plan writes it: a name, or a view's inner
// relation by its view's path - `v.o`, `v.w.o` (DP-Q7) - `first` being its
// first name, already read. A `.` not followed by a name is refused there.
StatusOr<std::string> BindingPath(Lexer& lexer, const Token& first) {
    std::string path(first.text);
    while (lexer.Peek().type == TokenType::kDot) {
        lexer.Next();
        const Token next = lexer.Next();
        if (next.type != TokenType::kIdent) {
            return Status::InvalidArgument("a view's path names a relation after each '.'" +
                                           At(next.byte_offset));
        }
        path.append(".").append(next.text);
    }
    return path;
}

Status ParseOrder(Lexer& lexer, PlanItems& out) {
    const Token open = lexer.Next();
    if (open.type != TokenType::kLParen) {
        return Status::InvalidArgument("ORDER takes a parenthesised list of relations" +
                                       At(open.byte_offset));
    }
    out.has_order = true;
    out.order_at = open.byte_offset;
    while (true) {
        const Token relation = lexer.Next();
        if (relation.type != TokenType::kIdent) {
            return Status::InvalidArgument(
                "ORDER lists the statement's relations by alias, or by table name where it "
                "wrote none" + At(relation.byte_offset));
        }
        auto path = BindingPath(lexer, relation);
        if (!path.ok()) return path.status();
        out.order.push_back(std::move(path.value()));
        Token sep = lexer.Next();
        // `, *)`: the rest is the other sources' (FO-S2).
        if (sep.type == TokenType::kComma && lexer.Peek().type == TokenType::kStar) {
            lexer.Next();
            out.order_rest = true;
            sep = lexer.Next();
            if (sep.type != TokenType::kRParen) {
                return Status::InvalidArgument("'*' ends an ORDER list" + At(sep.byte_offset));
            }
        }
        if (sep.type == TokenType::kRParen) return Status::OK();
        if (sep.type != TokenType::kComma) {
            return Status::InvalidArgument("ORDER's relations are separated by ','" +
                                           At(sep.byte_offset));
        }
    }
}

// ACCESS <binding> [NOT] <arm> {, <binding> [NOT] <arm>} (CX-S3a).
Status ParseAccess(Lexer& lexer, PlanItems& out) {
    while (true) {
        PlanItems::Access access;
        const Token binding = lexer.Next();
        if (binding.type != TokenType::kIdent) {
            return Status::InvalidArgument("ACCESS names a relation of the statement, then its pin" +
                                           At(binding.byte_offset));
        }
        auto path = BindingPath(lexer, binding);
        if (!path.ok()) return path.status();
        access.binding = std::move(path.value());
        access.binding_at = binding.byte_offset;
        Token arm = lexer.Next();
        if (arm.type == TokenType::kKeyword && arm.kw == Keyword::kNot) {
            access.forbid = true;
            arm = lexer.Next();
        }
        const auto named =
            arm.type == TokenType::kIdent ? PlanArmFromName(arm.text) : std::nullopt;
        if (!named.has_value()) {
            return Status::InvalidArgument(
                "an ACCESS pin is TUPLE_KEY, INDEX [<name>], CABIN [(<column>)] or SCAN, or "
                "NOT before one of the first three" + At(arm.byte_offset));
        }
        access.arm = *named;
        if (access.forbid && access.arm == PlanArm::kScan) {
            return Status::InvalidArgument(
                "NOT SCAN is no pin: the walk is what every other arm falls back to" +
                At(arm.byte_offset));
        }
        // A pinned index may be named; a forbidden one is every index.
        if (access.arm == PlanArm::kIndex && lexer.Peek().type == TokenType::kIdent &&
            !BeginsItem(lexer.Peek()) && !AtCap(lexer)) {
            const Token index = lexer.Next();
            if (access.forbid) {
                return Status::InvalidArgument("NOT INDEX takes no name: it rules out every index" +
                                               At(index.byte_offset));
            }
            access.name = std::string(index.text);
            access.name_at = index.byte_offset;
        }
        if ((access.arm == PlanArm::kTupleKey || access.arm == PlanArm::kIndex) &&
            lexer.Peek().type == TokenType::kLParen) {
            if (Status s = ParseForm(lexer, access); !s.ok()) return s;
        }
        if (AtCap(lexer)) {
            if (Status s = ParseCap(lexer, access); !s.ok()) return s;
        }
        // A pinned Cabin may be named by the column it is on (CX-S3b): the
        // one spelling that admits a controller-made Cabin.
        if (access.arm == PlanArm::kCabin && lexer.Peek().type == TokenType::kLParen) {
            const Token open = lexer.Next();
            if (access.forbid) {
                return Status::InvalidArgument("NOT CABIN takes no name: it rules out every Cabin" +
                                               At(open.byte_offset));
            }
            const Token column = lexer.Next();
            // `()` and a list never closed are simply wrong; anything else
            // between the parentheses is a Cabin key this pin cannot name.
            const Token& after = lexer.Peek();
            if (column.type == TokenType::kRParen || column.type == TokenType::kEof ||
                (column.type == TokenType::kIdent && after.type == TokenType::kEof)) {
                return Status::InvalidArgument(
                    "CABIN (<column>) names the column its Cabin is on" +
                    At(column.type == TokenType::kIdent ? after.byte_offset : column.byte_offset));
            }
            if (column.type != TokenType::kIdent || after.type != TokenType::kRParen) {
                return Status::NotImplemented(
                    "a pin naming an expression or predicate Cabin is not implemented: "
                    "CABIN (<column>) names the Cabin on one column" + At(column.byte_offset));
            }
            lexer.Next();  // )
            access.name = std::string(column.text);
            access.name_at = column.byte_offset;
        }
        out.access.push_back(std::move(access));
        if (lexer.Peek().type != TokenType::kComma) return Status::OK();
        lexer.Next();
    }
}

// BUILD <binding> ON | OFF {, <binding> ON | OFF} (CX-S5).
Status ParseBuild(Lexer& lexer, PlanItems& out) {
    while (true) {
        PlanItems::Build build;
        const Token binding = lexer.Next();
        if (binding.type != TokenType::kIdent) {
            return Status::InvalidArgument("BUILD names a relation of the statement, then ON or OFF" +
                                           At(binding.byte_offset));
        }
        auto path = BindingPath(lexer, binding);
        if (!path.ok()) return path.status();
        build.binding = std::move(path.value());
        build.binding_at = binding.byte_offset;
        const Token word = lexer.Next();
        if (word.type == TokenType::kKeyword && word.kw == Keyword::kOn) {
            build.build = PlanBuild::kOn;
        } else if (IsIdent(word, "OFF")) {
            build.build = PlanBuild::kOff;
        } else {
            return Status::InvalidArgument("a BUILD pin is ON or OFF" + At(word.byte_offset));
        }
        out.builds.push_back(std::move(build));
        if (lexer.Peek().type != TokenType::kComma) return Status::OK();
        lexer.Next();
    }
}

}  // namespace

std::string_view PlanArmName(PlanArm arm) noexcept {
    for (const ArmWord& entry : kArmWords) {
        if (entry.arm == arm) return entry.word;
    }
    return "LADDER";
}

std::string_view PlanFormName(PlanForm form) noexcept {
    switch (form) {
        case PlanForm::kAny: return {};
        case PlanForm::kPoint: return "POINT";
        case PlanForm::kSet: return "SET";
        case PlanForm::kRange:
        case PlanForm::kIndexRange: return "RANGE";
        case PlanForm::kProbe: return "PROBE";
        case PlanForm::kOrdered: return "ORDERED";
        case PlanForm::kSkip: return "SKIP";
    }
    return {};
}

std::optional<PlanArm> PlanArmFromName(std::string_view word) noexcept {
    for (const ArmWord& entry : kArmWords) {
        if (SameWord(entry.word, word)) return entry.arm;
    }
    return std::nullopt;
}

Status ParsePlanItems(Lexer& lexer, PlanItems& out) {
    bool access_seen = false;
    bool build_seen = false;
    bool trail_seen = false;
    while (true) {
        const Token& head = lexer.Peek();
        const auto twice = [&](std::string_view word) {
            return Status::InvalidArgument("a plan states " + std::string(word) +
                                           " once: list every relation in the one item" +
                                           At(head.byte_offset));
        };
        Status s = Status::OK();
        if (IsIdent(head, "ORDER")) {
            if (out.has_order) return twice("ORDER");
            lexer.Next();
            s = ParseOrder(lexer, out);
        } else if (IsIdent(head, "ACCESS")) {
            if (access_seen) return twice("ACCESS");
            access_seen = true;
            lexer.Next();
            s = ParseAccess(lexer, out);
        } else if (IsIdent(head, "BUILD")) {
            if (build_seen) return twice("BUILD");
            build_seen = true;
            lexer.Next();
            s = ParseBuild(lexer, out);
        } else if (IsIdent(head, "TRAIL")) {
            if (trail_seen) return twice("TRAIL");
            trail_seen = true;
            out.trail_at = head.byte_offset;
            lexer.Next();
            const Token word = lexer.Next();
            if (word.type == TokenType::kKeyword && word.kw == Keyword::kOn) {
                out.trail = PlanTrail::kOn;
            } else if (IsIdent(word, "OFF")) {
                out.trail = PlanTrail::kOff;
            } else {
                return Status::InvalidArgument("TRAIL is ON or OFF" + At(word.byte_offset));
            }
        } else if (out.empty()) {
            return Status::InvalidArgument(
                "a plan states ORDER (...), ACCESS <relation> <pin>, BUILD <relation> ON | OFF or "
                "TRAIL ON | OFF" +
                At(head.byte_offset));
        } else {
            return Status::OK();
        }
        if (!s.ok()) return s;
    }
}

// No production takes a `?` right after a word `cap`, nor after that word's
// integer, whose digits a pasted value would continue (`CAP 5?`): either is a
// bound `CAP` wherever it stands.
Status CheckNoBoundCap(std::string_view sql) {
    Lexer lexer(sql);
    bool after_cap = false;
    for (Token tok = lexer.Next(); tok.type != TokenType::kEof && tok.type != TokenType::kError;
         tok = lexer.Next()) {
        if (after_cap && tok.type == TokenType::kParam) return NoSuchCap(tok);
        after_cap = IsIdent(tok, "CAP") || (after_cap && tok.type == TokenType::kIntLit);
    }
    return Status::OK();
}

bool AtPlanClause(Lexer& lexer) {
    if (!IsIdent(lexer.Peek(), "PLAN")) return false;
    // A second token of lookahead on a copy, whose reads feed the copy's
    // fingerprint alone; comments are skipped as the lexer skips them.
    Lexer probe = lexer;
    probe.Next();
    const Token& next = probe.Peek();
    return next.type == TokenType::kLParen || IsIdent(next, "STRICT");
}

StatusOr<PlanClause> ParsePlanClause(Lexer& lexer) {
    PlanClause clause;
    clause.byte_offset = lexer.Next().byte_offset;  // PLAN
    if (IsIdent(lexer.Peek(), "STRICT")) {
        lexer.Next();
        clause.strict = true;
    }
    const Token open = lexer.Next();
    if (open.type != TokenType::kLParen) {
        return Status::InvalidArgument("PLAN STRICT is followed by its items in parentheses" +
                                       At(open.byte_offset));
    }
    if (Status s = ParsePlanItems(lexer, clause.items); !s.ok()) return s;
    const Token close = lexer.Next();
    if (close.type != TokenType::kRParen) {
        return Status::InvalidArgument("a PLAN clause's items end at its ')'" +
                                       At(close.byte_offset));
    }
    return clause;
}

}  // namespace kds::parser
