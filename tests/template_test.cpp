#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "kds/exec/functions.hpp"
#include "kds/exec/admin_plans.hpp"
#include "kds/exec/kept_write.hpp"
#include "kds/exec/template_catalog.hpp"
#include "kds/server/command_dispatcher.hpp"
#include "kds/server/session.hpp"
#include "lock_family_fixture.hpp"

// FQ-S1 (`instructions/v3.6.0/workorder-fq-templated-transaction.md`,
// `docs/spec/template.md`): a templated transaction is registered once, as a
// `sys.templates` row, and called as one statement that is one transaction.
// Nothing is kept compiled: every call binds its arguments into the stored
// body and runs each statement as the statement it is.

namespace kds::exec {
namespace {

constexpr const char* kTransferSource =
    "CREATE TEMPLATE transfer (src int64, dst int64, amt decimal(18,2)) AS\n"
    "  UPDATE accounts SET balance = balance - $amt WHERE id = $src;\n"
    "  UPDATE accounts SET balance = balance + $amt WHERE id = $dst;\n"
    "  INSERT INTO transfers (src, dst, amt) VALUES ($src, $dst, $amt);\n"
    "END;";

std::vector<TemplateArgument> Arguments(std::vector<std::string> literals) {
    std::vector<TemplateArgument> out;
    for (std::string& literal : literals) {
        out.push_back({std::move(literal), parser::TokenType::kIntLit, 0});
    }
    return out;
}

TEST(TemplateParseTest, ReadsTheNameTheParametersAndEachStatementWithItsHoles) {
    const std::string source = kTransferSource;
    auto def = ParseTemplate(source);
    ASSERT_TRUE(def.ok()) << def.status().message();
    EXPECT_EQ(def.value().name, "transfer");
    EXPECT_EQ(def.value().name_byte, source.find("transfer"));
    ASSERT_EQ(def.value().parameters.size(), 3u);
    EXPECT_EQ(def.value().parameters[0].name, "src");
    EXPECT_EQ(def.value().parameters[0].type, "int64");
    EXPECT_EQ(def.value().parameters[0].value_class, TemplateValueClass::kInteger);
    EXPECT_EQ(def.value().parameters[2].type, "decimal(18,2)");
    EXPECT_EQ(def.value().parameters[2].value_class, TemplateValueClass::kDecimal);

    ASSERT_EQ(def.value().statements.size(), 3u);
    const TemplateStatement& first = def.value().statements[0];
    EXPECT_EQ(first.kind, TemplateStatementKind::kUpdate);
    EXPECT_EQ(first.byte_offset, source.find("UPDATE"));
    EXPECT_EQ(first.text, "UPDATE accounts SET balance = balance - $amt WHERE id = $src");
    ASSERT_EQ(first.holes.size(), 2u);
    EXPECT_EQ(first.holes[0].at, first.text.find("$amt"));
    EXPECT_EQ(first.holes[0].length, 4u);
    EXPECT_EQ(first.holes[0].parameter, 2u);
    EXPECT_EQ(first.holes[1].parameter, 0u);
    EXPECT_EQ(def.value().statements[2].kind, TemplateStatementKind::kInsert);
    EXPECT_EQ(def.value().statements[2].holes.size(), 3u);
    EXPECT_TRUE(def.value().writes());
}

TEST(TemplateParseTest, ABodyOfOneSelectWritesNothingUnlessItLocks) {
    auto read = ParseTemplate("CREATE TEMPLATE r (k int64) AS SELECT v FROM t WHERE id = $k; END");
    ASSERT_TRUE(read.ok()) << read.status().message();
    EXPECT_FALSE(read.value().writes());
    auto locking = ParseTemplate(
        "CREATE TEMPLATE r (k int64) AS SELECT v FROM t WHERE id = $k FOR UPDATE; END");
    ASSERT_TRUE(locking.ok()) << locking.status().message();
    EXPECT_TRUE(locking.value().statements[0].locking);
    EXPECT_TRUE(locking.value().writes());
    // A CASE's END inside a statement ends no body.
    auto cased = ParseTemplate(
        "CREATE TEMPLATE c () AS UPDATE t SET v = CASE WHEN v > 0 THEN 1 ELSE 0 END WHERE id = 1; "
        "END");
    ASSERT_TRUE(cased.ok()) << cased.status().message();
    EXPECT_EQ(cased.value().statements.size(), 1u);
    // A ';' inside a string is the string's.
    auto quoted =
        ParseTemplate("CREATE TEMPLATE q () AS UPDATE t SET name = 'a;b' WHERE id = 1; END");
    ASSERT_TRUE(quoted.ok()) << quoted.status().message();
    EXPECT_EQ(quoted.value().statements.size(), 1u);
}

struct Refusal {
    const char* source;
    StatusCode code;
    const char* at;  // the text the byte names, or nullptr for the source's end
};

TEST(TemplateParseTest, EveryRefusalNamesItsByte) {
    const Refusal cells[] = {
        {"CREATE TEMPLATE t (a int64) AS BEGIN; END", StatusCode::kUnsupported, "BEGIN"},
        {"CREATE TEMPLATE t () AS UPDATE x SET v = 1; COMMIT; END", StatusCode::kUnsupported,
         "COMMIT"},
        {"CREATE TEMPLATE t () AS SET ISOLATION LEVEL READ COMMITTED; END",
         StatusCode::kUnsupported, "SET"},
        {"CREATE TEMPLATE t () AS CREATE TABLE x (id int64); END", StatusCode::kUnsupported,
         "CREATE TABLE"},
        {"CREATE TEMPLATE t () AS CALL other(); END", StatusCode::kUnsupported, "CALL"},
        {"CREATE TEMPLATE t () AS CHECK 1 = 1; END", StatusCode::kInvalidArgument, "1 = 1"},
        {"CREATE TEMPLATE t () AS SELECT v FROM x; UPDATE x SET v = 1; END",
         StatusCode::kNotImplemented, "SELECT"},
        {"CREATE TEMPLATE t () AS PING; END", StatusCode::kInvalidArgument, "PING"},
        {"CREATE TEMPLATE t () AS WITH c AS (SELECT 1) SELECT 1; END",
         StatusCode::kNotImplemented, "WITH"},
        {"CREATE TEMPLATE t (a int64) AS UPDATE x SET v = $b; END", StatusCode::kInvalidArgument,
         "$b"},
        {"CREATE TEMPLATE t (a int64) AS UPDATE x SET v = ?; END", StatusCode::kInvalidArgument,
         "?"},
        {"CREATE TEMPLATE t (a int64, A int32) AS UPDATE x SET v = 1; END",
         StatusCode::kInvalidArgument, "A int32"},
        {"CREATE TEMPLATE t (a float) AS UPDATE x SET v = 1; END", StatusCode::kNotImplemented,
         "float"},
        {"CREATE TEMPLATE t (a) AS UPDATE x SET v = 1; END", StatusCode::kInvalidArgument, ") AS"},
        {"CREATE TEMPLATE t AS UPDATE x SET v = 1; END", StatusCode::kInvalidArgument, "AS"},
        {"CREATE TEMPLATE t () UPDATE x SET v = 1; END", StatusCode::kInvalidArgument, "UPDATE"},
        {"CREATE TEMPLATE t () AS UPDATE x SET v = 1; END; SELECT 1", StatusCode::kInvalidArgument,
         "SELECT 1"},
        {"CREATE TEMPLATE t () AS UPDATE x SET v = 1;", StatusCode::kInvalidArgument, nullptr},
        {"CREATE TEMPLATE t () AS UPDATE x SET v = 1 END", StatusCode::kInvalidArgument, nullptr},
        {"CREATE TEMPLATE t () AS END", StatusCode::kInvalidArgument, nullptr},
    };
    for (const Refusal& cell : cells) {
        const std::string source = cell.source;
        const auto def = ParseTemplate(source);
        ASSERT_FALSE(def.ok()) << source;
        EXPECT_EQ(def.status().code(), cell.code) << source << ": " << def.status().message();
        const std::size_t byte = cell.at == nullptr ? source.size() : source.find(cell.at);
        EXPECT_NE(def.status().message().find("(byte " + std::to_string(byte) + ")"),
                  std::string::npos)
            << source << ": " << def.status().message();
    }
}

TEST(TemplateParseTest, TheBoundsAreSixteenParametersAndSixtyFourStatements) {
    std::string parameters;
    for (std::size_t i = 0; i < kMaxTemplateParameters + 1; ++i) {
        parameters += (i == 0 ? "p" : ", p") + std::to_string(i) + " int64";
        const auto def =
            ParseTemplate("CREATE TEMPLATE t (" + parameters + ") AS UPDATE x SET v = 1; END");
        EXPECT_EQ(def.ok(), i < kMaxTemplateParameters) << i;
    }
    std::string body;
    for (std::size_t i = 0; i < kMaxTemplateStatements + 1; ++i) {
        body += "UPDATE x SET v = 1; ";
        const auto def = ParseTemplate("CREATE TEMPLATE t () AS " + body + "END");
        EXPECT_EQ(def.ok(), i < kMaxTemplateStatements) << i;
    }
}

TEST(TemplateParseTest, ABoundStatementMapsEveryByteBackToItsSource) {
    const std::string source = kTransferSource;
    auto def = ParseTemplate(source);
    ASSERT_TRUE(def.ok()) << def.status().message();
    const TemplateStatement& first = def.value().statements[0];
    // amt is longer than its hole and src shorter than its own.
    const std::vector<TemplateArgument> arguments = Arguments({"7", "41", "12345.67"});
    const std::string bound = BindTemplateStatement(first, arguments);
    // Each literal between two spaces: `- $amt` with a negative amount is
    // never `--`, a comment.
    EXPECT_EQ(bound, "UPDATE accounts SET balance = balance -  12345.67  WHERE id =  7 ");
    EXPECT_EQ(BindTemplateStatement(first, Arguments({"7", "41", "-5"})),
              "UPDATE accounts SET balance = balance -  -5  WHERE id =  7 ");
    // Before the first hole: the same byte of the statement.
    EXPECT_EQ(TemplateSourceByte(first, arguments, 7), first.byte_offset + 7);
    // Inside a substituted literal: the parameter's sigil.
    const std::uint32_t amt = static_cast<std::uint32_t>(bound.find("12345.67"));
    EXPECT_EQ(TemplateSourceByte(first, arguments, amt + 3), source.find("$amt"));
    // Between the holes: shifted back by what the literal added.
    EXPECT_EQ(TemplateSourceByte(first, arguments, static_cast<std::uint32_t>(bound.find("WHERE"))),
              source.find("WHERE"));
    EXPECT_EQ(TemplateSourceByte(first, arguments, static_cast<std::uint32_t>(bound.size() - 1)),
              source.find("$src"));
    // The space before a literal is the sigil's byte too.
    EXPECT_EQ(TemplateSourceByte(first, arguments, amt - 1), source.find("$amt"));

    EXPECT_EQ(TemplateRefusalMessage("no column 'x' (byte " + std::to_string(bound.find("WHERE")) +
                                         ")",
                                     first, arguments, " of the template's source"),
              "no column 'x' (byte " + std::to_string(source.find("WHERE")) +
                  " of the template's source)");
    EXPECT_EQ(TemplateRefusalMessage("unknown column 'x' at byte " +
                                         std::to_string(bound.find("WHERE")),
                                     first, arguments, ""),
              "unknown column 'x' at byte " + std::to_string(source.find("WHERE")));
    EXPECT_EQ(TemplateRefusalMessage("no byte named", first, arguments, ""), "no byte named");
    EXPECT_EQ(TemplateRefusalMessage("a byte of 8 bits", first, arguments, ""), "a byte of 8 bits");
}

TEST(TemplateParseTest, ACallIsANameAndLiterals) {
    auto call = ParseTemplateCall("CALL transfer(41, -7, 100.50, 'a, b)', NULL, true);");
    ASSERT_TRUE(call.ok()) << call.status().message();
    EXPECT_EQ(call.value().name, "transfer");
    ASSERT_EQ(call.value().arguments.size(), 6u);
    EXPECT_EQ(call.value().arguments[1].text, "-7");
    EXPECT_EQ(call.value().arguments[2].text, "100.50");
    EXPECT_EQ(call.value().arguments[3].text, "'a, b)'");
    EXPECT_EQ(call.value().arguments[4].type, parser::TokenType::kNullLit);
    EXPECT_TRUE(ParseTemplateCall("CALL nothing()").ok());

    for (const char* refused :
         {"CALL", "CALL t", "CALL t(", "CALL t(1,)", "CALL t(a)", "CALL t(1) extra", "CALL t(?)",
          "CALL t(1 2)", "CALL t(1 + 2)"}) {
        const auto bad = ParseTemplateCall(refused);
        ASSERT_FALSE(bad.ok()) << refused;
        EXPECT_EQ(bad.status().code(), StatusCode::kInvalidArgument) << refused;
        EXPECT_NE(bad.status().message().find("(byte "), std::string::npos) << refused;
    }
}

TEST(TemplateParseTest, AnArgumentIsCheckedAgainstItsParametersClass) {
    auto def = ParseTemplate(
        "CREATE TEMPLATE t (i int32, d decimal(9,2), s varchar(20), b bool, w date) AS "
        "UPDATE x SET v = 1; END");
    ASSERT_TRUE(def.ok()) << def.status().message();
    auto call = ParseTemplateCall("CALL t(1, 2.5, 'x', TRUE, NULL)");
    ASSERT_TRUE(call.ok());
    for (std::size_t i = 0; i < 5; ++i) {
        EXPECT_TRUE(
            CheckTemplateArgument(def.value().parameters[i], call.value().arguments[i]).ok())
            << i;
    }
    // An integer where a decimal is declared is a numeric literal too.
    EXPECT_TRUE(
        CheckTemplateArgument(def.value().parameters[1], call.value().arguments[0]).ok());
    // Every other crossing is refused at the argument's byte.
    for (const auto& [parameter, argument] :
         std::vector<std::pair<std::size_t, std::size_t>>{{0, 1}, {0, 2}, {1, 2}, {2, 0}, {3, 0},
                                                          {4, 0}, {2, 3}}) {
        const Status s = CheckTemplateArgument(def.value().parameters[parameter],
                                               call.value().arguments[argument]);
        EXPECT_EQ(s.code(), StatusCode::kInvalidArgument) << parameter << " <- " << argument;
        EXPECT_NE(s.message().find("(byte " +
                                   std::to_string(call.value().arguments[argument].byte_offset) +
                                   ")"),
                  std::string::npos)
            << s.message();
    }
}

// ---- GB-S3: the plan fixed and stored --------------------------------------

TEST(TemplateParseTest, AStatementSaysWhereItsPlanClauseStandsOrWould) {
    auto def = ParseTemplate(
        "CREATE TEMPLATE p (k int64) AS "
        "UPDATE t SET v = $k WHERE id = $k; "
        "UPDATE t SET v = $k WHERE id = $k PLAN (ACCESS t TUPLE_KEY) RETURNING v INTO $n; "
        "DELETE FROM t WHERE id = $n RETURNING v INTO $m; "
        "INSERT INTO t VALUES ($k, $m); "
        "CHECK ($k > 0); "
        "SELECT v INTO $w FROM t WHERE id = $k FOR UPDATE; "
        "SELECT v FROM t WHERE id = $k; END");
    ASSERT_TRUE(def.ok()) << def.status().message();
    const std::vector<TemplateStatement>& s = def.value().statements;
    ASSERT_EQ(s.size(), 7u);
    // A write with no clause: one would stand at its end.
    EXPECT_TRUE(s[0].takes_plan);
    EXPECT_EQ(s[0].plan_length, 0u);
    EXPECT_EQ(s[0].plan_at, s[0].text.size());
    EXPECT_TRUE(s[0].plan_by.empty());
    // Its own clause, before RETURNING.
    EXPECT_TRUE(s[1].takes_plan);
    EXPECT_EQ(s[1].plan_clause(), "PLAN (ACCESS t TUPLE_KEY)");
    EXPECT_EQ(s[1].plan_by, "written");
    // None, and a RETURNING: before it.
    EXPECT_TRUE(s[2].takes_plan);
    EXPECT_EQ(s[2].plan_length, 0u);
    EXPECT_EQ(s[2].text.substr(s[2].plan_at, 9), "RETURNING");
    // An INSERT, a CHECK and a locking read take none.
    EXPECT_FALSE(s[3].takes_plan);
    EXPECT_FALSE(s[4].takes_plan);
    EXPECT_FALSE(s[5].takes_plan);
    // A read that neither locks nor carries: at its end.
    EXPECT_TRUE(s[6].takes_plan);
    EXPECT_EQ(s[6].plan_length, 0u);
    EXPECT_EQ(s[6].plan_at, s[6].text.size());
    // A clause holds no parameter (FO-R7).
    const std::string hole = "CREATE TEMPLATE h (k int64) AS "
                             "UPDATE t SET v = 1 WHERE id = $k PLAN (ACCESS t INDEX $k); END";
    auto refused = ParseTemplate(hole);
    ASSERT_FALSE(refused.ok());
    EXPECT_EQ(refused.status().code(), StatusCode::kInvalidArgument);
    EXPECT_NE(refused.status().message().find(
                  "no parameter (byte " + std::to_string(hole.rfind("$k")) + ")"),
              std::string::npos)
        << refused.status().message();
    // A column named `plan` is no clause; `PLAN STRICT (` is.
    auto read = ParseTemplate(
        "CREATE TEMPLATE r (k int64) AS "
        "SELECT plan FROM t WHERE id = $k PLAN STRICT (ACCESS t TUPLE_KEY (POINT)); END");
    ASSERT_TRUE(read.ok()) << read.status().message();
    EXPECT_TRUE(read.value().statements[0].takes_plan);
    EXPECT_EQ(read.value().statements[0].plan_clause(),
              "PLAN STRICT (ACCESS t TUPLE_KEY (POINT))");
    EXPECT_EQ(read.value().statements[0].plan_by, "written");
    // A column named `returning` in a SELECT is no write's RETURNING: the
    // clause would stand at the statement's end.
    auto column = ParseTemplate(
        "CREATE TEMPLATE c (k int64) AS SELECT returning FROM t WHERE id = $k; END");
    ASSERT_TRUE(column.ok()) << column.status().message();
    EXPECT_EQ(column.value().statements[0].plan_at, column.value().statements[0].text.size());
}

TEST(TemplateParseTest, AStoredPlanStandsInTheStatementAndEveryByteStillMapsToTheSource) {
    const std::string source =
        "CREATE TEMPLATE p (k int64, v int64) AS "
        "UPDATE t SET v = $v WHERE id = $k RETURNING v INTO $n; "
        "UPDATE t SET v = $n WHERE id = $k PLAN (ACCESS t SCAN) RETURNING v INTO $m; "
        "SELECT v FROM t WHERE id = $m; END";
    auto parsed = ParseTemplate(source);
    ASSERT_TRUE(parsed.ok()) << parsed.status().message();
    TemplateDef def = parsed.value();
    const std::vector<TemplatePlan> plans{
        {1, "registration", "PLAN (ACCESS t TUPLE_KEY)"},
        {2, "admin", "PLAN (ACCESS t INDEX t_v)"},
        {3, "replan", "PLAN (ACCESS t TUPLE_KEY (POINT))"},
    };
    ASSERT_TRUE(ApplyTemplatePlans(def, plans).ok());
    const TemplateStatement& first = def.statements[0];
    EXPECT_TRUE(first.plan_stored);
    EXPECT_EQ(first.plan_by, "registration");
    EXPECT_EQ(first.plan_clause(), " PLAN (ACCESS t TUPLE_KEY) ");
    EXPECT_NE(first.text.find("WHERE id = $k  PLAN (ACCESS t TUPLE_KEY) RETURNING v"),
              std::string::npos)
        << first.text;
    // The statement's own clause gives way to the stored one.
    EXPECT_EQ(def.statements[1].plan_by, "admin");
    EXPECT_EQ(def.statements[1].text.find("SCAN"), std::string::npos) << def.statements[1].text;
    EXPECT_NE(def.statements[1].text.find("PLAN (ACCESS t INDEX t_v)"), std::string::npos);
    EXPECT_EQ(def.statements[2].text,
              "SELECT v FROM t WHERE id = $m PLAN (ACCESS t TUPLE_KEY (POINT)) ");
    EXPECT_EQ(PinnedIndexNames(def.statements[1].plan_clause()),
              std::vector<std::string>{"t_v"});
    EXPECT_TRUE(PinnedIndexNames(def.statements[0].plan_clause()).empty());
    EXPECT_TRUE(PinnedIndexNames("PLAN (ACCESS t NOT INDEX t_v)").empty());
    EXPECT_TRUE(PinnedIndexNames("PLAN (ACCESS t INDEX)").empty());

    // Bytes: before the clause the statement's own, inside it the place it
    // stands at, after it shifted back by what it added.
    const std::vector<TemplateArgument> arguments = Arguments({"7", "12345"});
    const std::string bound = BindTemplateStatement(first, arguments);
    const auto in_source = [&](const std::string& word) {
        return TemplateSourceByte(first, arguments, static_cast<std::uint32_t>(bound.find(word)));
    };
    EXPECT_EQ(in_source("WHERE"), source.find("WHERE"));
    EXPECT_EQ(in_source("ACCESS"), source.find("RETURNING"));
    EXPECT_EQ(in_source("RETURNING"), source.find("RETURNING"));
    EXPECT_EQ(in_source("12345"), source.find("$v"));
    // And back: a source byte past the clause's place is the bound text's.
    EXPECT_EQ(TemplateBoundByte(first, arguments,
                                static_cast<std::uint32_t>(source.find("RETURNING"))),
              bound.find("RETURNING"));
    // The statement that had a clause of its own: a byte past it maps over
    // the source's clause, not the stored one's length.
    const TemplateStatement& second = def.statements[1];
    const std::vector<TemplateArgument> second_arguments = {
        {"7", parser::TokenType::kIntLit, 0},
        {"1", parser::TokenType::kIntLit, 0},
        {"?", parser::TokenType::kParam, 0},
        {"?", parser::TokenType::kParam, 0}};
    const std::string second_bound = BindTemplateStatement(second, second_arguments);
    EXPECT_EQ(TemplateSourceByte(second, second_arguments,
                                 static_cast<std::uint32_t>(second_bound.find("RETURNING"))),
              source.find("RETURNING", source.find("SCAN")));

    // A plan for a statement that takes none, or for no statement, is a row
    // this build did not write.
    TemplateDef again = parsed.value();
    EXPECT_EQ(ApplyTemplatePlans(again, std::vector<TemplatePlan>{{4, "admin", "PLAN (TRAIL ON)"}})
                  .code(),
              StatusCode::kCorruption);
    auto insert = ParseTemplate("CREATE TEMPLATE q (k int64) AS INSERT INTO t VALUES ($k); END");
    ASSERT_TRUE(insert.ok());
    EXPECT_EQ(ApplyTemplatePlans(insert.value(),
                                 std::vector<TemplatePlan>{{1, "admin", "PLAN (ACCESS t SCAN)"}})
                  .code(),
              StatusCode::kCorruption);
}

TEST(TemplateParseTest, AlterTemplateReadsItsThreeFormsAndRefusesAtTheByte) {
    auto all = ParseAlterTemplate("ALTER TEMPLATE pay REPLAN;");
    ASSERT_TRUE(all.ok()) << all.status().message();
    EXPECT_EQ(all.value().name, "pay");
    EXPECT_EQ(all.value().name_byte, 15u);
    EXPECT_EQ(all.value().statement, 0u);
    EXPECT_TRUE(all.value().clause.empty());
    auto one = ParseAlterTemplate("alter template pay replan statement 3");
    ASSERT_TRUE(one.ok()) << one.status().message();
    EXPECT_EQ(one.value().statement, 3u);
    EXPECT_TRUE(one.value().clause.empty());
    const std::string set =
        "ALTER TEMPLATE pay REPLAN STATEMENT 2 PLAN STRICT (ACCESS t\n INDEX t_v) ;";
    auto stated = ParseAlterTemplate(set);
    ASSERT_TRUE(stated.ok()) << stated.status().message();
    EXPECT_EQ(stated.value().statement, 2u);
    EXPECT_EQ(stated.value().clause, "PLAN STRICT (ACCESS t  INDEX t_v)");
    EXPECT_EQ(stated.value().clause_byte, set.find("PLAN STRICT"));
    // The clause ends at its `)`: a comment after it is not stored with it.
    auto commented =
        ParseAlterTemplate("ALTER TEMPLATE pay REPLAN STATEMENT 1 PLAN (ACCESS t SCAN) -- why\n;");
    // Nor of one inside it, which on one line would comment out the `)`.
    auto inside = ParseAlterTemplate(
        "ALTER TEMPLATE pay REPLAN STATEMENT 1 PLAN (ORDER (a, b) -- small (one) first\n"
        "  ACCESS b SCAN)");
    ASSERT_TRUE(inside.ok()) << inside.status().message();
    EXPECT_EQ(inside.value().clause, "PLAN (ORDER (a, b) ACCESS b SCAN)");
    ASSERT_TRUE(commented.ok()) << commented.status().message();
    EXPECT_EQ(commented.value().clause, "PLAN (ACCESS t SCAN)");

    struct AlterRefusal {
        const char* sql;
        StatusCode code;
        const char* needle;
        std::uint32_t byte;
    };
    const std::vector<AlterRefusal> refusals = {
        {"ALTER TEMPLATE 7 REPLAN", StatusCode::kInvalidArgument, "takes a template's name", 15},
        {"ALTER TEMPLATE pay", StatusCode::kInvalidArgument, "REPLAN [STATEMENT <n>]", 18},
        {"ALTER TEMPLATE pay RENAME TO q", StatusCode::kInvalidArgument, "nothing else", 19},
        {"ALTER TEMPLATE pay REPLAN STATEMENT 0", StatusCode::kInvalidArgument, "from 1", 36},
        {"ALTER TEMPLATE pay REPLAN STATEMENT x", StatusCode::kInvalidArgument, "from 1", 36},
        {"ALTER TEMPLATE pay REPLAN PLAN (ACCESS t SCAN)", StatusCode::kInvalidArgument,
         "name it with STATEMENT", 26},
        {"ALTER TEMPLATE pay REPLAN STATEMENT 1 PLAN (ACCESS t SCAN) x",
         StatusCode::kInvalidArgument, "unexpected text", 59},
        {"ALTER TEMPLATE pay REPLAN STATEMENT 1 PLAN (ACCESS t WALK)",
         StatusCode::kInvalidArgument, "", 53},
    };
    for (const AlterRefusal& r : refusals) {
        auto refused = ParseAlterTemplate(r.sql);
        ASSERT_FALSE(refused.ok()) << r.sql;
        EXPECT_EQ(refused.status().code(), r.code) << r.sql << ": " << refused.status().message();
        EXPECT_NE(refused.status().message().find(r.needle), std::string::npos)
            << r.sql << ": " << refused.status().message();
        EXPECT_NE(refused.status().message().find("(byte " + std::to_string(r.byte) + ")"),
                  std::string::npos)
            << r.sql << ": " << refused.status().message();
    }
}

}  // namespace
}  // namespace kds::exec

namespace kds::server {
namespace {

class TemplateTest : public LockFamilyTest {
protected:
    void SetUp() override {
        LockFamilyTest::SetUp();
        Ok("CREATE TABLE accounts (id int64, balance int64)");
        Ok("CREATE TABLE transfers (id int64, src int64, dst int64, amt int64)");
        Ok("INSERT INTO accounts VALUES (1, 100), (2, 50)");
    }

