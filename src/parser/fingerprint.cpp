#include "kds/parser/fingerprint.hpp"

#include "kds/parser/lexer.hpp"
#include "kds/parser/token.hpp"

namespace kds::parser {

namespace {

// FNV-1a, 64-bit. Chosen for what it does *not* do: no seed, no
// randomization, no dependence on word size or endianness (it consumes one
// byte at a time), and no library whose implementation may change under
// us. std::hash is disqualified outright - its output is not required to
// be stable across runs, let alone across builds, and this value goes on
// disk.
inline constexpr std::uint64_t kFnvOffsetBasis = 14695981039346656037ull;
inline constexpr std::uint64_t kFnvPrime = 1099511628211ull;

// ASCII-only lower-casing. Not std::tolower: that consults the locale, and
// a hash that depends on the server's locale is not a stable key.
constexpr char FoldAscii(char c) noexcept {
    return (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c;
}

class Fnv1a {
public:
    Fnv1a() = default;
    // Resumes from a state the caller is carrying. The accumulator holds
    // its two states as plain integers - it is a header type on the hot
    // path - and borrows this for each update.
    explicit Fnv1a(std::uint64_t state) noexcept : state_(state) {}

    void Byte(std::uint8_t b) noexcept {
        state_ ^= b;
        state_ *= kFnvPrime;
    }

    void Bytes(std::string_view s) noexcept {
        for (char c : s) Byte(static_cast<std::uint8_t>(c));
    }

    // Length-prefixed, so adjacent fields cannot bleed into each other:
    // without it the shapes `a bc` and `ab c` would hash identically once
    // the space between identifiers is gone. The separator has to be part
    // of the hashed stream, not part of the caller's discipline.
    void Field(std::string_view s) noexcept {
        Byte(static_cast<std::uint8_t>(s.size() & 0xFF));
        Byte(static_cast<std::uint8_t>((s.size() >> 8) & 0xFF));
        Bytes(s);
    }

    // The same field, case-folded as it is hashed.
    //
    // **Identical bytes to `Field(fold(s))`** - the fold is one-to-one on
    // bytes so the length prefix does not move - with no buffer, since this
    // runs once per identifier and keyword of every statement.
    void FoldedField(std::string_view s) noexcept {
        Byte(static_cast<std::uint8_t>(s.size() & 0xFF));
        Byte(static_cast<std::uint8_t>((s.size() >> 8) & 0xFF));
        for (char c : s) Byte(static_cast<std::uint8_t>(FoldAscii(c)));
    }

    std::uint64_t value() const noexcept { return state_; }

private:
    std::uint64_t state_ = kFnvOffsetBasis;
};

// Tags fed into the shape stream. The values are arbitrary, but changing
// one changes every pattern_id this build produces - so a change here is a
// format change and requires bumping `kFingerprintVersion`, which retires
// every stored pattern rather than letting a new hash resolve an old
// trail. One tag per token type the shape can contain, plus the two
// markers below.
enum class ShapeTag : std::uint8_t {
    kIdent = 1,
    kValue = 2,  // any bindable literal, and `?` - see kValue's note below
    kNull = 3,
    kLParen = 4,
    kRParen = 5,
    kComma = 6,
    kStar = 7,
    kEq = 8,
    kNeq = 9,
    kLt = 10,
    kLte = 11,
    kGt = 12,
    kGte = 13,
    // Appended by V04 with the `.` token, and by BJ-S2 below: each was a
    // kError before, so no stored hash contains one and appending needs no
    // version bump (fingerprint.hpp's bump rule).
    kDot = 14,
    // A `-` that fuses with a following digit is still a signed literal
    // (kValue), which keeps `WHERE x = -7` where it was (BJ-Q9 (a)).
    kPlus = 15,
    kMinus = 16,
    kSlash = 17,
    kPercent = 18,
    kConcat = 19,
    kDoubleColon = 20,
};

// Tags for the argument stream, distinguishing the literal's type. The
// shape deliberately cannot tell an int hole from a string hole (a bind
// parameter's type is unknown at parse); the argument stream can and must,
// or `= 1` and `= '1'` would share an arg_hash. Versioned exactly like the
// shape tags above.
enum class ArgTag : std::uint8_t {
    kInt = 1,
    kStr = 2,
};

// Whether `word` is `lower` case-insensitively. Folded as it compares, so
// no caller needs a buffer.
bool IsWord(std::string_view word, std::string_view lower) noexcept {
    if (word.size() != lower.size()) return false;
    for (std::size_t i = 0; i < word.size(); ++i) {
        if (FoldAscii(word[i]) != lower[i]) return false;
    }
    return true;
}

// Whether a statement whose first word is `word` has a pattern at all:
// `SELECT`, `INSERT`, `UPDATE` and, since DF-Q11 (a), `DELETE` - a word
// that joined without moving a stored hash (`fingerprint.hpp`'s bump rule).
// Everything else - CREATE, SET, SHOW, DESCRIBE, SYNC, PURGE, and any word
// this grammar does not know - reduces to nullopt.
//
// A list rather than a "not DDL" check: the safe default for an unknown
// leading keyword is *not patternable*, and an allow-list is the only
// shape that gets that right without being updated.
bool IsPatternableLeadingWord(std::string_view word) noexcept {
    return IsWord(word, "select") || IsWord(word, "insert") || IsWord(word, "update") ||
           IsWord(word, "delete");
}

bool ShapeTagOf(TokenType type, ShapeTag& out) noexcept {
    switch (type) {
        // A reserved word hashes as an identifier, tag and all: every
        // reserved word was an identifier to the lexer before it was
        // reserved (V04 and after), so any other tag would move every
        // stored pattern_id containing one - a format break for a lexer
        // change that altered no statement's meaning.
        case TokenType::kKeyword:
        case TokenType::kIdent: out = ShapeTag::kIdent; return true;
        // The convergence point: an int literal, a string literal, a `?`
        // and a `$param` all emit the same marker, which is what makes
        // `WHERE id = 42`, `WHERE id = ?` and `WHERE id = $x` one pattern.
        // `$param` is refused by every production (token.hpp); its arm
        // stays so the hash would not move if named binds (D4) land.
        //
        // kNumLit is in the group by the phase-2 rule (types.md TY3): a
        // bare `12.34` *is* the quoted `'12.34'`. Fusing `12.34` from
        // kIntLit/kDot/kIntLit moved only hashes no production accepts, so
        // no stored hash and no version bump (fingerprint.hpp's refinement).
        case TokenType::kIntLit:
        case TokenType::kNumLit:
        case TokenType::kStrLit:
        case TokenType::kParam:
        case TokenType::kNamedParam: out = ShapeTag::kValue; return true;
        case TokenType::kNullLit: out = ShapeTag::kNull; return true;
        case TokenType::kLParen: out = ShapeTag::kLParen; return true;
        case TokenType::kRParen: out = ShapeTag::kRParen; return true;
        case TokenType::kComma: out = ShapeTag::kComma; return true;
        case TokenType::kStar: out = ShapeTag::kStar; return true;
        case TokenType::kDot: out = ShapeTag::kDot; return true;
        case TokenType::kEq: out = ShapeTag::kEq; return true;
        case TokenType::kNeq: out = ShapeTag::kNeq; return true;
        case TokenType::kLt: out = ShapeTag::kLt; return true;
        case TokenType::kLte: out = ShapeTag::kLte; return true;
        case TokenType::kGt: out = ShapeTag::kGt; return true;
        case TokenType::kGte: out = ShapeTag::kGte; return true;
        case TokenType::kPlus: out = ShapeTag::kPlus; return true;
        case TokenType::kMinus: out = ShapeTag::kMinus; return true;
        case TokenType::kSlash: out = ShapeTag::kSlash; return true;
        case TokenType::kPercent: out = ShapeTag::kPercent; return true;
        case TokenType::kConcat: out = ShapeTag::kConcat; return true;
        case TokenType::kDoubleColon: out = ShapeTag::kDoubleColon; return true;
        // Not reachable: kSemicolon is skipped and kEof ends the walk
        // before either gets here, and kError has already returned.
        case TokenType::kSemicolon:
        case TokenType::kEof:
        case TokenType::kError: return false;
    }
    return false;
}

}  // namespace

// ---- The accumulator: the one implementation of the rules above ---------

void FingerprintAccumulator::Reset() noexcept {
    shape_ = kFnvOffsetBasis;
    args_ = kFnvOffsetBasis;
    list_args_ = kFnvOffsetBasis;
    list_literal_count_ = 0;
    fetch_ = kFnvOffsetBasis;
    literal_count_ = 0;
    param_count_ = 0;
    started_ = false;
    valid_ = false;
    complete_ = false;
    insert_head_ = false;
    first_group_closed_ = false;
    select_head_ = false;
    select_list_open_ = false;
    select_item_due_ = false;
    paren_depth_ = 0;
    plan_ = 0;
    plan_seen_ = false;
    plan_held_ = 0;
    plan_depth_ = 0;
    top_depth_ = 0;
}

void FingerprintAccumulator::Feed(const Token& tok) noexcept {
    if (complete_) return;

    if (!started_) {
        started_ = true;
        shape_ = kFnvOffsetBasis;
        args_ = kFnvOffsetBasis;
        list_args_ = kFnvOffsetBasis;

        // The leading word decides patternability, and it is the first
        // thing hashed, so two statement kinds can never share a shape
        // prefix.
        //
        // kIdent only: the three patternable words are unreserved, so a
        // statement opening with a reserved word (`NOT …`) is not
        // patternable - which is the same answer it got when that word
        // lexed as an identifier and failed the allow-list.
        if (tok.type != TokenType::kIdent) {
            complete_ = tok.type == TokenType::kEof;
            return;
        }
        if (!IsPatternableLeadingWord(tok.text)) return;

        // Remembered for BI5's suppression and fetch_id's window below.
        insert_head_ = IsWord(tok.text, "insert");
        select_head_ = IsWord(tok.text, "select");
        select_list_open_ = select_head_;
        select_item_due_ = select_head_;

        valid_ = true;
        Fnv1a shape(shape_);
        shape.Byte(static_cast<std::uint8_t>(ShapeTag::kIdent));
        shape.FoldedField(tok.text);
        shape_ = shape.value();
        // The leading SELECT is part of the fetch: the window opens after it.
        fetch_ = shape_;
        return;
    }

    if (tok.type == TokenType::kEof) {
        // A `PLAN` [`STRICT`] held to the end opened no clause.
        for (std::uint32_t i = 0; i < plan_held_ && valid_; ++i) FoldBody(held_[i]);
        plan_held_ = 0;
        complete_ = true;
        return;
    }
    if (!valid_) return;  // already decided this stream has no pattern

    // A statement that will not lex has no shape worth storing.
    if (tok.type == TokenType::kError) {
        valid_ = false;
        return;
    }

    // ---- The plan clause's window (FO-S1, FO-Q4) --------------------------
    //
    // A top-level `PLAN [STRICT] ( ... )` folds into `plan_id` and into
    // nothing else, so `pattern_id`, `fetch_id` and `arg_hash` are the
    // statement's without it, and no statement that runs without one moves
    // its hash. `PLAN` opens the window only before `(` or `STRICT (`, as the
    // parser reads it (`plan_clause.hpp`), so the word is held until the
    // next token says which: where it is not a clause, the held tokens fold
    // as they always did.
    if (plan_depth_ > 0) {
        FoldPlan(tok);
        if (tok.type == TokenType::kLParen) ++plan_depth_;
        if (tok.type == TokenType::kRParen) --plan_depth_;
        return;
    }
    if (plan_held_ > 0) {
        if (plan_held_ == 1 && tok.type == TokenType::kIdent && IsWord(tok.text, "strict")) {
            held_[plan_held_++] = tok;
            return;
        }
        if (tok.type == TokenType::kLParen) {
            plan_ = kFnvOffsetBasis;
            plan_seen_ = true;
            for (std::uint32_t i = 0; i < plan_held_; ++i) FoldPlan(held_[i]);
            FoldPlan(tok);
            plan_held_ = 0;
            plan_depth_ = 1;
            return;
        }
        const std::uint32_t held = plan_held_;
        plan_held_ = 0;
        for (std::uint32_t i = 0; i < held && valid_; ++i) FoldBody(held_[i]);
        if (!valid_) return;
    }
    // Never on an INSERT, which takes no clause: `INSERT INTO plan (a) ...`
    // names a table `plan`, and its tokens must keep folding as they did.
    if (!insert_head_ && top_depth_ == 0 && tok.type == TokenType::kIdent &&
        IsWord(tok.text, "plan")) {
        held_[0] = tok;
        plan_held_ = 1;
        return;
    }
    if (tok.type == TokenType::kLParen) ++top_depth_;
    if (tok.type == TokenType::kRParen && top_depth_ > 0) --top_depth_;
    FoldBody(tok);
}

void FingerprintAccumulator::FoldPlan(const Token& tok) noexcept {
    ShapeTag tag;
    if (!ShapeTagOf(tok.type, tag)) return;  // the parser refuses any such clause
    Fnv1a h(plan_);
    h.Byte(static_cast<std::uint8_t>(tag));
    if (tok.type == TokenType::kKeyword || tok.type == TokenType::kIdent) h.FoldedField(tok.text);
    // `CAP`'s bound: two bounds are two plans (PLAN-AG-001). No clause holding
    // an integer parsed before it, so no kept hash moves.
    if (tok.type == TokenType::kIntLit) h.Field(tok.text);
    plan_ = h.value();
}

void FingerprintAccumulator::FoldBody(const Token& tok) noexcept {
    // Skipped, not tagged: `SELECT * FROM t;` and `SELECT * FROM t` are one
    // pattern, and the parser treats the semicolon as optional too.
    if (tok.type == TokenType::kSemicolon) return;

    // ---- BI5: an INSERT's shape is its first row's ----------------------
    //
    // Past the first top-level paren group of an INSERT-headed stream,
    // values keep folding into arg_hash - they are arguments wherever they
    // sit - and everything else folds nothing, so `VALUES (1)` and
    // `VALUES (1), (2)` share a pattern_id and row count never fragments
    // sys.patterns (docs/spec/bulkinsert.md §2.4). Every hash this moves
    // belongs to a statement that parsed in no production - fingerprintable
    // but never storable - which is the fingerprint bump rule's permitted
    // second transition (the corpus header carries the argument).
    if (first_group_closed_) {
        switch (tok.type) {
            case TokenType::kIntLit: {
                Fnv1a args(args_);
                args.Byte(static_cast<std::uint8_t>(ArgTag::kInt));
                args.Field(tok.text);
                args_ = args.value();
                ++literal_count_;
                return;
            }
            case TokenType::kNumLit:
            case TokenType::kStrLit: {
                Fnv1a args(args_);
                args.Byte(static_cast<std::uint8_t>(ArgTag::kStr));
                args.Field(tok.text);
                args_ = args.value();
                ++literal_count_;
                return;
            }
            case TokenType::kParam:
            case TokenType::kNamedParam:
                ++param_count_;
                return;
            default:
                return;
        }
    }
    if (insert_head_) {
        if (tok.type == TokenType::kLParen) {
            ++paren_depth_;
        } else if (tok.type == TokenType::kRParen && paren_depth_ > 0 && --paren_depth_ == 0) {
            first_group_closed_ = true;
        }
    }

    // ---- fetch_id's window: the leading SELECT's select list -------------
    //
    // Closed by the `from` that ends the list, which is itself folded: the
    // window holds the select list and nothing else. `FROM` is unreserved,
    // so it arrives as kIdent, and a column may carry its name. The list is
    // `*` or items - a column, `rel.column`, or an aggregate over one - so
    // a column-named `from` sits either inside a call's parens (the depth)
    // or where an item begins: after the SELECT, a `,` or a `.`. The `from`
    // that ends the list is at depth 0 and follows an item's end instead.
    if (select_list_open_) {
        if (tok.type == TokenType::kLParen) {
            ++paren_depth_;
        } else if (tok.type == TokenType::kRParen) {
            if (paren_depth_ > 0) --paren_depth_;
        } else if (paren_depth_ == 0 && !select_item_due_ && tok.type == TokenType::kIdent &&
                   IsWord(tok.text, "from")) {
            select_list_open_ = false;
            list_args_ = args_;
            list_literal_count_ = literal_count_;
        }
        select_item_due_ = paren_depth_ == 0 &&
                           (tok.type == TokenType::kComma || tok.type == TokenType::kDot);
    }

    ShapeTag tag;
    if (!ShapeTagOf(tok.type, tag)) {
        valid_ = false;
        return;
    }

    // The shape's bytes for this token, folded into `pattern_id`'s state
    // and - outside the window of a SELECT - into `fetch_id`'s, so the two
    // can only differ by the tokens the window leaves out.
    //
    // Identifiers and keywords hash their folded text after the shared
    // kIdent tag - see ShapeTagOf(). A keyword left without its text would
    // collapse `WHERE id IN (…)` and `WHERE id AS (…)` onto one shape, as
    // well as moving both. Operators, punctuation, NULL and every value
    // marker are fully described by their tag.
    const bool named = tok.type == TokenType::kKeyword || tok.type == TokenType::kIdent;
    auto fold = [&](std::uint64_t& state) {
        Fnv1a h(state);
        h.Byte(static_cast<std::uint8_t>(tag));
        if (named) h.FoldedField(tok.text);
        state = h.value();
    };
    fold(shape_);
    if (select_head_ && !select_list_open_) fold(fetch_);

    // The argument stream, for the tokens that carry one.
    switch (tok.type) {
        case TokenType::kIntLit: {
            Fnv1a args(args_);
            args.Byte(static_cast<std::uint8_t>(ArgTag::kInt));
            args.Field(tok.text);
            args_ = args.value();
            ++literal_count_;
            break;
        }
        // One arm for both, and the sharing is the semantics: a bare
        // numeric is the quoted string of its spelling (token.hpp), and
        // `tok.text` carries the same characters for `12.34` and `'12.34'`
        // (the quotes are stripped at lexing). Identical tag, identical
        // field, identical arg_hash - the two spellings share a waystone
        // because they are one statement, not because they collide. In a
        // SET value they are not one statement (`1.5 || 'x'` is refused,
        // `'1.5' || 'x'` is not; BJ-Q3), and they still share a hash: an
        // UPDATE's trail is keyed by its WHERE and a refusal records none,
        // so no reader of the hash is told apart by the value.
        case TokenType::kNumLit:
        case TokenType::kStrLit: {
            Fnv1a args(args_);
            args.Byte(static_cast<std::uint8_t>(ArgTag::kStr));
            args.Field(tok.text);
            args_ = args.value();
            ++literal_count_;
            break;
        }
        case TokenType::kParam:
        case TokenType::kNamedParam:
            // Contributes to the shape and nothing else: a `?`'s value
            // arrives at BIND, and a `$param` is refused by every production.
            ++param_count_;
            break;
        default:
            break;
    }
}

std::optional<Fingerprint> FingerprintAccumulator::Result() const noexcept {
    // A prefix of a hash is not the hash of a prefix. A parse that stopped
    // early fed part of the stream, and answering with what it managed to
    // hash would hand back a plausible number for a statement nobody can
    // reproduce.
    if (!valid_ || !complete_) return std::nullopt;

    Fingerprint out;
    out.pattern_id = shape_;
    out.arg_hash = args_;
    out.literal_count = literal_count_;
    out.list_arg_hash = list_args_;
    out.list_literal_count = list_literal_count_;
    out.param_count = param_count_;
    out.fetch_id = select_head_ ? fetch_ : shape_;
    out.plan_id = plan_seen_ ? plan_ : 0;
    return out;
}

std::optional<Fingerprint> FingerprintOf(std::string_view sql) {
    // Driven through the accumulator rather than duplicating its walk: one
    // set of rules, two ways in. See fingerprint.hpp on why a second copy
    // would be a hazard rather than a convenience.
    Lexer lexer(sql);
    FingerprintAccumulator accumulator;
    for (;;) {
        Token tok = lexer.Next();
        const bool eof = tok.type == TokenType::kEof;
        accumulator.Feed(tok);
        if (eof) break;
    }
    return accumulator.Result();
}

std::uint64_t ArgumentHashOf(std::span<const StatementArgument> args,
                             std::uint64_t list_arg_hash) noexcept {
    // `Feed`'s argument arms, one argument at a time: the tag the token's
    // kind gives and the token's text as one field.
    Fnv1a hash(list_arg_hash);
    for (const StatementArgument& arg : args) {
        if (arg.kind == StatementArgument::Kind::kUnbound) continue;
        hash.Byte(static_cast<std::uint8_t>(arg.kind == StatementArgument::Kind::kInt
                                                ? ArgTag::kInt
                                                : ArgTag::kStr));
        hash.Field(arg.text);
    }
    return hash.value();
}

}  // namespace kds::parser
