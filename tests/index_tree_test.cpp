#include "kds/storage/index/index_tree.hpp"

#include <algorithm>
#include <cstring>
#include <functional>
#include <random>
#include <set>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "kds/base/contention.hpp"
#include "kds/storage/in_memory_page_store.hpp"
#include "kds/storage/index/index_page.hpp"
#include "kds/storage/page_header.hpp"

#include "act_on_fetch_store.hpp"
#include "device_room.hpp"
#include "tree_structure.hpp"

// The secondary index tree (docs/spec/index.md §4, workplan IX02).
//
// What separates this from btree_test.cpp is the thing the whole page class
// exists for: **keys arrive out of order and a full page divides.** The
// clustered tree refuses that case on purpose; here it is the ordinary path,
// so these tests drive it deliberately - random insertion, narrow pages, and
// enough entries to split every level including the root.
//
// Three properties are load-bearing and are asserted rather than assumed:
//
//   1. **A separator is the low key of the subtree it points at.** An
//      internal split *pushes* its median up and a leaf split *copies* its
//      boundary up; getting either backwards lands a descent one page off
//      and loses rows silently.
//   2. **Duplicate keys stay reachable.** A secondary key is not unique, so
//      duplicates straddle leaf boundaries - the reason the sort key is
//      the whole entry, not the key, and the reason a probe is zero-padded
//      rather than shortened.
//   3. **A walk is in key order and complete.** Everything inserted comes
//      back, once, sorted.

namespace kds::index {
namespace {

// A tiny index: a 4-byte key, so a leaf holds 8144 / (4 + 8) = 678 entries.
// Narrow enough that a few thousand inserts split every level.
constexpr std::uint16_t kKeyWidth = 4;

IndexLayout Layout(std::uint16_t key_width = kKeyWidth, std::uint16_t covered = 0) {
    return IndexLayout{key_width, covered};
}

// A key whose bytes order like the integer, which is what the real encoder
// produces (exec/index_key.hpp) and all this layer cares about.
std::vector<std::byte> Key(std::uint32_t v, std::uint16_t width = kKeyWidth) {
    std::vector<std::byte> out(width, std::byte{0});
    for (std::uint16_t i = 0; i < width && i < 4; ++i) {
        out[width - 1 - i] = static_cast<std::byte>((v >> (8 * i)) & 0xFF);
    }
    return out;
}

std::uint32_t KeyOf(std::span<const std::byte> key) {
    std::uint32_t v = 0;
    for (std::size_t i = 0; i < key.size(); ++i) {
        v = (v << 8) | static_cast<std::uint32_t>(key[i]);
    }
    return v;
}

// A fresh store with the index's root already formatted.
struct Fixture {
    storage::InMemoryPageStore store;
    PageId root = kInvalidPageId;
    IndexLayout layout;

    explicit Fixture(IndexLayout l = Layout()) : layout(l) {
        auto created = store.CreateNew();
        EXPECT_TRUE(created.ok()) << created.status().message();
        root = created.value().first;
        Status s = FormatRoot(created.value().second.bytes(), layout, /*owner_oid=*/0);
        EXPECT_TRUE(s.ok()) << s.message();
    }

    Status Insert(std::uint32_t key, std::uint64_t tuple_key,
                  std::span<const std::byte> covered = {}) {
        auto out = IndexInsert(store, root, layout, Key(key, layout.key_width), tuple_key, covered, /*owner_oid=*/0);
        if (!out.ok()) return out.status();
        if (out.value().new_root != kInvalidPageId) root = out.value().new_root;
        return Status::OK();
    }

    // Every (key, tuple key) in the tree, in walk order.
    std::vector<std::pair<std::uint32_t, std::uint64_t>> Walk() {
        std::vector<std::pair<std::uint32_t, std::uint64_t>> out;
        Status s = IndexVisit(
            store, root, layout, storage::PageAccess::kRead,
            [&](PageId, IndexLeafView& leaf,
                std::uint16_t idx) -> StatusOr<storage::VisitControl> {
                auto entry = leaf.Entry(idx);
                if (!entry.ok()) return entry.status();
                out.emplace_back(KeyOf(entry.value().subspan(0, layout.key_width)),
                                 GetIndexTupleKey(entry.value().subspan(layout.key_width)));
                return storage::VisitControl::kContinue;
            });
        EXPECT_TRUE(s.ok()) << s.message();
        return out;
    }

