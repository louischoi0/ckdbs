#include "kds/exec/tuple_key_map.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <random>
#include <unordered_map>

namespace kds::exec {
namespace {

// Against the map it replaced, across growth, clears and the key shapes that
// start every probe at one slot when the low bits alone are used.
TEST(TupleKeyMapTest, AnswersAsAnUnorderedMapDoes) {
    TupleKeyMap map;
    std::mt19937_64 rng(7);
    for (int round = 0; round < 40; ++round) {
        map.Clear();
        std::unordered_map<std::uint64_t, std::uint64_t> want;
        const std::size_t n = round % 4 == 0 ? 5000 : rng() % 40;
        for (std::size_t i = 0; i < n; ++i) {
            const std::uint64_t key = round % 3 == 0   ? i << 32
                                      : round % 3 == 1 ? i / 2
                                                       : rng() % (2 * n);
            const std::uint64_t word = rng();
            EXPECT_EQ(map.Insert(key, word), want.emplace(key, word).second);
        }
        ASSERT_EQ(map.size(), want.size());
        for (const auto& [key, word] : want) ASSERT_EQ(map.Find(key), word);
        for (std::uint64_t key = 0; key < 64; ++key) {
            ASSERT_EQ(map.Find(key).has_value(), want.contains(key)) << key;
        }
    }
}

TEST(TupleKeyMapTest, AnEmptyOneHoldsNothing) {
    TupleKeyMap map;
    EXPECT_FALSE(map.Find(0).has_value());
    EXPECT_TRUE(map.Insert(0, 9));
    map.Clear();
    EXPECT_FALSE(map.Find(0).has_value());
}

}  // namespace
}  // namespace kds::exec
