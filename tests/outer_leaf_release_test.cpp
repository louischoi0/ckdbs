#include "file_rig_crash.hpp"

#include <algorithm>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "kds/base/current_core.hpp"
#include "kds/catalog/catalog.hpp"
#include "kds/exec/heap_store.hpp"
#include "kds/storage/page_latch.hpp"

// **The outer row's leaf is given back before its nested work runs**
// (`exec/step_vm.cpp`'s `RowHold`; `docs/spec/parser-v2.md` R1, `rules.md`
// §3's page latch row). Two cores over one armed store, driven from this
// thread: core 0 runs the SELECT, and at each row it emits - which is inside
// the deepest step, under every outer row - core 1 acts.
//
// Pinned for every arm that resolves an outer row: at each emission the
// outer leaf's latch word is free, so a writer of it does not wait for the
// inner work. And for the walks, which read on after: whatever core 1 wrote
// into the leaf meanwhile - rows shifted, divided away, deleted - the answer
// is the one the statement's view holds, no row skipped and none repeated.
//
// The word is read before core 1 writes, and a held one ends the writing: on
// a tree that keeps the hold, the write would wait for this thread for good.

namespace kds::server {
namespace {

using crash_rig::Ids;
using crash_rig::Ok;

// Every tenth id, so a write on core 1 has room on either side of a row.
// Seven rows of a `varchar(1000)` a leaf or so.
constexpr std::uint64_t kStep = 10;
constexpr std::uint64_t kRows = 60;
constexpr std::uint64_t kLast = kStep * kRows;

// `c` of the row `id`: 0 to 4.
constexpr std::uint64_t GroupOf(std::uint64_t id) { return id / kStep % 5; }

std::vector<std::uint64_t> IdsOfGroup(std::uint64_t group) {
    std::vector<std::uint64_t> out;
    for (std::uint64_t id = kStep; id <= kLast; id += kStep) {
        if (GroupOf(id) == group) out.push_back(id);
    }
    return out;
}

std::vector<std::uint64_t> AllIds() {
    std::vector<std::uint64_t> out;
    for (std::uint64_t id = kStep; id <= kLast; id += kStep) out.push_back(id);
    return out;
}

class OuterLeafReleaseTest : public ::testing::Test {
protected:
    void Open(const std::string& placement) {
        auto opened = TwoCoreRig::Open(TwoCoreRig::Options{});
        ASSERT_TRUE(opened.ok()) << opened.status().message();
        rig_ = std::move(opened.value());
        Ok(d(), "SET JOIN_ORDER written");
        Ok(d(), "CREATE TABLE t (id int64 PRIMARY KEY, k int64, c int64, s varchar(1000)) " + placement);
        for (const std::uint64_t id : AllIds()) Ok(d(), InsertOf(id));
        // v matches every row's k; w names two groups of `t.c`.
        Ok(d(), "CREATE TABLE u (id int64, v int64, w int64) BTREE");
        Ok(d(), "INSERT INTO u VALUES (1, 1, 2)");
        Ok(d(), "CREATE TABLE g (id int64, w int64) BTREE");
        Ok(d(), "INSERT INTO g VALUES (1, 2), (2, 3)");
    }

    static std::string InsertOf(std::uint64_t id) {
        return "INSERT INTO t VALUES (" + std::to_string(id) + ", 1, " +
               std::to_string(GroupOf(id)) + ", '" + std::string(20, 'r') + "')";
    }

    CommandDispatcher& d() { return rig_->core(0).dispatcher(); }

    // The latch word of the page that holds `id`, read holding nothing.
    std::uint32_t WordOf(std::uint64_t id) {
        catalog::Catalog& catalog = rig_->core(1).catalog();
        catalog.Revalidate();
        auto oid = catalog.FindTableOidByName(catalog::kNamespacePublic, "t");
        EXPECT_TRUE(oid.ok()) << oid.status().message();
        auto access = catalog.InitTableAccess(oid.value());
        EXPECT_TRUE(access.ok()) << access.status().message();
        PageId page = kInvalidPageId;
        {
            auto at = exec::LocateRow(rig_->store(), *access.value(), id);
            EXPECT_TRUE(at.ok()) << "row " << id << ": " << at.status().message();
            if (!at.ok()) return 0;
            page = at.value().page_id;
        }
        auto word = rig_->store().latch_word_for_test(page);
        EXPECT_TRUE(word.ok()) << word.status().message();
        return word.ok() ? word.value() : 0;
    }

