#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "kds/exec/template_catalog.hpp"
#include "kds/server/command_dispatcher.hpp"
#include "kds/server/session.hpp"
#include "lock_family_fixture.hpp"

// FQ-S1 (`instructions/v3.2.0/workorder-fq-templated-transaction.md`,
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

// ---- GB-S4: a body statement's compile, kept --------------------------------
//
// A call's keyed `UPDATE` runs from the form its first call's compile left
// (`server/template_forms.hpp`). GB-R10 is `[quiet-wrong]`: a form that put a
// value where the compile would have typed it differently answers another
// row, so every cell here compares the kept path with the compile's.

class TemplateFormTest : public TemplateCarriageTest {
protected:
    std::uint64_t Served() const { return dispatcher_->template_forms_served(); }
    // `kept_forms` of template `name` as `sys.templates` reads it.
    std::string KeptForms(const std::string& name) {
        const std::string listed = Local("SELECT name, kept_forms FROM sys.templates");
        const std::string row = "\\n" + name + ",";
        const std::size_t at = listed.find(row);
        if (at == std::string::npos) return "absent: " + listed;
        const std::size_t from = at + row.size();
        const std::size_t end = listed.find("\\n", from);
        return listed.substr(from, end == std::string::npos ? end : end - from);
    }
};

TEST_F(TemplateFormTest, AKeyedUpdateAndItsReturningRunFromTheFormsTheFirstCallLeft) {
    Ok(kGbTransfer);
    EXPECT_EQ(KeptForms("gb_transfer"), "NULL");  // no definition kept before a call
    const std::uint64_t before = Served();
    // The call that reads the definition from its row keeps nothing: the
    // forms are the definition's the instance's table hands every later call.
    EXPECT_EQ(Do("CALL gb_transfer(1, 2, 10.00)").response,
              "CALLED gb_transfer statements=6 rows=1,0,1,1,1,1");
    EXPECT_EQ(KeptForms("gb_transfer"), "0");
    // The next compiles each statement and keeps what it may: two updates
    // and their two RETURNING lists.
    EXPECT_EQ(Do("CALL gb_transfer(1, 2, 20.25)").response,
              "CALLED gb_transfer statements=6 rows=1,0,1,1,1,1");
    EXPECT_EQ(Served(), before);
    EXPECT_EQ(KeptForms("gb_transfer"), "4");
    // And the one after runs from them, on its own values.
    EXPECT_EQ(Do("CALL gb_transfer(2, 1, 0.75)").response,
              "CALLED gb_transfer statements=6 rows=1,0,1,1,1,1");
    EXPECT_EQ(Served(), before + 4);
    EXPECT_EQ(RowsOf("SELECT balance FROM gb_accounts WHERE id = 1"), "70.50");
    EXPECT_EQ(RowsOf("SELECT balance FROM gb_accounts WHERE id = 2"), "79.50");
    EXPECT_EQ(RowsOf("SELECT account, delta, balance_after FROM gb_ledger"),
              "1,-10.00,90.00\\n2,10.00,60.00\\n1,-20.25,69.75\\n2,20.25,80.25\\n"
              "2,-0.75,79.50\\n1,0.75,70.50");
    // A guard that refuses undoes what the forms wrote, as it does a compile's.
    const DispatchOutcome refused = Do("CALL gb_transfer(1, 2, 70.51)");
    EXPECT_EQ(refused.status.code(), StatusCode::kCheckViolation) << refused.response;
    EXPECT_EQ(RowsOf("SELECT balance FROM gb_accounts WHERE id = 1"), "70.50");
    // Off, every statement compiles at every call.
    dispatcher_->set_template_forms_kept(false);
    const std::uint64_t off = Served();
    EXPECT_EQ(Do("CALL gb_transfer(1, 2, 0.50)").response,
              "CALLED gb_transfer statements=6 rows=1,0,1,1,1,1");
    EXPECT_EQ(Served(), off);
    EXPECT_EQ(RowsOf("SELECT balance FROM gb_accounts WHERE id = 1"), "70.00");
    dispatcher_->set_template_forms_kept(true);
}

