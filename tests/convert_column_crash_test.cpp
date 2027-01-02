#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "act_on_fetch_store.hpp"
#include "kds/base/status.hpp"
#include "kds/bootstrap/bootstrap.hpp"
#include "kds/catalog/catalog.hpp"
#include "kds/catalog/well_known.hpp"
#include "kds/server/command_dispatcher.hpp"
#include "kds/storage/heap/heap_page.hpp"
#include "kds/storage/in_memory_page_store.hpp"
#include "kds/txn/manager.hpp"
#include "kds/txn/trx_id.hpp"
#include "kds/txn/undo_log.hpp"
#include "sim/instance.hpp"
#include "sim/integrity.hpp"

// TYPE-AB-001-S3, R6: `ALTER COLUMN ... TYPE` through a slot, stopped inside
// the statement (`docs/spec/alter.md` AL12, the order's census §2.8). What a
// mount may find is one of three states and nothing else: the relation as it
// was; the old column whole beside a dropped slot column, partly filled, which
// `PURGE DROPPED COLUMNS` frees; or the new column whole.
//
// The statement's records are made durable by its tail's commit, so a sync
// that fails there leaves all of them in the log's unsynced run, and a power
// cut at any byte of the run is a crash between any two of them: every row of
// the writing pass, the placing, and the two catalog rows of the tail.