    DispatchOutcome Do(const std::string& sql, Session* session = nullptr) {
        return dispatcher_->Dispatch(sql, session);
    }
    void Ok(const std::string& sql, Session* session = nullptr) {
        const std::string reply = Do(sql, session).response;
        ASSERT_NE(reply.rfind("ERR", 0), 0u) << sql << " -> " << reply;
    }
    // The balance of account `id`, or -1.
    std::int64_t Balance(int id) {
        const std::string rows =
            Local("SELECT balance FROM accounts WHERE id = " + std::to_string(id));
        const std::size_t at = rows.find("\\n");
        return at == std::string::npos ? -1 : std::stoll(rows.substr(at + 2));
    }
    int Transfers() {
        const std::string rows = Local("SELECT id FROM transfers");
        int n = 0;
        for (std::size_t at = rows.find("\\n"); at != std::string::npos;
             at = rows.find("\\n", at + 2)) {
            ++n;
        }
        return n;
    }

    // Every reply of `calls` once `bodies` are registered, statements run from
    // their kept parses or from their bound text, with what names the run's
    // own relation - `_<x>`, a page number - blanked, so two runs compare.
    std::vector<std::string> RepliesOf(const std::string& x, bool kept,
                                       const std::vector<std::string>& bodies,
                                       const std::vector<std::string>& calls) {
        dispatcher_->set_template_parses_kept(kept);
        for (const std::string& body : bodies) Ok(body);
        std::vector<std::string> replies;
        Session s;
        for (const std::string& call : calls) {
            const DispatchOutcome out = Do(call, &s);
            std::string reply = std::to_string(static_cast<int>(out.status.code())) + "|" +
                                out.response + "|" + out.status.message() + "|" +
                                std::to_string(out.rows_affected) + "|" +
                                std::to_string(out.rows_returned);
            for (std::size_t at = reply.find("_" + x); at != std::string::npos;
                 at = reply.find("_" + x, at)) {
                reply.replace(at, 3, "_**");
            }
            for (std::size_t at = reply.find(" at page "); at != std::string::npos;
                 at = reply.find(" at page ", at + 1)) {
                std::size_t end = at + 9;
                while (end < reply.size() && reply[end] >= '0' && reply[end] <= '9') ++end;
                reply.replace(at + 9, end - (at + 9), "#");
            }
            replies.push_back(std::move(reply));
            EXPECT_FALSE(s.in_explicit_txn()) << call;
        }
        return replies;
    }

