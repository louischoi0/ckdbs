#include <atomic>
#include <chrono>
#include <cstdint>
#include <memory>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

#include <gtest/gtest.h>

#include "kds/base/current_core.hpp"
#include "kds/base/status.hpp"
#include "kds/catalog/well_known.hpp"
#include "kds/exec/assertion_check.hpp"
#include "kds/parser/ast.hpp"
#include "kds/storage/cabin_bound_page.hpp"
#include "kds/storage/device_page_store.hpp"
#include "kds/storage/in_memory_page_store.hpp"
#include "kds/storage/memory_page_device.hpp"
#include "kds/sched/clock.hpp"
#include "kds/wal/checkpointer.hpp"
#include "kds/wal/log_scanner.hpp"
#include "kds/wal/manager.hpp"
#include "kds/wal/memory_log_device.hpp"
#include "kds/wal/payload.hpp"

#include "act_on_fetch_store.hpp"
#include "armed_race.hpp"

// **One assertion registry, reserved into from more than one core** (AT-S5d,
// AT-R15, D1).
//
// `assertion_enforce_test.cpp` asks every question one dispatcher can ask.
// This file asks the ones AT-S5 created and AT-S5d answers: a write runs
// where its session is, so the registry is the instance's and two threads
// check and reserve into one directory. Driven on the registry directly, over
// an armed store, because the dispatcher around it is one thread's.
//
//   - **Two cores admitting into one group admit exactly one**, and the
//     loser is refused at its *admission*, where a refused row burns
//     nothing. A pure admission let both through at count 0 once a second
//     thread existed - the defect the registry's hold closes.
//   - **An assertion adopted between an admission and its reservation is
//     checked at the reservation**, the arm that keeps a hold that does not
//     cover it from reserving unchecked.
//   - **A hold counts in every admission and in no snapshot**, and a hold
//     given back is room again.
//   - **A snapshot holds the directory against a reservation on another
//     core**, which is what keeps a checkpoint's base equal to the fold of
//     the records before it.
//   - **A held negative contribution lends no room**, and **every snapshot
//     equals the fold of the records before it** on a real shared log.
//   - **Eight cores reserving into one cabin lose no entry**, which pins
//     the directory latch and - measured, and said where - not the chain
//     latch.
//
// Mutations are recorded against each cell.

