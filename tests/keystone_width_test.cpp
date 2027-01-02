#include "kds/storage/keystone.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

#include <gtest/gtest.h>

#include "kds/storage/btree/btree_page.hpp"
#include "kds/storage/heap/heap_page.hpp"
#include "kds/storage/in_memory_page_store.hpp"
#include "kds/storage/page_header.hpp"
#include "kds/wal/payload.hpp"

// The Keystone id is 52 bits, `id:52 | flags:8 | reserved:4` (KEY-AB-001-R1),
// and every store of an id takes its top bits. The bits asked are 48 to 51,
// the four KEY-AB-001 added; BK's 40 to 47 before them are below the maximum
// each cell also takes. The trail cells are in waystone_replay_test.cpp, the
// named-key cell in sorted_leaf_named_keys_test.cpp, the Cabin bound entry's
// is bound_cabin_test.cpp's round trip at kMaxKeystoneId, and the statements
// over such ids are keystone_wide_id_test.cpp.

namespace kds {
namespace {

constexpr std::uint64_t kBit48 = std::uint64_t{1} << 48;
constexpr std::uint64_t kFiftyTwoBitMax = (std::uint64_t{1} << 52) - 1;

std::array<std::byte, kKeystoneWordSize> LittleEndian(std::uint64_t word) {
    std::array<std::byte, kKeystoneWordSize> out{};
    for (std::size_t i = 0; i < kKeystoneWordSize; ++i) {
        out[i] = static_cast<std::byte>((word >> (8 * i)) & 0xFF);
    }
    return out;
}

TEST(KeystoneWidthTest, TheIdIsFiftyTwoBitsAndTheMaxRoundTrips) {
    EXPECT_EQ(kKeystoneIdBits, 52);
    EXPECT_EQ(kKeystoneReservedBits, 4);
    EXPECT_EQ(kMaxKeystoneId, kFiftyTwoBitMax);

    auto word = Keystone::Encode(kFiftyTwoBitMax, 0xFF, 0xF);
    ASSERT_TRUE(word.ok()) << word.status().message();
    const Keystone k = Keystone::Decode(word.value());
    EXPECT_EQ(k.id, kFiftyTwoBitMax);
    EXPECT_EQ(k.flags, 0xFFu);
    EXPECT_EQ(k.reserved, 0xFu);
}

TEST(KeystoneWidthTest, TheFieldsBitsAreWhereTheWordPutsThem) {
    // The layout as bytes rather than as shifts: the id's top four bits are
    // byte 6's low half, `flags` its high half and byte 7's low half, and
    // `reserved` byte 7's high half.
    auto word = Keystone::Encode((std::uint64_t{0xB} << 48) | 7, 0xA5, 0xC);
    ASSERT_TRUE(word.ok()) << word.status().message();
    const auto bytes = LittleEndian(word.value());
    EXPECT_EQ(std::to_integer<unsigned>(bytes[0]), 7u);
    for (std::size_t i = 1; i < 6; ++i) {
        EXPECT_EQ(std::to_integer<unsigned>(bytes[i]), 0u) << "id byte " << i;
    }
    EXPECT_EQ(std::to_integer<unsigned>(bytes[6]), 0x5Bu);
    EXPECT_EQ(std::to_integer<unsigned>(bytes[7]), 0xCAu);

    const Keystone k = Keystone::Decode(word.value());
    EXPECT_EQ(k.id, (std::uint64_t{0xB} << 48) | 7);
    EXPECT_EQ(k.flags, 0xA5u);
    EXPECT_EQ(k.reserved, 0xCu);
    auto id = KeystoneIdOfPayload(bytes);
    ASSERT_TRUE(id.ok()) << id.status().message();
    EXPECT_EQ(id.value(), (std::uint64_t{0xB} << 48) | 7);
}

TEST(KeystoneWidthTest, APageInitInTheUpperFourBitsRoundTripsAndFormatsItsLeaf) {
    // A btree leaf, redo's other branch for a PAGE_INIT with a min_key; the
    // heap page is the next cell's.
    wal::PageInitPayload fields{};
    fields.min_key = kBit48 + 1;
    fields.page_type = static_cast<std::uint8_t>(PageType::kBtreeLeaf);

    std::array<std::byte, wal::kPageInitPayloadSize> buf{};
    auto n = wal::EncodePageInit(buf, fields);
    ASSERT_TRUE(n.ok()) << n.status().message();
    auto decoded = wal::DecodePageInit(std::span<const std::byte>(buf).first(n.value()));
    ASSERT_TRUE(decoded.ok()) << decoded.status().message();
    EXPECT_EQ(decoded.value().min_key, kBit48 + 1);

    // What redo does with the decoded record (`wal/redo.cpp`'s
    // ApplyPageInit): format the page with that min_key.
    storage::InMemoryPageStore store(8);
    auto page = store.CreateNew();
    ASSERT_TRUE(page.ok()) << page.status().message();
    auto view = heap::PageView::CreateEmptyAs(page.value().second.bytes(), decoded.value().min_key,
                                              PageType::kBtreeLeaf, /*owner_oid=*/0);
    ASSERT_TRUE(view.ok()) << view.status().message();
    EXPECT_EQ(view.value().min_key(), kBit48 + 1);
}

TEST(KeystoneWidthTest, AHeapPageAndASeparatorTakeAnIdInTheUpperFourBits) {
    storage::InMemoryPageStore store(128);

    auto heap_page = store.CreateNew();
    ASSERT_TRUE(heap_page.ok()) << heap_page.status().message();
    auto heap = heap::PageView::CreateEmpty(heap_page.value().second.bytes(), kBit48 + 1);
    ASSERT_TRUE(heap.ok()) << heap.status().message();
    EXPECT_EQ(heap.value().min_key(), kBit48 + 1);

    auto inner_page = store.CreateNew();
    ASSERT_TRUE(inner_page.ok()) << inner_page.status().message();
    auto node = btree::InternalView::CreateEmpty(inner_page.value().second.bytes(), /*level=*/1,
                                                 /*leftmost=*/10, /*owner_oid=*/0);
    ASSERT_TRUE(node.ok()) << node.status().message();
    const Status sep = node.value().InsertEntry(kBit48 + 1, /*child=*/11);
    ASSERT_TRUE(sep.ok()) << sep.message();
    EXPECT_EQ(node.value().ChildFor(kBit48 + 1), 11u);
    EXPECT_EQ(node.value().ChildFor(kBit48), 10u);
    EXPECT_EQ(node.value().ChildFor(kFiftyTwoBitMax), 11u);
}

}  // namespace
}  // namespace kds
