#include "kds/storage/keystone.hpp"

#include <limits>

#include <gtest/gtest.h>

namespace kds {
namespace {

TEST(KeystoneTest, EncodeDecodeRoundTrip) {
    auto word = Keystone::Encode(42, 7, 13);
    ASSERT_TRUE(word.ok());

    Keystone k = Keystone::Decode(word.value());
    EXPECT_EQ(k.id, 42u);
    EXPECT_EQ(k.flags, 7u);
    EXPECT_EQ(k.reserved, 13u);
}

// `flags` fits its field by type. `reserved` does not since KEY-AB-001 made
// it four bits, so a wider value is refused, never shifted out of the word.
static_assert(std::numeric_limits<decltype(Keystone::flags)>::digits == kKeystoneFlagsBits);

TEST(KeystoneTest, RejectsAReservedValueWiderThanItsField) {
    EXPECT_TRUE(Keystone::Encode(1, 0, 15).ok());
    for (const std::uint8_t wide : {std::uint8_t{16}, std::uint8_t{0xFF}}) {
        EXPECT_EQ(Keystone::Encode(1, 0, wide).status().code(), StatusCode::kInvalidArgument);
    }
}

TEST(KeystoneTest, ZeroValuesRoundTrip) {
    auto word = Keystone::Encode(0, 0, 0);
    ASSERT_TRUE(word.ok());
    EXPECT_EQ(word.value(), 0u);

    Keystone k = Keystone::Decode(0);
    EXPECT_EQ(k.id, 0u);
    EXPECT_EQ(k.flags, 0u);
    EXPECT_EQ(k.reserved, 0u);
}

TEST(KeystoneTest, RejectsIdBeyondTheIdSpace) {
    auto word = Keystone::Encode(kMaxKeystoneId + 1, 0, 0);
    EXPECT_FALSE(word.ok());
    EXPECT_EQ(word.status().code(), StatusCode::kInvalidArgument);
}

TEST(KeystoneTest, FieldsDoNotBleedIntoEachOther) {
    // id=0 but flags/reserved saturated: decoding must not leak bits
    // from the flags/reserved region back into id.
    auto word = Keystone::Encode(0, 0xFF, 0xF);
    ASSERT_TRUE(word.ok());

    Keystone k = Keystone::Decode(word.value());
    EXPECT_EQ(k.id, 0u);

    // id saturated but flags/reserved zero: no leakage the other way.
    auto word2 = Keystone::Encode(kMaxKeystoneId, 0, 0);
    ASSERT_TRUE(word2.ok());
    Keystone k2 = Keystone::Decode(word2.value());
    EXPECT_EQ(k2.flags, 0u);
    EXPECT_EQ(k2.reserved, 0u);
}

}  // namespace
}  // namespace kds