TEST_F(TemplateFormTest, AStatementRunFromItsKeptFormAnswersWhatItsCompileDoes) {
    // `[quiet-wrong]` (GB-R10): the same bodies over two relations of one
    // content, one compiled at every call and one run from kept forms, every
    // reply and the relations' final rows compared byte for byte. The series
    // gives each body values of each kind its holes take, values its slots
    // refuse, and the shapes that keep no form.
    const auto bodies = [](const std::string& x) {
        const std::string f = "f_" + x;
        const auto one = [&](const std::string& name, const std::string& parameters,
                             const std::string& statement) {
            return "CREATE TEMPLATE " + name + "_" + x + " (" + parameters + ") AS " + statement +
                   "; END";
        };
        return std::vector<std::string>{
            one("n", "k int64, a int64", "UPDATE " + f + " SET n = n + $a WHERE id = $k"),
            one("neg", "k int64, a int64", "UPDATE " + f + " SET n = -$a + n WHERE id = $k"),
            one("mul", "k int64, q int64, p int64",
                "UPDATE " + f + " SET n = n - $q * $p, m = m + $q WHERE id = $k"),
            one("mod", "k int64, a int64", "UPDATE " + f + " SET n = n % $a WHERE id = $k"),
            one("d", "k int64, x decimal(18,2)", "UPDATE " + f + " SET d = d - $x WHERE id = $k"),
            one("dx", "k int64, x decimal(18,2)",
                "UPDATE " + f + " SET d = d * $x WHERE id = $k"),
            one("dq", "k int64, x decimal(18,2)",
                "UPDATE " + f + " SET d = CAST(d / $x AS decimal(18,2)) WHERE id = $k"),
            one("di", "k int64, a int64", "UPDATE " + f + " SET d = d * $a + $a WHERE id = $k"),
            // A CAST's operand is typed from its own digits.
            one("castx", "k int64, x decimal(18,2)",
                "UPDATE " + f + " SET e = e + CAST($x AS decimal(10,4)) WHERE id = $k"),
            one("xy", "k int64, x decimal(18,2), y decimal(18,2)",
                "UPDATE " + f + " SET e = $x + $y WHERE id = $k"),
            one("e", "k int64, x decimal(10,4)", "UPDATE " + f + " SET e = e + $x WHERE id = $k"),
            one("t", "k int64, a int64", "UPDATE " + f + " SET t = t + $a WHERE id = $k"),
            one("bare", "k int64, a int64, s varchar(32)",
                "UPDATE " + f + " SET n = $a, s = $s WHERE id = $k"),
            one("bared", "k int64, x decimal(18,2)",
                "UPDATE " + f + " SET d = $x, n = n + 1 WHERE id = $k"),
            one("cat", "k int64, s varchar(32)",
                "UPDATE " + f + " SET s = s || $s WHERE id = $k"),
            // The places are the result's scale: registration typed it with
            // 1, and a call's 2 is another type, which only a compile says.
            one("round", "k int64, p int64",
                "UPDATE " + f + " SET r = ROUND(d, $p) WHERE id = $k"),
            one("cast", "k int64, a int64",
                "UPDATE " + f + " SET d = CAST($a AS decimal(18,2)) + d WHERE id = $k"),
            one("kase", "k int64, a int64",
                "UPDATE " + f + " SET n = CASE WHEN n > $a THEN $a ELSE n END WHERE id = $k"),
            one("great", "k int64, a int64",
                "UPDATE " + f + " SET n = GREATEST(n, $a) + 1 WHERE id = $k"),
            one("wh", "k int64, lo int64, s varchar(32)",
                "UPDATE " + f + " SET n = n + 1 WHERE id = $k AND n >= $lo AND s = $s"),
            one("walk", "v int64, a int64", "UPDATE " + f + " SET n = n + $a WHERE m = $v"),
            one("wd", "x decimal(18,2)", "UPDATE " + f + " SET n = n + 1 WHERE d >= $x"),
            one("wt", "w date", "UPDATE " + f + " SET n = n + 1 WHERE t = $w"),
            one("like", "s varchar(32)", "UPDATE " + f + " SET n = n + 1 WHERE s LIKE $s"),
            one("lst", "k int64, j int64",
                "UPDATE " + f + " SET n = n + 1 WHERE id IN ($k, $j)"),
            one("either", "k int64, j int64",
                "UPDATE " + f + " SET n = n + 1 WHERE id = $k OR id = $j"),
            one("fk", "k int64, a int64", "UPDATE " + f + " SET p = $a WHERE id = $k"),
            one("m32", "k int64, a int64", "UPDATE " + f + " SET m = m + $a WHERE id = $k"),
            one("ret", "k int64, a int64",
                "UPDATE " + f + " SET n = n + $a WHERE id = $k RETURNING n, d INTO $n, $d; "
                "UPDATE " + f + " SET n = $n + 1, d = $d + 1 WHERE id = $a"),
            one("two", "k int64, j int64, a int64",
                "UPDATE " + f + " SET n = n + $a WHERE id = $k; "
                "UPDATE " + f + " SET n = n - $a WHERE id = $j; "
                "SELECT id, n FROM " + f + " WHERE id = $k"),
        };
    };
    const auto calls = [](const std::string& x) {
        std::vector<std::string> out;
        const auto call = [&](const std::string& name, const std::string& arguments) {
            out.push_back("CALL " + name + "_" + x + "(" + arguments + ")");
        };
        for (const char* a : {"1, 5", "2, -7", "1, 0", "99, 1", "3, 9223372036854775807",
                              "3, 1", "1, 40"}) {
            call("n", a);
            call("neg", a);
        }
        for (const char* a : {"1, 3, 100", "2, -2, 7", "1, 3000000000, 1", "3, 4, 0",
                              "1, 4294967296, 4294967296", "2, 1, 1"}) {
            call("mul", a);
        }
        for (const char* a : {"1, 7", "2, -3", "1, 0", "3, 1"}) call("mod", a);
        // A decimal parameter takes an integer too: another kind of literal,
        // and under `*` and `/` another type.
        for (const char* a : {"1, 2.50", "2, 0.01", "1, 3", "2, -1.25", "3, 1.5",
                              "1, 12345678901234567.89", "1, 2", "2, 1.005", "3, 0", "1, 0.00"}) {
            call("d", a);
            call("dx", a);
            call("dq", a);
        }
        for (const char* a : {"1, 2", "2, -3", "1, 0", "3, 1000000000000"}) call("di", a);
        for (const char* a : {"1, 0.5", "2, 0.5", "1, 0.25", "2, 0.3", "3, 12.75", "1, 2",
                              "2, 0.125"}) {
            call("castx", a);
        }
        for (const char* a : {"1, 1.25, 2.50", "2, 1, 2", "1, 1.5, 2", "2, 3, 0.25",
                              "3, 999999.99, 0.01", "1, 0.10, 0.20"}) {
            call("xy", a);
        }
        for (const char* a : {"1, 0.0001", "2, 1.5", "1, 3", "2, 999999.9999", "3, -0.5"}) {
            call("e", a);
        }
        for (const char* a : {"1, 1", "2, -30", "1, 365", "3, 100000000"}) call("t", a);
        for (const char* a : {"1, 7, 'seven'", "2, -1, ''", "1, 8, 'it''s'", "99, 1, 'none'"}) {
            call("bare", a);
        }
        for (const char* a : {"1, 5.25", "2, 6", "1, 0.5"}) call("bared", a);
        for (const char* a : {"1, 'a'", "1, 'b'", "2, ''", "2, 'a longer tail than fits here'"}) {
            call("cat", a);
        }
        for (const char* a : {"1, 1", "2, 1", "1, 2", "2, 0", "3, 1", "1, 1"}) call("round", a);
        for (const char* a : {"1, 2", "2, -3", "1, 4"}) call("cast", a);
        for (const char* a : {"1, 2", "2, 100", "1, -5"}) {
            call("kase", a);
            call("great", a);
        }
        for (const char* a : {"1, -100, 'seven'", "1, 100000, 'seven'", "2, -100, ''",
                              "1, -100, 'it''s'", "3, 0, 'three'"}) {
            call("wh", a);
        }
        for (const char* a : {"0, 10", "1, -4", "2, 1", "7, 1", "3000000000, 1"}) call("walk", a);
        for (const char* a : {"0.00", "10", "-5.5", "100000000000000000"}) call("wd", a);
        for (const char* a : {"'2026-01-01'", "'2026-01-02'", "'2025-12-31'"}) call("wt", a);
        for (const char* a : {"'s%'", "'%'", "'three'", "'_'"}) call("like", a);
        for (const char* a : {"1, 2", "3, 3", "9, 1"}) {
            call("lst", a);
            call("either", a);
        }
        for (const char* a : {"1, 2", "2, 1", "1, 77", "3, 3"}) call("fk", a);
        for (const char* a : {"1, 1", "2, 2147483647", "1, 3000000000", "3, -2147483648",
                              "1, -1"}) {
            call("m32", a);
        }
        for (const char* a : {"1, 2", "2, 3", "3, 1", "1, 4", "2, 99"}) call("ret", a);
        for (const char* a : {"1, 2, 5", "2, 1, 5", "3, 3, 1", "1, 99, 2"}) call("two", a);
        return out;
    };
    const auto normal = [](std::string reply, const std::string& x) {
        for (std::size_t at = reply.find("_" + x); at != std::string::npos;
             at = reply.find("_" + x, at)) {
            reply.replace(at, 3, "_**");
        }
        return reply;
    };
    std::string rows_off;
    std::string rows_on;
    const auto run = [&](const std::string& x, bool kept, std::string& rows) {
        dispatcher_->set_template_forms_kept(kept);
        Ok("CREATE TABLE fp_" + x + " (id int64 PRIMARY KEY, v int64) BTREE");
        Ok("INSERT INTO fp_" + x + " VALUES (1, 0), (2, 0), (3, 0)");
        Ok("CREATE TABLE f_" + x +
           " (id int64 PRIMARY KEY, n int64, m int32, d decimal(18,2), e decimal(10,4), "
           "s varchar(32), t date, p int64 REFERENCES fp_" + x + ", r decimal(18,1)) BTREE");
        Ok("INSERT INTO f_" + x +
           " VALUES (1, 10, 0, 100.00, 1.0000, 'seven', '2026-01-01', 1, 0.0), "
           "(2, 20, 1, 50.50, 2.5000, '', '2026-01-02', 2, 0.0), "
           "(3, 30, 2, 0.05, 0.0001, 'three', '2026-01-01', 3, 0.0), "
           "(4, 40, 0, -7.25, 9.9999, 'four', '2025-12-31', 1, 0.0)");
        for (const std::string& body : bodies(x)) Ok(body);
        std::vector<std::string> replies;
        Session s;
        for (const std::string& call : calls(x)) {
            const DispatchOutcome out = Do(call, &s);
            replies.push_back(normal(std::to_string(static_cast<int>(out.status.code())) + "|" +
                                         out.response + "|" + out.status.message() + "|" +
                                         std::to_string(out.rows_affected) + "|" +
                                         std::to_string(out.rows_returned),
                                     x));
            EXPECT_FALSE(s.in_explicit_txn()) << call;
        }
        rows = Local("SELECT id, n, m, d, e, s, t, p, r FROM f_" + x + " ORDER BY id");
        return replies;
    };
    const std::uint64_t before = Served();
    const std::vector<std::string> compiled = run("of", false, rows_off);
    EXPECT_EQ(Served(), before);
    const std::vector<std::string> kept = run("on", true, rows_on);
    const std::vector<std::string> asked = calls("**");
    // A good part of the series is served: the shapes that keep a form, from
    // their third call on, on values their slots take.
    EXPECT_GT(Served(), before + asked.size() / 4);
    ASSERT_EQ(compiled.size(), kept.size());
    std::size_t refusals = 0;
    for (std::size_t i = 0; i < compiled.size(); ++i) {
        EXPECT_EQ(kept[i], compiled[i]) << asked[i];
        if (compiled[i].rfind("0|", 0) != 0) ++refusals;
    }
    EXPECT_EQ(rows_on, rows_off);
    // Not vacuous: the series wrote rows and was refused, and every body
    // answered a call of its own.
    EXPECT_GT(refusals, 10u);
    EXPECT_LT(refusals, compiled.size() / 2);
    EXPECT_NE(rows_off.find("\\n1,"), std::string::npos) << rows_off;
    for (const std::string& body : bodies("of")) {
        const std::size_t from = body.find("TEMPLATE ") + 9;
        const std::string name = body.substr(from, body.find(' ', from) - from);
        bool answered = false;
        std::size_t at = 0;
        for (const std::string& call : calls("of")) {
            if (call.rfind("CALL " + name + "(", 0) == 0 && compiled[at].rfind("0|", 0) == 0) {
                answered = true;
            }
            ++at;
        }
        EXPECT_TRUE(answered) << name << " answered no call";
    }
}