    // The tuple keys carrying `key`, found the way a probe does: from the first
    // entry at or above it, rightwards while the key still matches.
    std::vector<std::uint64_t> Probe(std::uint32_t key) {
        std::vector<std::byte> sort_key(layout.sort_key_width(), std::byte{0});
        auto k = Key(key, layout.key_width);
        std::memcpy(sort_key.data(), k.data(), k.size());  // tuple key left zero: the lower bound

        std::vector<std::uint64_t> out;
        Status s = IndexVisitAtOrAbove(
            store, root, layout, sort_key,
            [&](PageId, IndexLeafView& page,
                std::uint16_t idx) -> StatusOr<storage::VisitControl> {
                auto entry = page.Entry(idx);
                if (!entry.ok()) return entry.status();
                const std::uint32_t found = KeyOf(entry.value().subspan(0, layout.key_width));
                EXPECT_GE(found, key) << "an entry below the bound was handed out";
                if (found > key) return storage::VisitControl::kStop;
                out.push_back(GetIndexTupleKey(entry.value().subspan(layout.key_width)));
                return storage::VisitControl::kContinue;
            });
        EXPECT_TRUE(s.ok()) << s.message();
        return out;
    }
};

// ---- One page -----------------------------------------------------------

TEST(IndexTreeTest, AFreshRootIsOneEmptyLeaf) {
    Fixture f;
    auto height = IndexHeight(f.store, f.root, f.layout);
    ASSERT_TRUE(height.ok()) << height.status().message();
    EXPECT_EQ(1, height.value());

    auto leaves = IndexLeafCount(f.store, f.root, f.layout);
    ASSERT_TRUE(leaves.ok());
    EXPECT_EQ(1u, leaves.value());

    EXPECT_TRUE(f.Walk().empty());
}

TEST(IndexTreeTest, EntriesComeBackInKeyOrderWhateverOrderTheyArrived) {
    Fixture f;
    // Deliberately adversarial for the clustered tree's append-only split:
    // descending, then interleaved.
    for (std::uint32_t k = 50; k >= 1; --k) ASSERT_TRUE(f.Insert(k, k).ok());
    for (std::uint32_t k = 100; k > 50; --k) ASSERT_TRUE(f.Insert(k, k).ok());

    const auto walked = f.Walk();
    ASSERT_EQ(100u, walked.size());
    for (std::size_t i = 0; i < walked.size(); ++i) {
        EXPECT_EQ(static_cast<std::uint32_t>(i + 1), walked[i].first);
    }
}

// ---- Splitting ----------------------------------------------------------

// Inserts `count` keys in shuffled order, then asserts the tree came back
// complete, sorted, and reachable by descent as well as by walk - the two
// being different failures. A walk follows sibling links and would survive a
// separator pointing one page off; a probe would not.
void ExpectCompleteAfterRandomInserts(Fixture& f, std::uint32_t count) {
    std::vector<std::uint32_t> keys(count);
    for (std::uint32_t i = 0; i < count; ++i) keys[i] = i;
    std::shuffle(keys.begin(), keys.end(), std::mt19937(12345));

    for (std::uint32_t i = 0; i < count; ++i) {
        ASSERT_TRUE(f.Insert(keys[i], keys[i] + 1).ok()) << "key " << keys[i];
    }

    const auto walked = f.Walk();
    ASSERT_EQ(count, walked.size());
    for (std::uint32_t i = 0; i < count; ++i) {
        // Every tuple key still attached to its own key, which is what a division
        // that moved an entry to the wrong half would break.
        EXPECT_EQ(i, walked[i].first);
        EXPECT_EQ(i + 1, walked[i].second);
    }

    for (std::uint32_t i = 0; i < count; i += 97) {
        const auto tuple_keys = f.Probe(i);
        ASSERT_EQ(1u, tuple_keys.size()) << "key " << i;
        EXPECT_EQ(i + 1, tuple_keys[0]);
    }
}

TEST(IndexTreeTest, RandomInsertsStayCompleteAcrossManyLeafSplits) {
    // 40,000 entries at 678 per leaf, halved by each split, is ~120 leaves -
    // enough to divide leaves constantly and to fill one internal level.
    Fixture f;
    ExpectCompleteAfterRandomInserts(f, 40000);

    auto height = IndexHeight(f.store, f.root, f.layout);
    ASSERT_TRUE(height.ok());
    EXPECT_GE(height.value(), 2) << "no leaf split; this test is not exercising the path";
}

TEST(IndexTreeTest, ADeepTreeSplitsItsInternalNodesAndItsRoot) {
    // Leaf splits alone never reach the internal-node split or the root
    // growth above it - with a 678-entry fan-out that needs ~170,000 rows.
    // A wide key gets there directly: 1,000 bytes puts 8 entries in a leaf
    // and 8 in a node, so a few thousand inserts propagate splits through
    // every level several times over. The same arithmetic a real index on a
    // wide composite key would have.
    Fixture f(Layout(/*key_width=*/1000));
    ExpectCompleteAfterRandomInserts(f, 3000);

    auto height = IndexHeight(f.store, f.root, f.layout);
    ASSERT_TRUE(height.ok());
    EXPECT_GE(height.value(), 4) << "the root never split; the push-up path is untested";
}

TEST(IndexTreeTest, EveryLeafsKeysSitBelowItsRightSiblings) {
    // The structural invariant a bad split breaks first, checked directly
    // against the sibling links rather than inferred from the walk.
    Fixture f;
    for (std::uint32_t i = 0; i < 5000; ++i) ASSERT_TRUE(f.Insert((i * 7919) % 5000, i + 1).ok());

    std::uint32_t previous_high = 0;
    bool first = true;
    Status s = IndexVisit(f.store, f.root, f.layout, storage::PageAccess::kRead,
                          [&](PageId, IndexLeafView& leaf,
                              std::uint16_t idx) -> StatusOr<storage::VisitControl> {
                              auto entry = leaf.Entry(idx);
                              if (!entry.ok()) return entry.status();
                              const std::uint32_t key =
                                  KeyOf(entry.value().subspan(0, f.layout.key_width));
                              // Braced: EXPECT_LE expands to an if/else, so
                              // an unbraced guard dangles the else onto it.
                              if (!first) {
                                  EXPECT_LE(previous_high, key);
                              }
                              previous_high = key;
                              first = false;
                              return storage::VisitControl::kContinue;
                          });
    ASSERT_TRUE(s.ok()) << s.message();
}

// ---- Duplicates ---------------------------------------------------------

TEST(IndexTreeTest, ADuplicatedKeyStaysReachableAcrossLeafBoundaries) {
    // The case a sort key wider than the key exists for. 2,000 entries share one
    // key, which is three leaves' worth, so the duplicates certainly
    // straddle boundaries and a separator lands inside the run.
    Fixture f;
    constexpr std::uint64_t kDuplicates = 2000;
    for (std::uint64_t tuple_key = 1; tuple_key <= kDuplicates; ++tuple_key) ASSERT_TRUE(f.Insert(42, tuple_key).ok());
    // Neighbours on both sides, so a probe that over- or under-shoots shows.
    for (std::uint64_t tuple_key = 1; tuple_key <= 500; ++tuple_key) ASSERT_TRUE(f.Insert(41, 100000 + tuple_key).ok());
    for (std::uint64_t tuple_key = 1; tuple_key <= 500; ++tuple_key) ASSERT_TRUE(f.Insert(43, 200000 + tuple_key).ok());

    const auto tuple_keys = f.Probe(42);
    ASSERT_EQ(kDuplicates, tuple_keys.size());
    for (std::uint64_t i = 0; i < kDuplicates; ++i) EXPECT_EQ(i + 1, tuple_keys[i]);
}

TEST(IndexTreeTest, AByteIdenticalEntryIsReportedRatherThanStoredTwice) {
    // Nothing reclaims an index entry, and a probe that resolved one tuple key
    // twice would emit its row twice.
    Fixture f;
    ASSERT_TRUE(f.Insert(7, 3).ok());

    auto again = IndexInsert(f.store, f.root, f.layout, Key(7), 3, {}, /*owner_oid=*/0);
    ASSERT_TRUE(again.ok()) << again.status().message();
    EXPECT_TRUE(again.value().already_present);
    EXPECT_FALSE(again.value().restructured());

    EXPECT_EQ(1u, f.Walk().size());
}

TEST(IndexTreeTest, TwoEntriesDifferingOnlyInCoveredBytesAreBothKept) {
    // A covered column that changed is *information*, not noise: the entry
    // carrying the new value is what a later probe filters on.
    Fixture f(Layout(kKeyWidth, /*covered=*/4));
    const std::vector<std::byte> a(4, std::byte{0x11});
    const std::vector<std::byte> b(4, std::byte{0x22});

    ASSERT_TRUE(f.Insert(7, 3, a).ok());
    ASSERT_TRUE(f.Insert(7, 3, b).ok());
    EXPECT_EQ(2u, f.Walk().size());

    // ...and a third that repeats one of them is still deduplicated.
    auto third = IndexInsert(f.store, f.root, f.layout, Key(7), 3, b, /*owner_oid=*/0);
    ASSERT_TRUE(third.ok());
    EXPECT_TRUE(third.value().already_present);
    EXPECT_EQ(2u, f.Walk().size());
}

// ---- Seeks and stopping -------------------------------------------------

TEST(IndexTreeTest, AProbeForAnAbsentKeyReturnsNothingWithoutFailing) {
    Fixture f;
    for (std::uint32_t k = 0; k < 3000; k += 2) ASSERT_TRUE(f.Insert(k, k + 1).ok());
    EXPECT_TRUE(f.Probe(1501).empty());
    // Past the right edge, where the descent runs off the end of the tree.
    EXPECT_TRUE(f.Probe(999999).empty());
}

TEST(IndexTreeTest, AStopEndsTheWalkSuccessfully) {
    Fixture f;
    for (std::uint32_t k = 0; k < 2000; ++k) ASSERT_TRUE(f.Insert(k, k + 1).ok());

    int seen = 0;
    Status s = IndexVisit(f.store, f.root, f.layout, storage::PageAccess::kRead,
                          [&](PageId, IndexLeafView&,
                              std::uint16_t) -> StatusOr<storage::VisitControl> {
                              return ++seen == 5 ? storage::VisitControl::kStop
                                                 : storage::VisitControl::kContinue;
                          });
    EXPECT_TRUE(s.ok()) << s.message();
    EXPECT_EQ(5, seen);
}

TEST(IndexTreeTest, AVisitorReturningAnOkStatusWithNoControlIsADefect) {
    Fixture f;
    ASSERT_TRUE(f.Insert(1, 1).ok());
    Status s = IndexVisit(
        f.store, f.root, f.layout, storage::PageAccess::kRead,
        [](PageId, IndexLeafView&, std::uint16_t) -> StatusOr<storage::VisitControl> {
            return Status::OK();
        });
    EXPECT_FALSE(s.ok());
    EXPECT_EQ(StatusCode::kInvalidArgument, s.code());
}

// ---- Refusals and damage ------------------------------------------------

TEST(IndexTreeTest, ALayoutNoPageCouldSplitIsRefused) {
    // Where a large COVERING clause is refused: by arithmetic, at
    // declaration, rather than by an insert that fails much later.
    EXPECT_FALSE(CheckIndexLayout(Layout(kKeyWidth, /*covered=*/8000)).ok());
    EXPECT_FALSE(CheckIndexLayout(Layout(/*key_width=*/0)).ok());
    EXPECT_TRUE(CheckIndexLayout(Layout(kKeyWidth, /*covered=*/64)).ok());
}

TEST(IndexTreeTest, AWidthDisagreeingWithTheIndexIsCorruptionNotAReinterpretation) {
    // The checked half of index_page.hpp's redundancy: the page says what it
    // holds, and a page that disagrees with the catalog is damage.
    Fixture f;
    ASSERT_TRUE(f.Insert(1, 1).ok());

    IndexLayout wrong = f.layout;
    wrong.key_width = kKeyWidth + 4;

    std::vector<std::byte> probe(wrong.sort_key_width(), std::byte{0});
    auto seek = IndexSeekLeaf(f.store, f.root, wrong, probe);
    EXPECT_FALSE(seek.ok());
    EXPECT_EQ(StatusCode::kCorruption, seek.status().code());
}

TEST(IndexTreeTest, ACorruptedLeafIsRejectedRatherThanDescended) {
    Fixture f;
    for (std::uint32_t k = 0; k < 100; ++k) ASSERT_TRUE(f.Insert(k, k + 1).ok());

    // Claim more entries than the page can hold. A build that trusted the
    // count would read past the array; this one must say so.
    auto page = f.store.Get(f.root);
    ASSERT_TRUE(page.ok());
    const std::uint16_t absurd = 60000;
    std::memcpy(page.value().bytes().data() + kIndexHeaderOffset + kIndexLeafNrEntriesOffset, &absurd,
                sizeof(absurd));

    std::vector<std::byte> probe(f.layout.sort_key_width(), std::byte{0});
    auto seek = IndexSeekLeaf(f.store, f.root, f.layout, probe);
    EXPECT_FALSE(seek.ok());
    EXPECT_EQ(StatusCode::kCorruption, seek.status().code());
}

TEST(IndexTreeTest, ALeafChainThatLinksBackIntoItselfIsCorruptionNotAHang) {
    // The leaf walks' bound is a cycle check, not a 2^20-page budget an
    // index past 8 GiB of leaves met on every whole walk (the audit's G19).
    Fixture f(Layout(/*key_width=*/1000));
    for (std::uint32_t k = 0; k < 40; ++k) ASSERT_TRUE(f.Insert(k, k + 1).ok());
    std::vector<PageId> leaves;
    Status walked = IndexVisit(
        f.store, f.root, f.layout, storage::PageAccess::kRead,
        [&](PageId page, IndexLeafView&, std::uint16_t) -> StatusOr<storage::VisitControl> {
            if (leaves.empty() || leaves.back() != page) leaves.push_back(page);
            return storage::VisitControl::kContinue;
        });
    ASSERT_TRUE(walked.ok()) << walked.message();
    ASSERT_GE(leaves.size(), 3u) << "the fixture must span leaves to prove anything";
    auto last = f.store.Get(leaves.back());
    ASSERT_TRUE(last.ok()) << last.status().message();
    IndexLeafView(last.value().bytes()).set_right_sibling(leaves[1]);
    last.value().Release();

    Status s = IndexVisit(
        f.store, f.root, f.layout, storage::PageAccess::kRead,
        [](PageId, IndexLeafView&, std::uint16_t) -> StatusOr<storage::VisitControl> {
            return storage::VisitControl::kContinue;
        });
    EXPECT_EQ(s.code(), StatusCode::kCorruption) << s.message();
    EXPECT_NE(s.message().find("revisits"), std::string::npos) << s.message();
    auto count = IndexLeafCount(f.store, f.root, f.layout);
    ASSERT_FALSE(count.ok());
    EXPECT_NE(count.status().message().find("revisits"), std::string::npos)
        << count.status().message();
}

TEST(IndexTreeTest, TheClusteredTreesPagesAreNotThisTrees) {
    // An index tree handed a clustered-tree root must say so rather than
    // parse a heap page's slot directory as an entry array.
    Fixture f;
    auto page = f.store.Get(f.root);
    ASSERT_TRUE(page.ok());
    storage::FormatPage(page.value().bytes(), PageType::kBtreeLeaf);

    std::vector<std::byte> probe(f.layout.sort_key_width(), std::byte{0});
    auto seek = IndexSeekLeaf(f.store, f.root, f.layout, probe);
    EXPECT_FALSE(seek.ok());
    EXPECT_EQ(StatusCode::kCorruption, seek.status().code());
}

// ---- What the WAL will be told ------------------------------------------

TEST(IndexTreeTest, AnOrdinaryInsertReportsNoStructureAndASplitReportsBoth) {
    // `changes()` names pages **no record type describes**, so a plain
    // append reports none: the entry bytes describe it completely and the
    // caller logs one small INDEX_INSERT instead of an 8 KB page image
    // (wal/record.hpp). This asserted the opposite when IX02 landed, before
    // there was a record type to describe an entry.
    Fixture f;
    auto first = IndexInsert(f.store, f.root, f.layout, Key(1), 1, {}, /*owner_oid=*/0);
    ASSERT_TRUE(first.ok());
    EXPECT_FALSE(first.value().restructured());
    EXPECT_TRUE(first.value().changes().empty());

    // Fill the root leaf, then one more.
    const std::uint16_t per_leaf = MaxLeafEntries(f.layout);
    for (std::uint32_t k = 2; k <= per_leaf; ++k) {
        ASSERT_TRUE(f.Insert(k, k).ok()) << "key " << k;
    }
    auto split = IndexInsert(f.store, f.root, f.layout, Key(per_leaf + 1), per_leaf + 1, {}, /*owner_oid=*/0);
    ASSERT_TRUE(split.ok()) << split.status().message();
    EXPECT_TRUE(split.value().restructured());
    EXPECT_NE(kInvalidPageId, split.value().new_root) << "the first split must grow a root";

    // The new leaf, the old one, and the new root - each named exactly once.
    const auto changes = split.value().changes();
    const std::set<PageId> named(changes.begin(), changes.end());
    EXPECT_EQ(3u, changes.size());
    EXPECT_EQ(3u, named.size()) << "a page is named twice";
    EXPECT_EQ(1u, named.count(f.root)) << "the split leaf is rewritten";
    EXPECT_EQ(1u, named.count(split.value().new_root));
}


TEST(IndexTreeTest, ADivideWhoseSecondPageTheDeviceRefusesWritesNothing) {
    // btree_test.cpp's cell of the same name, for the index tree: the root
    // leaf's divide needs its new leaf and a root, the device holds one more
    // page and refuses to grow for the second. Both are claimed before the
    // leaf is touched, so the refusal leaves the tree as it was. Killed by
    // claiming nothing: the leaf divides and links its new half, and no
    // parent routes to it.
    auto device = storage::MemoryPageDevice::Create(/*extent_pages=*/1, /*initial_pages=*/0);
    ASSERT_TRUE(device.ok()) << device.status().message();
    auto opened = storage::DevicePageStore::Open(*device.value(), storage::FrameCapacity{256},
                                                 /*first_new_page_id=*/16);
    ASSERT_TRUE(opened.ok()) << opened.status().message();
    storage::DevicePageStore& store = *opened.value();
    const IndexLayout layout = Layout();
    PageId root = kInvalidPageId;
    {
        auto created = store.CreateNew();
        ASSERT_TRUE(created.ok()) << created.status().message();
        root = created.value().first;
        ASSERT_TRUE(FormatRoot(created.value().second.bytes(), layout, /*owner_oid=*/0).ok());
    }
    const std::uint16_t per_leaf = MaxLeafEntries(layout);
    for (std::uint32_t k = 1; k <= per_leaf; ++k) {
        auto placed = IndexInsert(store, root, layout, Key(2 * k), k, {}, /*owner_oid=*/0);
        ASSERT_TRUE(placed.ok()) << placed.status().message();
        ASSERT_EQ(placed.value().new_root, kInvalidPageId) << "the fill already split";
    }

    testing_device::LeaveRoomForOnePage(*device.value(), store);
    const std::uint32_t allocated = store.allocated_pages();

    device.value()->FailNextGrow(Status::IoError("injected: the device cannot grow"));
    auto refused = IndexInsert(store, root, layout, Key(3), per_leaf + 1, {}, /*owner_oid=*/0);
    device.value()->ClearInjections();
    ASSERT_FALSE(refused.ok()) << "the root's creation needed the device to grow";
    EXPECT_EQ(refused.status().code(), StatusCode::kIoError) << refused.status().message();
    EXPECT_EQ(store.allocated_pages(), allocated) << "a claim was not given back";
    {
        auto bytes = store.Get(root);
        ASSERT_TRUE(bytes.ok()) << bytes.status().message();
        IndexLeafView leaf(bytes.value().bytes());
        EXPECT_EQ(leaf.right_sibling(), kInvalidPageId) << "the leaf divided before the refusal";
        EXPECT_EQ(leaf.entry_count(), per_leaf);
    }

    auto grown = IndexInsert(store, root, layout, Key(3), per_leaf + 1, {}, /*owner_oid=*/0);
    ASSERT_TRUE(grown.ok()) << grown.status().message();
    EXPECT_NE(grown.value().new_root, kInvalidPageId);
}

TEST(IndexTreeTest, AGrowthWhoseAnchorCannotBeReadWritesNothing) {
    // btree_test.cpp's cell of the same name, for the index tree: the root
    // leaf's divide grows a root, whose anchor the device cannot read. It is
    // pinned before the divide writes, so the refusal leaves the tree as it
    // was, and the pin outlives the insert's return. Killed by pinning
    // nothing, and by fetching the anchor without keeping it.
    auto device = storage::MemoryPageDevice::Create(/*extent_pages=*/8, /*initial_pages=*/0);
    ASSERT_TRUE(device.ok()) << device.status().message();
    const IndexLayout layout = Layout();
    const std::uint16_t per_leaf = MaxLeafEntries(layout);
    PageId root = kInvalidPageId;
    PageId anchor = kInvalidPageId;
    {
        auto first = storage::DevicePageStore::Open(*device.value(), storage::FrameCapacity{256},
                                                    /*first_new_page_id=*/16);
        ASSERT_TRUE(first.ok()) << first.status().message();
        storage::DevicePageStore& store = *first.value();
        {
            auto created = store.CreateNew();
            ASSERT_TRUE(created.ok()) << created.status().message();
            root = created.value().first;
            ASSERT_TRUE(FormatRoot(created.value().second.bytes(), layout, /*owner_oid=*/0).ok());
        }
        for (std::uint32_t k = 1; k <= per_leaf; ++k) {
            auto placed = IndexInsert(store, root, layout, Key(2 * k), k, {}, /*owner_oid=*/0);
            ASSERT_TRUE(placed.ok()) << placed.status().message();
        }
        auto made = store.CreateNew();
        ASSERT_TRUE(made.ok()) << made.status().message();
        anchor = made.value().first;
        storage::FormatPage(made.value().second.bytes(), PageType::kAnchor);
        made.value().second.Release();
        ASSERT_TRUE(store.Sync().ok());
    }

    // The tree and the free map's region resident, the anchor not.
    auto opened = storage::DevicePageStore::Open(*device.value(), storage::FrameCapacity{256},
                                                 /*first_new_page_id=*/16);
    ASSERT_TRUE(opened.ok()) << opened.status().message();
    storage::DevicePageStore& store = *opened.value();
    ASSERT_TRUE(store.GetForRead(root).ok());
    ASSERT_TRUE(store.CreateNew().ok());

    device.value()->FailNextRead(Status::IoError("injected: the anchor cannot be read"));
    auto refused = IndexInsert(store, root, layout, Key(3), per_leaf + 1, {}, /*owner_oid=*/0,
                               anchor);
    device.value()->ClearInjections();
    ASSERT_FALSE(refused.ok()) << "the growth's anchor was not fetched before its writes";
    EXPECT_NE(refused.status().message().find("the anchor cannot be read"), std::string::npos)
        << refused.status().message();
    {
        auto bytes = store.Get(root);
        ASSERT_TRUE(bytes.ok()) << bytes.status().message();
        IndexLeafView leaf(bytes.value().bytes());
        EXPECT_EQ(leaf.right_sibling(), kInvalidPageId) << "the leaf divided before the refusal";
        EXPECT_EQ(leaf.entry_count(), per_leaf);
    }

    auto grown = IndexInsert(store, root, layout, Key(3), per_leaf + 1, {}, /*owner_oid=*/0,
                             anchor);
    ASSERT_TRUE(grown.ok()) << grown.status().message();
    EXPECT_NE(grown.value().new_root, kInvalidPageId);
    // The holds dropped, the anchor's pin is what is left, until it is given back.
    grown.value().held.clear();
    EXPECT_EQ(store.live_pins(), 1u) << "the growth did not keep its anchor pinned";
    grown.value().anchor.Release();
    EXPECT_EQ(store.live_pins(), 0u);
}

// ---- Two cores in one index (AT-S15) ------------------------------------
//
// Since AT-S5 a write runs where its session is, so two cores maintain one
// index. A write descent cannot hold what it found: there is no latch
// coupling, so the parent is released before the leaf is read at all, and
// another core's divide can run in that gap. Below a level-1 node the leaf
// is then fetched exclusive at once (DK's D1), so there is no second gap
// between a shared read and an exclusive one; the first cell pins that.
// The others put a divide in the gap that remains, by hand, on the fetch it
// ends with; `index_race_test.cpp` asks the same question with real
// threads.
//
// **Mutation**: drop the coverage arm from `DescendTo` (the `break` on a
// leaf that no longer covers the key) and the outrun cell misplaces the
// entry, and the stale-root cell admits it into a subtree the root no
// longer reaches. Restore the shared read and the re-fetch and the first
// cell fails.

using DivideOnFetchStore = testing_race::ActOnFetchStore;

// A two-leaf index whose **left** leaf is full, so the next entry routed
// there divides it. Keys 0..per_leaf ascending divide the root leaf at its
// midpoint (keys 0..338 stay, 339.. move); then keys 0..338 again under
// tuple key 2 refill the left half. Returns the left leaf.
PageId BuildFullLeftLeaf(Fixture& f) {
    const std::uint16_t per_leaf = MaxLeafEntries(f.layout);
    for (std::uint32_t k = 0; k <= per_leaf; ++k) EXPECT_TRUE(f.Insert(k, 1).ok()) << k;
    const std::uint32_t kept = per_leaf / 2;
    for (std::uint32_t k = 0; k < kept; ++k) EXPECT_TRUE(f.Insert(k, 2).ok()) << k;

    std::vector<std::byte> zero(f.layout.sort_key_width(), std::byte{0});
    auto left = IndexSeekLeaf(f.store, f.root, f.layout, zero);
    EXPECT_TRUE(left.ok()) << left.status().message();
    auto bytes = f.store.GetForRead(left.value());
    EXPECT_TRUE(bytes.ok()) << bytes.status().message();
    EXPECT_TRUE(IndexLeafView(bytes.value().bytes()).IsFull())
        << "the left leaf must be full, or the other core's insert does not divide it";
    return left.value();
}

// **The tree's structural invariant**, asked of the whole chain rather
// than of one key: every sort key sits above the one before it, across leaf
// boundaries - strictly, since no two entries share one. An entry placed in
// a leaf that had given its key to the right sibling is the first thing
// this sees.
void ExpectSortKeysAscend(Fixture& f) {
    std::vector<std::byte> previous;
    Status s = IndexVisit(
        f.store, f.root, f.layout, storage::PageAccess::kRead,
        [&](PageId page_id, IndexLeafView& leaf,
            std::uint16_t idx) -> StatusOr<storage::VisitControl> {
            auto key = leaf.Entry(idx);
            if (!key.ok()) return key.status();
            if (!previous.empty()) {
                EXPECT_LT(std::memcmp(previous.data(), key.value().data(), previous.size()), 0)
                    << "entry " << idx << " of leaf " << page_id << " (key "
                    << KeyOf(key.value().subspan(0, f.layout.key_width))
                    << ") does not sort above the entry before it";
            }
            previous.assign(key.value().begin(), key.value().end());
            return storage::VisitControl::kContinue;
        });
    ASSERT_TRUE(s.ok()) << s.message();
}

// A's key: in the left leaf's **upper** half, so another core's divide
// moves its place to the new right sibling. B's sorts low and stays left.
constexpr std::uint32_t kKeyA = 300;
constexpr std::uint32_t kKeyB = 10;
constexpr std::uint64_t kTupleKeyNew = 3;  // neither 1 nor 2: the tuple keys the fill used

void ExpectAsEntryReachable(Fixture& f) {
    EXPECT_EQ((std::vector<std::uint64_t>{1, 2, kTupleKeyNew}), f.Probe(kKeyA))
        << "a probe for A's key must find A's entry beside the two the fill placed";
    ExpectSortKeysAscend(f);
}

TEST(IndexTreeTest, AWriteDescentTakesItsLeafExclusiveInOneFetch) {
    // **DK's D1.** The root's stored `level` says its child is a leaf, so
    // A's descent asks for the leaf exclusive, once, and never holds it
    // shared: there is no window between a shared read and an exclusive
    // re-fetch for another core's divide to land in.
    Fixture f;
    const PageId left = BuildFullLeftLeaf(f);
    DivideOnFetchStore store(f.store);
    store.OnFetch(left, /*nth=*/1, [] {});  // records the leaf's fetches from here

    auto placed = IndexInsert(store, f.root, f.layout, Key(kKeyA), kTupleKeyNew, {}, /*owner_oid=*/0);
    ASSERT_TRUE(placed.ok()) << placed.status().message();
    EXPECT_EQ("X", store.watched_modes())
        << "the write descent's fetches of its leaf, S shared and X exclusive";
    ExpectAsEntryReachable(f);
}

TEST(IndexTreeTest, AnEntryBelowItsLeafsLastOneAsksNoSibling) {
    // Every entry of a leaf sorts below its sibling's first, so the leaf's
    // own last entry answers the coverage check.
    Fixture f;
    const PageId left = BuildFullLeftLeaf(f);
    PageId right = kInvalidPageId;
    {
        auto ref = f.store.GetForRead(left);
        ASSERT_TRUE(ref.ok());
        right = IndexLeafView(ref.value().bytes()).right_sibling();
    }
    ASSERT_NE(right, kInvalidPageId);
    DivideOnFetchStore store(f.store);
    store.OnFetch(right, /*nth=*/1, [] {});

    auto placed = IndexInsert(store, f.root, f.layout, Key(kKeyA), kTupleKeyNew, {}, /*owner_oid=*/0);
    ASSERT_TRUE(placed.ok()) << placed.status().message();
    EXPECT_EQ("", store.watched_modes()) << "the right sibling was fetched";
    ExpectAsEntryReachable(f);
}

TEST(IndexTreeTest, ALeafDividedBeforeTheDescentReadsItIsNotWrittenPast) {
    // **The outrun.** The root is read and released before the leaf is
    // asked for, so B's divide can run before A has touched the leaf at all
    // (fetch 1). A comparison of the leaf across A's own two fetches sees
    // one unchanged leaf here; only a question of coverage sees the move.
    Fixture f;
    const PageId left = BuildFullLeftLeaf(f);
    DivideOnFetchStore store(f.store);
    store.OnFetch(left, /*nth=*/1, [&] { ASSERT_TRUE(f.Insert(kKeyB, kTupleKeyNew).ok()); });

    const std::uint64_t hops = Contention::Read().of(Tally::kDescentHops);
    auto placed = IndexInsert(store, f.root, f.layout, Key(kKeyA), kTupleKeyNew, {}, /*owner_oid=*/0);
    ASSERT_TRUE(placed.ok()) << placed.status().message();
    ASSERT_TRUE(store.fired()) << "the divide never ran; the cell tested nothing";
    EXPECT_EQ(Contention::Read().of(Tally::kDescentHops) - hops, 1u)
        << "the descent moved right once (DK's D2) rather than starting over";
    EXPECT_NE(left, placed.value().page_id)
        << "A's entry landed in the leaf that had already given its key away";
    ExpectAsEntryReachable(f);
}

TEST(IndexTreeTest, AnInsertFromARootThatHasSinceGrownIsRefusedOutsideItsSubtree) {
    // **A stale root** (`Catalog::AdoptRoot`'s note): a core whose
    // memo still names the pre-growth root descends into what is now the
    // new root's leftmost subtree. For a key that subtree no longer covers,
    // the coverage check refuses the insert retryable rather than placing
    // it where no descent from the current root looks.
    Fixture f;
    const std::uint16_t per_leaf = MaxLeafEntries(f.layout);
    for (std::uint32_t k = 0; k < per_leaf; ++k) ASSERT_TRUE(f.Insert(k, 1).ok()) << k;
    const PageId stale = f.root;
    ASSERT_TRUE(f.Insert(kKeyB, 2).ok());  // B divides the root leaf and grows a level
    ASSERT_NE(stale, f.root) << "the root must have grown, or there is no stale root";
    auto before = IndexEntryCount(f.store, f.root, f.layout);
    ASSERT_TRUE(before.ok()) << before.status().message();

    // The stale root is a leaf, so the write does not move right from it
    // (DK-Q10): `path[0]` must stay the root a growth goes over.
    const std::uint64_t hops = Contention::Read().of(Tally::kDescentHops);
    auto refused = IndexInsert(f.store, stale, f.layout, Key(600), kTupleKeyNew, {}, /*owner_oid=*/0);
    EXPECT_EQ(Contention::Read().of(Tally::kDescentHops), hops) << "a write hopped from the root";
    ASSERT_FALSE(refused.ok()) << "an entry for key 600 was placed through a stale root, in page "
                               << refused.value().page_id;
    EXPECT_EQ(StatusCode::kTxnConflict, refused.status().code()) << refused.status().message();
    auto after = IndexEntryCount(f.store, f.root, f.layout);
    ASSERT_TRUE(after.ok()) << after.status().message();
    EXPECT_EQ(before.value(), after.value()) << "a refused insert wrote an entry";

    // **Inside** the stale root's subtree the placement is the right one:
    // the old root is the new root's leftmost child, so the leaf it routes
    // to is the leaf the current root routes to. What a stale root still
    // gets wrong is the walk back up past it, when such an insert divides
    // - window 2, AT-S16's - and this insert does not divide.
    auto inside = IndexInsert(f.store, stale, f.layout, Key(5), kTupleKeyNew, {}, /*owner_oid=*/0);
    ASSERT_TRUE(inside.ok()) << inside.status().message();
    EXPECT_EQ(kInvalidPageId, inside.value().new_root);
    EXPECT_EQ((std::vector<std::uint64_t>{1, kTupleKeyNew}), f.Probe(5));
    ExpectSortKeysAscend(f);
}

// ---- The walk back up across cores (AT-S16) -----------------------------
//
// A divide inserts its separator into the parents its descent recorded,
// and the descent held none of them. Another core's divide of one of them
// in between moves the child to a new node the recorded parent no longer
// routes to (window 2 of the index-descent entry AT-S12 filed, closed and
// deleted at AT-S16).
// A 1,000-byte key puts eight entries in a leaf and eight in a node, so a
// few hundred inserts build every shape these cells need.
//
// **Mutations** (2026-09-28, 20 runs each, all killed 20/20): `FetchParent`
// accepting the recorded parent without asking it (the first cell);
// `SecureParents` growing over a marked root (the `*GrewOver*` cells).

PageId LeftmostAtLevel(Fixture& f, std::uint16_t level) {
    return testing_race::IndexLeftmostAtLevel(f.store, f.root, level);
}
std::vector<PageId> ChildrenOf(Fixture& f, PageId node) {
    return testing_race::IndexChildren(f.store, node);
}
bool NodeIsFull(Fixture& f, PageId node) {
    return testing_race::IndexPageIsFull(f.store, node, f.layout);
}
void ExpectEverySeparatorBoundsItsSubtree(Fixture& f) {
    testing_race::ExpectIndexSeparatorsBoundTheirSubtrees(f.store, f.root, f.layout);
}

TEST(IndexTreeTest, APromotionIntoAParentAnotherCoreDividedLandsInTheHalfHoldingItsLeaf) {
    // **Window 2.** P is a full level-1 node; A's key goes to P's last leaf
    // LA, which is full, so A divides LA and promotes into P. B's inserts
    // run on A's walk-up fetch of P and divide a leaf at P's other end,
    // which divides P: LA moves to P's new sibling. Promoting into the
    // recorded P then puts A's separator in the half that no longer
    // routes to LA.
    Fixture f(Layout(/*key_width=*/1000));
    for (std::uint32_t k = 1; k <= 600; ++k) ASSERT_TRUE(f.Insert(k * 10, 1).ok()) << k;
    const PageId parent = LeftmostAtLevel(f, 1);
    const PageId grandparent = LeftmostAtLevel(f, 2);
    ASSERT_NE(kInvalidPageId, grandparent) << "the tree must be at least three levels";

    // Key 0 under rising tuple keys sorts below everything, so it lands in P's
    // first leaf; each of its divides adds one separator to P.
    std::uint64_t tuple_key = 2;
    while (!NodeIsFull(f, parent)) ASSERT_TRUE(f.Insert(0, tuple_key++).ok());
    ASSERT_FALSE(NodeIsFull(f, grandparent))
        << "P's parent must have room, or B's divide of P grows the tree past A's root";

    const PageId leaf = ChildrenOf(f, parent).back();
    std::uint32_t key_a = 0;
    {
        auto bytes = f.store.GetForRead(leaf);
        ASSERT_TRUE(bytes.ok()) << bytes.status().message();
        IndexLeafView view(bytes.value().bytes());
        auto last = view.Entry(static_cast<std::uint16_t>(view.entry_count() - 1));
        ASSERT_TRUE(last.ok()) << last.status().message();
        key_a = KeyOf(last.value().subspan(0, f.layout.key_width));
    }
    ASSERT_GT(key_a, 0u) << "LA must hold keys above the run B inserts";
    while (!NodeIsFull(f, leaf)) ASSERT_TRUE(f.Insert(key_a, tuple_key++).ok());

    const std::uint64_t tuple_key_a = tuple_key++;
    DivideOnFetchStore store(f.store);
    store.OnFetch(parent, /*nth=*/2, [&] {
        while (ChildrenOf(f, parent).back() == leaf) ASSERT_TRUE(f.Insert(0, tuple_key++).ok());
    });
    const PageId root_before = f.root;
    auto placed = IndexInsert(store, f.root, f.layout, Key(key_a, f.layout.key_width), tuple_key_a, {},
                              /*owner_oid=*/0);
    ASSERT_TRUE(placed.ok()) << placed.status().message();
    ASSERT_TRUE(store.fired()) << "B's divide never ran; the cell tested nothing";
    ASSERT_EQ(root_before, f.root) << "B's divide must not have grown the tree";
    ASSERT_EQ(kInvalidPageId, placed.value().new_root);

    ExpectEverySeparatorBoundsItsSubtree(f);
    // An insert over A's new leaf's range routes there. Before the fix its
    // descent reached LA, whose right sibling bounds it below the key, and
    // was refused on every attempt.
    ASSERT_TRUE(f.Insert(key_a, tuple_key++).ok());
    const auto tuple_keys = f.Probe(key_a);
    EXPECT_NE(tuple_keys.end(), std::find(tuple_keys.begin(), tuple_keys.end(), tuple_key_a)) << "a probe misses A's entry";
    ExpectEverySeparatorBoundsItsSubtree(f);
}

// A stale-root cell's second core: inserts key 0 under rising tuple keys through
// `root`, which it keeps naming, until one insert has to divide a leaf -
// returning that insert's outcome. The ones before it land inside the stale
// root's subtree, which is still the right place for them.
StatusOr<IndexInsertResult> InsertUntilADivide(Fixture& f, PageId root, std::uint64_t& tuple_key) {
    for (int i = 0; i < 64; ++i) {
        const std::size_t before = f.Walk().size();
        auto out = IndexInsert(f.store, root, f.layout, Key(0, f.layout.key_width), tuple_key++, {},
                               /*owner_oid=*/0);
        if (!out.ok()) {
            EXPECT_EQ(before, f.Walk().size()) << "a refused insert wrote an entry";
            return out;
        }
        EXPECT_EQ(before + 1, f.Walk().size());
        if (out.value().restructured()) return out;
    }
    ADD_FAILURE() << "no insert divided a leaf; the cell tested nothing";
    return Status::NotFound("no insert divided a leaf");
}

TEST(IndexTreeTest, ARootAnotherCoreGrewOverIsNotGrownOverASecondTime) {
    // **The fork.** R is a full root at level 1. B's insert divides it and
    // grows a level; B's further inserts refill R through the new root. A -
    // whose memo still names R, and a memo drops only at the next task
    // boundary - then divides a leaf under full R: it must not divide R and
    // grow a second root over it, because whichever root is published last,
    // the other one's half is gone.
    Fixture f(Layout(/*key_width=*/1000));
    std::uint32_t k = 1;
    while (LeftmostAtLevel(f, 1) != f.root || !NodeIsFull(f, f.root)) {
        ASSERT_TRUE(f.Insert(k * 10, 1).ok()) << k;
        ++k;
    }
    const PageId stale = f.root;
    std::uint64_t tuple_key = 2;
    while (f.root == stale) ASSERT_TRUE(f.Insert(k++ * 10, 1).ok());  // B grows over R
    while (!NodeIsFull(f, stale)) ASSERT_TRUE(f.Insert(0, tuple_key++).ok());  // and refills it

    auto refused = InsertUntilADivide(f, stale, tuple_key);
    ASSERT_FALSE(refused.ok()) << "A grew root " << refused.value().new_root
                               << " over a page B had already grown one over";
    EXPECT_EQ(StatusCode::kTxnConflict, refused.status().code()) << refused.status().message();
    ExpectEverySeparatorBoundsItsSubtree(f);
    ASSERT_TRUE(f.Insert(0, tuple_key++).ok()) << "the retry, from the current root";
    ExpectEverySeparatorBoundsItsSubtree(f);
}

TEST(IndexTreeTest, ALeafRootAnotherCoreGrewOverIsNotGrownOverASecondTime) {
    // The same fork on a tree's first growth: B's insert divides the root
    // leaf and grows a level over it; A, still naming the leaf as the root,
    // fills it back up and divides it.
    Fixture f(Layout(/*key_width=*/1000));
    const PageId stale = f.root;
    std::uint32_t k = 1;
    while (f.root == stale) ASSERT_TRUE(f.Insert(k++ * 10, 1).ok());
    std::uint64_t tuple_key = 2;

    auto refused = InsertUntilADivide(f, stale, tuple_key);
    ASSERT_FALSE(refused.ok()) << "A grew root " << refused.value().new_root
                               << " over a leaf B had already grown one over";
    EXPECT_EQ(StatusCode::kTxnConflict, refused.status().code()) << refused.status().message();
    ExpectEverySeparatorBoundsItsSubtree(f);
    ASSERT_TRUE(f.Insert(0, tuple_key++).ok()) << "the retry, from the current root";
    ExpectEverySeparatorBoundsItsSubtree(f);
}

// ---- A run of equal (key, tuple key) pairs --------------------------------

TEST(IndexTreeTest, ARowWhoseCoveredColumnMovesThousandsOfTimesStaysInsertable) {
    // One hot row - an index on `owner` covering `balance`, the balance
    // updated again and again - appends one entry per version with the same
    // (key, tuple key). That run once had no divide point outside it: a
    // divide inside it copied up a separator its parent already held, and
    // the insert at 610 was refused `AlreadyExists`, every later one
    // `TxnConflict`. The covered bytes are part of the sort key now
    // (index.md IX4b), so the run is ordered and every divide is clean.
    Fixture f(Layout(kKeyWidth, /*covered=*/8));
    constexpr std::uint64_t kVersions = 3000;  // ~6 leaves of one run
    auto covered = [](std::uint64_t v) {
        std::vector<std::byte> out(8);
        for (std::size_t i = 0; i < out.size(); ++i) {
            out[i] = static_cast<std::byte>((v >> (8 * i)) & 0xFF);  // a cell's own order
        }
        return out;
    };
    for (std::uint64_t v = 0; v < kVersions; ++v) {
        ASSERT_TRUE(f.Insert(42, 1, covered(v)).ok()) << "version " << v;
    }
    ASSERT_GT(IndexLeafCount(f.store, f.root, f.layout).value(), 2u)
        << "the run must straddle leaves, or the cell tested nothing";
    EXPECT_EQ(kVersions, f.Walk().size());
    EXPECT_EQ(std::vector<std::uint64_t>(kVersions, 1), f.Probe(42));
    ExpectSortKeysAscend(f);
    ExpectEverySeparatorBoundsItsSubtree(f);

    // The byte-identical check is complete across the leaves the run spans,
    // not only in the leaf a (key, tuple key) descent would land on.
    for (std::uint64_t v : {std::uint64_t{0}, kVersions / 2, kVersions - 1}) {
        auto again = IndexInsert(f.store, f.root, f.layout, Key(42), 1, covered(v),
                                 /*owner_oid=*/0);
        ASSERT_TRUE(again.ok()) << again.status().message();
        EXPECT_TRUE(again.value().already_present) << "version " << v << " was stored twice";
    }
    EXPECT_EQ(kVersions, f.Walk().size());
}

TEST(IndexTreeTest, ARunOfOnePairDividesInternalNodesAndGrowsLevelsCleanly) {
    // The same run, over every level: a 1,000-byte covered clause puts eight
    // entries in a leaf and eight separators in a node, so one row's
    // versions divide internal nodes and grow the root inside the run - the
    // pushed-up median, not only the copied-up leaf boundary, must never
    // equal a separator its parent holds.
    Fixture f(Layout(kKeyWidth, /*covered=*/1000));
    constexpr std::uint64_t kVersions = 300;
    auto covered = [](std::uint64_t v) {
        std::vector<std::byte> out(1000, std::byte{0});
        out[0] = static_cast<std::byte>(v & 0xFF);
        out[1] = static_cast<std::byte>((v >> 8) & 0xFF);
        return out;
    };
    for (std::uint64_t v = 0; v < kVersions; ++v) {
        ASSERT_TRUE(f.Insert(42, 1, covered(v)).ok()) << "version " << v;
    }
    ASSERT_GE(IndexHeight(f.store, f.root, f.layout).value(), 3u)
        << "the run must divide an internal node, or the cell tested only leaves";
    EXPECT_EQ(kVersions, f.Walk().size());
    EXPECT_EQ(std::vector<std::uint64_t>(kVersions, 1), f.Probe(42));
    ExpectSortKeysAscend(f);
    ExpectEverySeparatorBoundsItsSubtree(f);
}

// **A divide grants itself the pins its parents past the first take**
// (`storage::PinAllowance`, `SecureParents`). At the widest legal entry a
// node holds two separators, so a key-order fill secures more parents with
// every level and a growth holds `3 + k` pins - past `kPinCeiling` once `k`
// passes five, which aborted a debug build before row 192. Each grant is
// held with the holds it covers and revoked with them.
TEST(IndexTreeTest, ADeepDivideAtTheWidestEntryStaysWithinItsPinAllowance) {
    constexpr std::uint16_t kWideKey = 8;
    constexpr std::uint16_t kWidest = 4048;  // internal entry 8 + 8 + 4048 + 4 = 4068
    const IndexLayout layout = Layout(kWideKey, kWidest);
    ASSERT_TRUE(CheckIndexLayout(layout).ok());
    ASSERT_EQ(MaxInternalEntries(layout), 2u);

    auto device = storage::MemoryPageDevice::Create(/*extent_pages=*/64, /*initial_pages=*/0);
    ASSERT_TRUE(device.ok()) << device.status().message();
    auto opened = storage::DevicePageStore::Open(*device.value(), storage::FrameCapacity{8192},
                                                 /*first_new_page_id=*/16);
    ASSERT_TRUE(opened.ok()) << opened.status().message();
    storage::DevicePageStore& store = *opened.value();
    PageId root = kInvalidPageId;
    PageId anchor = kInvalidPageId;
    {
        auto created = store.CreateNew();
        ASSERT_TRUE(created.ok()) << created.status().message();
        root = created.value().first;
        ASSERT_TRUE(FormatRoot(created.value().second.bytes(), layout, /*owner_oid=*/0).ok());
        auto made = store.CreateNew();
        ASSERT_TRUE(made.ok()) << made.status().message();
        anchor = made.value().first;
        storage::FormatPage(made.value().second.bytes(), PageType::kAnchor);
    }

    const std::vector<std::byte> covered(kWidest, std::byte{0x78});
    std::size_t most_allowed = 0;
    for (std::uint32_t k = 1; k <= 1024; ++k) {
        auto placed = IndexInsert(store, root, layout, Key(k, kWideKey), k, covered,
                                  /*owner_oid=*/0, anchor);
        ASSERT_TRUE(placed.ok()) << "row " << k << ": " << placed.status().message();
        if (placed.value().new_root != kInvalidPageId) root = placed.value().new_root;
        most_allowed = std::max(most_allowed, store.pin_allowance());
    }
    EXPECT_GT(most_allowed, 0u) << "no divide secured a second parent";
#ifndef NDEBUG  // the gauge is a debug build's
    EXPECT_GT(store.pin_high_water(), storage::DevicePageStore::kPinCeiling);
#endif
    EXPECT_EQ(store.pin_allowance(), 0u) << "a grant outlived its holds";
    EXPECT_EQ(store.live_pins(), 0u);
}

// ---- The depth a tree may reach (AUDIT_001 22-1) ------------------------
//
// A descent and every page check refuse a node at level `kMaxBtreeDepth`, so
// a growth onto that level would leave an index nothing can read. The right
// spine is written by hand, two separators a node as the widest entry allows,
// because filling one by inserts takes 65,537 rows of a page each. Only the
// spine is real: every other child is one empty leaf no cell routes to.
struct DeepSpine {
    Fixture f{Layout(8, 4048)};
    std::vector<PageId> pages;

