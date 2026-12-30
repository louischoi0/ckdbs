// **A SET expression is typed at compile** (BJ-S3, BJ-R3, BJ-R4, BJ-R5,
// BJ-Q2 (b), BJ-Q3).
//
// Each cell runs its statement over a WHERE that matches no row: one whose
// expression types answers `UPDATED 0`, and one that does not is refused for
// what is wrong with it. The point is the second kind: a mistyped expression
// is refused whether or not a row matches, naming both types and the byte.
// Evaluation, over rows that do match, is `set_expr_eval_test.cpp`.

#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "kds/bootstrap/bootstrap.hpp"
#include "kds/exec/set_expr.hpp"
#include "kds/parser/kept_parse.hpp"
#include "kds/server/command_dispatcher.hpp"
#include "kds/storage/in_memory_page_store.hpp"

namespace kds::server {
namespace {

class SetExprTypingTest : public ::testing::Test {
protected:
    void SetUp() override {
        auto boot = bootstrap::BootstrapDatabase(store_, 1000);
        ASSERT_TRUE(boot.ok()) << boot.status().message();
        boot_.emplace(std::move(boot.value()));
        dispatcher_.emplace(boot_->superblock, boot_->catalog, store_);
        const std::string created = Run(
            "CREATE TABLE t (id int64, i8 int8, i32 int32, i64 int64, u uint64, "
            "d decimal(10,2), e decimal(10,2), w decimal(12,4), s varchar, c char(8), "
            "dt date, ts timestamp, n int64 NULL)");
        ASSERT_EQ(created.substr(0, 7), "CREATED") << created;
        ASSERT_EQ(Run("INSERT INTO t VALUES (1, 1, 1, 1, 1, '1.00', '1.00', '1.0000', 'x', 'y', "
                      "'2026-01-01', '2026-01-01 00:00:00', NULL)")
                      .substr(0, 8),
                  "INSERTED");
    }

    std::string Run(const std::string& line) { return dispatcher_->Dispatch(line).response; }

    // The statement typed: it ran over a WHERE that matches no row, so the
    // answer is `UPDATED 0` and nothing was evaluated or written. Typing is
    // judged at compile, whether or not a row matches.
    bool Types(const std::string& set) {
        return Run("UPDATE t SET " + set + " WHERE id = 999").rfind("UPDATED 0", 0) == 0;
    }
    // The refusal, or the empty string when the statement typed.
    std::string Refusal(const std::string& set) {
        const std::string out = Run("UPDATE t SET " + set + " WHERE id = 999");
        return out.rfind("UPDATED 0", 0) == 0 ? "" : out;
    }

