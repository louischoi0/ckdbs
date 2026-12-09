#include <cstddef>
#include <cstdint>
#include <iostream>
#include <string>
#include <vector>

#include <gtest/gtest.h>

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

// TMPL-AB-001-S1 (H9, R6): **each refusal of a call's head, whole** - its
// code, its words and its byte, by `template.md` §4's five items; a change
// to the head that moves one of these moves an answer. Item 2's other two
// answers, a template whose bound relation is gone and a row that does not
// read, are `ARowsHeadSaysWhatWasBoundAndAGoneOidIsInvalid`'s, and item 5
// is pinned for a body that writes. (Read from the build that first kept a
// `CHECK`'s predicate and lexed an argument once, neither of which is on a
// path that refuses here.)
TEST_F(TemplateTest, EachRefusalOfACallsHeadKeepsItsCodeItsWordsAndItsByte) {
    Ok(kTransfer);
    // 1. Inside an explicit transaction: refused, the transaction standing.
    {
        Session s;
        Ok("BEGIN", &s);
        EXPECT_EQ(Do("CALL transfer(1, 2, 30)", &s).response, "ERR UNSUPPORTED retryable=0 CALL inside a transaction is not admitted: a call is "
                  "one transaction, begun and committed by the call - COMMIT or ROLLBACK first "
                  "(byte 0)");
        EXPECT_TRUE(s.in_explicit_txn());
        Ok("ROLLBACK", &s);
    }
    // 2. A template that does not exist.
    EXPECT_EQ(Do("CALL  nosuch(1)").response, "ERR no template named 'nosuch' (byte 6)");
    // 3. From a namespace that is not the template's.
    {
        Ok("CREATE NAMESPACE elsewhere");
        Session s;
        Ok("USE elsewhere", &s);
        EXPECT_EQ(Do("CALL transfer(1, 2, 30)", &s).response,
                  "ERR NOT_IMPLEMENTED retryable=0 template 'transfer' was created in namespace "
                  "'public' and is called from it only - USE public (byte 5)");
    }
    // 4. An argument count that is not the parameter count, and an argument
    // that is no literal of its parameter's class, at the argument's byte.
    EXPECT_EQ(Do("CALL transfer(1, 2)").response,
              "ERR template 'transfer' takes 3 arguments and the call gives 2 (byte 13)");
    EXPECT_EQ(Do("CALL transfer(1,  'two', 30)").response,
              "ERR parameter 'dst' is int64 and takes an integer literal (byte 18)");
    EXPECT_EQ(Do("CALL transfer(1, 2, 3.5)").response,
              "ERR parameter 'amt' is int64 and takes an integer literal (byte 20)");
    // 5. A role below what the body needs.
    {
        Session reader;
        reader.set_role(Role::kReadOnly);
        EXPECT_EQ(Do("CALL transfer(1, 2, 30)", &reader).response,
                  "ERR permission: CALL of template 'transfer' needs readwrite; this connection is "
                  "readonly");
    }
    EXPECT_EQ(Balance(1), 100);
    EXPECT_EQ(Balance(2), 50);
}

// ---- FQ-S2: the instance's table ----------------------------------------------

