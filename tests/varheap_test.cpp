#include "kds/storage/varheap.hpp"

#include <array>
#include <cstddef>
#include <cstring>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "act_on_fetch_store.hpp"

#include "kds/storage/in_memory_page_store.hpp"
#include "kds/storage/page_header.hpp"

// The var-heap page class and chain (docs/rules/rule-fixed-length-tuple.md
// section 5).
//
// The properties under test are the ones the design leans on, not the API
// surface: **a value once written is never moved and never rewritten**, so
// an old pointer keeps resolving to the same bytes; the class is an
// ordinary headered, checksummable page rather than an advisory one; and a
// pointer resolves in one fetch, never a walk.

namespace kds::varheap {
namespace {

using PageBuf = std::array<std::byte, kPageSize>;

std::span<std::byte, kPageSize> AsSpan(PageBuf& buf) { return std::span<std::byte, kPageSize>(buf); }
std::span<const std::byte, kPageSize> AsConst(const PageBuf& buf) {
    return std::span<const std::byte, kPageSize>(buf);
}

std::vector<std::byte> Bytes(std::string_view text) {
    std::vector<std::byte> out;
    for (char c : text) out.push_back(static_cast<std::byte>(static_cast<unsigned char>(c)));
    return out;
}

std::string TextOf(std::span<const std::byte> bytes) {
    std::string out;
    for (std::byte b : bytes) out.push_back(static_cast<char>(b));
    return out;
}

// ---- The pointer ---------------------------------------------------------

TEST(VarHeapPtrTest, RoundTripsThroughTheCellWord) {
    for (PageId page : {PageId{0}, PageId{1}, PageId{128}, PageId{0x7FFFFFFFu}}) {
        for (std::uint16_t slot : {std::uint16_t{0}, std::uint16_t{1}, std::uint16_t{0xFFFF}}) {
            const VarHeapPtr ptr{page, slot};
            EXPECT_EQ(DecodePtr(EncodePtr(ptr)), ptr) << page << "/" << slot;
        }
    }
}

TEST(VarHeapPtrTest, TheLowSixteenBitsAreReservedAndWrittenZero) {
    // The cell has room for a u64 and the pointer needs 48 bits. The spare
    // 16 are written 0 so a future use of them can tell "unset" from "set".
    EXPECT_EQ(EncodePtr(VarHeapPtr{0xFFFFFFFFu, 0xFFFF}) & 0xFFFFu, 0u);
}

// ---- One page ------------------------------------------------------------

TEST(VarHeapPageTest, FormatProducesAnEmptyHeaderedPage) {
    PageBuf buf{};
    ASSERT_TRUE(FormatPage(AsSpan(buf)).ok());

    // An ordinary headered page class, not an advisory one: it validates,
    // it checksums, and it carries a page_lsn. Losing a var-heap value
    // loses a committed value, not a hint.
    EXPECT_TRUE(storage::ValidatePageHeader(AsConst(buf), PageType::kVarHeap).ok());
    storage::StampPageChecksum(AsSpan(buf));
    EXPECT_TRUE(storage::VerifyPageChecksum(AsConst(buf)).ok());

    EXPECT_EQ(PageSlotCount(AsConst(buf)), 0);
    EXPECT_EQ(PageNextPageId(AsConst(buf)), kInvalidPageId);
}

TEST(VarHeapPageTest, ValuesRoundTripInSlotOrder) {
    PageBuf buf{};
    ASSERT_TRUE(FormatPage(AsSpan(buf)).ok());

    const std::vector<std::string> values = {"alpha", "", "gamma with spaces",
                                             std::string(2000, 'z')};
    for (std::size_t i = 0; i < values.size(); ++i) {
        auto slot = PageAppend(AsSpan(buf), Bytes(values[i]));
        ASSERT_TRUE(slot.ok()) << slot.status().message();
        EXPECT_EQ(slot.value(), i);  // slots are handed out in order
    }

    for (std::size_t i = 0; i < values.size(); ++i) {
        auto read = PageRead(AsConst(buf), static_cast<std::uint16_t>(i));
        ASSERT_TRUE(read.ok()) << read.status().message();
        EXPECT_EQ(TextOf(read.value()), values[i]);
    }
}

TEST(VarHeapPageTest, AnEarlierValueIsUnchangedByEveryLaterAppend) {
    // The property the whole class exists for: values are immutable per
    // version, so a pointer taken before a hundred more appends still
    // resolves to the same bytes. MVCC correctness rides on exactly this.
    PageBuf buf{};
    ASSERT_TRUE(FormatPage(AsSpan(buf)).ok());

    auto first = PageAppend(AsSpan(buf), Bytes("the original"));
    ASSERT_TRUE(first.ok());

    for (int i = 0; i < 100; ++i) {
        auto more = PageAppend(AsSpan(buf), Bytes("filler " + std::to_string(i)));
        ASSERT_TRUE(more.ok());
    }

    auto read = PageRead(AsConst(buf), first.value());
    ASSERT_TRUE(read.ok());
    EXPECT_EQ(TextOf(read.value()), "the original");
}

TEST(VarHeapPageTest, AFullPageReportsOutOfSpaceRatherThanOverwriting) {
    PageBuf buf{};
    ASSERT_TRUE(FormatPage(AsSpan(buf)).ok());

    auto filled = PageAppend(AsSpan(buf), std::vector<std::byte>(kMaxValueSize, std::byte{'x'}));
    ASSERT_TRUE(filled.ok()) << filled.status().message();

    // OutOfSpace is the signal the chain grows on, so it has to be
    // distinguishable from a real failure.
    auto overflow = PageAppend(AsSpan(buf), Bytes("one more"));
    ASSERT_FALSE(overflow.ok());
    EXPECT_EQ(overflow.status().code(), StatusCode::kOutOfSpace);
}

TEST(VarHeapPageTest, AValueLargerThanAPageIsNotImplementedNotTruncated) {
    // The spilled-value size cap is an open decision, and this layer
    // refuses rather than inventing a multi-page representation to answer
    // it (varheap.hpp's kMaxValueSize).
    PageBuf buf{};
    ASSERT_TRUE(FormatPage(AsSpan(buf)).ok());

    auto too_big = PageAppend(AsSpan(buf), std::vector<std::byte>(kMaxValueSize + 1, std::byte{0}));
    ASSERT_FALSE(too_big.ok());
    EXPECT_EQ(too_big.status().code(), StatusCode::kNotImplemented);
}

TEST(VarHeapPageTest, AnOutOfRangeSlotIsCorruption) {
    PageBuf buf{};
    ASSERT_TRUE(FormatPage(AsSpan(buf)).ok());
    ASSERT_TRUE(PageAppend(AsSpan(buf), Bytes("only one")).ok());

    EXPECT_EQ(PageRead(AsConst(buf), 1).status().code(), StatusCode::kCorruption);
    EXPECT_EQ(PageRead(AsConst(buf), 9999).status().code(), StatusCode::kCorruption);
}

// ---- Release (VC-B2) -----------------------------------------------------
//
// The one operation that ends a value. Every test here defends a property
// the lifetime model leans on, not just the mechanics.

TEST(VarHeapPageTest, ReleaseTombstonesExactlyOneSlot) {
    PageBuf buf{};
    ASSERT_TRUE(FormatPage(AsSpan(buf)).ok());
    ASSERT_TRUE(PageAppend(AsSpan(buf), Bytes("first")).ok());
    ASSERT_TRUE(PageAppend(AsSpan(buf), Bytes("second")).ok());
    ASSERT_TRUE(PageAppend(AsSpan(buf), Bytes("third")).ok());

    ASSERT_TRUE(PageRelease(AsSpan(buf), 1).ok());

    EXPECT_EQ(PageRead(AsConst(buf), 1).status().code(), StatusCode::kNotFound);
    // Its neighbours are untouched - a release is not a compaction.
    auto first = PageRead(AsConst(buf), 0);
    ASSERT_TRUE(first.ok());
    EXPECT_EQ(TextOf(first.value()), "first");
    auto third = PageRead(AsConst(buf), 2);
    ASSERT_TRUE(third.ok());
    EXPECT_EQ(TextOf(third.value()), "third");

    EXPECT_EQ(PageLiveSlots(AsConst(buf)), 2);
    // The directory does not shrink: slots stay dense, so the count of
    // slots and the count of *live* slots are different questions.
    EXPECT_EQ(PageSlotCount(AsConst(buf)), 3);
}

TEST(VarHeapPageTest, AReleasedSlotReadsAsNotFoundRatherThanCorruption) {
    // The status is the contract, not a detail: under the lifetime model no
    // live traversal reaches a tombstone, so a checker that meets one is
    // looking at an expected death and must not report damage.
    PageBuf buf{};
    ASSERT_TRUE(FormatPage(AsSpan(buf)).ok());
    ASSERT_TRUE(PageAppend(AsSpan(buf), Bytes("doomed")).ok());
    ASSERT_TRUE(PageRelease(AsSpan(buf), 0).ok());

    EXPECT_EQ(PageRead(AsConst(buf), 0).status().code(), StatusCode::kNotFound);
    // A slot that never existed is still Corruption - the two are not the
    // same answer and must not collapse into one.
    EXPECT_EQ(PageRead(AsConst(buf), 1).status().code(), StatusCode::kCorruption);
}

TEST(VarHeapPageTest, ReleaseIsIdempotent) {
    // What makes it legal as a rollback compensation and as a redo
    // application: a crash mid-rollback replays a prefix of the
    // compensations, and every one of them must be a no-op the second time
    // (recovery_undo.hpp - no CLR).
    PageBuf buf{};
    ASSERT_TRUE(FormatPage(AsSpan(buf)).ok());
    ASSERT_TRUE(PageAppend(AsSpan(buf), Bytes("doomed")).ok());

    ASSERT_TRUE(PageRelease(AsSpan(buf), 0).ok());
    const PageBuf once = buf;
    ASSERT_TRUE(PageRelease(AsSpan(buf), 0).ok());
    EXPECT_EQ(std::memcmp(buf.data(), once.data(), buf.size()), 0)
        << "a second release changed the page";
}

TEST(VarHeapPageTest, AReleaseLeavesTheValueBytesUntouched) {
    // Invariant 14, literally. A released value is *dead*, not moved and
    // not overwritten: the release writes a slot, and the page's value
    // region is byte-identical across it.
    PageBuf buf{};
    ASSERT_TRUE(FormatPage(AsSpan(buf)).ok());
    ASSERT_TRUE(PageAppend(AsSpan(buf), Bytes("the bytes that stay")).ok());

    auto before = PageRead(AsConst(buf), 0);
    ASSERT_TRUE(before.ok());
    const std::size_t value_at = static_cast<std::size_t>(before.value().data() - buf.data());
    const std::size_t value_len = before.value().size();
    const PageBuf snapshot = buf;

    ASSERT_TRUE(PageRelease(AsSpan(buf), 0).ok());

    EXPECT_EQ(std::memcmp(buf.data() + value_at, snapshot.data() + value_at, value_len), 0)
        << "the release moved or rewrote the value's bytes";
}

// A released slot filled again (VHEAP-AA-001-S5): in its old extent, and no
// other byte of the page but the slot's offset changes.
TEST(VarHeapPageTest, AReleasedSlotIsFilledWhereItsValueLay) {
    PageBuf buf{};
    ASSERT_TRUE(FormatPage(AsSpan(buf)).ok());
    for (const char* text : {"first", "second!", "third"}) {
        ASSERT_TRUE(PageAppend(AsSpan(buf), Bytes(text)).ok());
    }
    const PageBuf whole = buf;
    // Its neighbours released too, so only the lengths place it.
    for (std::uint16_t slot : {0, 1, 2}) ASSERT_TRUE(PageRelease(AsSpan(buf), slot).ok());
    ASSERT_TRUE(PageRefill(AsSpan(buf), 1, Bytes("second!")).ok());
    ASSERT_TRUE(PageRefill(AsSpan(buf), 2, Bytes("third")).ok());
    ASSERT_TRUE(PageRefill(AsSpan(buf), 0, Bytes("first")).ok());
    EXPECT_EQ(std::memcmp(buf.data(), whole.data(), buf.size()), 0);
}

TEST(VarHeapPageTest, ARefillThatIsNotItsSlotsChangesNoByte) {
    PageBuf buf{};
    ASSERT_TRUE(FormatPage(AsSpan(buf)).ok());
    for (const char* text : {"first", "second!", "third"}) {
        ASSERT_TRUE(PageAppend(AsSpan(buf), Bytes(text)).ok());
    }
    ASSERT_TRUE(PageRelease(AsSpan(buf), 1).ok());
    const auto refused = [](PageBuf page, std::uint16_t slot, const char* text) {
        const PageBuf before = page;
        const bool corrupt =
            PageRefill(AsSpan(page), slot, Bytes(text)).code() == StatusCode::kCorruption;
        return corrupt && std::memcmp(page.data(), before.data(), page.size()) == 0;
    };
    EXPECT_TRUE(refused(buf, 0, "other")) << "a live slot";
    EXPECT_TRUE(refused(buf, 1, "short")) << "another length";
    EXPECT_TRUE(refused(buf, 3, "third")) << "past the directory";
    PageBuf moved = buf;  // slot 0's offset, one byte off
    moved[kVarHeapHeaderOffset + kHeaderSize] ^= std::byte{1};
    EXPECT_TRUE(refused(moved, 1, "another")) << "a neighbour that is not where the lengths say";
    PageBuf heap{};
    storage::FormatPage(AsSpan(heap), PageType::kHeap, /*flags=*/0, /*owner_oid=*/9);
    EXPECT_TRUE(refused(heap, 0, "first")) << "not a var-heap page";
}

// VHEAP-AA-001-S6: over a superseded value in one write, its neighbours as they
// were; a released slot, or another length, is refused with no byte changed.
TEST(VarHeapPageTest, ASupersededValueIsReplacedWhereItLies) {
    PageBuf buf{};
    ASSERT_TRUE(FormatPage(AsSpan(buf)).ok());
    for (const char* text : {"first", "second!", "third"}) {
        ASSERT_TRUE(PageAppend(AsSpan(buf), Bytes(text)).ok());
    }
    ASSERT_TRUE(PageRefill(AsSpan(buf), 1, Bytes("another"), /*superseded=*/true).ok());
    const auto reads = [&](std::uint16_t slot, const char* text) {
        auto held = PageRead(AsSpan(buf), slot);
        return held.ok() && std::ranges::equal(held.value(), Bytes(text));
    };
    EXPECT_TRUE(reads(0, "first"));
    EXPECT_TRUE(reads(1, "another"));
    EXPECT_TRUE(reads(2, "third"));
    const PageBuf before = buf;
    EXPECT_EQ(PageRefill(AsSpan(buf), 1, Bytes("short"), true).code(), StatusCode::kCorruption);
    EXPECT_EQ(std::memcmp(buf.data(), before.data(), buf.size()), 0);
    ASSERT_TRUE(PageRelease(AsSpan(buf), 1).ok());
    const PageBuf released = buf;
    EXPECT_EQ(PageRefill(AsSpan(buf), 1, Bytes("another"), true).code(), StatusCode::kCorruption);
    EXPECT_EQ(std::memcmp(buf.data(), released.data(), buf.size()), 0);
}

TEST(VarHeapPageTest, ReleasingASlotOnAPageThatIsNotAVarHeapPageIsCorruption) {
    // Not a formality. A heap page carries `nr_slots` at the *same* body
    // offset this file reads, so without the page-type check a
    // mis-addressed release passes the bound test and writes two zero bytes
    // over `min_key` - invariant 2, broken silently. The input is untrusted
    // where it matters: recovery's undo takes the target page id off an
    // undo page a crash may have torn, and the tuple key identity check that saves
    // every other record type is the one thing this type skips.
    PageBuf buf{};
    storage::FormatPage(AsSpan(buf), PageType::kHeap, /*flags=*/0, /*owner_oid=*/9);
    const PageBuf untouched = buf;

    EXPECT_EQ(PageRelease(AsSpan(buf), 0).code(), StatusCode::kCorruption);
    EXPECT_EQ(std::memcmp(buf.data(), untouched.data(), buf.size()), 0)
        << "a release refused on a heap page still wrote to it";
}

TEST(VarHeapPageTest, ReleasingASlotThePageDoesNotHaveIsCorruption) {
    PageBuf buf{};
    ASSERT_TRUE(FormatPage(AsSpan(buf)).ok());
    ASSERT_TRUE(PageAppend(AsSpan(buf), Bytes("only one")).ok());

    EXPECT_EQ(PageRelease(AsSpan(buf), 1).code(), StatusCode::kCorruption);
    EXPECT_EQ(PageRelease(AsSpan(buf), 9999).code(), StatusCode::kCorruption);
}

TEST(VarHeapPageTest, APageWithEverySlotReleasedReportsNoLiveSlots) {
    // The recycle predicate: `PageLiveSlots == 0` with `PageSlotCount > 0`
    // is a page holding nothing any traversal can reach, which is what
    // makes reformatting it in place safe.
    PageBuf buf{};
    ASSERT_TRUE(FormatPage(AsSpan(buf)).ok());
    for (int i = 0; i < 5; ++i) {
        ASSERT_TRUE(PageAppend(AsSpan(buf), Bytes("v" + std::to_string(i))).ok());
    }
    EXPECT_EQ(PageLiveSlots(AsConst(buf)), 5);

    for (std::uint16_t i = 0; i < 5; ++i) {
        ASSERT_TRUE(PageRelease(AsSpan(buf), i).ok());
    }
    EXPECT_EQ(PageLiveSlots(AsConst(buf)), 0);
    EXPECT_GT(PageSlotCount(AsConst(buf)), 0);
}

TEST(VarHeapPageTest, AnEmptyValueIsStillDistinguishableFromAReleasedOne) {
    // The edge the tombstone's choice of `offset == 0` has to survive: a
    // zero-length value is legal, and it must not read as dead. It cannot,
    // because its *offset* is still inside the value area - the length was
    // never what said "alive".
    PageBuf buf{};
    ASSERT_TRUE(FormatPage(AsSpan(buf)).ok());
    ASSERT_TRUE(PageAppend(AsSpan(buf), Bytes("")).ok());

    auto empty = PageRead(AsConst(buf), 0);
    ASSERT_TRUE(empty.ok()) << empty.status().message();
    EXPECT_EQ(empty.value().size(), 0u);
    EXPECT_EQ(PageLiveSlots(AsConst(buf)), 1);

    ASSERT_TRUE(PageRelease(AsSpan(buf), 0).ok());
    EXPECT_EQ(PageRead(AsConst(buf), 0).status().code(), StatusCode::kNotFound);
    EXPECT_EQ(PageLiveSlots(AsConst(buf)), 0);
}

// ---- The chain -----------------------------------------------------------

class VarHeapChainTest : public ::testing::Test {
protected:
    storage::InMemoryPageStore store_{128};
};

TEST_F(VarHeapChainTest, AppendAndFetchRoundTrip) {
    auto root = CreateChain(store_, /*owner_oid=*/0);
    ASSERT_TRUE(root.ok()) << root.status().message();

    auto ptr = ChainAppend(store_, root.value(), Bytes("a spilled value"), /*owner_oid=*/0);
    ASSERT_TRUE(ptr.ok()) << ptr.status().message();

    storage::PageRef fetch_pin;
    auto fetched = Fetch(store_, ptr.value().ptr, fetch_pin);
    ASSERT_TRUE(fetched.ok()) << fetched.status().message();
    EXPECT_EQ(TextOf(fetched.value()), "a spilled value");

    // The root had room, so nothing structural happened - and saying so is
    // what keeps a caller from logging a PAGE_INIT for a page it did not
    // create.
    EXPECT_EQ(ptr.value().created_page_id, kInvalidPageId);
    EXPECT_EQ(ptr.value().linked_page_id, kInvalidPageId);
}

TEST_F(VarHeapChainTest, GrowthReportsThePageItCreatedAndTheTailItLinked) {
    // The report the WAL needs and did not have: a VARHEAP_APPEND describes
    // neither the page's creation nor the link that reaches it, so recovery
    // met an append naming a page nothing created and refused the mount
    // (docs/inflight/known-gaps.md's var-heap entry).
    auto root = CreateChain(store_, /*owner_oid=*/0);
    ASSERT_TRUE(root.ok());

    PageId last_tail = root.value();
    int growths = 0;
    for (int i = 0; i < 40; ++i) {
        auto appended =
            ChainAppend(store_, root.value(), std::vector<std::byte>(1000, std::byte{'z'}), 0);
        ASSERT_TRUE(appended.ok()) << appended.status().message();

        if (appended.value().created_page_id == kInvalidPageId) {
            // No growth means no structural record is owed, and the value
            // landed in the page that was already the tail.
            EXPECT_EQ(appended.value().linked_page_id, kInvalidPageId);
            EXPECT_EQ(appended.value().ptr.page_id, last_tail);
            continue;
        }
        ++growths;
        // The created page is the one the value landed in, and the linked
        // page is the tail it came after - which is exactly the pair
        // PAGE_INIT and the full page image are logged for.
        EXPECT_EQ(appended.value().created_page_id, appended.value().ptr.page_id);
        EXPECT_EQ(appended.value().linked_page_id, last_tail);
        EXPECT_EQ(PageNextPageId(store_.GetForRead(last_tail).value().bytes()),
                  appended.value().created_page_id)
            << "the reported link is not the link the page carries";
        last_tail = appended.value().created_page_id;
    }
    EXPECT_GT(growths, 0) << "the chain never grew; the test proves nothing";
}

TEST_F(VarHeapChainTest, GrowsByTailAppendAndKeepsEveryEarlierPointerValid) {
    auto root = CreateChain(store_, /*owner_oid=*/0);
    ASSERT_TRUE(root.ok());

    // Values sized so several pages are needed.
    std::vector<VarHeapPtr> pointers;
    std::vector<std::string> values;
    for (int i = 0; i < 40; ++i) {
        values.push_back(std::string(1000, static_cast<char>('a' + (i % 26))));
        auto ptr = ChainAppend(store_, root.value(), Bytes(values.back()), 0);
        ASSERT_TRUE(ptr.ok()) << ptr.status().message();
        pointers.push_back(ptr.value().ptr);
    }

    auto length = ChainLength(store_, root.value());
    ASSERT_TRUE(length.ok());
    EXPECT_GT(length.value(), 1u) << "the chain never grew; the test proves nothing";

    // Every pointer taken along the way still resolves, and to the same
    // bytes. Nothing was moved to make room - that is the design.
    for (std::size_t i = 0; i < pointers.size(); ++i) {
        storage::PageRef fetch_pin;
        auto fetched = Fetch(store_, pointers[i], fetch_pin);
        ASSERT_TRUE(fetched.ok()) << "pointer " << i << ": " << fetched.status().message();
        EXPECT_EQ(TextOf(fetched.value()), values[i]) << "pointer " << i;
    }
}

TEST_F(VarHeapChainTest, TheRootNeverMovesWhenTheChainGrows) {
    // Why sys.tables can cache varheap_page_id: growth edits the tail's
    // link, never the root, so the root is fixed by DDL.
    auto root = CreateChain(store_, /*owner_oid=*/0);
    ASSERT_TRUE(root.ok());

    for (int i = 0; i < 40; ++i) {
        ASSERT_TRUE(ChainAppend(store_, root.value(), std::vector<std::byte>(1000, std::byte{'q'}), 0)
                        .ok());
    }
    auto length = ChainLength(store_, root.value());
    ASSERT_TRUE(length.ok());
    EXPECT_GT(length.value(), 1u);

    // Still a var-heap page, still the head of the chain.
    auto page = store_.GetForRead(root.value());
    ASSERT_TRUE(page.ok());
    EXPECT_TRUE(storage::ValidatePageHeader(page.value().bytes(), PageType::kVarHeap).ok());
}

TEST_F(VarHeapChainTest, ATailLinkedOnBetweenTheWalkAndItsHoldIsWalkedOn) {
    // The walk reads the tail's link shared, then takes the tail exclusive.
    // "Another core" grows the chain in between - as the append's exclusive
    // fetch of the root is made - so the page the append holds already links
    // on. Until the re-check the append grew a second page off the root and
    // linked over the first, which then no walk reached.
    testing_race::ActOnFetchStore store(store_);
    auto root = CreateChain(store_, /*owner_oid=*/0);
    ASSERT_TRUE(root.ok());
    // One value per page, so every append after the first grows the chain.
    ASSERT_TRUE(ChainAppend(store_, root.value(), Bytes(std::string(5000, 'v')), 0).ok());

    VarHeapPtr theirs{};
    store.OnFetch(root.value(), 2, [&] {
        auto other = ChainAppend(store_, root.value(), Bytes(std::string(5000, 'o')), 0);
        ASSERT_TRUE(other.ok()) << other.status().message();
        ASSERT_NE(other.value().created_page_id, kInvalidPageId);
        theirs = other.value().ptr;
    });
    {
        auto mine = ChainAppend(store, root.value(), Bytes(std::string(5000, 'm')), 0);
        ASSERT_TRUE(mine.ok()) << mine.status().message();
        ASSERT_TRUE(store.fired()) << "the window was never opened";
        EXPECT_EQ(mine.value().linked_page_id, theirs.page_id)
            << "the append linked from a page that was no longer the tail";
    }  // the append's holds end here

    auto length = ChainLength(store_, root.value());
    ASSERT_TRUE(length.ok());
    EXPECT_EQ(length.value(), 3u) << "a grown page is unreachable from the root";
}

// ---- The walk starts at the last tail (BN-R8) ------------------------------
//
// `instructions/v3.0.0/workorder-bn-opt-read-update-path.md` BN-S9. Every
// append walked from the root, so a spilled value cost a page fetch per page
// the chain had. The store now remembers the page the last append landed in;
// these cells pin that the walk starts there, that a hint the chain moved
// past is walked forward, that a hint naming anything but this chain's page
// sends it back to the root, and that the re-check under the tail's hold
// still keeps two growers on one chain when the walk started from a hint.

// A chain of `pages` pages, one 5,000-byte value each, appended through `on`.
PageId GrowChain(storage::PageStore& on, storage::PageStore& create, std::uint64_t owner,
                 int pages) {
    auto root = CreateChain(create, owner);
    EXPECT_TRUE(root.ok()) << root.status().message();
    for (int i = 0; i < pages; ++i) {
        EXPECT_TRUE(ChainAppend(on, root.value(), Bytes(std::string(5000, 'g')), owner).ok());
    }
    return root.value();
}

// The chain's pages, root first.
std::vector<PageId> ChainPages(storage::PageStore& store, PageId root) {
    std::vector<PageId> pages;
    for (PageId at = root; at != kInvalidPageId;) {
        pages.push_back(at);
        at = PageNextPageId(store.GetForRead(at).value().bytes());
    }
    return pages;
}

TEST_F(VarHeapChainTest, AnAppendStartsAtTheLastTailAndNeverReadsTheRoot) {
    testing_race::ActOnFetchStore store(store_);
    const PageId root = GrowChain(store, store_, /*owner=*/7, 5);
    const std::vector<PageId> before = ChainPages(store_, root);
    ASSERT_EQ(before.size(), 5u);

    store.OnFetch(root, 1, [] {});
    auto appended = ChainAppend(store, root, Bytes("small"), 7);
    ASSERT_TRUE(appended.ok()) << appended.status().message();
    EXPECT_FALSE(store.fired()) << "the append walked from the root";
    EXPECT_EQ(appended.value().ptr.page_id, before.back());
    EXPECT_EQ(ChainPages(store_, root), before);
}

TEST_F(VarHeapChainTest, AHintTheChainHasMovedPastIsWalkedForward) {
    const PageId root = GrowChain(store_, store_, 7, 5);
    const std::vector<PageId> before = ChainPages(store_, root);
    // Another core grew the chain since this store last appended: its hint
    // names the second page.
    store_.SetVarHeapTailHint(root, before[1]);
    auto appended = ChainAppend(store_, root, Bytes(std::string(5000, 'w')), 7);
    ASSERT_TRUE(appended.ok()) << appended.status().message();
    EXPECT_EQ(appended.value().linked_page_id, before.back())
        << "the append grew the chain from a page that was not its tail";
    std::vector<PageId> after = ChainPages(store_, root);
    ASSERT_EQ(after.size(), before.size() + 1);
    EXPECT_EQ(after.back(), appended.value().created_page_id);
}

TEST_F(VarHeapChainTest, AHintAtAnythingButThisChainsPageSendsTheWalkToTheRoot) {
    const PageId root = GrowChain(store_, store_, 7, 3);
    const PageId other = GrowChain(store_, store_, 8, 2);  // another relation's chain
    auto heap = store_.CreateNew();
    ASSERT_TRUE(heap.ok());
    storage::FormatPage(heap.value().second.bytes(), PageType::kHeap, /*owner_oid=*/7);
    const PageId heap_page = heap.value().first;
    heap.value().second.Release();
    const std::vector<PageId> other_before = ChainPages(store_, other);

    for (const PageId hint : {other_before.back(), heap_page, PageId{90000}}) {
        SCOPED_TRACE(hint);
        const std::vector<PageId> before = ChainPages(store_, root);
        store_.SetVarHeapTailHint(root, hint);
        auto appended = ChainAppend(store_, root, Bytes(std::string(5000, 'f')), 7);
        ASSERT_TRUE(appended.ok()) << appended.status().message();
        EXPECT_EQ(appended.value().linked_page_id, before.back());
        EXPECT_EQ(ChainPages(store_, root).size(), before.size() + 1);
    }
    EXPECT_EQ(ChainPages(store_, other), other_before) << "an append wrote another chain";
}

TEST_F(VarHeapChainTest, TheTailIsFoundOnlyWhereNoneIsRemembered) {
    const PageId root = GrowChain(store_, store_, 7, 4);
    const std::vector<PageId> pages = ChainPages(store_, root);
    // A remembered page of the chain is taken as it is, with no walk.
    store_.SetVarHeapTailHint(root, pages[1]);
    ASSERT_TRUE(FindTail(store_, root, 7).ok());
    EXPECT_EQ(store_.VarHeapTailHint(root), pages[1]);
    // Another root takes the slot: nothing is remembered, and the walk finds
    // the tail.
    PageId other = 90000;
    do {
        store_.SetVarHeapTailHint(++other, other);
    } while (store_.VarHeapTailHint(root) != kInvalidPageId);
    ASSERT_TRUE(FindTail(store_, root, 7).ok());
    EXPECT_EQ(store_.VarHeapTailHint(root), pages.back());
}

TEST_F(VarHeapChainTest, ACycleInTheLinksIsRefusedFromTheRootAndFromAHint) {
    // The walk's bound is a cycle check, not a length: a chain grows past
    // any walk budget through the tail hint, and a budget would refuse it
    // at the first walk from its root (a restart). A link back into the
    // chain is what is refused, from the root and from a hint alike.
    const PageId root = GrowChain(store_, store_, 7, 4);  // four pages, root first
    const std::vector<PageId> pages = ChainPages(store_, root);
    ASSERT_EQ(pages.size(), 4u);
    {
        auto tail = store_.Get(pages.back());
        ASSERT_TRUE(tail.ok());
        std::memcpy(tail.value().bytes().data() + kNextPageIdOffset, &pages[1], sizeof(PageId));
    }
    for (const PageId hint : {root, pages[2]}) {
        SCOPED_TRACE(hint);
        store_.SetVarHeapTailHint(root, hint);
        auto appended = ChainAppend(store_, root, Bytes(std::string(10, 'c')), 7);
        ASSERT_FALSE(appended.ok());
        EXPECT_EQ(appended.status().code(), StatusCode::kCorruption);
    }
    auto length = ChainLength(store_, root);
    ASSERT_FALSE(length.ok());
    EXPECT_EQ(length.status().code(), StatusCode::kCorruption);
}

TEST_F(VarHeapChainTest, ARootIsBornWithNoHint) {
    // A dropped relation's reclaim frees its chain, and a later CREATE TABLE
    // can get the old root's id back as its own root: the old chain's tail
    // - by then any page of any relation - must not be where the new
    // chain's walk starts. The in-memory store hands out ids in order, so
    // the slot is set for the id the next chain will get before it exists.
    auto heap = store_.CreateNew();
    ASSERT_TRUE(heap.ok());
    storage::FormatPage(heap.value().second.bytes(), PageType::kHeap, /*owner_oid=*/7);
    const PageId heap_page = heap.value().first;
    heap.value().second.Release();
    const PageId next_root = heap_page + 1;
    store_.SetVarHeapTailHint(next_root, heap_page);

    auto root = CreateChain(store_, 7);
    ASSERT_TRUE(root.ok());
    ASSERT_EQ(root.value(), next_root) << "the cell's premise about id order no longer holds";
    EXPECT_NE(store_.VarHeapTailHint(root.value()), heap_page)
        << "a new root inherited a dropped chain's tail";
}

TEST_F(VarHeapChainTest, TwoGrowersFromAHintedStartStayOnOneChain) {
    // Exercises `ATailLinkedOnBetweenTheWalkAndItsHoldIsWalkedOn`'s window
    // with the walk starting from a hint: "another core" grows the chain as
    // this append takes its tail exclusive, and the re-check under the hold
    // walks on to the page it created rather than linking over it. (A walk
    // from the root fetches the tail twice too, so this cell does not by
    // itself tell the two starts apart; the first cell above does.)
    testing_race::ActOnFetchStore store(store_);
    const PageId root = GrowChain(store, store_, 7, 3);
    const PageId tail = ChainPages(store_, root).back();
    ASSERT_EQ(store.VarHeapTailHint(root), tail);

    VarHeapPtr theirs{};
    store.OnFetch(tail, 2, [&] {
        auto other = ChainAppend(store_, root, Bytes(std::string(5000, 'o')), 7);
        ASSERT_TRUE(other.ok()) << other.status().message();
        ASSERT_NE(other.value().created_page_id, kInvalidPageId);
        theirs = other.value().ptr;
    });
    {
        auto mine = ChainAppend(store, root, Bytes(std::string(5000, 'm')), 7);
        ASSERT_TRUE(mine.ok()) << mine.status().message();
        ASSERT_TRUE(store.fired()) << "the window was never opened";
        EXPECT_EQ(mine.value().linked_page_id, theirs.page_id)
            << "the append linked from a page that was no longer the tail";
    }
    EXPECT_EQ(ChainPages(store_, root).size(), 5u) << "a grown page is unreachable from the root";
}

TEST_F(VarHeapChainTest, FetchingThroughAPointerAtANonVarHeapPageIsRefused) {
    // A pointer is only as good as the tuple it came from. Reading a heap
    // page's bytes as values would return garbage where this returns a
    // failure.
    auto created = store_.CreateNew();
    ASSERT_TRUE(created.ok());
    storage::FormatPage(created.value().second.bytes(), PageType::kHeap);

    storage::PageRef fetch_pin;
    auto fetched = Fetch(store_, VarHeapPtr{created.value().first, 0}, fetch_pin);
    ASSERT_FALSE(fetched.ok());
    EXPECT_EQ(fetched.status().code(), StatusCode::kCorruption);
}

TEST_F(VarHeapChainTest, AppendingWithNoChainIsRefused) {
    auto ptr = ChainAppend(store_, kInvalidPageId, Bytes("nowhere to go"), 0);
    ASSERT_FALSE(ptr.ok());
    EXPECT_EQ(ptr.status().code(), StatusCode::kInvalidArgument);
}

TEST_F(VarHeapChainTest, ChainLengthOfNoChainIsZero) {
    auto length = ChainLength(store_, kInvalidPageId);
    ASSERT_TRUE(length.ok());
    EXPECT_EQ(length.value(), 0u);
}

}  // namespace
}  // namespace kds::varheap