namespace kds::exec {
namespace {

using testing_race::ArmedStore;
using testing_race::Rendezvous;

// A BY column's schema row, carrying only the type a hand-built assertion needs.
catalog::SysColumnRow GroupColumn(std::uint32_t type_val) {
    catalog::SysColumnRow col{};
    col.type_val = type_val;
    return col;
}

inline constexpr catalog::Oid kOid = 4000;
inline constexpr int kThreads = 2;
// A record budget no cabin here comes near, for a visit that logs nothing.
inline constexpr std::size_t kUnboundedRecord = std::size_t{1} << 30;

// `GROUP BY (v) CHECK COUNT(*) <= bound` on `(id, v)`, built by hand with a
// chain rooted in `store` - what `AssertionBuild::Finish` hands `Adopt`,
// minus the scan.
LiveAssertion CountCap(storage::PageStore& store, std::uint64_t id, std::int64_t bound) {
    LiveAssertion a;
    a.assertion_id = id;
    a.target_oid = kOid;
    a.name = "cap";
    a.aggregate = BoundAggregate::kCount;
    a.group_cols = {1};
    a.group_col_names = {"v"};
    a.group_columns = {GroupColumn(catalog::kTypeValInt64)};
    a.chain = BoundCabinChainWriter(id);
    EXPECT_TRUE(a.chain.EnsureRoot(store, /*wal=*/nullptr).ok());
    a.cabin = BoundCabin(BoundAggregate::kCount, bound);
    return a;
}

// An `INSERT`'s VALUES list after the tuple key: the one column, `v`.
std::vector<parser::AstValue> Row(std::int64_t v) {
    std::vector<parser::AstValue> row(1);
    row[0].type = parser::ValueType::kInt;
    row[0].int_val = v;
    return row;
}

// The group's count in a snapshot, 0 where the snapshot has no such group.
std::int64_t SnapshotCount(const AssertionEnforcer& enforcer, std::int64_t v) {
    const std::string key = EncodeGroupKey(Row(v));
    for (const wal::AssertionCabinSnapshot& cabin : enforcer.SnapshotAssertions()) {
        for (const wal::AssertionSnapshotGroup& group : cabin.groups) {
            if (group.key == key) return group.count;
        }
    }
    return 0;
}

TEST(AssertionRaceTest, TwoCoresAdmittingIntoOneGroupAdmitExactlyOneAndRefuseTheOtherAtAdmission) {
    // **D1's second half.** Both threads admit a row into the same group of
    // `COUNT(*) <= 1`, and the rendezvous between the two calls holds both
    // on the far side of their admission before either reserves - which is
    // the interleaving the page work between the two calls opens on a real
    // write path, and the one a pure admission cannot survive: both read
    // count 0.
    //
    // **What is asserted is where the loser is refused**, not only that it
    // is: at `AdmitInsert`, before an id or a placement, so a refused row
    // still burns nothing (BI9). `ReserveInsert` re-checks an assertion its
    // hold does not cover, so without the hold one row would still land -
    // but only after the second had been placed and refused at its
    // reservation.
    //
    // **Mutation**, measured: `AdmitInsert` giving each hold straight back
    // instead of keeping it - both admissions answer OK, killed 5 runs in 5
    // (and 5 in 5 against the first draft's equivalent).
    std::unique_ptr<storage::MemoryPageDevice> device;
    auto store = ArmedStore(device);
    ASSERT_NE(store, nullptr);
    AssertionEnforcer enforcer(/*shared=*/true);
    enforcer.Adopt(CountCap(*store, /*id=*/1, /*bound=*/1));

    constexpr int kRounds = 200;
    Rendezvous gate(kThreads);
    std::vector<std::atomic<int>> admitted(kRounds);
    std::vector<std::atomic<int>> refused_at_admission(kRounds);
    std::atomic<int> reservation_failures{0};

    std::vector<std::thread> threads;
    for (int t = 0; t < kThreads; ++t) {
        threads.emplace_back([&, t] {
            SetCurrentCore(static_cast<std::uint32_t>(t));
            const std::uint64_t txn = 100 + static_cast<std::uint64_t>(t);
            for (int round = 0; round < kRounds; ++round) {
                const auto values = Row(round);
                AssertionEnforcer::Hold hold;
                gate.Wait();
                const Status admit = enforcer.AdmitInsert(kOid, values, txn, hold);
                gate.Wait();  // both have asked; neither has reserved
                if (!admit.ok()) {
                    if (admit.code() == StatusCode::kAssertionViolation) {
                        refused_at_admission[round].fetch_add(1);
                    }
                    continue;
                }
                const std::uint64_t tuple_key = static_cast<std::uint64_t>(round) * 2 + t + 1;
                if (enforcer.ReserveInsert(*store, /*wal=*/nullptr, txn, hold, kOid, values, tuple_key,
                                           kInvalidPageId, 0)
                        .ok()) {
                    admitted[round].fetch_add(1);
                } else {
                    reservation_failures.fetch_add(1);
                }
            }
        });
    }
    for (std::thread& thread : threads) thread.join();

    EXPECT_EQ(reservation_failures.load(), 0);
    for (int round = 0; round < kRounds; ++round) {
        EXPECT_EQ(admitted[round].load(), 1) << "round " << round;
        EXPECT_EQ(refused_at_admission[round].load(), 1)
            << "round " << round << ": the loser was not refused at its admission";
        EXPECT_EQ(SnapshotCount(enforcer, round), 1) << "round " << round;
    }
}

TEST(AssertionRaceTest, AnAssertionAdoptedBetweenAnAdmissionAndItsReservationIsCheckedThere) {
    // The arm that keeps a hold honest about what it covers. The row is
    // admitted while the relation carries no assertion - its hold is empty -
    // and `COUNT(*) <= 0` is adopted before the reservation, which is the
    // shape a build finishing on another core between the two calls takes.
    // Reserving it unchecked would put a row in a group the constraint says
    // must stay empty; the reservation checks it instead, and refuses.
    //
    // **Mutation**, measured: `ReserveInsert` admitting an uncovered
    // assertion with no check - the reservation answers OK and the group
    // reads 1, killed 1 in 1 (the cell is single-threaded).
    std::unique_ptr<storage::MemoryPageDevice> device;
    auto store = ArmedStore(device);
    ASSERT_NE(store, nullptr);
    AssertionEnforcer enforcer(/*shared=*/true);

    const auto values = Row(7);
    AssertionEnforcer::Hold hold;
    ASSERT_TRUE(enforcer.AdmitInsert(kOid, values, /*writer_txn=*/1, hold).ok());
    enforcer.Adopt(CountCap(*store, /*id=*/1, /*bound=*/0));

    const Status reserved =
        enforcer.ReserveInsert(*store, /*wal=*/nullptr, 1, hold, kOid, values, /*tuple_key=*/1,
                               kInvalidPageId, 0);
    EXPECT_EQ(reserved.code(), StatusCode::kAssertionViolation) << reserved.message();
    EXPECT_EQ(SnapshotCount(enforcer, 7), 0);
}

TEST(AssertionRaceTest, AHoldCountsInEveryAdmissionAndInNoSnapshotAndIsRoomAgainOnceGivenBack) {
    // What a hold is, stated on one thread. Held, it refuses the next
    // admission to its group and names its transaction as the one to wait
    // for; it is in no snapshot, because no record describes it yet; given
    // back unreserved, the group has its room again; reserved, it is header.
    //
    // **Mutation**, measured: a `Hold` whose release gives nothing back
    // fails the third admission - killed 1 in 1 (single-threaded).
    std::unique_ptr<storage::MemoryPageDevice> device;
    auto store = ArmedStore(device);
    ASSERT_NE(store, nullptr);
    AssertionEnforcer enforcer(/*shared=*/true);
    enforcer.Adopt(CountCap(*store, /*id=*/1, /*bound=*/1));
    const auto values = Row(7);

    {
        AssertionEnforcer::Hold first;
        ASSERT_TRUE(enforcer.AdmitInsert(kOid, values, /*writer_txn=*/1, first).ok());
        EXPECT_EQ(SnapshotCount(enforcer, 7), 0) << "a hold reached the header before its record";

        std::uint64_t reserver = 0;
        AssertionEnforcer::Hold second;
        const Status refused = enforcer.AdmitInsert(kOid, values, /*writer_txn=*/2, second,
                                                    &reserver);
        EXPECT_EQ(refused.code(), StatusCode::kAssertionViolation) << refused.message();
        EXPECT_EQ(reserver, 1u) << "a refusal caused by a hold names nobody to wait for";
    }  // `first` gives its hold back here, unreserved

    AssertionEnforcer::Hold third;
    ASSERT_TRUE(enforcer.AdmitInsert(kOid, values, /*writer_txn=*/3, third).ok())
        << "a hold given back left the group full";
    ASSERT_TRUE(enforcer
                    .ReserveInsert(*store, /*wal=*/nullptr, 3, third, kOid, values, /*tuple_key=*/3,
                                   kInvalidPageId, 0)
                    .ok());
    EXPECT_EQ(SnapshotCount(enforcer, 7), 1);
}

TEST(AssertionRaceTest, ASnapshotHoldsTheDirectoryAgainstAReservationOnAnotherCore) {
    // **The checkpoint's half.** A checkpoint's `ASSERT_SNAPSHOT` is a base
    // only if it equals the fold of every `ASSERT_*` record before it, and a
    // reservation on another core appends its record and moves the header
    // in one step. So `VisitSnapshots` holds the directory latch until the
    // snapshot's own records are appended, and a reservation that arrives
    // meanwhile waits for it. Here the visitor stands for the checkpointer:
    // it holds the call open while the other thread reserves, and reads
    // whether the reservation got in.
    //
    // **Mutation**, measured: `VisitSnapshots` calls `visit(SnapshotLocked())`
    // without the guard - the reservation lands inside the visit, killed 3
    // runs in 3.
    std::unique_ptr<storage::MemoryPageDevice> device;
    auto store = ArmedStore(device);
    ASSERT_NE(store, nullptr);
    AssertionEnforcer enforcer(/*shared=*/true);
    enforcer.Adopt(CountCap(*store, /*id=*/1, /*bound=*/10));
    const auto values = Row(7);

    std::atomic<bool> admitted{false};
    std::atomic<bool> visiting{false};
    std::atomic<bool> reserving{false};
    std::atomic<bool> reserved{false};
    std::thread other([&] {
        SetCurrentCore(1);
        AssertionEnforcer::Hold hold;
        EXPECT_TRUE(enforcer.AdmitInsert(kOid, values, /*writer_txn=*/1, hold).ok());
        admitted.store(true, std::memory_order_release);
        while (!visiting.load(std::memory_order_acquire)) std::this_thread::yield();
        reserving.store(true, std::memory_order_release);
        EXPECT_TRUE(enforcer
                        .ReserveInsert(*store, /*wal=*/nullptr, 1, hold, kOid, values, /*tuple_key=*/1,
                                       kInvalidPageId, 0)
                        .ok());
        reserved.store(true, std::memory_order_release);
    });

    SetCurrentCore(0);
    // The admission takes the same latch, so it goes first: a visit begun
    // before it would hold the thread this visit is waiting on.
    while (!admitted.load(std::memory_order_acquire)) std::this_thread::yield();
    bool landed_inside = false;
    std::int64_t seen = -1;
    const Status visited = enforcer.VisitSnapshots(
        kUnboundedRecord, [&](const std::vector<wal::AssertionCabinSnapshot>& cabins) -> Status {
            seen = cabins.empty() || cabins.front().groups.empty() ? 0
                                                                   : cabins.front().groups[0].count;
            visiting.store(true, std::memory_order_release);
            while (!reserving.load(std::memory_order_acquire)) std::this_thread::yield();
            // An in-memory reservation takes microseconds; a tenth of a
            // second is the margin that makes "it did not land" a reading
            // rather than a race.
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            landed_inside = reserved.load(std::memory_order_acquire);
            return Status::OK();
        });
    other.join();

    ASSERT_TRUE(visited.ok()) << visited.message();
    EXPECT_EQ(seen, 0);
    EXPECT_FALSE(landed_inside) << "a reservation moved the header while a snapshot was held";
    EXPECT_TRUE(reserved.load());
    EXPECT_EQ(SnapshotCount(enforcer, 7), 1);
}

TEST(AssertionRaceTest, EightCoresReservingIntoOneCabinLoseNoEntryAndCountEveryOne) {
    // Every entry any core appended is on the chain, and the header counts
    // exactly them, with eight writers reserving into one assertion and
    // crossing the chain's page boundary some thirty times.
    //
    // **What this pins is the directory latch**: unarmed, the eight corrupt
    // the maps and the directory between them. **Mutation**, measured: the
    // registry's latch never armed - killed 5 in 5.
    //
    // **What it does not pin is the chain latch**, and the measurement says
    // why rather than leaving it to be assumed. Without it two writers can
    // both find the tail full and both grow, but a growth links from the
    // *live* tail under that page's latch rather than from the page the
    // grower found full, so the second growth chains onto the first's new
    // page instead of relinking past it. Losing a link takes a third writer
    // reading the tail inside another's growth, a window this shape does not
    // open: the chain latch removed survived 10 runs in 10, at two writers
    // and again at eight. The latch stays because the writer's tail and page
    // count are plain fields two threads would otherwise write - a data race
    // a ThreadSanitizer run would report whatever this cell observes.
    std::unique_ptr<storage::MemoryPageDevice> device;
    auto store = ArmedStore(device);
    ASSERT_NE(store, nullptr);
    AssertionEnforcer enforcer(/*shared=*/true);
    LiveAssertion cap = CountCap(*store, /*id=*/1, /*bound=*/1'000'000);
    const PageId root = cap.chain.root();
    enforcer.Adopt(std::move(cap));

    constexpr int kWriters = 8;
    constexpr int kPerThread = 1000;
    Rendezvous gate(kWriters);
    std::atomic<int> failures{0};
    std::vector<std::thread> threads;
    for (int t = 0; t < kWriters; ++t) {
        threads.emplace_back([&, t] {
            SetCurrentCore(static_cast<std::uint32_t>(t));
            const std::uint64_t txn = 100 + static_cast<std::uint64_t>(t);
            const auto values = Row(t);
            for (int n = 0; n < kPerThread; ++n) {
                AssertionEnforcer::Hold hold;
                gate.Wait();
                const std::uint64_t tuple_key = static_cast<std::uint64_t>(n) * kWriters + t + 1;
                if (!enforcer.AdmitInsert(kOid, values, txn, hold).ok() ||
                    !enforcer
                         .ReserveInsert(*store, /*wal=*/nullptr, txn, hold, kOid, values, tuple_key,
                                        kInvalidPageId, 0)
                         .ok()) {
                    failures.fetch_add(1);
                }
            }
        });
    }
    for (std::thread& thread : threads) thread.join();
    ASSERT_EQ(failures.load(), 0);

    std::uint64_t on_chain = 0;
    std::uint32_t pages = 0;
    for (PageId id = root; id != kInvalidPageId; ++pages) {
        ASSERT_LT(pages, 1000u) << "the chain's links form a cycle";
        auto page = store->GetForRead(id);
        ASSERT_TRUE(page.ok()) << page.status().message();
        auto view = storage::cabin::BoundCabinPage::Open(page.value().bytes());
        ASSERT_TRUE(view.ok()) << view.status().message();
        on_chain += view.value().entry_count();
        id = view.value().next_page_id();
    }
    EXPECT_GT(pages, 2u) << "the run never grew the chain, so it tested nothing";
    EXPECT_EQ(on_chain, static_cast<std::uint64_t>(kWriters) * kPerThread)
        << "an entry was appended to a page the chain no longer reaches";
    for (int t = 0; t < kWriters; ++t) EXPECT_EQ(SnapshotCount(enforcer, t), kPerThread);
}

// `GROUP BY (g) CHECK SUM(a) <= bound` on `(id, g, a)`.
LiveAssertion SumCap(storage::PageStore& store, std::uint64_t id, std::int64_t bound) {
    LiveAssertion a = CountCap(store, id, bound);
    a.aggregate = BoundAggregate::kSum;
    a.sum_col = 2;
    a.sum_col_name = "a";
    a.cabin = BoundCabin(BoundAggregate::kSum, bound);
    return a;
}

std::vector<parser::AstValue> Row2(std::int64_t g, std::int64_t amount) {
    std::vector<parser::AstValue> row(2);
    row[0].type = parser::ValueType::kInt;
    row[0].int_val = g;
    row[1].type = parser::ValueType::kInt;
    row[1].int_val = amount;
    return row;
}

TEST(AssertionRaceTest, ANegativeContributionIsHeldAsZeroSoItLendsNoRoom) {
    // A held contribution counts in every admission - **only if it is
    // positive**. A negative one would read as room, and the statement that
    // holds it can still fail and take the room back: the group is at its
    // bound of 10, a -5 is held, and a +3 that fits only if the -5 is real
    // must be refused until the -5 is logged.
    //
    // **Mutation**, measured: `AdmitLocked` counting negative holds too -
    // the +3 is admitted against 5, killed 1 in 1 (single-threaded).
    std::unique_ptr<storage::MemoryPageDevice> device;
    auto store = ArmedStore(device);
    ASSERT_NE(store, nullptr);
    AssertionEnforcer enforcer(/*shared=*/true);
    enforcer.Adopt(SumCap(*store, /*id=*/1, /*bound=*/10));

    {
        AssertionEnforcer::Hold full;
        ASSERT_TRUE(enforcer.AdmitInsert(kOid, Row2(1, 10), /*writer_txn=*/1, full).ok());
        ASSERT_TRUE(enforcer
                        .ReserveInsert(*store, /*wal=*/nullptr, 1, full, kOid, Row2(1, 10),
                                       /*tuple_key=*/1, kInvalidPageId, 0)
                        .ok());
    }

    AssertionEnforcer::Hold negative;
    ASSERT_TRUE(enforcer.AdmitInsert(kOid, Row2(1, -5), /*writer_txn=*/2, negative).ok());
    {
        AssertionEnforcer::Hold three;
        EXPECT_EQ(enforcer.AdmitInsert(kOid, Row2(1, 3), /*writer_txn=*/3, three).code(),
                  StatusCode::kAssertionViolation)
            << "a held -5 lent its room before its record existed";
    }
    ASSERT_TRUE(enforcer
                    .ReserveInsert(*store, /*wal=*/nullptr, 2, negative, kOid, Row2(1, -5),
                                   /*tuple_key=*/2, kInvalidPageId, 0)
                    .ok());
    // Logged and undecided, the -5 is still no room for another transaction
    // (`assertion.md` §4.3): its rollback would give it back with no bound
    // asked. It is room for its own transaction, and for every other once it
    // commits.
    {
        AssertionEnforcer::Hold three;
        EXPECT_EQ(enforcer.AdmitInsert(kOid, Row2(1, 3), /*writer_txn=*/3, three).code(),
                  StatusCode::kAssertionViolation)
            << "an undecided logged -5 lent its room";
        AssertionEnforcer::Hold own;
        EXPECT_TRUE(enforcer.AdmitInsert(kOid, Row2(1, 3), /*writer_txn=*/2, own).ok())
            << "a transaction's own lowering is its own room";
    }
    enforcer.CommitTxn(2);
    AssertionEnforcer::Hold three;
    EXPECT_TRUE(enforcer.AdmitInsert(kOid, Row2(1, 3), /*writer_txn=*/3, three).ok())
        << "the -5 is committed and the group is at 5";
}

TEST(AssertionRaceTest, EverySnapshotEqualsTheFoldOfTheRecordsBeforeIt) {
    // **The durability claim, on a real log.** A checkpoint's
    // `ASSERT_SNAPSHOT` is recovery's base, and recovery folds onto it only
    // the `ASSERT_*` records *after* it - so a snapshot must equal the fold
    // of every record before it, or a mount that starts there counts one
    // reservation twice or not at all. Two writer threads reserve into one
    // assertion through their own managers attached to one shared stream,
    // and the third snapshots the registry into that stream as often as it
    // can while they do. Afterwards the stream is read back in order: every
    // snapshot must match the reservations logged ahead of it.
    //
    // **Mutation**, measured: `ReserveOne` appending its record before it
    // takes the directory latch for the header change - a snapshot lands
    // between the two - killed 5 runs in 5, and again 5 in 5 on the per-row
    // commit shape (CL-S3, Debug).
    constexpr std::uint64_t kSegment = 4 * 1024 * 1024;
    auto log_device = wal::MemoryLogDevice::Create(kSegment);
    ASSERT_TRUE(log_device.ok()) << log_device.status().message();
    sched::ManualClock clock;
    wal::WalManagerConfig owner_config;
    owner_config.shared_stream = true;
    owner_config.ring_capacity = 2 * 1024 * 1024;
    auto owner = wal::WalManager::Open(log_device.value().get(), clock, /*core_id=*/0,
                                       owner_config);
    ASSERT_TRUE(owner.ok()) << owner.status().message();
    owner.value()->StartWriter();

    std::unique_ptr<storage::MemoryPageDevice> device;
    auto store = ArmedStore(device);
    ASSERT_NE(store, nullptr);
    AssertionEnforcer enforcer(/*shared=*/true);
    enforcer.Adopt(CountCap(*store, /*id=*/1, /*bound=*/1'000'000));

    constexpr int kPerThread = 400;
    std::atomic<int> writing{kThreads};
    std::atomic<int> failures{0};
    std::vector<std::thread> threads;
    for (int t = 0; t < kThreads; ++t) {
        threads.emplace_back([&, t] {
            const auto core = static_cast<std::uint32_t>(t + 1);
            SetCurrentCore(core);
            auto wal = wal::WalManager::Attach(owner.value()->stream(), owner.value()->writer(),
                                               clock, core);
            if (!wal.ok()) {
                failures.fetch_add(1);
                writing.fetch_sub(1);
                return;
            }
            const auto values = Row(t);
            for (int n = 0; n < kPerThread; ++n) {
                AssertionEnforcer::Hold hold;
                const std::uint64_t tuple_key = static_cast<std::uint64_t>(n) * kThreads + t + 1;
                // One transaction per row, its pending set dropped right
                // after the reservation - the dispatcher drops it once
                // TXN_COMMIT is logged (CL-R5); the fold reads ASSERT_RESERVE
                // alone, so no commit record is needed. Left open, every
                // snapshot would list all of them (ASSERT_PENDING, CL-R1)
                // under the latch the loop holds, starving the writers.
                const std::uint64_t txn = 100 + tuple_key;
                if (!enforcer.AdmitInsert(kOid, values, txn, hold).ok() ||
                    !enforcer
                         .ReserveInsert(*store, wal.value().get(), txn, hold, kOid, values, tuple_key,
                                        kInvalidPageId, 0)
                         .ok()) {
                    failures.fetch_add(1);
                }
                enforcer.CommitTxn(txn);
            }
            writing.fetch_sub(1);
        });
    }

    SetCurrentCore(0);
    int snapshots = 0;
    while (writing.load(std::memory_order_acquire) > 0) {
        ASSERT_TRUE(enforcer
                        .VisitSnapshots(owner.value()->shared_record_payload_bytes(),
                                        [&](const std::vector<wal::AssertionCabinSnapshot>& cabins)
                                            -> Status {
                            for (const wal::AssertionCabinSnapshot& cabin : cabins) {
                                if (Status s = wal::LogAssertionSnapshot(*owner.value(), cabin);
                                    !s.ok()) {
                                    return s;
                                }
                            }
                            return Status::OK();
                        })
                        .ok());
        ++snapshots;
    }
    for (std::thread& thread : threads) thread.join();
    ASSERT_EQ(failures.load(), 0);
    ASSERT_TRUE(owner.value()->Flush().ok());

    // The stream, in order: the fold of every reservation so far, per group,
    // against every snapshot's groups.
    std::unordered_map<std::uint32_t, std::int64_t> folded;
    int checked = 0;
    int mismatched = 0;
    auto scanned = wal::ScanLog(
        *log_device.value(), /*core_id=*/0, /*from_lsn=*/0,
        [&](const wal::DecodedRecord& record) -> Status {
            if (record.type() == wal::RecordType::kAssertReserve) {
                auto entry = wal::DecodeAssertEntry(record.payload);
                if (!entry.ok()) return entry.status();
                ++folded[entry.value().fields.group_id];
            } else if (record.type() == wal::RecordType::kAssertSnapshot) {
                auto snapshot = wal::DecodeAssertSnapshot(record.payload);
                if (!snapshot.ok()) return snapshot.status();
                for (const wal::SnapshotGroupEntry& group : snapshot.value().groups) {
                    ++checked;
                    if (group.count != folded[group.group_id]) ++mismatched;
                }
            }
            return Status::OK();
        });
    ASSERT_TRUE(scanned.ok()) << scanned.status().message();

    EXPECT_GT(snapshots, 10) << "too few snapshots landed among the reservations to test anything";
    EXPECT_GT(checked, 0);
    EXPECT_EQ(mismatched, 0) << "of " << checked
                             << " snapshot groups, some differ from the fold before them";
    std::int64_t total = 0;
    for (const auto& [group, count] : folded) total += count;
    EXPECT_EQ(total, static_cast<std::int64_t>(kThreads) * kPerThread);
}

// ---- CL: what a checkpoint lists for a transaction not yet decided ---------
//
// A page entry names no transaction, so a checkpoint's `ASSERT_PENDING` is the
// only durable statement of whose a counted reservation is (CL-R1). These pin
// the registry's half: what `SnapshotAssertions` lists while a transaction is
// open, while its abort is part-way, and after.

// The reservations the snapshot lists under `txn`, across every assertion.
std::vector<wal::AssertionPendingReservation> ListedFor(const AssertionEnforcer& enforcer,
                                                        std::uint64_t txn) {
    std::vector<wal::AssertionPendingReservation> out;
    for (const wal::AssertionCabinSnapshot& cabin : enforcer.SnapshotAssertions()) {
        for (const wal::AssertionPendingReservation& r : cabin.pending) {
            if (r.txn_id == txn) out.push_back(r);
        }
    }
    return out;
}

// Admits and reserves one `INSERT` row of `v` under `txn`.
void ReserveRow(AssertionEnforcer& enforcer, storage::PageStore& store, wal::WalManager* wal,
                std::uint64_t txn, std::int64_t v, std::uint64_t tuple_key) {
    AssertionEnforcer::Hold hold;
    const auto values = Row(v);
    ASSERT_TRUE(enforcer.AdmitInsert(kOid, values, txn, hold).ok());
    ASSERT_TRUE(enforcer
                    .ReserveInsert(store, wal, txn, hold, kOid, values, tuple_key,
                                   kInvalidPageId, 0)
                    .ok());
}

// **A checkpoint during an abort lists exactly what the abort has not given
// back.** `AbortTxn` takes the set out of `pending_` before its loop and gives
// each reservation back in turn, fetching its page outside the registry latch
// - where another core's checkpoint can snapshot. The headers then still count
// the ones not yet reached, and a crash after that checkpoint, before the
// abort's own records are durable, leaves them in the base: only the list
// names them.
//
// **Mutation**: `list(aborting_)` removed from `SnapshotLocked` - the
// mid-abort list is empty; the `pop_back` after a give-back removed - it lists
// two.
TEST(AssertionPendingListTest, ACheckpointDuringAnAbortListsWhatItHasNotGivenBack) {
    storage::InMemoryPageStore backing;
    testing_race::ActOnFetchStore store(backing);
    AssertionEnforcer enforcer(/*shared=*/false);
    enforcer.Adopt(CountCap(store, /*id=*/1, /*bound=*/10));

    ReserveRow(enforcer, store, nullptr, /*txn=*/7, /*v=*/1, /*tuple_key=*/1);
    ReserveRow(enforcer, store, nullptr, /*txn=*/7, /*v=*/2, /*tuple_key=*/2);
    ReserveRow(enforcer, store, nullptr, /*txn=*/8, /*v=*/1, /*tuple_key=*/3);
    const auto open = ListedFor(enforcer, 7);
    ASSERT_EQ(open.size(), 2u) << "an open transaction's reservations are listed";
    ASSERT_EQ(ListedFor(enforcer, 8).size(), 1u);

    // The abort unwinds in reverse: v=2 first, then v=1. Its second fetch of
    // the entry page is the window between the two.
    std::vector<wal::AssertionPendingReservation> mid;
    std::int64_t mid_count_1 = -1;
    std::int64_t mid_count_2 = -1;
    store.OnFetch(open.front().page_id, /*nth=*/2, [&] {
        mid = ListedFor(enforcer, 7);
        mid_count_1 = SnapshotCount(enforcer, 1);
        mid_count_2 = SnapshotCount(enforcer, 2);
    });
    ASSERT_TRUE(enforcer.AbortTxn(store, nullptr, 7).ok());
    ASSERT_TRUE(store.fired());
    ASSERT_EQ(mid.size(), 1u) << "mid-abort, the one not yet given back is listed, and only it";
    EXPECT_EQ(mid.front().key, EncodeGroupKey(Row(1)));
    EXPECT_FALSE(mid.front().departure);
    EXPECT_EQ(mid_count_2, 0) << "the one given back is out of its header";
    EXPECT_EQ(mid_count_1, 2) << "the one listed is still counted";

    EXPECT_TRUE(ListedFor(enforcer, 7).empty()) << "a finished abort lists nothing";
    enforcer.CommitTxn(8);
    EXPECT_TRUE(ListedFor(enforcer, 8).empty()) << "a committed set lists nothing";
    EXPECT_EQ(SnapshotCount(enforcer, 1), 1);
}

// **A refusal behind a rollback in progress names it** (AUDIT_001 14-4): what
// the abort has not given back still fills the group, so the refused statement
// has a decide to wait for; once all of it is given back there is none.
TEST(AssertionPendingListTest, ARefusalDuringAnAbortNamesTheAbortingTransaction) {
    storage::InMemoryPageStore backing;
    testing_race::ActOnFetchStore store(backing);
    AssertionEnforcer enforcer(/*shared=*/false);
    enforcer.Adopt(CountCap(store, /*id=*/1, /*bound=*/2));
    ReserveRow(enforcer, store, nullptr, /*txn=*/7, /*v=*/1, /*tuple_key=*/1);
    ReserveRow(enforcer, store, nullptr, /*txn=*/7, /*v=*/1, /*tuple_key=*/2);
    ReserveRow(enforcer, store, nullptr, /*txn=*/8, /*v=*/2, /*tuple_key=*/3);
    ReserveRow(enforcer, store, nullptr, /*txn=*/8, /*v=*/2, /*tuple_key=*/4);
    const auto open = ListedFor(enforcer, 7);
    ASSERT_EQ(open.size(), 2u);

    // The first fetch of the unwind: nothing is given back yet.
    std::uint64_t mine = 0;
    std::uint64_t other = 0;
    std::uint64_t own = 99;
    store.OnFetch(open.front().page_id, /*nth=*/1, [&] {
        AssertionEnforcer::Hold hold;
        EXPECT_FALSE(enforcer.AdmitInsert(kOid, Row(1), /*writer=*/9, hold, &mine).ok());
        EXPECT_FALSE(enforcer.AdmitInsert(kOid, Row(2), /*writer=*/9, hold, &other).ok());
        own = 0;
        EXPECT_FALSE(enforcer.AdmitInsert(kOid, Row(1), /*writer=*/7, hold, &own).ok());
    });
    ASSERT_TRUE(enforcer.AbortTxn(store, nullptr, 7).ok());
    ASSERT_TRUE(store.fired());
    EXPECT_EQ(mine, 7u) << "the rollback in progress is what fills the group";
    EXPECT_EQ(other, 8u) << "it holds nothing of this group";
    EXPECT_EQ(own, 0u) << "a transaction never waits for itself";

    AssertionEnforcer::Hold hold;
    EXPECT_TRUE(enforcer.AdmitInsert(kOid, Row(1), /*writer=*/9, hold).ok());
}

// **An abort takes back only its own entry, named on the page** (AUDIT_001
// 14-3): an enforced cabin links no entries, so a slot that is not the
// reservation's - here one already marked - must be refused by what it holds,
// with the header as it was.
//
// **Mutation**: the entry's check in `AbortTxn` removed - the abort is OK and
// the group reads 0.
TEST(AssertionPendingListTest, AnAbortRefusesAnEntryThatIsNotItsReservations) {
    storage::InMemoryPageStore store;
    AssertionEnforcer enforcer(/*shared=*/false);
    enforcer.Adopt(CountCap(store, /*id=*/1, /*bound=*/10));
    ReserveRow(enforcer, store, nullptr, /*txn=*/7, /*v=*/1, /*tuple_key=*/1);
    const auto open = ListedFor(enforcer, 7);
    ASSERT_EQ(open.size(), 1u);
    {
        auto page = store.Get(open.front().page_id);
        ASSERT_TRUE(page.ok());
        auto view = storage::cabin::BoundCabinPage::Open(page.value().bytes());
        ASSERT_TRUE(view.ok());
        ASSERT_TRUE(view.value().MarkOrphaned(open.front().index).ok());
    }
    EXPECT_EQ(enforcer.AbortTxn(store, nullptr, 7).code(), StatusCode::kCorruption);
    EXPECT_EQ(SnapshotCount(enforcer, 1), 1) << "nothing was given back";
}

// **An unwind refused part-way stops the log** (CL-Q7 (b)). The reservation
// not reached stays counted in its header while the caller's `Abort` takes the
// row back, and nothing after the abort names it; stopped, no `TXN_ABORT` and
// no later checkpoint becomes durable, so the next mount finds the transaction
// a loser and gives it back (CL-R1).
//
// **Mutation**: the `FailStop` call in `AbortTxn` removed - the log runs on.
TEST(AssertionPendingListTest, AnUnwindRefusedPartWayStopsTheLog) {
    auto log_device = wal::MemoryLogDevice::Create(4 * 1024 * 1024);
    ASSERT_TRUE(log_device.ok()) << log_device.status().message();
    sched::ManualClock clock;
    auto wal = wal::WalManager::Open(log_device.value().get(), clock, /*core_id=*/0,
                                     wal::WalManagerConfig{});
    ASSERT_TRUE(wal.ok()) << wal.status().message();

    storage::InMemoryPageStore backing;
    testing_race::ActOnFetchStore store(backing);
    AssertionEnforcer enforcer(/*shared=*/false);
    enforcer.Adopt(CountCap(store, /*id=*/1, /*bound=*/10));
    ReserveRow(enforcer, store, wal.value().get(), /*txn=*/7, /*v=*/1, /*tuple_key=*/1);
    ReserveRow(enforcer, store, wal.value().get(), /*txn=*/7, /*v=*/2, /*tuple_key=*/2);
    const auto open = ListedFor(enforcer, 7);
    ASSERT_EQ(open.size(), 2u);

    store.FailFetch(open.front().page_id, /*nth=*/2);
    const Status unwound = enforcer.AbortTxn(store, wal.value().get(), 7);
    EXPECT_EQ(unwound.code(), StatusCode::kIoError) << unwound.message();
    EXPECT_TRUE(wal.value()->stopped()) << "a part-way unwind must not leave the log running";
    EXPECT_FALSE(wal.value()->Append({wal::RecordType::kTxnAbort, 7, kInvalidPageId}).ok())
        << "no TXN_ABORT reaches the log after it";
}

}  // namespace
}  // namespace kds::exec
