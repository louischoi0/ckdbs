#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <mutex>
#include <thread>
#include <vector>

#include <gtest/gtest.h>

#include "kds/base/current_core.hpp"
#include "kds/base/latch.hpp"
#include "kds/storage/device_page_store.hpp"
#include "kds/storage/memory_page_device.hpp"

// **The frame table's latch in stripes** (goal run G1796882317000;
// `base/latch.hpp`'s `StripedLatch`, and the "In stripes by page id" block at
// `DevicePageStore::frames_latch_`).
//
// Two halves. The primitive: the whole form excludes every stripe and a
// stripe the whole form, and two stripes are held at once - the one property
// the change buys. The store: hits, unpins, exclusive grants and stamps on
// many pages from many threads, beside creates that take the whole latch,
// leave the pin gauge at zero and no dirty mark lost - what a stripe site
// writing outside its own frame, or an insert it did not exclude, would
// break.

namespace kds {
namespace {

using TestLatch = StripedLatch<LatchKind::kOther, 16>;

// One try from a second thread (a `std::mutex` may not be tried by its
// owner), released at once if it was taken: whether `latch` was free.
template <typename AnyLatch>
bool FreeForAnotherThread(AnyLatch& latch) {
    bool taken = false;
    std::thread other([&] {
        taken = latch.try_lock();
        if (taken) latch.unlock();
    });
    other.join();
    return taken;
}

TEST(StripedLatchTest, TheWholeFormExcludesEveryStripeAndAStripeTheWholeForm) {
    TestLatch latch;
    latch.lock();
    for (std::uint32_t key = 0; key < 64; ++key) {
        EXPECT_FALSE(FreeForAnotherThread(latch.StripeOf(key))) << "key " << key;
    }
    latch.unlock();

    // A held stripe refuses the whole form's try, which gives back every
    // stripe it took on the way: each is free once the holder lets go.
    Latch& held = latch.StripeOf(7);
    held.lock();
    EXPECT_FALSE(FreeForAnotherThread(latch));
    held.unlock();
    EXPECT_TRUE(FreeForAnotherThread(latch));
    for (std::uint32_t key = 0; key < 64; ++key) {
        EXPECT_TRUE(FreeForAnotherThread(latch.StripeOf(key))) << "key " << key;
    }
}

TEST(StripedLatchTest, TwoStripesAreHeldAtOnceAndOneStripeOnce) {
    TestLatch latch;
    // Neighbouring ids fall on different stripes (the mix's reason).
    std::uint32_t other = 1;
    while (TestLatch::IndexOf(other) == TestLatch::IndexOf(0)) ++other;
    EXPECT_EQ(other, 1u);
    std::uint32_t same = 1;
    while (TestLatch::IndexOf(same) != TestLatch::IndexOf(0)) ++same;

    latch.StripeOf(0).lock();
    EXPECT_TRUE(FreeForAnotherThread(latch.StripeOf(other)));
    EXPECT_FALSE(FreeForAnotherThread(latch.StripeOf(same)));
    latch.StripeOf(0).unlock();
}

TEST(StripedLatchTest, AWholeHolderSeesNoStripeHolderMidWrite) {
    // Each stripe guards a plain counter pair that a stripe holder moves
    // together; a whole holder reads every pair. A pair read apart, or a
    // lost increment, is a stripe holder the whole form did not exclude.
    TestLatch latch;
    struct Pair {
        std::uint64_t a = 0;
        std::uint64_t b = 0;
    };
    std::vector<Pair> pairs(16);
    constexpr int kWriters = 4;
    constexpr int kRounds = 20000;
    std::atomic<bool> torn{false};
    std::atomic<bool> done{false};
    std::vector<std::thread> threads;
    for (int t = 0; t < kWriters; ++t) {
        threads.emplace_back([&, t] {
            for (int i = 0; i < kRounds; ++i) {
                const auto key = static_cast<std::uint32_t>(i * kWriters + t);
                LatchGuard stripe(&latch.StripeOf(key));
                Pair& pair = pairs[TestLatch::IndexOf(key)];
                ++pair.a;
                ++pair.b;
            }
        });
    }
    std::thread whole([&] {
        while (!done.load(std::memory_order_acquire)) {
            BasicLatchGuard<TestLatch> all(&latch);
            for (const Pair& pair : pairs) {
                if (pair.a != pair.b) torn.store(true, std::memory_order_release);
            }
        }
    });
    for (std::thread& th : threads) th.join();
    done.store(true, std::memory_order_release);
    whole.join();
    EXPECT_FALSE(torn.load());
    std::uint64_t sum = 0;
    for (const Pair& pair : pairs) sum += pair.a;
    EXPECT_EQ(sum, static_cast<std::uint64_t>(kWriters) * kRounds);
}

}  // namespace
}  // namespace kds