TEST_F(TemplateFormTest, AFormIsKeptOnlyWhereEveryHoleIsInAPlaceItReads) {
    Ok("CREATE TABLE fp (id int64 PRIMARY KEY, v int64) BTREE");
    Ok("INSERT INTO fp VALUES (1, 0), (2, 0)");
    Ok("CREATE TABLE f (id int64 PRIMARY KEY, n int64, d decimal(18,2), s varchar(32), "
       "p int64 REFERENCES fp, r decimal(18,1)) BTREE");
    Ok("INSERT INTO f VALUES (1, 10, 100.00, 'one', 1, 0.0), (2, 20, 50.00, 'two', 2, 0.0)");
    struct Shape {
        const char* name;
        const char* parameters;
        const char* statement;
        const char* arguments;
        const char* kept_forms;  // once a call has compiled it
    };
    const std::vector<Shape> shapes = {
        // Kept: arithmetic over a hole, a hole behind a sign, a bare literal
        // (read from the parse at each call), comparisons of a column.
        {"k_sum", "k int64, a int64", "UPDATE f SET n = n + $a WHERE id = $k", "1, 2", "1"},
        {"k_sign", "k int64, a int64", "UPDATE f SET n = n - -$a WHERE id = $k", "1, 2", "1"},
        {"k_prod", "k int64, a int64, b int64", "UPDATE f SET n = n + $a * $b WHERE id = $k",
         "1, 2, 3", "1"},
        {"k_bare", "k int64, a int64", "UPDATE f SET n = $a WHERE id = $k", "1, 2", "1"},
        {"k_where", "k int64, a int64, s varchar(8)",
         "UPDATE f SET n = n + 1 WHERE id = $k AND n >= $a AND s = $s", "1, 2, 'one'", "1"},
        {"k_walk", "a int64", "UPDATE f SET n = n + 1 WHERE n >= $a", "2", "1"},
        {"k_ret", "k int64, a int64",
         "UPDATE f SET n = n + $a WHERE id = $k RETURNING n INTO $n; CHECK ($n > 0)", "1, 2",
         "2"},
        // Not kept, each for the place its hole stands in.
        {"x_concat", "k int64, s varchar(8)", "UPDATE f SET s = s || $s WHERE id = $k",
         "1, 'x'", "0"},
        {"x_call", "k int64, a int64", "UPDATE f SET n = GREATEST(n, $a) WHERE id = $k", "1, 2",
         "0"},
        {"x_places", "k int64, a int64", "UPDATE f SET r = ROUND(d, $a) WHERE id = $k", "1, 1",
         "0"},
        {"x_cast", "k int64, a int64",
         "UPDATE f SET d = d + CAST($a AS decimal(18,2)) WHERE id = $k", "1, 2", "0"},
        {"x_case", "k int64, a int64",
         "UPDATE f SET n = CASE WHEN n > $a THEN 1 ELSE 2 END WHERE id = $k", "1, 2", "0"},
        {"x_fk", "k int64, a int64", "UPDATE f SET p = $a WHERE id = $k", "1, 2", "0"},
        {"x_like", "s varchar(8)", "UPDATE f SET n = n + 1 WHERE s LIKE $s", "'o%'", "0"},
        {"x_list", "k int64, j int64", "UPDATE f SET n = n + 1 WHERE id IN ($k, $j)", "1, 2",
         "0"},
        {"x_or", "k int64, j int64", "UPDATE f SET n = n + 1 WHERE id = $k OR id = $j", "1, 2",
         "0"},
        {"x_left", "k int64", "UPDATE f SET n = n + 1 WHERE $k = id", "1", "0"},
    };
    Session s;
    for (const Shape& shape : shapes) {
        Ok(std::string("CREATE TEMPLATE ") + shape.name + " (" + shape.parameters + ") AS " +
           shape.statement + "; END");
    }
    for (const Shape& shape : shapes) {
        const std::string call = std::string("CALL ") + shape.name + "(" + shape.arguments + ")";
        const bool kept = shape.kept_forms[0] != '0';
        const std::uint64_t first = Served();
        Ok(call, &s);  // reads the row
        Ok(call, &s);  // compiles, and keeps what it may
        EXPECT_EQ(Served(), first) << shape.name;
        EXPECT_EQ(KeptForms(shape.name), shape.kept_forms) << shape.name;
        Ok(call, &s);
        EXPECT_EQ(Served() > first, kept) << shape.name;
        EXPECT_EQ(KeptForms(shape.name), shape.kept_forms) << shape.name;
    }
}

