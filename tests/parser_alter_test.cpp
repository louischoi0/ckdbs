#include <string>
#include <string_view>
#include <variant>

#include <gtest/gtest.h>

#include "kds/parser/parser.hpp"

// ALT01 - the ALTER grammar (docs/spec/alter.md AL1, AL7).
//
// Two things this file holds down. **The refusal surface is the feature**:
// AL1 makes v1 catalog-only, so ADD/DROP/MODIFY/SET answer a positioned
// Unsupported carrying the reason (invariant 13 - a column-set change is a
// relation rewrite), never a syntax error pointing past the word. And
// **nothing is reserved**: `alter`, `table`, `rename`, `column` and `to`
// are ordinary identifiers matched by text, so a table may be named
// `rename` and `kFingerprintVersion` does not move - ALTER is not a
// patternable head, so its corpus lines carry `-` hashes.

namespace kds::parser {
namespace {

AlterStmt MustAlter(const StatusOr<Statement>& parsed) {
    EXPECT_TRUE(parsed.ok()) << parsed.status().message();
    if (!parsed.ok()) return AlterStmt{};
    return std::get<AlterStmt>(parsed.value());
}

std::uint32_t ByteOf(std::string_view sql, std::string_view word) {
    const auto at = sql.find(word);
    EXPECT_NE(at, std::string_view::npos) << word << " not in: " << sql;
    return static_cast<std::uint32_t>(at);
}

::testing::AssertionResult MentionsByte(const Status& status, std::uint32_t offset) {
    const std::string want = "byte " + std::to_string(offset);
    if (status.message().find(want) != std::string::npos) {
        return ::testing::AssertionSuccess();
    }
    return ::testing::AssertionFailure()
           << "expected '" << want << "' in: " << status.message();
}

// ---- Accepted forms -------------------------------------------------------

TEST(ParserAlterTest, RenameTableParses) {
    const AlterStmt stmt = MustAlter(Parse("ALTER TABLE t RENAME TO u"));
    EXPECT_EQ(stmt.table_name, "t");
    EXPECT_EQ(stmt.action, AlterAction::kRenameTable);
    EXPECT_EQ(stmt.new_name, "u");
}

TEST(ParserAlterTest, RenameColumnParses) {
    const AlterStmt stmt = MustAlter(Parse("ALTER TABLE t RENAME COLUMN a TO b"));
    EXPECT_EQ(stmt.table_name, "t");
    EXPECT_EQ(stmt.action, AlterAction::kRenameColumn);
    EXPECT_EQ(stmt.old_column, "a");
    EXPECT_EQ(stmt.new_name, "b");
}

TEST(ParserAlterTest, LowercaseAndSemicolonParse) {
    const AlterStmt stmt = MustAlter(Parse("alter table t rename to u;"));
    EXPECT_EQ(stmt.new_name, "u");
}

// Nothing is reserved: every word of the grammar is usable as a name.
TEST(ParserAlterTest, TheGrammarsOwnWordsAreOrdinaryNames) {
    const AlterStmt stmt = MustAlter(Parse("ALTER TABLE rename RENAME TO to"));
    EXPECT_EQ(stmt.table_name, "rename");
    EXPECT_EQ(stmt.new_name, "to");
}

// ---- The AL1 refusal surface ----------------------------------------------

TEST(ParserAlterTest, AddColumnTakesCreateTablesColumnDefinition) {
    for (const std::string_view sql : {std::string_view("ALTER TABLE t ADD COLUMN x int64 NULL"),
                                       std::string_view("alter table t add x varchar(16) null;")}) {
        const AlterStmt stmt = MustAlter(Parse(sql));
        EXPECT_EQ(stmt.action, AlterAction::kAddColumn) << sql;
        EXPECT_EQ(stmt.column.name, "x") << sql;
        EXPECT_FALSE(stmt.column.notnull) << sql;
        EXPECT_EQ(stmt.column_byte_offset, ByteOf(sql, "x")) << sql;
    }
    const AlterStmt wide = MustAlter(Parse("ALTER TABLE t ADD c decimal(20, 2) NULL"));
    EXPECT_TRUE(wide.column.has_precision);
    EXPECT_EQ(wide.column.precision, 20u);
    // A bare decimal is refused here as at CREATE TABLE: one definition grammar.
    EXPECT_EQ(Parse("ALTER TABLE t ADD c decimal NULL").status().code(),
              StatusCode::kInvalidArgument);
    EXPECT_EQ(Parse("ALTER TABLE t ADD COLUMN").status().code(), StatusCode::kInvalidArgument);
}

TEST(ParserAlterTest, DropColumnParsesWithOrWithoutTheWordColumn) {
    for (const std::string_view sql : {std::string_view("ALTER TABLE t DROP COLUMN a"),
                                       std::string_view("alter table t drop a;")}) {
        const AlterStmt stmt = MustAlter(Parse(sql));
        EXPECT_EQ(stmt.action, AlterAction::kDropColumn) << sql;
        EXPECT_EQ(stmt.old_column, "a") << sql;
        EXPECT_EQ(stmt.old_column_byte_offset, sql.rfind('a')) << sql;
    }
}

TEST(ParserAlterTest, DropWithoutAColumnNameIsInvalid) {
    EXPECT_EQ(Parse("ALTER TABLE t DROP").status().code(), StatusCode::kInvalidArgument);
    EXPECT_EQ(Parse("ALTER TABLE t DROP COLUMN").status().code(),
              StatusCode::kInvalidArgument);
    EXPECT_EQ(Parse("ALTER TABLE t DROP COLUMN a b").status().code(),
              StatusCode::kInvalidArgument);
}

TEST(ParserAlterTest, AlterColumnTypeTakesCreateTablesType) {
    for (const std::string_view sql :
         {std::string_view("ALTER TABLE t ALTER COLUMN a TYPE decimal(18, 2)"),
          std::string_view("alter table t alter a type decimal(18,2);")}) {
        const AlterStmt stmt = MustAlter(Parse(sql));
        EXPECT_EQ(stmt.action, AlterAction::kAlterColumnType) << sql;
        EXPECT_EQ(stmt.old_column, "a") << sql;
        EXPECT_EQ(stmt.column.name, "a") << sql;
        EXPECT_EQ(stmt.column.type_name, "decimal") << sql;
        EXPECT_EQ(stmt.column.precision, 18u) << sql;
        EXPECT_EQ(stmt.column.scale, 2u) << sql;
        EXPECT_EQ(stmt.column.type_byte_offset, ByteOf(sql, "decimal")) << sql;
    }
    // Nothing is reserved: a column named as the grammar's own words.
    EXPECT_EQ(MustAlter(Parse("ALTER TABLE t ALTER COLUMN type TYPE int64")).old_column, "type");
}

// One spelling (TYPE-AB-001-Q2): every other is refused at its own word.
TEST(ParserAlterTest, AlterColumnsOtherFormsAreRefusedAtTheirByte) {
    const auto refused = [](std::string_view sql, StatusCode code, std::string_view at) {
        const Status s = Parse(sql).status();
        EXPECT_EQ(s.code(), code) << sql << " -> " << s.message();
        EXPECT_TRUE(MentionsByte(s, static_cast<std::uint32_t>(sql.rfind(at)))) << sql;
    };
    refused("ALTER TABLE t ALTER a SET DATA TYPE int64", StatusCode::kNotImplemented, "SET");
    refused("ALTER TABLE t ALTER a SET NOT NULL", StatusCode::kNotImplemented, "SET");
    refused("ALTER TABLE t ALTER a DROP NOT NULL", StatusCode::kNotImplemented, "DROP");
    refused("ALTER TABLE t ALTER a TYPE int64 USING a + 1", StatusCode::kNotImplemented, "USING");
    refused("ALTER TABLE t ALTER a int64", StatusCode::kInvalidArgument, "int64");
    refused("ALTER TABLE t ALTER a TYPE decimal", StatusCode::kInvalidArgument, "decimal");
    refused("ALTER TABLE t ALTER a TYPE int64 NULL", StatusCode::kInvalidArgument, "NULL");
    EXPECT_EQ(Parse("ALTER TABLE t ALTER a TYPE").status().code(), StatusCode::kInvalidArgument);
    EXPECT_EQ(Parse("ALTER TABLE t ALTER").status().code(), StatusCode::kInvalidArgument);
}

TEST(ParserAlterTest, ModifyAndSetAreNotImplemented) {
    EXPECT_EQ(Parse("ALTER TABLE t MODIFY a bigint").status().code(),
              StatusCode::kNotImplemented);
    EXPECT_EQ(Parse("ALTER TABLE t SET x = 1").status().code(), StatusCode::kNotImplemented);
}

// ---- Malformed forms ------------------------------------------------------

TEST(ParserAlterTest, AMissingVerbIsInvalid) {
    const auto parsed = Parse("ALTER TABLE t");
    ASSERT_FALSE(parsed.ok());
    EXPECT_EQ(parsed.status().code(), StatusCode::kInvalidArgument);
}

TEST(ParserAlterTest, AlterWithoutTableIsInvalid) {
    EXPECT_EQ(Parse("ALTER t RENAME TO u").status().code(), StatusCode::kInvalidArgument);
}

TEST(ParserAlterTest, RenameWithoutToIsInvalid) {
    EXPECT_EQ(Parse("ALTER TABLE t RENAME u").status().code(),
              StatusCode::kInvalidArgument);
}

TEST(ParserAlterTest, TrailingGarbageIsInvalid) {
    EXPECT_EQ(Parse("ALTER TABLE t RENAME TO u extra").status().code(),
              StatusCode::kInvalidArgument);
}

}  // namespace
}  // namespace kds::parser