    // Runs `sql`, whose rows are `expected` in that order, with `act` run as
    // core 1 at each row emitted.
    void Check(const std::string& sql, const std::vector<std::uint64_t>& expected,
               const std::function<void(std::uint64_t)>& act = nullptr) {
        std::uint64_t seen = 0;
        int held = 0;
        d().SetSelectRowEmittedForTest([&](std::uint64_t n) {
            seen = n;
            if (n > expected.size()) return Status::OK();
            CurrentCoreGuard as(1);
            const std::uint64_t id = expected[n - 1];
            if (WordOf(id) != 0) {
                ++held;
            } else if (act && held == 0) {
                act(id);
            }
            return Status::OK();
        });
        const std::vector<std::uint64_t> got = Ids(d(), sql);
        d().SetSelectRowEmittedForTest(nullptr);
        EXPECT_EQ(held, 0) << sql << ": rows emitted with their outer leaf latched";
        EXPECT_EQ(got, expected) << sql;
        EXPECT_EQ(seen, expected.size()) << sql << ": a sort stood before the rows";
    }

    void UsesArm(const std::string& sql, const std::string& arm) {
        const std::string plan = d().Dispatch("ANALYZE " + sql).response;
        EXPECT_NE(plan.find(arm), std::string::npos) << arm << " is not in\n" << plan;
    }

    void AsCore1(const std::string& sql) { Ok(rig_->core(1).dispatcher(), sql, &peer_); }

    // Rows placed on both sides of `id`, which shifts its leaf's slots and
    // divides the leaf as they add up, and the next and the last row deleted:
    // none of it is the reader's.
    std::function<void(std::uint64_t)> Crowd() {
        return [this](std::uint64_t id) {
            for (const std::uint64_t near : {id - 4, id - 2, id + 1, id + 3, id + 5}) {
                AsCore1(InsertOf(near));
            }
            if (id % (3 * kStep) == 0 && id < kLast) {
                AsCore1("DELETE FROM t WHERE id = " + std::to_string(id + kStep));
            }
        };
    }