TEST_F(TemplateFormTest, AValueOfAnotherKindThanTheFormWasTypedWithIsCompiled) {
    // Under `*` an integer beside a decimal is a scalar and a numeric is a
    // decimal of its own scale's product: the literal's kind is the form's
    // shape, so a call of the other kind compiles, and the form stays.
    Ok("CREATE TABLE f (id int64 PRIMARY KEY, d decimal(18,4)) BTREE");
    Ok("INSERT INTO f VALUES (1, 1.0000)");
    Ok("CREATE TEMPLATE scale (k int64, x decimal(18,2)) AS "
       "UPDATE f SET d = d * $x WHERE id = $k; END");
    // The compile's own answer, from a statement no template holds.
    Ok("CREATE TABLE g (id int64 PRIMARY KEY, d decimal(18,4)) BTREE");
    Ok("INSERT INTO g VALUES (1, 6.0000)");
    Session s;
    Ok("CALL scale(1, 1)", &s);  // reads the row
    Ok("CALL scale(1, 3)", &s);  // typed with an integer: decimal(18,4) * a scalar
    EXPECT_EQ(RowsOf("SELECT d FROM f WHERE id = 1"), "3.0000");
    const std::uint64_t before = Served();
    Ok("CALL scale(1, 2)", &s);
    EXPECT_EQ(Served(), before + 1);
    EXPECT_EQ(RowsOf("SELECT d FROM f WHERE id = 1"), "6.0000");
    // A numeric: decimal(18,4) * decimal(18,2) is no decimal(18,4), which
    // the compile says and the form's slot could not.
    const DispatchOutcome numeric = Do("CALL scale(1, 0.50)", &s);
    EXPECT_EQ(Served(), before + 1);
    const DispatchOutcome compiled = Do("UPDATE g SET d = d * 0.50 WHERE id = 1", &s);
    EXPECT_EQ(numeric.status.code(), compiled.status.code())
        << numeric.response << " / " << compiled.response;
    EXPECT_EQ(RowsOf("SELECT d FROM f WHERE id = 1"), RowsOf("SELECT d FROM g WHERE id = 1"));
    // The form is still the integer's.
    Ok("CALL scale(1, 2)", &s);
    EXPECT_EQ(Served(), before + 2);
}

