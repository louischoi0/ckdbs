#include "two_core_rig.hpp"

#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include <gtest/gtest.h>

#include "armed_race.hpp"
#include "kds/base/current_core.hpp"
#include "kds/catalog/catalog.hpp"
#include "kds/catalog/well_known.hpp"
#include "kds/sched/coro.hpp"
#include "kds/sched/task.hpp"

// TYPE-AB-001-S3, R1 and R2: `ALTER COLUMN ... TYPE` through a slot with other
// cores' statements beside it (`docs/spec/alter.md` AL12). The served path on
// one core is `lock_family_test.cpp`'s `ConvertColumnWaitTest`; what needs two
// is a writer woken by another core's release, a reader whose memo another
// core's tail makes stale, and a schema scan running while the tail writes its
// two rows.

namespace kds::server {
namespace {

using namespace std::chrono_literals;

// About 50 leaves, so each pass is several slices and the statements beside a
// conversion run between the first row written and the tail.
constexpr int kRows = 900;
constexpr int kConversions = 24;

// Every row's `a` is negative: an `int32` cell read as an `int64` is then a
// large positive number, and the slots a conversion takes held older values.
std::int64_t ValueOf(int id) { return -1000 - id; }

struct Beside {
    std::atomic<bool> converted{false};  // the conversions are over
    std::atomic<int> finished{0};
    std::int64_t writes = 0;             // the writer's, read after the join
    std::int64_t reads = 0;
    int conversions = 0;
    // Each its own statement's, read after the join.
    std::vector<std::string> wrong_ddl;
    std::vector<std::string> wrong_write;
    std::vector<std::string> wrong_read;
};

bool StartsWith(const std::string& s, const char* with) { return s.rfind(with, 0) == 0; }

sched::Coro Convert(CommandDispatcher& d, Beside& b) {
    Session session;
    for (int i = 0; i < kConversions; ++i) {
        // Each conversion takes a slot and drops the column that held the last.
        for (const std::string& sql :
             {std::string("ALTER TABLE t ALTER COLUMN a TYPE ") + (i % 2 == 0 ? "int64" : "int32"),
              std::string("PURGE DROPPED COLUMNS FROM t")}) {
            DispatchOutcome out;
            // Either may lose its 1 s wait to the statements beside it, and
            // is then the client's to run again.
            do {
                co_await sched::Yield{};
                out = DispatchOutcome{};
                co_await d.DispatchAsync(sql, &session, &out);
            } while (out.status.code() == StatusCode::kTxnConflict);
            if (StartsWith(out.response, "ERR")) b.wrong_ddl.push_back(sql + " -> " + out.response);
            if (StartsWith(out.response, "ALTERED COLUMN")) ++b.conversions;
        }
    }
    b.converted.store(true, std::memory_order_release);
    b.finished.fetch_add(1, std::memory_order_release);
    co_return Status::OK();
}

// Row 1, and no other, by one each time.
sched::Coro Write(CommandDispatcher& d, Beside& b) {
    Session session;
    while (!b.converted.load(std::memory_order_acquire)) {
        DispatchOutcome out;
        co_await d.DispatchAsync("UPDATE t SET a = a - 1 WHERE id = 1", &session, &out);
        if (out.response == "UPDATED 1") {
            ++b.writes;
        } else if (out.status.code() != StatusCode::kTxnConflict) {
            b.wrong_write.push_back(out.response);
        }
        co_await sched::Yield{};
    }
    b.finished.fetch_add(1, std::memory_order_release);
    co_return Status::OK();
}

// A row the writer leaves alone, by name and whole: whatever the column's
// place, its value is the one the row was given.
sched::Coro Read(CommandDispatcher& d, Beside& b) {
    Session session;
    for (int i = 0; !b.converted.load(std::memory_order_acquire); ++i) {
        const int id = 2 + i % (kRows - 1);
        const std::string k = std::to_string(id);
        const std::string v = std::to_string(ValueOf(id));
        DispatchOutcome named;
        co_await d.DispatchAsync("SELECT a FROM t WHERE id = " + k, &session, &named);
        if (named.response != "a\\n" + v) b.wrong_read.push_back(k + ": " + named.response);
        DispatchOutcome whole;
        co_await d.DispatchAsync("SELECT * FROM t WHERE id = " + k, &session, &whole);
        if (whole.response != "id,a,pad\\n" + k + "," + v + ",p" &&
            whole.response != "id,pad,a\\n" + k + ",p," + v) {
            b.wrong_read.push_back(k + ": " + whole.response);
        }
        ++b.reads;
        co_await sched::Yield{};  // as a served session is, between two statements
    }
    b.finished.fetch_add(1, std::memory_order_release);
    co_return Status::OK();
}

TEST(ConvertColumnRigTest, AWriterAndAReaderOnTheOtherCoreMeetEveryConversionWhole) {
    auto opened = TwoCoreRig::Open(TwoCoreRig::Options{});
    ASSERT_TRUE(opened.ok()) << opened.status().message();
    std::unique_ptr<TwoCoreRig> rig = std::move(opened.value());
    CommandDispatcher& d0 = rig->core(0).dispatcher();
    CommandDispatcher& d1 = rig->core(1).dispatcher();
    ASSERT_TRUE(StartsWith(
        d0.Dispatch("CREATE TABLE t (id int64 PRIMARY KEY, a int32, pad char(400)) SPARE 2").response,
        "CREATED"));
    for (int id = 1; id <= kRows; ++id) {
        const std::string k = std::to_string(id);
        ASSERT_TRUE(StartsWith(d0.Dispatch("INSERT INTO t VALUES (" + k + ", " +
                                           std::to_string(ValueOf(id)) + ", 'p')")
                                   .response,
                               "INSERTED"));
    }

    Beside beside;
    const auto submit = [&](std::uint32_t core, sched::Coro task) {
        rig->core(core).scheduler().Submit(
            sched::MakeCoroTask(sched::SchedulingGroup::kForeground, std::move(task)));
    };
    submit(0, Convert(d0, beside));
    submit(1, Write(d1, beside));
    submit(1, Read(d1, beside));
    rig->Start();
    const auto over = [&] { return beside.finished.load(std::memory_order_acquire) == 3; };
    const auto deadline = std::chrono::steady_clock::now() + 60s;
    while (!over() && std::chrono::steady_clock::now() < deadline) {
        rig->wakers().Kick(0);
        rig->wakers().Kick(1);
        std::this_thread::sleep_for(1ms);
    }
    ASSERT_TRUE(over()) << "the statements never finished";
    rig->Stop();

    for (const auto* wrong : {&beside.wrong_ddl, &beside.wrong_write, &beside.wrong_read}) {
        EXPECT_TRUE(wrong->empty()) << wrong->size() << ", " << wrong->front();
    }
    EXPECT_EQ(beside.conversions, kConversions);
    EXPECT_GT(beside.writes, 0);
    EXPECT_GT(beside.reads, 0);
    // No write was lost between a row's read and the tail, and none landed on
    // the column a tail had dropped.
    for (CommandDispatcher* d : {&d0, &d1}) {
        EXPECT_EQ(d->Dispatch("SELECT a FROM t WHERE id = 1").response,
                  "a\\n" + std::to_string(ValueOf(1) - beside.writes));
        EXPECT_EQ(d->Dispatch("SELECT COUNT(*) FROM t WHERE a <= -1001").response,
                  "count(*)\\n" + std::to_string(kRows));
    }
}

// `[quiet-wrong]`: a relation's rows of `sys.columns` at the two ends of a chain
// of pages, and a tail that writes both. A scan the tail overtakes on the way
// reads one row before it and one after: both columns live, or neither.
TEST(ConvertColumnRigTest, ASchemaScanMeetsTheTailsTwoRowsAsOne) {
    std::unique_ptr<storage::MemoryPageDevice> device;
    const std::unique_ptr<storage::DevicePageStore> store =
        testing_race::ArmedStore(device, /*first_new_page_id=*/128);
    catalog::Catalog writer(*store);
    ASSERT_TRUE(writer.Bootstrap().ok());

    const auto column = [](std::uint32_t pos, const std::string& name) {
        catalog::SysColumnRow c{};
        c.pos = pos;
        catalog::SetName(c.name, name);
        c.type_val = catalog::kTypeValInt64;
        c.len = 8;
        c.notnull = true;
        return c;
    };
    const auto table = [&](const std::string& name, std::uint8_t spare) {
        catalog::Schema schema;
        schema.columns = {column(0, "id"), column(1, "b")};
        schema.spare_slots = spare;
        auto made = writer.CreateTable(catalog::kNamespacePublic, name, schema);
        EXPECT_TRUE(made.ok()) << made.status().message();
        return made.ok() ? made.value() : catalog::Oid{0};
    };
    const catalog::Oid oid = table("t", 2);
    ASSERT_NE(oid, 0u);
    const auto place = [&](std::uint16_t pos, bool dropped) {
        catalog::SysColumnRow c = column(pos, "a");
        if (dropped) c.flags = catalog::SysColumnRow::kColumnDropped;
        const Status added = writer.AddColumn(oid, c, pos, catalog::kBootstrapXid, nullptr, nullptr);
        ASSERT_TRUE(added.ok()) << added.message();
    };
    place(2, false);
    const auto tail_page = [&] {
        PageId last = catalog::kCatalogPageColumns;
        for (PageId id = last; id != kInvalidPageId;) {
            last = id;
            auto page = store->GetForRead(id);
            EXPECT_TRUE(page.ok());
            if (!page.ok()) break;
            id = heap::PageView(page.value().bytes()).next_page_id();
        }
        return last;
    };
    PageId last = tail_page();
    for (int i = 0, grown = 0; grown < 12; ++i) {
        ASSERT_LT(i, 1000);
        ASSERT_NE(table("f" + std::to_string(i), 0), 0u);
        if (const PageId now = tail_page(); now != last) {
            last = now;
            ++grown;
        }
    }
    place(3, true);

    std::atomic<bool> stop{false};
    std::atomic<int> scans{0};
    std::array<std::vector<std::string>, 6> torn;
    std::vector<std::thread> readers;
    for (std::uint32_t r = 0; r < torn.size(); ++r) {
        readers.emplace_back([&, r] {
            const CurrentCoreGuard as(1 + r);
            while (!stop.load(std::memory_order_acquire)) {
                catalog::Catalog cold(*store);  // a memo miss each time
                auto schema = cold.BuildSchemaFromColumns(oid);
                if (!schema.ok()) {
                    torn[r].push_back(schema.status().message());
                    stop.store(true, std::memory_order_release);
                    break;
                }
                int live = 0;
                for (const catalog::SysColumnRow& c : schema.value().columns) {
                    live += c.visible() && catalog::NameView(c.name) == "a";
                }
                if (live != 1) torn[r].push_back(std::to_string(live) + " live");
                scans.fetch_add(1, std::memory_order_release);
                // A scan holds the root throughout and the page latch has no
                // fairness: six of these back to back never let the writer in.
                std::this_thread::sleep_for(std::chrono::microseconds(500));
            }
        });
    }
    {
        const CurrentCoreGuard as(0);
        for (int i = 0; !stop.load(std::memory_order_acquire) &&
                        (i < 2000 || scans.load(std::memory_order_acquire) < 10000);
             ++i) {
            const std::uint16_t from = i % 2 == 0 ? 2 : 3;
            const Status s = writer.ReplaceColumn(oid, from, static_cast<std::uint16_t>(5 - from),
                                                  catalog::kBootstrapXid, nullptr);
            EXPECT_TRUE(s.ok()) << s.message();
            if (!s.ok()) break;
        }
    }
    stop.store(true, std::memory_order_release);
    for (std::thread& reader : readers) reader.join();
    for (const std::vector<std::string>& one : torn) {
        EXPECT_TRUE(one.empty()) << one.size() << " of " << scans.load() << ", " << one.front();
    }
}

}  // namespace
}  // namespace kds::server