namespace kds::sim {
namespace {

bool IsErr(const std::string& reply) { return reply.rfind("ERR", 0) == 0; }

constexpr int kRows = 60;
constexpr const char* kAlter = "ALTER TABLE t ALTER COLUMN a TYPE varchar(16)";
constexpr const char* kRead = "SELECT id, a FROM t ORDER BY id";

// Every third value's text is 16 digits, one past what a 16-byte cell holds
// inline, so a cut also lands between a spill and the cell that names it.
std::string ValueOf(int id) {
    return id % 3 == 0 ? std::to_string(1'000'000'000'000'000 + id) : std::to_string(-id);
}

void Fill(SimInstance& db, const std::string& organization) {
    ASSERT_FALSE(IsErr(db.Execute("CREATE TABLE t (id int64 PRIMARY KEY, a int64, b int32, "
                                  "pad char(200)) SPARE 1 " +
                                  organization)));
    for (int id = 1; id <= kRows; ++id) {
        const std::string insert = "INSERT INTO t VALUES (" + std::to_string(id) + ", " +
                                   ValueOf(id) + ", " + std::to_string(id) + ", 'p')";
        ASSERT_FALSE(IsErr(db.Execute(insert)));
    }
    // A delete-marked row, whose cell is converted with the rest.
    ASSERT_EQ(db.Execute("DELETE FROM t WHERE id = 7"), "DELETED 1");
    ASSERT_FALSE(IsErr(db.Execute("SYNC")));
}

std::string Expected() {
    std::string out = "id,a";
    for (int id = 1; id <= kRows; ++id) {
        if (id != 7) out += "\\n" + std::to_string(id) + "," + ValueOf(id);
    }
    return out;
}

enum class Found { kAsItWas, kSlotTaken, kConverted, kNeither };

// What the mount left, and that the relation can be converted from it.
Found Judge(SimInstance& db) {
    const IntegrityReport report = CheckInstance(db.store(), db.page_device(), db.catalog(),
                                                 db.superblock().next_trx_id());
    EXPECT_TRUE(report.ok()) << report.Summary();
    EXPECT_EQ(db.Execute(kRead), Expected());
    // The new column is after `pad`, where its slot is.
    const std::string all = db.Execute("SELECT * FROM t WHERE id = 1");
    const std::string header = all.substr(0, all.find("\\n"));
    if (header == "id,b,pad,a") {
        EXPECT_FALSE(IsErr(db.Execute("INSERT INTO t (id, a, b, pad) VALUES (100, 'text', 1, 'p')")));
        EXPECT_TRUE(IsErr(db.Execute("INSERT INTO t (id, a, b, pad) VALUES (101, NULL, 1, 'p')")));
        return Found::kConverted;
    }
    if (header != "id,a,b,pad") {
        ADD_FAILURE() << "neither column whole: " << all;
        return Found::kNeither;
    }
    const std::string again = db.Execute(kAlter);
    const bool taken = IsErr(again);
    if (taken) {
        EXPECT_NE(again.find("PURGE DROPPED COLUMNS"), std::string::npos) << again;
        const std::string purged = db.Execute("PURGE DROPPED COLUMNS FROM t");
        EXPECT_FALSE(IsErr(purged)) << purged;
        const std::string converted = db.Execute(kAlter);
        EXPECT_FALSE(IsErr(converted)) << converted;
    }
    EXPECT_EQ(db.Execute(kRead), Expected());
    return taken ? Found::kSlotTaken : Found::kAsItWas;
}

class ConvertColumnCrashTest : public ::testing::TestWithParam<const char*> {
protected:
    // An instance stopped at the statement's `nth` log sync, or null where the
    // statement syncs fewer times and so answered.
    std::unique_ptr<SimInstance> StoppedAtSync(std::uint64_t nth) {
        auto created = SimInstance::Create();
        EXPECT_TRUE(created.ok()) << created.status().message();
        if (!created.ok()) return nullptr;
        Fill(*created.value(), GetParam());
        if (HasFatalFailure()) return nullptr;
        created.value()->log_device().FailNextSync(Status::IoError("injected: the log's sync"),
                                                   nth - 1);
        reply_ = created.value()->Execute(kAlter);
        if (!IsErr(reply_)) return nullptr;
        return std::move(created.value());
    }
    std::string reply_;
};

TEST_P(ConvertColumnCrashTest, EveryCutOfTheStatementsLogLeavesOneColumnWhole) {
    int seen[3] = {0, 0, 0};
    std::uint64_t stops = 0;
    for (std::uint64_t nth = 1;; ++nth) {
        std::unique_ptr<SimInstance> db = StoppedAtSync(nth);
        ASSERT_FALSE(HasFatalFailure());
        if (db == nullptr) break;
        ++stops;
        // The commit's outcome is not known, so the reply claims nothing of
        // the column.
        EXPECT_NE(reply_.find("UNKNOWN_OUTCOME"), std::string::npos) << reply_;
        EXPECT_EQ(reply_.find("keeps its type"), std::string::npos) << reply_;
        const std::uint64_t run = db->UnsyncedLogBytes();
        ASSERT_GT(run, 0u);

        // Close together over the placing and the tail, whose records are
        // small, and some rows apart between them.
        std::vector<std::uint64_t> cuts;
        for (std::uint64_t at = 0; at < run;) {
            cuts.push_back(at);
            at += at < 1000 || at + 1600 > run ? 72 : 900;
        }
        cuts.push_back(run);
        int last = 0;
        for (const std::uint64_t cut : cuts) {
            SCOPED_TRACE("sync " + std::to_string(nth) + ", cut at " + std::to_string(cut) +
                         " of " + std::to_string(run));
            if (db == nullptr) db = StoppedAtSync(nth);
            ASSERT_NE(db, nullptr);
            ASSERT_EQ(db->UnsyncedLogBytes(), run) << "the statement is not the same run twice";
            db->CrashWithLogPrefix(cut);
            const Status rebooted = db->Reboot();
            ASSERT_TRUE(rebooted.ok()) << rebooted.message();
            const Found found = Judge(*db);
            ASSERT_FALSE(HasFailure());
            const int state = static_cast<int>(found);
            EXPECT_GE(state, last) << "a longer log undid the statement's step";
            last = state;
            ++seen[state];
            db.reset();
        }
    }
    EXPECT_GT(stops, 0u) << "the statement answered with no sync";
    EXPECT_GT(seen[static_cast<int>(Found::kAsItWas)], 0);
    EXPECT_GT(seen[static_cast<int>(Found::kSlotTaken)], 0);
    EXPECT_GT(seen[static_cast<int>(Found::kConverted)], 0);
}

INSTANTIATE_TEST_SUITE_P(BothOrganizations, ConvertColumnCrashTest,
                         ::testing::Values("BTREE", "HEAP"));

}  // namespace
}  // namespace kds::sim

// ---- A page that does not read, at every fetch of the statement ------------

namespace kds::server {
namespace {

bool IsErr(const std::string& reply) { return reply.rfind("ERR", 0) == 0; }

// `t`'s declared columns are on `sys.columns`' first page and the one a
// conversion places is on its last, so the tail's two rows are two pages.
enum class FailedPage { kLeaf, kColumnsFirst, kColumnsLast };

class ConvertColumnFailedFetchTest : public ::testing::TestWithParam<FailedPage> {
protected:
    void SetUp() override {
        auto boot = bootstrap::BootstrapDatabase(store_, 1000);
        ASSERT_TRUE(boot.ok()) << boot.status().message();
        boot_.emplace(std::move(boot.value()));
        ids_.emplace(boot_->superblock);
        undo_.emplace(store_, /*wal=*/nullptr);
        mgr_.emplace(*ids_, *undo_, store_, /*wal=*/nullptr);
        dispatcher_.emplace(boot_->superblock, boot_->catalog, store_, /*log=*/nullptr,
                            /*clock=*/nullptr, /*wal=*/nullptr, wal::DurabilityClass::kGroup,
                            exec::Budget(), /*recorder=*/nullptr, /*replay_enabled=*/false,
                            /*access_statistics=*/true, /*cabins=*/nullptr, &*mgr_);
        Ok("CREATE TABLE t (id int64 PRIMARY KEY, a int32, b int32) SPARE 1");
        Ok("INSERT INTO t VALUES (1, 11, 1), (2, 12, 2), (3, 13, 3)");
        const std::size_t pages = ColumnPages().size();
        for (int i = 0; ColumnPages().size() == pages; ++i) {
            ASSERT_LT(i, 100);
            Ok("CREATE TABLE f" + std::to_string(i) + " (id int64, c int64, d int64, e int64)");
        }
        auto oid = boot_->catalog.ResolveRelation("public", "t", 0);
        ASSERT_TRUE(oid.ok()) << oid.status().message();
        oid_ = oid.value();
        auto access = boot_->catalog.InitTableAccess(oid_);
        ASSERT_TRUE(access.ok()) << access.status().message();
        leaf_ = access.value()->desc_page_id;
    }