TEST_F(TemplateFormTest, AFormMadeUnderAnotherCatalogStateIsNotServed) {
    // GB-R9: a form is its definition's under one catalog state. Any DDL
    // moves the state; the next call compiles and keeps again.
    Ok("CREATE TEMPLATE move (src int64, dst int64, amt int64) AS "
       "UPDATE accounts SET balance = balance - $amt WHERE id = $src; "
       "UPDATE accounts SET balance = balance + $amt WHERE id = $dst; END");
    Session s;
    Ok("CALL move(1, 2, 1)", &s);  // reads the row
    Ok("CALL move(1, 2, 1)", &s);
    EXPECT_EQ(KeptForms("move"), "2");
    Ok("CREATE TABLE elsewhere (id int64)");
    EXPECT_EQ(KeptForms("move"), "0");
    const std::uint64_t before = Served();
    Ok("CALL move(1, 2, 1)", &s);
    EXPECT_EQ(Served(), before);
    EXPECT_EQ(KeptForms("move"), "2");
    Ok("CALL move(1, 2, 1)", &s);
    EXPECT_EQ(Served(), before + 2);
    EXPECT_EQ(Balance(1), 96);
    EXPECT_EQ(Balance(2), 54);

    // **A DDL that lands inside a call** - while its second statement waits
    // for a row - is seen by that statement after it has declared its
    // relation (EU-R2's order): the form the call found at its head is not
    // served, and the statement compiles.
    Session holder;
    Ok("BEGIN", &holder);
    Ok("UPDATE accounts SET balance = balance + 0 WHERE id = 2", &holder);
    Session caller;
    const std::uint64_t head = Served();
    Started call = Start("CALL move(1, 2, 7)", caller);
    Pump(4);
    ASSERT_FALSE(*call.done) << call.out->response;
    // Its first statement, and its second's run up to the held row.
    EXPECT_EQ(Served(), head + 2);
    Ok("CREATE TABLE elsewhere_too (id int64)");
    const DispatchOutcome rolled = RunAsync("ROLLBACK", holder);
    EXPECT_EQ(rolled.response.rfind("ROLLBACK", 0), 0u) << rolled.response;
    for (int i = 0; i < 64 && !*call.done; ++i) Pump(1);
    ASSERT_TRUE(*call.done);
    EXPECT_EQ(call.out->response, "CALLED move statements=2 rows=1,1");
    EXPECT_EQ(Served(), head + 2);
    EXPECT_EQ(Balance(1), 89);
    EXPECT_EQ(Balance(2), 61);
    // The call after it keeps again, and the one after that is served.
    Ok("CALL move(1, 2, 1)", &s);
    EXPECT_EQ(Served(), head + 2);
    Ok("CALL move(1, 2, 1)", &s);
    EXPECT_EQ(Served(), head + 4);
}

}  // namespace
}  // namespace kds::server
