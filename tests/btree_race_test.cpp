#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include <gtest/gtest.h>

#include "kds/base/current_core.hpp"
#include "kds/base/status.hpp"
#include "kds/storage/btree/btree.hpp"
#include "kds/storage/btree/btree_page.hpp"
#include "kds/storage/device_page_store.hpp"
#include "frame_budget_override.hpp"
#include "kds/storage/heap/heap_page.hpp"
#include "kds/storage/keystone.hpp"
#include "kds/storage/memory_page_device.hpp"
#include "kds/storage/page_latch.hpp"

#include "armed_race.hpp"
#include "tree_structure.hpp"

// **The clustered B+ tree with more than one core in it** (AT-S5c, D3).
//
// `btree_test.cpp` is this file's sibling and asks every structural
// question one thread can ask. This one asks the question AT-S5 created:
// **a write descent cannot hold what it found.** There is no latch
// coupling in the descent: an internal node is read, a child chosen, and
// the node released before the child is asked for - so the child's key
// range can shrink between the parent read and the leaf's arrival, before
// this descent has touched the leaf at all. A write runs where the session
// is (AT-S5), so another core's split can land in that gap. Below a level-1
// node the leaf is then fetched exclusive at once (DK's D1); only a root
// leaf is read shared, released and fetched again. What the descent checks
// is coverage itself, asked of the chain as it stands under the exclusive
// hold (`LeafStillCoversKey`).
//
// ---- The three cells, and what each is about ---------------------------
//
//   - **The chain ascends** and every tuple sits inside its own leaf's
//     interval. This is the structural damage, and it is H9's failure
//     reached from a new direction: a leaf spliced in front of one whose
//     keys are lower.
//   - **A scan returns every row in order.** The same damage stated where a
//     user meets it: on a btree relation the chain *is* the ordered read.
//   - **A lookup does not miss a row a divide moved**, which is the read
//     path's half of the same gap and the one quiet answer of the three.
//
// **What is deliberately not asserted here.** The first draft's opening
// cell claimed a descent could not *find* a row the write path had
// misplaced, and it passed under the mutation six runs out of six: a
// splitter promotes the separator that routes to its new page, so the tree
// half stays self-consistent and it is the chain that breaks. The cell was
// replaced rather than kept, because a cell that survives its own mutation
// tests nothing.
//
// **Why this shape produces the interleaving rather than hoping for it.**
// Both threads enter the same leaf at the same instant - `Rendezvous` below
// says what that is worth and what it was measured against - so one holds
// the leaf exclusive while the other is queued on it. The first writer's
// split hands the leaf to the queued one, which is then holding a leaf
// that has given its key away.
//
// **Mutations**: drop the `LeafStillCoversKey` arm from `DescendTo` - run
// ten times with the one-fetch write descent (DK-S1, 2026-11-21) and killed
// ten times, by `TwoCoresPromotingIntoOneParentLeaveEverySeparatorOverItsSubtree`
// alone; the three cells above no longer kill it, and
// `btree_test.cpp`'s `ALeafDividedBeforeTheWriteDescentReadsItIsNotWrittenPast`
// kills it in one thread. The same arm dropped from `BtreeLookup` was run
// ten times and killed ten times before D1, which does not touch a read.