TEST(TemplateTableTest, ADefinitionKeptUnderAnotherGenerationIsDroppedNotServed) {
    exec::TemplateTable table;
    auto kept = std::make_shared<exec::KeptTemplate>();
    kept->name = "Transfer";
    kept->generation = 7;
    table.Keep(kept);
    EXPECT_EQ(table.fills(), 1u);
    EXPECT_TRUE(table.Holds("transfer", 7));
    EXPECT_FALSE(table.Holds("transfer", 8));
    EXPECT_EQ(table.Find("TRANSFER", 7), kept);
    EXPECT_EQ(table.hits(), 1u);
    // A call under a moved generation is not served, and the entry goes with
    // it.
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
    // A full partition gives up what it holds under another generation:
    // after it moves, new names are kept again.
    std::size_t kept_under_the_new = 0;
    for (std::size_t i = 0; i < names; ++i) {
        auto one = std::make_shared<exec::KeptTemplate>();
        one->name = "n" + std::to_string(i);
        one->generation = 1;
        table.Keep(one);
        if (table.Holds(one->name, 1)) ++kept_under_the_new;
    }
    EXPECT_EQ(kept_under_the_new, held);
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
    // No DDL but a template's drops a definition (TMPL-AB-001-S1;
    // `template_generation_rig_test.cpp` reads it where the schema word
    // moves): the call after the index was served the definition the table
    // held, bound against the relation as it now stands.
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
            "CALL sel_" + x + "(281474976710656)",
            "CALL rng_" + x + "(1, 3)",
            "CALL rng_" + x + "(3, 1)",
            "CALL str_" + x + "('abc')",
            "CALL str_" + x + "('its')",
            "CALL str_" + x + "('')",
            "CALL del_" + x + "(3)",
            "CALL del_" + x + "(3)",
            "CALL bad_" + x + "(123456789)",
            "CALL wr_" + x + "('x')",
            "CALL mix_" + x + "(1, 5, 2)",
            "CALL mix_" + x + "(1, 5, 2)",
            "CALL mix_" + x + "(2, 6, -1)",
            "CALL rng_" + x + "(1, 9)",
            "CALL agg_" + x + "(-100000)",
            "CALL aggbad_" + x + "(-100000)",
        };
    };
    const auto run = [&](const std::string& x, bool kept) {
        dispatcher_->set_template_parses_kept(kept);
        Ok("CREATE TABLE m_" + x + " (id int64, n int64, d decimal(18,2), s varchar(32))");
        for (const std::string& body : bodies(x)) Ok(body);
        std::vector<std::string> replies;
        Session s;
        for (const std::string& call : calls(x)) {
            const DispatchOutcome out = Do(call, &s);
            std::string reply = std::to_string(static_cast<int>(out.status.code())) + "|" +
                                out.response + "|" + out.status.message() + "|" +
                                std::to_string(out.rows_affected) + "|" +
                                std::to_string(out.rows_returned);
            // The two runs differ in their names' last two bytes and in the
            // page a duplicate key's refusal names (two relations).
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
        "f decimal(38,6), g char(8), h varchar(32), i date, j timestamp) BTREE";
    Ok("CREATE TABLE src " + columns);
    Ok("CREATE TABLE dst " + columns);
    Ok("INSERT INTO src VALUES "
       "(1, -128, -32768, -2147483648, -9223372036854775807, -0.05, "
       "-12345678901234567890123456789012.000001, 'ab', 'it is', '1900-01-01', "
       "'1999-12-31 23:59:59.000001'), "
       "(2, 127, 32767, 2147483647, 9223372036854775807, 9999999999999999.99, "
       "99999999999999999999999999999999.999999, 'abcdefgh', '', '2999-12-31', "
       "'2026-12-01 00:00:00'), "
       "(3, 0, 0, 0, 0, 0.00, 0.000000, ' x', ' lead and trail ', '2000-02-29', "
       "'2000-02-29 12:00:00.500000')");
    Ok("CREATE TEMPLATE copy (k int64) AS "
       "SELECT a, b, c, d, e, f, g, h, i, j INTO $a, $b, $c, $d, $e, $f, $g, $h, $i, $j "
       "FROM src WHERE id = $k FOR UPDATE; "
       "INSERT INTO dst (id, a, b, c, d, e, f, g, h, i, j) "
       "VALUES ($k, $a, $b, $c, $d, $e, $f, $g, $h, $i, $j); END");
    for (int k = 1; k <= 3; ++k) {
        EXPECT_EQ(Do("CALL copy(" + std::to_string(k) + ")").response,
                  "CALLED copy statements=2 rows=1,1");
        const std::string where = " WHERE id = " + std::to_string(k);
        const std::string read = RowsOf("SELECT * FROM src" + where);
        EXPECT_FALSE(read.empty());
        EXPECT_EQ(RowsOf("SELECT * FROM dst" + where), read) << "row " << k;
    }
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

// TMPL-AB-001-S1, R6 (`[quiet-wrong]`): **a `CHECK` run from the predicate
// its definition holds answers what one parsed at the call does**. The same
// bodies and the same calls, once with the kept parses served and once with
// every statement parsed at its call, each reply compared byte for byte -
// the guards that hold, the ones that do not, the unknown, and each refusal
// with the byte it names: an argument its parameter's type does not take, an
// overflow inside the predicate, a carried value read by it.
TEST_F(TemplateCarriageTest, ACheckRunFromItsKeptPredicateAnswersWhatItsParseAtTheCallDoes) {
    const auto bodies = [](const std::string& x) {
        return std::vector<std::string>{
            // Over parameters alone, an integer's arithmetic in it.
            "CREATE TEMPLATE lim_" + x + " (a int64, b int64) AS "
            "CHECK ($a + $b > 0 AND $a < 100); "
            "UPDATE k_" + x + " SET v = v + $a WHERE id = 1; END",
            // Over a decimal and a string parameter.
            "CREATE TEMPLATE typed_" + x + " (d decimal(18,2), s varchar(8)) AS "
            "CHECK ($d >= 1.50 AND $s = 'go'); "
            "UPDATE k_" + x + " SET v = v + 1 WHERE id = 1; END",
            // Over carried names: a locking read's and a write's.
            "CREATE TEMPLATE spend_" + x + " (k int64, amt decimal(18,2)) AS "
            "SELECT bal INTO $bal FROM k_" + x + " WHERE id = $k FOR UPDATE; "
            "CHECK ($bal >= $amt); "
            "UPDATE k_" + x + " SET bal = bal - $amt WHERE id = $k RETURNING bal, v INTO $left, $v; "
            "CHECK ($left >= 0 AND NOT ($v IS NULL)); END",
            // Two guards of one body, the second after a statement.
            "CREATE TEMPLATE two_" + x + " (k int64, n int64) AS "
            "CHECK ($k > 0); "
            "UPDATE k_" + x + " SET v = v + $n WHERE id = $k RETURNING v INTO $v; "
            "CHECK ($v <= 1000 AND $v * $n >= 0); END",
        };
    };
    const auto calls = [](const std::string& x) {
        return std::vector<std::string>{
            "CALL lim_" + x + "(1, 2)",
            "CALL lim_" + x + "(-5, 2)",
            "CALL lim_" + x + "(100, 1)",
            "CALL lim_" + x + "(NULL, 1)",
            "CALL lim_" + x + "(9223372036854775807, 1)",
            "CALL lim_" + x + "(1)",
            "CALL lim_" + x + "('x', 1)",
            "CALL typed_" + x + "(1.50, 'go')",
            "CALL typed_" + x + "(2, 'go')",
            "CALL typed_" + x + "(1.49, 'go')",
            "CALL typed_" + x + "(1.50, 'stop')",
            "CALL typed_" + x + "(1.505, 'go')",
            "CALL typed_" + x + "(12345678901234567890.00, 'go')",
            "CALL typed_" + x + "(1.50, NULL)",
            "CALL spend_" + x + "(1, 30.00)",
            "CALL spend_" + x + "(1, 30.00)",
            "CALL spend_" + x + "(1, 50.00)",
            "CALL spend_" + x + "(1, -1.00)",
            "CALL spend_" + x + "(9, 1.00)",
            "CALL two_" + x + "(1, 5)",
            "CALL two_" + x + "(0, 5)",
            "CALL two_" + x + "(1, 5000)",
            "CALL two_" + x + "(1, -900)",
            "CALL two_" + x + "(1, 4611686018427387904)",
        };
    };
    std::uint64_t served_kept = 0;
    std::uint64_t served_parsed = 0;
    const auto run = [&](const std::string& x, bool kept) {
        dispatcher_->set_template_parses_kept(kept);
        Ok("CREATE TABLE k_" + x + " (id int64 PRIMARY KEY, v int64, bal decimal(18,2)) BTREE");
        Ok("INSERT INTO k_" + x + " VALUES (1, 0, 100.00)");
        for (const std::string& body : bodies(x)) Ok(body);
        std::vector<std::string> replies;
        Session s;
        const std::uint64_t before = dispatcher_->template_parses_served();
        for (const std::string& call : calls(x)) {
            std::string reply = Do(call, &s).response;
            // The two runs name their own relations and templates.
            for (std::size_t at = reply.find("_" + x); at != std::string::npos;
                 at = reply.find("_" + x, at)) {
                reply.replace(at, 1 + x.size(), "_#");
            }
            replies.push_back(std::move(reply));
            EXPECT_FALSE(s.in_explicit_txn()) << call;
        }
        (kept ? served_kept : served_parsed) = dispatcher_->template_parses_served() - before;
        replies.push_back(Local("SELECT id, v, bal FROM k_" + x));
        return replies;
    };
    const std::vector<std::string> kept = run("kk", true);
    const std::vector<std::string> parsed = run("pp", false);
    dispatcher_->set_template_parses_kept(true);
    ASSERT_EQ(kept.size(), parsed.size());
    std::size_t refused = 0;
    std::size_t violated = 0;
    for (std::size_t i = 0; i < kept.size(); ++i) {
        EXPECT_EQ(kept[i], parsed[i]) << "reply " << i;
        refused += kept[i].rfind("ERR", 0) == 0 ? 1 : 0;
        violated += kept[i].find("CHECK_VIOLATION") != std::string::npos ? 1 : 0;
    }
    // The series is not all of one answer, and the kept run did serve.
    EXPECT_GE(violated, 5u);
    EXPECT_GT(refused, violated);
    EXPECT_LT(refused, kept.size() - 5);
    EXPECT_EQ(served_parsed, 0u);
    EXPECT_GT(served_kept, 20u);
}

// The definition holds a `CHECK`'s predicate parsed and no other statement's:
// a function of the definition's text, so a DDL on a relation the body reads
// leaves it (and a carried name's type is read at each call, so the typed
// tree is not held: a column of another type under the carried name's column
// is typed as it stands).
TEST_F(TemplateCarriageTest, ADefinitionHoldsItsChecksPredicateParsed) {
    Ok(kGbTransfer);
    EXPECT_EQ(Do("CALL gb_transfer(1, 2, 30.00)").response,
              "CALLED gb_transfer statements=6 rows=1,0,1,1,1,1");
    const auto held = dispatcher_->template_table().Find(
        "gb_transfer", boot_->catalog.template_generation_now());
    ASSERT_NE(held, nullptr);
    ASSERT_EQ(held->statements.size(), 6u);
    for (std::size_t i = 0; i < 6; ++i) {
        EXPECT_EQ(held->statements[i].check.has_value(), i == 1) << i;
    }
    ASSERT_TRUE(held->statements[1].check.has_value());
    EXPECT_NE(held->statements[1].check->predicate, nullptr);
    EXPECT_EQ(held->statements[1].check->names.size(), 2u);
    // `sys.templates` counts the statements of the native grammar, as before.
    EXPECT_EQ(RowsOf("SELECT kept, kept_parses FROM sys.templates"), "1,5");
    // The guard's call counts as served from a kept parse.
    const std::uint64_t before = dispatcher_->template_parses_served();
    const DispatchOutcome refused = Do("CALL gb_transfer(1, 2, 500.00)");
    EXPECT_EQ(refused.status.code(), StatusCode::kCheckViolation) << refused.response;
    EXPECT_EQ(dispatcher_->template_parses_served(), before + 2);  // the read, the guard
}

// TMPL-AB-001-S1, R6 (`[quiet-wrong]`): **a call that lexes each argument
// once answers what one lexing it at every hole does**. The same bodies and
// the same calls, once each way, each reply compared byte for byte and the
// rows they left: parameters repeated across statements and inside one, a
// statement that reads a carried name beside a repeated parameter, an
// argument that is no hole's value (`NULL`), arguments the call's line or
// a parameter does not take, and two bodies under
// `kHolesAParameterToLexOnce`, which lex as they did either way.
TEST_F(TemplateCarriageTest, ACallLexingEachArgumentOnceAnswersWhatOneLexingItAtEachHoleDoes) {
    const auto bodies = [](const std::string& x) {
        return std::vector<std::string>{
            "CREATE TEMPLATE mv_" + x + " (a int64, b int64, amt decimal(18,2)) AS "
            "UPDATE k_" + x + " SET bal = bal - $amt WHERE id = $a; "
            "UPDATE k_" + x + " SET bal = bal + $amt WHERE id = $b; "
            "INSERT INTO l_" + x + " (id, a, b, amt) VALUES ($a, $a, $b, $amt); END",
            "CREATE TEMPLATE cr_" + x + " (k int64, amt decimal(18,2), s varchar(16)) AS "
            "SELECT bal INTO $bal FROM k_" + x + " WHERE id = $k FOR UPDATE; "
            "CHECK ($bal >= $amt); "
            "UPDATE k_" + x + " SET bal = bal - $amt, note = $s WHERE id = $k "
            "RETURNING bal INTO $rest; "
            "INSERT INTO m_" + x + " (k, rest, note) VALUES ($k, $rest, $s); END",
            "CREATE TEMPLATE one_" + x + " (k int64, n int64) AS "
            "UPDATE k_" + x + " SET v = v + $n WHERE id = $k; END",
            // A parameter repeated, and four holes of three parameters.
            "CREATE TEMPLATE few_" + x + " (k int64, n int64, m int64) AS "
            "UPDATE k_" + x + " SET v = v + $n WHERE id = $k; "
            "UPDATE k_" + x + " SET v = v - $m WHERE id = $k; END",
        };
    };
    const auto calls = [](const std::string& x) {
        return std::vector<std::string>{
            "CALL mv_" + x + "(1, 2, 30.00)",
            "CALL mv_" + x + "(2, 1, 5.5)",
            "CALL mv_" + x + "(1, 2, 1.00)",  // its last statement's key is taken
            "CALL mv_" + x + "(-3, 2, 1.00)",
            "CALL mv_" + x + "(1, 2, NULL)",
            "CALL mv_" + x + "(NULL, 2, 1.00)",
            "CALL mv_" + x + "(1, 2, 'x')",
            "CALL mv_" + x + "(1, 2)",
            "CALL mv_" + x + "(9223372036854775807, 2, 0.01)",
            "CALL cr_" + x + "(1, 10.00, 'go')",
            "CALL cr_" + x + "(1, 1000.00, 'go')",
            "CALL cr_" + x + "(2, 0.50, 'it''s')",
            "CALL cr_" + x + "(2, 0.50, NULL)",
            "CALL cr_" + x + "(9, 1.00, 'go')",
            "CALL cr_" + x + "(2, 1, '')",
            "CALL cr_" + x + "(1, 0.01, 'x')",
            "CALL cr_" + x + "(2, -4, 'y')",
            "CALL mv_" + x + "(2, 2, 0)",
            "CALL one_" + x + "(1, 5)",
            "CALL one_" + x + "(1, NULL)",
            "CALL one_" + x + "(2, -7)",
            "CALL few_" + x + "(1, 9, 4)",
            "CALL few_" + x + "(2, NULL, 4)",
        };
    };
    std::uint64_t served_once = 0;
    std::uint64_t served_each = 0;
    std::uint64_t lexed_once = 0;
    std::uint64_t lexed_each = 0;
    const auto run = [&](const std::string& x, bool once) {
        dispatcher_->set_template_arguments_lexed_once(once);
        const std::uint64_t lexed_before = dispatcher_->template_calls_lexed_once();
        Ok("CREATE TABLE k_" + x + " (id int64 PRIMARY KEY, v int64, bal decimal(18,2), "
           "note varchar(16)) BTREE");
        Ok("CREATE TABLE l_" + x + " (id int64 PRIMARY KEY, a int64, b int64, "
           "amt decimal(18,2)) BTREE");
        Ok("CREATE TABLE m_" + x + " (id int64 PRIMARY KEY, k int64, rest decimal(18,2), "
           "note varchar(16)) HEAP");
        Ok("INSERT INTO k_" + x + " VALUES (1, 0, 100.00, 'a'), (2, 0, 50.00, 'b')");
        for (const std::string& body : bodies(x)) Ok(body);
        std::vector<std::string> replies;
        Session s;
        const std::uint64_t before = dispatcher_->template_parses_served();
        for (const std::string& call : calls(x)) {
            std::string reply = Do(call, &s).response;
            // The two runs name their own relations and templates.
            for (std::size_t at = reply.find("_" + x); at != std::string::npos;
                 at = reply.find("_" + x, at)) {
                reply.replace(at, 1 + x.size(), "_#");
            }
            // Nor is a taken key's page the call's answer.
            if (const std::size_t at = reply.find(" already present at page ");
                at != std::string::npos) {
                reply.erase(at, reply.find(" (byte", at) - at);
            }
            replies.push_back(std::move(reply));
            EXPECT_FALSE(s.in_explicit_txn()) << call;
        }
        (once ? served_once : served_each) = dispatcher_->template_parses_served() - before;
        (once ? lexed_once : lexed_each) =
            dispatcher_->template_calls_lexed_once() - lexed_before;
        // Which bodies a call lexes once for is the definition's.
        const std::uint64_t generation = boot_->catalog.template_generation_now();
        for (const auto& [name, lexes_once] : std::vector<std::pair<std::string, bool>>{
                 {"mv_", true}, {"cr_", true}, {"one_", false}, {"few_", false}}) {
            const auto held = dispatcher_->template_table().Find(name + x, generation);
            EXPECT_TRUE(held != nullptr && held->lexes_arguments_once == lexes_once) << name;
        }
        replies.push_back(Local("SELECT id, v, bal, note FROM k_" + x));
        replies.push_back(Local("SELECT id, a, b, amt FROM l_" + x));
        replies.push_back(Local("SELECT k, rest, note FROM m_" + x));
        return replies;
    };
    const std::vector<std::string> once = run("oo", true);
    const std::vector<std::string> each = run("ee", false);
    dispatcher_->set_template_arguments_lexed_once(true);
    ASSERT_EQ(once.size(), each.size());
    std::size_t refused = 0;
    for (std::size_t i = 0; i < once.size(); ++i) {
        EXPECT_EQ(once[i], each[i]) << "reply " << i;
        refused += once[i].rfind("ERR", 0) == 0 ? 1 : 0;
    }
    // The series is not all of one answer, and each way served as many
    // statements from their kept parses as the other.
    EXPECT_GE(refused, 6u);
    EXPECT_LE(refused, once.size() - 9);
    EXPECT_GT(served_once, 20u);
    EXPECT_EQ(served_once, served_each);
    // Each arm took its own path: the calls of `mv_` and `cr_` that reached
    // their body lexed at the head in the one, and no call did in the other.
    EXPECT_EQ(lexed_once, 15u);  // 18 calls of `mv_` and `cr_`, three refused at the head
    EXPECT_EQ(lexed_each, 0u);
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
    Ok("CREATE TABLE h (name varchar(16) PRIMARY KEY, v int64) BTREE");
    Ok("INSERT INTO h VALUES ('a', 1), ('b', 2)");
    Ok("CREATE TEMPLATE hashed (n varchar(16)) AS "
       "UPDATE h SET v = v + 1 WHERE name = $n RETURNING v INTO $now; "
       "UPDATE h SET v = v + $now WHERE name = $n; END");
    EXPECT_EQ(PlansOf("hashed"), "1,");
    EXPECT_EQ(Do("CALL hashed('a')").response, "CALLED hashed statements=2 rows=1,1");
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

// ---- TMPL-AB-001-S2: a keyed UPDATE run from its form, and its row handed on
//
// `exec/update_form.hpp` argues the rule; these cells pin it. The first is
// R2's own, on the products: what a form patches is what a compile of the
// new values gives, a value out of its site's class is not patched, and a
// place the compile rewrites or judges keeps no form.

class TemplateFormTest : public TemplateCarriageTest {
protected:
    void SetUp() override {
        TemplateCarriageTest::SetUp();
        Ok("CREATE TABLE f (id int64 PRIMARY KEY, v int64, n int64, s varchar(16), "
           "bal decimal(18,2), d date, c int32) BTREE");
    }

    // One UPDATE's compile as `UpdateParsed` makes it: `sql` with a `?` a
    // hole, bound with `literals`.
    struct Compiled {
        std::shared_ptr<const parser::BoundStatement> bound;
        parser::Statement statement;
        exec::UpdateForm::Parts parts;
        parser::UpdateStmt& stmt() { return std::get<parser::UpdateStmt>(statement); }
    };
    // `sql` with a `?` a hole, bound with `literals`.
    static void Bound(const std::string& sql, const std::vector<std::string>& literals,
                      std::shared_ptr<const parser::BoundStatement>* out) {
        auto kept = parser::KeptParse::Of(sql);
        ASSERT_TRUE(kept.has_value()) << sql;
        std::vector<parser::HoleValue> values;
        for (const std::string& literal : literals) {
            auto value = parser::HoleValueOfLiteral(literal);
            ASSERT_TRUE(value.ok()) << literal;
            values.push_back(std::move(value.value()));
        }
        auto bound = parser::Bind(std::make_shared<const parser::KeptParse>(std::move(*kept)),
                                  std::move(values), sql);
        ASSERT_TRUE(bound.ok()) << bound.status().message();
        *out = bound.value();
    }
    void Compile(const std::string& sql, const std::vector<std::string>& literals,
                 Compiled* out) {
        ASSERT_NO_FATAL_FAILURE(Bound(sql, literals, &out->bound));
        out->statement = out->bound->Materialize();
        parser::UpdateStmt& stmt = out->stmt();
        auto oid = boot_->catalog.FindTableOidByName(catalog::kNamespacePublic, stmt.table_name);
        ASSERT_TRUE(oid.ok()) << oid.status().message();
        auto access = boot_->catalog.InitTableAccess(oid.value());
        ASSERT_TRUE(access.ok()) << access.status().message();
        const catalog::TableAccess& ta = *access.value();
        exec::UpdateForm::Parts& parts = out->parts;
        const Status assigned =
            exec::CompileAssignments(ta, stmt.assignments, &parts.assignments);
        ASSERT_TRUE(assigned.ok()) << sql << ": " << assigned.message();
        exec::FillUpdateSlots(stmt.assignments, parts);
        auto filter = exec::CompileWhere(boot_->catalog, ta, stmt.table_name, stmt.where);
        ASSERT_TRUE(filter.ok()) << sql << ": " << filter.status().message();
        parts.filter = std::move(filter.value());
    }
    // The sites of `compiled`, or why none.
    std::optional<std::vector<exec::FormSite>> SitesOf(Compiled& compiled,
                                                               exec::FormDecline* why) {
        auto oid = boot_->catalog.FindTableOidByName(catalog::kNamespacePublic,
                                                     compiled.stmt().table_name);
        auto access = boot_->catalog.InitTableAccess(oid.value());
        return exec::UpdateSitesOf(*access.value(), compiled.stmt().assignments,
                                   compiled.stmt().where, compiled.parts, *compiled.bound, *why);
    }

    static bool Same(const parser::AstValue& a, const parser::AstValue& b) {
        return a.type == b.type && a.byte_offset == b.byte_offset && a.int_val == b.int_val &&
               a.str_val == b.str_val && a.raw_int_text == b.raw_int_text && a.scale == b.scale;
    }
    static bool Same(const exec::TypedSetExpr* a, const exec::TypedSetExpr* b) {
        if (a == nullptr || b == nullptr) return a == b;
        if (a->kind != b->kind || a->op != b->op || a->type.kind != b->type.kind ||
            a->type.type_val != b->type.type_val || a->type.len != b->type.len ||
            a->byte_offset != b->byte_offset || a->column_no != b->column_no ||
            a->function != b->function || a->places != b->places ||
            !Same(a->literal, b->literal) || a->args.size() != b->args.size() ||
            !Same(a->lhs.get(), b->lhs.get()) || !Same(a->rhs.get(), b->rhs.get())) {
            return false;
        }
        for (std::size_t i = 0; i < a->args.size(); ++i) {
            if (!Same(a->args[i].get(), b->args[i].get())) return false;
        }
        return true;
    }
    // Whether two compiles' products and the WHEREs they read are one.
    static bool Same(const exec::UpdateForm::Parts& a, const std::vector<parser::Condition>& wa,
                     const exec::UpdateForm::Parts& b, const std::vector<parser::Condition>& wb) {
        if (a.assignments.size() != b.assignments.size() || a.values.size() != b.values.size() ||
            a.assigned.size() != b.assigned.size() || a.expression_bytes != b.expression_bytes ||
            a.filter.residual.size() != b.filter.residual.size() ||
            a.filter.filter_columns != b.filter.filter_columns || wa.size() != wb.size()) {
            return false;
        }
        for (std::size_t i = 0; i < a.assignments.size(); ++i) {
            if (a.assignments[i].column_no != b.assignments[i].column_no ||
                a.assignments[i].key != b.assignments[i].key ||
                a.assignments[i].constant.has_value() != b.assignments[i].constant.has_value() ||
                !Same(a.assignments[i].expr.get(), b.assignments[i].expr.get()) ||
                (a.assignments[i].expr == nullptr && !Same(a.values[i], b.values[i]))) {
                return false;
            }
        }
        for (std::size_t i = 0; i < a.filter.residual.size(); ++i) {
            const exec::StepPredicate& x = a.filter.residual[i];
            const exec::StepPredicate& y = b.filter.residual[i];
            if (!(x.lhs == y.lhs) || x.op != y.op || x.rhs.kind != y.rhs.kind ||
                !Same(x.rhs.literal, y.rhs.literal)) {
                return false;
            }
        }
        for (std::size_t i = 0; i < wa.size(); ++i) {
            if (!Same(wa[i].val, wb[i].val) || !Same(wa[i].val_high, wb[i].val_high)) return false;
        }
        return true;
    }
    // A hole's value is one literal token (`parser::HoleValueOfLiteral`), a
    // signed number among them.
    static std::vector<parser::HoleValue> Values(const std::vector<std::string>& literals) {
        std::vector<parser::HoleValue> out;
        for (const std::string& literal : literals) {
            auto value = parser::HoleValueOfLiteral(literal);
            EXPECT_TRUE(value.ok()) << literal;
            out.push_back(value.ok() ? std::move(value.value()) : parser::HoleValue{});
        }
        return out;
    }

    // One INSERT's typing and fold as `InsertParsed` makes them, **for a row
    // that names every column of its relation in the schema's order alone**:
    // each `VALUES` expression typed for its column and folded into its
    // position, in the statement's order. The engine types against
    // `InsertTargetColumns`, which is the schema's columns only for such a
    // row; any other shape is the both-ways cells', through the engine.
    struct TypedInsert {
        std::shared_ptr<const parser::BoundStatement> bound;
        parser::Statement statement;
        std::vector<exec::InsertForm::Expression> typed;
        std::vector<parser::AstValue> row;
        Status folded;  // the first fold that failed, as the statement's refusal
        parser::InsertStmt& stmt() { return std::get<parser::InsertStmt>(statement); }
    };
    void TypeInsert(const std::string& sql, const std::vector<std::string>& literals,
                    TypedInsert* out) {
        ASSERT_NO_FATAL_FAILURE(Bound(sql, literals, &out->bound));
        out->statement = out->bound->Materialize();
        const parser::InsertStmt& stmt = out->stmt();
        auto oid = boot_->catalog.FindTableOidByName(catalog::kNamespacePublic, stmt.table_name);
        ASSERT_TRUE(oid.ok()) << oid.status().message();
        auto access = boot_->catalog.InitTableAccess(oid.value());
        ASSERT_TRUE(access.ok()) << access.status().message();
        const catalog::TableAccess& ta = *access.value();
        out->row = stmt.rows.front();
        for (const parser::InsertStmt::ValueExpr& v : stmt.value_exprs) {
            ASSERT_LT(v.col, ta.schema.columns.size()) << sql;
            auto typed = exec::TypeSetExpression(ta, *v.expr, ta.schema.columns[v.col]);
            ASSERT_TRUE(typed.ok()) << sql << ": " << typed.status().message();
            if (out->folded.ok()) {
                auto value = exec::EvaluateSetExpression(*typed.value(), {}, context_);
                if (!value.ok()) {
                    out->folded = value.status();
                } else {
                    value.value().byte_offset = v.expr->byte_offset;
                    out->row[v.col] = std::move(value.value());
                }
            }
            out->typed.push_back({v.col, v.expr->byte_offset, std::move(typed.value())});
        }
    }
    const exec::StatementContext context_{};

    // The NewOrder order line's shape (`tmpl-ab-001-s0-census.md` §1 item 5):
    // a key computed from two holes, `MOD` and a division of a hole, a cast
    // of a hole's substring times a hole, a concatenation, and two bare
    // values, one into a decimal and one into a narrower integer.
    static constexpr const char* kOrderLine =
        "INSERT INTO f VALUES (? * 100 + ?, MOD(?, 1000000), SUBSTRING(?, 1, 2)::int64 * ?, "
        "SUBSTRING(?, 2, 3) || ?, ?, '2026-01-02', ?)";

    // The NewOrder stock line's shape (`tmpl-ab-001-s0-census.md` §1 item 5):
    // holes inside a typed `CASE`, an arithmetic and a concatenation, a bare
    // literal into a narrower integer, and a WHERE of the key and a string.
    static constexpr const char* kStockLine =
        "UPDATE f SET v = CASE WHEN v - ? >= 10 THEN v - ? ELSE v - ? + 91 END, n = n + ?, "
        "s = s || ?, c = ? WHERE id = ? AND s = ?";
};

TEST_F(TemplateFormTest, AFormIsPatchedOnlyWhereItsCompileLeftTheValueAsWritten) {
    Compiled first;
    ASSERT_NO_FATAL_FAILURE(
        Compile(kStockLine, {"3", "3", "3", "1", "'ab'", "7", "5", "'x'"}, &first));
    exec::FormDecline why = exec::FormDecline::kShape;
    auto sites = SitesOf(first, &why);
    ASSERT_TRUE(sites.has_value());
    exec::UpdateForm form;
    form.parts = std::move(first.parts);
    form.where = std::move(first.stmt().where);
    form.sites = std::move(*sites);
    // Each hole stands at one place of the products but a WHERE hole, which
    // stands in the filter and in the WHERE the window is folded from.
    EXPECT_EQ(form.sites.size(), 10u);
    EXPECT_GT(exec::UpdateFormBytes(form), sizeof(exec::UpdateForm));

    // **Patched, it is the other values' compile**, value for value and
    // byte for byte of each marker.
    const std::vector<std::vector<std::string>> others = {
        {"3", "3", "3", "1", "'ab'", "7", "5", "'x'"},
        {"-40", "-40", "-40", "9223372036854775807", "''", "-1", "281474976710655", "'a b'"},
        {"40", "41", "42", "-9223372036854775808", "'x'", "0", "1", "'-1'"},
        {"0", "12", "0", "0", "'a longer string than sixteen bytes'", "'abc'", "1", "1.5"},
        {"7", "8", "9", "10", "'q'", "12.5", "2", "''"},
    };
    for (const auto& literals : others) {
        const auto values = Values(literals);
        ASSERT_TRUE(form.Admits(values)) << literals[5];
        form.Patch(values);
        Compiled fresh;
        ASSERT_NO_FATAL_FAILURE(Compile(kStockLine, literals, &fresh));
        EXPECT_TRUE(Same(form.parts, form.where, fresh.parts, fresh.stmt().where))
            << "patched with " << literals[0] << ", " << literals[4] << ", " << literals[7];
        // The assigned cells read the slots the patch wrote.
        for (std::size_t i = 0; i < form.parts.assigned.size(); ++i) {
            EXPECT_EQ(form.parts.assigned[i].value, &form.parts.values[i]);
        }
    }

    // **A value out of its site's class is not patched**: the compile is
    // what refuses it or reads it as another shape.
    const std::vector<std::pair<std::size_t, std::string>> out_of_class = {
        {6, "-1"},                    // the tuple key
        {6, "0"},
        {6, "281474976710656"},       // 2^48
        {6, "'5'"},
        {0, "'x'"},                   // an int64 operand
        {3, "9223372036854775808"},   // wrapped in the lexer
        {3, "1.5"},
        {4, "5"},                     // a varchar operand
        {4, "1.5"},                   // a numeric to the typer, a string to the lexer
        {7, "5"},                     // compared with a varchar column
    };
    for (const auto& [hole, literal] : out_of_class) {
        std::vector<std::string> literals = others[0];
        literals[hole] = literal;
        EXPECT_FALSE(form.Admits(Values(literals))) << "hole " << hole << " given " << literal;
    }
    // A bare literal is typed at the row's encode, whatever it is.
    {
        std::vector<std::string> literals = others[0];
        literals[5] = "'not a number'";
        EXPECT_TRUE(form.Admits(Values(literals)));
    }
}

TEST_F(TemplateFormTest, APlaceTheCompileRewritesOrJudgesKeepsNoForm) {
    Ok("CREATE TABLE fp (id int64 PRIMARY KEY, v int64) BTREE");
    Ok("CREATE TABLE fch (id int64 PRIMARY KEY, p int64 REFERENCES fp, v int64) BTREE");
    struct Cell {
        const char* sql;
        std::vector<std::string> literals;
        exec::FormDecline why;
    };
    const Cell cells[] = {
        // (T) a literal the compile rewrites: a decimal, a date.
        {"UPDATE f SET bal = bal - ? WHERE id = ?", {"1.50", "5"}, exec::FormDecline::kShape},
        {"UPDATE f SET n = 1 WHERE bal = ?", {"'1.50'"}, exec::FormDecline::kShape},
        {"UPDATE f SET n = 1 WHERE d = ?", {"'2026-01-01'"}, exec::FormDecline::kShape},
        {"UPDATE f SET bal = bal + ? WHERE id = 1", {"2"}, exec::FormDecline::kShape},
        // (S) a value the compile judges the range of, or keys a set by.
        {"UPDATE f SET n = 1 WHERE c = ?", {"5"}, exec::FormDecline::kShape},
        {"UPDATE f SET c = c + ? WHERE id = 1", {"5"}, exec::FormDecline::kShape},
        {"UPDATE f SET n = ? WHERE id IN (?, 2)", {"1", "5"}, exec::FormDecline::kShape},
        {"UPDATE f SET n = ? WHERE id = ? OR v = ?", {"1", "5", "6"},
         exec::FormDecline::kShape},
        // A key assignment moves its row.
        {"UPDATE f SET id = ? WHERE id = ?", {"6", "5"}, exec::FormDecline::kShape},
        // A foreign-key column's parent is hoisted from a constant the
        // compile folds: one whose fold fails for these values (and so
        // leaves none) would succeed for another call's.
        {"UPDATE fch SET p = ? WHERE id = ?", {"1", "5"}, exec::FormDecline::kShape},
        {"UPDATE fch SET p = ? / ? WHERE id = ?", {"1", "0", "5"},
         exec::FormDecline::kShape},
        // The build's own value out of its site's class: this call's alone.
        {"UPDATE f SET n = ? WHERE id = ?", {"1", "0"}, exec::FormDecline::kValue},
        {"UPDATE f SET n = ? WHERE id = ?", {"1", "-5"}, exec::FormDecline::kValue},
        {"UPDATE f SET n = n + ? WHERE id = ?", {"1", "281474976710656"},
         exec::FormDecline::kValue},
    };
    for (const Cell& cell : cells) {
        Compiled compiled;
        Compile(cell.sql, cell.literals, &compiled);
        if (HasFatalFailure()) {
            // A statement its compile refuses for these values is no cell
            // of this test's: the form never sees it.
            ADD_FAILURE() << "cell did not compile: " << cell.sql;
            return;
        }
        exec::FormDecline why = exec::FormDecline::kShape;
        EXPECT_FALSE(SitesOf(compiled, &why).has_value()) << cell.sql;
        EXPECT_EQ(why, cell.why) << cell.sql;
    }
    // And the plain forms keep one: no hole, a bare literal, a range.
    using Plain = std::pair<std::string, std::vector<std::string>>;
    for (const auto& [sql, literals] : std::vector<Plain>{
             {"UPDATE f SET n = n + 1 WHERE id = 1", {}},
             {"UPDATE f SET d = ? WHERE id = ?", {"'2026-01-01'", "5"}},
             {"UPDATE f SET n = n + ? WHERE id >= ? AND id <= ?", {"1", "2", "3"}},
             {"UPDATE f SET n = ? WHERE id BETWEEN ? AND ?", {"1", "2", "3"}},
         }) {
        Compiled compiled;
        ASSERT_NO_FATAL_FAILURE(Compile(sql, literals, &compiled));
        exec::FormDecline why = exec::FormDecline::kShape;
        EXPECT_TRUE(SitesOf(compiled, &why).has_value()) << sql;
    }
}

// **H1 and H2, both ways** (`[quiet-wrong]`): one series of calls over two
// relations of one content, one arm run from forms with its carried rows
// handed on and one compiled and read back as before, every reply compared
// byte for byte and the rows they left. The bodies hold the stock line's
// typed tree, bare literals, a value over its column's inline width, a
// decimal (which keeps no form), a window and a string walk, a carried name
// read by a second update, a SET expression that divides by a call's zero
// or overflows at its row, an integer the lexer wrapped and a bare literal
// its column refuses.
TEST_F(TemplateFormTest, AKeyedUpdateRunFromItsFormAnswersWhatItsCompileDoes) {
    const auto bodies = [](const std::string& x) {
        const std::string log =
            "INSERT INTO l_" + x + " (k, rest, tag) VALUES ($k, $rest, $tag); END";
        return std::vector<std::string>{
            "CREATE TEMPLATE st_" + x + " (k int64, q int64, r int64, t varchar(16)) AS "
            "UPDATE k_" + x + " SET v = CASE WHEN v - $q >= 10 THEN v - $q ELSE v - $q + 91 END, "
            "n = n + $q, c = c + $r, s = s || $t WHERE id = $k "
            "RETURNING v, s INTO $rest, $tag; " + log,
            "CREATE TEMPLATE bare_" + x + " (k int64, n int64, s varchar(16)) AS "
            "UPDATE k_" + x + " SET n = $n, w = $s WHERE id = $k "
            "RETURNING n, w INTO $rest, $tag; " + log,
            "CREATE TEMPLATE dec_" + x + " (k int64, amt decimal(18,2)) AS "
            "UPDATE k_" + x + " SET bal = bal - $amt WHERE id = $k "
            "RETURNING v, s INTO $rest, $tag; " + log,
            "CREATE TEMPLATE rng_" + x + " (lo int64, hi int64, n int64) AS "
            "UPDATE k_" + x + " SET n = n + $n WHERE id >= $lo AND id <= $hi; END",
            "CREATE TEMPLATE str_" + x + " (s varchar(16), n int64) AS "
            "UPDATE k_" + x + " SET c = $n WHERE s = $s; END",
            "CREATE TEMPLATE two_" + x + " (k int64, n int64) AS "
            "UPDATE k_" + x + " SET n = n + $n WHERE id = $k RETURNING n INTO $m; "
            "UPDATE k_" + x + " SET v = $m, c = c + $m WHERE id = $k; END",
            "CREATE TEMPLATE div_" + x + " (k int64, n int64) AS "
            "UPDATE k_" + x + " SET c = v / $n WHERE id = $k RETURNING c INTO $q; "
            "UPDATE k_" + x + " SET n = $q WHERE id = $k; END",
            "CREATE TEMPLATE wr_" + x + " (k int64, s varchar(8)) AS "
            "UPDATE k_" + x + " SET n = $s WHERE id = $k; END",
            "CREATE TEMPLATE ovf_" + x + " (k int64, n int64) AS "
            "UPDATE k_" + x + " SET n = n + $n WHERE id = $k; END",
        };
    };
    const auto calls = [](const std::string& x) {
        return std::vector<std::string>{
            "CALL st_" + x + "(1, 3, 0, 'x')",
            "CALL st_" + x + "(1, 3, 1, 'y')",
            "CALL st_" + x + "(2, 3, 0, '')",
            "CALL st_" + x + "(2, 1, 0, 'it''s')",
            "CALL st_" + x + "(9, 1, 0, 'z')",   // no row: the carried name finds none
            "CALL st_" + x + "(-1, 1, 0, 'z')",  // out of the key's class: compiled
            "CALL st_" + x + "(0, 1, 0, 'z')",
            "CALL st_" + x + "(3, -4, 2, 'q')",
            "CALL st_" + x + "(1, 3, 0, NULL)",
            "CALL st_" + x + "(1, NULL, 0, 'x')",
            "CALL st_" + x + "(1, 3, 0, 'x')",
            "CALL bare_" + x + "(1, 7, 'hello')",
            "CALL bare_" + x + "(2, -1, '')",
            "CALL bare_" + x + "(1, 8, 'a value that is over the sixteen bytes its cell holds "
            "inline, and so is spilled')",
            "CALL bare_" + x + "(3, 0, 'x')",
            "CALL bare_" + x + "(9, 1, 'x')",
            "CALL dec_" + x + "(1, 1.50)",
            "CALL dec_" + x + "(1, 2)",
            "CALL dec_" + x + "(2, 0.25)",
            "CALL rng_" + x + "(1, 2, 5)",
            "CALL rng_" + x + "(2, 3, 1)",
            "CALL rng_" + x + "(3, 1, 1)",
            "CALL rng_" + x + "(-5, 2, 1)",
            "CALL rng_" + x + "(1, 3, 0)",
            "CALL str_" + x + "('a', 4)",
            "CALL str_" + x + "('zz', 4)",
            "CALL str_" + x + "('', 1)",
            "CALL str_" + x + "('b', 6)",
            "CALL two_" + x + "(1, 2)",
            "CALL two_" + x + "(2, 3)",
            "CALL two_" + x + "(9, 1)",
            "CALL div_" + x + "(1, 5)",
            "CALL div_" + x + "(2, 0)",  // refused at its row, nothing handed on
            "CALL div_" + x + "(3, 4)",
            "CALL div_" + x + "(1, 0)",
            "CALL wr_" + x + "(1, 'abc')",
            "CALL wr_" + x + "(1, 'abc')",
            "CALL wr_" + x + "(2, '5')",
            "CALL ovf_" + x + "(1, 9223372036854775807)",
            "CALL ovf_" + x + "(1, 9223372036854775807)",
            "CALL ovf_" + x + "(2, 1)",
            "CALL ovf_" + x + "(2, 2)",
            "CALL ovf_" + x + "(2, 9223372036854775808)",  // wrapped: the compile's to refuse
            "CALL ovf_" + x + "(3, 3)",
        };
    };
    struct Counts {
        std::uint64_t served = 0;
        std::uint64_t compiles = 0;
        std::uint64_t handed = 0;
        std::uint64_t parses = 0;
    };
    const auto counts = [&] {
        return Counts{dispatcher_->template_forms_served(),
                      dispatcher_->template_form_compiles(),
                      dispatcher_->template_rows_handed_on(),
                      dispatcher_->template_parses_served()};
    };
    Counts by_form;
    Counts by_compile;
    const auto run = [&](const std::string& x, bool forms) {
        dispatcher_->set_template_forms_kept(forms);
        Ok("CREATE TABLE k_" + x + " (id int64 PRIMARY KEY, v int64, n int64, c int64, "
           "s varchar(16), w varchar(16), bal decimal(18,2)) BTREE");
        Ok("CREATE TABLE l_" + x + " (id int64 PRIMARY KEY, k int64, rest int64, "
           "tag varchar(16)) HEAP");
        Ok("INSERT INTO k_" + x + " VALUES (1, 50, 0, 0, 'a', 'w1', 100.00), "
           "(2, 5, 0, 0, 'b', 'w2', 50.00), (3, 20, 7, 0, 'a', 'w3', 1.00)");
        for (const std::string& body : bodies(x)) Ok(body);
        std::vector<std::string> replies;
        Session s;
        const Counts before = counts();
        for (const std::string& call : calls(x)) {
            std::string reply = Do(call, &s).response;
            // The two runs name their own relations and templates.
            for (std::size_t at = reply.find("_" + x); at != std::string::npos;
                 at = reply.find("_" + x, at)) {
                reply.replace(at, 1 + x.size(), "_#");
            }
            replies.push_back(std::move(reply));
            EXPECT_FALSE(s.in_explicit_txn()) << call;
        }
        const Counts after = counts();
        (forms ? by_form : by_compile) =
            Counts{after.served - before.served, after.compiles - before.compiles,
                   after.handed - before.handed, after.parses - before.parses};
        replies.push_back(Local("SELECT id, v, n, c, s, w, bal FROM k_" + x));
        replies.push_back(Local("SELECT k, rest, tag FROM l_" + x));
        return replies;
    };
    const std::vector<std::string> formed = run("ff", true);
    const std::vector<std::string> compiled = run("cc", false);
    dispatcher_->set_template_forms_kept(true);
    ASSERT_EQ(formed.size(), compiled.size());
    std::size_t refused = 0;
    for (std::size_t i = 0; i < formed.size(); ++i) {
        EXPECT_EQ(formed[i], compiled[i]) << "reply " << i;
        refused += formed[i].rfind("ERR", 0) == 0 ? 1 : 0;
    }
    // The series is not all of one answer.
    EXPECT_GE(refused, 8u) << "of " << formed.size();
    EXPECT_LE(refused, formed.size() - 20);
    // Each arm took its own path: one served from forms and handed rows on,
    // the other did neither; and each counted its statements' kept parses
    // as the other did.
    EXPECT_GE(by_form.served, 20u);
    EXPECT_GE(by_form.handed, 6u);
    EXPECT_GE(by_form.compiles, 8u);  // each body's first, and the values out of class
    EXPECT_EQ(by_compile.served, 0u);
    EXPECT_EQ(by_compile.handed, 0u);
    EXPECT_EQ(by_compile.compiles, 0u);
    EXPECT_EQ(by_form.parses, by_compile.parses);
}

// R1 for a form: served only under the reading of the catalog it was
// compiled under, and never for another definition of its name.
TEST_F(TemplateFormTest, AFormServesOnlyUnderTheCatalogItWasCompiledUnder) {
    Ok("CREATE TABLE fk (id int64 PRIMARY KEY, n int64, m int64) BTREE SPARE 2");
    Ok("CREATE TABLE fl (id int64 PRIMARY KEY, k int64, rest int64) HEAP");
    Ok("INSERT INTO fk VALUES (1, 0, 0), (2, 0, 0)");
    const std::string body =
        " (k int64, d int64) AS UPDATE fk SET n = n + $d WHERE id = $k RETURNING n INTO $rest; "
        "INSERT INTO fl (k, rest) VALUES ($k, $rest); END";
    Ok("CREATE TEMPLATE bump" + body);
    const auto served = [&] { return dispatcher_->template_forms_served(); };
    const auto compiles = [&] { return dispatcher_->template_form_compiles(); };
    const auto call = [&](int k, int d) {
        return Do("CALL bump(" + std::to_string(k) + ", " + std::to_string(d) + ")").response;
    };
    const std::string called = "CALLED bump statements=2 rows=1,1";
    std::uint64_t s0 = served();
    std::uint64_t c0 = compiles();
    // The body's two statements each keep a form (the `INSERT`'s since
    // TMPL-AB-001-S3), under the one reading.
    EXPECT_EQ(call(1, 1), called);  // builds
    EXPECT_EQ(served(), s0);
    EXPECT_EQ(compiles(), c0 + 2);
    EXPECT_EQ(dispatcher_->template_forms_held(), 2u);
    EXPECT_EQ(call(2, 5), called);  // served
    EXPECT_EQ(served(), s0 + 2);
    EXPECT_EQ(compiles(), c0 + 2);

    // **A DDL on another relation moves the instance's schema word**, and
    // no per-relation version stands for it (H6's second half, refuted for
    // a form): every form is dropped and built again by its next call.
    for (const char* ddl : {"CREATE TABLE elsewhere (id int64)", "CREATE INDEX fk_m ON fk (m)",
                            "ALTER TABLE fk ADD COLUMN z int64 NULL", "DROP TABLE elsewhere"}) {
        s0 = served();
        c0 = compiles();
        Ok(ddl);
        EXPECT_EQ(call(1, 1), called) << ddl;
        EXPECT_EQ(served(), s0) << ddl;
        EXPECT_EQ(compiles(), c0 + 2) << ddl;
        EXPECT_EQ(call(1, 1), called) << ddl;
        EXPECT_EQ(served(), s0 + 2) << ddl;
        EXPECT_EQ(dispatcher_->template_forms_held(), 2u) << ddl;
    }
    EXPECT_EQ(RowsOf("SELECT n FROM fk WHERE id = 1"), "9");
    EXPECT_EQ(RowsOf("SELECT n FROM fk WHERE id = 2"), "5");

    // **Another definition under the name has no form of the first's**: the
    // body subtracts now, and the first call after the re-create does.
    Ok("DROP TEMPLATE bump");
    Ok("CREATE TEMPLATE bump (k int64, d int64) AS "
       "UPDATE fk SET n = n - $d WHERE id = $k RETURNING n INTO $rest; "
       "INSERT INTO fl (k, rest) VALUES ($k, $rest); END");
    s0 = served();
    EXPECT_EQ(call(2, 5), called);
    EXPECT_EQ(served(), s0);
    EXPECT_EQ(call(2, 1), called);
    EXPECT_EQ(served(), s0 + 2);
    EXPECT_EQ(RowsOf("SELECT n FROM fk WHERE id = 2"), "-1");
    // Every carried value was the row's as its write left it.
    EXPECT_EQ(RowsOf("SELECT rest FROM fl WHERE k = 2"), "5\\n0\\n-1");
}

// R9: a form past its core's ceiling is not kept and its statement compiles
// at every call, as before; nothing is evicted to make room.
TEST_F(TemplateFormTest, AFormPastItsCoresCeilingIsNotKept) {
    Ok("CREATE TABLE fc (id int64 PRIMARY KEY, n int64) BTREE");
    Ok("INSERT INTO fc VALUES (1, 0)");
    Ok("CREATE TEMPLATE inc (k int64, d int64) AS "
       "UPDATE fc SET n = n + $d WHERE id = $k; END");
    Ok("CREATE TEMPLATE dbl (k int64) AS UPDATE fc SET n = n + n WHERE id = $k; END");
    const std::string inc = "CALLED inc statements=1 rows=1";
    dispatcher_->set_template_form_bytes_ceiling(64);
    const std::uint64_t served = dispatcher_->template_forms_served();
    for (int i = 0; i < 3; ++i) EXPECT_EQ(Do("CALL inc(1, 2)").response, inc);
    EXPECT_EQ(dispatcher_->template_forms_served(), served);
    EXPECT_EQ(dispatcher_->template_forms_held(), 0u);
    EXPECT_EQ(dispatcher_->template_form_bytes(), 0u);

    // Room for one: the first statement to compile takes it, the second
    // compiles at every call, and the first is not put out for it.
    dispatcher_->set_template_form_bytes_ceiling(exec::kFormBytesACore);
    EXPECT_EQ(Do("CALL inc(1, 2)").response, inc);
    const std::size_t one = dispatcher_->template_form_bytes();
    EXPECT_GT(one, sizeof(exec::UpdateForm));
    EXPECT_LT(one, std::size_t{16} << 10);
    dispatcher_->set_template_form_bytes_ceiling(one + 64);
    // The statement refused for the ceiling is the last one built to be
    // kept: its next call compiles and builds nothing.
    const std::uint64_t built = dispatcher_->template_form_compiles();
    for (int i = 0; i < 3; ++i) {
        EXPECT_EQ(Do("CALL dbl(1)").response, "CALLED dbl statements=1 rows=1");
    }
    EXPECT_EQ(dispatcher_->template_form_compiles(), built + 1);
    EXPECT_EQ(dispatcher_->template_forms_held(), 1u);
    EXPECT_EQ(dispatcher_->template_form_bytes(), one);
    EXPECT_EQ(Do("CALL inc(1, 2)").response, inc);
    EXPECT_EQ(dispatcher_->template_forms_served(), served + 1);
    dispatcher_->set_template_form_bytes_ceiling(exec::kFormBytesACore);
    // 6, 8, doubled three times to 64, then 66.
    EXPECT_EQ(RowsOf("SELECT n FROM fc WHERE id = 1"), "66");
}

// G2's bounds (`tmpl-ab-001-s0-census.md` §5.3), each on the served path.
TEST_F(TemplateFormTest, ACarriedRowIsHandedOnFromTheVersionItsWriteHeld) {
    Ok("CREATE TABLE fh (id int64 PRIMARY KEY, n int64, w varchar(16)) BTREE");
    Ok("CREATE TABLE fo (id int64 PRIMARY KEY, k int64, n int64, w varchar(16)) HEAP");
    Ok("INSERT INTO fh VALUES (1, 0, 'a'), (2, 0, 'b')");
    Ok("CREATE TEMPLATE note (k int64, d int64, s varchar(16)) AS "
       "UPDATE fh SET n = n + $d, w = $s WHERE id = $k RETURNING n, w INTO $n, $w; "
       "INSERT INTO fo (k, n, w) VALUES ($k, $n, $w); END");
    const std::string called = "CALLED note statements=2 rows=1,1";
    const std::string wide(200, 'w');
    const std::uint64_t handed = dispatcher_->template_rows_handed_on();
    // The first call compiles, and hands its row on from the form it made.
    EXPECT_EQ(Do("CALL note(1, 1, 'short')").response, called);
    EXPECT_EQ(dispatcher_->template_rows_handed_on(), handed + 1);
    // **A value over the inline width, appended by this row's own encode**,
    // is resolved from the image the write holds, under the leaf's hold.
    EXPECT_EQ(Do("CALL note(1, 2, '" + wide + "')").response, called);
    EXPECT_EQ(Do("CALL note(2, 5, '" + wide + "x')").response, called);
    EXPECT_EQ(Do("CALL note(1, 4, '')").response, called);
    EXPECT_EQ(dispatcher_->template_rows_handed_on(), handed + 4);
    EXPECT_EQ(RowsOf("SELECT k, n, w FROM fo"),
              "1,1,short\\n1,3," + wide + "\\n2,5," + wide + "x\\n1,7,");
    EXPECT_EQ(RowsOf("SELECT id, n, w FROM fh"), "1,7,\\n2,5," + wide + "x");

    // No row written: nothing is handed on and the call is refused as the
    // read-back's is.
    const std::uint64_t before = dispatcher_->template_rows_handed_on();
    const DispatchOutcome missed = Do("CALL note(9, 1, 'x')");
    EXPECT_EQ(missed.status.code(), StatusCode::kNotFound) << missed.response;
    EXPECT_EQ(dispatcher_->template_rows_handed_on(), before);

    // A client's `RETURNING` is the read-back's still: no call, no form.
    const std::uint64_t served = dispatcher_->template_forms_served();
    EXPECT_EQ(Do("UPDATE fh SET n = n + 1 WHERE id = 2 RETURNING n").response,
              "n\\n6\\nUPDATED 1");
    EXPECT_EQ(dispatcher_->template_forms_served(), served);
    EXPECT_EQ(dispatcher_->template_rows_handed_on(), before);
}

// H2's writer: a served statement that waited on a row carries the row as
// its own write left it, over the version the holder committed.
TEST_F(TemplateFormTest, AServedWriteThatWaitedCarriesTheRowItWrote) {
    Ok("CREATE TABLE fw (id int64 PRIMARY KEY, n int64) BTREE");
    Ok("CREATE TABLE fx (id int64 PRIMARY KEY, k int64, n int64) HEAP");
    Ok("INSERT INTO fw VALUES (1, 100), (2, 100)");
    Ok("CREATE TEMPLATE takes (k int64, d int64) AS "
       "UPDATE fw SET n = n - $d WHERE id = $k RETURNING n INTO $left; "
       "INSERT INTO fx (k, n) VALUES ($k, $left); END");
    EXPECT_EQ(Do("CALL takes(2, 1)").response, "CALLED takes statements=2 rows=1,1");
    const std::uint64_t served = dispatcher_->template_forms_served();
    const std::uint64_t handed = dispatcher_->template_rows_handed_on();
    Session holder;
    Ok("BEGIN", &holder);
    Ok("UPDATE fw SET n = n + 5 WHERE id = 1", &holder);
    Session caller;
    Started call = Start("CALL takes(1, 30)", caller);
    Pump(4);
    ASSERT_FALSE(*call.done) << call.out->response;
    RunAsync("COMMIT", holder);
    for (int i = 0; i < 64 && !*call.done; ++i) Pump(1);
    ASSERT_TRUE(*call.done);
    // Each dispatch of the waiting statement ran from the form, and the one
    // that wrote handed its row on: the run that parked wrote nothing and
    // left none.
    EXPECT_GE(dispatcher_->template_forms_served(), served + 2);
    ASSERT_EQ(call.out->response, "CALLED takes statements=2 rows=1,1");
    EXPECT_EQ(RowsOf("SELECT n FROM fw WHERE id = 1"), "75");
    EXPECT_EQ(RowsOf("SELECT n FROM fx WHERE k = 1"), "75")
        << "the log holds a value the row never committed";
    EXPECT_EQ(dispatcher_->template_rows_handed_on(), handed + 1);
}

// ---- TMPL-AB-001-S3: an INSERT ... VALUES run from its form -------------------
//
// `exec/insert_form.hpp` argues the rule; these cells pin it. First R2's own,
// on the products: a form patched and folded is the row a fresh typing and
// fold of the new values gives, a value out of its site's class is not
// patched, and a shape or a place the typer rewrites keeps no form.

TEST_F(TemplateFormTest, AnInsertsFormPatchedAndFoldedIsItsFreshTypingAndFold) {
    const std::vector<std::string> built_with = {"5", "3",  "3000007", "'12345'", "4",
                                                 "'abcdef'", "'x'", "1.50",    "7"};
    TypedInsert first;
    ASSERT_NO_FATAL_FAILURE(TypeInsert(kOrderLine, built_with, &first));
    exec::FormDecline why = exec::FormDecline::kValue;
    auto made = exec::MakeInsertForm(first.stmt(), std::move(first.typed), *first.bound, why);
    ASSERT_TRUE(made.has_value());
    exec::InsertForm form = std::move(*made);
    // Seven holes stand in typed trees and two are bare values of the row.
    EXPECT_EQ(form.sites.size(), 9u);
    EXPECT_EQ(form.expressions.size(), 4u);
    EXPECT_GT(exec::InsertFormBytes(form), sizeof(exec::InsertForm));

    // **Patched and folded, it is the other values' row**, value for value
    // and byte for byte of each marker, its trees the other values' typing -
    // and where a fold refuses, the refusal is the fresh fold's.
    const std::vector<std::vector<std::string>> others = {
        built_with,
        {"-40", "-1", "-9223372036854775807", "'0099'", "-3", "''", "''", "'1.5'", "'abc'"},
        // 7 times the fifth is the last int64.
        {"2814749767106", "56", "0", "'07'", "1317624576693539401", "'a b c'",
         "'a longer string than sixteen bytes'", "2", "-1"},
        {"0", "0", "12", "'ab'", "1", "'q'", "'its'", "0.01", "0"},  // 'ab' is no int64
        {"9223372036854775807", "1", "1", "'11'", "1", "'x'", "'y'", "1", "1"},  // the key overflows
        {"1", "2", "3", "'99'", "9223372036854775807", "'x'", "'y'", "1", "1"},  // the product does
    };
    std::size_t refused = 0;
    for (const auto& literals : others) {
        const auto values = Values(literals);
        ASSERT_TRUE(form.Admits(values)) << literals[0];
        form.Patch(values);
        const Status folded = form.Fold(context_);
        TypedInsert fresh;
        ASSERT_NO_FATAL_FAILURE(TypeInsert(kOrderLine, literals, &fresh));
        EXPECT_EQ(folded.code(), fresh.folded.code()) << literals[0];
        EXPECT_EQ(folded.message(), fresh.folded.message()) << literals[0];
        refused += folded.ok() ? 0 : 1;
        ASSERT_EQ(form.expressions.size(), fresh.typed.size());
        for (std::size_t i = 0; i < fresh.typed.size(); ++i) {
            EXPECT_EQ(form.expressions[i].col, fresh.typed[i].col);
            EXPECT_EQ(form.expressions[i].byte, fresh.typed[i].byte);
            EXPECT_TRUE(Same(form.expressions[i].typed.get(), fresh.typed[i].typed.get()))
                << "expression " << i << " patched with " << literals[0];
        }
        if (!folded.ok()) continue;
        const std::vector<parser::AstValue>& row = form.head.rows.front();
        ASSERT_EQ(row.size(), fresh.row.size());
        for (std::size_t c = 0; c < row.size(); ++c) {
            EXPECT_TRUE(Same(row[c], fresh.row[c]))
                << "column " << c << " patched with " << literals[0];
        }
    }
    EXPECT_EQ(refused, 3u);

    // **A value out of its site's class is not patched**: the typer is what
    // refuses it or reads it as another type.
    const std::vector<std::pair<std::size_t, std::string>> out_of_class = {
        {0, "'x'"},                   // an int64 operand
        {1, "1.5"},
        {2, "9223372036854775808"},   // wrapped in the lexer
        {3, "5"},                     // a varchar operand
        {6, "1.5"},                   // a numeric to the typer, a string to the lexer
    };
    for (const auto& [hole, literal] : out_of_class) {
        std::vector<std::string> literals = built_with;
        literals[hole] = literal;
        EXPECT_FALSE(form.Admits(Values(literals))) << "hole " << hole << " given " << literal;
    }
    // A bare value is typed at the row's encode, whatever it is.
    {
        std::vector<std::string> literals = built_with;
        literals[7] = "'not a number'";
        literals[8] = "9223372036854775808";
        EXPECT_TRUE(form.Admits(Values(literals)));
    }
}

TEST_F(TemplateFormTest, AnInsertsShapeOrAPlaceItsTyperRewritesKeepsNoForm) {
    using Cell = std::pair<std::string, std::vector<std::string>>;
    const std::string rest = ", 1, 2, 'a', 1.00, '2026-01-01', 3)";
    for (const auto& [sql, literals] : std::vector<Cell>{
             // (T) a hole the typer rewrites or judges: a decimal's, a
             // narrower integer's, a date's (a string the typer parses as
             // one), and `ROUND`'s places, which it reads and keeps no node
             // for.
             {"INSERT INTO f VALUES (?, 1, 2, 'a', 0 - ?, '2026-01-01', 3)", {"5", "2.50"}},
             {"INSERT INTO f VALUES (?, 1, 2, 'a', 1.00, '2026-01-01', ? + 1)", {"5", "2"}},
             {"INSERT INTO f VALUES (?, 1, 2, 'a', 1.00, COALESCE(?, '2026-01-01'), 3)",
              {"5", "'2026-01-02'"}},
             {"INSERT INTO f VALUES (?, 1, 2, 'a', ROUND(CAST(1.555 AS decimal(18,3)), ?), "
              "'2026-01-01', 3)",
              {"5", "2"}},
             // More than one row, and a conflict clause.
             {"INSERT INTO f VALUES (?" + rest + ", (?" + rest, {"5", "6"}},
             {"INSERT INTO f VALUES (?" + rest + " ON CONFLICT DO NOTHING", {"5"}},
             {"INSERT INTO f VALUES (?" + rest + " ON CONFLICT (id) DO UPDATE SET n = 1", {"5"}},
         }) {
        TypedInsert typed;
        TypeInsert(sql, literals, &typed);
        if (HasFatalFailure()) {
            ADD_FAILURE() << "cell did not type: " << sql;
            return;
        }
        exec::FormDecline why = exec::FormDecline::kValue;
        EXPECT_FALSE(
            exec::MakeInsertForm(typed.stmt(), std::move(typed.typed), *typed.bound, why)
                .has_value())
            << sql;
        EXPECT_EQ(why, exec::FormDecline::kShape) << sql;
    }
    // And the plain ones keep one: no hole, bare values alone, a column
    // list, and a cast of a string - its operand stays a `varchar` as
    // written and the cast runs at every fold.
    for (const auto& [sql, literals] : std::vector<Cell>{
             {"INSERT INTO f VALUES (1" + rest, {}},
             {"INSERT INTO f VALUES (?, ?, 2, ?, ?, ?, ?)",
              {"5", "1", "'a'", "1.50", "'2026-01-01'", "3"}},
             {"INSERT INTO f (id, v, n, s, bal, d, c) VALUES (? + 1" + rest, {"5"}},
             {"INSERT INTO f VALUES (?, 1, 2, 'a', 1.00, CAST(? AS date), 3)",
              {"5", "'2026-01-01'"}},
         }) {
        TypedInsert typed;
        ASSERT_NO_FATAL_FAILURE(TypeInsert(sql, literals, &typed));
        exec::FormDecline why = exec::FormDecline::kShape;
        EXPECT_TRUE(
            exec::MakeInsertForm(typed.stmt(), std::move(typed.typed), *typed.bound, why)
                .has_value())
            << sql;
    }
}

// **H3 and G2, both ways** (`[quiet-wrong]`): one series of calls over two
// sets of relations of one content, one arm run from forms with its carried
// rows handed on and one typed at every call and read back as before, every
// reply compared byte for byte and the rows they left. The bodies hold the
// order line's typed trees, a carried row read by a second insert - from a
// btree and from a heap with its key named and with its key issued - a
// decimal operand (which keeps no form), a conflict clause (none either), a
// fold that divides by a call's zero or overflows, a cast to a date and a
// bare value its column refuses; the calls a duplicate key, a key out of
// range, a cast that fails, an
// integer the lexer wrapped, a NULL - the key's among them - and a value
// over its column's inline width.
TEST_F(TemplateFormTest, AnInsertRunFromItsFormAnswersWhatItsTypingDoes) {
    const auto bodies = [](const std::string& x) {
        return std::vector<std::string>{
            "CREATE TEMPLATE line_" + x + " (o int64, i int64, s int64, v varchar(32), "
            "t varchar(64)) AS "
            "INSERT INTO o_" + x + " VALUES ($o * 100 + $i, MOD($s, 1000), "
            "SUBSTRING($v, 1, 2)::int64 * SUBSTRING($v, 3, 4)::int64, $t, "
            "SUBSTRING($v, 2, 3) || $t, 1.25) RETURNING id, b, w INTO $id, $b, $w; "
            "INSERT INTO g_" + x + " VALUES ($id, $o, $b, $w); END",
            "CREATE TEMPLATE hist_" + x + " (h int64, k int64, a varchar(16), b varchar(16)) AS "
            "INSERT INTO h_" + x + " VALUES ($h, $k, SUBSTRING($a || '    ' || $b, 1, 24)); END",
            "CREATE TEMPLATE iss_" + x + " (k int64, t varchar(24)) AS "
            "INSERT INTO h_" + x + " (k, t) VALUES ($k + 1, $t) "
            "RETURNING id, k, t INTO $id, $k2, $t2; "
            "INSERT INTO g_" + x + " VALUES ($id + 2000, $k2, $id, $t2); END",
            "CREATE TEMPLATE dt_" + x + " (k int64, s varchar(16)) AS "
            "INSERT INTO d_" + x + " VALUES ($k, CAST($s AS date), $k * 2) "
            "RETURNING id, n INTO $id, $n; "
            "INSERT INTO g_" + x + " VALUES ($id + 1000, $id, $n, 'd'); END",
            "CREATE TEMPLATE dec_" + x + " (k int64, amt decimal(18,2)) AS "
            "INSERT INTO o_" + x + " VALUES ($k, 1, 2, 'a', 'b', 0 - $amt); END",
            "CREATE TEMPLATE div_" + x + " (k int64, n int64) AS "
            "INSERT INTO o_" + x + " VALUES ($k, 100 / $n, 9223372036854775807 + $n - 1, "
            "'a', 'b', 0.00); END",
            "CREATE TEMPLATE conf_" + x + " (k int64) AS "
            "INSERT INTO o_" + x + " VALUES ($k, 1, 2, 'a', 'b', 0.00) ON CONFLICT DO NOTHING; "
            "END",
            "CREATE TEMPLATE bare_" + x + " (k int64, a int64, s varchar(64)) AS "
            "INSERT INTO o_" + x + " VALUES ($k, $a, 0, $s, 'w', 0.00) "
            "RETURNING a, s INTO $a2, $s2; "
            "INSERT INTO g_" + x + " VALUES ($k, $k, $a2, $s2); END",
            "CREATE TEMPLATE wr_" + x + " (k int64, s varchar(16)) AS "
            "INSERT INTO o_" + x + " VALUES ($k, $s, 0, 'a', 'b', 0.00); END",
        };
    };
    const auto calls = [](const std::string& x) {
        const std::string wide = "a value over the sixteen bytes its cell holds inline";
        return std::vector<std::string>{
            "CALL line_" + x + "(1, 1, 5000007, '1203450', 'tag')",
            "CALL line_" + x + "(1, 2, 12, '0100020', '')",
            "CALL line_" + x + "(1, 1, 1, '1203450', 'dup')",       // a duplicate key
            "CALL line_" + x + "(2, 3, 9, 'ab03450', 'x')",         // 'ab' is no int64
            "CALL line_" + x + "(0, 0, 9, '1203450', 'x')",         // the key 0
            "CALL line_" + x + "(-1, 5, 9, '1203450', 'x')",
            "CALL line_" + x + "(2814749767106, 56, 1, '1203450', 'x')",  // 2^48
            "CALL line_" + x + "(3, 1, -7, '9900990', 'neg')",
            "CALL line_" + x + "(3, 2, 7, '99', 'short')",
            "CALL line_" + x + "(4, 1, 7, NULL, 'x')",
            "CALL line_" + x + "(4, 1, 9223372036854775808, '1203450', 'x')",  // wrapped
            "CALL line_" + x + "(5, 1, 7, '1203450', '" + wide + "')",
            "CALL line_" + x + "(6, 1, 7, '1203450', 'it''s')",
            "CALL hist_" + x + "(1, 7, 'w1', 'd1')",
            "CALL hist_" + x + "(2, 7, '', 'a quote''s')",
            "CALL hist_" + x + "(1, 8, 'x', 'y')",  // a duplicate on a heap
            "CALL hist_" + x + "(0, 8, 'x', 'y')",
            "CALL hist_" + x + "(9, 8, 'sixteen bytes of', 'sixteen bytes of')",
            "CALL iss_" + x + "(1, 'a')",
            "CALL iss_" + x + "(2, 'b')",
            "CALL iss_" + x + "(9223372036854775807, 'c')",  // the fold overflows
            "CALL iss_" + x + "(3, '')",
            "CALL dec_" + x + "(50, 1.50)",
            "CALL dec_" + x + "(51, 2)",
            "CALL dec_" + x + "(50, 0.25)",
            "CALL div_" + x + "(60, 1)",
            "CALL div_" + x + "(61, 0)",  // the first expression refuses
            "CALL div_" + x + "(62, 2)",  // the second does
            "CALL div_" + x + "(63, 1)",
            "CALL div_" + x + "(64, 0)",
            "CALL conf_" + x + "(60)",
            "CALL conf_" + x + "(70)",
            "CALL conf_" + x + "(70)",
            "CALL bare_" + x + "(80, 5, 'hello')",
            "CALL bare_" + x + "(81, -1, '')",
            "CALL bare_" + x + "(82, 8, '" + wide + "')",
            "CALL bare_" + x + "(80, 1, 'dup')",
            "CALL bare_" + x + "(83, 0, 'x')",
            "CALL bare_" + x + "(NULL, 1, 'x')",  // no kept parse binds a NULL
            "CALL bare_" + x + "(84, 2, 'after')",
            "CALL dt_" + x + "(1, '2026-03-04')",
            "CALL dt_" + x + "(2, 'not a date')",
            "CALL dt_" + x + "(3, '2026-13-45')",
            "CALL dt_" + x + "(1, '2026-01-01')",  // a duplicate on a heap
            "CALL dt_" + x + "(4, '2025-12-31')",
            "CALL wr_" + x + "(90, 'abc')",
            "CALL wr_" + x + "(91, '5')",
            "CALL wr_" + x + "(92, 'abc')",
        };
    };
    struct Counts {
        std::uint64_t served = 0;
        std::uint64_t compiles = 0;
        std::uint64_t handed = 0;
        std::uint64_t parses = 0;
    };
    const auto counts = [&] {
        return Counts{dispatcher_->template_forms_served(),
                      dispatcher_->template_form_compiles(),
                      dispatcher_->template_rows_handed_on(),
                      dispatcher_->template_parses_served()};
    };
    Counts by_form;
    Counts by_typing;
    const auto run = [&](const std::string& x, bool forms) {
        dispatcher_->set_template_forms_kept(forms);
        Ok("CREATE TABLE o_" + x + " (id int64 PRIMARY KEY, a int64, b int64, s varchar(16), "
           "w varchar(16), bal decimal(18,2)) BTREE");
        Ok("CREATE TABLE h_" + x + " (id int64 PRIMARY KEY, k int64, t varchar(24)) HEAP");
        Ok("CREATE TABLE g_" + x + " (id int64 PRIMARY KEY, k int64, n int64, t varchar(16)) "
           "BTREE");
        Ok("CREATE TABLE d_" + x + " (id int64 PRIMARY KEY, d date, n int64) HEAP");
        for (const std::string& body : bodies(x)) Ok(body);
        std::vector<std::string> replies;
        Session s;
        const Counts before = counts();
        for (const std::string& call : calls(x)) {
            std::string reply = Do(call, &s).response;
            // The two runs name their own relations and templates, and a
            // duplicate names the page its key stands on.
            for (std::size_t at = reply.find("_" + x); at != std::string::npos;
                 at = reply.find("_" + x, at)) {
                reply.replace(at, 1 + x.size(), "_#");
            }
            if (const std::size_t at = reply.find(" page "); at != std::string::npos) {
                const std::size_t from = at + 6;
                const std::size_t end = reply.find_first_not_of("0123456789", from);
                reply.replace(from, (end == std::string::npos ? reply.size() : end) - from, "#");
            }
            replies.push_back(std::move(reply));
            EXPECT_FALSE(s.in_explicit_txn()) << call;
        }
        const Counts after = counts();
        (forms ? by_form : by_typing) =
            Counts{after.served - before.served, after.compiles - before.compiles,
                   after.handed - before.handed, after.parses - before.parses};
        replies.push_back(Local("SELECT id, a, b, s, w, bal FROM o_" + x + " ORDER BY id"));
        replies.push_back(Local("SELECT id, k, t FROM h_" + x + " ORDER BY id"));
        replies.push_back(Local("SELECT id, k, n, t FROM g_" + x + " ORDER BY id"));
        replies.push_back(Local("SELECT id, d, n FROM d_" + x + " ORDER BY id"));
        return replies;
    };
    const std::vector<std::string> formed = run("ff", true);
    const std::vector<std::string> typed = run("cc", false);
    dispatcher_->set_template_forms_kept(true);
    ASSERT_EQ(formed.size(), typed.size());
    std::size_t refused = 0;
    for (std::size_t i = 0; i < formed.size(); ++i) {
        EXPECT_EQ(formed[i], typed[i]) << "reply " << i;
        refused += formed[i].rfind("ERR", 0) == 0 ? 1 : 0;
    }
    // The series is not all of one answer.
    EXPECT_GE(refused, 12u) << "of " << formed.size();
    EXPECT_LE(refused, formed.size() - 20);
    // Each arm took its own path: one ran from forms and handed rows on,
    // the other did neither; and each counted its statements' kept parses
    // as the other did.
    EXPECT_GE(by_form.served, 30u);
    EXPECT_GE(by_form.handed, 12u);
    EXPECT_GE(by_form.compiles, 8u);
    EXPECT_EQ(by_typing.served, 0u);
    EXPECT_EQ(by_typing.handed, 0u);
    EXPECT_EQ(by_typing.compiles, 0u);
    EXPECT_EQ(by_form.parses, by_typing.parses);
}

// G2 for an `INSERT` (`tmpl-ab-001-s0-census.md` §5.4): the carried row is
// the bytes the row was placed as, a row over a tombstone included, and a
// client's `RETURNING` and a conflict clause's are the read-back's still.
TEST_F(TemplateFormTest, AnInsertsCarriedRowIsHandedOnFromTheRowItPlaced) {
    Ok("CREATE TABLE ip (id int64 PRIMARY KEY, n int64, w varchar(16)) BTREE");
    Ok("CREATE TABLE il (id int64 PRIMARY KEY, k int64, n int64, w varchar(16)) HEAP");
    Ok("CREATE TEMPLATE put (k int64, d int64, s varchar(64)) AS "
       "INSERT INTO ip VALUES ($k, $d * 2, $s) RETURNING id, n, w INTO $id, $n, $w; "
       "INSERT INTO il (k, n, w) VALUES ($id, $n, $w); END");
    const std::string called = "CALLED put statements=2 rows=1,1";
    const std::string wide(200, 'w');
    const std::uint64_t handed = dispatcher_->template_rows_handed_on();
    const std::uint64_t served = dispatcher_->template_forms_served();
    // The first call types, and hands its row on from the form it made.
    EXPECT_EQ(Do("CALL put(1, 1, 'short')").response, called);
    EXPECT_EQ(dispatcher_->template_rows_handed_on(), handed + 1);
    EXPECT_EQ(dispatcher_->template_forms_served(), served);
    // **A value over the inline width, appended by this row's own encode**,
    // is resolved from the bytes the row was placed as.
    EXPECT_EQ(Do("CALL put(2, 2, '" + wide + "')").response, called);
    // **Over a tombstone** (KEY-AA-001): the deleted key is free, and the
    // row placed over it is the one carried. The insert's own retire is off
    // for the call, so the tombstone is there when the row is placed.
    Ok("DELETE FROM ip WHERE id = 1");
    dispatcher_->SetRetireOnInsert(false);
    EXPECT_EQ(Do("CALL put(1, 5, 'again')").response, called);
    dispatcher_->SetRetireOnInsert(true);
    EXPECT_EQ(dispatcher_->template_rows_handed_on(), handed + 3);
    EXPECT_EQ(dispatcher_->template_forms_served(), served + 4);
    EXPECT_EQ(RowsOf("SELECT k, n, w FROM il"),
              "1,2,short\\n2,4," + wide + "\\n1,10,again");
    EXPECT_EQ(RowsOf("SELECT id, n, w FROM ip"), "1,10,again\\n2,4," + wide);

    // A row that is not placed hands nothing on: the call is refused as its
    // insert is, and its second statement does not run.
    const std::uint64_t before = dispatcher_->template_rows_handed_on();
    const DispatchOutcome duplicate = Do("CALL put(2, 1, 'x')");
    EXPECT_EQ(duplicate.status.code(), StatusCode::kAlreadyExists) << duplicate.response;
    EXPECT_EQ(dispatcher_->template_rows_handed_on(), before);
    EXPECT_EQ(RowsOf("SELECT COUNT(*) FROM il"), "3");

    // A client's `RETURNING` is the read-back's still: no call, no form.
    const std::uint64_t now_served = dispatcher_->template_forms_served();
    EXPECT_EQ(Do("INSERT INTO ip VALUES (7, 1, 'c') RETURNING n, w").response.rfind(
                  "n,w\\n1,c\\nINSERTED oid=", 0),
              0u);
    EXPECT_EQ(dispatcher_->template_forms_served(), now_served);
    EXPECT_EQ(dispatcher_->template_rows_handed_on(), before);
}

// A served `INSERT` that waited on its key's undecided insert, while another
// call ran the same statement from the same form with other values: every
// dispatch of the waiting statement patches and folds the form again, so the
// row it places and the row it carries are its own call's.
TEST_F(TemplateFormTest, AServedInsertThatWaitedPlacesAndCarriesItsOwnCallsRow) {
    Ok("CREATE TABLE iw (id int64 PRIMARY KEY, n int64) BTREE");
    Ok("CREATE TABLE ix (id int64 PRIMARY KEY, k int64, n int64) HEAP");
    Ok("CREATE TEMPLATE putw (k int64, d int64) AS "
       "INSERT INTO iw VALUES ($k, $d * 2) RETURNING n INTO $n; "
       "INSERT INTO ix (k, n) VALUES ($k, $n); END");
    const std::string called = "CALLED putw statements=2 rows=1,1";
    EXPECT_EQ(Do("CALL putw(5, 1)").response, called);
    const std::uint64_t served = dispatcher_->template_forms_served();
    const std::uint64_t handed = dispatcher_->template_rows_handed_on();
    Session holder;
    Ok("BEGIN", &holder);
    Ok("INSERT INTO iw VALUES (1, 100)", &holder);
    Session caller;
    Started call = Start("CALL putw(1, 30)", caller);
    Pump(4);
    ASSERT_FALSE(*call.done) << call.out->response;
    // Another call's values go through the same form while the first waits.
    Session other;
    Started between = Start("CALL putw(2, 7)", other);
    for (int i = 0; i < 64 && !*between.done; ++i) Pump(1);
    ASSERT_TRUE(*between.done);
    EXPECT_EQ(between.out->response, called);
    ASSERT_FALSE(*call.done) << call.out->response;
    RunAsync("ROLLBACK", holder);
    for (int i = 0; i < 64 && !*call.done; ++i) Pump(1);
    ASSERT_TRUE(*call.done);
    ASSERT_EQ(call.out->response, called);
    EXPECT_GE(dispatcher_->template_forms_served(), served + 4);
    EXPECT_EQ(dispatcher_->template_rows_handed_on(), handed + 2);
    EXPECT_EQ(RowsOf("SELECT id, n FROM iw"), "1,60\\n2,14\\n5,2");
    EXPECT_EQ(RowsOf("SELECT n FROM ix WHERE k = 1"), "60")
        << "the carried row is another call's";
    EXPECT_EQ(RowsOf("SELECT k, n FROM ix"), "5,2\\n2,14\\n1,60");
}

// **The consumers' bodies as written** (`tools/tmpl_ab_001_s0_premise.py`,
// the perf archive's templates at its `c52b168`): every `UPDATE` and every
// `INSERT` of a NewOrder, a Payment and a Delivery keeps a form, a second
// call runs each from it, and the calls answer and leave what the same calls
// do with no form kept.
// ---- TMPL-AB-001-S4: a call's point read kept as its chain --------------------

// H8's one kind `mixed` holds, both ways: one series of calls whose bodies
// read a row by its key, run from kept chains and run compiled, every reply
// equal. The chain is EU's (`exec/kept_chain.hpp`) in a slot of the core's
// forms; what it is rebound with is R2's - an integer of the key's range, or
// of an `int64` column - and every other value and shape compiles.
TEST_F(TemplateFormTest, ACallsPointReadRunFromItsKeptChainAnswersWhatItsCompileDoes) {
    const auto bodies = [](const std::string& x) {
        return std::vector<std::string>{
            "CREATE TEMPLATE pt_" + x + " (k int64) AS SELECT n, s FROM p_" + x +
                " WHERE id = $k; END",
            "CREATE TEMPLATE res_" + x + " (k int64, n int64) AS SELECT s FROM p_" + x +
                " WHERE id = $k AND n = $n; END",
            "CREATE TEMPLATE str_" + x + " (k int64, s varchar(16)) AS SELECT n FROM p_" + x +
                " WHERE id = $k AND s = $s; END",
            "CREATE TEMPLATE ari_" + x + " (k int64) AS SELECT n FROM p_" + x +
                " WHERE id = $k + 1; END",
            "CREATE TEMPLATE heap_" + x + " (k int64) AS SELECT n FROM h_" + x +
                " WHERE id = $k; END",
            "CREATE TEMPLATE upd_" + x + " (k int64, d int64) AS UPDATE p_" + x +
                " SET n = n + $d WHERE id = $k; SELECT n, s FROM p_" + x + " WHERE id = $k; END",
            "CREATE TEMPLATE jn_" + x + " (k int64) AS SELECT p_" + x + ".n, h_" + x +
                ".n FROM p_" + x + " JOIN h_" + x + " ON h_" + x + ".id = p_" + x +
                ".id WHERE p_" + x + ".id = $k; END",
            // The key is a carried name's value, bound where the read is
            // dispatched.
            "CREATE TEMPLATE car_" + x + " (k int64) AS UPDATE p_" + x +
                " SET n = n + 0 WHERE id = $k RETURNING id INTO $m; SELECT n FROM h_" + x +
                " WHERE id = $m; END",
            // The statement's own clause, strict: a key no lookup takes is
            // refused, a kept chain or none.
            "CREATE TEMPLATE strict_" + x + " (k int64) AS SELECT n FROM p_" + x +
                " WHERE id = $k PLAN STRICT (ACCESS p_" + x + " TUPLE_KEY); END",
        };
    };
    const auto calls = [](const std::string& x) {
        return std::vector<std::string>{
            "CALL pt_" + x + "(1)",
            "CALL pt_" + x + "(2)",
            "CALL pt_" + x + "(9)",                    // no row
            "CALL pt_" + x + "(0)",                    // out of the key's class: compiled
            "CALL pt_" + x + "(-1)",
            "CALL pt_" + x + "(281474976710656)",      // 2^48
            "CALL pt_" + x + "(9223372036854775808)",  // wrapped in the lexer
            "CALL pt_" + x + "(NULL)",
            "CALL pt_" + x + "(3)",
            "CALL res_" + x + "(1, 10)",
            "CALL res_" + x + "(1, 11)",
            "CALL res_" + x + "(2, 20)",
            "CALL res_" + x + "(2, -20)",
            "CALL res_" + x + "(3, 9223372036854775808)",
            "CALL res_" + x + "(3, 30)",
            "CALL str_" + x + "(1, 'a')",
            "CALL str_" + x + "(1, 'b')",
            "CALL str_" + x + "(2, 'b')",
            "CALL ari_" + x + "(0)",
            "CALL ari_" + x + "(1)",
            "CALL ari_" + x + "(2)",
            "CALL ari_" + x + "(-1)",
            "CALL heap_" + x + "(1)",
            "CALL heap_" + x + "(2)",
            "CALL heap_" + x + "(7)",
            "CALL upd_" + x + "(1, 5)",  // the read answers the call's own write
            "CALL upd_" + x + "(1, 2)",
            "CALL upd_" + x + "(3, 1)",
            "CALL upd_" + x + "(9, 1)",
            "CALL jn_" + x + "(1)",
            "CALL jn_" + x + "(2)",
            "CALL jn_" + x + "(3)",
            "CALL car_" + x + "(1)",
            "CALL car_" + x + "(2)",
            "CALL car_" + x + "(3)",  // the carried key finds no row
            "CALL strict_" + x + "(1)",
            "CALL strict_" + x + "(2)",
            "CALL strict_" + x + "(-1)",  // `PlanUnmet`, with the chain kept
            "CALL strict_" + x + "(3)",
            "CALL pt_" + x + "(1)",
        };
    };
    struct Counts {
        std::uint64_t served = 0;
        std::uint64_t compiles = 0;
        std::uint64_t parses = 0;
        std::uint64_t named = 0;  // EU's own count, a named statement's
        std::size_t held = 0;
    };
    const auto counts = [&] {
        return Counts{dispatcher_->template_forms_served(), dispatcher_->template_form_compiles(),
                      dispatcher_->template_parses_served(), dispatcher_->kept_chains_served(),
                      dispatcher_->template_forms_held()};
    };
    Counts by_chain;
    Counts by_compile;
    const auto run = [&](const std::string& x, bool forms) {
        dispatcher_->set_template_forms_kept(forms);
        Ok("CREATE TABLE p_" + x + " (id int64 PRIMARY KEY, n int64, s varchar(16)) BTREE");
        Ok("CREATE TABLE h_" + x + " (id int64 PRIMARY KEY, n int64) HEAP");
        Ok("INSERT INTO p_" + x + " VALUES (1, 10, 'a'), (2, 20, 'b'), (3, 30, 'c')");
        Ok("INSERT INTO h_" + x + " VALUES (1, 100), (2, 200)");
        for (const std::string& body : bodies(x)) Ok(body);
        std::vector<std::string> replies;
        Session s;
        const Counts before = counts();
        for (const std::string& call : calls(x)) {
            std::string reply = Do(call, &s).response;
            for (std::size_t at = reply.find("_" + x); at != std::string::npos;
                 at = reply.find("_" + x, at)) {
                reply.replace(at, 1 + x.size(), "_#");
            }
            replies.push_back(std::move(reply));
            EXPECT_FALSE(s.in_explicit_txn()) << call;
        }
        const Counts after = counts();
        (forms ? by_chain : by_compile) =
            Counts{after.served - before.served, after.compiles - before.compiles,
                   after.parses - before.parses, after.named - before.named,
                   after.held - before.held};
        replies.push_back(Local("SELECT id, n, s FROM p_" + x));
        return replies;
    };
    const std::vector<std::string> chained = run("rf", true);
    const std::vector<std::string> compiled = run("rc", false);
    dispatcher_->set_template_forms_kept(true);
    ASSERT_EQ(chained.size(), compiled.size());
    std::size_t refused = 0;
    std::size_t unmet = 0;
    std::size_t with_a_row = 0;
    for (std::size_t i = 0; i < chained.size(); ++i) {
        EXPECT_EQ(chained[i], compiled[i]) << "reply " << i;
        refused += chained[i].rfind("ERR", 0) == 0 ? 1 : 0;
        unmet += chained[i].find("PLAN STRICT") != std::string::npos ? 1 : 0;
        with_a_row += chained[i].find("rows=1") != std::string::npos ? 1 : 0;
    }
    // The series is not all of one answer, and the strict clause refused its
    // one call.
    EXPECT_GE(refused, 2u) << "of " << chained.size();
    EXPECT_EQ(unmet, 1u);
    EXPECT_GE(with_a_row, 16u) << "of " << chained.size();
    // Each arm took its own path. Kept: `pt`, `res`, `heap` and `strict`'s
    // reads and `upd`'s and `car`'s two statements each - not `str`'s (a
    // `varchar` compared with a hole), `ari`'s (a key the bind folded: no
    // hole's byte stands in the chain) or `jn`'s (two relations).
    EXPECT_EQ(by_chain.held, 8u);
    // Served: `pt` 2, 9, 3 and 1 - the chain kept through the four keys out
    // of its class between them; `res` (1, 11), (2, 20), (2, -20), (3, 30);
    // `heap` 2 and 7; `upd`'s and `car`'s later calls, two statements each;
    // `strict` 2 and 3.
    EXPECT_EQ(by_chain.served, 22u);
    EXPECT_GE(by_chain.compiles, 12u);  // each first, and the values out of class
    EXPECT_EQ(by_compile.served, 0u);
    EXPECT_EQ(by_compile.compiles, 0u);
    EXPECT_EQ(by_chain.parses, by_compile.parses);
    // A call's chain is its core's forms', never a named statement's count.
    EXPECT_EQ(by_chain.named, 0u);
    EXPECT_EQ(by_compile.named, 0u);
}

// R2 and R1 for a point read's chain, count by count: a key out of its class
// compiles and leaves the chain for the next call; the chain is served under
// the catalog it was compiled under alone and for its own definition alone;
// past the core's ceiling none is kept; and none is kept or served while an
// administrator's plan is enabled or a view exists in the instance (EU's
// rules, unchanged).
TEST_F(TemplateFormTest, ACallsKeptChainServesOnlyItsClassItsCatalogAndItsDefinition) {
    Ok("CREATE TABLE rp (id int64 PRIMARY KEY, n int64, m int64) BTREE SPARE 2");
    // No value is another's prefix: a reply is searched for its row.
    Ok("INSERT INTO rp VALUES (1, 10, 41), (2, 20, 42), (3, 30, 43)");
    Ok("CREATE TEMPLATE rd (k int64) AS SELECT n FROM rp WHERE id = $k; END");
    const auto served = [&] { return dispatcher_->template_forms_served(); };
    const auto compiles = [&] { return dispatcher_->template_form_compiles(); };
    const auto held = [&] { return dispatcher_->template_forms_held(); };
    // The reply's rows and its `CALLED` line, the row first.
    const auto call = [&](const std::string& k) { return Do("CALL rd(" + k + ")").response; };
    const auto answers = [&](const std::string& k, const std::string& value) {
        const std::string reply = call(k);
        const bool row = reply.find("\\n" + value) != std::string::npos;
        const bool counted = reply.find("CALLED rd statements=1 rows=1") != std::string::npos;
        return row && counted;
    };
    const auto no_row = [&](const std::string& k) {
        return call(k).find("CALLED rd statements=1 rows=0") != std::string::npos;
    };
    std::uint64_t s0 = served();
    std::uint64_t c0 = compiles();
    EXPECT_TRUE(answers("1", "10"));  // builds
    EXPECT_EQ(served(), s0);
    EXPECT_EQ(compiles(), c0 + 1);
    EXPECT_EQ(held(), 1u);
    const std::size_t one = dispatcher_->template_form_bytes();
    EXPECT_GT(one, sizeof(exec::Step));
    EXPECT_LT(one, std::size_t{8} << 10);
    EXPECT_TRUE(answers("2", "20"));  // served
    EXPECT_EQ(served(), s0 + 1);
    EXPECT_EQ(compiles(), c0 + 1);

    // **R2**: a key outside `[1, 2^48 - 1]` is no lookup's - the compile's
    // to answer - and the chain stays for the next call's.
    for (const char* k : {"0", "-7", "281474976710656"}) {
        EXPECT_TRUE(no_row(k)) << k;
        EXPECT_EQ(served(), s0 + 1) << k;
        EXPECT_EQ(held(), 1u) << k;
    }
    EXPECT_EQ(compiles(), c0 + 4);
    EXPECT_TRUE(answers("3", "30"));
    EXPECT_EQ(served(), s0 + 2);
    EXPECT_EQ(dispatcher_->template_form_bytes(), one);

    // **R1**: a DDL on another relation moves the schema word, and the chain
    // is compiled again by its next call.
    for (const char* ddl : {"CREATE TABLE rp_else (id int64)", "CREATE INDEX rp_m ON rp (m)",
                            "ALTER TABLE rp ADD COLUMN z int64 NULL", "DROP TABLE rp_else"}) {
        s0 = served();
        c0 = compiles();
        Ok(ddl);
        EXPECT_TRUE(answers("1", "10")) << ddl;
        EXPECT_EQ(served(), s0) << ddl;
        EXPECT_EQ(compiles(), c0 + 1) << ddl;
        EXPECT_TRUE(answers("2", "20")) << ddl;
        EXPECT_EQ(served(), s0 + 1) << ddl;
        EXPECT_EQ(held(), 1u) << ddl;
    }
    // **A `REPLAN` makes another definition, which has no chain of the
    // first's**: under the clause given the read is a walk, which keeps none.
    EXPECT_EQ(Do("ALTER TEMPLATE rd REPLAN STATEMENT 1 PLAN (ACCESS rp SCAN)").response,
              "ALTERED TEMPLATE name=rd revision=2 plans=1");
    s0 = served();
    EXPECT_TRUE(answers("1", "10"));
    EXPECT_TRUE(answers("2", "20"));
    EXPECT_EQ(served(), s0);
    EXPECT_EQ(held(), 0u);

    // **Another definition under the name has no chain of the first's.**
    Ok("DROP TEMPLATE rd");
    Ok("CREATE TEMPLATE rd (k int64) AS SELECT m FROM rp WHERE id = $k; END");
    s0 = served();
    EXPECT_TRUE(answers("1", "41"));
    EXPECT_EQ(served(), s0);
    EXPECT_TRUE(answers("2", "42"));
    EXPECT_EQ(served(), s0 + 1);

    // **While an administrator's plan is enabled no chain is kept or
    // served**, whatever shape the plan is for.
    Ok("CREATE PLAN rp_scan FOR SELECT n FROM rp WHERE m = 7 VARIANT a ELSE ORDER (rp) "
       "ACCESS rp SCAN");
    s0 = served();
    EXPECT_TRUE(answers("1", "41"));
    EXPECT_TRUE(answers("2", "42"));
    EXPECT_EQ(served(), s0);
    Ok("DROP PLAN rp_scan");
    EXPECT_TRUE(answers("1", "41"));
    EXPECT_TRUE(answers("2", "42"));
    EXPECT_GE(served(), s0 + 1);

    // **R9**: past the core's ceiling no chain is kept, and the statement
    // compiles at every call.
    Ok("CREATE TABLE rp_stamp (id int64)");  // empties the core's forms
    dispatcher_->set_template_form_bytes_ceiling(sizeof(exec::Step));
    s0 = served();
    for (const char* k : {"1", "2", "3"}) EXPECT_TRUE(answers(k, std::string("4") + k)) << k;
    EXPECT_EQ(served(), s0);
    EXPECT_EQ(held(), 0u);
    EXPECT_LT(dispatcher_->template_form_bytes(), sizeof(exec::Step));
    dispatcher_->set_template_form_bytes_ceiling(exec::kFormBytesACore);
    Ok("DROP TABLE rp_stamp");
    EXPECT_TRUE(answers("1", "41"));
    EXPECT_TRUE(answers("2", "42"));
    EXPECT_EQ(served(), s0 + 1);

    // **While a view exists in the instance no chain is kept or served**, as
    // a named statement's is not: the last step, since a view once seen
    // keeps the gate closed for the volume's life.
    Ok("CREATE VIEW rp_v AS SELECT id, n FROM rp WHERE n >= 20");
    s0 = served();
    EXPECT_TRUE(answers("1", "41"));
    EXPECT_TRUE(answers("2", "42"));
    EXPECT_EQ(served(), s0);
}

TEST_F(TemplateFormTest, TheConsumersBodiesAsWrittenKeepAFormForEveryWrite) {
    const auto addr = [](const std::string& p) {
        return p + "_street_1 varchar(20), " + p + "_street_2 varchar(20), " + p +
               "_city varchar(20), " + p + "_state varchar(16), " + p + "_zip varchar(16)";
    };
    std::string stock_dists;
    for (int i = 1; i <= 10; ++i) {
        stock_dists += std::string("s_dist_") + (i < 10 ? "0" : "") + std::to_string(i) +
                       " varchar(24), ";
    }
    const std::vector<std::string> schema = {
        "CREATE TABLE oc_warehouse (w_id int64 PRIMARY KEY, w_name varchar(16), " + addr("w") +
            ", w_tax int64, w_ytd int64) BTREE",
        "CREATE TABLE oc_district (d_key int64 PRIMARY KEY, d_w_id int64, d_id int64, "
        "d_name varchar(16), " + addr("d") + ", d_tax int64, d_ytd int64, d_next_o_id int64) BTREE",
        "CREATE TABLE oc_customer (c_key int64 PRIMARY KEY, c_d_key int64, c_id int64, "
        "c_first varchar(16), c_middle varchar(16), c_last varchar(16), " + addr("c") +
            ", c_phone varchar(16), c_since int64, c_credit varchar(16), c_credit_lim int64, "
            "c_discount int64, c_balance int64, c_ytd_payment int64, c_payment_cnt int64, "
            "c_delivery_cnt int64, c_data varchar(500)) BTREE",
        "CREATE TABLE oc_history (h_id int64 PRIMARY KEY, h_c_key int64, h_d_key int64, "
        "h_date int64, h_amount int64, h_data varchar(24)) HEAP",
        "CREATE TABLE oc_new_order (no_key int64 PRIMARY KEY, no_d_key int64, no_o_id int64) BTREE",
        "CREATE TABLE oc_orders (o_key int64 PRIMARY KEY, o_d_key int64, o_id int64, "
        "o_c_key int64, o_entry_d int64, o_carrier_id int64, o_ol_cnt int64, o_all_local int64) "
        "BTREE",
        "CREATE TABLE oc_order_line (ol_key int64 PRIMARY KEY, ol_o_key int64, ol_o_id int64, "
        "ol_number int64, ol_i_id int64, ol_supply_w_id int64, ol_s_key int64, "
        "ol_delivery_d int64, ol_quantity int64, ol_amount int64, ol_dist_info varchar(24)) BTREE",
        "CREATE TABLE oc_stock (s_key int64 PRIMARY KEY, s_w_id int64, s_i_id int64, "
        "s_quantity int64, " + stock_dists +
            "s_ytd int64, s_order_cnt int64, s_remote_cnt int64, s_data varchar(50)) BTREE",
        "CREATE INDEX oc_orders_cust ON oc_orders (o_c_key)",
        "CREATE INDEX oc_customer_name ON oc_customer (c_d_key, c_last, c_first)",
    };
    const std::vector<std::string> tables = {"oc_warehouse", "oc_district", "oc_customer",
                                             "oc_history",   "oc_new_order", "oc_orders",
                                             "oc_order_line", "oc_stock"};
    const auto field = [](int at, int n) {
        return "SUBSTRING($v," + std::to_string(at) + "," + std::to_string(n) + ")::int64";
    };
    constexpr int kLines = 5;
    std::string no_params = "dk int64, v varchar(200)";
    std::string no_body =
        "UPDATE oc_district SET d_next_o_id=d_next_o_id+1 WHERE d_key=$dk "
        "RETURNING d_next_o_id INTO $nx;\n"
        "INSERT INTO oc_orders VALUES($dk*10000000+$nx-1,$dk,$nx-1," + field(1, 12) +
        ",2000000,0," + std::to_string(kLines) + "," + field(13, 1) +
        ") RETURNING o_key,o_id INTO $o,$oi;\n"
        "INSERT INTO oc_new_order VALUES($o,$dk,$oi);";
    for (int i = 1; i <= kLines; ++i) {
        const std::string n = std::to_string(i);
        const int at = 20 + (i - 1) * 9;
        const std::string q = field(at, 2);
        const std::string p = field(at + 2, 6);
        const std::string r = field(at + 8, 1);
        no_params += ", s" + n + " int64";
        no_body += "\nUPDATE oc_stock SET s_quantity=s_quantity-" + q + "+CASE WHEN s_quantity>=" +
                   q + "+10 THEN 0 ELSE 91 END,s_ytd=s_ytd+" + q +
                   ",s_order_cnt=s_order_cnt+1,s_remote_cnt=s_remote_cnt+" + r +
                   " WHERE s_key=$s" + n + " RETURNING s_dist_01 INTO $d" + n + ";";
        no_body += "\nINSERT INTO oc_order_line VALUES($o*100+" + n + ",$o,$oi," + n + ",MOD($s" +
                   n + ",1000000),$s" + n + "/1000000,$s" + n + ",0," + q + "," + q + "*" + p +
                   ",$d" + n + ");";
    }
    const std::string new_order =
        "CREATE TEMPLATE oc_no_l5_d1 (" + no_params + ") AS\n" + no_body + "\nEND";
    const std::string payment =
        "CREATE TEMPLATE oc_pay (w int64, dk int64, ck int64, amt int64, hid int64, "
        "bc varchar(100)) AS\n"
        "  UPDATE oc_warehouse SET w_ytd = w_ytd + $amt WHERE w_id = $w "
        "RETURNING w_name INTO $w_name;\n"
        "  UPDATE oc_district SET d_ytd = d_ytd + $amt WHERE d_key = $dk "
        "RETURNING d_name INTO $d_name;\n"
        "  UPDATE oc_customer SET c_balance = c_balance - $amt, c_ytd_payment = c_ytd_payment + "
        "$amt, c_payment_cnt = c_payment_cnt + 1, c_data = CASE WHEN c_credit = 'BC' THEN "
        "SUBSTRING($bc || c_data, 1, 500) ELSE c_data END WHERE c_key = $ck;\n"
        "  INSERT INTO oc_history VALUES ($hid, $ck, $dk, 2000000, $amt, "
        "SUBSTRING($w_name || '    ' || $d_name, 1, 24));\n"
        "  SELECT c_first, c_middle, c_last, c_street_1, c_street_2, c_city, c_state, c_zip, "
        "c_phone, c_since, c_credit, c_credit_lim, c_discount, c_balance FROM oc_customer "
        "WHERE c_key = $ck;\n"
        "END";
    const std::string delivery =
        "CREATE TEMPLATE oc_dl (ok int64, lo int64, hi int64, car int64, ck int64, amt int64) AS\n"
        "  SELECT no_d_key INTO $g FROM oc_new_order WHERE no_key = $ok FOR UPDATE;\n"
        "  DELETE FROM oc_new_order WHERE no_key = $ok;\n"
        "  UPDATE oc_orders SET o_carrier_id = $car WHERE o_key = $ok "
        "RETURNING o_c_key INTO $c;\n"
        "  CHECK ($c = $ck);\n"
        "  UPDATE oc_order_line SET ol_delivery_d = 3000000 WHERE ol_key >= $lo AND "
        "ol_key <= $hi;\n"
        "  UPDATE oc_customer SET c_balance = c_balance + $amt, c_delivery_cnt = "
        "c_delivery_cnt + 1 WHERE c_key = $ck;\n"
        "END";
    // An order's `v`: the customer's key in twelve digits, the all-local
    // flag, six bytes unread, then quantity, price and remote flag a line.
    const auto order = [&](const std::string& quantity) {
        std::string v = "0000000000071000000";
        for (int i = 1; i <= kLines; ++i) v += quantity + "00010" + std::to_string(i) + "0";
        std::string call = "CALL oc_no_l5_d1(11, '" + v + "'";
        for (int i = 1; i <= kLines; ++i) call += ", " + std::to_string(1000000 + i);
        return call + ")";
    };
    struct Arm {
        std::vector<std::string> replies;
        std::vector<std::size_t> held;       // after each body's first call
        std::vector<std::uint64_t> served;   // by each body's second call
        std::size_t bytes = 0;               // of the new order's forms
    };
    const auto run = [&](bool forms) {
        Arm arm;
        dispatcher_->set_template_forms_kept(forms);
        for (const std::string& ddl : schema) Ok(ddl);
        Ok("INSERT INTO oc_warehouse VALUES (1, 'w-one', 'a', 'b', 'c', 'd', 'e', 0, 0)");
        Ok("INSERT INTO oc_district VALUES (11, 1, 1, 'd-one', 'a', 'b', 'c', 'd', 'e', 0, 0, 1)");
        Ok("INSERT INTO oc_customer VALUES (7, 11, 7, 'f', 'm', 'l', 'a', 'b', 'c', 'd', 'e', "
           "'p', 0, 'BC', 0, 0, 0, 0, 0, 0, 'data')");
        for (int i = 1; i <= kLines; ++i) {
            std::string row = "INSERT INTO oc_stock VALUES (" + std::to_string(1000000 + i) +
                              ", 1, " + std::to_string(i) + ", 50";
            for (int d = 1; d <= 10; ++d) {
                row += ", 'dist " + std::to_string(d) + " of item " + std::to_string(i) + "'";
            }
            Ok(row + ", 0, 0, 0, 'sd')");
        }
        for (const std::string& body : {new_order, payment, delivery}) Ok(body);
        Session s;
        const auto pair = [&](const std::string& first, const std::string& second) {
            const std::size_t held = dispatcher_->template_forms_held();
            const std::size_t bytes = dispatcher_->template_form_bytes();
            arm.replies.push_back(Do(first, &s).response);
            arm.held.push_back(dispatcher_->template_forms_held() - held);
            if (arm.held.size() == 1) arm.bytes = dispatcher_->template_form_bytes() - bytes;
            const std::uint64_t served = dispatcher_->template_forms_served();
            arm.replies.push_back(Do(second, &s).response);
            arm.served.push_back(dispatcher_->template_forms_served() - served);
        };
        pair(order("05"), order("47"));
        pair("CALL oc_pay(1, 11, 7, 500, 1, 'bc-data')", "CALL oc_pay(1, 11, 7, 300, 2, 'more')");
        pair("CALL oc_dl(110000001, 11000000101, 11000000199, 3, 7, 10)",
             "CALL oc_dl(110000002, 11000000201, 11000000299, 4, 7, 20)");
        // A Payment's reply opens with its last statement's row.
        for (const std::string& reply : arm.replies) {
            EXPECT_NE(reply.find("CALLED oc_"), std::string::npos) << reply;
            EXPECT_NE(reply.rfind("ERR", 0), 0u) << reply;
        }
        for (const std::string& table : tables) {
            arm.replies.push_back(Local("SELECT * FROM " + table));
        }
        for (const char* name : {"oc_no_l5_d1", "oc_pay", "oc_dl"}) {
            Ok(std::string("DROP TEMPLATE ") + name);
        }
        for (const std::string& table : tables) Ok("DROP TABLE " + table);
        return arm;
    };
    const Arm formed = run(true);
    const Arm typed = run(false);
    dispatcher_->set_template_forms_kept(true);
    // A NewOrder of five lines: six updates and seven inserts. A Payment:
    // three updates, one insert and its point read's chain (TMPL-AB-001-S4).
    // A Delivery: three updates (its locking read and its delete keep none).
    EXPECT_EQ(formed.held, (std::vector<std::size_t>{13, 5, 3}));
    EXPECT_EQ(formed.served, (std::vector<std::uint64_t>{13, 5, 3}));
    EXPECT_EQ(typed.held, (std::vector<std::size_t>{0, 0, 0}));
    EXPECT_EQ(typed.served, (std::vector<std::uint64_t>{0, 0, 0}));
    ASSERT_EQ(formed.replies.size(), typed.replies.size());
    for (std::size_t i = 0; i < formed.replies.size(); ++i) {
        EXPECT_EQ(formed.replies[i], typed.replies[i]) << "reply " << i;
    }
    // R9's figure for the body: what a five-line NewOrder's thirteen forms
    // count against the core's ceiling.
    RecordProperty("new_order_l5_form_bytes", static_cast<int>(formed.bytes));
    std::cout << "[  figure  ] a five-line NewOrder's 13 forms: " << formed.bytes << " bytes\n";
    EXPECT_GT(formed.bytes, std::size_t{13} * sizeof(exec::InsertForm));
    EXPECT_LT(formed.bytes, std::size_t{256} << 10);
}

}  // namespace
}  // namespace kds::server
