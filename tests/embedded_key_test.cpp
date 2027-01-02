#include "kds/exec/embedded_key.hpp"

#include <cstdint>
#include <limits>
#include <vector>

#include <gtest/gtest.h>

#include "kds/catalog/well_known.hpp"
#include "kds/storage/keystone.hpp"

// DR-S3e: the embedded primary key's code is a persisted format (DR-R12) -
// every row of an embedded relation sits at the id it computes - so it is
// pinned here by value. A cell that moves is a format event (DR-R5), not a
// refactor.

namespace kds::exec {
namespace {

using catalog::kTypeValBool;
using catalog::kTypeValChar;
using catalog::kTypeValDate;
using catalog::kTypeValInt16;
using catalog::kTypeValInt32;
using catalog::kTypeValInt64;
using catalog::kTypeValInt8;
using catalog::kTypeValUint64;
using catalog::kTypeValVarchar;

catalog::SysColumnRow Column(std::uint32_t type_val, std::uint16_t pos) {
    catalog::SysColumnRow col{};
    col.oid = pos;
    col.rel_id = 1;
    col.pos = pos;
    catalog::SetName(col.name, "k" + std::to_string(pos));
    col.type_val = type_val;
    col.notnull = true;
    return col;
}

// A relation as `CREATE TABLE` makes an embedded one: the hidden Keystone at
// position 0, then the key's columns in key order.
// `bits` bounds the columns it reaches; 0 is no bound.
catalog::Schema Embedded(std::vector<std::uint32_t> types, std::vector<std::uint8_t> bits = {}) {
    catalog::Schema schema;
    schema.columns.push_back(catalog::HiddenTupleKeyColumn());
    for (std::size_t i = 0; i < types.size(); ++i) {
        schema.columns.push_back(Column(types[i], static_cast<std::uint16_t>(i + 1)));
        if (i < bits.size()) schema.columns.back().key_bits = bits[i];
        schema.embedded_key.push_back(static_cast<std::uint16_t>(i + 1));
    }
    return schema;
}

parser::AstValue Int(std::int64_t v) {
    parser::AstValue out;
    out.type = parser::ValueType::kInt;
    out.int_val = v;
    return out;
}

std::vector<const parser::AstValue*> Named(std::span<const parser::AstValue> values) {
    std::vector<const parser::AstValue*> out;
    for (const parser::AstValue& value : values) out.push_back(&value);
    return out;
}

std::optional<EmbeddedKeyWindow> Window(const catalog::Schema& schema,
                                        std::span<const parser::AstValue> prefix,
                                        const parser::AstValue* low,
                                        const parser::AstValue* high) {
    auto window = EmbeddedKeyWindowOf(schema, Named(prefix), low, high);
    EXPECT_TRUE(window.ok()) << window.status().message();
    return window.ok() ? window.value() : std::nullopt;
}

std::uint64_t IdOf(const catalog::Schema& schema, std::vector<std::int64_t> key) {
    std::vector<parser::AstValue> values;
    for (std::int64_t v : key) values.push_back(Int(v));
    auto id = EmbeddedKeyId(schema, values);
    EXPECT_TRUE(id.ok()) << id.status().message();
    return id.ok() ? id.value() : 0;
}

constexpr std::int64_t kInt32Min = std::numeric_limits<std::int32_t>::min();
constexpr std::int64_t kInt32Max = std::numeric_limits<std::int32_t>::max();

TEST(EmbeddedKeyTest, WhichKeysEmbed) {
    const auto embeds = [](std::vector<std::uint32_t> types, std::vector<std::uint8_t> bits = {}) {
        std::vector<catalog::SysColumnRow> cols;
        for (std::size_t i = 0; i < types.size(); ++i) {
            cols.push_back(Column(types[i], static_cast<std::uint16_t>(i + 1)));
            if (i < bits.size()) cols.back().key_bits = bits[i];
        }
        return KeyEmbeds(cols);
    };
    EXPECT_TRUE(embeds({kTypeValInt32}));
    EXPECT_TRUE(embeds({kTypeValDate}));
    EXPECT_TRUE(embeds({kTypeValInt32, kTypeValInt16}));       // 48 bits
    EXPECT_TRUE(embeds({kTypeValDate, kTypeValInt8, kTypeValBool}));
    EXPECT_TRUE(embeds({kTypeValInt16, kTypeValInt16, kTypeValInt16}));
    EXPECT_FALSE(embeds({kTypeValInt32, kTypeValInt32}));      // 64 bits
    EXPECT_FALSE(embeds({kTypeValInt32, kTypeValInt16, kTypeValInt8}));  // 56 bits
    EXPECT_FALSE(embeds({kTypeValInt64}));
    // Eight columns at most, whatever their bits: what the catalog row names.
    EXPECT_TRUE(embeds({kTypeValInt8, kTypeValInt8, kTypeValInt8, kTypeValInt8, kTypeValInt8,
                        kTypeValBool}));
    EXPECT_TRUE(embeds(std::vector<std::uint32_t>(8, kTypeValInt8), {6, 6, 6, 6, 7, 7, 7, 7}));
    EXPECT_FALSE(embeds(std::vector<std::uint32_t>(8, kTypeValInt8), {6, 6, 6, 7, 7, 7, 7, 7}));
    EXPECT_FALSE(embeds(std::vector<std::uint32_t>(9, kTypeValInt8),
                        std::vector<std::uint8_t>(9, 1)));
    // Under a bound, a 64-bit column embeds; a bound its type cannot have
    // does not, nor one on a column that is no integer.
    EXPECT_TRUE(embeds({kTypeValInt64}, {52}));
    EXPECT_TRUE(embeds({kTypeValUint64}, {52}));
    EXPECT_FALSE(embeds({kTypeValInt64}, {53}));
    EXPECT_TRUE(embeds({kTypeValInt32, kTypeValInt32, kTypeValInt64, kTypeValInt32}, {12, 4, 26, 6}));
    EXPECT_TRUE(embeds({kTypeValInt32}, {31}));
    EXPECT_FALSE(embeds({kTypeValInt32}, {32}));
    EXPECT_FALSE(embeds({kTypeValInt16}, {16}));
    EXPECT_FALSE(embeds({kTypeValInt8}, {8}));
    EXPECT_FALSE(embeds({kTypeValDate}, {8}));
    EXPECT_FALSE(embeds({kTypeValBool}, {1}));
    EXPECT_FALSE(embeds({kTypeValVarchar}));
    EXPECT_FALSE(embeds({kTypeValChar}));  // DR-Q7 (a) as revised
    EXPECT_FALSE(embeds({}));
}

// The format's vectors: id = code + 1, a signed column's sign bit flipped,
// columns most significant first.
TEST(EmbeddedKeyTest, TheIdsOfPinnedKeys) {
    const catalog::Schema one = Embedded({kTypeValInt32});
    EXPECT_EQ(IdOf(one, {kInt32Min}), 1u);
    EXPECT_EQ(IdOf(one, {-1}), 0x80000000ull);
    EXPECT_EQ(IdOf(one, {0}), 0x80000001ull);
    EXPECT_EQ(IdOf(one, {1}), 0x80000002ull);
    EXPECT_EQ(IdOf(one, {kInt32Max}), 0x100000000ull);

    const catalog::Schema two = Embedded({kTypeValInt32, kTypeValInt16});
    EXPECT_EQ(IdOf(two, {1, 2}), 0x800000018003ull);
    EXPECT_EQ(IdOf(two, {0, 0}), 0x800000008001ull);
    EXPECT_EQ(IdOf(two, {kInt32Min, -32768}), 1u);

    const catalog::Schema day = Embedded({kTypeValDate, kTypeValInt8, kTypeValBool});
    // 2026-01-02 is epoch day 20455 (0x4FE7): 0x80004FE7, then int8 3 as
    // 0x83, then bool 1 as 0x01.
    EXPECT_EQ(IdOf(day, {20455, 3, 1}), 0x80004FE78302ull);
}

TEST(EmbeddedKeyTest, IdsAscendAsKeysDo) {
    const catalog::Schema two = Embedded({kTypeValInt32, kTypeValInt16});
    const std::vector<std::vector<std::int64_t>> ascending = {
        {kInt32Min, -32768}, {-5, 32767}, {-4, -32768}, {-1, -1}, {-1, 0}, {0, -1},
        {0, 0},              {0, 1},      {1, -32768},  {7, 9},   {7, 10}, {kInt32Max, 32766},
        {kInt32Max, 32767},
    };
    std::uint64_t last = 0;
    for (const auto& key : ascending) {
        const std::uint64_t id = IdOf(two, key);
        EXPECT_GT(id, last) << key[0] << "," << key[1];
        EXPECT_LE(id, kMaxKeystoneId);
        last = id;
    }
}

// A bounded column's code is its value, laid beside the others'.
TEST(EmbeddedKeyTest, TheIdsOfPinnedBoundedKeys) {
    // (w BITS 12, d BITS 4, o BITS 26, n BITS 6): 48 of 52 bits.
    const catalog::Schema line = Embedded(
        {kTypeValInt32, kTypeValInt32, kTypeValInt64, kTypeValInt32}, {12, 4, 26, 6});
    EXPECT_EQ(IdOf(line, {0, 0, 0, 0}), 1u);
    EXPECT_EQ(IdOf(line, {1, 2, 3, 4}), (1ull << 36 | 2ull << 32 | 3ull << 6 | 4) + 1);
    EXPECT_EQ(IdOf(line, {4095, 15, (1 << 26) - 1, 63}), std::uint64_t{1} << 48);
    // A bounded column beside one at its type's whole width.
    const catalog::Schema mixed = Embedded({kTypeValInt64, kTypeValInt8}, {44});
    EXPECT_EQ(IdOf(mixed, {5, -1}), (5ull << 8 | 0x7F) + 1);
}

// A key filling all 52 bits has one combination past the id space.
TEST(EmbeddedKeyTest, TheLargestKeyOfAFullWidthFormIsRefused) {
    const catalog::Schema full = Embedded({kTypeValInt64, kTypeValInt16}, {36});
    const std::int64_t top = (std::int64_t{1} << 36) - 1;
    EXPECT_EQ(IdOf(full, {top, 32766}), kMaxKeystoneId);
    std::vector<parser::AstValue> largest = {Int(top), Int(32767)};
    auto id = EmbeddedKeyId(full, largest);
    ASSERT_FALSE(id.ok());
    EXPECT_EQ(id.status().code(), StatusCode::kOutOfRange);
    EXPECT_NE(id.status().message().find("52 bits"), std::string::npos) << id.status().message();
    // A narrower form has no such key.
    const catalog::Schema two = Embedded({kTypeValInt32, kTypeValInt16});
    EXPECT_EQ(IdOf(two, {kInt32Max, 32767}), std::uint64_t{1} << 48);
}

TEST(EmbeddedKeyTest, AValuePastItsBoundIsRefusedNeverMasked) {
    const catalog::Schema bounded = Embedded({kTypeValInt64, kTypeValUint64}, {4, 52 - 4});
    const auto code_of = [&](parser::AstValue a, parser::AstValue b) {
        std::vector<parser::AstValue> key = {std::move(a), std::move(b)};
        return EmbeddedKeyId(bounded, key).status().code();
    };
    EXPECT_EQ(code_of(Int(15), Int(0)), StatusCode::kOk);
    EXPECT_EQ(code_of(Int(16), Int(0)), StatusCode::kOutOfRange);
    EXPECT_EQ(code_of(Int(-1), Int(0)), StatusCode::kOutOfRange);
    EXPECT_EQ(code_of(Int(std::int64_t{1} << 52), Int(0)), StatusCode::kOutOfRange);
    // Digits past int64, whose `int_val` wrapped to 1: the `int64` column's
    // encoder reads `int_val` alone, so the bound is what refuses it.
    parser::AstValue wrapped = Int(1);
    wrapped.raw_int_text = "18446744073709551617";
    EXPECT_EQ(code_of(wrapped, Int(0)), StatusCode::kOutOfRange);
    parser::AstValue null;
    null.type = parser::ValueType::kNull;
    EXPECT_EQ(code_of(Int(1), null), StatusCode::kNotImplemented);
}

TEST(EmbeddedKeyTest, AValueTheColumnCannotHoldIsRefused) {
    const catalog::Schema one = Embedded({kTypeValInt32});
    std::vector<parser::AstValue> wide = {Int(5000000000)};
    EXPECT_EQ(EmbeddedKeyId(one, wide).status().code(), StatusCode::kOutOfRange);
    parser::AstValue text;
    text.type = parser::ValueType::kStr;
    text.str_val = "x";
    std::vector<parser::AstValue> wrong = {text};
    EXPECT_FALSE(EmbeddedKeyId(one, wrong).ok());
    std::vector<parser::AstValue> short_key;
    EXPECT_FALSE(EmbeddedKeyId(one, short_key).ok());
}

TEST(EmbeddedKeyTest, AWindowHoldsExactlyTheKeysItsBoundsAdmit) {
    const catalog::Schema two = Embedded({kTypeValInt32, kTypeValInt16});
    // A bare prefix: every key beginning with it.
    const std::vector<parser::AstValue> seven = {Int(7)};
    auto prefix = Window(two, seven, nullptr, nullptr);
    ASSERT_TRUE(prefix.has_value());
    EXPECT_EQ(prefix->lo, IdOf(two, {7, -32768}));
    EXPECT_EQ(prefix->hi, IdOf(two, {7, 32767}));
    // A prefix and a range on the next column.
    const parser::AstValue low = Int(-2);
    const parser::AstValue high = Int(5);
    auto ranged = Window(two, seven, &low, &high);
    ASSERT_TRUE(ranged.has_value());
    EXPECT_EQ(ranged->lo, IdOf(two, {7, -2}));
    EXPECT_EQ(ranged->hi, IdOf(two, {7, 5}));
    // A range on the first column, no prefix: the columns after it whole.
    auto leading = Window(two, {}, &low, &high);
    ASSERT_TRUE(leading.has_value());
    EXPECT_EQ(leading->lo, IdOf(two, {-2, -32768}));
    EXPECT_EQ(leading->hi, IdOf(two, {5, 32767}));
    // The top of the id space: the one unnameable code is clipped.
    const catalog::Schema full = Embedded({kTypeValInt64, kTypeValInt16}, {36});
    const parser::AstValue top = Int((std::int64_t{1} << 36) - 1);
    auto last = Window(full, {}, &top, &top);
    ASSERT_TRUE(last.has_value());
    EXPECT_EQ(last->hi, kMaxKeystoneId);
    // The whole key as a prefix is one id.
    const std::vector<parser::AstValue> whole = {Int(7), Int(9)};
    auto point = Window(two, whole, nullptr, nullptr);
    ASSERT_TRUE(point.has_value());
    EXPECT_EQ(point->lo, IdOf(two, {7, 9}));
    EXPECT_EQ(point->hi, point->lo);
}

// A window no key can fill is empty; one that cannot be told is a failure,
// never an empty answer: a value that does not encode is not known to match
// no row.
TEST(EmbeddedKeyTest, AnEmptyWindowIsToldFromOneThatCannotBeRead) {
    const catalog::Schema two = Embedded({kTypeValInt32, kTypeValInt16});
    const parser::AstValue five = Int(5);
    const parser::AstValue two_v = Int(2);
    auto inverted = EmbeddedKeyWindowOf(two, {}, &five, &two_v);
    ASSERT_TRUE(inverted.ok()) << inverted.status().message();
    EXPECT_FALSE(inverted.value().has_value());
    // The one key past the id space, alone.
    const catalog::Schema full = Embedded({kTypeValInt64, kTypeValInt16}, {36});
    const std::vector<parser::AstValue> largest = {Int((std::int64_t{1} << 36) - 1), Int(32767)};
    auto unnameable = EmbeddedKeyWindowOf(full, Named(largest), nullptr, nullptr);
    ASSERT_TRUE(unnameable.ok()) << unnameable.status().message();
    EXPECT_FALSE(unnameable.value().has_value());

    EXPECT_FALSE(EmbeddedKeyWindowOf(two, {}, &five, nullptr).ok());     // one end alone
    EXPECT_FALSE(EmbeddedKeyWindowOf(two, {}, nullptr, nullptr).ok());   // nothing bound
    parser::AstValue text;
    text.type = parser::ValueType::kStr;
    EXPECT_EQ(EmbeddedKeyWindowOf(two, {}, &five, &text).status().code(),
              StatusCode::kInvalidArgument);
    const std::vector<parser::AstValue> three = {Int(1), Int(2), Int(3)};
    EXPECT_FALSE(EmbeddedKeyWindowOf(two, Named(three), nullptr, nullptr).ok());
}

// A range's ends are cut to what the column holds, bounded or not
// (KEY-AB-001-R6), and one that lies outside it whole is empty.
TEST(EmbeddedKeyTest, ARangeIsCutToTheValuesItsColumnHolds) {
    const catalog::Schema bounded = Embedded({kTypeValInt64, kTypeValInt8}, {4});
    const catalog::Schema typed = Embedded({kTypeValInt32, kTypeValInt16});
    const auto window = [](const catalog::Schema& schema, std::int64_t low, std::int64_t high) {
        const parser::AstValue from = Int(low);
        const parser::AstValue to = Int(high);
        return Window(schema, {}, &from, &to);
    };
    auto cut = window(bounded, 5, 999);
    ASSERT_TRUE(cut.has_value());
    EXPECT_EQ(cut->lo, IdOf(bounded, {5, -128}));
    EXPECT_EQ(cut->hi, IdOf(bounded, {15, 127}));
    cut = window(bounded, -7, 0);
    ASSERT_TRUE(cut.has_value());
    EXPECT_EQ(cut->lo, 1u);
    EXPECT_EQ(cut->hi, IdOf(bounded, {0, 127}));
    EXPECT_FALSE(window(bounded, 16, 999).has_value());
    EXPECT_FALSE(window(bounded, -7, -1).has_value());
    cut = window(typed, 5, 5000000000);
    ASSERT_TRUE(cut.has_value());
    EXPECT_EQ(cut->lo, IdOf(typed, {5, -32768}));
    EXPECT_EQ(cut->hi, IdOf(typed, {kInt32Max, 32767}));
    EXPECT_FALSE(window(typed, 5000000000, 5000000001).has_value());
    EXPECT_FALSE(window(typed, -5000000001, -5000000000).has_value());
}

}  // namespace
}  // namespace kds::exec