    // The transfer's id is its source account, so a second transfer from one
    // account is refused at the body's last statement.
    static constexpr const char* kTransfer =
        "CREATE TEMPLATE transfer (src int64, dst int64, amt int64) AS "
        "UPDATE accounts SET balance = balance - $amt WHERE id = $src; "
        "UPDATE accounts SET balance = balance + $amt WHERE id = $dst; "
        "INSERT INTO transfers (id, src, dst, amt) VALUES ($src, $src, $dst, $amt); "
        "END";
};

TEST_F(TemplateTest, RegisteredOnceAndCalledAsOneTransaction) {
    EXPECT_EQ(Do(kTransfer).response, "CREATED TEMPLATE name=transfer statements=3 parameters=3");
    const std::string listed =
        Local("SELECT name, namespace, parameters, statements, state FROM sys.templates");
    EXPECT_NE(listed.find("transfer,public,3,3,bound"), std::string::npos) << listed;

    Session s;
    const DispatchOutcome called = Do("CALL transfer(1, 2, 30)", &s);
    EXPECT_EQ(called.response, "CALLED transfer statements=3 rows=1,1,1");
    EXPECT_TRUE(called.status.ok());
    EXPECT_EQ(called.rows_affected, 3u);
    EXPECT_FALSE(s.in_explicit_txn());
    EXPECT_EQ(s.template_call(), nullptr);
    EXPECT_EQ(Balance(1), 70);
    EXPECT_EQ(Balance(2), 80);
    EXPECT_EQ(Transfers(), 1);

    // The name is the instance's: taken once.
    const DispatchOutcome again = Do(kTransfer);
    EXPECT_EQ(again.status.code(), StatusCode::kAlreadyExists) << again.response;
    EXPECT_EQ(Do("DROP TEMPLATE transfer").response, "DROPPED TEMPLATE name=transfer");
    EXPECT_EQ(Do("CALL transfer(1, 2, 30)").status.code(), StatusCode::kNotFound);
    EXPECT_EQ(Do("DROP TEMPLATE transfer").status.code(), StatusCode::kNotFound);
}

// PLAN-AF-001-S1: a body's distance to a constant, from a kept parse or from
// its bound text, in a read and in a write's WHERE.
TEST_F(TemplateTest, ABodysDistanceToAConstantIsTheStatementsOwn) {
    for (const char* x : {"a", "b"}) {
        const std::string t = std::string("d_") + x;
        Ok("CREATE TABLE " + t + " (id int64, g int64, v vector(2) OUT OF ROW)");
        Ok("INSERT INTO " + t + " VALUES (1, 7, '[9,0]'), (2, 7, '[2,0]'), (3, 7, '[1,0]'), (4, 8, '[0,0]')");
    }
    const auto replies = [&](const std::string& x, bool kept) {
        const std::string t = "d_" + x;
        return RepliesOf(x, kept,
                         {"CREATE TEMPLATE near_" + x + " (k int64) AS SELECT id, l2_distance(v, '[0,0]') AS d "
                          "FROM " + t + " WHERE g = $k ORDER BY d LIMIT 2; END",
                          "CREATE TEMPLATE cut_" + x + " (k int64) AS DELETE FROM " + t +
                          " WHERE g = $k AND l2_distance(v, '[0,0]') > 5; END"},
                         {"CALL near_" + x + "(7)", "CALL near_" + x + "(8)", "CALL cut_" + x + "(7)",
                          "CALL near_" + x + "(7)", "SELECT id FROM " + t + " ORDER BY id"});
    };
    const auto kept = replies("a", true);
    EXPECT_EQ(kept, replies("b", false));
    EXPECT_NE(kept[0].find("id,d\\n3,1\\n2,2"), std::string::npos) << kept[0];
    EXPECT_NE(kept[1].find("id,d\\n4,0"), std::string::npos) << kept[1];
    EXPECT_NE(kept[4].find("id\\n2\\n3\\n4"), std::string::npos) << kept[4];
}

TEST_F(TemplateTest, ARefusedStatementRollsTheWholeCallBackAndNamesItsPlace) {
    Ok(kTransfer);
    Ok("CALL transfer(1, 2, 30)");
    Session s;
    // The same source account: the body's third statement meets its own key.
    const DispatchOutcome refused = Do("CALL transfer(1, 2, 10)", &s);
    EXPECT_EQ(refused.status.code(), StatusCode::kAlreadyExists) << refused.response;
    const std::string source = kTransfer;
    EXPECT_NE(refused.response.find("template 'transfer' statement 3 (at byte " +
                                    std::to_string(source.find("INSERT")) +
                                    " of its source); the call is rolled back"),
              std::string::npos)
        << refused.response;
    // Its two updates are undone with it, and no transaction outlives it.
    EXPECT_EQ(Balance(1), 70);
    EXPECT_EQ(Balance(2), 80);
    EXPECT_EQ(Transfers(), 1);
    EXPECT_FALSE(s.in_explicit_txn());
    EXPECT_FALSE(s.failed());
    EXPECT_EQ(s.template_call(), nullptr);
    // The session goes on: the next call is a new transaction.
    EXPECT_EQ(Do("CALL transfer(2, 1, 5)", &s).response,
              "CALLED transfer statements=3 rows=1,1,1");
    EXPECT_EQ(Balance(1), 75);
    EXPECT_EQ(Balance(2), 75);
}

// GB-S1 (KG-484): registration binds and compiles every statement with a
// literal of each parameter's declared type in its holes, and runs nothing.
TEST_F(TemplateTest, RegistrationRefusesWhatABodysCompileRefuses) {
    for (const auto& [source, token] : std::vector<std::pair<std::string, std::string>>{
             {"CREATE TEMPLATE b (a int64) AS "
              "UPDATE accounts SET balance = $a, nope = 1 WHERE id = 1; END", "nope"},
             {"CREATE TEMPLATE b (a int64) AS "
              "UPDATE accounts SET balance = 1 WHERE nope = $a; END", "nope"},
             {"CREATE TEMPLATE b (a int64) AS DELETE FROM accounts WHERE nope = $a; END", "nope"},
             {"CREATE TEMPLATE b (a int64) AS SELECT id FROM accounts WHERE nope = $a; END",
              "nope"},
             {"CREATE TEMPLATE b (a int64) AS "
              "SELECT id FROM accounts WHERE nope = $a FOR UPDATE; END", "nope"},
             {"CREATE TEMPLATE b (a int64) AS "
              "INSERT INTO accounts (id, nope) VALUES ($a, 1); END", "nope"},
             {"CREATE TEMPLATE b (a int64) AS "
              "INSERT INTO accounts (id, balance) VALUES ($a, $a + nope); END", "nope"},
             {"CREATE TEMPLATE b (a int64) AS UPDATE nowhere SET v = $a; END", "nowhere"},
         }) {
        const DispatchOutcome refused = Do(source);
        EXPECT_FALSE(refused.status.ok()) << source;
        EXPECT_NE(refused.response.find("byte " + std::to_string(source.find(token))),
                  std::string::npos)
            << source << " -> " << refused.response;
    }
    // A mistyped expression is the compile's too: a string where an integer
    // is added.
    const DispatchOutcome mistyped =
        Do("CREATE TEMPLATE b (a int64, s varchar(8)) AS "
           "UPDATE accounts SET balance = balance + $s WHERE id = $a; END");
    EXPECT_FALSE(mistyped.status.ok()) << mistyped.response;
    EXPECT_NE(mistyped.response.find("byte "), std::string::npos) << mistyped.response;
    // Nothing was registered and nothing ran.
    EXPECT_EQ(Local("SELECT name FROM sys.templates").find("b"), std::string::npos);
    EXPECT_EQ(Balance(1), 100);

    // A placeholder is of its parameter's declared type: a `date` and a
    // `timestamp` parameter compile where a date and a timestamp are typed.
    Ok("CREATE TABLE ev (id int64, d date, ts timestamp)");
    Ok("INSERT INTO ev VALUES (1, '2024-05-01', '2024-05-01 10:00:00')");
    Ok("CREATE TEMPLATE on_day (w date, t timestamp) AS "
       "SELECT id FROM ev WHERE d = $w AND ts = $t; END");
    const std::string called =
        Do("CALL on_day('2024-05-01', '2024-05-01 10:00:00')").response;
    EXPECT_NE(called.find("CALLED on_day statements=1 rows=1"), std::string::npos) << called;

    // A decimal parameter's placeholder is taken by a column of any scale,
    // as the integer a call may give it is.
    Ok("CREATE TABLE whole (id int64, amt decimal(12,0), part decimal(12,2))");
    Ok("INSERT INTO whole VALUES (1, '5', 1.25)");
    Ok("CREATE TEMPLATE by_amt (a decimal, b decimal(18,2)) AS "
       "UPDATE whole SET part = part + $b WHERE amt = $a; END");
    EXPECT_EQ(Do("CALL by_amt(5, 0.50)").response, "CALLED by_amt statements=1 rows=1");

    // A catalog view is no relation: its read is the call's, as it was.
    Ok("CREATE TEMPLATE cat () AS SELECT name FROM sys.templates; END");
    EXPECT_NE(Do("CALL cat()").response.find("CALLED cat statements=1"), std::string::npos);
}

// GB-S1 (KG-485): what a template holds in place is the relations its
// compile bound, by oid - not every relation its text spells.
TEST_F(TemplateTest, ARestrictIsByTheOidABodyBound) {
    // `src` is a column of `transfers` and a relation of its own.
    Ok("CREATE TABLE src (id int64, v int64)");
    Ok("CREATE TEMPLATE named (a int64) AS UPDATE transfers SET src = $a WHERE id = 1; END");
    EXPECT_NE(Local("SELECT name, state FROM sys.templates").find("named,bound"),
              std::string::npos);
    Ok("DROP TABLE src");
    const std::string reply = Do("DROP TABLE transfers").response;
    EXPECT_NE(reply.find("template 'named' is bound to it; DROP TEMPLATE first"),
              std::string::npos)
        << reply;
    // A statement registration leaves to the call keeps the text rule beside
    // the oids: its relations are held either way.
    Ok("CREATE TEMPLATE agg (a int64) AS "
       "SELECT balance, COUNT(*) FROM accounts WHERE balance >= $a GROUP BY balance; END");
    const std::string held = Do("DROP TABLE accounts").response;
    EXPECT_NE(held.find("template 'agg'"), std::string::npos) << held;
    EXPECT_NE(held.find("DROP TEMPLATE first"), std::string::npos) << held;
}

// GB-S1: a row with no head line is one registered before it - nothing of
// it was bound, it reads `registered` and keeps the text rule - and a bound
// row whose relation is gone, or whose head does not read, is `invalid` and
// is not called.
TEST_F(TemplateTest, ARowsHeadSaysWhatWasBoundAndAGoneOidIsInvalid) {
    Session s;
    const catalog::Oid ns = s.default_namespace();
    const auto body = [](const std::string& name) {
        return "CREATE TEMPLATE " + name +
               " (a int64) AS UPDATE accounts SET balance = $a WHERE id = 1; END";
    };
    ASSERT_TRUE(exec::CreateTemplateRow(boot_->catalog, store_, wal_.get(), "old", ns,
                                        body("old"), nullptr)
                    .ok());
    exec::TemplateBinding gone;
    gone.oids = {999999};
    ASSERT_TRUE(exec::CreateTemplateRow(boot_->catalog, store_, wal_.get(), "ghost", ns,
                                        body("ghost"), &gone)
                    .ok());
    ASSERT_TRUE(exec::CreateTemplateRow(boot_->catalog, store_, wal_.get(), "torn", ns,
                                        "v1 oids=zz unbound=0\n" + body("torn"), nullptr)
                    .ok());
    const std::string listed = Local("SELECT name, state, problem FROM sys.templates");
    EXPECT_NE(listed.find("old,registered,NULL"), std::string::npos) << listed;
    EXPECT_NE(listed.find("ghost,invalid,a relation or view it was bound to is gone (oid 999999)"),
              std::string::npos)
        << listed;
    EXPECT_NE(listed.find("torn,invalid,the row's head does not read"), std::string::npos)
        << listed;

    // The row with no head is called, and holds what its text names.
    EXPECT_EQ(Do("CALL old(7)").response, "CALLED old statements=1 rows=1");
    EXPECT_EQ(Balance(1), 7);
    const std::string held = Do("DROP TABLE accounts").response;
    EXPECT_NE(held.find("template 'old' names it; DROP TEMPLATE first"), std::string::npos)
        << held;

    const DispatchOutcome ghost = Do("CALL ghost(9)");
    EXPECT_EQ(ghost.status.code(), StatusCode::kUnsupported) << ghost.response;
    EXPECT_NE(ghost.response.find("template 'ghost' is invalid"), std::string::npos)
        << ghost.response;
    EXPECT_NE(ghost.response.find("(byte 5)"), std::string::npos) << ghost.response;
    EXPECT_EQ(Do("CALL torn(9)").status.code(), StatusCode::kCorruption);
    EXPECT_EQ(Balance(1), 7);
    for (const char* name : {"old", "ghost", "torn"}) Ok(std::string("DROP TEMPLATE ") + name);
}

TEST_F(TemplateTest, AStatementsOwnRefusalNamesItsByteInTheStoredSource) {
    // What is still the call's - here a bare literal typed against its
    // column when the row is encoded - is refused there, at its byte in the
    // source, whatever the literal before it did to the statement's length.
    const std::string source =
        "CREATE TEMPLATE bad (amt int64, s varchar(8)) AS "
        "INSERT INTO accounts (id, balance) VALUES ($amt, $s); END";
    Ok(source);
    Session s;
    const DispatchOutcome refused = Do("CALL bad(123456789, 'x')", &s);
    EXPECT_FALSE(refused.status.ok()) << refused.response;
    EXPECT_NE(refused.response.find("(byte " + std::to_string(source.find("$s")) +
                                    " of the template's source);"),
              std::string::npos)
        << refused.response;
    EXPECT_NE(refused.response.find("template 'bad' statement 1"), std::string::npos)
        << refused.response;
    EXPECT_FALSE(s.in_explicit_txn());
    EXPECT_EQ(Balance(1), 100);
}

TEST_F(TemplateTest, ACallInsideATransactionIsRefusedAndTheTransactionStands) {
    Ok(kTransfer);
    Session s;
    Ok("BEGIN", &s);
    Ok("UPDATE accounts SET balance = 1 WHERE id = 2", &s);
    const DispatchOutcome refused = Do("CALL transfer(1, 2, 30)", &s);
    EXPECT_EQ(refused.status.code(), StatusCode::kUnsupported) << refused.response;
    EXPECT_TRUE(s.in_explicit_txn());
    EXPECT_FALSE(s.failed());
    Ok("COMMIT", &s);
    EXPECT_EQ(Balance(1), 100);
    EXPECT_EQ(Balance(2), 1);

    // The DDL is autocommit only: a declaration commits at its statement.
    Ok("BEGIN", &s);
    EXPECT_EQ(Do("DROP TEMPLATE transfer", &s).status.code(), StatusCode::kNotImplemented);
    EXPECT_EQ(Do("CREATE TEMPLATE o () AS DELETE FROM transfers; END", &s).status.code(),
              StatusCode::kNotImplemented);
    Ok("ROLLBACK", &s);
    EXPECT_EQ(Do("CALL transfer(1, 2, 30)", &s).response,
              "CALLED transfer statements=3 rows=1,1,1");
}

TEST_F(TemplateTest, ArgumentsAreCountedAndClassedBeforeAnythingBegins) {
    Ok(kTransfer);
    Session s;
    for (const char* call : {"CALL transfer(1, 2)", "CALL transfer(1, 2, 3, 4)",
                             "CALL transfer(1, 2, 'thirty')", "CALL transfer(1, 2, 3.5)",
                             "CALL transfer(1, 2, three)"}) {
        const DispatchOutcome refused = Do(call, &s);
        EXPECT_EQ(refused.status.code(), StatusCode::kInvalidArgument)
            << call << ": " << refused.response;
        EXPECT_NE(refused.response.find("(byte "), std::string::npos) << refused.response;
        EXPECT_FALSE(s.in_explicit_txn()) << call;
    }
    EXPECT_EQ(Balance(1), 100);
    EXPECT_EQ(Transfers(), 0);
}

TEST_F(TemplateTest, ABodysLastSelectAnswersItsRowsAndAReadOnlySessionMayCallIt) {
    Ok(kTransfer);
    Ok("CREATE TEMPLATE balance_of (k int64) AS "
       "SELECT id, balance FROM accounts WHERE id = $k; END");
    Session reader;
    reader.set_role(Role::kReadOnly);
    const DispatchOutcome called = Do("CALL balance_of(2)", &reader);
    EXPECT_EQ(called.response, Local("SELECT id, balance FROM accounts WHERE id = 2") +
                                   "\\nCALLED balance_of statements=1 rows=1");
    EXPECT_EQ(called.rows_returned, 1u);
    EXPECT_EQ(called.rows_affected, 0u);
    EXPECT_FALSE(reader.in_explicit_txn());

    // A body that writes needs the rank its write does, asked before BEGIN.
    const DispatchOutcome refused = Do("CALL transfer(1, 2, 30)", &reader);
    EXPECT_EQ(refused.response.rfind("ERR permission: CALL of template 'transfer' needs", 0), 0u)
        << refused.response;
    EXPECT_FALSE(reader.in_explicit_txn());
    EXPECT_EQ(Balance(1), 100);
    // And registering is the administrator's.
    Session writer;
    writer.set_role(Role::kReadWrite);
    EXPECT_EQ(Do("DROP TEMPLATE transfer", &writer).response.rfind("ERR permission", 0), 0u);
    EXPECT_EQ(Do("CALL transfer(1, 2, 30)", &writer).response,
              "CALLED transfer statements=3 rows=1,1,1");

    // A write and then a read of what it wrote, in one call.
    Ok("CREATE TEMPLATE credit (k int64, amt int64) AS "
       "UPDATE accounts SET balance = balance + $amt WHERE id = $k; "
       "SELECT balance FROM accounts WHERE id = $k; END");
    const DispatchOutcome credited = Do("CALL credit(2, 20)");
    EXPECT_EQ(credited.response, "balance\\n100\\nCALLED credit statements=2 rows=1,1");
    EXPECT_EQ(credited.rows_affected, 1u);
}

TEST_F(TemplateTest, RegistrationProvesAWritesSyntaxAndItsTarget) {
    const std::string syntax =
        "CREATE TEMPLATE x (k int64) AS UPDATE accounts SET WHERE id = $k; END";
    const DispatchOutcome malformed = Do(syntax);
    EXPECT_FALSE(malformed.status.ok()) << malformed.response;
    // `WHERE` reads as the column a SET names; the refusal is at the word
    // after it, at its byte in the CREATE TEMPLATE statement.
    EXPECT_EQ(malformed.response,
              "ERR expected '=', got 'id' at byte " + std::to_string(syntax.find("id =")));

    const std::string missing =
        "CREATE TEMPLATE x (k int64, v int64) AS "
        "UPDATE accounts SET balance = $v WHERE id = $k; DELETE FROM nowhere WHERE id = $k; END";
    const DispatchOutcome unknown = Do(missing);
    EXPECT_EQ(unknown.status.code(), StatusCode::kNotFound) << unknown.response;
    EXPECT_NE(unknown.response.find("(byte " + std::to_string(missing.find("nowhere")) + ")"),
              std::string::npos)
        << unknown.response;
    EXPECT_EQ(Local("SELECT name FROM sys.templates").find("x"), std::string::npos);

    // A call answers one result at most: RETURNING is refused at its byte.
    const std::string returning =
        "CREATE TEMPLATE x (k int64) AS "
        "UPDATE accounts SET balance = 0 WHERE id = $k RETURNING id; "
        "SELECT id FROM accounts; END";
    const DispatchOutcome rows = Do(returning);
    EXPECT_EQ(rows.status.code(), StatusCode::kNotImplemented) << rows.response;
    EXPECT_NE(rows.response.find("(byte " + std::to_string(returning.find("RETURNING")) + ")"),
              std::string::npos)
        << rows.response;

    // Two literals a bare paste would fuse are refused here, where every
    // write is parsed bound as a call binds it.
    EXPECT_FALSE(Do("CREATE TEMPLATE x (a int64, b int64) AS "
                    "UPDATE accounts SET balance = $a$b WHERE id = 1; END")
                     .status.ok());
}

// The review's finding, `[quiet-wrong]`: `v -$d` called with -5 pasted bare
// is `v --5`, a comment that takes the WHERE with it - every row written.
TEST_F(TemplateTest, ANegativeArgumentAfterAMinusIsNotAComment) {
    Ok("CREATE TEMPLATE debit (k int64, d int64) AS "
       "UPDATE accounts SET balance = balance -$d WHERE id = $k; END");
    EXPECT_EQ(Do("CALL debit(1, -5)").response, "CALLED debit statements=1 rows=1");
    EXPECT_EQ(Balance(1), 105);
    EXPECT_EQ(Balance(2), 50);
}

// A namespace a template was created in is not dropped under it.
TEST_F(TemplateTest, ANamespaceHoldingATemplateIsNotDropped) {
    Ok("CREATE NAMESPACE app");
    Session s;
    Ok("USE app", &s);
    Ok("CREATE TEMPLATE lonely () AS SELECT id FROM public.accounts; END", &s);
    const DispatchOutcome refused = Do("DROP NAMESPACE app");
    EXPECT_FALSE(refused.status.ok()) << refused.response;
    EXPECT_NE(refused.response.find("template 'lonely' was created in it"), std::string::npos)
        << refused.response;
    Ok("DROP TEMPLATE lonely");
    Ok("DROP NAMESPACE app");
}

TEST_F(TemplateTest, ARelationATemplateNamesIsNotDroppedOrRenamedUnderIt) {
    Ok(kTransfer);
    for (const char* ddl :
         {"DROP TABLE accounts", "ALTER TABLE accounts RENAME TO ledger",
          "ALTER TABLE accounts RENAME COLUMN balance TO amount",
          "ALTER TABLE accounts DROP COLUMN balance", "DROP TABLE transfers"}) {
        const std::string reply = Do(ddl).response;
        EXPECT_EQ(reply.rfind("ERR", 0), 0u) << ddl << ": " << reply;
        EXPECT_NE(reply.find("template 'transfer' is bound to it; DROP TEMPLATE first"),
                  std::string::npos)
            << ddl << ": " << reply;
    }
    // A relation it does not name is not held.
    Ok("DROP TABLE t");
    EXPECT_EQ(Do("CALL transfer(1, 2, 30)").response, "CALLED transfer statements=3 rows=1,1,1");
    Ok("DROP TEMPLATE transfer");
    Ok("ALTER TABLE accounts RENAME COLUMN balance TO amount");
    Ok("DROP TABLE transfers");
}

// FQ-Q8 (a): a body statement is the statement it is, so a view in it is
// read as a view is anywhere - and held by the template that names it.
TEST_F(TemplateTest, ABodyReadsAViewAndHoldsIt) {
    Ok("CREATE VIEW rich AS SELECT id, balance FROM accounts WHERE balance >= 100");
    Ok("CREATE TEMPLATE richer (floor int64) AS "
       "SELECT id FROM rich WHERE balance >= $floor; END");
    EXPECT_EQ(Do("CALL richer(100)").response,
              Local("SELECT id FROM rich WHERE balance >= 100") +
                  "\\nCALLED richer statements=1 rows=1");
    const std::string reply = Do("DROP VIEW rich").response;
    EXPECT_EQ(reply.rfind("ERR", 0), 0u) << reply;
    EXPECT_NE(reply.find("template 'richer' is bound to it; DROP TEMPLATE first"), std::string::npos)
        << reply;
    Ok("DROP TEMPLATE richer");
    Ok("DROP VIEW rich");
}

TEST_F(TemplateTest, ATemplateIsCalledFromTheNamespaceItWasCreatedIn) {
    Ok(kTransfer);
    Ok("CREATE NAMESPACE app");
    Session s;
    Ok("USE app", &s);
    const DispatchOutcome refused = Do("CALL transfer(1, 2, 30)", &s);
    EXPECT_EQ(refused.status.code(), StatusCode::kNotImplemented) << refused.response;
    EXPECT_NE(refused.response.find("USE public"), std::string::npos) << refused.response;
    EXPECT_FALSE(s.in_explicit_txn());
    Ok("USE public", &s);
    EXPECT_EQ(Do("CALL transfer(1, 2, 30)", &s).response,
              "CALLED transfer statements=3 rows=1,1,1");
}

// ---- FQ-S2: the instance's table ----------------------------------------------

TEST(TemplateTableTest, ADefinitionKeptUnderAnotherWordIsDroppedNotServed) {
    exec::TemplateTable table;
    auto kept = std::make_shared<exec::KeptTemplate>();
    kept->name = "Transfer";
    kept->schema_word = 7;
    table.Keep(kept);
    EXPECT_EQ(table.fills(), 1u);
    EXPECT_TRUE(table.Holds("transfer", 7));
    EXPECT_FALSE(table.Holds("transfer", 8));
    EXPECT_EQ(table.Find("TRANSFER", 7), kept);
    EXPECT_EQ(table.hits(), 1u);
    // A call under a moved word is not served, and the entry goes with it.
    EXPECT_EQ(table.Find("transfer", 8), nullptr);
    EXPECT_EQ(table.Find("transfer", 7), nullptr);
    EXPECT_EQ(table.hits(), 1u);

    // Bounded: a name past its partition's share is not kept, and every
    // name asked answers its own definition or nothing.
    std::size_t held = 0;
    const std::size_t names =
        2 * exec::TemplateTable::kPartitions * exec::TemplateTable::kMaxKeptPerPartition;
    for (std::size_t i = 0; i < names; ++i) {
        auto one = std::make_shared<exec::KeptTemplate>();
        one->name = "t" + std::to_string(i);
        table.Keep(one);
    }
    for (std::size_t i = 0; i < names; ++i) {
        const auto found = table.Find("t" + std::to_string(i), 0);
        if (found == nullptr) continue;
        EXPECT_EQ(found->name, "t" + std::to_string(i));
        ++held;
    }
    EXPECT_GT(held, 0u);
    EXPECT_LE(held, exec::TemplateTable::kPartitions * exec::TemplateTable::kMaxKeptPerPartition);
    // A full partition gives up what it holds under another word: after the
    // word moves, new names are kept again without a template DDL.
    std::size_t kept_under_new_word = 0;
    for (std::size_t i = 0; i < names; ++i) {
        auto one = std::make_shared<exec::KeptTemplate>();
        one->name = "n" + std::to_string(i);
        one->schema_word = 1;
        table.Keep(one);
        if (table.Holds(one->name, 1)) ++kept_under_new_word;
    }
    EXPECT_EQ(kept_under_new_word, held);
    table.Clear();
    EXPECT_FALSE(table.Holds("n0", 1));
}

TEST_F(TemplateTest, ASecondCallReadsItsDefinitionFromTheInstancesTable) {
    Ok(kTransfer);
    exec::TemplateTable& table = dispatcher_->template_table();
    EXPECT_EQ(Local("SELECT kept FROM sys.templates"), "kept\\n0");
    Ok("CALL transfer(1, 2, 30)");
    EXPECT_EQ(table.fills(), 1u);
    EXPECT_EQ(table.hits(), 0u);
    EXPECT_EQ(Local("SELECT kept FROM sys.templates"), "kept\\n1");
    Ok("CALL transfer(2, 1, 5)");
    EXPECT_EQ(table.fills(), 1u);
    EXPECT_EQ(table.hits(), 1u);
    EXPECT_EQ(Balance(1), 75);
    EXPECT_EQ(Balance(2), 75);
    // A call refused before it begins, and one refused in its body, are
    // served their definition from the table too, and leave it as it was.
    EXPECT_FALSE(Do("CALL transfer(1, 2)").status.ok());
    EXPECT_EQ(Do("CALL transfer(1, 2, 1)").status.code(), StatusCode::kAlreadyExists);
    EXPECT_EQ(table.fills(), 1u);
    EXPECT_EQ(table.hits(), 3u);
    EXPECT_EQ(Balance(1), 75);
}

// FQ-R4, `[quiet-wrong]`: a name dropped and registered again with another
// body runs the new body, never the definition the table held.
TEST_F(TemplateTest, ADroppedTemplatesDefinitionIsNeverServedAgain) {
    Ok("CREATE TEMPLATE pay (k int64) AS "
       "UPDATE accounts SET balance = balance + 1 WHERE id = $k; END");
    Ok("CALL pay(1)");
    Ok("CALL pay(1)");
    EXPECT_EQ(Balance(1), 102);
    EXPECT_EQ(dispatcher_->template_table().hits(), 1u);
    Ok("DROP TEMPLATE pay");
    EXPECT_EQ(Do("CALL pay(1)").status.code(), StatusCode::kNotFound);
    Ok("CREATE TEMPLATE pay (k int64) AS "
       "UPDATE accounts SET balance = balance + 100 WHERE id = $k; END");
    Ok("CALL pay(1)");
    EXPECT_EQ(Balance(1), 202);
    Ok("CALL pay(1)");
    EXPECT_EQ(Balance(1), 302);
    // Another template registered beside it empties the table as well: the
    // next call reads its row again and answers the same.
    const std::uint64_t fills = dispatcher_->template_table().fills();
    Ok("CREATE TEMPLATE other () AS DELETE FROM transfers; END");
    Ok("CALL pay(1)");
    EXPECT_EQ(Balance(1), 402);
    EXPECT_EQ(dispatcher_->template_table().fills(), fills + 1);
}

// A DDL on a relation a body names changes nothing a definition holds: the
// statement is bound at each call, against the relation as it then stands.
TEST_F(TemplateTest, ADdlOnARelationABodyNamesLeavesTheCallRight) {
    Ok("CREATE TEMPLATE richest () AS "
       "SELECT id FROM accounts WHERE balance >= 100; END");
    const std::string walked = Do("CALL richest()").response;
    EXPECT_EQ(walked, "id\\n1\\nCALLED richest statements=1 rows=1");
    exec::TemplateTable& table = dispatcher_->template_table();
    const std::uint64_t hits = table.hits();
    Ok("CREATE INDEX accounts_balance ON accounts (balance)");
    EXPECT_EQ(Do("CALL richest()").response, walked);
    // This fixture's catalog has no instance word to move, so the call
    // after the index was served the definition the table held: the kept
    // definition, bound against the relation as it now stands.
    EXPECT_EQ(table.hits(), hits + 1);
    Ok("UPDATE accounts SET balance = 500 WHERE id = 2");
    EXPECT_EQ(Do("CALL richest()").response,
              Local("SELECT id FROM accounts WHERE balance >= 100") +
                  "\\nCALLED richest statements=1 rows=2");
    Ok("DROP INDEX accounts_balance");
    EXPECT_EQ(Do("CALL richest()").response,
              Local("SELECT id FROM accounts WHERE balance >= 100") +
                  "\\nCALLED richest statements=1 rows=2");
}

// ---- The served path: a body statement that pauses, and one that waits -------

// ---- FQ-S3: a body statement's parse, kept ---------------------------------

TEST_F(TemplateTest, ACallsStatementsRunFromTheirKeptParses) {
    Ok(kTransfer);
    Session s;
    const std::uint64_t before = dispatcher_->template_parses_served();
    EXPECT_EQ(Do("CALL transfer(1, 2, 30)", &s).response,
              "CALLED transfer statements=3 rows=1,1,1");
    EXPECT_EQ(dispatcher_->template_parses_served(), before + 3);
    EXPECT_EQ(s.bound_statement(), nullptr);  // nothing of the call is left on the session
    const std::string listed = Local("SELECT name, kept, kept_parses FROM sys.templates");
    EXPECT_NE(listed.find("transfer,1,3"), std::string::npos) << listed;

    // An argument that is no hole's value - NULL is shape - sends the
    // statements it lands in to their bound text, and they answer as before.
    Ok("CREATE TEMPLATE setb (k int64, v int64) AS "
       "UPDATE accounts SET balance = $v WHERE id = $k; "
       "SELECT balance FROM accounts WHERE id = $k; END");
    const std::uint64_t mid = dispatcher_->template_parses_served();
    const DispatchOutcome refused = Do("CALL setb(1, NULL)", &s);
    EXPECT_FALSE(refused.status.ok()) << refused.response;
    EXPECT_EQ(dispatcher_->template_parses_served(), mid);
    EXPECT_EQ(Balance(1), 70);
    const DispatchOutcome set = Do("CALL setb(1, 7)", &s);
    EXPECT_NE(set.response.find("CALLED setb statements=2 rows=1,1"), std::string::npos)
        << set.response;
    EXPECT_EQ(dispatcher_->template_parses_served(), mid + 2);
    EXPECT_EQ(Balance(1), 7);

    // Off, every statement parses its text.
    dispatcher_->set_template_parses_kept(false);
    Ok("CALL setb(1, 8)", &s);
    EXPECT_EQ(dispatcher_->template_parses_served(), mid + 2);
    EXPECT_EQ(Balance(1), 8);
}

TEST_F(TemplateTest, AStatementRunFromItsKeptParseAnswersWhatItsBoundTextDoes) {
    // `[quiet-wrong]` (EA-R1, carried to a template's holes): the same
    // bodies over two relations of one content, one run from kept parses and
    // one from bound text, every reply compared byte for byte - rows, counts
    // and refusals with the bytes they name.
    const auto bodies = [](const std::string& x) {
        return std::vector<std::string>{
            "CREATE TEMPLATE ins_" + x + " (a int64, n int64, d decimal(18,2), s varchar(32)) AS "
            "INSERT INTO m_" + x + " (id, n, d, s) VALUES ($a, $n, $d, $s); END",
            "CREATE TEMPLATE upd_" + x + " (a int64, n int64) AS "
            "UPDATE m_" + x + " SET n = n -$n WHERE id = $a; END",
            "CREATE TEMPLATE sel_" + x + " (a int64) AS "
            "SELECT id, n, d, s FROM m_" + x + " WHERE id = $a; END",
            "CREATE TEMPLATE rng_" + x + " (lo int64, hi int64) AS "
            "SELECT id, n FROM m_" + x + " WHERE id >= $lo AND id <= $hi ORDER BY id; END",
            "CREATE TEMPLATE str_" + x + " (s varchar(32)) AS "
            "SELECT id FROM m_" + x + " WHERE s = $s; END",
            "CREATE TEMPLATE del_" + x + " (a int64) AS DELETE FROM m_" + x + " WHERE id = $a; END",
            // A refusal that is the call's and names a byte after a hole: a
            // bare literal against its column, at the row's encode.
            "CREATE TEMPLATE bad_" + x + " (a int64) AS "
            "INSERT INTO m_" + x + " (id, n, d, s) VALUES (9, $a, 1.5, $a); END",
            "CREATE TEMPLATE wr_" + x + " (s varchar(8)) AS "
            "UPDATE m_" + x + " SET n = $s WHERE id = 1; END",
            // Compared values computed from the call's: refusals of the fold
            // (a zero divisor, an overflow) in the order the text meets them.
            "CREATE TEMPLATE cmp_" + x + " (a int64, n int64) AS "
            "UPDATE m_" + x + " SET n = n + $n WHERE id = $a / $n; "
            "SELECT id, n FROM m_" + x + " WHERE id BETWEEN $a / $n AND $a * $n ORDER BY id; END",
            "CREATE TEMPLATE mix_" + x + " (a int64, b int64, n int64) AS "
            "UPDATE m_" + x + " SET n = n + $n WHERE id = $a; "
            "INSERT INTO m_" + x + " (id, n, d, s) VALUES ($b, $n, 1.25, 'mix'); "
            "SELECT id, n FROM m_" + x + " WHERE id = $b; END",
            // Forms the native compile may hand to the query layer, which
            // reads the bound text again: its refusal's byte is that text's.
            "CREATE TEMPLATE agg_" + x + " (a int64) AS "
            "SELECT s, COUNT(*) FROM m_" + x + " WHERE n >= $a GROUP BY s ORDER BY s; END",
            "CREATE TEMPLATE aggbad_" + x + " (a int64) AS "
            "SELECT s, COUNT(*) FROM m_" + x + " WHERE n >= $a GROUP BY nope ORDER BY s; END",
        };
    };
    const auto calls = [](const std::string& x) {
        return std::vector<std::string>{
            "CALL ins_" + x + "(1, 10, 12.50, 'abc')",
            "CALL ins_" + x + "(2, -5, -0.75, 'its')",
            "CALL ins_" + x + "(3, 0, 7, '')",
            "CALL ins_" + x + "(1, 1, 1.00, 'again')",
            "CALL ins_" + x + "(4, NULL, 1.00, 'null')",
            "CALL ins_" + x + "(0, 1, 1.00, 'zero key')",
            "CALL upd_" + x + "(1, 3)",
            "CALL upd_" + x + "(1, -4)",
            "CALL upd_" + x + "(99, 1)",
            "CALL sel_" + x + "(1)",
            "CALL sel_" + x + "(2)",
            "CALL sel_" + x + "(-1)",
            "CALL sel_" + x + "(99999999999999999999)",
            "CALL sel_" + x + "(4503599627370496)",
            "CALL rng_" + x + "(1, 3)",
            "CALL rng_" + x + "(3, 1)",
            "CALL str_" + x + "('abc')",
            "CALL str_" + x + "('its')",
            "CALL str_" + x + "('')",
            "CALL del_" + x + "(3)",
            "CALL del_" + x + "(3)",
            "CALL bad_" + x + "(123456789)",
            "CALL wr_" + x + "('x')",
            "CALL cmp_" + x + "(4, 2)",
            "CALL cmp_" + x + "(4, 0)",
            "CALL cmp_" + x + "(9223372036854775807, 2)",
            "CALL cmp_" + x + "(NULL, 2)",
            "CALL cmp_" + x + "('4', 2)",
            "CALL cmp_" + x + "(2, 1)",
            "CALL mix_" + x + "(1, 5, 2)",
            "CALL mix_" + x + "(1, 5, 2)",
            "CALL mix_" + x + "(2, 6, -1)",
            "CALL rng_" + x + "(1, 9)",
            "CALL agg_" + x + "(-100000)",
            "CALL aggbad_" + x + "(-100000)",
        };
    };
    const auto run = [&](const std::string& x, bool kept) {
        Ok("CREATE TABLE m_" + x + " (id int64, n int64, d decimal(18,2), s varchar(32))");
        return RepliesOf(x, kept, bodies(x), calls(x));
    };
    const std::uint64_t before = dispatcher_->template_parses_served();
    const std::vector<std::string> text = run("tx", false);
    EXPECT_EQ(dispatcher_->template_parses_served(), before);
    const std::vector<std::string> kept = run("kp", true);
    EXPECT_GT(dispatcher_->template_parses_served(), before + 20);
    ASSERT_EQ(text.size(), kept.size());
    const std::vector<std::string> asked = calls("**");
    for (std::size_t i = 0; i < text.size(); ++i) {
        EXPECT_EQ(kept[i], text[i]) << asked[i];
    }
    // The series is not vacuous: it answered rows, counts and refusals.
    EXPECT_NE(text[9].find("abc"), std::string::npos) << text[9];
    EXPECT_NE(text[3].rfind("0|", 0), 0u) << text[3];
    EXPECT_NE(text[21].find("of the template's source"), std::string::npos) << text[21];
}

// A write's expressions are typed over the kept parse's own nodes, each hole
// answered from the call's values: every kind of value in every place an
// expression holds one, against the same statement's text.
TEST_F(TemplateTest, AWritesExpressionsReadTheirHolesInPlaceAsItsTextReadsThem) {
    const auto bodies = [](const std::string& x) {
        const std::string t = "e_" + x;
        const std::string n = "_" + x;
        return std::vector<std::string>{
            "CREATE TEMPLATE ins" + n + " (a int64, k int64, d decimal(18,2), s varchar(32)) AS "
            "INSERT INTO " + t + " VALUES ($a, $k * 2 + 1, $d + 1.25, SUBSTRING($s || '-x', 1, 5), "
            "'2026-01-02'); END",
            "CREATE TEMPLATE two" + n + " (a int64, b int64, k int64) AS "
            "INSERT INTO " + t + " (id, n, d, s, day) VALUES ($a, $k, 1.5, 'p', '2026-01-02'), "
            "($b, 0 - $k, 2.5, UPPER('q'), '2026-01-03'); END",
            "CREATE TEMPLATE num" + n + " (a int64, k int64) AS "
            "UPDATE " + t + " SET n = n - $k + CASE WHEN n >= $k + 10 THEN 0 ELSE 91 END, "
            "d = d * $k WHERE id = $a; END",
            "CREATE TEMPLATE dec" + n + " (a int64, v decimal(18,2)) AS "
            "UPDATE " + t + " SET d = d + $v, n = COALESCE($a, n) WHERE id = $a; END",
            "CREATE TEMPLATE rnd" + n + " (a int64, p int64) AS "
            "UPDATE " + t + " SET d = CAST(ROUND(d / 3, $p) AS decimal(18,2)) WHERE id = $a; END",
            "CREATE TEMPLATE cat" + n + " (a int64, s varchar(32)) AS "
            "UPDATE " + t + " SET s = SUBSTRING($s || s, 1, 8), n = $a WHERE id = $a; END",
            "CREATE TEMPLATE day" + n + " (a int64, k int64) AS "
            "UPDATE " + t + " SET day = day + $k WHERE id = $a; END",
            "CREATE TEMPLATE div" + n + " (a int64, k int64) AS "
            "UPDATE " + t + " SET n = 100 / $k WHERE id = $a; END",
            "CREATE TEMPLATE idv" + n + " (a int64, k int64) AS "
            "INSERT INTO " + t + " VALUES ($a, 100 / $k, 1.5, 's', '2026-01-02'); END",
            "CREATE TEMPLATE nop" + n + " (a int64, k int64) AS "
            "INSERT INTO " + t + " VALUES ($a, $k + 1, 1.5, 's', '2026-01-02') "
            "ON CONFLICT (id) DO NOTHING; END",
            "CREATE TEMPLATE ups" + n + " (a int64, k int64) AS "
            "INSERT INTO " + t + " VALUES ($a, $k + 1, 1.5, 's', '2026-01-02') "
            "ON CONFLICT (id) DO UPDATE SET n = e_" + x + ".n + EXCLUDED.n + $k, s = 'up'; END",
            "CREATE TEMPLATE car" + n + " (a int64, b int64, s varchar(32)) AS "
            "UPDATE " + t + " SET n = n + 1 WHERE id = $a RETURNING n, d, s INTO $n, $d, $t; "
            "INSERT INTO " + t + " VALUES ($b, $n * 2, $d + 0.25, $s || $t, '2026-01-02'); END",
            "CREATE TEMPLATE all" + n + " () AS "
            "SELECT id, n, d, s, day FROM " + t + " WHERE id >= 0 ORDER BY id; END",
        };
    };
    const auto calls = [](const std::string& x) {
        std::vector<std::string> out;
        for (const char* call :
             {"ins(1, 10, 12.50, 'abc')", "ins(2, -5, -0.75, '')", "ins(3, 4, 7, 'it')",
              "ins(4, 9223372036854775807, 1.00, 'x')", "ins(5, 99999999999999999999, 1.00, 'x')",
              "ins(5, NULL, 1.00, 'x')", "ins(5, 1, NULL, 'x')", "two(10, 11, 7)",
              "two(12, 10, 7)", "num(1, 3)", "num(1, 1)", "num(2, -4)", "dec(1, 0.75)", "dec(1, 2)",
              "dec(1, -99999999999999.99)", "rnd(1, 1)", "rnd(1, 2)", "rnd(1, 0)", "rnd(1, -1)",
              "rnd(1, 39)", "rnd(1, 99999999999999999999)", "cat(1, 'zz')", "cat(2, 'longer text')",
              "cat(3, '')", "day(1, 30)", "day(1, -3)", "day(1, 99999999)", "div(1, 7)", "div(1, 0)",
              "idv(20, 7)", "idv(21, 0)", "nop(1, 5)", "nop(30, 5)", "ups(1, 5)", "ups(31, 5)",
              "car(1, 40, 'k')", "car(2, 41, 'k')", "car(99, 42, 'k')", "all()"}) {
            std::string text = call;
            text.insert(text.find('('), "_" + x);
            out.push_back("CALL " + text);
        }
        return out;
    };
    const auto run = [&](const std::string& x, bool kept) {
        Ok("CREATE TABLE e_" + x +
           " (id int64, n int64, d decimal(18,2), s varchar(32), day date)");
        return RepliesOf(x, kept, bodies(x), calls(x));
    };
    const std::vector<std::string> text = run("tx", false);
    const std::uint64_t before = dispatcher_->template_parses_served();
    const std::vector<std::string> kept = run("kp", true);
    EXPECT_GT(dispatcher_->template_parses_served(), before + 30);
    const std::vector<std::string> asked = calls("**");
    ASSERT_EQ(text.size(), kept.size());
    std::size_t refused = 0;
    std::size_t carried = 0;
    for (std::size_t i = 0; i < text.size(); ++i) {
        if (asked[i].find("car_") != std::string::npos) {
            // A carried value has no text: only the kept run answers one.
            EXPECT_NE(text[i].rfind("0|", 0), 0u) << text[i];
            ++carried;
            continue;
        }
        if (i + 1 == text.size()) continue;  // read below, the carried rows apart
        EXPECT_EQ(kept[i], text[i]) << asked[i];
        refused += text[i].rfind("0|", 0) != 0 ? 1 : 0;
    }
    EXPECT_EQ(carried, 3u);
    EXPECT_GE(refused, 10u);  // typing's, evaluation's and the encode's
    EXPECT_LT(refused, 20u);
    // The rows as they stand. The carrying calls wrote only in the kept run,
    // so they are taken back there before the two are compared.
    const std::string rows = Local("SELECT id, n, d, s FROM e_kp WHERE id >= 40 ORDER BY id");
    const std::string from = Local("SELECT n, d, s FROM e_kp WHERE id = 1");
    EXPECT_NE(rows.find("\\n40,"), std::string::npos) << rows << " of " << from;
    EXPECT_NE(rows.find("\\n41,"), std::string::npos) << rows;
    EXPECT_EQ(rows.find("\\n42,"), std::string::npos) << rows;
    Ok("DELETE FROM e_kp WHERE id >= 40");
    Ok("UPDATE e_kp SET n = n - 1 WHERE id IN (1, 2)");
    const std::string left = Local("SELECT id, n, d, s, day FROM e_kp ORDER BY id");
    EXPECT_EQ(left, Local("SELECT id, n, d, s, day FROM e_tx ORDER BY id"));
    EXPECT_NE(left.find("\\n31,6,"), std::string::npos) << left;
}

// One template's kept parses are every session's and every call's: a call's
// values never reach the parse another reads.
TEST_F(TemplateTest, TwoSessionsCallingOneTemplateEachWriteTheirOwnValues) {
    Ok("CREATE TABLE notes (id int64, n int64, s varchar(32))");
    Ok("CREATE TEMPLATE note (a int64, b int64, k int64, s varchar(32)) AS "
       "UPDATE accounts SET balance = balance + $k * 2 WHERE id = $a; "
       "INSERT INTO notes VALUES ($b, $k + 1, $s || '!'); END");
    Session holder;
    Ok("BEGIN", &holder);
    Ok("UPDATE accounts SET balance = 0 WHERE id = 1", &holder);
    // The first call waits at its UPDATE; the second runs the same two parses
    // with other values, whole, before the first goes on.
    Session waiting;
    Started call = Start("CALL note(1, 7, 5, 'first')", waiting);
    Pump(4);
    ASSERT_FALSE(*call.done) << call.out->response;
    Session other;
    EXPECT_EQ(Do("CALL note(2, 8, 100, 'second')", &other).response,
              "CALLED note statements=2 rows=1,1");
    (void)RunAsync("ROLLBACK", holder);
    for (int i = 0; i < 64 && !*call.done; ++i) Pump(1);
    ASSERT_TRUE(*call.done);
    EXPECT_EQ(call.out->response, "CALLED note statements=2 rows=1,1");
    EXPECT_EQ(Balance(1), 110);
    EXPECT_EQ(Balance(2), 250);
    EXPECT_EQ(Local("SELECT id, n, s FROM notes ORDER BY id"),
              "id,n,s\\n7,6,first!\\n8,101,second!");
}

// The places a hole's value decides more than a cell: the key a row moves to,
// the parent a foreign key names, and two columns that read each other.
TEST_F(TemplateTest, AHoleInAKeyAForeignKeyAndASwapIsTheCallsValue) {
    Ok("CREATE TABLE parent (id int64, v int64) BTREE");
    Ok("INSERT INTO parent VALUES (1, 0), (3, 0)");
    Ok("CREATE TABLE child (id int64, p int64 REFERENCES parent, a int64, b int64) BTREE");
    Ok("INSERT INTO child VALUES (1, 1, 10, 20)");
    Ok("CREATE TEMPLATE swap (k int64, d int64) AS "
       "UPDATE child SET a = b + $d, b = a - $d WHERE id = $k; END");
    Ok("CREATE TEMPLATE adopt (k int64, q int64) AS "
       "UPDATE child SET p = $q + 1 WHERE id = $k; END");
    Ok("CREATE TEMPLATE born (k int64, q int64) AS "
       "INSERT INTO child VALUES ($k, $q + 1, $q, 0); END");
    Ok("CREATE TEMPLATE move (k int64, d int64) AS "
       "UPDATE child SET id = $k + $d, a = a + $d WHERE id = $k; END");
    const std::uint64_t before = dispatcher_->template_parses_served();
    Session s;
    EXPECT_EQ(Do("CALL swap(1, 1)", &s).response, "CALLED swap statements=1 rows=1");
    EXPECT_EQ(Local("SELECT p, a, b FROM child WHERE id = 1"), "p,a,b\\n1,21,9");
    // A constant over a hole is still a constant: its parent is checked.
    EXPECT_EQ(Do("CALL adopt(1, 2)", &s).response, "CALLED adopt statements=1 rows=1");
    EXPECT_EQ(Do("CALL adopt(1, 8)", &s).status.code(), StatusCode::kFkViolation);
    EXPECT_EQ(Do("CALL born(2, 0)", &s).response, "CALLED born statements=1 rows=1");
    EXPECT_EQ(Do("CALL born(4, 8)", &s).status.code(), StatusCode::kFkViolation);
    EXPECT_EQ(Do("CALL move(1, 100)", &s).response, "CALLED move statements=1 rows=1");
    EXPECT_EQ(Local("SELECT id, p, a, b FROM child ORDER BY id"),
              "id,p,a,b\\n2,1,0,0\\n101,3,121,9");
    EXPECT_GE(dispatcher_->template_parses_served(), before + 6);
}

// A call's columns are the relation's as it finds them, whatever an earlier
// call typed.
TEST_F(TemplateTest, AColumnDdlBetweenTwoCallsIsReadByTheSecond) {
    Ok("CREATE TABLE shape (id int64, a int64, b int64) SPARE 1");
    Ok("INSERT INTO shape VALUES (1, 10, 20)");
    Ok("CREATE TEMPLATE put (k int64, v int64) AS "
       "INSERT INTO shape VALUES ($k, $v + 1, $v + 2); "
       "UPDATE shape SET b = b + $v WHERE id = 1 RETURNING b INTO $b; "
       "UPDATE shape SET a = $b WHERE id = 1; END");
    Ok("CREATE TEMPLATE bump (v int64) AS "
       "UPDATE shape SET a = a + $v, b = b - $v * 2 WHERE id = 1; END");
    Session s;
    EXPECT_EQ(Do("CALL put(2, 5)", &s).response, "CALLED put statements=3 rows=1,1,1");
    EXPECT_EQ(Local("SELECT id, a, b FROM shape ORDER BY id"), "id,a,b\\n1,25,25\\n2,6,7");
    Ok("ALTER TABLE shape ADD COLUMN c int64 NULL");
    // A positional row is read against the columns as they stand.
    const DispatchOutcome refused = Do("CALL put(3, 5)", &s);
    EXPECT_FALSE(refused.status.ok()) << refused.response;
    EXPECT_NE(refused.response.find("expected 4 value(s)"), std::string::npos) << refused.response;
    // An UPDATE's columns are found by name in the relation as it stands.
    EXPECT_EQ(Do("CALL bump(3)", &s).response, "CALLED bump statements=1 rows=1");
    EXPECT_EQ(Local("SELECT id, a, b, c FROM shape ORDER BY id"),
              "id,a,b,c\\n1,28,19,NULL\\n2,6,7,NULL");
}

// **A template's write typed once answers every later call as its text does**
// (`exec/kept_write.hpp`): one statement called with values of other kinds in
// turn, past a type's range and back, its relation altered between two
// calls, an `ADD COLUMN` rolled back, its columns renamed and retyped under a
// template registered again - every reply and every row against the run whose
// every call types its own, a DDL before each. A stale tree writes the wrong
// column or the wrong value here.
TEST_F(TemplateTest, AWriteTypedOnceAnswersEachCallAsTypedAnew) {
    const auto run = [&](const std::string& x, bool anew) {
        const std::string n = "_" + x;
        const std::string t = "k" + n;
        Ok("CREATE TABLE " + t +
           " (id int64, pad int64 NULL, a int32, b int64, d decimal(10,2), s varchar(32), "
           "day date) SPARE 8");
        Ok("INSERT INTO " + t + " VALUES (1, 7, 10, 20, 1.50, 'one', '2026-01-01')");
        const std::vector<std::string> bodies = {
            "CREATE TEMPLATE upd" + n + " (v decimal(18,2), w varchar(32), k int64) AS "
            "UPDATE " + t + " SET d = d + $v, s = SUBSTRING(s || $w, 1, 12), b = b * 2 - $k "
            "WHERE id = 1; END",
            "CREATE TEMPLATE swp" + n + " (k int64) AS "
            "UPDATE " + t + " SET a = a + $k, b = b + $k * 3 WHERE id = 1; END",
            "CREATE TEMPLATE put" + n + " (i int64, k int64, v decimal(18,2)) AS "
            "INSERT INTO " + t + " (id, a, b, d, s, day) VALUES "
            "($i, $k + 1, 100 / $k, $v + 0.25, 'p', '2026-01-02'); END",
            "CREATE TEMPLATE nmr" + n + " (v decimal(18,2)) AS "
            "UPDATE " + t + " SET s = CAST($v AS varchar), d = CAST($v AS decimal(10,2)) "
            "WHERE id = 1; END",
            "CREATE TEMPLATE now" + n + " (k int64) AS "
            "UPDATE " + t + " SET day = CURRENT_DATE + $k, b = b + $k WHERE id = 1; END",
            "CREATE TEMPLATE car" + n + " (i int64, q varchar(64)) AS "
            "UPDATE " + t + " SET s = SUBSTRING($q, 1, 2) || $q || SUBSTRING($q, 1, 2) "
            "WHERE id = 1 RETURNING s, b INTO $s, $b; "
            "INSERT INTO " + t + " (id, a, b, d, s, day) VALUES "
            "($i, 1, $b, 1.5, $s, '2026-01-02') RETURNING s INTO $t; "
            "UPDATE " + t + " SET s = $t || '!' WHERE id = $i; END",
        };
        const std::string all = "SELECT * FROM " + t + " ORDER BY id";
        const std::string calls = "upd_x(0.75, 'a', 1)|upd_x(2, 'b', 2)|upd_x(0.05, '', 3)|"
                                  "upd_x(99999999.99, 'c', 4)|upd_x(1.5, NULL, 5)|"
                                  "upd_x(1.5, 'it', 9223372036854775807)|upd_x(-1, 'd', 6)|"
                                  "swp_x(1)|swp_x(2147483647)|swp_x(3000000000)|swp_x(-2)|"
                                  "nmr_x(1.5)|nmr_x(12.25)|nmr_x(7)|nmr_x(0.5)|now_x(1)|now_x(-1)";
        std::vector<std::string> out;
        int key = 10;
        bool renamed = false;
        const auto series = [&] {
            std::vector<std::string> asked;
            for (std::size_t at = 0; at <= calls.size();) {
                const std::size_t end = std::min(calls.find('|', at), calls.size());
                std::string call = calls.substr(at, end - at);
                call.replace(call.find("_x"), 2, n);
                asked.push_back("CALL " + call);
                at = end + 1;
            }
            // An evaluation's refusal in one expression and a typing's in the
            // next: the first stands, on a first call and on a later one.
            for (const char* put : {"5, 1.5", "0, 1.5", "4, 3", "0, 999999999999.99",
                                    "2, 999999999999.99", "3000000000, 1.5", "6, 0.5"}) {
                asked.push_back("CALL put" + n + "(" + std::to_string(++key) + ", " + put + ")");
            }
            for (const char* text : {"'ab'", "'a text wider than its cell of 32 bytes'", "''",
                                     "NULL", "'cd'"}) {
                asked.push_back("CALL car" + n + "(" + std::to_string(++key) + ", " + text + ")");
            }
            for (const std::string& call : asked) {
                if (anew) {
                    Ok(renamed ? "ALTER TABLE transfers RENAME COLUMN amount TO amt"
                               : "ALTER TABLE transfers RENAME COLUMN amt TO amount");
                    renamed = !renamed;
                }
                out.push_back(RepliesOf(x, true, {}, {call}).at(0));
            }
            out.push_back(Local(all));
        };
        const auto alter = [&](const std::string& ddl) { Ok("ALTER TABLE " + t + " " + ddl); };
        for (const std::string& body : bodies) Ok(body);
        series();
        alter("ADD COLUMN z int64 NULL");
        series();
        Session ddl;
        Ok("BEGIN", &ddl);
        Ok("ALTER TABLE " + t + " ADD COLUMN y int64 NULL", &ddl);
        Ok("ROLLBACK", &ddl);
        series();
        // The names stand at other positions and under other types.
        for (const char* name : {"upd", "swp", "put", "nmr", "now", "car"}) {
            Ok("DROP TEMPLATE " + (name + n));
        }
        alter("DROP COLUMN pad");
        alter("DROP COLUMN d");
        alter("ADD COLUMN d decimal(10,2) NULL");
        alter("RENAME COLUMN a TO tmp");
        alter("RENAME COLUMN b TO a");
        alter("RENAME COLUMN tmp TO b");
        Ok("UPDATE " + t + " SET a = 10, b = 20, d = 1.5 WHERE id = 1");
        for (const std::string& body : bodies) Ok(body);
        series();
        return out;
    };
    const std::vector<std::string> anew_replies = run("tx", true);
    EXPECT_EQ(dispatcher_->kept_writes_served(), 0u);
    const std::vector<std::string> kept = run("kp", false);
    EXPECT_GT(dispatcher_->kept_writes_served(), 20u);
    ASSERT_EQ(anew_replies.size(), kept.size());
    std::size_t refused = 0;
    for (std::size_t i = 0; i < anew_replies.size(); ++i) {
        EXPECT_EQ(kept[i], anew_replies[i]) << "reply " << i;
        refused += anew_replies[i].find("|ERR") != std::string::npos ? 1 : 0;
    }
    EXPECT_GT(refused, 20u);
    EXPECT_LT(refused, anew_replies.size() / 2);
}

// `RETURNING` answers the row the statement wrote, by each way a row is
// written: what a read of it in the same transaction answers.
TEST_F(TemplateTest, AWritesReturningIsTheRowAReadFinds) {
    Ok("CREATE TABLE wrote (id int64 PRIMARY KEY, n int64, s varchar(16), t varchar(16) NULL) "
       "BTREE");
    const std::string wide = "a text wider than its sixteen bytes";
    const auto same = [&](const std::string& write, const std::string& where) {
        Session s;
        Ok("BEGIN", &s);
        const std::string wrote = Do(write + " RETURNING *", &s).response;
        const std::string read =
            Do("SELECT * FROM wrote WHERE " + where + " ORDER BY id", &s).response;
        EXPECT_EQ(wrote.substr(0, read.size() + 2), read + "\\n") << write;
        Ok("COMMIT", &s);
    };
    same("INSERT INTO wrote VALUES (1, 5, '" + wide + "', NULL)", "id = 1");
    same("INSERT INTO wrote VALUES (2, 6, 'b', 'x'), (3, 7, 'c', '" + wide + "')",
         "id IN (2, 3)");
    same("UPDATE wrote SET s = '" + wide + "!', n = n + 1 WHERE id = 2", "id = 2");
    same("UPDATE wrote SET t = NULL WHERE id = 3", "id = 3");
    same("UPDATE wrote SET n = n * 2 WHERE n > 0", "id > 0");
    same("UPDATE wrote SET id = 9, n = 1 WHERE id = 1", "id = 9");
    same("INSERT INTO wrote VALUES (9, 0, 'z', 'y') "
         "ON CONFLICT (id) DO UPDATE SET s = EXCLUDED.s, n = wrote.n + 40",
         "id = 9");
    same("INSERT INTO wrote VALUES (10, 0, 'z', 'y') "
         "ON CONFLICT (id) DO UPDATE SET s = 'never'",
         "id = 10");
}

// **A body's `WHERE` and its point read compiled once answer every later call
// as their text does** (`exec/kept_write.hpp`, `exec/kept_chain.hpp`): each
// call beside its statements' own text over a twin relation, both altered
// between two calls, their columns renamed under a template registered again
// and a view created: a stale compiled form reads or writes
// another column's rows here.
TEST_F(TemplateTest, AWhereAndAPointReadCompiledOnceAnswerAsTheirText) {
    // `key` and `is` are how the body writes `$k` and `$v`: the names, or
    // arithmetic that computes them.
    const auto registered = [&](const std::string& clause, const std::string& key = "$k",
                                const std::string& is = "$v") {
        Ok("CREATE TEMPLATE look (k int64, v int64) AS SELECT * FROM called WHERE id = " + key +
           " AND a = " + is + clause + "; END");
        Ok("CREATE TEMPLATE bump (k int64, v int64) AS "
           "UPDATE called SET b = b + 100 WHERE id = " + key + " AND a = " + is + "; "
           "UPDATE called SET c = c + 1 WHERE c = " + is + " AND id >= " + key + "; END");
    };
    const auto both = [&](const std::string& head, const std::string& tail) {
        for (const char* t : {"called", "texts"}) Ok(head + t + tail);
    };
    both("CREATE TABLE ", " (id int64 PRIMARY KEY, a int64, b int64, c int32) BTREE SPARE 4");
    both("INSERT INTO ", " VALUES (1, 1, 2, 1), (2, 2, 1, 2), (3, 1, 1, 3)");
    const auto compared = [&](const std::string& after) {
        for (const std::int64_t k : {std::int64_t{1}, std::int64_t{2}, std::int64_t{3},
                                     std::int64_t{0}, std::int64_t{-1}, std::int64_t{1} << 52}) {
            for (const std::int64_t v : {1, 2, 101}) {
                const std::string at = std::to_string(k);
                const std::string is = std::to_string(v);
                const std::string args = "(" + at + ", " + is + ")";
                const std::string read =
                    Local("SELECT * FROM texts WHERE id = " + at + " AND a = " + is);
                EXPECT_EQ(Do("CALL look" + args).response.substr(0, read.size() + 8),
                          read + "\\nCALLED") << args << " after " << after;
                Ok("CALL bump" + args);
                Ok("UPDATE texts SET b = b + 100 WHERE id = " + at + " AND a = " + is);
                Ok("UPDATE texts SET c = c + 1 WHERE c = " + is + " AND id >= " + at);
                EXPECT_EQ(Local("SELECT * FROM called ORDER BY id"),
                          Local("SELECT * FROM texts ORDER BY id")) << args << " after " << after;
            }
        }
    };
    registered("");
    const std::uint64_t chains = dispatcher_->kept_chains_served();
    compared("nothing");
    EXPECT_GT(dispatcher_->kept_chains_served(), chains + 5);
    Ok("DROP TEMPLATE look");
    Ok("DROP TEMPLATE bump");
    registered("", "$k * 3 - $k * 2", "$v * 10 / 10");
    const std::uint64_t computed = dispatcher_->kept_chains_served();
    compared("computed values");
    EXPECT_GT(dispatcher_->kept_chains_served(), computed + 5);
    both("ALTER TABLE ", " ADD COLUMN z int64 NULL");
    compared("ADD COLUMN");
    Ok("CREATE INDEX called_a ON called (a)");
    compared("CREATE INDEX");
    Ok("DROP TEMPLATE look");
    Ok("DROP TEMPLATE bump");
    both("ALTER TABLE ", " DROP COLUMN z");
    both("ALTER TABLE ", " RENAME COLUMN a TO tmp");
    both("ALTER TABLE ", " RENAME COLUMN b TO a");
    both("ALTER TABLE ", " RENAME COLUMN tmp TO b");
    registered(" PLAN (ACCESS called TUPLE_KEY)");
    compared("RENAME COLUMN");
    Ok("CREATE VIEW seen AS SELECT id FROM texts");
    compared("CREATE VIEW");
    // Another session's `SET JOIN_ORDER` is in the key: compiled, then kept.
    Ok("SET JOIN_ORDER planned");
    compared("SET JOIN_ORDER");
}

// An interval's and a bytea's value in a kept SET list and a kept INSERT is
// each call's own.
TEST_F(TemplateTest, AKeptWritesIntervalAndByteaAreEachCallsOwn) {
    Ok("CREATE TABLE ib (id int64 PRIMARY KEY, o interval, p bytea(16), n int64) BTREE");
    Ok("INSERT INTO ib VALUES (1, '1 day', '00', 0)");
    Ok("CREATE TEMPLATE setib (o interval, p bytea(64), n int64) AS "
       "UPDATE ib SET o = $o, p = $p, n = n + $n WHERE id = 1; "
       "INSERT INTO ib VALUES ($n + 10, $o, $p, $n * 2); END");
    const std::uint64_t kept = dispatcher_->kept_writes_served();
    const std::string at = "SELECT o, p, n FROM ib WHERE id = ";
    int n = 0;
    int sum = 0;
    for (const auto& [o, p] : std::vector<std::pair<std::string, std::string>>{
             {"2 days", "0a0b"}, {"1 month", ""}, {"3 hours", "00ff00112233445566778899aabbccddeeff"},
             {"1 day", "ff"}}) {
        const std::string value = "'" + o + "', '" + p + "', ";
        sum += ++n;
        Ok("CALL setib(" + value + std::to_string(n) + ")");
        Ok("INSERT INTO ib VALUES (" + std::to_string(100 + n) + ", " + value +
           std::to_string(sum) + "), (" + std::to_string(200 + n) + ", " + value +
           std::to_string(2 * n) + ")");
        EXPECT_EQ(Local(at + "1"), Local(at + std::to_string(100 + n)));
        EXPECT_EQ(Local(at + std::to_string(10 + n)), Local(at + std::to_string(200 + n)));
    }
    EXPECT_GT(dispatcher_->kept_writes_served(), kept + 5);
}

// A vector's too, in either place, given by the call and carried from a row, and
// carried into a column that is no vector as its text (TYPE-AC-001-S2).
TEST_F(TemplateTest, AKeptWritesVectorIsEachCallsOwn) {
    Ok("CREATE TABLE ve (id int64 PRIMARY KEY, i vector(3) IN ROW, o vector(3) OUT OF ROW, s varchar) BTREE");
    Ok("INSERT INTO ve VALUES (1, '[0,0,0]', '[0,0,0]', '')");
    Ok("CREATE TEMPLATE setve (v vector(3), k int64) AS "
       "CHECK ($v != '[9,9,9]'); "
       "UPDATE ve SET i = $v, o = $v WHERE id = 1; "
       "SELECT i, o INTO $i, $o FROM ve WHERE id = 1 FOR UPDATE; "
       "INSERT INTO ve VALUES ($k, $o, $i, $o); "
       "UPDATE ve SET o = $i, s = $i WHERE id = $k AND i = $o; END");
    const std::uint64_t kept = dispatcher_->kept_writes_served();
    for (const int round : {0, 1}) {
        int k = 10 + 10 * round;
        for (const std::string v : {"[1,2.5,-3]", "[0.1,0,1e+30]", "[7,7,7]", "[1,2.5,-3]"}) {
            Ok("CALL setve('" + v + "', " + std::to_string(++k) + ")");
            for (const std::string id : {std::string("1"), std::to_string(k)}) {
                EXPECT_EQ(Local("SELECT i, o FROM ve WHERE id = " + id), "i,o\\n" + v + "," + v);
            }
            EXPECT_EQ(Local("SELECT s FROM ve WHERE id = " + std::to_string(k)), "s\\n" + v);
        }
    }
    EXPECT_GT(dispatcher_->kept_writes_served(), kept + 5);
    const std::string before = Local("SELECT * FROM ve");
    for (const char* v : {"[1,2]", "[1,2,3,4]", "[1,2,nan]", "x", "[9,9,9]", "[1,2,1e39]"}) {
        EXPECT_FALSE(Do(std::string("CALL setve('") + v + "', 99)").status.ok()) << v;
    }
    EXPECT_EQ(Local("SELECT * FROM ve"), before);
    // Its dimensions are its type's, at registration.
    for (const char* type : {"vector", "vector(0)", "vector(4097)", "vector(3, 3)", "vector(,3)", "vector(3,)", "vector()",
                             "vector(18446744073709551617)"}) {
        const std::string out = Do(std::string("CREATE TEMPLATE bad (v ") + type +
                                   ") AS UPDATE ve SET i = $v WHERE id = 1; END").response;
        EXPECT_NE(out.find("needs its dimensions, vector(N)"), std::string::npos) << out;
        EXPECT_NE(out.find("byte"), std::string::npos) << out;
    }
    // A call is held to them, whatever the value is given to.
    Ok("CREATE TEMPLATE four (v vector(4), k int64) AS UPDATE ve SET s = $v WHERE id = $k; END");
    Ok("CREATE TEMPLATE into_three (v vector(4), k int64) AS UPDATE ve SET i = $v WHERE id = $k; END");
    for (const char* v : {"'[1,2,3]'", "'hello'", "'[1,2,3,4,5]'", "'[1,2,3,4]'"}) {
        const std::string call = std::string("(") + v + ", 1)";
        EXPECT_FALSE(Do("CALL into_three" + call).status.ok()) << v;
        EXPECT_EQ(Do("CALL four" + call).status.ok(), std::string(v) == "'[1,2,3,4]'") << v;
    }
    EXPECT_EQ(Local("SELECT i, s FROM ve WHERE id = 1"), "i,s\\n[1,2.5,-3],[1,2,3,4]");
    for (const char* body : {"UPDATE ve SET s = 'a' WHERE i = $v;", "UPDATE ve SET s = 'a' WHERE id = $v;",
                             "UPDATE ve SET i = COALESCE($v, i) WHERE id = 1;"}) {
        EXPECT_FALSE(Do(std::string("CREATE TEMPLATE bad (v vector(4)) AS ") + body + " END").status.ok())
            << body;
    }
}

// A computed key's refusal is its own call's, and the calls around it answer
// from what is kept.
TEST_F(TemplateTest, AComputedKeysRefusalIsItsCallsAlone) {
    Ok("CREATE TABLE div (id int64 PRIMARY KEY, v int64) BTREE");
    Ok("INSERT INTO div VALUES (1, 0), (2, 0), (5, 0), (10, 0)");
    Ok("CREATE TEMPLATE part (d int64) AS UPDATE div SET v = v + $d WHERE id = 10 / $d; "
       "SELECT id, v FROM div WHERE id = 10 / $d; END");
    for (const int round : {1, 2}) {
        for (const int d : {1, 2, 5, 10}) {
            const std::string n = std::to_string(d);
            const std::string row = std::to_string(10 / d) + "," + std::to_string(round * d);
            EXPECT_NE(Do("CALL part(" + n + ")").response.find("id,v\\n" + row),
                      std::string::npos);
            EXPECT_EQ(Local("SELECT v FROM div WHERE id = " + std::to_string(10 / d)),
                      "v\\n" + std::to_string(round * d));
            const std::string zero = Do("CALL part(0)").response;
            EXPECT_NE(zero.find("division by zero"), std::string::npos) << zero;
            const std::string none = Do("CALL part(11)").response;
            EXPECT_EQ(none.rfind("ERR", 0), std::string::npos) << none;
        }
    }
}

// Two sessions' calls alternate on one core's slot: each answers its own.
TEST_F(TemplateTest, TwoSessionsShareACoresSlotAndEachCallAnswersItsOwn) {
    Ok("CREATE TABLE sh (id int64 PRIMARY KEY, v int64, s varchar(16)) BTREE");
    Ok("INSERT INTO sh VALUES (1, 10, 'a'), (2, 20, 'b')");
    Ok("CREATE TEMPLATE shu (k int64, q varchar(64)) AS "
       "UPDATE sh SET s = UPPER($q), v = v + 1 WHERE id = $k; "
       "SELECT id, v, s FROM sh WHERE id = $k; END");
    Session a, b;
    for (int i = 1; i <= 3; ++i) {
        const std::string n = std::to_string(i);
        const std::string first = Do("CALL shu(1, 'x" + n + "')", &a).response;
        EXPECT_NE(first.find("1," + std::to_string(10 + i) + ",X" + n), std::string::npos) << first;
        const std::string second = Do("CALL shu(2, 'a text past sixteen bytes')", &b).response;
        EXPECT_NE(second.find("2," + std::to_string(20 + i) + ",A TEXT PAST SIXTEEN BYTES"),
                  std::string::npos) << second;
    }
}

// A declined `PLAN` clause is asked again at every call: a value the clause's
// predicate Cabin holds is read through it whatever the call before gave.
TEST_F(TemplateTest, ADeclinedClauseIsNotKeptForTheValueThatMeetsIt) {
    Ok("CREATE TABLE part (id int64 PRIMARY KEY, a int64) BTREE");
    Ok("INSERT INTO part VALUES (1, 5), (2, 6)");
    Ok("CREATE CABIN ON part (a = 5)");
    Ok("CREATE TEMPLATE pick (k int64, v int64) AS "
       "SELECT id FROM part WHERE id = $k AND a = $v PLAN (ACCESS part CABIN (a)); END");
    const std::uint64_t chains = dispatcher_->kept_chains_served();
    for (int i = 0; i < 3; ++i) {
        EXPECT_EQ(Do("CALL pick(2, 6)").response, "id\\n2\\nCALLED pick statements=1 rows=1");
        EXPECT_EQ(Do("CALL pick(1, 5)").response, "id\\n1\\nCALLED pick statements=1 rows=1");
    }
    EXPECT_EQ(dispatcher_->kept_chains_served(), chains);
}

// One constant written in several of a statement's expressions is worked out
// once a run (`exec::ShareConstantNodes`): each call's own, an untaken CASE
// arm's never, and a refusal at the byte of the expression that met it.
TEST_F(TemplateTest, AConstantSharedByAStatementsExpressionsIsEachCallsOwn) {
    Ok("CREATE TABLE stock (id int64, a int64, b int64, c int64)");
    Ok("INSERT INTO stock VALUES (1, 0, 0, 0)");
    const std::string q = "SUBSTRING($q, 1, 2)::int64";
    Ok("CREATE TEMPLATE take (q varchar(8)) AS UPDATE stock SET a = a + " + q +
       ", b = CASE WHEN b < 100 THEN b + " + q + " ELSE b END, c = c - " + q +
       " WHERE id = 1; END");
    Ok("CREATE TEMPLATE late (q varchar(8)) AS UPDATE stock SET "
       "a = CASE WHEN a < 0 THEN " + q + " ELSE a END, "
       "b = CASE WHEN b < 0 THEN " + q + " ELSE b END WHERE id = 1; END");
    const auto row = [&] { return Local("SELECT a, b, c FROM stock"); };
    Ok("CALL take('05')");
    EXPECT_EQ(row(), "a,b,c\\n5,5,-5");
    Ok("CALL take('70')");
    EXPECT_EQ(row(), "a,b,c\\n75,75,-75");
    const std::string first = Do("CALL take('xx')").response;
    EXPECT_NE(first.find("ERR"), std::string::npos) << first;
    EXPECT_EQ(Do("CALL take('xx')").response, first);
    EXPECT_EQ(row(), "a,b,c\\n75,75,-75");
    Ok("CALL take('30')");
    EXPECT_EQ(row(), "a,b,c\\n105,105,-105");
    Ok("CALL take('01')");
    EXPECT_EQ(row(), "a,b,c\\n106,105,-106");
    // No arm taken, so the constant that cannot be worked out is not asked.
    for (const char* text : {"'xx'", "'11'", "'yy'"}) Ok(std::string("CALL late(") + text + ")");
    EXPECT_EQ(row(), "a,b,c\\n106,105,-106");
}

// The byte a value's refusal names is the hole's, on the call that types the
// statement and on one served its trees.
TEST_F(TemplateTest, AValuesRefusalNamesItsByteOnEveryCall) {
    Ok("CREATE TABLE narrow (id int64, a int32, b int32)");
    Ok("INSERT INTO narrow VALUES (1, 1, 1)");
    const std::string body = "UPDATE narrow SET a = a + $k, b = b - $k WHERE id = 1";
    Ok("CREATE TEMPLATE nudge (k int64) AS " + body + "; END");
    const std::string first = Do("CALL nudge(3000000000)").response;
    const std::string source = Local("SELECT source FROM sys.templates");
    const std::size_t at = source.substr(source.find("\\n") + 2).find("$k,");
    EXPECT_NE(first.find("integer literal does not fit int32 (byte " + std::to_string(at) + " of"),
              std::string::npos)
        << first << " in " << source;
    const std::uint64_t before = dispatcher_->kept_writes_served();
    EXPECT_EQ(Do("CALL nudge(2)").response, "CALLED nudge statements=1 rows=1");
    EXPECT_EQ(Do("CALL nudge(3)").response, "CALLED nudge statements=1 rows=1");
    EXPECT_EQ(dispatcher_->kept_writes_served(), before + 1);
    EXPECT_EQ(Do("CALL nudge(3000000000)").response, first);
    EXPECT_EQ(Do("CALL nudge(4)").response, "CALLED nudge statements=1 rows=1");
    EXPECT_EQ(dispatcher_->kept_writes_served(), before + 2);
    EXPECT_EQ(Local("SELECT a, b FROM narrow"), "a,b\\n10,-8");
}

// A relation dropped and created again under a template registered again, its
// columns the other way round; and a foreign key's parent, folded from each
// call's own value.
TEST_F(TemplateTest, ARecreatedRelationAndAForeignKeyTakeTheCallsOwnTrees) {
    const auto built = [&](const std::string& columns) {
        Ok("CREATE TABLE again (" + columns + ")");
        Ok("INSERT INTO again VALUES (1, 100, 200)");
        Ok("CREATE TEMPLATE both (k int64) AS "
           "UPDATE again SET a = a + $k, b = b - $k WHERE id = 1; "
           "INSERT INTO again (id, a, b) VALUES ($k, $k + 1, $k + 2); END");
        Ok("CALL both(5)");
        Ok("CALL both(6)");
        return Local("SELECT id, a, b FROM again ORDER BY id");
    };
    EXPECT_EQ(built("id int64, a int64, b int64"), "id,a,b\\n1,111,189\\n5,6,7\\n6,7,8");
    Ok("DROP TEMPLATE both");
    Ok("DROP TABLE again");
    EXPECT_EQ(built("id int64, b int64, a int64"), "id,a,b\\n1,211,89\\n5,6,7\\n6,7,8");

    Ok("CREATE TABLE parent (id int64, v int64) BTREE");
    Ok("INSERT INTO parent VALUES (1, 0), (3, 0)");
    Ok("CREATE TABLE child (id int64, p int64 REFERENCES parent) BTREE");
    Ok("INSERT INTO child VALUES (1, 1)");
    Ok("CREATE TEMPLATE adopt (q int64) AS UPDATE child SET p = $q + 1 WHERE id = 1; END");
    EXPECT_EQ(Do("CALL adopt(2)").response, "CALLED adopt statements=1 rows=1");
    const std::uint64_t before = dispatcher_->kept_writes_served();
    EXPECT_EQ(Do("CALL adopt(8)").status.code(), StatusCode::kFkViolation);
    EXPECT_EQ(Do("CALL adopt(0)").response, "CALLED adopt statements=1 rows=1");
    EXPECT_EQ(Do("CALL adopt(3)").status.code(), StatusCode::kFkViolation);
    EXPECT_EQ(dispatcher_->kept_writes_served(), before + 3);
    EXPECT_EQ(Local("SELECT p FROM child"), "p\\n1");
}

// Two sessions over one core's trees: a call that waits at its UPDATE and
// runs it again after another session's call has given the trees its values.
TEST_F(TemplateTest, ACallThatWaitedReadsItsOwnValuesFromTheTreesAnotherUsed) {
    Ok("CREATE TEMPLATE add (a int64, k int64) AS "
       "UPDATE accounts SET balance = balance + $k * 2 WHERE id = $a; END");
    Ok("CALL add(2, 1)");
    Session holder;
    Ok("BEGIN", &holder);
    Ok("UPDATE accounts SET balance = 0 WHERE id = 1", &holder);
    Session waiting;
    Started call = Start("CALL add(1, 5)", waiting);
    Pump(4);
    ASSERT_FALSE(*call.done) << call.out->response;
    Session other;
    const std::uint64_t before = dispatcher_->kept_writes_served();
    EXPECT_EQ(Do("CALL add(2, 1000)", &other).response, "CALLED add statements=1 rows=1");
    EXPECT_EQ(dispatcher_->kept_writes_served(), before + 1);
    (void)RunAsync("ROLLBACK", holder);
    for (int i = 0; i < 64 && !*call.done; ++i) Pump(1);
    ASSERT_TRUE(*call.done);
    EXPECT_EQ(Balance(1), 110);
    EXPECT_EQ(Balance(2), 2052);
}

// The trees are a core's own: another core's run finds none, and a run that
// comes while the slot is held types its own.
TEST(KeptWriteTest, ASlotIsOneCoresAndOneRunsAtATime) {
    auto parse = parser::KeptParse::Of("UPDATE t SET v = v + ? WHERE id = 1");
    ASSERT_TRUE(parse.has_value());
    parse->core_slots.resize(2);
    auto bound = parser::Bind(std::make_shared<const parser::KeptParse>(std::move(*parse)),
                              {parser::HoleValueOfInteger(5, "5")}, "u");
    ASSERT_TRUE(bound.ok());
    const auto& assignments =
        std::get<parser::UpdateStmt>(bound.value()->kept->statement()).assignments;
    catalog::TableAccess access{};
    access.fill = 7;
    catalog::SysColumnRow id{};
    std::memcpy(&id.name, "id", 3);
    id.type_val = catalog::kTypeValInt64;
    catalog::SysColumnRow v = id;
    std::memcpy(&v.name, "v", 2);
    access.schema.columns = {id, v};
    std::vector<exec::CompiledAssignment> compiled;
    std::optional<std::uint32_t> key_at;
    ASSERT_TRUE(exec::CompileAssignments(access, assignments, &compiled, nullptr, &key_at,
                                         &bound.value()->values)
                    .ok());
    // The plan its clause resolved to goes with the trees: kept beside them,
    // answered where they are, and never kept without them.
    const auto plan = std::make_shared<const exec::AdminPlan>();
    const auto plan_at = [&](std::uint32_t core) {
        exec::KeptWrite kept(*bound.value(), core);
        EXPECT_EQ(kept.Plan(), nullptr) << "asked before the trees";
        (void)kept.Assignments(access, assignments, &key_at);
        return kept.Plan();
    };
    {
        exec::KeptWrite first(*bound.value(), 0);
        EXPECT_EQ(first.Assignments(access, assignments, &key_at), nullptr);
        first.KeepPlan(std::make_shared<const exec::AdminPlan>());
        EXPECT_EQ(first.Plan(), nullptr);
        EXPECT_NE(first.Keep(access, assignments, compiled, key_at), &compiled);
        first.KeepPlan(plan);
        exec::KeptWrite nested(*bound.value(), 0);
        EXPECT_EQ(nested.Assignments(access, assignments, &key_at), nullptr);
        EXPECT_EQ(nested.Keep(access, assignments, compiled, key_at), &compiled);
        nested.KeepPlan(plan);
        EXPECT_EQ(nested.Plan(), nullptr);
    }
    EXPECT_EQ(plan_at(0), plan);
    EXPECT_EQ(plan_at(1), nullptr);
    EXPECT_NE(exec::KeptWrite(*bound.value(), 0).Assignments(access, assignments, &key_at),
              nullptr);
    EXPECT_EQ(exec::KeptWrite(*bound.value(), 1).Assignments(access, assignments, &key_at),
              nullptr);
    EXPECT_EQ(exec::KeptWrite(*bound.value(), 2).Assignments(access, assignments, &key_at),
              nullptr);
    // The same columns under another fill are another schema's.
    access.fill = 8;
    EXPECT_EQ(exec::KeptWrite(*bound.value(), 0).Assignments(access, assignments, &key_at),
              nullptr);
    EXPECT_EQ(plan_at(0), nullptr);
    // Trees kept for another fill leave no earlier fill's plan beside them.
    {
        exec::KeptWrite again(*bound.value(), 0);
        ASSERT_TRUE(exec::CompileAssignments(access, assignments, &compiled, nullptr, &key_at,
                                             &bound.value()->values)
                        .ok());
        EXPECT_NE(again.Keep(access, assignments, compiled, key_at), &compiled);
    }
    EXPECT_EQ(plan_at(0), nullptr);
}

TEST_F(TemplateTest, AStatementThatKeepsNoParseRunsItsTextAndTheViewSaysSo) {
    // The query grammar's forms keep no parse (`kept_parse.hpp`).
    Ok("CREATE TEMPLATE top (k int64) AS "
       "UPDATE accounts SET balance = balance + 1 WHERE id = $k; "
       "SELECT COUNT(*) + $k FROM accounts; END");
    Session s;
    const std::uint64_t before = dispatcher_->template_parses_served();
    const DispatchOutcome out = Do("CALL top(1)", &s);
    EXPECT_NE(out.response.find("CALLED top statements=2 rows=1,1"), std::string::npos)
        << out.response;
    EXPECT_NE(out.response.find("3"), std::string::npos) << out.response;
    EXPECT_EQ(dispatcher_->template_parses_served(), before + 1);
    const std::string listed = Local("SELECT name, kept, kept_parses FROM sys.templates");
    EXPECT_NE(listed.find("top,1,1"), std::string::npos) << listed;
}

TEST_F(TemplateTest, ACallGoesOnFromABodyStatementThatPaused) {
    // About seven rows a page, so 400 rows are some sixty leaves and an
    // `analytic` walk's slice of sixteen pauses at least twice (DT).
    Ok("CREATE TABLE wide (id int64 PRIMARY KEY, v int64, pad char(1000)) BTREE");
    for (int at = 1; at <= 400;) {
        std::string values;
        for (int n = 0; n < 50 && at <= 400; ++n, ++at) {
            values += (values.empty() ? "(" : ", (") + std::to_string(at) + ", 0, 'p')";
        }
        Ok("INSERT INTO wide VALUES " + values);
    }
    Ok("CREATE TEMPLATE bump (k int64) AS "
       "UPDATE wide SET v = v + 1 WHERE v >= 0; "
       "UPDATE accounts SET balance = balance + 1 WHERE id = $k; END");

    Session w;
    ASSERT_EQ(Do("SET PRIORITY analytic", &w).response, "SET priority=analytic");
    const std::uint64_t before = dispatcher_->write_walk_pauses();
    Started call = Start("CALL bump(1)", w);
    Pump(1);
    ASSERT_FALSE(*call.done) << "a walk of some sixty leaves took no pause";
    ASSERT_TRUE(w.parked_write().has_value());
    ASSERT_NE(w.template_call(), nullptr);
    EXPECT_EQ(w.template_call()->next, 0u);
    // Another session's statement runs between two slices.
    EXPECT_EQ(Local("SELECT id FROM t").rfind("ERR", 0), std::string::npos);
    for (int i = 0; i < 400 && !*call.done; ++i) Pump(1);
    ASSERT_TRUE(*call.done);
    EXPECT_EQ(call.out->response, "CALLED bump statements=2 rows=400,1");
    EXPECT_GE(dispatcher_->write_walk_pauses() - before, 2u);
    // Each row written once, the second statement once, and nothing left open.
    const std::string twice = Local("SELECT id FROM wide WHERE v != 1");
    EXPECT_EQ(twice.find("\\n"), std::string::npos) << twice;
    EXPECT_EQ(Balance(1), 101);
    EXPECT_FALSE(w.in_explicit_txn());
    EXPECT_FALSE(w.parked_write().has_value());
    EXPECT_EQ(w.template_call(), nullptr);
}

// PLAN-AB-001-S1: such a statement keeps no parse, so each call's text is
// parsed and folded by its own argument's truth, and none serves another's.
TEST_F(TemplateTest, AnOptionalFilterOfABodyFollowsEachCallsArgument) {
    Ok("CREATE TEMPLATE opt (a int64) AS "
       "SELECT id FROM accounts WHERE ($a IS NULL OR id = $a) AND balance > 0; END");
    for (int round = 0; round < 2; ++round) {
        EXPECT_EQ(Do("CALL opt(NULL)").response, "id\\n1\\n2\\nCALLED opt statements=1 rows=2");
        EXPECT_EQ(Do("CALL opt(2)").response, "id\\n2\\nCALLED opt statements=1 rows=1");
        EXPECT_EQ(Do("CALL opt(9)").response, "id\\nCALLED opt statements=1 rows=0");
    }
}

// PLAN-AB-001-Q8 `[quiet-wrong]`: registration folds a name's null test by its
// placeholder, a value, so it takes no proof and no plan from that truth.
TEST_F(TemplateTest, ANullTestOfANameIsProvedAndPlannedForNoCall) {
    Ok("CREATE INDEX by_balance ON accounts (balance)");
    const auto refused_at = [&](const std::string& sql, const std::string& token) {
        const DispatchOutcome out = Do(sql);
        EXPECT_EQ(out.status.code(), StatusCode::kNotImplemented) << sql << out.response;
        EXPECT_NE(out.response.find("null test of a name"), std::string::npos) << out.response;
        EXPECT_NE(out.response.find("byte " + std::to_string(sql.find(token)) + ")"),
                  std::string::npos)
            << out.response;
    };
    // Every row of the relation under NULL, so no statement to carry from.
    refused_at("CREATE TEMPLATE c (a int64) AS SELECT balance INTO $b FROM accounts "
               "WHERE ($a IS NULL OR id = $a) FOR UPDATE; "
               "UPDATE accounts SET balance = $b WHERE id = 2; END",
               "$a IS NULL");
    refused_at("CREATE TEMPLATE c (a int64) AS UPDATE accounts SET balance = 0 "
               "WHERE ($a IS NULL OR id = $a) RETURNING balance INTO $b; "
               "UPDATE accounts SET balance = $b WHERE id = 2; END",
               "$a IS NULL");
    // KU-9: FALSE under the placeholder, a walk under NULL.
    refused_at("CREATE TEMPLATE k (a int64) AS UPDATE accounts SET id = 900 "
               "WHERE $a IS NULL AND balance >= 0; END",
               "$a IS NULL");
    // A literal's truth is every call's: proved, and planned.
    Ok("CREATE TEMPLATE lit (a int64) AS SELECT balance INTO $b FROM accounts "
       "WHERE (5 IS NULL OR id = $a) FOR UPDATE; "
       "UPDATE accounts SET balance = $b WHERE id = 2; END");

    Ok("CREATE TEMPLATE opt (a int64, d int64) AS "
       "UPDATE accounts SET balance = balance + $d WHERE ($a IS NULL OR id = $a); "
       "SELECT id FROM accounts WHERE ($a IS NULL OR balance = $a); END");
    Ok("CREATE TEMPLATE plain (a int64, d int64) AS "
       "UPDATE accounts SET balance = balance + $d WHERE id = $a; END");
    // The plain twin of the first statement stores its arm; neither of these.
    const auto plans = [&](const std::string& name) {
        return Local("SELECT plans FROM sys.templates WHERE name = '" + name + "'");
    };
    EXPECT_NE(plans("plain").find("TUPLE_KEY"), std::string::npos) << plans("plain");
    EXPECT_NE(plans("lit").find("TUPLE_KEY"), std::string::npos) << plans("lit");
    EXPECT_EQ(plans("opt").find("PLAN"), std::string::npos) << plans("opt");
    EXPECT_EQ(Do("CALL opt(NULL, 1)").response, "id\\n1\\n2\\nCALLED opt statements=2 rows=2,2");
    EXPECT_EQ(Balance(1), 101);
    EXPECT_EQ(Balance(2), 51);
    EXPECT_EQ(Do("CALL opt(1, 5)").response, "id\\nCALLED opt statements=2 rows=1,0");
    EXPECT_EQ(Balance(1), 106);
    EXPECT_EQ(Balance(2), 51);
}

// The review's finding, `[quiet-wrong]`: a dispatcher that may park hands a
// walk on for its caller to drive, and a call that took the handed-on run
// for a finished statement committed and answered a description with no rows.
TEST_F(TemplateTest, ACallsLastSelectThatWalksAnswersItsRowsOnTheServedPath) {
    Ok("CREATE TEMPLATE over (floor int64) AS "
       "UPDATE accounts SET balance = balance + 1 WHERE id = 1; "
       "SELECT id, balance FROM accounts WHERE balance >= $floor; END");
    Session s;
    const DispatchOutcome called = RunAsync("CALL over(0)", s);
    EXPECT_EQ(called.response,
              Local("SELECT id, balance FROM accounts WHERE balance >= 0") +
                  "\\nCALLED over statements=2 rows=1,2");
    EXPECT_EQ(called.rows_returned, 2u);
    EXPECT_EQ(called.fetch_id, 0u) << "the call's record is its own, not a body statement's";
    EXPECT_FALSE(s.in_explicit_txn());

    // An aggregate is handed on by its own path.
    Ok("CREATE TEMPLATE total () AS SELECT COUNT(*), SUM(balance) FROM accounts; END");
    const DispatchOutcome summed = RunAsync("CALL total()", s);
    EXPECT_EQ(summed.response,
              Local("SELECT COUNT(*), SUM(balance) FROM accounts") +
                  "\\nCALLED total statements=1 rows=1");
}

TEST_F(TemplateTest, ACallWaitsForARowAnotherTransactionHoldsAndGoesOnAtItsRollback) {
    Ok(kTransfer);
    Session holder;
    Ok("BEGIN", &holder);
    Ok("UPDATE accounts SET balance = 0 WHERE id = 2", &holder);

    Session caller;
    // Its first statement writes account 1; its second meets the held row.
    Started call = Start("CALL transfer(1, 2, 30)", caller);
    Pump(4);
    ASSERT_FALSE(*call.done) << call.out->response;
    ASSERT_NE(caller.template_call(), nullptr);
    EXPECT_EQ(caller.template_call()->next, 1u);
    EXPECT_TRUE(caller.in_explicit_txn());

    const DispatchOutcome rolled = RunAsync("ROLLBACK", holder);
    EXPECT_EQ(rolled.response.rfind("ROLLBACK", 0), 0u) << rolled.response;
    for (int i = 0; i < 64 && !*call.done; ++i) Pump(1);
    ASSERT_TRUE(*call.done);
    EXPECT_EQ(call.out->response, "CALLED transfer statements=3 rows=1,1,1");
    // Its first run stopped at a body statement's wait: the record the
    // statement leaves is still the call's own.
    EXPECT_EQ(call.out->fetch_id, 0u);
    EXPECT_TRUE(call.out->binding.none());
    EXPECT_EQ(Balance(1), 70);
    EXPECT_EQ(Balance(2), 80);
    EXPECT_FALSE(caller.in_explicit_txn());
    EXPECT_EQ(caller.template_call(), nullptr);
}

TEST_F(TemplateTest, ACallWhoseWaitEndsInARefusalIsRolledBackWhole) {
    Ok(kTransfer);
    Session holder;
    Ok("BEGIN", &holder);
    Ok("UPDATE accounts SET balance = 0 WHERE id = 2", &holder);

    Session caller;
    Started call = Start("CALL transfer(1, 2, 30)", caller);
    Pump(4);
    ASSERT_FALSE(*call.done) << call.out->response;
    // The holder commits: the caller's second statement either writes the
    // row it waited for or is refused for the version committed after its
    // view. Either way the call is whole - all of it, or none of it.
    const DispatchOutcome committed = RunAsync("COMMIT", holder);
    EXPECT_EQ(committed.response.rfind("COMMIT", 0), 0u) << committed.response;
    for (int i = 0; i < 64 && !*call.done; ++i) Pump(1);
    ASSERT_TRUE(*call.done);
    EXPECT_FALSE(caller.in_explicit_txn());
    EXPECT_EQ(caller.template_call(), nullptr);
    if (call.out->response.rfind("CALLED", 0) == 0) {
        EXPECT_EQ(Balance(1), 70);
        EXPECT_EQ(Balance(2), 30);
        EXPECT_EQ(Transfers(), 1);
    } else {
        EXPECT_EQ(call.out->status.code(), StatusCode::kTxnConflict) << call.out->response;
        EXPECT_NE(call.out->response.find("template 'transfer' statement 2"), std::string::npos)
            << call.out->response;
        EXPECT_EQ(Balance(1), 100);
        EXPECT_EQ(Balance(2), 0);
        EXPECT_EQ(Transfers(), 0);
    }
}


// ---- GB-S2: carriage and the guard (`docs/spec/template.md` §4a) --------------
//
// A body statement binds names from the one row it holds - a locking read's,
// or a write's `RETURNING` - and later statements read them as typed values;
// `CHECK` is a predicate over the call's own values. The three bodies are
// the order's (`tools/gb_bodies.py`, `target`).

class TemplateCarriageTest : public TemplateTest {
protected:
    void SetUp() override {
        TemplateTest::SetUp();
        Ok("CREATE TABLE gb_accounts (id int64 PRIMARY KEY, owner int64, balance decimal(18,2)) "
           "BTREE");
        Ok("CREATE TABLE gb_ledger (id int64 PRIMARY KEY, account int64, delta decimal(18,2), "
           "balance_after decimal(18,2)) HEAP");
        Ok("INSERT INTO gb_accounts VALUES (1, 10, 100.00), (2, 20, 50.00)");
    }

