// **A crash above the persisted transaction-id ceiling reissues no logged
// id** (`txn/trx_id.hpp`, "What a crash reissues"), on a file-backed two-core
// rig mounted through production's mount.
//
// A carve raises the ceiling in memory only, so a crash image can hold page 0
// with a ceiling far below ids its log and its data pages name. What keeps
// those ids from a second transaction is the mount, which raises the ceiling
// above every id the log names before a sequence is built. Each cell first
// asserts the image is that image - page 0 behind the issued ids - or it
// would pass on a build that persisted the ceiling.

#include "file_rig_crash.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "kds/base/current_core.hpp"
#include "kds/server/expeditor.hpp"
#include "kds/server/superblock.hpp"
#include "kds/storage/page_store_checkpoint_target.hpp"
#include "kds/wal/checkpointer.hpp"

namespace kds::server {
namespace {

using crash_rig::Mount;
using crash_rig::Ok;
using crash_rig::OpenFileRig;
using crash_rig::StartsWith;
using crash_rig::TempDir;

// The ceiling the crash image's page 0 records.
std::uint64_t CeilingIn(const std::filesystem::path& image) {
    std::array<std::byte, kPageSize> page{};
    std::ifstream in(image / "kds.db", std::ios::binary);
    in.read(reinterpret_cast<char*>(page.data()), static_cast<std::streamsize>(page.size()));
    EXPECT_TRUE(in.good()) << "the crash image's page 0 could not be read";
    auto decoded = SuperBlock::Decode(page);
    EXPECT_TRUE(decoded.ok()) << decoded.status().message();
    return decoded.ok() ? decoded.value().next_trx_id() : 0;
}

// Both cores write past several windows, the image is taken with the log
// flushed, and `flush_pages` decides whether the rows' pages - stamped with
// ids above the image's ceiling - are in the data file too.
void CrashAboveTheCeiling(bool flush_pages) {
    TempDir image;
    std::uint64_t highest = 0;
    {
        auto rig = OpenFileRig();
        ASSERT_NE(rig, nullptr);
        {
            CurrentCoreGuard as(0);
            CommandDispatcher& d0 = rig->core(0).dispatcher();
            Ok(d0, "CREATE TABLE t (id int64, v int64) BTREE");
            Ok(d0, "INSERT INTO t VALUES (1, 10)");
        }
        for (const std::uint32_t core : {0u, 1u, 0u, 1u}) {
            CurrentCoreGuard as(core);
            // A fresh window each turn: the ids climb by blocks, as a busy
            // instance's do, without a block's worth of statements.
            ASSERT_TRUE(rig->core(core).trx_ids().BurnWindow().ok());
            CommandDispatcher& d = rig->core(core).dispatcher();
            Ok(d, "UPDATE t SET v = v + 1 WHERE id = 1");
            highest = std::max(highest, rig->core(core).trx_ids().peek() - 1);
        }
        {
            // A loser at the crash, above every committed id.
            CurrentCoreGuard as(1);
            ASSERT_TRUE(rig->core(1).trx_ids().BurnWindow().ok());
            CommandDispatcher& d1 = rig->core(1).dispatcher();
            Session loser;
            ASSERT_FALSE(StartsWith(d1.Dispatch("BEGIN", &loser).response, "ERR"));
            ASSERT_FALSE(
                StartsWith(d1.Dispatch("INSERT INTO t VALUES (2, 20)", &loser).response, "ERR"));
            highest = std::max(highest, rig->core(1).trx_ids().peek() - 1);
            if (flush_pages) {
                CurrentCoreGuard owner(0);  // core 0's manager is the one a cell drives
                ASSERT_TRUE(rig->wal().SyncAll().ok());
                std::vector<PageId> dirty = rig->store().DirtyPageIds();
                std::erase(dirty, kSuperBlockPageId);
                ASSERT_TRUE(rig->store().FlushPages(dirty).ok());
            }
            ASSERT_TRUE(rig->Snapshot(image.path).ok());
            (void)d1.Dispatch("ROLLBACK", &loser);
        }
    }
    ASSERT_LE(CeilingIn(image.path), highest)
        << "the image's page 0 already covers the issued ids, so the cell tests nothing";

    auto db = Mount(image.path);
    ASSERT_TRUE(db.ok()) << db.status().message();
    EXPECT_GT(db.value()->recovery().next_trx_id, highest);

    CurrentCoreGuard as(0);
    CommandDispatcher& d = db.value()->dispatcher();
    const std::string read = d.Dispatch("SELECT id, v FROM t").response;
    EXPECT_NE(read.find("14"), std::string::npos) << read;
    EXPECT_EQ(read.find("20"), std::string::npos) << "the loser's row is visible: " << read;
    EXPECT_TRUE(StartsWith(d.Dispatch("UPDATE t SET v = v + 1 WHERE id = 1").response, "UPDATED"));
    EXPECT_NE(d.Dispatch("SELECT v FROM t WHERE id = 1").response.find("15"), std::string::npos);
    // The mount made the raised ceiling durable before it served.
    EXPECT_GT(CeilingIn(image.path), highest);
}

TEST(TrxIdCeilingCrashRigTest, AMountRaisesAnUnpersistedCeilingAboveEveryLoggedId) {
    CrashAboveTheCeiling(/*flush_pages=*/false);
}

TEST(TrxIdCeilingCrashRigTest, AMountRaisesItAboveTheIdsItsDataPagesCarry) {
    CrashAboveTheCeiling(/*flush_pages=*/true);
}

// **An anchor's ceiling and its redo start are one cut.** A checkpoint
// between the ids moves the scan's start past the first of them, so the mount
// learns those from page 0 and the rest from the log.
TEST(TrxIdCeilingCrashRigTest, AnAnchorCoversTheIdsItsRedoStartPassed) {
    TempDir image;
    std::uint64_t below = 0;
    std::uint64_t highest = 0;
    {
        TwoCoreRig::Options options;
        options.file_backed = true;
        options.fold_anchor = true;
        auto opened = TwoCoreRig::Open(options);
        ASSERT_TRUE(opened.ok()) << opened.status().message();
        std::unique_ptr<TwoCoreRig> rig = std::move(opened.value());
        CurrentCoreGuard as(1);
        CommandDispatcher& d1 = rig->core(1).dispatcher();
        Ok(d1, "CREATE TABLE t (id int64, v int64) BTREE");
        Ok(d1, "INSERT INTO t VALUES (1, 10)");
        ASSERT_TRUE(rig->core(1).trx_ids().BurnWindow().ok());
        Ok(d1, "UPDATE t SET v = v + 1 WHERE id = 1");
        below = rig->core(1).trx_ids().peek() - 1;
        {
            CurrentCoreGuard as0(0);
            ASSERT_TRUE(rig->core(0).Checkpoint().ok());
        }
        ASSERT_TRUE(rig->core(1).Checkpoint().ok());
        ASSERT_TRUE(rig->store().Sync().ok());
        ASSERT_TRUE(rig->core(1).trx_ids().BurnWindow().ok());
        Ok(d1, "UPDATE t SET v = v + 1 WHERE id = 1");
        highest = rig->core(1).trx_ids().peek() - 1;
        ASSERT_TRUE(rig->Snapshot(image.path).ok());
    }
    const std::uint64_t persisted = CeilingIn(image.path);
    EXPECT_GT(persisted, below) << "an anchor's page 0 does not cover the ids before it";
    ASSERT_LE(persisted, highest);
    auto db = Mount(image.path);
    ASSERT_TRUE(db.ok()) << db.status().message();
    EXPECT_GT(db.value()->recovery().next_trx_id, highest);
    CurrentCoreGuard as(0);
    EXPECT_NE(db.value()->dispatcher().Dispatch("SELECT v FROM t WHERE id = 1").response.find("12"),
              std::string::npos);
}

}  // namespace
}  // namespace kds::server
