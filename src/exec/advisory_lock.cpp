#include "kds/exec/advisory_lock.hpp"

#include <charconv>
#include <limits>
#include <string>

#include "kds/exec/plan_rule.hpp"
#include "kds/parser/lexer.hpp"

namespace kds::exec {

namespace {

using parser::Token;
using parser::TokenType;

bool IsIdent(const Token& tok, std::string_view word) noexcept {
    return tok.type == TokenType::kIdent && SameName(tok.text, word);
}

std::string At(const Token& tok) { return " (byte " + std::to_string(tok.byte_offset) + ")"; }

Status Expected(std::string_view what, const Token& tok) {
    return Status::InvalidArgument(
        "expected " + std::string(what) + At(tok) +
        ": LOCK ADVISORY <class>, <id> [SHARED | EXCLUSIVE] [WAIT <n> MS | IF AVAILABLE]");
}

// The next token as an integer of type `T`. Read from the token's text, sign
// included: `Token::int_val` wraps past 64 bits.
template <typename T>
StatusOr<T> ParseInteger(parser::Lexer& lexer, std::string_view what) {
    const Token tok = lexer.Next();
    if (tok.type != TokenType::kIntLit) {
        return Expected(std::string(what) + ", an integer literal", tok);
    }
    T value = 0;
    const char* end = tok.text.data() + tok.text.size();
    if (std::from_chars(tok.text.data(), end, value).ec != std::errc()) {
        return Status::OutOfRange(std::string(what) + " " + std::string(tok.text) +
                                  " is outside [" +
                                  std::to_string(std::numeric_limits<T>::min()) + ", " +
                                  std::to_string(std::numeric_limits<T>::max()) + "]" + At(tok));
    }
    return value;
}

}  // namespace

StatusOr<AdvisoryLockStmt> ParseAdvisoryLock(std::string_view line, std::uint64_t max_wait_ms) {
    parser::Lexer lexer(line);
    lexer.Next();  // LOCK, which routed the statement here
    lexer.Next();  // ADVISORY

    AdvisoryLockStmt stmt;
    auto cls = ParseInteger<std::int32_t>(lexer, "the class");
    if (!cls.ok()) return cls.status();
    stmt.cls = cls.value();
    if (const Token comma = lexer.Next(); comma.type != TokenType::kComma) {
        return Expected("`,` and the id after the class", comma);
    }
    auto id = ParseInteger<std::int64_t>(lexer, "the id");
    if (!id.ok()) return id.status();
    stmt.id = id.value();

    if (IsIdent(lexer.Peek(), "SHARED") || IsIdent(lexer.Peek(), "EXCLUSIVE")) {
        stmt.shared = IsIdent(lexer.Next(), "SHARED");
    }

    if (IsIdent(lexer.Peek(), "WAIT")) {
        lexer.Next();
        const Token number = lexer.Next();
        if (number.type != TokenType::kIntLit) {
            return Expected("the milliseconds of WAIT, an integer literal", number);
        }
        // The unit is written: a bare number reads as seconds elsewhere.
        if (const Token unit = lexer.Next(); !IsIdent(unit, "MS")) {
            return Expected("MS after the number of WAIT", unit);
        }
        std::uint64_t ms = 0;
        const char* end = number.text.data() + number.text.size();
        if (std::from_chars(number.text.data(), end, ms).ec != std::errc() || ms < 1 ||
            ms > max_wait_ms) {
            return Status::OutOfRange("the milliseconds of WAIT " + std::string(number.text) +
                                      " are outside [1, " + std::to_string(max_wait_ms) + "]" +
                                      At(number) +
                                      ": txn_lifetime_ceiling_ms is the longest wait, and an ask "
                                      "that does not wait is IF AVAILABLE");
        }
        stmt.wait_ms = ms;
    } else if (IsIdent(lexer.Peek(), "IF")) {
        lexer.Next();
        if (const Token word = lexer.Next(); !IsIdent(word, "AVAILABLE")) {
            return Expected("AVAILABLE after IF", word);
        }
        stmt.if_available = true;
    }

    if (lexer.Peek().type == TokenType::kSemicolon) lexer.Next();
    if (const Token rest = lexer.Next(); rest.type != TokenType::kEof) {
        return Expected("the end of the statement", rest);
    }
    return stmt;
}

}  // namespace kds::exec