    // The reply's rows, after its heading: `a\\nb` for two rows.
    std::string RowsOf(const std::string& sql) {
        const std::string reply = Local(sql);
        const std::size_t at = reply.find("\\n");
        return at == std::string::npos ? std::string() : reply.substr(at + 2);
    }

    static constexpr const char* kGbTransfer =
        "CREATE TEMPLATE gb_transfer (src int64, dst int64, amt decimal(18,2)) AS\n"
        "  SELECT balance INTO $bal FROM gb_accounts WHERE id = $src FOR UPDATE;\n"
        "  CHECK ($bal >= $amt);\n"
        "  UPDATE gb_accounts SET balance = balance - $amt WHERE id = $src\n"
        "    RETURNING balance INTO $src_after;\n"
        "  UPDATE gb_accounts SET balance = balance + $amt WHERE id = $dst\n"
        "    RETURNING balance INTO $dst_after;\n"
        "  INSERT INTO gb_ledger (account, delta, balance_after) VALUES ($src, 0 - $amt, "
        "$src_after);\n"
        "  INSERT INTO gb_ledger (account, delta, balance_after) VALUES ($dst, $amt, "
        "$dst_after);\n"
        "END";
};

TEST(TemplateParseTest, AnIntoBindsCarriedNamesAndIsBlankedOutOfTheStatement) {
    const std::string source =
        "CREATE TEMPLATE t (k int64) AS "
        "SELECT a, b INTO $x, $y FROM r WHERE id = $k FOR UPDATE; "
        "CHECK ($x >= $k); "
        "UPDATE r SET a = $y WHERE id = $k RETURNING a INTO $z; "
        "INSERT INTO r (id, a) VALUES ($z, $x); END";
    auto def = exec::ParseTemplate(source);
    ASSERT_TRUE(def.ok()) << def.status().message();
    const exec::TemplateDef& d = def.value();
    ASSERT_EQ(d.carried.size(), 3u);
    EXPECT_EQ(d.carried[0].name, "x");
    EXPECT_EQ(d.carried[1].name, "y");
    EXPECT_EQ(d.carried[1].statement, 0u);
    EXPECT_EQ(d.carried[2].name, "z");
    EXPECT_EQ(d.carried[2].statement, 2u);
    EXPECT_EQ(d.names(), 4u);
    ASSERT_EQ(d.statements.size(), 4u);
    // The clause is blanked byte for byte: the statement its grammar reads,
    // every byte still at its place in the source.
    EXPECT_EQ(d.statements[0].text, "SELECT a, b             FROM r WHERE id = $k FOR UPDATE");
    EXPECT_TRUE(d.statements[0].locking);
    EXPECT_EQ(d.statements[0].into, (std::vector<std::uint16_t>{0, 1}));
    EXPECT_EQ(d.statements[0].into_byte, source.find("INTO $x"));
    EXPECT_FALSE(d.statements[0].reads_carried);
    EXPECT_EQ(d.statements[1].kind, exec::TemplateStatementKind::kCheck);
    EXPECT_EQ(d.statements[1].text, "CHECK ($x >= $k)");
    EXPECT_TRUE(d.statements[1].reads_carried);
    ASSERT_EQ(d.statements[1].holes.size(), 2u);
    EXPECT_EQ(d.statements[1].holes[0].parameter, 1u) << "a carried name follows the parameters";
    EXPECT_EQ(d.statements[1].holes[1].parameter, 0u);
    // A write's `INTO` ends it, so the text stops before the clause.
    EXPECT_EQ(d.statements[2].text, "UPDATE r SET a = $y WHERE id = $k RETURNING a");
    EXPECT_EQ(d.statements[2].into, (std::vector<std::uint16_t>{2}));
    // `INSERT INTO` is no carriage.
    EXPECT_TRUE(d.statements[3].into.empty());
    EXPECT_TRUE(d.statements[3].reads_carried);
    // A body that writes nothing but holds a row is READ WRITE; a CHECK
    // alone writes nothing.
    EXPECT_TRUE(d.writes());
    auto guard = exec::ParseTemplate("CREATE TEMPLATE g (k int64) AS CHECK ($k > 0); END");
    ASSERT_TRUE(guard.ok()) << guard.status().message();
    EXPECT_FALSE(guard.value().writes());
}

TEST(TemplateParseTest, CarriagesRefusalsNameTheirByte) {
    struct Case {
        std::string source;
        std::string at;  // the text the refusal's byte is of
        StatusCode code;
        std::string words;
    };
    const std::string head = "CREATE TEMPLATE t (k int64) AS ";
    const std::vector<Case> cases = {
        {head + "SELECT a INTO $k FROM r WHERE id = 1 FOR UPDATE; END", "$k FROM",
         StatusCode::kInvalidArgument, "is a parameter"},
        {head + "SELECT a INTO $x FROM r WHERE id = 1 FOR UPDATE; "
                "SELECT a INTO $x FROM r WHERE id = 2 FOR UPDATE; END",
         "$x FROM r WHERE id = 2", StatusCode::kInvalidArgument, "bound once"},
        {head + "SELECT a INTO $x FROM r WHERE id = $x FOR UPDATE; END", "$x FOR",
         StatusCode::kInvalidArgument, "read by a later one"},
        {head + "UPDATE r SET a = $x WHERE id = $k; END", "$x WHERE",
         StatusCode::kInvalidArgument, "no parameter and no carried name"},
        {head + "SELECT a INTO b FROM r WHERE id = 1 FOR UPDATE; END", "b FROM",
         StatusCode::kInvalidArgument, "INTO takes the names"},
        {head + "SELECT a INTO $x WHERE id = 1; END", "WHERE",
         StatusCode::kInvalidArgument, "followed by its FROM"},
        {head + "UPDATE r SET a = 1 WHERE id = $k RETURNING a INTO $x, a; END", "a; END",
         StatusCode::kInvalidArgument, "INTO takes the names"},
        {head + "UPDATE r SET a = 1 WHERE id = $k RETURNING a INTO $x WHERE 1 = 1; END",
         "WHERE 1 = 1", StatusCode::kInvalidArgument, "ends its statement"},
        {head + "CHECK $k > 0; END", "$k > 0", StatusCode::kInvalidArgument, "in parentheses"},
        {head + "CHECK ($k > 0) AND ($k < 9); END", "CHECK", StatusCode::kInvalidArgument,
         "in parentheses"},
        {head + "CHECK (); END", "CHECK", StatusCode::kInvalidArgument, "in parentheses"},
        // A SELECT that carries nothing is still the body's last statement.
        {head + "SELECT a FROM r WHERE id = $k; CHECK ($k > 0); END", "SELECT",
         StatusCode::kNotImplemented, "unless it carries"},
    };
    for (const Case& c : cases) {
        auto def = exec::ParseTemplate(c.source);
        ASSERT_FALSE(def.ok()) << c.source;
        EXPECT_EQ(def.status().code(), c.code) << c.source << ": " << def.status().message();
        EXPECT_NE(def.status().message().find(c.words), std::string::npos)
            << c.source << ": " << def.status().message();
        EXPECT_NE(def.status().message().find("(byte " + std::to_string(c.source.find(c.at)) +
                                              ")"),
                  std::string::npos)
            << c.source << ": " << def.status().message();
    }
}

TEST_F(TemplateCarriageTest, TheLedgerTransferRunsAsOneCallOnTheValuesItHeld) {
    EXPECT_EQ(Do(kGbTransfer).response,
              "CREATED TEMPLATE name=gb_transfer statements=6 parameters=3");
    Session s;
    const DispatchOutcome called = Do("CALL gb_transfer(1, 2, 30.00)", &s);
    // No row of a carrying statement reaches the caller: the reply is the tag.
    EXPECT_EQ(called.response, "CALLED gb_transfer statements=6 rows=1,0,1,1,1,1");
    EXPECT_TRUE(called.status.ok());
    EXPECT_FALSE(called.returning);
    EXPECT_EQ(called.rows_affected, 4u);
    EXPECT_FALSE(s.in_explicit_txn());
    EXPECT_EQ(s.template_call(), nullptr);
    EXPECT_EQ(RowsOf("SELECT balance FROM gb_accounts WHERE id = 1"), "70.00");
    EXPECT_EQ(RowsOf("SELECT balance FROM gb_accounts WHERE id = 2"), "80.00");
    // Each ledger row holds the balance its account's update returned.
    EXPECT_EQ(RowsOf("SELECT account, delta, balance_after FROM gb_ledger WHERE account = 1"),
              "1,-30.00,70.00");
    EXPECT_EQ(RowsOf("SELECT account, delta, balance_after FROM gb_ledger WHERE account = 2"),
              "2,30.00,80.00");
    EXPECT_EQ(Do("CALL gb_transfer(2, 1, 5.00)", &s).response,
              "CALLED gb_transfer statements=6 rows=1,0,1,1,1,1");
    EXPECT_EQ(RowsOf("SELECT balance FROM gb_accounts WHERE id = 1"), "75.00");
    EXPECT_EQ(RowsOf("SELECT balance FROM gb_accounts WHERE id = 2"), "75.00");
}

TEST_F(TemplateCarriageTest, ACheckThatDoesNotHoldRefusesTheCallAndRollsItBack) {
    Ok(kGbTransfer);
    Session s;
    const DispatchOutcome refused = Do("CALL gb_transfer(1, 2, 100.01)", &s);
    EXPECT_EQ(refused.status.code(), StatusCode::kCheckViolation) << refused.response;
    EXPECT_EQ(refused.response.rfind("ERR CHECK_VIOLATION retryable=0 CHECK ($bal >= $amt) does "
                                     "not hold",
                                     0),
              0u)
        << refused.response;
    const std::string source = kGbTransfer;
    EXPECT_NE(refused.response.find("(byte " + std::to_string(source.find("CHECK")) +
                                    " of the template's source); template 'gb_transfer' "
                                    "statement 2 (at byte " +
                                    std::to_string(source.find("CHECK")) +
                                    " of its source); the call is rolled back"),
              std::string::npos)
        << refused.response;
    EXPECT_FALSE(s.in_explicit_txn());
    EXPECT_FALSE(s.failed());
    EXPECT_EQ(s.template_call(), nullptr);
    EXPECT_EQ(RowsOf("SELECT balance FROM gb_accounts WHERE id = 1"), "100.00");
    EXPECT_EQ(RowsOf("SELECT id FROM gb_ledger"), "");
    // The boundary: the whole balance is covered.
    EXPECT_EQ(Do("CALL gb_transfer(1, 2, 100.00)", &s).response,
              "CALLED gb_transfer statements=6 rows=1,0,1,1,1,1");
    EXPECT_EQ(RowsOf("SELECT balance FROM gb_accounts WHERE id = 1"), "0.00");

    // Unknown fails (CN-11 O4): a NULL argument makes the predicate unknown.
    const DispatchOutcome unknown = Do("CALL gb_transfer(2, 1, NULL)", &s);
    EXPECT_EQ(unknown.status.code(), StatusCode::kCheckViolation) << unknown.response;
    EXPECT_NE(unknown.response.find("is unknown, which does not hold"), std::string::npos)
        << unknown.response;
    EXPECT_EQ(RowsOf("SELECT balance FROM gb_accounts WHERE id = 2"), "150.00");
}

TEST_F(TemplateCarriageTest, ACheckAfterAWriteUndoesTheWrite) {
    // The order entry's guard: the stock left decides the call, after the
    // update that took it.
    Ok("CREATE TABLE gb_stock (s_key int64 PRIMARY KEY, s_quantity int64) BTREE");
    Ok("INSERT INTO gb_stock VALUES (7, 5)");
    const std::string source =
        "CREATE TEMPLATE take (s int64, qty int64) AS "
        "UPDATE gb_stock SET s_quantity = s_quantity - $qty WHERE s_key = $s "
        "RETURNING s_quantity INTO $left; "
        "CHECK ($left >= 0); END";
    Ok(source);
    EXPECT_EQ(Do("CALL take(7, 5)").response, "CALLED take statements=2 rows=1,0");
    EXPECT_EQ(RowsOf("SELECT s_quantity FROM gb_stock WHERE s_key = 7"), "0");
    const DispatchOutcome refused = Do("CALL take(7, 1)");
    EXPECT_EQ(refused.status.code(), StatusCode::kCheckViolation) << refused.response;
    EXPECT_NE(refused.response.find("template 'take' statement 2"), std::string::npos)
        << refused.response;
    EXPECT_EQ(RowsOf("SELECT s_quantity FROM gb_stock WHERE s_key = 7"), "0")
        << "the update under the failed guard was not undone";
}

TEST_F(TemplateCarriageTest, ACarryingStatementThatFindsNoRowRefusesTheCall) {
    Ok(kGbTransfer);
    Session s;
    // GB-Q6: the read finds no row; a name with no value is never NULL.
    const DispatchOutcome no_source = Do("CALL gb_transfer(9, 2, 1.00)", &s);
    EXPECT_EQ(no_source.status.code(), StatusCode::kNotFound) << no_source.response;
    EXPECT_NE(no_source.response.find("found no row"), std::string::npos) << no_source.response;
    EXPECT_NE(no_source.response.find("template 'gb_transfer' statement 1"), std::string::npos)
        << no_source.response;
    EXPECT_FALSE(s.in_explicit_txn());
    // The second update finds no row, after the first wrote one: undone.
    const DispatchOutcome no_target = Do("CALL gb_transfer(1, 9, 1.00)", &s);
    EXPECT_EQ(no_target.status.code(), StatusCode::kNotFound) << no_target.response;
    EXPECT_NE(no_target.response.find("template 'gb_transfer' statement 4"), std::string::npos)
        << no_target.response;
    EXPECT_EQ(RowsOf("SELECT balance FROM gb_accounts WHERE id = 1"), "100.00");
    EXPECT_EQ(RowsOf("SELECT id FROM gb_ledger"), "");
}

// TMPL-AA-001-S1 (G1): a key window's first row, claimed and carried.
TEST_F(TemplateCarriageTest, AWindowsFirstRowIsClaimedAndCarried) {
    Ok("CREATE TABLE q (id int64 PRIMARY KEY, v int64) BTREE");
    Ok("INSERT INTO q VALUES (10, 1), (11, 2), (12, 3), (30, 4)");
    Ok("CREATE TEMPLATE take_first (lo int64, hi int64) AS "
       "SELECT id, v INTO $k, $v FROM q WHERE id >= $lo AND id <= $hi ORDER BY id LIMIT 1 "
       "FOR UPDATE; "
       "DELETE FROM q WHERE id = $k; "
       "UPDATE q SET v = v + $v WHERE id = 30; "
       "END");
    Session s;
    EXPECT_EQ(Do("CALL take_first(10, 20)", &s).response, "CALLED take_first statements=3 rows=1,1,1");
    EXPECT_EQ(Do("CALL take_first(10, 20)", &s).response, "CALLED take_first statements=3 rows=1,1,1");
    EXPECT_EQ(RowsOf("SELECT id, v FROM q"), "12,3\\n30,7");
    // An empty window is no row, as an equality that finds none (GB-Q6).
    const DispatchOutcome empty = Do("CALL take_first(13, 20)", &s);
    EXPECT_EQ(empty.status.code(), StatusCode::kNotFound) << empty.response;
    EXPECT_FALSE(s.in_explicit_txn());
}

// TMPL-AA-001-S2: `INTO ... OPTIONAL` leaves its names unbound on no row,
// and each statement after it that reads one is skipped - counted 0 and in
// `skipped=` - while one that reads none runs.
TEST_F(TemplateCarriageTest, AnOptionalMissSkipsWhatReadsItsNamesAndRunsTheRest) {
    Ok("CREATE TABLE q (id int64 PRIMARY KEY, v int64) BTREE");
    Ok("CREATE TABLE tally (id int64 PRIMARY KEY, n int64) BTREE");
    Ok("INSERT INTO q VALUES (10, 1), (30, 4)");
    Ok("INSERT INTO tally VALUES (1, 0)");
    Ok("CREATE TEMPLATE take_or_skip (lo int64, hi int64) AS "
       "SELECT id, v INTO $k, $v OPTIONAL FROM q WHERE id >= $lo AND id <= $hi ORDER BY id "
       "LIMIT 1 FOR UPDATE; "
       "DELETE FROM q WHERE id = $k; "
       "UPDATE tally SET n = n + 1 WHERE id = 1; "
       "UPDATE q SET v = v + $v WHERE id = 30; "
       "END");
    Session s;
    EXPECT_EQ(Do("CALL take_or_skip(10, 20)", &s).response,
              "CALLED take_or_skip statements=4 rows=1,1,1,1");
    EXPECT_EQ(Do("CALL take_or_skip(10, 20)", &s).response,
              "CALLED take_or_skip statements=4 rows=0,0,1,0 skipped=2");
    EXPECT_FALSE(s.in_explicit_txn());
    EXPECT_EQ(RowsOf("SELECT id, v FROM q"), "30,5");
    EXPECT_EQ(RowsOf("SELECT n FROM tally"), "2");
}

// TMPL-AA-001-S3: a key computed from the call's values in a WHERE, folded
// at the call; a fold the registration's placeholders cannot make (`/ $d`
// with `$d` placed as 1 is fine, `/ ($d - 1)` divides by zero) is left to
// the call, which refuses a zero divisor at its operator's byte.
TEST_F(TemplateCarriageTest, AWhereKeyComputedFromTheCallsValuesIsFoldedAtTheCall) {
    Ok("CREATE TABLE q (id int64 PRIMARY KEY, v int64) BTREE");
    Ok("INSERT INTO q VALUES (701, 1), (702, 2), (799, 9), (801, 8)");
    Ok("CREATE TEMPLATE bump (w int64, d int64) AS "
       "UPDATE q SET v = v + 10 WHERE id = $w * 100 + $d; "
       "SELECT id, v FROM q WHERE id BETWEEN $w * 100 AND $w * 100 + 99 AND v > 5; "
       "END");
    Session s;
    EXPECT_EQ(Do("CALL bump(7, 2)", &s).response,
              "id,v\\n702,12\\n799,9\\nCALLED bump statements=2 rows=1,2");
    Ok("CREATE TEMPLATE spread (k int64, d int64) AS "
       "UPDATE q SET v = 0 WHERE id = $k / ($d - 1); END");
    EXPECT_EQ(Do("CALL spread(1402, 3)", &s).response, "CALLED spread statements=1 rows=1");
    const DispatchOutcome zero = Do("CALL spread(1402, 1)", &s);
    EXPECT_EQ(zero.status.code(), StatusCode::kInvalidArgument) << zero.response;
    EXPECT_FALSE(s.in_explicit_txn());
}

// TMPL-AA-001-S4: `UPDATE ... RETURNING SUM(col) INTO $x` carries the int64
// sum over the rows written, however many; none is no row (GB-Q6).
TEST_F(TemplateCarriageTest, AnUpdatesSumOverTheRowsItWroteIsCarried) {
    Ok("CREATE TABLE lines (id int64 PRIMARY KEY, amount int32, done int64) BTREE");
    Ok("CREATE TABLE acct (id int64 PRIMARY KEY, balance int64) BTREE");
    Ok("INSERT INTO lines VALUES (101, 5, 0), (102, 7, 0), (103, 11, 0), (201, 2, 0)");
    Ok("INSERT INTO acct VALUES (1, 0)");
    Ok("CREATE TEMPLATE settle (o int64) AS "
       "UPDATE lines SET done = 1 WHERE id BETWEEN $o * 100 AND $o * 100 + 99 "
       "RETURNING SUM(amount) INTO $total; "
       "UPDATE acct SET balance = balance + $total WHERE id = 1; "
       "END");
    Session s;
    EXPECT_EQ(Do("CALL settle(1)", &s).response, "CALLED settle statements=2 rows=3,1");
    EXPECT_EQ(RowsOf("SELECT balance FROM acct"), "23");
    const DispatchOutcome none = Do("CALL settle(3)", &s);
    EXPECT_EQ(none.status.code(), StatusCode::kNotFound) << none.response;
    EXPECT_FALSE(s.in_explicit_txn());
    Ok("CREATE TEMPLATE settle_or_skip (o int64) AS "
       "UPDATE lines SET done = 2 WHERE id BETWEEN $o * 100 AND $o * 100 + 99 "
       "RETURNING SUM(amount) INTO $total OPTIONAL; "
       "UPDATE acct SET balance = balance + $total WHERE id = 1; "
       "END");
    EXPECT_EQ(Do("CALL settle_or_skip(3)", &s).response,
              "CALLED settle_or_skip statements=2 rows=0,0 skipped=1");
    EXPECT_EQ(Do("CALL settle_or_skip(2)", &s).response,
              "CALLED settle_or_skip statements=2 rows=1,1");
    EXPECT_EQ(RowsOf("SELECT balance FROM acct"), "25");
    // A column named `sum` is carried as any column is: no `(` after it.
    Ok("CREATE TABLE tot (id int64 PRIMARY KEY, sum int64) BTREE");
    Ok("INSERT INTO tot VALUES (1, 0)");
    Ok("CREATE TEMPLATE named_sum (k int64) AS "
       "UPDATE tot SET sum = 4 WHERE id = $k RETURNING sum INTO $s; "
       "UPDATE acct SET balance = balance + $s WHERE id = 1; "
       "END");
    EXPECT_EQ(Do("CALL named_sum(1)", &s).response, "CALLED named_sum statements=2 rows=1,1");
    EXPECT_EQ(RowsOf("SELECT balance FROM acct"), "29");

    struct Case {
        const char* sql;
        StatusCode code;
        const char* at;
    };
    const Case refused[] = {
        {"CREATE TEMPLATE r1 (o int64) AS UPDATE acct SET balance = 0 WHERE id = $o "
         "RETURNING SUM(balance), id INTO $a, $b; END",
         StatusCode::kNotImplemented, ","},
        {"CREATE TEMPLATE r2 (o int64) AS UPDATE acct SET balance = 0 WHERE id = $o "
         "RETURNING SUM(balance + 1) INTO $a; END",
         StatusCode::kNotImplemented, "SUM"},
        {"CREATE TEMPLATE r3 (o int64) AS UPDATE acct SET balance = 0 WHERE id = $o "
         "RETURNING SUM(balance); END",
         StatusCode::kNotImplemented, ";"},
    };
    for (const Case& c : refused) {
        const DispatchOutcome out = Do(c.sql);
        EXPECT_EQ(out.status.code(), c.code) << c.sql << " -> " << out.response;
        const std::string sql = c.sql;
        EXPECT_NE(out.response.find("byte " + std::to_string(sql.find(c.at))), std::string::npos)
            << c.sql << " -> " << out.response;
    }
}

TEST_F(TemplateCarriageTest, OptionalIsRefusedWhereASkipWouldChangeTheCallsAnswer) {
    Ok("CREATE TABLE q (id int64 PRIMARY KEY, v int64) BTREE");
    struct Case {
        const char* sql;
        StatusCode code;
        const char* at;  // the token the refusal names
    };
    const Case cases[] = {
        // A guard over a name a miss leaves unbound would be skipped.
        {"CREATE TEMPLATE c1 (k int64) AS SELECT v INTO $v OPTIONAL FROM q WHERE id = $k "
         "FOR UPDATE; CHECK ($v > 0); UPDATE q SET v = 0 WHERE id = $k; END",
         StatusCode::kNotImplemented, "$v > 0"},
        // The answering SELECT over one would answer nothing.
        {"CREATE TEMPLATE c2 (k int64) AS SELECT v INTO $v OPTIONAL FROM q WHERE id = $k "
         "FOR UPDATE; SELECT id FROM q WHERE v = $v; END",
         StatusCode::kNotImplemented, "$v; END"},
        // An INSERT always writes its row.
        {"CREATE TEMPLATE c3 (k int64) AS INSERT INTO q VALUES ($k, 1) RETURNING v INTO $v "
         "OPTIONAL; END",
         StatusCode::kInvalidArgument, "OPTIONAL"},
    };
    for (const Case& c : cases) {
        const DispatchOutcome out = Do(c.sql);
        EXPECT_EQ(out.status.code(), c.code) << c.sql << " -> " << out.response;
        const std::string sql = c.sql;
        EXPECT_NE(out.response.find("byte " + std::to_string(sql.find(c.at))), std::string::npos)
            << c.sql << " -> " << out.response;
    }
}

TEST_F(TemplateCarriageTest, TheStockTradeAndTheOrderEntryRunAsWritten) {
    Ok("CREATE TABLE gb_positions (id int64 PRIMARY KEY, user_id int64, balance int64, "
       "asset_qty int64, trade_count int64, opened_day int32) BTREE");
    Ok("CREATE TABLE gb_trades (id int64 PRIMARY KEY, account_id int64, asset_id int64, "
       "side int32, qty int64, price int64, balance_after int64) HEAP");
    Ok("CREATE TABLE gb_districts (d_key int64 PRIMARY KEY, d_w_id int64, d_name char(16), "
       "d_tax int64, d_ytd int64, d_next_o_id int64) BTREE");
    Ok("CREATE TABLE gb_stock (s_key int64 PRIMARY KEY, s_w_id int64, s_i_id int64, "
       "s_quantity int64, s_ytd int64, s_order_cnt int64, s_remote_cnt int64, "
       "s_dist_info char(24)) BTREE");
    Ok("CREATE TABLE gb_orders (o_key int64 PRIMARY KEY, o_d_key int64, o_id int64, "
       "o_c_key int64, o_entry_d int64, o_carrier_id int64, o_ol_cnt int64, o_all_local int64) "
       "BTREE");
    Ok("INSERT INTO gb_positions VALUES (1, 1, 1000, 10, 0, 1), (2, 2, 500, 4, 0, 1)");
    Ok("INSERT INTO gb_districts VALUES (3, 1, 'd', 0, 0, 41)");
    Ok("INSERT INTO gb_stock VALUES (8, 1, 1, 6, 0, 0, 0, 's')");
    Ok("CREATE TEMPLATE gb_trade (buyer int64, seller int64, asset int64, qty int64, "
       "price int64) AS\n"
       "  UPDATE gb_positions SET balance = balance - $qty * $price, asset_qty = asset_qty + "
       "$qty,\n"
       "                          trade_count = trade_count + 1 WHERE id = $buyer\n"
       "    RETURNING balance INTO $buyer_after;\n"
       "  CHECK ($buyer_after >= 0);\n"
       "  UPDATE gb_positions SET balance = balance + $qty * $price, asset_qty = asset_qty - "
       "$qty,\n"
       "                          trade_count = trade_count + 1 WHERE id = $seller\n"
       "    RETURNING balance, asset_qty INTO $seller_after, $seller_qty;\n"
       "  CHECK ($seller_qty >= 0);\n"
       "  INSERT INTO gb_trades (account_id, asset_id, side, qty, price, balance_after)\n"
       "    VALUES ($buyer, $asset, 1, $qty, $price, $buyer_after);\n"
       "  INSERT INTO gb_trades (account_id, asset_id, side, qty, price, balance_after)\n"
       "    VALUES ($seller, $asset, 2, $qty, $price, $seller_after);\n"
       "END");
    EXPECT_EQ(Do("CALL gb_trade(1, 2, 77, 3, 100)").response,
              "CALLED gb_trade statements=6 rows=1,0,1,0,1,1");
    EXPECT_EQ(RowsOf("SELECT balance, asset_qty FROM gb_positions WHERE id = 1"), "700,13");
    EXPECT_EQ(RowsOf("SELECT balance, asset_qty FROM gb_positions WHERE id = 2"), "800,1");
    EXPECT_EQ(RowsOf("SELECT side, balance_after FROM gb_trades WHERE account_id = 1"), "1,700");
    EXPECT_EQ(RowsOf("SELECT side, balance_after FROM gb_trades WHERE account_id = 2"), "2,800");
    // The seller holds one unit: the second guard refuses, both updates undone.
    const DispatchOutcome short_sale = Do("CALL gb_trade(1, 2, 77, 2, 100)");
    EXPECT_EQ(short_sale.status.code(), StatusCode::kCheckViolation) << short_sale.response;
    EXPECT_NE(short_sale.response.find("template 'gb_trade' statement 4"), std::string::npos)
        << short_sale.response;
    EXPECT_EQ(RowsOf("SELECT balance, asset_qty FROM gb_positions WHERE id = 1"), "700,13");

    Ok("CREATE TEMPLATE gb_order_entry (d int64, c int64, s int64, qty int64, now int64) AS\n"
       "  UPDATE gb_districts SET d_next_o_id = d_next_o_id + 1 WHERE d_key = $d\n"
       "    RETURNING d_next_o_id INTO $next;\n"
       "  INSERT INTO gb_orders (o_key, o_d_key, o_id, o_c_key, o_entry_d, o_carrier_id, "
       "o_ol_cnt, o_all_local)\n"
       "    VALUES ($d * 10000000 + $next - 1, $d, $next - 1, $c, $now, 0, 1, 1);\n"
       "  UPDATE gb_stock SET s_quantity = s_quantity - $qty, s_ytd = s_ytd + $qty,\n"
       "                      s_order_cnt = s_order_cnt + 1 WHERE s_key = $s\n"
       "    RETURNING s_quantity INTO $left;\n"
       "  CHECK ($left >= 0);\n"
       "END");
    EXPECT_EQ(Do("CALL gb_order_entry(3, 55, 8, 4, 1700000000)").response,
              "CALLED gb_order_entry statements=4 rows=1,1,1,0");
    // The order's key is built from the number the district's update
    // returned: 3 * 10000000 + 42 - 1.
    EXPECT_EQ(RowsOf("SELECT o_key, o_id, o_c_key FROM gb_orders"), "30000041,41,55");
    EXPECT_EQ(RowsOf("SELECT d_next_o_id FROM gb_districts WHERE d_key = 3"), "42");
    EXPECT_EQ(RowsOf("SELECT s_quantity FROM gb_stock WHERE s_key = 8"), "2");
    // Out of stock: the district's number and the order are undone with it.
    const DispatchOutcome out_of_stock = Do("CALL gb_order_entry(3, 55, 8, 4, 1700000001)");
    EXPECT_EQ(out_of_stock.status.code(), StatusCode::kCheckViolation) << out_of_stock.response;
    EXPECT_EQ(RowsOf("SELECT d_next_o_id FROM gb_districts WHERE d_key = 3"), "42");
    EXPECT_EQ(RowsOf("SELECT o_key FROM gb_orders"), "30000041");
}

TEST_F(TemplateCarriageTest, ACarriedNameStandsWhereverAParameterDoes) {
    Ok("CREATE TABLE c (id int64 PRIMARY KEY, n int64, m int64) BTREE");
    Ok("CREATE TABLE log (id int64 PRIMARY KEY, v int64, w int64) BTREE");
    Ok("INSERT INTO c VALUES (1, 4, 0), (5, 9, 0)");
    // A SET value, a VALUES value (the tuple key's expression too), a WHERE
    // key, a WHERE residual, a CHECK - and an INSERT's issued row carried on.
    Ok("CREATE TEMPLATE sites (k int64) AS "
       "UPDATE c SET n = n + 1 WHERE id = $k RETURNING n INTO $n; "
       "INSERT INTO log (id, v, w) VALUES ($k * 100 + $n, $n, 0) RETURNING id, v INTO $id, $v; "
       "UPDATE c SET m = $n + $v WHERE id = $k; "
       "UPDATE c SET m = m + 1 WHERE id = $n AND n >= $n; "
       "UPDATE log SET w = $id WHERE id = $id AND v = $v; "
       "CHECK ($n > $k AND $id = $k * 100 + $n); "
       "SELECT m FROM c WHERE id = $n; END");
    const DispatchOutcome called = Do("CALL sites(1)");
    EXPECT_EQ(called.response, "m\\n1\\nCALLED sites statements=7 rows=1,1,1,1,1,0,1")
        << called.response;
    EXPECT_TRUE(called.returning) << "the body's last SELECT carries nothing and answers rows";
    EXPECT_EQ(RowsOf("SELECT n, m FROM c WHERE id = 1"), "5,10");
    EXPECT_EQ(RowsOf("SELECT n, m FROM c WHERE id = 5"), "9,1");
    EXPECT_EQ(RowsOf("SELECT id, v, w FROM log"), "105,5,105");
}

TEST_F(TemplateCarriageTest, ACarriedValueOfEveryTypeIsWrittenAsItWasRead) {
    // GB-R4: a carried value is the cell, bound as a typed value. Each type
    // a carried name takes, at values a spelling could lose: a negative, a
    // zero fraction, the widest decimal, a padded char, a timestamp's
    // microseconds, the range's ends.
    const std::string columns =
        "(id int64 PRIMARY KEY, a int8, b int16, c int32, d int64, e decimal(18,2), "
        "f decimal(38,6), g char(8), h varchar(32), i date, j timestamp, l uuid, m float64, "
        "o interval, p bytea(16), q vector(2), r vector(5) OUT OF ROW) BTREE";
    Ok("CREATE TABLE src " + columns);
    Ok("CREATE TABLE dst " + columns);
    Ok("INSERT INTO src VALUES "
       "(1, -128, -32768, -2147483648, -9223372036854775807, -0.05, "
       "-12345678901234567890123456789012.000001, 'ab', 'it is', '1900-01-01', "
       "'1999-12-31 23:59:59.000001', '123E4567-E89B-12D3-A456-426614174000', -0.1, "
       "'1 month -0.000001 seconds', '0027FF00112233445566778899AABBCCDDEEFF', '[0.1,-0]', '[1,2,3,4,1e-45]'), "
       "(2, 127, 32767, 2147483647, 9223372036854775807, 9999999999999999.99, "
       "99999999999999999999999999999999.999999, 'abcdefgh', '', '2999-12-31', "
       "'2026-12-01 00:00:00', 'ffffffff-ffff-ffff-ffff-ffffffffffff', '1.7976931348623157e308', "
       "'-2147483648 months', '', '[3.4028235e38,0]', '[0,0,0,0,0]'), "
       "(3, 0, 0, 0, 0, 0.00, 0.000000, ' x', ' lead and trail ', '2000-02-29', "
       "'2000-02-29 12:00:00.500000', '00000000-0000-0000-8000-000000000000', '-5e-324', "
       "'0 seconds', '00', '[16777216,0.3333333]', '[-1,-2,-3,-4,-5]')");
    Ok("CREATE TEMPLATE copy (k int64) AS "
       "SELECT a, b, c, d, e, f, g, h, i, j, l, m, o, p, q, r "
       "INTO $a, $b, $c, $d, $e, $f, $g, $h, $i, $j, $l, $m, $o, $p, $q, $r "
       "FROM src WHERE id = $k FOR UPDATE; "
       "INSERT INTO dst (id, a, b, c, d, e, f, g, h, i, j, l, m, o, p, q, r) "
       "VALUES ($k, $a, $b, $c, $d, $e, $f, $g, $h, $i, $j, $l, $m, $o, $p, $q, $r); END");
    for (int k = 1; k <= 3; ++k) {
        EXPECT_EQ(Do("CALL copy(" + std::to_string(k) + ")").response,
                  "CALLED copy statements=2 rows=1,1");
        const std::string where = " WHERE id = " + std::to_string(k);
        const std::string read = RowsOf("SELECT * FROM src" + where);
        EXPECT_FALSE(read.empty());
        EXPECT_EQ(RowsOf("SELECT * FROM dst" + where), read) << "row " << k;
    }
}

// TYPE-AA-001-Q9: a call's `NOW()` is its own, in a statement whose parse,
// trees and plan are kept from call to call.
TEST_F(TemplateCarriageTest, AWindowBackFromNowMovesWithTheCall) {
    constexpr std::int64_t kDay = 86'400'000'000;
    Ok("CREATE TABLE w (id int64 PRIMARY KEY, ts timestamp, n int64) BTREE");
    Ok("INSERT INTO w VALUES (1, '2026-01-01 00:00:00', 0), (2, '2026-01-07 00:00:00', 0)");
    Ok("CREATE TEMPLATE window_ (k int64, back interval) AS "
       "UPDATE w SET n = n + 1 WHERE id = $k AND ts >= NOW() - CAST($back AS interval); "
       "UPDATE w SET n = n + 10 WHERE ts >= NOW() - CAST($back AS interval); "
       "SELECT id FROM w WHERE id = $k AND ts >= NOW() - CAST('1 day' AS interval); END");
    const auto call = [&](std::int64_t day, const std::string& back) {
        const exec::ScopedStatementClockForTest clock(day * kDay + kDay / 2);
        return Do("CALL window_(1, '" + back + "')").response;
    };
    EXPECT_EQ(call(20'454, "1 day"), "id\\n1\\nCALLED window_ statements=3 rows=1,2,1");
    EXPECT_EQ(call(20'460, "1 day"), "id\\nCALLED window_ statements=3 rows=0,1,0");
    EXPECT_EQ(call(20'460, "1 month"), "id\\nCALLED window_ statements=3 rows=1,2,0");
    EXPECT_EQ(call(20'454, "1 day"), "id\\n1\\nCALLED window_ statements=3 rows=1,2,1");
    EXPECT_EQ(RowsOf("SELECT n FROM w ORDER BY id"), "33\\n40");
    // What a call gives the parameter is an interval, or the call is refused.
    EXPECT_FALSE(Do("CALL window_(1, 'soon')").status.ok());
    EXPECT_FALSE(Do("CREATE TEMPLATE bad (p interval) AS UPDATE w SET n = 1 WHERE ts = $p; END")
                     .status.ok());
}

TEST_F(TemplateCarriageTest, AFloat64IsAFloat64AtRegistrationAndAtTheCall) {
    Ok("CREATE TABLE f (id int64 PRIMARY KEY, x float64, d decimal(38,20), n int64) BTREE");
    Ok("INSERT INTO f VALUES (1, 0.5, 0.0, 0), (2, 1, 0.0, 0)");
    Ok("CREATE TEMPLATE step (k int64, by_ float64) AS "
       "CHECK ($by_ > 0.25); "
       "SELECT x INTO $x FROM f WHERE id = $k FOR UPDATE; "
       "UPDATE f SET x = $x * 2 + $by_ WHERE id = $k; "
       "UPDATE f SET n = n + 1 WHERE x = $by_; "
       "UPDATE f SET n = CAST(CAST($x AS float64) AS int64) WHERE id = 2; END");
    // Every form the class takes, over one kept plan: a numeric, an integer,
    // a string with an exponent.
    EXPECT_EQ(Do("CALL step(1, 1.5)").response, "CALLED step statements=5 rows=0,1,1,0,1");
    EXPECT_EQ(RowsOf("SELECT x FROM f WHERE id = 1"), "2.5");
    EXPECT_EQ(Do("CALL step(1, 1)").response, "CALLED step statements=5 rows=0,1,1,1,1");
    EXPECT_EQ(RowsOf("SELECT x FROM f WHERE id = 1"), "6");
    EXPECT_EQ(Do("CALL step(1, '1e30')").response, "CALLED step statements=5 rows=0,1,1,1,1");
    EXPECT_EQ(RowsOf("SELECT x FROM f WHERE id = 1"), "1e+30");
    EXPECT_FALSE(Do("CALL step(1, 0.125)").status.ok()) << "the CHECK reads it as a float64";
    EXPECT_FALSE(Do("CALL step(1, 'x')").status.ok());
    EXPECT_EQ(RowsOf("SELECT x, n FROM f WHERE id = 2"), "1,6") << "refused calls wrote nothing";
    // Where registration types a value - an expression, a WHERE - a use as
    // another number is refused there, whatever value a call would give.
    for (const char* body : {"UPDATE f SET d = d + $p WHERE id = 1;",
                             "UPDATE f SET n = n + $p WHERE id = 1;",
                             "UPDATE f SET n = 1 WHERE d = $p;", "UPDATE f SET n = 1 WHERE id = $p;"}) {
        EXPECT_FALSE(
            Do(std::string("CREATE TEMPLATE bad (p float64) AS ") + body + " END").status.ok())
            << body;
        std::string carried = body;
        carried.replace(carried.find("$p"), 2, "$x");
        EXPECT_FALSE(Do("CREATE TEMPLATE bad (k int64) AS SELECT x INTO $x FROM f WHERE id = $k "
                        "FOR UPDATE; " + carried + " END").status.ok())
            << carried;
    }
    // A bare value against its column is the call's row encode (KG-484): an
    // integer column takes no float64, a decimal one the digits it can hold.
    Ok("CREATE TEMPLATE bare_n (p float64) AS UPDATE f SET n = $p WHERE id = 1; END");
    EXPECT_FALSE(Do("CALL bare_n(2)").status.ok());
    Ok("CREATE TEMPLATE bare_d (p float64) AS UPDATE f SET d = $p WHERE id = 1; END");
    Ok("CALL bare_d(0.1)");
    EXPECT_EQ(RowsOf("SELECT d FROM f WHERE id = 1"), "0.10000000000000000000");
    EXPECT_FALSE(Do("CALL bare_d('1e-30')").status.ok()) << "refused, never rounded";
}

TEST_F(TemplateCarriageTest, AUuidParameterIsAUuidAtRegistrationAndAtTheCall) {
    Ok("CREATE TABLE u (k uuid PRIMARY KEY, v int64) HEAP");
    Ok("CREATE TEMPLATE put (a uuid, n int64) AS "
       "INSERT INTO u VALUES ($a, $n); UPDATE u SET v = v + 1 WHERE k = $a; END");
    EXPECT_EQ(Do("CALL put('123E4567-E89B-12D3-A456-426614174000', 6)").response,
              "CALLED put statements=2 rows=1,1");
    EXPECT_EQ(RowsOf("SELECT * FROM u"), RowsOf("SELECT * FROM u WHERE "
                                               "k = '123e4567-e89b-12d3-a456-426614174000'"));
    EXPECT_FALSE(Do("CALL put('123E4567', 6)").status.ok());
    // Typed as declared: a uuid is compared with no integer column.
    EXPECT_FALSE(Do("CREATE TEMPLATE bad (a uuid) AS "
                    "UPDATE u SET v = 1 WHERE v = $a; END").status.ok());
}

TEST_F(TemplateCarriageTest, AByteaParameterIsAByteaAtRegistrationAndAtTheCall) {
    Ok("CREATE TABLE u (k bytea PRIMARY KEY, v int64, d decimal(10,2)) HEAP");
    Ok("CREATE TEMPLATE put (a bytea(64), n int64) AS CHECK (LENGTH($a) < 4 AND $a != '00'); "
       "INSERT INTO u VALUES ($a, $n, 0.0); UPDATE u SET v = v + 1 WHERE k = $a; END");
    EXPECT_EQ(Do("CALL put('0AFF', 6)").response, "CALLED put statements=3 rows=0,1,1");
    EXPECT_EQ(RowsOf("SELECT k, v FROM u"), "0aff,7");
    EXPECT_FALSE(Do("CALL put('0af', 6)").status.ok());
    EXPECT_FALSE(Do("CALL put('00', 6)").status.ok()) << "the CHECK reads it as a bytea";
    EXPECT_FALSE(Do("CALL put('00112233', 6)").status.ok()) << "four bytes, not eight";
    EXPECT_FALSE(Do("CREATE TEMPLATE bad (a bytea) AS "
                    "UPDATE u SET v = 1 WHERE v = $a; END").status.ok());
    EXPECT_FALSE(Do("CREATE TEMPLATE bad (a bytea) AS "
                    "UPDATE u SET v = 1 WHERE d = $a; END").status.ok());
    // In a statement the bound value is its literal, so the bytes are counted
    // through the CAST, as template.md §2 has it.
    Ok("CREATE TEMPLATE len (a bytea) AS UPDATE u SET v = CAST(LENGTH(CAST($a AS bytea)) AS int64) "
       "WHERE k = $a; END");
    Ok("CALL len('0aff')");
    EXPECT_EQ(RowsOf("SELECT k, v FROM u"), "0aff,2");
}

TEST_F(TemplateCarriageTest, RegistrationProvesWhatCarriageNeeds) {
    Ok("CREATE TABLE r (id int64 PRIMARY KEY, code int64, v int64, opt int64 NULL, flag bool, "
       "note varchar(16)) BTREE");
    Ok("CREATE UNIQUE INDEX r_code ON r (code)");
    struct Case {
        std::string body;
        std::string at;
        StatusCode code;
        std::string words;
    };
    const std::string head = "CREATE TEMPLATE t (k int64, s varchar(16), b bool) AS ";
    const std::vector<Case> cases = {
        // GB-R1: a value read under a snapshot alone is no source.
        {"SELECT v INTO $x FROM r WHERE id = $k; UPDATE r SET v = $x WHERE id = $k;", "INTO $x",
         StatusCode::kUnsupported, "without FOR UPDATE"},
        // GB-R2: one row, by the shape of the WHERE.
        {"SELECT v INTO $x FROM r WHERE v = $k FOR UPDATE;", "INTO $x", StatusCode::kUnsupported,
         "names one row"},
        {"SELECT v INTO $x FROM r WHERE id > $k FOR UPDATE;", "INTO $x",
         StatusCode::kUnsupported, "names one row"},
        // TMPL-AA-001-S1: the window's first row is one; more are not.
        {"SELECT v INTO $x FROM r WHERE id > $k ORDER BY id LIMIT 2 FOR UPDATE;", "INTO $x",
         StatusCode::kUnsupported, "LIMIT 2 takes more"},
        {"SELECT v INTO $x FROM r WHERE id > $k ORDER BY v LIMIT 1 FOR UPDATE;", "FOR UPDATE",
         StatusCode::kNotImplemented, "the tuple key alone"},
        // A locking read's shape is registration's, carrying or not.
        {"UPDATE r SET v = 1 WHERE id = $k; SELECT v FROM r ORDER BY id DESC LIMIT 1 FOR UPDATE;",
         "FOR UPDATE", StatusCode::kNotImplemented, "DESC"},
        {"UPDATE r SET v = v + 1 WHERE v = $k RETURNING v INTO $x;", "RETURNING",
         StatusCode::kUnsupported, "names one row"},
        {"INSERT INTO r (id, code, v, flag, note) VALUES ($k, 1, 1, TRUE, 'n'), (2, 2, 2, TRUE, "
         "'n') RETURNING v INTO $x;",
         "RETURNING", StatusCode::kUnsupported, "one row of VALUES"},
        // A carried value is NOT NULL and of a class a hole takes.
        {"SELECT opt INTO $x FROM r WHERE id = $k FOR UPDATE;", "opt INTO",
         StatusCode::kNotImplemented, "nullable"},
        {"SELECT flag INTO $x FROM r WHERE id = $k FOR UPDATE;", "flag INTO",
         StatusCode::kNotImplemented, "no carried name takes"},
        {"UPDATE r SET v = 1 WHERE id = $k RETURNING opt INTO $x;", "opt INTO",
         StatusCode::kNotImplemented, "nullable"},
        // The list and the names, one for one, each a column by name.
        {"SELECT v, code INTO $x FROM r WHERE id = $k FOR UPDATE;", "INTO $x",
         StatusCode::kInvalidArgument, "INTO binds 1 names"},
        {"SELECT * INTO $x FROM r WHERE id = $k FOR UPDATE;", "INTO $x",
         StatusCode::kInvalidArgument, "names no column"},
        {"UPDATE r SET v = 1 WHERE id = $k RETURNING v, code INTO $x;", "RETURNING",
         StatusCode::kInvalidArgument, "INTO binds 1 names"},
        {"UPDATE r SET v = 1 WHERE id = $k RETURNING v + 1 INTO $x;", "v + 1 INTO",
         StatusCode::kNotImplemented, "by name"},
        {"UPDATE r SET v = 1 WHERE id = $k RETURNING nope INTO $x;", "nope INTO",
         StatusCode::kInvalidArgument, "unknown column"},
        // What no body of the order's three needs (GB-R12).
        {"DELETE FROM r WHERE id = $k RETURNING v INTO $x;", "RETURNING",
         StatusCode::kNotImplemented, "DELETE that carries"},
        {"INSERT INTO r (id, code, v, flag, note) VALUES ($k, 1, 1, TRUE, 'n') ON CONFLICT DO "
         "NOTHING RETURNING v INTO $x;",
         "RETURNING", StatusCode::kNotImplemented, "ON CONFLICT"},
        // RETURNING with no INTO has nowhere to go.
        {"UPDATE r SET v = 1 WHERE id = $k RETURNING v;", "RETURNING",
         StatusCode::kNotImplemented, "INTO $name"},
        // GB-R4: a statement that keeps no parse cannot take a carried value.
        {"SELECT v INTO $x FROM r WHERE id = $k FOR UPDATE; "
         "SELECT DISTINCT v FROM r WHERE code = $x;",
         "$x;", StatusCode::kNotImplemented, "keeps no parse"},
        // TXN-AC-001-Q8 (a): an advisory lock is no body statement.
        {"LOCK ADVISORY 1, 2;", "LOCK ADVISORY", StatusCode::kInvalidArgument,
         "body statement is an INSERT"},
        // GB-R3: a guard reads no row, and is a typed predicate.
        {"CHECK (v > 0);", "v > 0", StatusCode::kInvalidArgument, "and no row"},
        {"CHECK (r.v > $k);", "r.v", StatusCode::kNotImplemented,
         "a CHECK's predicate is written as a SET value is: a qualified column"},
        {"CHECK ($k + 1);", "($k + 1)", StatusCode::kInvalidArgument, "is a comparison"},
        {"CHECK ($k);", "($k)", StatusCode::kInvalidArgument, "is a comparison"},
        {"CHECK ((h0) > 0);", "h0", StatusCode::kInvalidArgument, "'h0' is neither"},
        {"CHECK ((SELECT v FROM r WHERE id = 1) > $k);", "SELECT v FROM r WHERE id = 1",
         StatusCode::kUnsupported, "no subquery"},
        {"CHECK ($k IN (1, 2));", "IN (1", StatusCode::kNotImplemented, "SET value"},
        {"CHECK ($k = $s);", "", StatusCode::kInvalidArgument, ""},
        {"CHECK ($b);", "$b", StatusCode::kNotImplemented, "reads no value of the type"},
        {"SELECT note INTO $x FROM r WHERE id = $k FOR UPDATE; CHECK ($x > $k);", "",
         StatusCode::kInvalidArgument, ""},
        // A carried decimal is typed at its column's scale at registration,
        // as every call binds it: a use no call gets past is refused here.
        {"SELECT balance INTO $x FROM gb_accounts WHERE id = $k FOR UPDATE; "
         "UPDATE r SET v = v + $x WHERE id = $k;",
         "$x WHERE", StatusCode::kInvalidArgument, "cannot be used as int64"},
        {"SELECT balance INTO $x FROM gb_accounts WHERE id = $k FOR UPDATE; "
         "UPDATE r SET v = 1 WHERE id = $k AND v < $x;",
         "$x;", StatusCode::kInvalidArgument, "expects an integer literal"},
    };
    for (const Case& c : cases) {
        const std::string source = head + c.body + " END";
        const DispatchOutcome refused = Do(source);
        EXPECT_EQ(refused.status.code(), c.code) << c.body << " -> " << refused.response;
        EXPECT_NE(refused.response.find(c.words), std::string::npos)
            << c.body << " -> " << refused.response;
        if (!c.at.empty()) {
            EXPECT_NE(refused.response.find("byte " + std::to_string(source.find(c.at))),
                      std::string::npos)
                << c.body << " -> " << refused.response;
        }
        EXPECT_EQ(Local("SELECT name FROM sys.templates").find("\\nt"), std::string::npos)
            << c.body << " registered";
    }
    // What the proofs admit: a unique key pinned whole, a carried name and a
    // literal as the pin, a string and a typed guard over it.
    Ok(head +
       "SELECT id, note INTO $id, $note FROM r WHERE code = $k FOR UPDATE; "
       "UPDATE r SET v = v + 1 WHERE id = $id RETURNING v INTO $v; "
       "UPDATE r SET v = v + 1 WHERE code = 7 RETURNING code INTO $seven; "
       "CHECK (($note) = $s AND (( $v )) > $seven AND NOT ($v IS NULL)); END");
}

TEST_F(TemplateCarriageTest, AUniqueKeyACarryingStatementIsProvedByIsHeldInPlace) {
    // GB-R2's proof is of the schema at CREATE TEMPLATE, and the unique
    // index it rests on is the template's while the template stands (GB-S3):
    // its drop is refused, so no call meets two rows where one was proved.
    Ok("CREATE TABLE u (id int64 PRIMARY KEY, code int64, v int64) BTREE");
    Ok("CREATE UNIQUE INDEX u_code ON u (code)");
    Ok("INSERT INTO u VALUES (1, 7, 0)");
    Ok("CREATE TEMPLATE bump (c int64) AS "
       "UPDATE u SET v = v + 1 WHERE code = $c RETURNING v INTO $x; "
       "UPDATE u SET v = v + $x WHERE id = 1; END");
    EXPECT_EQ(Do("CALL bump(7)").response, "CALLED bump statements=2 rows=1,1");
    EXPECT_EQ(RowsOf("SELECT v FROM u WHERE id = 1"), "2");
    const DispatchOutcome held = Do("DROP INDEX u_code");
    EXPECT_EQ(held.response.rfind("ERR template 'bump' holds this index", 0), 0u)
        << held.response;
    EXPECT_NE(held.response.find("(byte 11)"), std::string::npos) << held.response;
    // The key still unique, a second row of it is refused and the call
    // names one row.
    EXPECT_EQ(Do("INSERT INTO u VALUES (2, 7, 0)").response.rfind("ERR", 0), 0u);
    EXPECT_EQ(Do("CALL bump(7)").response, "CALLED bump statements=2 rows=1,1");
    EXPECT_EQ(RowsOf("SELECT v FROM u WHERE id = 1"), "6");
    // REINDEX keeps the name, and the hold with it.
    Ok("REINDEX INDEX u_code");
    EXPECT_EQ(Do("DROP INDEX u_code").response.rfind("ERR template 'bump' holds this index", 0),
              0u);
    Ok("DROP TEMPLATE bump");
    Ok("DROP INDEX u_code");
}

TEST_F(TemplateCarriageTest, ACarriedValueHasNoTextToFallBackOn) {
    Ok("CREATE TABLE c (id int64 PRIMARY KEY, n int64, note varchar(16) NULL) BTREE");
    Ok("INSERT INTO c VALUES (1, 4, 'a')");
    Ok("CREATE TEMPLATE keep (k int64, note varchar(16)) AS "
       "UPDATE c SET n = n + 1 WHERE id = $k RETURNING n INTO $n; "
       "UPDATE c SET n = $n * 2, note = $note WHERE id = $k; END");
    EXPECT_EQ(Do("CALL keep(1, 'b')").response, "CALLED keep statements=2 rows=1,1");
    EXPECT_EQ(RowsOf("SELECT n, note FROM c WHERE id = 1"), "10,b");
    // A NULL argument sends a statement to its text (FQ-S3), and a statement
    // that reads a carried value has none: refused by name, rolled back.
    const DispatchOutcome null_argument = Do("CALL keep(1, NULL)");
    EXPECT_EQ(null_argument.status.code(), StatusCode::kNotImplemented)
        << null_argument.response;
    EXPECT_NE(null_argument.response.find("takes no NULL, TRUE or FALSE argument: parameter "
                                          "'note'"),
              std::string::npos)
        << null_argument.response;
    EXPECT_NE(null_argument.response.find("template 'keep' statement 2"), std::string::npos)
        << null_argument.response;
    EXPECT_EQ(RowsOf("SELECT n, note FROM c WHERE id = 1"), "10,b");
    // With no parse kept there is nothing to bind a carried value into.
    dispatcher_->set_template_parses_kept(false);
    Ok("DROP TEMPLATE keep");
    Ok("CREATE TEMPLATE keep (k int64, note varchar(16)) AS "
       "UPDATE c SET n = n + 1 WHERE id = $k RETURNING n INTO $n; "
       "UPDATE c SET n = $n * 2, note = $note WHERE id = $k; END");
    const DispatchOutcome no_parse = Do("CALL keep(1, 'c')");
    EXPECT_EQ(no_parse.status.code(), StatusCode::kNotImplemented) << no_parse.response;
    EXPECT_NE(no_parse.response.find("keeps no parse"), std::string::npos) << no_parse.response;
    EXPECT_EQ(RowsOf("SELECT n, note FROM c WHERE id = 1"), "10,b");
    dispatcher_->set_template_parses_kept(true);
}

TEST_F(TemplateCarriageTest, ACallThatWaitsGoesOnWithTheValuesItCarried) {
    // The call reads account 1 under its hold, then waits for a row another
    // transaction holds: dispatched again at that holder's decide, it goes
    // on from the statement it stopped at with the values it had carried.
    Ok("CREATE TEMPLATE held (src int64, dst int64, amt decimal(18,2)) AS "
       "SELECT balance INTO $bal FROM gb_accounts WHERE id = $src FOR UPDATE; "
       "UPDATE gb_accounts SET balance = balance + $amt WHERE id = $dst "
       "RETURNING balance INTO $dst_after; "
       "UPDATE gb_accounts SET balance = $bal - $amt WHERE id = $src; "
       "INSERT INTO gb_ledger (account, delta, balance_after) VALUES ($dst, $bal, $dst_after); "
       "END");
    Session holder;
    Ok("BEGIN", &holder);
    Ok("UPDATE gb_accounts SET owner = 21 WHERE id = 2", &holder);

    Session caller;
    Started call = Start("CALL held(1, 2, 30.00)", caller);
    Pump(4);
    ASSERT_FALSE(*call.done) << call.out->response;
    ASSERT_NE(caller.template_call(), nullptr);
    EXPECT_EQ(caller.template_call()->next, 1u);
    EXPECT_TRUE(caller.template_call()->carried[0].bound);
    EXPECT_FALSE(caller.template_call()->carried[1].bound);

    // **GB-R1**: a writer of the row the call read waits for the call's
    // decide - the value the call writes from is the value it commits over.
    Session writer;
    Started raise = Start("UPDATE gb_accounts SET balance = balance + 1000.00 WHERE id = 1",
                          writer);
    Pump(4);
    EXPECT_FALSE(*raise.done) << "a writer passed the row a carrying read holds: "
                              << raise.out->response;

    const DispatchOutcome committed = RunAsync("COMMIT", holder);
    EXPECT_EQ(committed.response.rfind("COMMIT", 0), 0u) << committed.response;
    for (int i = 0; i < 64 && !(*call.done && *raise.done); ++i) Pump(1);
    ASSERT_TRUE(*call.done);
    ASSERT_TRUE(*raise.done);
    EXPECT_EQ(caller.template_call(), nullptr);
    if (call.out->response.rfind("CALLED", 0) == 0) {
        // The call wrote 100.00 - 30.00 from the balance it held; the raise
        // came after it or was refused - never lost under a success.
        EXPECT_EQ(RowsOf("SELECT balance FROM gb_accounts WHERE id = 1"),
                  raise.out->response.rfind("UPDATED", 0) == 0 ? "1070.00" : "70.00")
            << raise.out->response;
        EXPECT_EQ(RowsOf("SELECT balance FROM gb_accounts WHERE id = 2"), "80.00");
        EXPECT_EQ(RowsOf("SELECT delta, balance_after FROM gb_ledger WHERE account = 2"),
                  "100.00,80.00");
    } else {
        // Refused for the version the holder committed after its view: all
        // of the call is undone.
        EXPECT_EQ(call.out->status.code(), StatusCode::kTxnConflict) << call.out->response;
        EXPECT_EQ(RowsOf("SELECT id FROM gb_ledger"), "");
    }
}



TEST_F(TemplateCarriageTest, ACarryingStatementThatWaitedCarriesWhatTheHolderLeft) {
    // GB-R1 at the carrying statement itself: the read waits for a holder of
    // its row, and what it then carries is the row as the holder left it -
    // or the call is refused. Never the value from before the wait.
    Ok(kGbTransfer);
    for (const bool commits : {false, true}) {
        Session holder;
        Ok("BEGIN", &holder);
        Ok("UPDATE gb_accounts SET balance = 10.00 WHERE id = 1", &holder);
        Session caller;
        Started call = Start("CALL gb_transfer(1, 2, 30.00)", caller);
        Pump(4);
        ASSERT_FALSE(*call.done) << call.out->response;
        ASSERT_NE(caller.template_call(), nullptr);
        EXPECT_EQ(caller.template_call()->next, 0u);
        EXPECT_FALSE(caller.template_call()->carried[0].bound);
        RunAsync(commits ? "COMMIT" : "ROLLBACK", holder);
        for (int i = 0; i < 64 && !*call.done; ++i) Pump(1);
        ASSERT_TRUE(*call.done);
        EXPECT_EQ(caller.template_call(), nullptr);
        if (!commits) {
            // The holder left 100.00: the call ran on it.
            EXPECT_EQ(call.out->response, "CALLED gb_transfer statements=6 rows=1,0,1,1,1,1");
            EXPECT_EQ(RowsOf("SELECT balance FROM gb_accounts WHERE id = 1"), "70.00");
        } else {
            // The holder left 10.00, under the 30.00 asked: the guard read
            // the committed balance, or the read was refused for a version
            // newer than its view. A call that went through carried 70.00.
            EXPECT_TRUE(call.out->status.code() == StatusCode::kCheckViolation ||
                        call.out->status.code() == StatusCode::kTxnConflict)
                << call.out->response;
            EXPECT_EQ(RowsOf("SELECT balance FROM gb_accounts WHERE id = 1"), "10.00");
            EXPECT_EQ(RowsOf("SELECT balance FROM gb_accounts WHERE id = 2"), "80.00");
        }
    }
}

TEST_F(TemplateCarriageTest, AWriteThatWaitedCarriesTheRowItWrote) {
    // The same at a write's RETURNING: the value carried is the row's after
    // this call's write of the version the holder committed.
    Ok("CREATE TEMPLATE take (k int64, amt decimal(18,2)) AS "
       "UPDATE gb_accounts SET balance = balance - $amt WHERE id = $k "
       "RETURNING balance INTO $left; "
       "INSERT INTO gb_ledger (account, delta, balance_after) VALUES ($k, $amt, $left); END");
    Session holder;
    Ok("BEGIN", &holder);
    Ok("UPDATE gb_accounts SET balance = balance + 5.00 WHERE id = 1", &holder);
    Session caller;
    Started call = Start("CALL take(1, 30.00)", caller);
    Pump(4);
    ASSERT_FALSE(*call.done) << call.out->response;
    RunAsync("COMMIT", holder);
    for (int i = 0; i < 64 && !*call.done; ++i) Pump(1);
    ASSERT_TRUE(*call.done);
    if (call.out->response.rfind("CALLED", 0) == 0) {
        EXPECT_EQ(RowsOf("SELECT balance FROM gb_accounts WHERE id = 1"), "75.00");
        EXPECT_EQ(RowsOf("SELECT balance_after FROM gb_ledger WHERE account = 1"), "75.00")
            << "the ledger holds a balance the account never committed";
    } else {
        EXPECT_EQ(call.out->status.code(), StatusCode::kTxnConflict) << call.out->response;
        EXPECT_EQ(RowsOf("SELECT balance FROM gb_accounts WHERE id = 1"), "105.00");
        EXPECT_EQ(RowsOf("SELECT id FROM gb_ledger"), "");
    }
}

// ---- GB-S3: the plan fixed and stored (`template.md` §4b) -------------------

class TemplatePlanTest : public TemplateCarriageTest {
protected:
    void SetUp() override {
        TemplateCarriageTest::SetUp();
        Ok("CREATE TABLE x (id int64 PRIMARY KEY, owner int64, code int64, v int64) BTREE");
        Ok("CREATE INDEX x_owner ON x (owner)");
        Ok("CREATE UNIQUE INDEX x_code ON x (code)");
        std::string rows;
        for (int i = 1; i <= 40; ++i) {
            rows += (i == 1 ? "(" : ", (") + std::to_string(i) + ", " + std::to_string(i % 4) +
                    ", " + std::to_string(100 + i) + ", 0)";
        }
        Ok("INSERT INTO x VALUES " + rows);
    }

    // `revision,plans` of template `name` as `sys.templates` reads them.
    std::string PlansOf(const std::string& name) {
        const std::string listed = Local("SELECT name, revision, plans FROM sys.templates");
        const std::string row = "\\n" + name + ",";
        const std::size_t at = listed.find(row);
        if (at == std::string::npos) return "absent: " + listed;
        const std::size_t from = at + row.size();
        const std::size_t end = listed.find("\\n", from);
        return listed.substr(from, end == std::string::npos ? end : end - from);
    }
    // `SHOW META`'s `join_order,<key>,<value>`.
    std::uint64_t Meta(const std::string& key) {
        const std::string all = Local("SHOW META");
        const std::string row = "join_order," + key + ",";
        const std::size_t at = all.find(row);
        if (at == std::string::npos) return ~std::uint64_t{0};
        return std::stoull(all.substr(at + row.size()));
    }
    void Refused(const std::string& sql, StatusCode code, const std::string& needle,
                 std::size_t byte, Session* session = nullptr) {
        const DispatchOutcome out = Do(sql, session);
        EXPECT_EQ(out.status.code(), code) << sql << " -> " << out.response;
        EXPECT_NE(out.response.find(needle), std::string::npos) << sql << " -> " << out.response;
        EXPECT_NE(out.response.find("byte " + std::to_string(byte)), std::string::npos)
            << sql << " -> " << out.response;
    }
};

TEST_F(TemplatePlanTest, RegistrationFixesEachStatementsPlanAndTheViewSaysWhoSetIt) {
    // The transfer: its two keyed updates run under the tuple key's arms;
    // the locking read, the guard and the inserts take no clause.
    Ok(kGbTransfer);
    EXPECT_EQ(PlansOf("gb_transfer"),
              "1,3 registration PLAN (ACCESS gb_accounts TUPLE_KEY); "
              "4 registration PLAN (ACCESS gb_accounts TUPLE_KEY)");
    EXPECT_EQ(Do("CALL gb_transfer(1, 2, 30.00)").response,
              "CALLED gb_transfer statements=6 rows=1,0,1,1,1,1");
    EXPECT_EQ(RowsOf("SELECT balance FROM gb_accounts WHERE id = 1"), "70.00");

    // Each arm a key names: a tuple key, a unique key named whole, a list on
    // the tuple key; a write its WHERE finds by an index's run and an INSERT
    // store none, and a native SELECT stores the chain its search gave.
    const std::string shapes =
        "CREATE TEMPLATE shapes (k int64, c int64, o int64) AS "
        "UPDATE x SET v = v + 1 WHERE id = $k; "
        "UPDATE x SET v = v + 1 WHERE code = $c; "
        "DELETE FROM x WHERE id IN ($k, 40); "
        "UPDATE x SET v = v + 1 WHERE owner = $o; "
        "INSERT INTO x VALUES (1000, 9, 2000, 0); "
        "SELECT id FROM x WHERE owner = $o; END";
    EXPECT_EQ(Do(shapes).response, "CREATED TEMPLATE name=shapes statements=6 parameters=3");
    EXPECT_EQ(PlansOf("shapes"),
              "1,1 registration PLAN (ACCESS x TUPLE_KEY); "
              "2 registration PLAN (ACCESS x INDEX x_code); "
              "3 registration PLAN (ACCESS x TUPLE_KEY); "
              "6 registration PLAN (ACCESS x INDEX x_owner (PROBE))");
    // The body's source is the statement as written: a stored plan is the
    // row's, never the text's.
    EXPECT_EQ(RowsOf("SELECT source FROM sys.templates WHERE name = 'shapes'"), shapes);
    const std::uint64_t before = dispatcher_->template_parses_served();
    const DispatchOutcome called = Do("CALL shapes(8, 110, 3)");
    EXPECT_EQ(called.response.substr(called.response.find("CALLED")),
              "CALLED shapes statements=6 rows=1,1,2,10,1,10")
        << called.response;
    // Every statement still runs from its kept parse, the clause in it.
    EXPECT_EQ(dispatcher_->template_parses_served(), before + 6);
    EXPECT_EQ(RowsOf("SELECT id FROM x WHERE v = 1 AND id < 12"), "3\\n7\\n10\\n11");
    EXPECT_EQ(RowsOf("SELECT id FROM x WHERE id = 8"), "");

    // A primary key that is not the Keystone is a unique index the engine
    // named, and the plan grammar reads no such name: the clause the write's
    // arm would be written as does not compile, so none is stored and the
    // arm is the call's. The index is held all the same where a carrying
    // statement's one row is proved by it.
    Ok("CREATE TABLE h (name varchar(16) PRIMARY KEY, v int64) HEAP");
    Ok("INSERT INTO h VALUES ('a', 1), ('b', 2)");
    Ok("CREATE TEMPLATE indexed (n varchar(16)) AS "
       "UPDATE h SET v = v + 1 WHERE name = $n RETURNING v INTO $now; "
       "UPDATE h SET v = v + $now WHERE name = $n; END");
    EXPECT_EQ(PlansOf("indexed"), "1,");
    EXPECT_EQ(Do("CALL indexed('a')").response, "CALLED indexed statements=2 rows=1,1");
    EXPECT_EQ(RowsOf("SELECT v FROM h WHERE name = 'a'"), "4");
}

TEST_F(TemplatePlanTest, AStatementsOwnClauseIsItsPlanAndIsCheckedAtRegistration) {
    const std::string own =
        "CREATE TEMPLATE own (k int64) AS "
        "UPDATE x SET v = v + 1 WHERE id = $k PLAN (ACCESS x TUPLE_KEY) RETURNING v INTO $n; "
        "SELECT id FROM x WHERE owner = $n PLAN (ACCESS x SCAN); END";
    Ok(own);
    EXPECT_EQ(PlansOf("own"),
              "1,1 written PLAN (ACCESS x TUPLE_KEY); 2 written PLAN (ACCESS x SCAN)");
    const DispatchOutcome called = Do("CALL own(5)");
    EXPECT_NE(called.response.find("CALLED own statements=2 rows=1,10"), std::string::npos)
        << called.response;

    // What a statement's run would refuse of its clause, registration does,
    // at the clause's byte in the statement as written.
    const auto body = [](const std::string& statement) {
        return "CREATE TEMPLATE bad (k int64) AS " + statement + "; END";
    };
    const std::string no_index = body("UPDATE x SET v = 1 WHERE id = $k PLAN (ACCESS x INDEX nope)");
    Refused(no_index, StatusCode::kInvalidArgument, "relation 'x' has no index 'nope'",
            no_index.find("nope"));
    const std::string no_relation =
        body("UPDATE x SET v = 1 WHERE id = $k PLAN (ACCESS y TUPLE_KEY)");
    Refused(no_relation, StatusCode::kInvalidArgument, "y", no_relation.find("y TUPLE_KEY"));
    const std::string form =
        body("UPDATE x SET v = 1 WHERE id = $k PLAN (ACCESS x TUPLE_KEY (POINT))");
    Refused(form, StatusCode::kNotImplemented, "a write's pin takes no form",
            form.find("x TUPLE_KEY"));
    const std::string read = body("SELECT v FROM x WHERE id = $k PLAN (ACCESS x INDEX nope)");
    Refused(read, StatusCode::kInvalidArgument, "relation 'x' has no index 'nope'",
            read.find("nope"));
    const std::string locking =
        body("SELECT v FROM x WHERE id = $k FOR UPDATE PLAN (ACCESS x TUPLE_KEY)");
    Refused(locking, StatusCode::kNotImplemented, "FOR UPDATE", locking.find("PLAN"));
    // FO-R7: a clause holds no argument. A stored plan standing in its place
    // would leave the hole pointing into another clause.
    const std::string hole = body("UPDATE x SET v = 1 WHERE id = $k PLAN (ACCESS $k TUPLE_KEY)");
    Refused(hole, StatusCode::kInvalidArgument, "and no parameter", hole.find("$k TUPLE_KEY"));
    EXPECT_EQ(PlansOf("bad").rfind("absent", 0), 0u);
}

TEST_F(TemplatePlanTest, AlterTemplateReplanSetsOneStatementsPlanOrDerivesThemAgain) {
    const std::string source =
        "CREATE TEMPLATE t1 (k int64, o int64) AS "
        "UPDATE x SET v = v + 1 WHERE id = $k; "
        "UPDATE x SET v = v + 1 WHERE owner = $o; "
        "INSERT INTO gb_ledger (account, delta, balance_after) VALUES ($k, 1.00, 1.00); END";
    Ok(source);
    EXPECT_EQ(PlansOf("t1"), "1,1 registration PLAN (ACCESS x TUPLE_KEY)");

    // One statement's plan, set: the others' stand.
    EXPECT_EQ(Do("ALTER TEMPLATE t1 REPLAN STATEMENT 2 PLAN (ACCESS x INDEX x_owner)").response,
              "ALTERED TEMPLATE name=t1 revision=2 plans=2");
    EXPECT_EQ(PlansOf("t1"),
              "2,1 registration PLAN (ACCESS x TUPLE_KEY); 2 admin PLAN (ACCESS x INDEX x_owner)");
    EXPECT_EQ(Do("CALL t1(1, 2)").response, "CALLED t1 statements=3 rows=1,10,1");

    // The clause in force is the one a call runs under: a STRICT pin no arm
    // of the statement meets refuses the call, which is rolled back whole.
    EXPECT_EQ(Do("ALTER TEMPLATE t1 REPLAN STATEMENT 1 PLAN STRICT (ACCESS x INDEX)").response,
              "ALTERED TEMPLATE name=t1 revision=3 plans=2");
    const DispatchOutcome unmet = Do("CALL t1(1, 2)");
    EXPECT_EQ(unmet.status.code(), StatusCode::kPlanUnmet) << unmet.response;
    EXPECT_NE(unmet.response.find("template 't1' statement 1"), std::string::npos)
        << unmet.response;
    EXPECT_EQ(RowsOf("SELECT v FROM x WHERE id = 1"), "1");

    // One statement's plan, derived again; then every statement's, which
    // drops the plan an administrator set.
    EXPECT_EQ(Do("ALTER TEMPLATE t1 REPLAN STATEMENT 1;").response,
              "ALTERED TEMPLATE name=t1 revision=4 plans=2");
    EXPECT_EQ(PlansOf("t1"),
              "4,1 replan PLAN (ACCESS x TUPLE_KEY); 2 admin PLAN (ACCESS x INDEX x_owner)");
    EXPECT_EQ(Do("ALTER TEMPLATE t1 REPLAN").response,
              "ALTERED TEMPLATE name=t1 revision=5 plans=1");
    EXPECT_EQ(PlansOf("t1"), "5,1 replan PLAN (ACCESS x TUPLE_KEY)");
    EXPECT_EQ(Do("CALL t1(1, 2)").response, "CALLED t1 statements=3 rows=1,10,1");
    // GB-R7: no form changes a statement.
    EXPECT_EQ(RowsOf("SELECT source FROM sys.templates WHERE name = 't1'"), source);

    // A statement's own clause is the body's: a stored plan stands in its
    // place, and deriving again gives the place back.
    Ok("CREATE TEMPLATE own (o int64) AS "
       "SELECT id FROM x WHERE owner = $o PLAN (ACCESS x SCAN); END");
    Ok("ALTER TEMPLATE own REPLAN STATEMENT 1 PLAN (ACCESS x INDEX x_owner)");
    EXPECT_EQ(PlansOf("own"), "2,1 admin PLAN (ACCESS x INDEX x_owner)");
    Ok("ALTER TEMPLATE own REPLAN");
    EXPECT_EQ(PlansOf("own"), "3,1 written PLAN (ACCESS x SCAN)");

    // ---- Refusals, each at its byte, the row as it was ----------------------
    Refused("ALTER TEMPLATE nope REPLAN", StatusCode::kNotFound, "no template named 'nope'", 15);
    Refused("ALTER TEMPLATE t1 REPLAN STATEMENT 9", StatusCode::kInvalidArgument,
            "has 3 statements", 35);
    Refused("ALTER TEMPLATE t1 REPLAN STATEMENT 3 PLAN (ACCESS gb_ledger SCAN)",
            StatusCode::kNotImplemented, "takes no PLAN clause", 35);
    Refused("ALTER TEMPLATE t1 REPLAN STATEMENT 3", StatusCode::kNotImplemented,
            "takes no PLAN clause", 35);
    const std::string no_index = "ALTER TEMPLATE t1 REPLAN STATEMENT 2 PLAN (ACCESS x INDEX nope)";
    Refused(no_index, StatusCode::kInvalidArgument, "relation 'x' has no index 'nope'",
            no_index.find("nope"));
    const std::string form =
        "ALTER TEMPLATE t1 REPLAN STATEMENT 1 PLAN (ACCESS x TUPLE_KEY (POINT))";
    Refused(form, StatusCode::kNotImplemented, "a write's pin takes no form",
            form.find("x TUPLE_KEY"));
    Session in_txn;
    Ok("BEGIN", &in_txn);
    Refused("ALTER TEMPLATE t1 REPLAN", StatusCode::kNotImplemented, "inside a transaction", 0,
            &in_txn);
    Ok("ROLLBACK", &in_txn);
    EXPECT_EQ(PlansOf("t1"), "5,1 replan PLAN (ACCESS x TUPLE_KEY)");

    // From the namespace it was created in, as a call is.
    Ok("CREATE NAMESPACE other");
    Session elsewhere;
    Ok("USE other", &elsewhere);
    Refused("ALTER TEMPLATE t1 REPLAN", StatusCode::kNotImplemented, "is replanned from it only",
            15, &elsewhere);
}

TEST_F(TemplatePlanTest, AStoredClauseOutranksAnAdministratorsPlanForTheShape) {
    // GB-Q8 (a). An administrator's plan for a body statement's shape serves
    // the statement while it stores no clause, and is not asked once it does.
    // The statement is the body's second: each body statement is looked up
    // under its own shape, not the one before it.
    Ok("CREATE TEMPLATE by_owner (o int64) AS UPDATE x SET v = v WHERE id = $o; "
       "UPDATE x SET v = v + 1 WHERE owner = $o; END");
    EXPECT_EQ(PlansOf("by_owner"), "1,1 registration PLAN (ACCESS x TUPLE_KEY)");
    Ok("CREATE PLAN w FOR UPDATE x SET v = v + 1 WHERE owner = 7 "
       "VARIANT a ELSE ORDER (x) ACCESS x SCAN");
    const std::uint64_t served = Meta("plan_served");
    ASSERT_NE(served, ~std::uint64_t{0});
    EXPECT_EQ(Do("CALL by_owner(2)").response, "CALLED by_owner statements=2 rows=1,10");
    EXPECT_EQ(Meta("plan_served"), served + 1);

    EXPECT_EQ(Do("ALTER TEMPLATE by_owner REPLAN STATEMENT 2 PLAN (ACCESS x INDEX x_owner)")
                  .response,
              "ALTERED TEMPLATE name=by_owner revision=2 plans=2");
    EXPECT_EQ(Do("CALL by_owner(2)").response, "CALLED by_owner statements=2 rows=1,10");
    EXPECT_EQ(Meta("plan_served"), served + 1) << "the administrator's plan was asked";
    EXPECT_EQ(RowsOf("SELECT v FROM x WHERE id = 2"), "2");

    // Derived again, the statement stores none and the plan serves it.
    Ok("ALTER TEMPLATE by_owner REPLAN");
    EXPECT_EQ(PlansOf("by_owner"), "3,1 replan PLAN (ACCESS x TUPLE_KEY)");
    EXPECT_EQ(Do("CALL by_owner(2)").response, "CALLED by_owner statements=2 rows=1,10");
    EXPECT_EQ(Meta("plan_served"), served + 2);

    // A read: its plan is stored at registration, so a plan made for its
    // shape afterwards is never asked for it.
    Ok("CREATE TEMPLATE read_owner (o int64) AS SELECT id FROM x WHERE owner = $o; END");
    EXPECT_EQ(PlansOf("read_owner"), "1,1 registration PLAN (ACCESS x INDEX x_owner (PROBE))");
    Ok("CREATE PLAN r FOR SELECT id FROM x WHERE owner = 7 "
       "VARIANT a ELSE ORDER (x) ACCESS x SCAN");
    const std::uint64_t before = Meta("plan_served");
    const DispatchOutcome read = Do("CALL read_owner(2)");
    EXPECT_NE(read.response.find("CALLED read_owner statements=1 rows=10"), std::string::npos)
        << read.response;
    EXPECT_EQ(Meta("plan_served"), before) << "the administrator's plan was asked";
}

TEST_F(TemplatePlanTest, AStoredClauseKeepsItsCap) {
    // PLAN-AG-001: the bound is the plan's integer, stored in the clause's
    // text, and shifts none of the call's values. Ten rows an owner.
    Ok("CREATE TEMPLATE capped (o int64, k int64) AS SELECT id FROM x WHERE owner = $o AND id > $k "
       "PLAN (ACCESS x INDEX x_owner CAP 3); END");
    const std::string want = Do("CALL capped(2, 0)").response;
    EXPECT_NE(want.find("rows=10"), std::string::npos) << want;
    Ok("ALTER TEMPLATE capped REPLAN STATEMENT 1 PLAN STRICT (ACCESS x INDEX x_owner CAP 400)");
    EXPECT_NE(PlansOf("capped").find("PLAN STRICT (ACCESS x INDEX x_owner CAP 400)"),
              std::string::npos)
        << PlansOf("capped");
    EXPECT_EQ(Do("CALL capped(2, 0)").response, want);
    Ok("ALTER TEMPLATE capped REPLAN STATEMENT 1 PLAN STRICT (ACCESS x INDEX x_owner CAP 2)");
    EXPECT_EQ(Do("CALL capped(2, 0)").response, want);
    Refused("ALTER TEMPLATE capped REPLAN STATEMENT 1 PLAN (ACCESS x INDEX x_owner CAP $o)",
            StatusCode::kInvalidArgument, "CAP takes an integer", 74);
}

TEST_F(TemplatePlanTest, AStatementMayEnterAnIndexWithoutItsFirstColumn) {
    Ok("CREATE INDEX x_vo ON x (v, owner)");
    Ok("CREATE TEMPLATE plain_t (o int64) AS SELECT id FROM x WHERE owner = $o AND code > 0 "
       "PLAN (ACCESS x SCAN); END");
    Ok("CREATE TEMPLATE skips (o int64) AS SELECT id FROM x WHERE owner = $o AND code > 0 "
       "PLAN STRICT (ACCESS x INDEX x_vo (SKIP)); END");
    EXPECT_NE(PlansOf("skips").find("(ACCESS x INDEX x_vo (SKIP))"), std::string::npos)
        << PlansOf("skips");
    std::string want = Do("CALL plain_t(2)").response;
    want.replace(want.find("plain_t"), 7, "skips");
    EXPECT_NE(want.find("rows=10"), std::string::npos) << want;
    EXPECT_EQ(Do("CALL skips(2)").response, want);
}

TEST_F(TemplatePlanTest, AnIndexATemplateHoldsIsNotDroppedUnderIt) {
    // A statement's stored plan pins `x_code`; an administrator's sets a pin
    // on `x_owner`.
    Ok("CREATE TEMPLATE holds (c int64, o int64) AS "
       "UPDATE x SET v = v + 1 WHERE code = $c; "
       "UPDATE x SET v = v + 1 WHERE owner = $o; END");
    EXPECT_EQ(PlansOf("holds"), "1,1 registration PLAN (ACCESS x INDEX x_code)");
    const DispatchOutcome pinned = Do("DROP INDEX x_code");
    EXPECT_EQ(pinned.response.rfind("ERR template 'holds' holds this index", 0), 0u)
        << pinned.response;
    EXPECT_NE(pinned.response.find("(byte 11)"), std::string::npos) << pinned.response;
    Ok("DROP INDEX x_owner");
    Ok("CREATE INDEX x_owner ON x (owner)");
    Ok("ALTER TEMPLATE holds REPLAN STATEMENT 2 PLAN (ACCESS x INDEX x_owner)");
    EXPECT_EQ(Do("DROP INDEX x_owner").response.rfind("ERR template 'holds' holds this index", 0),
              0u);
    // Another relation's index of the same name is not the template's.
    Ok("CREATE TABLE y (id int64 PRIMARY KEY, owner int64) BTREE");
    Ok("CREATE INDEX y_owner ON y (owner)");
    Ok("DROP INDEX y_owner");
    // The pin given up, the index goes; the template dropped, so does the other.
    Ok("ALTER TEMPLATE holds REPLAN STATEMENT 2");
    Ok("DROP INDEX x_owner");
    EXPECT_EQ(Do("CALL holds(105, 1)").response, "CALLED holds statements=2 rows=1,10");
    Ok("DROP TEMPLATE holds");
    Ok("DROP INDEX x_code");
}

TEST_F(TemplatePlanTest, ARowFromBeforeTheStoredPlanReadsAndIsReplanned) {
    // A `v1` head - GB-S1's - holds no plan and no revision: its statements'
    // arms are chosen at the call, and a REPLAN gives it the plans a new
    // registration would have.
    const std::string oid_reply = Local("SELECT oid FROM sys.tables WHERE name = 'x'");
    const std::string oid = oid_reply.substr(oid_reply.find("\\n") + 2);
    Session s;
    const std::string source =
        "CREATE TEMPLATE older (k int64) AS UPDATE x SET v = v + 1 WHERE id = $k; END";
    ASSERT_TRUE(exec::CreateTemplateRow(boot_->catalog, store_, wal_.get(), "older",
                                        s.default_namespace(),
                                        "v1 oids=" + oid + " unbound=0\n" + source, nullptr)
                    .ok());
    const std::string listed = Local("SELECT name, state, revision, plans FROM sys.templates");
    EXPECT_NE(listed.find("older,bound,0,"), std::string::npos) << listed;
    EXPECT_EQ(Do("CALL older(3)").response, "CALLED older statements=1 rows=1");
    EXPECT_EQ(Do("ALTER TEMPLATE older REPLAN").response,
              "ALTERED TEMPLATE name=older revision=2 plans=1");
    EXPECT_EQ(PlansOf("older"), "2,1 replan PLAN (ACCESS x TUPLE_KEY)");
    EXPECT_EQ(Do("CALL older(3)").response, "CALLED older statements=1 rows=1");
    EXPECT_EQ(RowsOf("SELECT v FROM x WHERE id = 3"), "2");
    EXPECT_EQ(RowsOf("SELECT source FROM sys.templates WHERE name = 'older'"), source);

    // A row with no head at all bound nothing: there is nothing to prove a
    // plan against.
    ASSERT_TRUE(exec::CreateTemplateRow(boot_->catalog, store_, wal_.get(), "oldest",
                                        s.default_namespace(),
                                        "CREATE TEMPLATE oldest (k int64) AS "
                                        "UPDATE x SET v = v + 1 WHERE id = $k; END",
                                        nullptr)
                    .ok());
    Refused("ALTER TEMPLATE oldest REPLAN", StatusCode::kUnsupported,
            "DROP TEMPLATE and create it again", 15);

    // A head naming a plan for a statement that takes none is a row this
    // build did not write: `invalid`, and not called.
    ASSERT_TRUE(exec::CreateTemplateRow(
                    boot_->catalog, store_, wal_.get(), "wrong", s.default_namespace(),
                    "v2 oids=" + oid + " unbound=0 rev=1 plans=1 indexes=\n"
                    "1 admin PLAN (ACCESS x SCAN)\n"
                    "CREATE TEMPLATE wrong (k int64) AS INSERT INTO x VALUES ($k, 0, $k, 0); END",
                    nullptr)
                    .ok());
    const std::string wrong = Local("SELECT name, state, revision, plans FROM sys.templates");
    // Its plans are not known: NULL, not none.
    EXPECT_NE(wrong.find("wrong,invalid,1,NULL"), std::string::npos) << wrong;
    Refused("ALTER TEMPLATE wrong REPLAN", StatusCode::kCorruption, "which takes none", 0);
    EXPECT_EQ(Do("CALL wrong(500)").status.code(), StatusCode::kCorruption);
    EXPECT_EQ(RowsOf("SELECT id FROM x WHERE id = 500"), "");
}

TEST_F(TemplatePlanTest, AReplanDoesNotUndoADropOrACreateThatCameBetween) {
    // What `ALTER TEMPLATE` read, then another session's drop and create of
    // the name, then the replan's write: refused, the new body standing.
    Ok("CREATE TEMPLATE moved (k int64) AS UPDATE x SET v = v + 1 WHERE id = $k; END");
    auto read = exec::FindTemplate(boot_->catalog, store_, "moved");
    ASSERT_TRUE(read.ok() && read.value().has_value());
    const exec::TemplateRow old = *read.value();
    Ok("DROP TEMPLATE moved");
    const std::string fresh =
        "CREATE TEMPLATE moved (k int64) AS UPDATE x SET v = v + 2 WHERE id = $k; END";
    Ok(fresh);
    const Status replaced = exec::ReplaceTemplateRow(boot_->catalog, store_, wal_.get(), old.name,
                                                     old.namespace_oid, old.source, *old.binding,
                                                     old.id);
    EXPECT_EQ(replaced.code(), StatusCode::kTxnConflict) << replaced.message();
    EXPECT_EQ(RowsOf("SELECT source FROM sys.templates WHERE name = 'moved'"), fresh);
    // And after a drop alone the name stays dropped.
    Ok("DROP TEMPLATE moved");
    EXPECT_EQ(exec::ReplaceTemplateRow(boot_->catalog, store_, wal_.get(), old.name,
                                       old.namespace_oid, old.source, *old.binding, old.id)
                  .code(),
              StatusCode::kTxnConflict);
    EXPECT_EQ(PlansOf("moved").rfind("absent", 0), 0u);
}

TEST_F(TemplatePlanTest, TemplateDdlIsOneAtATimeAndNotBesideAPlans) {
    // The replace of a row is safe only where no other template DDL runs
    // between its read and its write: all three statements take the plan
    // DDL's claim, and one that finds it held is refused, nothing written.
    Ok("CREATE TEMPLATE held (k int64) AS UPDATE x SET v = v + 1 WHERE id = $k; END");
    {
        const exec::PlanDdlClaim other(dispatcher_->admin_plans());
        ASSERT_TRUE(other.held());
        for (const char* ddl :
             {"ALTER TEMPLATE held REPLAN STATEMENT 1 PLAN (ACCESS x SCAN)", "DROP TEMPLATE held",
              "CREATE TEMPLATE late (k int64) AS UPDATE x SET v = 0 WHERE id = $k; END"}) {
            const DispatchOutcome out = Do(ddl);
            EXPECT_EQ(out.status.code(), StatusCode::kTxnConflict) << ddl << " -> " << out.response;
            EXPECT_NE(out.response.find("another template or plan DDL is running"),
                      std::string::npos)
                << out.response;
        }
        // A call takes no claim.
        EXPECT_EQ(Do("CALL held(1)").response, "CALLED held statements=1 rows=1");
    }
    EXPECT_EQ(PlansOf("held"), "1,1 registration PLAN (ACCESS x TUPLE_KEY)");
    EXPECT_EQ(PlansOf("late").rfind("absent", 0), 0u);
    // Released, each runs; and a refusal gave the claim back.
    Refused("ALTER TEMPLATE held REPLAN STATEMENT 7", StatusCode::kInvalidArgument,
            "has 1 statements", 37);
    Ok("ALTER TEMPLATE held REPLAN STATEMENT 1 PLAN (ACCESS x SCAN)");
    Ok("CREATE PLAN after_it FOR UPDATE x SET v = v + 1 WHERE owner = 7 "
       "VARIANT a ELSE ORDER (x) ACCESS x SCAN");
    Ok("DROP TEMPLATE held");
}

TEST_F(TemplatePlanTest, ASelectLeftToTheQueryLayerTakesNoClause) {
    // The query layer reads no PLAN clause (FO-Q6), so a SELECT it answers
    // that carries one - its own, or one an administrator sets - is a
    // statement every call would refuse: refused where it is written.
    const std::string own = "CREATE TEMPLATE q (k int64) AS "
                            "SELECT DISTINCT owner FROM x WHERE id > $k PLAN (ACCESS x SCAN); END";
    Refused(own, StatusCode::kNotImplemented, "is left to the query layer", own.find("PLAN"));
    EXPECT_EQ(PlansOf("q").rfind("absent", 0), 0u);
    // Without one it registers, its plan the call's.
    Ok("CREATE TEMPLATE q (k int64) AS SELECT DISTINCT owner FROM x WHERE id > $k; END");
    EXPECT_EQ(PlansOf("q"), "1,");
    const std::string set = "ALTER TEMPLATE q REPLAN STATEMENT 1 PLAN (ACCESS x SCAN)";
    Refused(set, StatusCode::kNotImplemented, "is left to the query layer", set.find("PLAN ("));
    EXPECT_EQ(PlansOf("q"), "1,");
    Ok("ALTER TEMPLATE q REPLAN");
    EXPECT_EQ(PlansOf("q"), "2,");
    const DispatchOutcome called = Do("CALL q(36)");
    EXPECT_NE(called.response.find("CALLED q statements=1 rows=4"), std::string::npos)
        << called.response;
}

TEST_F(TemplatePlanTest, AClauseGivenWithACommentIsStoredWithoutIt) {
    // Spliced before a carrying write's RETURNING, a stored `-- ...` would
    // comment the RETURNING out.
    Ok("CREATE TEMPLATE noted (k int64) AS "
       "UPDATE x SET v = v + 1 WHERE code = $k RETURNING v INTO $n; "
       "UPDATE x SET v = $n WHERE id = $k; END");
    EXPECT_EQ(Do("ALTER TEMPLATE noted REPLAN STATEMENT 1 PLAN (ACCESS x SCAN) -- why").response,
              "ALTERED TEMPLATE name=noted revision=2 plans=2");
    EXPECT_EQ(PlansOf("noted"),
              "2,1 admin PLAN (ACCESS x SCAN); 2 registration PLAN (ACCESS x TUPLE_KEY)");
}

}  // namespace
}  // namespace kds::server