    storage::InMemoryPageStore store_{kFirstUserPageId};
    std::optional<bootstrap::BootstrapResult> boot_;
    std::optional<CommandDispatcher> dispatcher_;
};

// Two trees, node for node: what an evaluation reads of each.
void ExpectSameTree(const exec::TypedSetExpr& a, const exec::TypedSetExpr& b,
                    const std::string& what) {
    EXPECT_EQ(a.kind, b.kind) << what;
    EXPECT_EQ(a.op, b.op) << what;
    EXPECT_EQ(a.type.kind, b.type.kind) << what;
    EXPECT_EQ(a.type.type_val, b.type.type_val) << what;
    EXPECT_EQ(a.type.len, b.type.len) << what;
    EXPECT_EQ(a.byte_offset, b.byte_offset) << what;
    EXPECT_EQ(a.op_byte_offset, b.op_byte_offset) << what;
    EXPECT_EQ(a.column_no, b.column_no) << what;
    EXPECT_EQ(a.function, b.function) << what;
    EXPECT_EQ(a.places, b.places) << what;
    EXPECT_EQ(a.literal.byte_offset, b.literal.byte_offset) << what;
    const parser::AstValue& x = a.bound != nullptr ? *a.bound : a.literal;
    const parser::AstValue& y = b.bound != nullptr ? *b.bound : b.literal;
    EXPECT_EQ(x.type, y.type) << what;
    EXPECT_EQ(x.int_val, y.int_val) << what;
    EXPECT_EQ(x.str_val, y.str_val) << what;
    EXPECT_EQ(x.raw_int_text, y.raw_int_text) << what;
    EXPECT_EQ(x.scale, y.scale) << what;
    EXPECT_EQ(x.dec_hi, y.dec_hi) << what;
    ASSERT_EQ(a.lhs == nullptr, b.lhs == nullptr) << what;
    ASSERT_EQ(a.rhs == nullptr, b.rhs == nullptr) << what;
    if (a.lhs != nullptr) ExpectSameTree(*a.lhs, *b.lhs, what);
    if (a.rhs != nullptr) ExpectSameTree(*a.rhs, *b.rhs, what);
    ASSERT_EQ(a.args.size(), b.args.size()) << what;
    for (std::size_t i = 0; i < a.args.size(); ++i) ExpectSameTree(*a.args[i], *b.args[i], what);
}

// **A rebound tree is the tree typing gives** (`exec/kept_write.hpp`): every
// form an expression takes, typed with one value and rebound to each other
// one, against the expression typed whole with it. Where typing refuses, the
// rebind serves nothing.
TEST_F(SetExprTypingTest, AReboundTreeIsWhatTypingWithItsValuesGives) {
    auto oid = boot_->catalog.ResolveRelation("", "t", catalog::kNamespacePublic, 0, nullptr);
    ASSERT_TRUE(oid.ok()) << oid.status().message();
    auto access = boot_->catalog.InitTableAccess(oid.value());
    ASSERT_TRUE(access.ok()) << access.status().message();
    const catalog::TableAccess& ta = *access.value();
    const char* const sets[] = {
        "i8 = i8 + ?", "i32 = i32 * 2 - ?", "i64 = ? + 1", "i64 = -(?)", "i64 = - ( ? + i64 )",
        "u = u + ?", "u = ? / 2", "d = d + ?", "d = d * ?", "d = ? * d", "d = ? * ? + d",
        "d = CAST(d / ? AS decimal(10,2))", "d = CAST(? / d AS decimal(10,2))",
        "d = CAST(? AS decimal(10,2))", "s = CAST(? AS varchar)", "i64 = CAST(? AS int64)",
        "d = CAST(? + d AS decimal(10,2))", "d = ROUND(d / 3, ?)", "d = ROUND(?, 2) + d",
        "i64 = CASE WHEN i64 > ? THEN 1 ELSE i64 END", "i64 = CASE WHEN ? > 1 THEN ? ELSE 2 END",
        "i64 = CASE (?) WHEN 1 THEN 10 WHEN 2 THEN ? ELSE i64 END",
        "d = CASE WHEN i64 = 1 THEN ? ELSE d END", "d = COALESCE(?, d)", "i64 = GREATEST(i64, ?, 3)",
        "n = NULLIF(n, ?)", "s = s || ?", "s = ? || 'x'", "s = SUBSTRING(? || s, 1, ?)",
        "s = CASE WHEN s = ? THEN 'a' ELSE s END", "s = CASE WHEN s < ? THEN ? ELSE s END",
        "i64 = CASE WHEN ? IS NULL THEN 1 ELSE 2 END", "dt = dt + ?", "dt = DATE(?)",
        "dt = CASE WHEN dt > ? THEN dt ELSE dt END", "ts = COALESCE(?, ts)",
        "w = w + ? - ?", "i32 = CAST(LENGTH(?) AS int32)", "c = UPPER(?)", "d = ABS(?) + d",
        "d = SIGN(?) * d", "ts = CASE WHEN ts < NOW() THEN ? ELSE ts END"};
    const std::string literals[] = {
        "5", "-3", "0", "300", "9223372036854775807", "99999999999999999999", "1.5", "-2.25",
        "10.125", "123456789012.5", "'x'", "''", "'12'", "'2026-01-02'", "'2026-01-02 03:04:05'",
        "'a longer string than any inline buffer holds'"};
    std::size_t rebound = 0;
    std::size_t declined = 0;
    for (const std::string set : sets) {
        auto kept = parser::KeptParse::Of("UPDATE t SET " + set + " WHERE id = 1");
        ASSERT_TRUE(kept.has_value()) << set;
        const parser::Assignment& a =
            std::get<parser::UpdateStmt>(kept->statement()).assignments.at(0);
        if (a.expr == nullptr) continue;
        auto target = ta.schema.FindColumn(a.col_name, a.byte_offset);
        ASSERT_TRUE(target.ok());
        ASSERT_NE(target.value(), nullptr) << set;
        const auto typed = [&](const std::vector<parser::HoleValue>& holes) {
            return exec::TypeSetExpression(ta, *a.expr, *target.value(), nullptr, &holes);
        };
        // Every hole one literal, and - where there are two - the next one too.
        const auto holes_of = [&](std::size_t at, std::size_t step) {
            std::vector<parser::HoleValue> out;
            for (std::uint32_t h = 0; h < kept->holes(); ++h) {
                out.push_back(
                    parser::HoleValueOfLiteral(literals[(at + h * step) % std::size(literals)])
                        .value());
            }
            return out;
        };
        for (std::size_t from = 0; from < std::size(literals); ++from) {
            for (const std::size_t step : {0, 1}) {
                const auto first = holes_of(from, step);
                auto tree = typed(first);
                if (!tree.ok()) continue;
                std::vector<exec::HoleLeaf> leaves;
                if (!exec::CollectHoleLeaves(*a.expr, *tree.value(), first, &leaves)) {
                    ++declined;
                    continue;
                }
                for (std::size_t to = 0; to < std::size(literals); ++to) {
                    for (const std::size_t next : {0, 1}) {
                        const auto second = holes_of(to, next);
                        const bool served = exec::RebindHoleLeaves(leaves, second);
                        auto fresh = typed(second);
                        const std::string what =
                            set + " from " + literals[from] + " to " + literals[to];
                        if (!fresh.ok()) EXPECT_FALSE(served) << what;
                        if (!served) continue;
                        ASSERT_TRUE(fresh.ok()) << what << ": " << fresh.status().message();
                        ExpectSameTree(*tree.value(), *fresh.value(), what);
                        ++rebound;
                    }
                }
                // A leaf that refused a value takes the next one all the same.
                ASSERT_TRUE(exec::RebindHoleLeaves(leaves, first)) << set;
                auto again = typed(first);
                ASSERT_TRUE(again.ok());
                ExpectSameTree(*tree.value(), *again.value(), set);
            }
        }
    }
    EXPECT_GT(rebound, 500u);
    EXPECT_GT(declined, 5u);  // ROUND's places, a CAST of a bare numeric
}

TEST_F(SetExprTypingTest, AMistypedExpressionIsRefusedEvenWhenNoRowMatches) {
    // §1.3: today a mistyped bare literal answers `UPDATED 0` over a WHERE
    // that matches nothing. An expression is typed at compile instead.
    const std::string out = Run("UPDATE t SET i32 = i32 + i64 WHERE id = 999");
    EXPECT_NE(out.find("int32 and int64"), std::string::npos) << out;
    EXPECT_EQ(out.find("UPDATED"), std::string::npos) << out;
}

TEST_F(SetExprTypingTest, SameTypeOperandsType) {
    EXPECT_TRUE(Types("i64 = i64 + 1"));
    EXPECT_TRUE(Types("i32 = i32 * i32 - 7"));
    EXPECT_TRUE(Types("i8 = i8 % 3"));
    EXPECT_TRUE(Types("u = u / 2 + u"));
    EXPECT_TRUE(Types("d = d + e - d"));
    EXPECT_TRUE(Types("i64 = -i64"));
    EXPECT_TRUE(Types("d = +d"));
}

TEST_F(SetExprTypingTest, TheTwoWidthsOfOneFamilyAreTwoTypes) {
    // BJ-Q2 (b), adopted over (a): W3's letter.
    const std::string r = Refusal("i64 = i32 + i64");
    EXPECT_NE(r.find("int32 and int64"), std::string::npos) << r;
    EXPECT_NE(r.find("no implicit conversion"), std::string::npos) << r;
    EXPECT_NE(Refusal("d = d + w").find("decimal(10,2) and decimal(12,4)"), std::string::npos);
}

TEST_F(SetExprTypingTest, TheExpressionMustBeItsTargetsType) {
    const std::string r = Refusal("i64 = i32 + 1");
    EXPECT_NE(r.find("the expression is int32 but column 'i64' is int64"), std::string::npos) << r;
    EXPECT_NE(r.find("CAST is the only one"), std::string::npos) << r;
    EXPECT_NE(Refusal("u = i64 + 1").find("is int64 but column 'u' is uint64"), std::string::npos);
}

TEST_F(SetExprTypingTest, ALiteralTakesTheTypeItsContextGives) {
    EXPECT_TRUE(Types("i8 = i8 + 100"));
    EXPECT_TRUE(Types("d = d + 1")) << "an integer literal beside a decimal is that decimal's";
    EXPECT_TRUE(Types("d = 2 * d"));
    EXPECT_TRUE(Types("i64 = 1 + 2"));
    EXPECT_TRUE(Types("u = 18446744073709551615 - u"));
    EXPECT_TRUE(Types("d = d + 1.5"));
}

TEST_F(SetExprTypingTest, ALiteralThatDoesNotFitIsAPositionedCompileError) {
    const std::string sql = "UPDATE t SET i8 = i8 + 300 WHERE id = 999";
    const std::string out = Run(sql);
    EXPECT_NE(out.find("byte " + std::to_string(sql.find("300"))), std::string::npos) << out;
    EXPECT_EQ(out.find("UPDATED"), std::string::npos) << out;
    // A scale the decimal cannot hold is refused, never rounded (TY6).
    EXPECT_NE(Refusal("d = d + 1.555").find("byte"), std::string::npos);
}

TEST_F(SetExprTypingTest, ALiteralOfAnotherFamilyIsRefused) {
    EXPECT_NE(Refusal("i64 = i64 + 'x'").find("string literal cannot be used as int64"),
              std::string::npos);
    EXPECT_NE(Refusal("i64 = i64 + 1.5").find("numeric literal cannot be used as int64"),
              std::string::npos);
    EXPECT_NE(Refusal("s = s || 1").find("integer literal cannot be used as varchar"),
              std::string::npos);
}

TEST_F(SetExprTypingTest, ADecimalProductAddsScalesAndMustBeNarrowedToItsTarget) {
    // BJ-Q3 (a): an implicit narrowing is refused, `*` of two decimals adds
    // the scales, and `price * 2` keeps the decimal's own.
    const std::string r = Refusal("d = d * e");
    EXPECT_NE(r.find("decimal(20,4) but column 'd' is decimal(10,2)"), std::string::npos) << r;
    EXPECT_TRUE(Types("d = d * 2"));
    EXPECT_NE(Refusal("d = d * i64").find("decimal(10,2) and int64"), std::string::npos)
        << "only a literal scales a decimal; an int64 column is another type";
    // A quotient has the dividend's scale and 16 more places, and ROUND or
    // CAST is how the client narrows it (BJ-Q3 (a)).
    EXPECT_NE(Refusal("d = d / 2").find("decimal(26,18) but column 'd' is decimal(10,2)"),
              std::string::npos);
    EXPECT_NE(Refusal("d = d / e").find("but column 'd' is decimal(10,2)"), std::string::npos);
    EXPECT_TRUE(Types("d = ROUND(d / 3, 2)")) << Refusal("d = ROUND(d / 3, 2)");
    EXPECT_TRUE(Types("d = CAST(d / e AS decimal(10, 2))"));
}

// A dividend is never a scalar: an integer literal over a decimal takes the
// divisor's type, as `2.00 / d` does, and the quotient is that decimal's.
TEST_F(SetExprTypingTest, AnIntegerLiteralOverADecimalTakesTheDivisorsType) {
    EXPECT_NE(Refusal("d = 2 / d").find("decimal(28,18) but column 'd' is decimal(10,2)"),
              std::string::npos)
        << Refusal("d = 2 / d");
    EXPECT_EQ(Refusal("d = 2 / d"), Refusal("d = 2.00 / d"));
    EXPECT_TRUE(Types("d = ROUND(2 / d, 2)")) << Refusal("d = ROUND(2 / d, 2)");
    EXPECT_TRUE(Types("w = ROUND(-3 / w, 4)")) << Refusal("w = ROUND(-3 / w, 4)");
    EXPECT_TRUE(Types("d = ROUND(NULL / d, 2)")) << Refusal("d = ROUND(NULL / d, 2)");
    // A literal the divisor's type cannot hold is refused where it is written.
    EXPECT_FALSE(Refusal("d = ROUND(100000000 / d, 2)").empty());
    // Only a literal: an int64 column is another type, as under `*`.
    EXPECT_NE(Refusal("d = ROUND(i64 / d, 2)").find("int64 and decimal(10,2)"), std::string::npos);
    // A divisor literal is still the scalar it was.
    EXPECT_NE(Refusal("d = d / 2").find("decimal(26,18)"), std::string::npos);
}

TEST_F(SetExprTypingTest, TextConcatenatesAcrossVarcharAndChar) {
    EXPECT_TRUE(Types("s = s || 'x' || c"));
    EXPECT_TRUE(Types("c = s || c")) << "varchar and char are one family; the length is a row's check";
    EXPECT_NE(Refusal("s = s || i64").find("varchar and int64"), std::string::npos);
    EXPECT_NE(Refusal("i64 = s || s").find("is varchar but column 'i64' is int64"),
              std::string::npos);
}

TEST_F(SetExprTypingTest, ArithmeticOnTextBoolDateAndTimestampIsRefused) {
    EXPECT_NE(Refusal("s = s + 1").find("integer literal cannot be used as varchar"),
              std::string::npos);
    EXPECT_NE(Refusal("s = s + s").find("operator + cannot apply to varchar and varchar"),
              std::string::npos);
    EXPECT_NE(Refusal("s = -s").find("operator -"), std::string::npos);
    EXPECT_TRUE(Types("dt = dt + 1")) << "a date and a number of days (BJ-Q4)";
    EXPECT_NE(Refusal("dt = dt * 2").find("operator * cannot apply to date"), std::string::npos);
    EXPECT_NE(Refusal("dt = dt + dt").find("operator + cannot apply to date and date"),
              std::string::npos);
    EXPECT_NE(Refusal("dt = 1 - dt").find("operator - cannot apply to"), std::string::npos);
    const std::string ts = Run("UPDATE t SET ts = ts + 1 WHERE id = 1");
    EXPECT_NE(ts.find("operator + cannot apply to timestamp and integer literal"),
              std::string::npos)
        << ts;
}

TEST_F(SetExprTypingTest, AnUnsignedValueHasNoNegation) {
    const std::string r = Refusal("u = -u");
    EXPECT_NE(r.find("uint64"), std::string::npos) << r;
    EXPECT_NE(r.find("no negation"), std::string::npos) << r;
    EXPECT_TRUE(Types("u = +u"));
}

TEST_F(SetExprTypingTest, NullTypesAsWhatItsContextIs) {
    // BJ-R4: whether a NULL result fits a NOT NULL target is the row's
    // verdict, not the compile's.
    EXPECT_TRUE(Types("n = n + 1"));
    EXPECT_TRUE(Types("i64 = NULL + 1"));
    EXPECT_TRUE(Types("s = s || NULL"));
    EXPECT_NE(Refusal("s = NULL + 1").find("byte"), std::string::npos);
}

TEST_F(SetExprTypingTest, TheTupleKeyIsReadAndAnExpressionOverItMovesItsRow) {
    // BJ-R5: `id` may be read inside an expression. As a target it is a key
    // UPDATE (KEY-AA-001-S5, `heap-and-tuple.md` §4.1f): the expression is
    // typed, and evaluated against the row as read. One that leaves the key
    // as it is writes in place; one that moves the row is refused here,
    // before either write, because this fixture has no transaction manager
    // (`tests/key_update_test.cpp` moves a row by an expression).
    EXPECT_TRUE(Types("i64 = id * 10"));
    EXPECT_EQ(Run("UPDATE t SET id = id + 0 WHERE id = 1").rfind("UPDATED 1", 0), 0u);
    const std::string moved = Run("UPDATE t SET id = id + 1 WHERE id = 1");
    EXPECT_NE(moved.find("needs the transaction manager"), std::string::npos) << moved;
    // And a key UPDATE that names no one row is refused by name.
    const std::string walk = Run("UPDATE t SET id = id + 1 WHERE i64 = 1");
    EXPECT_NE(walk.find("NOT_IMPLEMENTED"), std::string::npos) << walk;
    EXPECT_NE(walk.find("tuple key column"), std::string::npos) << walk;
}

TEST_F(SetExprTypingTest, AnUnknownColumnInAnExpressionIsPositioned) {
    const std::string sql = "UPDATE t SET i64 = i64 + nope WHERE id = 1";
    const std::string out = Run(sql);
    EXPECT_NE(out.find("unknown column 'nope'"), std::string::npos) << out;
    EXPECT_NE(out.find("byte " + std::to_string(sql.find("nope"))), std::string::npos) << out;
}

TEST_F(SetExprTypingTest, AMistypedExpressionNeverWritesAnyRow) {
    // The compile refusal keeps a statement that does not type from reaching
    // the row loop, so a row that matches is left exactly as it was.
    const std::string before = Run("SELECT i64 FROM t WHERE id = 1");
    const std::string out = Run("UPDATE t SET i64 = i64 + 'x' WHERE id = 1");
    EXPECT_EQ(out.find("UPDATED"), std::string::npos) << out;
    EXPECT_EQ(Run("SELECT i64 FROM t WHERE id = 1"), before);
}

TEST_F(SetExprTypingTest, ALongChainOfLiteralsIsTypedInLinearTime) {
    // A node's children are typed once and a context's type then walks the
    // untyped literals once; re-typing a left subtree at every level made a
    // chain of n literals cost n^2 (a debug build took 66 ms at 254 terms).
    // 200 terms must answer at once.
    std::string literals = "1";
    for (int i = 0; i < 200; ++i) literals += " + 1";
    EXPECT_TRUE(Types("i64 = " + literals));
    std::string mixed = "i64";
    for (int i = 0; i < 200; ++i) mixed += " + 1";
    EXPECT_TRUE(Types("i64 = " + mixed));
    std::string unary = "5";
    for (int i = 0; i < 20; ++i) unary = "-(" + unary + " + 1)";
    EXPECT_TRUE(Types("i64 = " + unary));
}

TEST_F(SetExprTypingTest, ALiteralOnlyTreeTakesItsTargetsType) {
    EXPECT_TRUE(Types("i8 = 100 + 20 - 3 * 2"));
    EXPECT_NE(Refusal("i8 = 100 + 300").find("byte"), std::string::npos)
        << "each literal must fit the type the context gives it";
    EXPECT_NE(Refusal("i64 = 1 + 'x'").find("operator + cannot apply to integer literal and string literal"),
              std::string::npos);
    EXPECT_NE(Refusal("d = 2 * 3").find("is int64 but column 'd' is decimal(10,2)"),
              std::string::npos)
        << "integer literals multiplied are an integer";
    EXPECT_TRUE(Types("d = 2 + 3")) << "a sum of integer literals takes the decimal's type";
}

TEST_F(SetExprTypingTest, OnlyALiteralScalesADecimal) {
    EXPECT_TRUE(Types("d = d * (2)"));
    EXPECT_TRUE(Types("d = d * -2"));
    EXPECT_TRUE(Types("d = 2 * d"));
    EXPECT_NE(Refusal("d = d * (i64)").find("decimal(10,2) and int64"), std::string::npos);
    EXPECT_NE(Refusal("d = (i64) * d").find("int64 and decimal(10,2)"), std::string::npos);
}

TEST_F(SetExprTypingTest, TheScalarRuleIsOneRuleForEveryShapeOfALiteral) {
    // BJ-S3's review: an integer literal, an expression of them, a NULL and
    // a decimal literal beside an integer all scale a decimal alike, however
    // the literal is spelled or ordered.
    for (const char* v : {"d * -2", "d * - 2", "d * (2)", "d * -(2)", "d * 2 * 3", "2 * 3 * d",
                          "d * (1 + 1)", "(1 + 1) * d", "d * NULL", "NULL * d", "1.5 * 2",
                          "2 * 1.5"}) {
        const std::string set = std::string("d = ") + v;
        EXPECT_TRUE(Types(set)) << v << ": " << Refusal(set);
    }
    for (const char* v : {"d * i64", "d * (i64)", "d * -i64", "i64 * d"}) {
        EXPECT_NE(Refusal(std::string("d = ") + v).find(" and "), std::string::npos) << v;
    }
}

TEST_F(SetExprTypingTest, ALaterAssignmentIsNotHiddenBehindAnEarlierExpression) {
    // BJ-S3's review: the first typed expression's NotImplemented used to
    // hide a later assignment's own refusal.
    EXPECT_NE(Run("UPDATE t SET i64 = i64 + 1, id = 5 WHERE i64 = 1").find("NOT_IMPLEMENTED"),
              std::string::npos);
    EXPECT_NE(Run("UPDATE t SET i64 = i64 + 1, i64 = 2 WHERE id = 1").find("more than once"),
              std::string::npos);
    EXPECT_NE(Run("UPDATE t SET i64 = i64 + 1, i32 = i32 + 'x' WHERE id = 1")
                  .find("string literal cannot be used as int32"),
              std::string::npos);
}

TEST_F(SetExprTypingTest, ARefusalNamesTheTypesNotAnEmptyColumn) {
    const std::string fit = Refusal("i8 = i8 + 200");
    EXPECT_NE(fit.find("integer literal does not fit int8"), std::string::npos) << fit;
    EXPECT_EQ(fit.find("''"), std::string::npos) << fit;
    const std::string neg = Refusal("u = u + -1");
    EXPECT_NE(neg.find("does not fit uint64"), std::string::npos) << neg;
    EXPECT_EQ(neg.find("''"), std::string::npos) << neg;
    EXPECT_NE(Refusal("i64 = NULL || NULL").find("yields a string, not int64"), std::string::npos);
    EXPECT_TRUE(Types("s = NULL || NULL"));
    EXPECT_NE(Refusal("i64 = i64 + 'x'").find("BJ-R3"), std::string::npos);
}

TEST_F(SetExprTypingTest, AnIntegerLiteralPastInt64IsRefusedNotWrapped) {
    // BJ-S3's review: `EncodeOneValue` stored the literal the lexer wrapped
    // (18446744073709551615 as -1), and the typer's fit gate copied it.
    for (const std::string col : {"i8", "i32", "i64"}) {
        const std::string out =
            Run("UPDATE t SET " + col + " = 18446744073709551615 WHERE id = 1");
        EXPECT_NE(out.find("does not fit column '" + col + "'"), std::string::npos)
            << col << ": " << out;
        EXPECT_NE(Refusal(col + " = " + col + " + 9223372036854775808").find("does not fit"),
                  std::string::npos)
            << col;
    }
    EXPECT_EQ(Run("SELECT i8, i32, i64 FROM t WHERE id = 1").find("-1"), std::string::npos);
    EXPECT_NE(Run("INSERT INTO t VALUES (2, 1, 1, 9223372036854775808, 1, '1.00', '1.00', "
                  "'1.0000', 'x', 'y', '2026-01-01', '2026-01-01 00:00:00', NULL)")
                  .find("does not fit column 'i64'"),
              std::string::npos);
}

TEST_F(SetExprTypingTest, AColumnReferenceAloneMustBeTheTargetsType) {
    EXPECT_TRUE(Types("i64 = id"));
    EXPECT_NE(Refusal("i64 = i32").find("is int32 but column 'i64' is int64"), std::string::npos);
}

}  // namespace
}  // namespace kds::server