    std::unique_ptr<TwoCoreRig> rig_;
    Session peer_;
};

const std::string kMatches = "EXISTS (SELECT u.id FROM u WHERE u.v = t.k)";

// ---- The walks, which go on in a leaf another core has written -------------

TEST_F(OuterLeafReleaseTest, AJoinsOuterWalkGoesOnWhereItStood) {
    Open("BTREE");
    Check("SELECT t.id FROM t JOIN u ON u.v = t.k", AllIds(), Crowd());
}

TEST_F(OuterLeafReleaseTest, AWalkBesideASubqueryGoesOnWhereItStood) {
    Open("BTREE");
    Check("SELECT t.id FROM t WHERE " + kMatches, AllIds(), Crowd());
}

TEST_F(OuterLeafReleaseTest, ABoundedWalkEndsAtItsBound) {
    Open("BTREE");
    std::vector<std::uint64_t> expected;
    for (std::uint64_t id = 200; id <= 400; id += kStep) expected.push_back(id);
    Check("SELECT t.id FROM t WHERE t.id BETWEEN 195 AND 404 AND " + kMatches, expected, Crowd());
}

TEST_F(OuterLeafReleaseTest, AReverseWalkGoesOnWhereItStood) {
    Open("BTREE");
    std::vector<std::uint64_t> expected = AllIds();
    std::reverse(expected.begin(), expected.end());
    Check("SELECT t.id FROM t WHERE " + kMatches + " ORDER BY t.id DESC LIMIT 1000", expected,
          [this](std::uint64_t id) {
              for (const std::uint64_t near : {id + 4, id + 2, id - 1, id - 3, id - 5}) {
                  AsCore1(InsertOf(near));
              }
              if (id % (3 * kStep) == 0 && id > kStep) {
                  AsCore1("DELETE FROM t WHERE id = " + std::to_string(id - kStep));
              }
          });
}

// One row deep into its leaf, and a whole leaf's worth placed below it at
// once: the divide takes the row and rows already emitted to the right, where
// the walk meets them again and passes them.
TEST_F(OuterLeafReleaseTest, ADivideThatTakesTheRowsEmittedRepeatsNone) {
    Open("BTREE");
    bool done = false;
    Check("SELECT t.id FROM t WHERE " + kMatches, AllIds(), [&](std::uint64_t id) {
        if (id != 5 * kStep || done) return;
        done = true;
        for (std::uint64_t below = 1; below < 5 * kStep; ++below) {
            if (below % kStep != 0) AsCore1(InsertOf(below));
        }
    });
    EXPECT_TRUE(done);
}

TEST_F(OuterLeafReleaseTest, AHeapsWalkGoesOnAtTheNextSlot) {
    Open("HEAP");
    // A heap's pages are in no key order: the order the walk reads them in.
    const std::vector<std::uint64_t> walked = Ids(d(), "SELECT id FROM t");
    ASSERT_EQ(walked.size(), kRows);
    Check("SELECT t.id FROM t WHERE " + kMatches, walked, Crowd());
    // The rows core 1 placed are there for the next statement, one each.
    std::map<std::uint64_t, int> times;
    for (const std::uint64_t id : Ids(d(), "SELECT id FROM t")) ++times[id];
    for (const auto& [id, n] : times) EXPECT_EQ(n, 1) << id;
}

// ---- The arms that resolve one outer row at a time --------------------------

TEST_F(OuterLeafReleaseTest, ARowFoundByItsKeyIsGivenBack) {
    Open("BTREE");
    Check("SELECT t.id FROM t JOIN u ON u.v = t.k WHERE t.id = 50", {50});
    const std::string list = "SELECT t.id FROM t WHERE t.id IN (30, 50, 400) AND " + kMatches;
    Check(list, {30, 50, 400}, Crowd());
}

TEST_F(OuterLeafReleaseTest, ARowFoundByAnIndexIsGivenBack) {
    Open("BTREE");
    Ok(d(), "CREATE INDEX ix ON t (c)");
    const std::string probe = "SELECT t.id FROM t WHERE t.c = 2 AND " + kMatches;
    UsesArm(probe, "IndexProbe");
    Check(probe, IdsOfGroup(2));
    // The ordered walk of the index.
    std::vector<std::uint64_t> by_group;
    for (std::uint64_t group = 1; group <= 3; ++group) {
        for (const std::uint64_t id : IdsOfGroup(group)) by_group.push_back(id);
    }
    Check("SELECT t.id FROM t WHERE t.c BETWEEN 1 AND 3 AND " + kMatches +
              " ORDER BY t.c LIMIT 1000",
          by_group);
}

TEST_F(OuterLeafReleaseTest, ARowServedFromACabinIsGivenBack) {
    Open("BTREE");
    Ok(d(), "CREATE CABIN ON t(c)");
    const std::string sql = "SELECT t.id FROM t WHERE t.c = 3 AND " + kMatches;
    Check(sql, IdsOfGroup(3));  // the walk that records the value
    UsesArm(sql, "entries=");
    Check(sql, IdsOfGroup(3));  // served
}

TEST_F(OuterLeafReleaseTest, ARowServedFromAStatementsBuildIsGivenBack) {
    Open("BTREE");
    const std::string sql =
        "SELECT t.id FROM g JOIN t ON t.c = g.w JOIN u ON u.v = t.k";
    UsesArm(sql, "build_probes=");
    std::vector<std::uint64_t> expected = IdsOfGroup(2);
    for (const std::uint64_t id : IdsOfGroup(3)) expected.push_back(id);
    Check(sql, expected);
}

}  // namespace
}  // namespace kds::server