namespace kds::storage {
namespace {

TEST(FrameTableStripeTest, HitsUnpinsGrantsAndStampsBesideCreatesLoseNoPinAndNoDirtyMark) {
    auto device = MemoryPageDevice::Create(/*extent_pages=*/512, /*initial_pages=*/0);
    ASSERT_TRUE(device.ok()) << device.status().message();
    auto opened = DevicePageStore::Open(*device.value(), FrameCapacity{8192},
                                        /*first_new_page_id=*/16);
    ASSERT_TRUE(opened.ok()) << opened.status().message();
    DevicePageStore& store = *opened.value();
    store.SetLatchArmed(true, /*concurrent_pinners=*/8);
    ASSERT_TRUE(store.latch_armed());

    std::vector<PageId> seeded;
    for (int i = 0; i < 256; ++i) {
        auto made = store.CreateNew();
        ASSERT_TRUE(made.ok()) << made.status().message();
        FormatPage(made.value().second.bytes(), PageType::kHeap);
        seeded.push_back(made.value().first);
        made.value().second.Release();
    }
    // Clean, so a dirty mark found afterwards is one this cell's fetches made.
    ASSERT_TRUE(store.Flush().ok());
    ASSERT_TRUE(store.DirtyPageIds().empty());

    constexpr int kFetchers = 5;
    constexpr int kCreators = 2;
    constexpr int kRounds = 6000;
    std::atomic<int> ready{0};
    std::atomic<int> failed{0};
    std::vector<std::thread> threads;
    const auto start_together = [&] {
        ready.fetch_add(1, std::memory_order_acq_rel);
        while (ready.load(std::memory_order_acquire) < kFetchers + kCreators) {
            std::this_thread::yield();
        }
    };
    for (int t = 0; t < kFetchers; ++t) {
        threads.emplace_back([&, t] {
            SetCurrentCore(static_cast<std::uint32_t>(t));
            start_together();
            for (int i = 0; i < kRounds; ++i) {
                const PageId id =
                    seeded[static_cast<std::size_t>(i * 7 + t * 31) % seeded.size()];
                if (i % 3 == 0) {
                    // A write fetch: the hit's mark, the grant's mark, a stamp.
                    auto page = store.Get(id);
                    if (!page.ok() ||
                        !store.StampPageLsn(id, static_cast<std::uint64_t>(i) + 1).ok()) {
                        failed.fetch_add(1, std::memory_order_relaxed);
                    }
                } else {
                    auto page = store.GetForRead(id);
                    if (!page.ok()) failed.fetch_add(1, std::memory_order_relaxed);
                }
            }
        });
    }
    for (int t = 0; t < kCreators; ++t) {
        threads.emplace_back([&, t] {
            SetCurrentCore(static_cast<std::uint32_t>(kFetchers + t));
            start_together();
            for (int i = 0; i < kRounds / 4; ++i) {
                auto made = store.CreateNew();  // the whole latch: an insert
                if (!made.ok()) failed.fetch_add(1, std::memory_order_relaxed);
            }
        });
    }
    for (std::thread& th : threads) th.join();

    EXPECT_EQ(failed.load(), 0);
    // Every pin taken was given back, and the gauge - an atomic moved under
    // different stripes - agrees.
    EXPECT_EQ(store.live_pins(), 0u);
    EXPECT_EQ(store.pinned_frames(), 0u);
    EXPECT_GE(store.pin_high_water(), 1u);
    // Every seeded page was write-fetched by some fetcher (256 pages, 2,000
    // write fetches a thread, a stride coprime to 256), so each is dirty.
    const std::vector<PageId> dirty = store.DirtyPageIds();
    for (const PageId id : seeded) {
        EXPECT_NE(std::find(dirty.begin(), dirty.end(), id), dirty.end())
            << "page " << id << " was write-fetched and reads clean";
    }
}

// **The unpin takes no latch** (`UnpinFrameAt`), and an exclusive grant that
// waits for nobody is taken in the fetch's own hold: sweeps erase frames
// beside both, over more pages than the pool holds. A sweep that took a frame
// still pinned would hand its slot to another page under a holder, which
// reads the other page's stamp; a mark lost to a writeback's clean would
// leave a page's count short.
TEST(FrameTableStripeTest, SweepsAndWritebacksBesideUnlatchedUnpinsTakeNoHeldFrameAndLoseNoWrite) {
    auto device = MemoryPageDevice::Create(/*extent_pages=*/512, /*initial_pages=*/0);
    ASSERT_TRUE(device.ok()) << device.status().message();
    auto opened = DevicePageStore::Open(*device.value(), FrameCapacity{256},
                                        /*first_new_page_id=*/16);
    ASSERT_TRUE(opened.ok()) << opened.status().message();
    DevicePageStore& store = *opened.value();
    store.SetLatchArmed(true, /*concurrent_pinners=*/8);

    constexpr std::size_t kWordAt = 4096;
    const auto word = [](std::span<const std::byte> bytes, std::size_t k) {
        std::uint64_t v = 0;
        std::memcpy(&v, bytes.data() + kWordAt + 8 * k, 8);
        return v;
    };
    std::vector<PageId> ids;
    for (int i = 0; i < 384; ++i) {
        auto made = store.CreateNew();
        ASSERT_TRUE(made.ok()) << made.status().message();
        const PageId id = made.value().first;
        FormatPage(made.value().second.bytes(), PageType::kHeap);
        const std::uint64_t stamp = id;
        std::memcpy(made.value().second.bytes().data() + kWordAt, &stamp, 8);
        ids.push_back(id);
        made.value().second.Release();
        if (i % 64 == 63) {
            ASSERT_TRUE(store.Flush().ok());
        }
    }

    constexpr int kFetchers = 5;
    constexpr int kRounds = 8000;
    std::vector<std::atomic<std::uint64_t>> wrote(ids.size());
    std::atomic<int> wrong{0};
    std::atomic<int> failed{0};
    std::atomic<bool> done{false};
    // A pool whose every cold frame is dirty refuses a fill (`eviction.md`),
    // and a refused fetch wrote nothing: no failure of the hold's.
    const auto refused_or_failed = [&](const Status& s) {
        if (s.code() != StatusCode::kResourceExhausted) failed.fetch_add(1);
    };
    std::vector<std::thread> threads;
    for (int t = 0; t < kFetchers; ++t) {
        threads.emplace_back([&, t] {
            SetCurrentCore(static_cast<std::uint32_t>(t));
            for (int i = 0; i < kRounds; ++i) {
                // Half the fetches on eight pages, so grants meet holders.
                const std::size_t n = static_cast<std::size_t>(i * 7 + t * 31) %
                                      (i % 2 == 0 ? std::size_t{8} : ids.size());
                if (i % 3 == 0) {
                    auto page = store.Get(ids[n]);
                    if (!page.ok()) {
                        refused_or_failed(page.status());
                        continue;
                    }
                    if (word(page.value().bytes(), 0) != ids[n]) wrong.fetch_add(1);
                    const std::uint64_t next = word(page.value().bytes(), 1) + 1;
                    std::memcpy(page.value().bytes().data() + kWordAt + 8, &next, 8);
                    wrote[n].fetch_add(1);
                } else {
                    auto page = store.GetForRead(ids[n]);
                    if (!page.ok()) {
                        refused_or_failed(page.status());
                        continue;
                    }
                    if (word(page.value().bytes(), 0) != ids[n]) wrong.fetch_add(1);
                }
            }
        });
    }
    std::thread sweeper([&] {
        SetCurrentCore(kFetchers);
        while (!done.load()) {
            if (!store.Flush().ok()) failed.fetch_add(1);
            (void)store.EvictColdFrames(64);
        }
    });
    for (std::thread& th : threads) th.join();
    done.store(true);
    sweeper.join();

    EXPECT_EQ(wrong.load(), 0) << "a held frame was taken by another page";
    EXPECT_EQ(failed.load(), 0);
    EXPECT_EQ(store.live_pins(), 0u);
    EXPECT_EQ(store.pinned_frames(), 0u);
    for (std::size_t n = 0; n < ids.size(); ++n) {
        auto page = store.GetForRead(ids[n]);
        ASSERT_TRUE(page.ok()) << page.status().message();
        EXPECT_EQ(word(page.value().bytes(), 1), wrote[n].load()) << "page " << ids[n];
    }
}

}  // namespace
}  // namespace kds::storage
