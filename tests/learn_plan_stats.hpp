#pragma once

#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "kds/catalog/catalog.hpp"
#include "kds/exec/column_gather.hpp"
#include "kds/server/command_dispatcher.hpp"
#include "kds/stats/plan_stats.hpp"
#include "kds/storage/page_store.hpp"

// The join planner's statistics learned from a query set (CC-S3), for the
// contract suites' learned-statistics cells: each statement run once, then
// two steward steps - the first seeds the priors the runs wanted and folds
// their counts, the second publishes what is left. A cell that learned
// nothing, or whose plans read nothing, would repeat the cold path and
// prove nothing of the planner that ships, so both are asserted.

namespace kds::testing_plan {

inline void LearnPlanStats(server::CommandDispatcher& dispatcher, stats::PlanStats& plan_stats,
                           catalog::Catalog& catalog, storage::PageStore& store,
                           const std::vector<std::string>& sqls) {
    dispatcher.set_plan_stats(&plan_stats);
    for (const std::string& sql : sqls) dispatcher.Dispatch(sql);
    for (std::uint64_t second : {1u, 2u}) {
        EXPECT_TRUE(plan_stats.StewardStep(catalog, store, second * 1'000'000'000).ok());
    }
    ASSERT_GT(plan_stats.generation(), 0u) << "nothing was learned";
    std::size_t informed = 0;
    for (const std::string& sql : sqls) {
        const std::string plan = dispatcher.Dispatch("ANALYZE " + sql).response;
        if (plan.find("planned order=") != std::string::npos &&
            plan.find(" gen=0 ") == std::string::npos) {
            ++informed;
        }
    }
    EXPECT_GT(informed, 0u) << "no plan read the learned statistics";
}

// `join_order = fixed` over a query set (CX-S0), for the contract suites'
// captured-plan cells: the statistics learned as above, then each statement
// run once more under `fixed`, which captures every searched shape - its
// relations' priors are published by then. A cell whose statements then ran
// no captured order would prove nothing of the default configuration, so
// that is asserted: a shape is held, and a later compile says it ran one.
inline void CapturePlans(server::CommandDispatcher& dispatcher, stats::PlanStats& plan_stats,
                         catalog::Catalog& catalog, storage::PageStore& store,
                         const std::vector<std::string>& sqls) {
    LearnPlanStats(dispatcher, plan_stats, catalog, store, sqls);
    dispatcher.set_join_order(exec::JoinOrder::kFixed);
    for (const std::string& sql : sqls) dispatcher.Dispatch(sql);
    ASSERT_GT(dispatcher.captured_plans().shapes(), 0u) << "no shape was captured";
    std::size_t captured = 0;
    for (const std::string& sql : sqls) {
        const std::string plan = dispatcher.Dispatch("ANALYZE " + sql).response;
        if (plan.find("planned order=captured") != std::string::npos) ++captured;
    }
    EXPECT_GT(captured, 0u) << "no statement ran a captured order";
}

// ---- Column statistics (PLAN-AE-002-S3, H4 `[quiet-wrong]`) ------------------
//
// What the published statistics of every column of every user relation say, for
// the contract suites' differential. `kGathered` is a stale one too once its
// caller has written more. The last two are false on purpose, in the two
// directions a price can be wrong in: every row NULL, and one value everywhere.
enum class ColumnModel { kGathered, kPartial, kAllNull, kOneValue };
inline constexpr ColumnModel kColumnModels[] = {ColumnModel::kGathered, ColumnModel::kPartial,
                                                ColumnModel::kAllNull, ColumnModel::kOneValue};

// One gather of `columns`, run to its end with no tick.
inline std::vector<stats::ColumnStatistic> GatherNow(catalog::Catalog& catalog,
                                                     storage::PageStore& store,
                                                     catalog::Oid relation) {
    auto access = catalog.InitTableAccess(relation);
    EXPECT_TRUE(access.ok()) << access.status().message();
    std::vector<stats::ColumnKey> keys;
    for (const catalog::SysColumnRow& c : access.value()->schema.columns) {
        if (!c.dropped() && !c.hidden()) keys.push_back({c.oid, c.generation});
    }
    exec::ColumnGather gather(relation, keys);
    while (!gather.done()) {
        const Status s = gather.reads_pages() ? gather.StepPages(store, *access.value())
                                              : gather.StepFold();
        EXPECT_TRUE(s.ok()) << s.message();
        if (!s.ok()) return {};
    }
    return gather.TakeResults();
}

// Publishes `model` for the planner of `dispatcher`, with each relation's rows
// and no posterior: a measured join would outrank every share.
inline void PublishColumns(server::CommandDispatcher& dispatcher, stats::PlanStats& plan_stats,
                           catalog::Catalog& catalog, storage::PageStore& store,
                           ColumnModel model) {
    stats::ColumnStatistics& columns = dispatcher.column_statistics();
    dispatcher.set_plan_stats(&plan_stats);
    plan_stats.set_columns(&columns);
    std::vector<std::pair<catalog::Oid, std::int16_t>> priors;
    auto tables = catalog.ListTables();
    ASSERT_TRUE(tables.ok());
    for (const catalog::SysObjectRow& table : tables.value()) {
        if (table.oid < catalog::kUserOidStart) continue;
        std::size_t at = 0;
        for (stats::ColumnStatistic& s : GatherNow(catalog, store, table.oid)) {
            if (at == 0) priors.emplace_back(table.oid, stats::BandOf(std::max(s.rows, 1.0)));
            const bool odd = at++ % 2 != 0;
            switch (model) {
                case ColumnModel::kGathered: break;
                case ColumnModel::kPartial:  // half the columns, and half a list
                    if (!odd) continue;
                    s.common.resize(s.common.size() / 2);
                    break;
                case ColumnModel::kAllNull:
                    s.nulls = s.rows_read;
                    s.common.clear();
                    s.bounds.clear();
                    s.distinct = 1e15;
                    break;
                case ColumnModel::kOneValue:
                    s.nulls = 0;
                    s.common.resize(std::min<std::size_t>(s.common.size(), 1));
                    for (auto& c : s.common) c.rows = s.rows_read;
                    s.bounds.clear();
                    s.distinct = 1;
                    break;
            }
            ASSERT_TRUE(columns.Store(table.oid, std::move(s), false, true, false).ok());
        }
    }
    plan_stats.SeedPriors(priors);
}

// Whether a statistic priced anything of `sqls`, for a cell that would else
// repeat the plans of no statistic.
inline std::size_t PricedByAStatistic(server::CommandDispatcher& dispatcher,
                                      const std::vector<std::string>& sqls) {
    std::size_t priced = 0;
    for (const std::string& sql : sqls) {
        const std::string plan = dispatcher.Dispatch("ANALYZE " + sql).response;
        priced += plan.find(" src=") != std::string::npos &&
                  plan.find("stat") != std::string::npos;
    }
    return priced;
}

}  // namespace kds::testing_plan
