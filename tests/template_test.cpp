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
        {"CREATE TEMPLATE t () AS CHECK (1 = 1); END", StatusCode::kNotImplemented, "CHECK"},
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
    const exec::TemplateBinding gone{{999999}, 0};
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
    EXPECT_NE(listed.find("torn,invalid,the row's head line does not read"), std::string::npos)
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
            "CALL ins_" + x + "(2, -5, -0.75, 'it''s')",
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
            "CALL str_" + x + "('it''s')",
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

}  // namespace
}  // namespace kds::server