    std::vector<std::byte> Entry(std::uint32_t key) {
        std::vector<std::byte> out(f.layout.sort_key_width());
        EXPECT_TRUE(EncodeIndexSortKey(f.layout, Key(key, f.layout.key_width), key, out).ok());
        return out;
    }

    explicit DeepSpine(std::uint16_t root_separators) {
        EXPECT_EQ(MaxInternalEntries(f.layout), 2u);
        const PageId elsewhere = f.root;
        auto leaf = f.store.CreateNew();
        EXPECT_TRUE(leaf.ok());
        auto view = IndexLeafView::CreateEmpty(leaf.value().second.bytes(), f.layout, 0);
        EXPECT_TRUE(view.ok());
        EXPECT_TRUE(view.value().InsertEntry(Entry(1000)).ok());
        EXPECT_TRUE(view.value().InsertEntry(Entry(1001)).ok());
        pages.push_back(leaf.value().first);
        constexpr std::uint16_t kTop = storage::kMaxBtreeDepth - 1;
        for (std::uint16_t level = 1; level <= kTop; ++level) {
            auto made = f.store.CreateNew();
            EXPECT_TRUE(made.ok());
            auto node = IndexInternalView::CreateEmpty(made.value().second.bytes(), f.layout,
                                                       level, elsewhere, 0);
            EXPECT_TRUE(node.ok());
            const std::uint32_t low = 10u + 2u * (kTop - level);
            if (level != kTop || root_separators == 2) {
                EXPECT_TRUE(node.value().InsertEntry(f.layout, Entry(low), elsewhere).ok());
            }
            EXPECT_TRUE(node.value().InsertEntry(f.layout, Entry(low + 1), pages.back()).ok());
            pages.push_back(made.value().first);
        }
        f.root = pages.back();
    }