    std::string Run(const std::string& sql) { return dispatcher_->Dispatch(sql).response; }
    void Ok(const std::string& sql) {
        const std::string out = Run(sql);
        ASSERT_FALSE(IsErr(out)) << sql << " -> " << out;
    }

    std::vector<PageId> ColumnPages() {
        std::vector<PageId> pages;
        for (PageId id = catalog::kCatalogPageColumns; id != kInvalidPageId;) {
            pages.push_back(id);
            auto page = inner_.GetForRead(id);
            EXPECT_TRUE(page.ok()) << page.status().message();
            if (!page.ok()) break;
            id = heap::PageView(page.value().bytes()).next_page_id();
        }
        return pages;
    }

    // The positions `sys.columns` now shows live under the name `a`, read as
    // another core's cold memo reads them.
    std::string LiveNow() {
        catalog::Catalog cold(inner_);
        auto schema = cold.BuildSchemaFromColumns(oid_);
        EXPECT_TRUE(schema.ok()) << schema.status().message();
        std::string live;
        if (!schema.ok()) return live;
        for (const catalog::SysColumnRow& c : schema.value().columns) {
            if (c.visible() && catalog::NameView(c.name) == "a") live += std::to_string(c.pos);
        }
        return live;
    }

    storage::InMemoryPageStore inner_{kFirstUserPageId};
    testing_race::ActOnFetchStore store_{inner_};
    std::optional<bootstrap::BootstrapResult> boot_;
    std::optional<txn::TrxIdSequence> ids_;
    std::optional<txn::UndoLog> undo_;
    std::optional<txn::TransactionManager> mgr_;
    std::optional<CommandDispatcher> dispatcher_;
    catalog::Oid oid_ = 0;
    PageId leaf_ = kInvalidPageId;
};

// Whichever read fails, the statement is refused, the refusal does not blame
// the value, and the old column is whole and convertible. **What another core's
// schema scan meets between the failure and the statement's end is the old
// column or none, never both and never the new one's bytes** (AL12): a
// rollback puts the tail's two rows back one at a time.
TEST_P(ConvertColumnFailedFetchTest, AStorageFailureAnywhereLeavesTheOldColumn) {
    const std::vector<PageId> columns = ColumnPages();
    ASSERT_GE(columns.size(), 2u);
    const PageId page = GetParam() == FailedPage::kLeaf           ? leaf_
                        : GetParam() == FailedPage::kColumnsFirst ? columns.front()
                                                                  : columns.back();
    std::set<std::string> between;
    int past_placing = 0;
    for (int nth = 1;; ++nth) {
        SCOPED_TRACE("fetch " + std::to_string(nth));
        store_.FailFetch(page, nth);
        // At every later fetch of the root, the compensations' among them.
        std::function<void()> look = [&] {
            if (store_.refused()) between.insert(LiveNow());
            store_.OnFetch(columns.front(), 1, look);
        };
        store_.OnFetch(columns.front(), 1, look);
        const std::string reply = Run("ALTER TABLE t ALTER COLUMN a TYPE decimal(10,2)");
        const bool failed = store_.refused();
        store_.OnFetch(kInvalidPageId, 0, {});
        store_.FailFetch(kInvalidPageId, 1);
        if (!failed) {
            ASSERT_FALSE(IsErr(reply)) << reply;
            break;
        }
        ASSERT_TRUE(IsErr(reply)) << reply;
        // Its own words, or a retry: a read that fails once while the way is
        // chosen, before any hold, is met by a judgement that disagrees.
        EXPECT_TRUE(reply.find("injected") != std::string::npos ||
                    reply.find("TXN_CONFLICT retryable=1") != std::string::npos)
            << reply;
        EXPECT_EQ(reply.find("does not convert"), std::string::npos) << reply;
        ASSERT_EQ(Run("SELECT id, a, b FROM t ORDER BY id"),
                  "id,a,b\\n1,11,1\\n2,12,2\\n3,13,3");
        if (reply.find("PURGE DROPPED COLUMNS") != std::string::npos) {
            ++past_placing;
            Ok("PURGE DROPPED COLUMNS FROM t");
            ASSERT_FALSE(HasFatalFailure());
        }
    }
    EXPECT_EQ(Run("SELECT a FROM t ORDER BY id"), "a\\n11.00\\n12.00\\n13.00");
    EXPECT_GT(past_placing, 0);
    if (GetParam() != FailedPage::kLeaf) {
        EXPECT_FALSE(between.empty()) << "no schema scan met a failure";
    }
    for (const std::string& live : between) {
        EXPECT_TRUE(live.empty() || live == "1") << "positions live under one name: " << live;
    }
}

INSTANTIATE_TEST_SUITE_P(EachPage, ConvertColumnFailedFetchTest,
                         ::testing::Values(FailedPage::kLeaf, FailedPage::kColumnsFirst,
                                           FailedPage::kColumnsLast));

}  // namespace
}  // namespace kds::server
