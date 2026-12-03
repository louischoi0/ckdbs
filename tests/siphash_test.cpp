#include "kds/base/siphash.hpp"

#include <array>
#include <cstdint>
#include <cstring>

#include <gtest/gtest.h>

// SipHash-2-4 against the reference implementation's vectors: key
// 00 01 .. 0f, message 00 01 .. (n-1), the 64-bit output as eight
// little-endian bytes (Aumasson and Bernstein, `vectors_sip64` of the
// reference code, its first seventeen rows).

namespace kds {
namespace {

constexpr std::array<std::uint64_t, 17> kReference = {
    0x726fdb47dd0e0e31ULL, 0x74f839c593dc67fdULL, 0x0d6c8009d9a94f5aULL, 0x85676696d7fb7e2dULL,
    0xcf2794e0277187b7ULL, 0x18765564cd99a68dULL, 0xcbc9466e58fee3ceULL, 0xab0200f58b01d137ULL,
    0x93f5f5799a932462ULL, 0x9e0082df0ba9e4b0ULL, 0x7a5dbbc594ddb9f3ULL, 0xf4b32f46226bada7ULL,
    0x751e8fbc860ee5fbULL, 0x14ea5627c0843d90ULL, 0xf723ca908e7af2eeULL, 0xa129ca6149be45e5ULL,
    0x3f2acc7f57c29bdbULL,
};

constexpr std::uint64_t kK0 = 0x0706050403020100ULL;
constexpr std::uint64_t kK1 = 0x0f0e0d0c0b0a0908ULL;

TEST(SipHashTest, MatchesTheReferenceVectors) {
    unsigned char message[16];
    for (unsigned i = 0; i < 16; ++i) message[i] = static_cast<unsigned char>(i);
    for (std::size_t n = 0; n < kReference.size(); ++n) {
        EXPECT_EQ(SipHash24(kK0, kK1, message, n), kReference[n]) << "length " << n;
    }
}

TEST(SipHashTest, TheWordFormIsTheByteFormOverLittleEndianWords) {
    unsigned char message[16];
    for (unsigned i = 0; i < 16; ++i) message[i] = static_cast<unsigned char>(i);
    std::uint64_t words[2];
    std::memcpy(words, message, sizeof(words));
    EXPECT_EQ(SipHash24Words(kK0, kK1, words, 0), kReference[0]);
    EXPECT_EQ(SipHash24Words(kK0, kK1, words, 1), kReference[8]);
    EXPECT_EQ(SipHash24Words(kK0, kK1, words, 2), kReference[16]);
}

// The function is constexpr, so the first vector is also a build-time fact.
static_assert(SipHash24(kK0, kK1, nullptr, 0) == 0x726fdb47dd0e0e31ULL);

}  // namespace
}  // namespace kds