    std::vector<std::byte> Bytes() {
        std::vector<std::byte> out;
        for (PageId id : pages) {
            auto page = f.store.GetForRead(id);
            EXPECT_TRUE(page.ok());
            const auto bytes = page.value().bytes();
            out.insert(out.end(), bytes.begin(), bytes.end());
        }
        return out;
    }
};

TEST(IndexTreeTest, AGrowthPastTheDepthATreeIsReadAtIsRefusedWithNothingWritten) {
    DeepSpine deep(/*root_separators=*/2);
    const std::vector<std::byte> covered(deep.f.layout.covered_width, std::byte{0x78});
    const std::vector<std::byte> before = deep.Bytes();

    Status refused = deep.f.Insert(1002, 1002, covered);
    ASSERT_FALSE(refused.ok()) << "the index grew a level no descent reads";
    EXPECT_EQ(refused.code(), StatusCode::kOutOfSpace) << refused.message();
    EXPECT_EQ(deep.Bytes(), before) << "the refusal came after a page was written";
    EXPECT_EQ(deep.f.Probe(1000), (std::vector<std::uint64_t>{1000}));
    EXPECT_EQ(deep.f.Probe(1001), (std::vector<std::uint64_t>{1001}));
}

// The bound is the growth's alone: a tree at its greatest height whose root
// has room takes the same divide.
TEST(IndexTreeTest, ADivideTheDeepestRootAbsorbsIsNotRefused) {
    DeepSpine deep(/*root_separators=*/1);
    const std::vector<std::byte> covered(deep.f.layout.covered_width, std::byte{0x78});
    const PageId root = deep.f.root;
    const Status placed = deep.f.Insert(1002, 1002, covered);
    ASSERT_TRUE(placed.ok()) << placed.message();
    EXPECT_EQ(deep.f.root, root);
    EXPECT_EQ(deep.f.Probe(1002), (std::vector<std::uint64_t>{1002}));
    EXPECT_EQ(deep.f.Probe(1000), (std::vector<std::uint64_t>{1000}));
}

}  // namespace
}  // namespace kds::index