namespace kds::btree {
namespace {

using testing_race::ArmedStore;
using testing_race::Rendezvous;

// One tuple per leaf, so every insert into a populated leaf restructures
// it. `btree_test.cpp` derives the number; it is repeated rather than
// shared because a test that imports another test's constants breaks in
// two places at once.
inline constexpr std::size_t kOnePerLeafFiller = 5000;

std::vector<std::byte> MakeTuple(std::uint64_t id) {
    auto word = Keystone::Encode(id, 0, 0);
    EXPECT_TRUE(word.ok()) << word.status().message();
    std::vector<std::byte> out(kKeystoneWordSize + kOnePerLeafFiller, std::byte{0xAB});
    std::uint64_t v = word.ok() ? word.value() : 0;
    for (std::size_t i = 0; i < kKeystoneWordSize; ++i) {
        out[i] = static_cast<std::byte>(v & 0xFF);
        v >>= 8;
    }
    return out;
}

// The leaves this workload walks, and the ids that reach them. The ids are
// a thousand apart so every insert below lands *inside* the chain rather
// than past its end, which is the splice the window cares about.
// **Sized against the root, not against the race.** Every insert below
// splits a leaf, so the run adds `kLeaves * kRounds * kThreads` separators
// to a root that holds 678 (`btree_page.hpp`'s `kInternalMaxEntries`).
// Past that the root grows a level, which republishes a pointer both
// threads hold a copy of - a different race, and one this cell excludes by
// assertion rather than by hope. 20 x 6 x 2 + 20 = 260 leaves it a wide
// margin, and the rendezvous rather than the volume is what makes the
// window reliable: measured at 20/20 mutant kills over ten runs of both
// cells, where the same workload without it killed three in six.
inline constexpr std::uint64_t kLeaves = 20;
inline constexpr std::uint64_t kStride = 1000;
inline constexpr int kRounds = 6;
inline constexpr int kThreads = 2;

// **The rendezvous (`armed_race.hpp`), and why the cell is worth nothing
// without it.** Measured: with the threads merely started together and left
// to walk the chain, the mutant below survived **three runs in six** - the
// two drift apart after a few inserts, and once they are on different leaves
// neither is queued on the other's latch and the window never opens. What
// produces it is both threads entering `BtreeInsert` for the *same* leaf at
// the same instant: one takes the share, the other queues on the exclusive,
// and the release hands the leaf straight to a splitter while the first is
// still between its two fetches. So they are re-synchronised before every insert
// rather than only at the start.

// 64-byte tuples: many per leaf, which is what a *divide* needs.
// The one-per-leaf filler above can only ever append - `SplitLeafAndInsert`
// refuses a page with fewer than two live tuples - and a divide is the only
// split that *moves* a key out from under a reader.
inline constexpr std::size_t kSmallFiller = 56;

std::vector<std::byte> MakeSmallTuple(std::uint64_t id, std::size_t filler = kSmallFiller) {
    auto word = Keystone::Encode(id, 0, 0);
    EXPECT_TRUE(word.ok()) << word.status().message();
    std::vector<std::byte> out(kKeystoneWordSize + filler, std::byte{0xCD});
    std::uint64_t v = word.ok() ? word.value() : 0;
    for (std::size_t i = 0; i < kKeystoneWordSize; ++i) {
        out[i] = static_cast<std::byte>(v & 0xFF);
        v >>= 8;
    }
    return out;
}

TEST(BtreeRaceTest, ALookupDoesNotMissARowADivideMovedUnderIt) {
    // **The read half of the same gap.** A read descent takes no re-fetch
    // window - it holds what it finds - but it releases the parent before it
    // asks for the child, exactly as the write descent does. A **divide** on
    // another core moves the upper half of that child's keys to a new page
    // in between, and a lookup routed to the old leaf then finds nothing.
    //
    // `NotFound` is the whole damage and it is a quiet one: `btree.hpp` says
    // a descent is authoritative, so callers do not fall back to a scan. The
    // row is simply reported absent.
    //
    // **Mutation**: drop the `LeafStillCoversKey` arm from `BtreeLookup` and
    // the misses below appear.
    std::unique_ptr<storage::MemoryPageDevice> device;
    auto store = ArmedStore(device);
    ASSERT_NE(store, nullptr);

    auto created = store->CreateNew();
    ASSERT_TRUE(created.ok()) << created.status().message();
    PageId current_root = created.value().first;
    ASSERT_TRUE(FormatRoot(created.value().second.bytes(), /*owner_oid=*/0).ok());
    created.value().second.Release();

    // Dense enough to fill leaves, and spaced by ten so the divider below
    // has somewhere to land *inside* one. **Sized against the root like the
    // other two**: 600 rows of 64 bytes is well under an internal node's 678
    // separators even after the divider doubles the leaf count, and
    // `root_moved` below is what says so rather than this arithmetic.
    constexpr std::uint64_t kRows = 600;
    constexpr int kProbesPerRound = 8;
    std::vector<std::uint64_t> present;
    for (std::uint64_t n = 1; n <= kRows; ++n) {
        const std::uint64_t id = n * 10;
        auto r = BtreeInsert(*store, current_root, id, MakeSmallTuple(id), /*trx_id=*/1,
                             /*owner_oid=*/0);
        ASSERT_TRUE(r.ok()) << "prefill " << id << ": " << r.status().message();
        if (r.value().new_root != kInvalidPageId) current_root = r.value().new_root;
        present.push_back(id);
    }

    Rendezvous gate(kThreads);
    std::atomic<bool> root_moved{false};
    std::vector<std::string> misses;
    std::mutex misses_latch;

    std::vector<std::thread> threads;
    threads.reserve(kThreads);

    // Thread 0 divides; thread 1 reads. They meet on the same leaf at each
    // rendezvous, which is what puts the reader's descent on the far side of
    // the divider's promotion.
    threads.emplace_back([&] {
        SetCurrentCore(0);
        for (std::uint64_t n = 1; n <= kRows; ++n) {
            gate.Wait();
            const std::uint64_t id = n * 10 + 5;  // sorts *inside* a full leaf
            auto r = BtreeInsert(*store, current_root, id, MakeSmallTuple(id), /*trx_id=*/1,
                                 /*owner_oid=*/0);
            if (r.ok() && r.value().new_root != kInvalidPageId) {
                root_moved.store(true, std::memory_order_release);
            }
        }
    });
    threads.emplace_back([&] {
        SetCurrentCore(1);
        for (std::uint64_t n = 1; n <= kRows; ++n) {
            gate.Wait();
            // **Sampled across the divider's whole split, not once per
            // round.** A divide is a page's worth of work - copy out,
            // create, refill both halves, promote - and the reader's
            // descent is a few fetches, so one lookup per rendezvous lands
            // inside the gap about half the time. Measured: 5 kills in 10
            // runs at one, and 10 in 10 at this width. The keys sweep the
            // leaf around the inserted one, because which rows travel
            // depends on where the median falls.
            for (int probe = 0; probe < kProbesPerRound; ++probe) {
                const std::uint64_t id =
                    (n + static_cast<std::uint64_t>(probe % 4)) * 10;
                if (id > kRows * 10) continue;
                auto found = BtreeLookup(*store, current_root, id);
                if (!found.ok() && found.status().code() == StatusCode::kNotFound) {
                    const std::lock_guard<std::mutex> held(misses_latch);
                    misses.push_back(std::to_string(id));
                }
            }
        }
    });
    for (std::thread& thread : threads) thread.join();
    SetCurrentCore(0);

    ASSERT_FALSE(root_moved.load(std::memory_order_acquire))
        << "the root grew a level during the concurrent phase; this cell no longer isolates "
           "the descent's gap";

    std::string named;
    for (std::size_t i = 0; i < misses.size() && i < 8; ++i) named += " " + misses[i];
    EXPECT_TRUE(misses.empty())
        << misses.size() << " lookup(s) answered NotFound for a row that was never deleted:"
        << named;

    // And the rows are all still there when nothing is moving, which is what
    // says the misses above would have been about the race and not about a
    // prefill that never landed.
    for (std::uint64_t id : present) {
        auto found = BtreeLookup(*store, current_root, id);
        EXPECT_TRUE(found.ok()) << "id " << id << " is gone after the run: "
                                << found.status().message();
    }
}

TEST(BtreeRaceTest, ALookupsSlotStillHoldsItsRowWhenTheCallerReadsIt) {
    // **The payload half** (AT-0 item 12, marked (a)). The cell above proves
    // a lookup's *status*; this one proves the `(page, slot)` it hands back
    // is still the row when the caller reads it. A divide rebuilds the old
    // leaf and renumbers its slots (`SplitLeafAndInsert`), so a lookup that
    // dropped its leaf at return and left the caller to re-fetch by id
    // handed out a slot another row could take in between - a point
    // `SELECT` answered zero rows through its residual, and an FK check
    // decided its verdict on the wrong row. What makes it hold now is
    // `Location::leaf`: the read reaches the slot through the lookup's own
    // shared hold, so a divider cannot take the leaf until it is let go.
    //
    // **The window cannot be forced from outside, so it is sampled.** The
    // page latch has no queue (`page_latch.hpp`), and the gap the pre-fix
    // shape left is between two lines of one caller - no rendezvous reaches
    // inside it. The cell above's rendezvous puts the divider on the
    // reader's leaf every round, ~1 KB tuples make its inserts divide far
    // more often (eight to a leaf, where the cell above's 64 bytes fit
    // ~110), and `kRepeats` fresh trees turn a rare interleaving into a
    // reliable one.
    //
    // **Mutation**: `BtreeLookup` releases the leaf and re-fetches it by id
    // before returning - the pre-fix callers' shape moved into the function.
    // **This cell kills it only 3-4 runs in 10** (measured at these
    // constants, 2026-09-26): what it adds is real threads on an armed latch.
    // The kill every run is `btree_test.cpp`'s
    // `ALookupsSlotIsStillItsRowWhenTheCallerReadsIt`, whose store runs the
    // divide on the re-fetch itself.
    constexpr int kRepeats = 10;
    // 600 rows at ~1 KB is ~75 leaves, and ~150 after the divider: well
    // under an internal node's 678 separators, which `root_moved` checks.
    constexpr std::uint64_t kRows = 600;
    constexpr std::size_t kDividingFiller = 1000;
    constexpr int kProbesPerRound = 8;
    constexpr int kYieldsWhileHeld = 4;

    std::vector<std::string> wrong;
    std::mutex wrong_latch;
    // Counted so the cell cannot pass by reading nothing or dividing nothing.
    std::atomic<std::uint64_t> probes_read{0};
    std::atomic<std::uint64_t> inserts_landed{0};
    for (int repeat = 0; repeat < kRepeats; ++repeat) {
        std::unique_ptr<storage::MemoryPageDevice> device;
        auto store = ArmedStore(device);
        ASSERT_NE(store, nullptr);

        auto created = store->CreateNew();
        ASSERT_TRUE(created.ok()) << created.status().message();
        PageId current_root = created.value().first;
        ASSERT_TRUE(FormatRoot(created.value().second.bytes(), /*owner_oid=*/0).ok());
        created.value().second.Release();

        for (std::uint64_t n = 1; n <= kRows; ++n) {
            const std::uint64_t id = n * 10;
            auto r = BtreeInsert(*store, current_root, id, MakeSmallTuple(id, kDividingFiller),
                                 /*trx_id=*/1,
                                 /*owner_oid=*/0);
            ASSERT_TRUE(r.ok()) << "prefill " << id << ": " << r.status().message();
            if (r.value().new_root != kInvalidPageId) current_root = r.value().new_root;
        }

        Rendezvous gate(kThreads);
        std::atomic<bool> root_moved{false};
        std::vector<std::thread> threads;
        threads.reserve(kThreads);
        threads.emplace_back([&] {
            SetCurrentCore(0);
            for (std::uint64_t n = 1; n <= kRows; ++n) {
                gate.Wait();
                const std::uint64_t id = n * 10 + 5;  // sorts *inside* a full leaf
                auto r = BtreeInsert(*store, current_root, id, MakeSmallTuple(id, kDividingFiller),
                                     /*trx_id=*/1, /*owner_oid=*/0);
                if (r.ok()) inserts_landed.fetch_add(1, std::memory_order_relaxed);
                if (r.ok() && r.value().new_root != kInvalidPageId) {
                    root_moved.store(true, std::memory_order_release);
                }
            }
        });
        threads.emplace_back([&] {
            SetCurrentCore(1);
            for (std::uint64_t n = 1; n <= kRows; ++n) {
                gate.Wait();
                for (int probe = 0; probe < kProbesPerRound; ++probe) {
                    const std::uint64_t id = (n + static_cast<std::uint64_t>(probe % 4)) * 10;
                    if (id > kRows * 10) continue;
                    auto found = BtreeLookup(*store, current_root, id);
                    if (!found.ok()) continue;  // the cell above owns the status
                    probes_read.fetch_add(1, std::memory_order_relaxed);
                    // Held across a few yields, as a caller's read is: the
                    // divider arrives, spins on this hold, and takes the
                    // leaf the instant the next probe's gap would open.
                    for (int y = 0; y < kYieldsWhileHeld; ++y) std::this_thread::yield();
                    heap::PageView leaf(found.value().leaf.bytes());
                    auto payload = leaf.PayloadAt(found.value().slot, leaf.slot_count());
                    std::string why;
                    if (!payload.ok()) {
                        why = "slot gone: " + payload.status().message();
                    } else if (auto got = KeystoneIdOfPayload(payload.value()); !got.ok()) {
                        why = "undecodable: " + got.status().message();
                    } else if (got.value() != id) {
                        why = "holds " + std::to_string(got.value());
                    }
                    if (!why.empty()) {
                        const std::lock_guard<std::mutex> held(wrong_latch);
                        wrong.push_back(std::to_string(id) + " (" + why + ")");
                    }
                }
            }
        });
        for (std::thread& thread : threads) thread.join();
        SetCurrentCore(0);

        ASSERT_FALSE(root_moved.load(std::memory_order_acquire))
            << "the root grew a level during the concurrent phase; this cell no longer "
               "isolates the lookup's hold";
    }

    EXPECT_GT(probes_read.load(), 0u) << "no lookup succeeded, so nothing was checked";
    EXPECT_GT(inserts_landed.load(), 0u) << "no divider insert landed, so nothing moved";

    std::string named;
    for (std::size_t i = 0; i < wrong.size() && i < 8; ++i) named += " " + wrong[i];
    EXPECT_TRUE(wrong.empty()) << wrong.size()
                               << " lookup(s) handed back a slot that no longer held the row "
                                  "asked for:"
                               << named;
}

TEST(BtreeRaceTest, AWriteLookupHoldsItsLeafExclusiveAndItsMissIsAuthoritative) {
    // **The writer's half** (AT-0 item 12). A point `UPDATE`/`DELETE` and
    // rollback's relocation ask `BtreeLookup` for `kWrite` and write through
    // the leaf it returns, where they used to look up shared and `Get()` the
    // page after - a window a divide on another core could renumber the
    // slot in. So the returned leaf must be held **exclusive**, which the
    // latch word says directly; and a write lookup's miss skips the
    // coverage ask, because `DescendTo` asked it under that same hold.
    std::unique_ptr<storage::MemoryPageDevice> device;
    auto store = ArmedStore(device);
    ASSERT_NE(store, nullptr);

    auto created = store->CreateNew();
    ASSERT_TRUE(created.ok()) << created.status().message();
    PageId root = created.value().first;
    ASSERT_TRUE(FormatRoot(created.value().second.bytes(), /*owner_oid=*/0).ok());
    created.value().second.Release();

    // One per leaf, so id 10's leaf has a right sibling and is not the
    // rightmost: the leaf a miss would owe a coverage ask on.
    for (std::uint64_t id = 10; id <= 40; id += 10) {
        auto r = BtreeInsert(*store, root, id, MakeTuple(id), /*trx_id=*/1, /*owner_oid=*/0);
        ASSERT_TRUE(r.ok()) << "id " << id << ": " << r.status().message();
        if (r.value().new_root != kInvalidPageId) root = r.value().new_root;
    }

    auto found = BtreeLookup(*store, root, 10, storage::PageAccess::kWrite);
    ASSERT_TRUE(found.ok()) << found.status().message();
    auto word = store->latch_word_for_test(found.value().page_id);
    ASSERT_TRUE(word.ok()) << word.status().message();
    EXPECT_TRUE(storage::DecodePageLatch(word.value()).exclusive)
        << "a write lookup must hand its leaf back held exclusive";
    found.value().leaf.Release();

    auto absent = BtreeLookup(*store, root, 15, storage::PageAccess::kWrite);
    ASSERT_FALSE(absent.ok());
    EXPECT_EQ(absent.status().code(), StatusCode::kNotFound) << absent.status().message();
}

TEST(BtreeRaceTest, AWriteDescentAsksTheSiblingOnlyForAKeyAboveItsLeafsLast) {
    // The coverage ask by the leaf's own last key: a write lookup of a key at
    // or below it fetches its path and nothing else, and one of a key in the
    // gap above it, or of any key where the last slot is retired, fetches the
    // right sibling too. **Mutations**: drop the last-key arm - the first two
    // counts read one more; answer it with no `key <= last` - the third reads
    // one fewer; answer it past a retired slot - the last does.
    std::unique_ptr<storage::MemoryPageDevice> device;
    auto store = ArmedStore(device);
    ASSERT_NE(store, nullptr);
    auto created = store->CreateNew();
    ASSERT_TRUE(created.ok()) << created.status().message();
    PageId root = created.value().first;
    ASSERT_TRUE(FormatRoot(created.value().second.bytes(), /*owner_oid=*/0).ok());
    created.value().second.Release();
    for (std::uint64_t id = 10; id <= 40; id += 10) {
        auto r = BtreeInsert(*store, root, id, MakeTuple(id), /*trx_id=*/1, /*owner_oid=*/0);
        ASSERT_TRUE(r.ok()) << "id " << id << ": " << r.status().message();
        if (r.value().new_root != kInvalidPageId) root = r.value().new_root;
    }

    // The fetches one write lookup makes, all hits: the pool holds every page.
    const auto fetches = [&](std::uint64_t id, bool present) {
        const std::uint64_t before = store->pool_counters().hits;
        auto at = BtreeLookup(*store, root, id, storage::PageAccess::kWrite);
        EXPECT_EQ(at.ok(), present) << "id " << id;
        if (!present) {
            EXPECT_EQ(at.status().code(), StatusCode::kNotFound);
        }
        return store->pool_counters().hits - before;
    };
    auto height = BtreeHeight(*store, root);
    ASSERT_TRUE(height.ok());
    const std::uint64_t path = height.value();
    EXPECT_EQ(fetches(10, true), path) << "the leaf's last key";
    EXPECT_EQ(fetches(5, false), path) << "below the leaf's last key";
    EXPECT_EQ(fetches(15, false), path + 1) << "in the gap below the sibling";

    PageId leaf_id = kInvalidPageId;
    std::uint16_t slot = 0;
    {
        auto at = BtreeLookup(*store, root, 10, storage::PageAccess::kWrite);
        ASSERT_TRUE(at.ok());
        leaf_id = at.value().page_id;
        slot = at.value().slot;
    }
    {
        auto ref = store->Get(leaf_id);
        ASSERT_TRUE(ref.ok());
        heap::PageView leaf(ref.value().bytes());
        ASSERT_TRUE(leaf.RetireSlot(slot).ok());
    }
    EXPECT_EQ(fetches(5, false), path + 1) << "a last slot with no key proves nothing";
}

TEST(BtreeRaceTest, AScanOfTheChainStillReturnsEveryRowInOrder) {
    // **What the damage looks like from outside the storage layer.** On a
    // btree relation the chain *is* the ordered scan: `ORDER BY <tuple key> ASC`
    // is served by walking `next_page_id` and reading each leaf, with no
    // sort, because the leaves ascend. A tuple written into a leaf that had
    // already handed its key range away leaves that ordering false, so the
    // scan answers rows out of order and every caller that reads the walk
    // as sorted - the top-N under `LIMIT`, the range scan, the
    // page-wise duplicate check - is answering from a premise the pages no
    // longer support.
    std::unique_ptr<storage::MemoryPageDevice> device;
    auto store = ArmedStore(device);
    ASSERT_NE(store, nullptr);

    auto created = store->CreateNew();
    ASSERT_TRUE(created.ok()) << created.status().message();
    PageId current_root = created.value().first;
    ASSERT_TRUE(FormatRoot(created.value().second.bytes(), /*owner_oid=*/0).ok());
    created.value().second.Release();

    for (std::uint64_t k = 1; k <= kLeaves; ++k) {
        auto r = BtreeInsert(*store, current_root, k * kStride, MakeTuple(k * kStride),
                             /*trx_id=*/1, /*owner_oid=*/0);
        ASSERT_TRUE(r.ok()) << "prefill " << k * kStride << ": " << r.status().message();
        if (r.value().new_root != kInvalidPageId) current_root = r.value().new_root;
    }

    // **The root may not move during the concurrent phase, and the cell
    // says so rather than hoping.** A level growth republishes the root,
    // which every thread holds a copy of - a different race, and not this
    // one. Twenty leaves plus the inserts below stay far under an internal
    // node's 678 separators, so the growth cannot happen; the flag is here
    // so that a future change to the numbers fails loudly instead of
    // quietly testing something else.
    std::atomic<bool> root_moved{false};
    Rendezvous gate(kThreads);

    std::vector<std::vector<std::uint64_t>> landed(kThreads);
    std::vector<std::thread> threads;
    threads.reserve(kThreads);

    for (int t = 0; t < kThreads; ++t) {
        threads.emplace_back([&, t] {
            // **Distinct cores, or the cell tests nothing**: the page latch
            // is re-entrant for the core that holds it, so two threads
            // claiming core 0 would both be admitted to a leaf one of them
            // holds exclusive.
            SetCurrentCore(static_cast<std::uint32_t>(t));

            for (int round = 0; round < kRounds; ++round) {
                for (std::uint64_t k = 1; k <= kLeaves; ++k) {
                    // Both threads enter the same leaf together, with
                    // different ids in it.
                    gate.Wait();
                    const std::uint64_t id =
                        k * kStride + static_cast<std::uint64_t>(round) * 100 +
                        static_cast<std::uint64_t>(t) * 10 + 1;
                    auto r = BtreeInsert(*store, current_root, id, MakeTuple(id),
                                         /*trx_id=*/1, /*owner_oid=*/0);
                    if (r.ok()) {
                        if (r.value().new_root != kInvalidPageId) {
                            root_moved.store(true, std::memory_order_release);
                        }
                        landed[static_cast<std::size_t>(t)].push_back(id);
                    }
                    // A refusal is not a failure of this cell. `TxnConflict`
                    // is the descent giving up after `kMaxDescentRestarts`,
                    // which is a legal answer under this much churn; what
                    // the cell asserts is about the rows that *did* land.
                }
            }
        });
    }
    for (std::thread& thread : threads) thread.join();
    SetCurrentCore(0);

    ASSERT_FALSE(root_moved.load(std::memory_order_acquire))
        << "the root grew a level during the concurrent phase; this cell no longer isolates "
           "the descent's window";

    std::vector<std::uint64_t> expected;
    for (const std::vector<std::uint64_t>& ids : landed) {
        expected.insert(expected.end(), ids.begin(), ids.end());
    }
    for (std::uint64_t k = 1; k <= kLeaves; ++k) expected.push_back(k * kStride);
    // Not a threshold on the race, a threshold on the *workload*: if the
    // inserts were nearly all refused there is nothing left to scan and the
    // assertions below would pass vacuously.
    ASSERT_GT(expected.size(), static_cast<std::size_t>(kLeaves * (kRounds + 1)))
        << "too few inserts landed; the cell would be asserting over almost nothing";
    std::sort(expected.begin(), expected.end());

    // The scan: the chain from its leftmost leaf, in the order the pages
    // link, exactly as an ordered read of a btree relation walks it.
    auto leftmost = BtreeLeftmostLeaf(*store, current_root);
    ASSERT_TRUE(leftmost.ok()) << leftmost.status().message();

    std::vector<std::uint64_t> scanned;
    PageId page = leftmost.value();
    std::size_t leaves_walked = 0;
    while (page != kInvalidPageId) {
        auto bytes = store->GetForRead(page);
        ASSERT_TRUE(bytes.ok()) << bytes.status().message();
        heap::PageView leaf(bytes.value().bytes());
        const std::uint16_t n = leaf.slot_count();
        // Within a leaf the slots are not ordered, which the ordered read
        // handles by sorting the page - the chain is what carries the order
        // *between* pages, and that is what this cell is about.
        std::vector<std::uint64_t> in_page;
        for (std::uint16_t slot = 0; slot < n; ++slot) {
            auto payload = leaf.PayloadAt(slot, n);
            if (payload.status().code() == StatusCode::kNotFound) continue;
            ASSERT_TRUE(payload.ok()) << payload.status().message();
            auto id = KeystoneIdOfPayload(payload.value());
            ASSERT_TRUE(id.ok()) << id.status().message();
            in_page.push_back(id.value());
        }
        std::sort(in_page.begin(), in_page.end());
        scanned.insert(scanned.end(), in_page.begin(), in_page.end());
        page = leaf.next_page_id();
        ++leaves_walked;
        ASSERT_LT(leaves_walked, std::size_t{4096}) << "the leaf chain does not terminate";
    }

    // **In order.** Reported before completeness, because it is the
    // assertion that names the defect: a walk that is not ascending is a
    // sorted answer that is not sorted.
    for (std::size_t i = 1; i < scanned.size(); ++i) {
        ASSERT_GT(scanned[i], scanned[i - 1])
            << "the chain walk returned " << scanned[i] << " after " << scanned[i - 1]
            << " at position " << i << " of " << scanned.size()
            << "; an ordered read of this relation is not ordered";
    }
    // **And complete**, which is the other half of what a scan owes.
    EXPECT_EQ(scanned, expected) << "the chain walk did not return exactly the rows that landed";
}

TEST(BtreeRaceTest, TheLeafChainStillAscendsAfterConcurrentSplits) {
    // The other half of the same damage, and the one H9 named: a leaf whose
    // tuples were written past its own range leaves the *chain* descending
    // where `heap-and-tuple.md` §3.1b requires it to ascend. Asserted over
    // the whole chain rather than over the rows, so it holds even for a
    // tuple no lookup asked about.
    std::unique_ptr<storage::MemoryPageDevice> device;
    auto store = ArmedStore(device);
    ASSERT_NE(store, nullptr);

    auto created = store->CreateNew();
    ASSERT_TRUE(created.ok()) << created.status().message();
    PageId current_root = created.value().first;
    ASSERT_TRUE(FormatRoot(created.value().second.bytes(), /*owner_oid=*/0).ok());
    created.value().second.Release();

    for (std::uint64_t k = 1; k <= kLeaves; ++k) {
        auto r = BtreeInsert(*store, current_root, k * kStride, MakeTuple(k * kStride),
                             /*trx_id=*/1, /*owner_oid=*/0);
        ASSERT_TRUE(r.ok()) << r.status().message();
        if (r.value().new_root != kInvalidPageId) current_root = r.value().new_root;
    }

    Rendezvous gate(kThreads);
    std::atomic<bool> root_moved{false};
    std::vector<std::thread> threads;
    threads.reserve(kThreads);
    for (int t = 0; t < kThreads; ++t) {
        threads.emplace_back([&, t] {
            SetCurrentCore(static_cast<std::uint32_t>(t));
            for (int round = 0; round < kRounds; ++round) {
                for (std::uint64_t k = 1; k <= kLeaves; ++k) {
                    gate.Wait();
                    const std::uint64_t id =
                        k * kStride + static_cast<std::uint64_t>(round) * 100 +
                        static_cast<std::uint64_t>(t) * 10 + 1;
                    auto r = BtreeInsert(*store, current_root, id, MakeTuple(id),
                                         /*trx_id=*/1, /*owner_oid=*/0);
                    if (r.ok() && r.value().new_root != kInvalidPageId) {
                        root_moved.store(true, std::memory_order_release);
                    }
                }
            }
        });
    }
    for (std::thread& thread : threads) thread.join();
    SetCurrentCore(0);

    ASSERT_FALSE(root_moved.load(std::memory_order_acquire))
        << "the root grew a level during the concurrent phase; this cell no longer isolates "
           "the descent's window";

    // Walk the chain from its leftmost leaf. Each leaf's every live id must
    // sit at or above its own `min_key` and strictly below the next leaf's,
    // which is the interval a descent promises and the ordering a scan
    // depends on.
    auto leftmost = BtreeLeftmostLeaf(*store, current_root);
    ASSERT_TRUE(leftmost.ok()) << leftmost.status().message();

    PageId page = leftmost.value();
    std::uint64_t previous_min = 0;
    bool first = true;
    std::size_t leaves_walked = 0;
    while (page != kInvalidPageId) {
        auto bytes = store->GetForRead(page);
        ASSERT_TRUE(bytes.ok()) << bytes.status().message();
        heap::PageView leaf(bytes.value().bytes());
        const std::uint64_t min_key = leaf.min_key();
        if (!first) {
            EXPECT_GT(min_key, previous_min)
                << "leaf " << page << "'s min_key " << min_key
                << " does not exceed its predecessor's " << previous_min
                << "; the chain descends";
        }
        const PageId next = leaf.next_page_id();

        // The upper bound needs the next leaf's min_key, so it is read
        // before this page's tuples are judged. `min_key` is immutable
        // (invariant 2), so the two reads cannot disagree with each other.
        std::uint64_t next_min = 0;
        bool bounded = false;
        if (next != kInvalidPageId) {
            auto next_bytes = store->GetForRead(next);
            ASSERT_TRUE(next_bytes.ok()) << next_bytes.status().message();
            next_min = heap::PageView(next_bytes.value().bytes()).min_key();
            bounded = true;
        }

        const std::uint16_t n = leaf.slot_count();
        for (std::uint16_t slot = 0; slot < n; ++slot) {
            auto payload = leaf.PayloadAt(slot, n);
            if (payload.status().code() == StatusCode::kNotFound) continue;
            ASSERT_TRUE(payload.ok()) << payload.status().message();
            auto id = KeystoneIdOfPayload(payload.value());
            ASSERT_TRUE(id.ok()) << id.status().message();
            EXPECT_GE(id.value(), min_key)
                << "id " << id.value() << " is below leaf " << page << "'s min_key " << min_key;
            if (bounded) {
                EXPECT_LT(id.value(), next_min)
                    << "id " << id.value() << " sits in leaf " << page
                    << " but belongs past its right sibling's min_key " << next_min
                    << "; a descent for it will look on the other page";
            }
        }

        previous_min = min_key;
        first = false;
        page = next;
        ++leaves_walked;
        ASSERT_LT(leaves_walked, std::size_t{4096}) << "the leaf chain does not terminate";
    }
    EXPECT_GT(leaves_walked, static_cast<std::size_t>(kLeaves))
        << "the concurrent phase split nothing; the cell asserts over a tree it did not stress";
}

// ---- The walk back up (AT-S16) ------------------------------------------
//
// Every cell above keeps the root below full, by assertion, so none of
// them can report a separator promoted into a parent another core divided
// as its own. This one is about exactly that, and **aims each round at
// it**: one tuple to a leaf, so every insert promotes a separator, into a
// tree whose parent P is full. Thread 0 inserts 15 - the far left of P,
// which divides it - and thread 1 inserts 6795, promoting from P's last
// leaf, which that divide moves to P's new sibling. Both leave the same
// rendezvous; whichever reaches P second walks up into a parent the other
// divided. A fresh tree a round, alternating two shapes: P the root itself
// (679 leaves: the divide grows a level, the loser's root is stale) and P
// the root's leftmost child (686 leaves: the loser re-descends to P's new
// sibling). A grown root is published after the insert returns, as the
// dispatcher does, and a refusal is the client's to retry from the root it
// reads next.
//
// **What is asserted is the whole tree**: every separator over its subtree
// (`tree_structure.hpp`), and every id found by a lookup from the root.
//
// **Mutations** (2026-09-28, 20 runs each): the unfixed walk up (as at
// `f0ad197`) killed 20/20; `FetchParent` accepting the recorded parent
// without asking it, 20/20. `SecureParents` growing over a marked root
// survives here, 0/20 - the loser's stale root is refused one step
// earlier, by the recorded parent that no longer routes to its leaf - and
// is `btree_test.cpp`'s `*GrewOver*` cells' to kill, 20/20.
inline constexpr int kWalkRounds = 40;
inline constexpr int kRetries = 64;

TEST(BtreeRaceTest, TwoCoresPromotingIntoOneParentLeaveEverySeparatorOverItsSubtree) {
    // Creates more dirty pages in one burst than the debug floor holds with
    // no checkpoint between - BE-R4's refusal, not this cell's subject.
    const WithoutFrameBudgetOverride full_capacity;
    for (int round = 0; round < kWalkRounds; ++round) {
        std::unique_ptr<storage::MemoryPageDevice> device;
        auto store = ArmedStore(device);
        ASSERT_NE(store, nullptr);
        auto created = store->CreateNew();
        ASSERT_TRUE(created.ok()) << created.status().message();
        PageId first_root = created.value().first;
        ASSERT_TRUE(FormatRoot(created.value().second.bytes(), /*owner_oid=*/0).ok());
        created.value().second.Release();

        const std::uint64_t leaves = kInternalMaxEntries + (round % 2 == 0 ? 1 : 8);
        std::vector<std::uint64_t> ids;
        for (std::uint64_t k = 1; k <= leaves; ++k) {
            auto r = BtreeInsert(*store, first_root, k * 10, MakeTuple(k * 10), /*trx_id=*/1,
                                 /*owner_oid=*/0);
            ASSERT_TRUE(r.ok()) << "prefill " << k * 10 << ": " << r.status().message();
            if (r.value().new_root != kInvalidPageId) first_root = r.value().new_root;
            ids.push_back(k * 10);
        }

        std::atomic<PageId> root{first_root};
        Rendezvous gate(kThreads);
        std::vector<std::string> errors;
        std::mutex errors_latch;
        const std::uint64_t mine[kThreads] = {15, kInternalMaxEntries * 10 + 5};

        std::vector<std::thread> threads;
        for (int t = 0; t < kThreads; ++t) {
            threads.emplace_back([&, t] {
                SetCurrentCore(static_cast<std::uint32_t>(t));
                const std::uint64_t id = mine[t];
                gate.Wait();
                Status last = Status::OK();
                for (int attempt = 0; attempt < kRetries; ++attempt) {
                    auto r = BtreeInsert(*store, root.load(std::memory_order_acquire), id,
                                         MakeTuple(id), /*trx_id=*/1, /*owner_oid=*/0);
                    if (r.ok()) {
                        if (r.value().new_root != kInvalidPageId) {
                            root.store(r.value().new_root, std::memory_order_release);
                        }
                        return;
                    }
                    last = r.status();
                    if (last.code() != StatusCode::kTxnConflict) break;
                    std::this_thread::yield();
                }
                const std::lock_guard<std::mutex> held(errors_latch);
                errors.push_back(std::to_string(id) + ": " + last.message());
            });
        }
        for (std::thread& thread : threads) thread.join();
        SetCurrentCore(0);
        ASSERT_TRUE(errors.empty()) << errors.size() << " insert(s) failed, first: " << errors[0];
        ids.insert(ids.end(), std::begin(mine), std::end(mine));

        const PageId final_root = root.load();
        testing_race::ExpectBtreeSeparatorsBoundTheirSubtrees(*store, final_root);
        for (std::uint64_t id : ids) {
            auto found = BtreeLookup(*store, final_root, id);
            EXPECT_TRUE(found.ok()) << "round " << round << ", id " << id << ": "
                                    << found.status().message();
        }
        if (::testing::Test::HasFailure()) break;  // one round's damage is the report
    }
}

}  // namespace
}  // namespace kds::btree
