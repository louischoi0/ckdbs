#include <array>
#include <atomic>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include <gtest/gtest.h>

#include "kds/base/current_core.hpp"
#include "kds/base/status.hpp"
#include "kds/catalog/catalog.hpp"
#include "kds/catalog/well_known.hpp"
#include "kds/exec/assertion_catalog.hpp"
#include "kds/storage/device_page_store.hpp"
#include "kds/storage/in_memory_page_store.hpp"
#include "kds/storage/memory_page_device.hpp"

#include "act_on_fetch_store.hpp"
#include "armed_race.hpp"

// **One name, one row** (AT-S17, the AT-close order's Q2: the held page).
//
// Every name-creating catalog write checked that the name was free and then
// wrote it as two latch holds. That was one act while every DDL ran on core
// 0 and the reactor ran it to completion; AT-S5 made a DDL run where its
// session is, so two cores could both find a name free and both write it -
// two rows claiming one name, and resolution answering whichever it met
// first. `docs/inflight/bugs/two-cores-can-create-one-name-twice.md` (at
// `4d1e970`; deleted by this stage) found it by reading; these cells reproduce it and pin the close.
//
// Driven on two catalogs over one armed store, one per thread and each
// thread its own core, because the window is between two latch holds and
// the dispatcher around a catalog is one thread's. The rendezvous is placed
// where each cell says - for `CREATE TABLE` between the dispatcher's
// lookup and the catalog's write, which is the bug entry's own reproduction.
//
// **Every cell ran red on the unfixed tree** (`4d1e970`), and each names the
// mutant it was run against.

namespace kds::catalog {
namespace {

using testing_race::ArmedStore;
using testing_race::Rendezvous;

inline constexpr int kThreads = 2;
inline constexpr int kRounds = 40;

Schema TupleKeyAnd(std::initializer_list<const char*> names) {
    Schema schema;
    SysColumnRow tuple_key{};
    tuple_key.pos = 0;
    SetName(tuple_key.name, "id");
    tuple_key.type_val = kTypeValInt64;
    tuple_key.len = 8;
    tuple_key.notnull = true;
    schema.columns.push_back(tuple_key);
    for (const char* name : names) {
        SysColumnRow col{};
        col.pos = static_cast<std::uint32_t>(schema.columns.size());
        SetName(col.name, name);
        col.type_val = kTypeValInt64;
        col.len = 8;
        col.notnull = true;
        schema.columns.push_back(col);
    }
    return schema;
}

// Two catalogs over one store, wired to the instance's words as every
// core's is (`CoreRuntime::Open`): a private oid counter per catalog would
// hand both creates one oid, which is AT-S5b's trap and not this one.
struct TwoCatalogs {
    std::unique_ptr<storage::MemoryPageDevice> device;
    std::unique_ptr<storage::DevicePageStore> store;
    InstanceWords words;
    std::array<std::unique_ptr<Catalog>, kThreads> cores;

    TwoCatalogs() {
        // Past the fixed catalog roots (4-16), as `kFirstUserPageId` is.
        store = ArmedStore(device, /*first_new_page_id=*/128);
        for (auto& c : cores) {
            c = std::make_unique<Catalog>(*store);
            c->SetInstanceWords(&words);
        }
        const Status booted = cores[0]->Bootstrap();
        EXPECT_TRUE(booted.ok()) << booted.message();
    }

    // A catalog that has cached nothing, so what it answers is the pages.
    std::unique_ptr<Catalog> Fresh() const { return std::make_unique<Catalog>(*store); }

    Catalog& operator[](int core) { return *cores[static_cast<std::size_t>(core)]; }
};

// Runs `step(core, round)` on two threads, each acting as its own core, and
// returns every call's status by `[core][round]`.
template <typename Step>
std::array<std::vector<Status>, kThreads> OnTwoCores(Step step) {
    std::array<std::vector<Status>, kThreads> out;
    for (auto& v : out) v.assign(kRounds, Status::OK());
    std::vector<std::thread> threads;
    for (int core = 0; core < kThreads; ++core) {
        threads.emplace_back([&, core] {
            CurrentCoreGuard as(static_cast<std::uint32_t>(core));
            for (int round = 0; round < kRounds; ++round) {
                out[static_cast<std::size_t>(core)][static_cast<std::size_t>(round)] =
                    step(core, round);
            }
        });
    }
    for (std::thread& t : threads) t.join();
    return out;
}

// Exactly one of the two calls in every round took the name, and the other
// was refused `AlreadyExists` - never a second success, never another code.
void ExpectOneWinnerPerRound(const std::array<std::vector<Status>, kThreads>& out) {
    for (int round = 0; round < kRounds; ++round) {
        const Status& a = out[0][static_cast<std::size_t>(round)];
        const Status& b = out[1][static_cast<std::size_t>(round)];
        EXPECT_NE(a.ok(), b.ok()) << "round " << round << ": core 0 '" << a.message()
                                  << "', core 1 '" << b.message() << "'";
        const Status& loser = a.ok() ? b : a;
        if (!loser.ok()) {
            EXPECT_EQ(loser.code(), StatusCode::kAlreadyExists)
                << "round " << round << ": " << loser.message();
        }
    }
}

std::string Name(const char* stem, int round) { return stem + std::to_string(round); }

TEST(CatalogNameRaceTest, TwoCoresCreatingOneTableNameLeaveOneRow) {
    // The bug entry's reproduction: both sessions look the name up - the
    // dispatcher's duplicate check - and only then do both write. Before
    // AT-S17 both writes landed, every round.
    //
    // **Mutations**: drop the binding check under `CreateTable`'s hold,
    // keeping the unheld early one; keep it and drop the hold. Each killed
    // 20 in 20 (and 10 in 10 against the stage's first, wider hold).
    TwoCatalogs cats;
    Rendezvous gate(kThreads);
    const Schema schema = TupleKeyAnd({"v"});
    auto out = OnTwoCores([&](int core, int round) {
        const std::string name = Name("t", round);
        gate.Wait();
        const auto seen = cats[core].FindTableOidByName(::kds::catalog::kNamespacePublic, name);
        gate.Wait();  // both have looked; neither has written
        if (seen.ok()) return Status::AlreadyExists("seen before the write");
        return cats[core].CreateTable(kNamespacePublic, name, schema)
            .status();
    });
    ExpectOneWinnerPerRound(out);

    auto tables = cats.Fresh()->ListTables();
    ASSERT_TRUE(tables.ok()) << tables.status().message();
    for (int round = 0; round < kRounds; ++round) {
        int rows = 0;
        for (const SysObjectRow& row : tables.value()) {
            rows += NameView(row.name) == Name("t", round) ? 1 : 0;
        }
        EXPECT_EQ(rows, 1) << "sys.objects holds " << rows << " rows named " << Name("t", round);
    }
}

TEST(CatalogNameRaceTest, TwoCoresCreatingOneNamespaceLeaveOneRow) {
    // `CreateNamespace` checks inside the call, so the rendezvous is at its
    // door: both enter together and both scans run before either insert.
    //
    // **Mutation**: drop the hold in `CreateNamespace` - killed 10 in 10.
    TwoCatalogs cats;
    Rendezvous gate(kThreads);
    auto out = OnTwoCores([&](int core, int round) {
        gate.Wait();
        return cats[core].CreateNamespace(Name("ns", round)).status();
    });
    ExpectOneWinnerPerRound(out);

    auto spaces = cats.Fresh()->ListNamespaces();
    ASSERT_TRUE(spaces.ok()) << spaces.status().message();
    for (int round = 0; round < kRounds; ++round) {
        int rows = 0;
        for (const SysObjectRow& row : spaces.value()) {
            rows += NameView(row.name) == Name("ns", round) ? 1 : 0;
        }
        EXPECT_EQ(rows, 1) << rows << " namespace rows named " << Name("ns", round);
    }
}

TEST(CatalogNameRaceTest, TwoCoresRenamingTwoTablesOntoOneNameLeaveOneRow) {
    // `ALTER TABLE ... RENAME TO`, two relations renamed onto one name from
    // two cores.
    //
    // **Mutation**: drop the hold in `RenameTable` - killed 10 in 10.
    TwoCatalogs cats;
    const Schema schema = TupleKeyAnd({"v"});
    std::array<std::vector<Oid>, kThreads> rels;
    for (int core = 0; core < kThreads; ++core) {
        for (int round = 0; round < kRounds; ++round) {
            auto oid = cats[0].CreateTable(kNamespacePublic,
                                           Name(core == 0 ? "a" : "b", round), schema);
            ASSERT_TRUE(oid.ok()) << oid.status().message();
            rels[static_cast<std::size_t>(core)].push_back(oid.value());
        }
    }
    Rendezvous gate(kThreads);
    auto out = OnTwoCores([&](int core, int round) {
        gate.Wait();
        return cats[core].RenameTable(
            rels[static_cast<std::size_t>(core)][static_cast<std::size_t>(round)],
            Name("x", round));
    });
    ExpectOneWinnerPerRound(out);

    auto tables = cats.Fresh()->ListTables();
    ASSERT_TRUE(tables.ok()) << tables.status().message();
    for (int round = 0; round < kRounds; ++round) {
        int rows = 0;
        for (const SysObjectRow& row : tables.value()) {
            rows += NameView(row.name) == Name("x", round) ? 1 : 0;
        }
        EXPECT_EQ(rows, 1) << rows << " relations named " << Name("x", round);
    }
}

TEST(CatalogNameRaceTest, TwoCoresRenamingTwoColumnsOntoOneNameLeaveOneColumn) {
    // `RENAME COLUMN`: a sibling collision within one relation, driven on
    // the catalog directly - below `HandleAlter`'s relation `X` (`alter.md`
    // AL4a), so the root-page hold is all that orders the two. Two columns
    // of one name are one relation whose second column resolution can never
    // reach.
    //
    // **Mutation**: drop the hold in `RenameColumn` - killed 10 in 10.
    TwoCatalogs cats;
    std::vector<Oid> rels;
    for (int round = 0; round < kRounds; ++round) {
        auto oid = cats[0].CreateTable(kNamespacePublic, Name("c", round), TupleKeyAnd({"a", "b"}));
        ASSERT_TRUE(oid.ok()) << oid.status().message();
        rels.push_back(oid.value());
    }
    Rendezvous gate(kThreads);
    auto out = OnTwoCores([&](int core, int round) {
        gate.Wait();
        return cats[core].RenameColumn(rels[static_cast<std::size_t>(round)],
                                       core == 0 ? "a" : "b", "x");
    });
    ExpectOneWinnerPerRound(out);

    auto fresh = cats.Fresh();
    for (int round = 0; round < kRounds; ++round) {
        auto access = fresh->InitTableAccess(rels[static_cast<std::size_t>(round)]);
        ASSERT_TRUE(access.ok()) << access.status().message();
        int named = 0;
        for (const SysColumnRow& col : access.value()->schema.columns) {
            named += NameView(col.name) == "x" ? 1 : 0;
        }
        EXPECT_EQ(named, 1) << Name("c", round) << " has " << named << " columns named x";
    }
}

TEST(CatalogNameRaceTest, TwoCoresCreatingOneIndexNameOnTwoRelationsLeaveOneRow) {
    // Index names are instance-wide (`LookupIndexByName` scans every row) and
    // `CREATE INDEX`'s relation `X` covers only its own relation, so two
    // indexes of one name on two relations were two holds apart.
    //
    // The oid is pre-issued, as `PrepareIndexDef` issues it on the DDL
    // path: an index `CreateIndex` issues itself takes `sys.tables`' latch
    // between the two checks, which staggers the threads and narrows the
    // window this cell is about (measured: the mutant below survived 1 run
    // in 10 that way).
    //
    // **Mutation**: drop the hold in `CreateIndex` - killed 20 in 20.
    TwoCatalogs cats;
    std::array<std::vector<Oid>, kThreads> rels;
    for (int core = 0; core < kThreads; ++core) {
        for (int round = 0; round < kRounds; ++round) {
            auto oid = cats[0].CreateTable(kNamespacePublic,
                                           Name(core == 0 ? "p" : "q", round),
                                           TupleKeyAnd({"v"}));
            ASSERT_TRUE(oid.ok()) << oid.status().message();
            rels[static_cast<std::size_t>(core)].push_back(oid.value());
        }
    }
    Rendezvous gate(kThreads);
    auto out = OnTwoCores([&](int core, int round) {
        Catalog::IndexDef def;
        def.table_oid = rels[static_cast<std::size_t>(core)][static_cast<std::size_t>(round)];
        def.name = Name("ix", round);
        def.root_page_id = 1000;  // never read: no entry is written or probed
        def.key_width = 9;
        def.entry_width = 17;
        def.key_cols = {1};
        auto issued = cats[core].AllocateRowId(kSysIndexesTable);
        if (!issued.ok()) return issued.status();
        def.index_oid = issued.value();
        gate.Wait();
        return cats[core].CreateIndex(def).status();
    });
    ExpectOneWinnerPerRound(out);

    auto indexes = cats.Fresh()->ListIndexes();
    ASSERT_TRUE(indexes.ok()) << indexes.status().message();
    for (int round = 0; round < kRounds; ++round) {
        int rows = 0;
        for (const SysIndexRow& row : indexes.value()) {
            rows += NameView(row.name) == Name("ix", round) ? 1 : 0;
        }
        EXPECT_EQ(rows, 1) << rows << " indexes named " << Name("ix", round);
    }
}

TEST(CatalogNameRaceTest, TwoCoresPublishingOneAssertionNameOnTwoRelationsLeaveOneRow) {
    // `CREATE ASSERTION`'s publish, `exec::InsertAssertion`: the same shape
    // one relation over, on `sys.assertions`. The build's relation `X`
    // fences the target's writers, not a second assertion on another
    // relation, and assertion names are instance-wide.
    //
    // **Mutation**: drop the hold in `InsertAssertion` - killed 10 in 10.
    TwoCatalogs cats;
    std::array<std::vector<Oid>, kThreads> rels;
    for (int core = 0; core < kThreads; ++core) {
        for (int round = 0; round < kRounds; ++round) {
            auto oid = cats[0].CreateTable(kNamespacePublic,
                                           Name(core == 0 ? "r" : "s", round),
                                           TupleKeyAnd({"v"}));
            ASSERT_TRUE(oid.ok()) << oid.status().message();
            rels[static_cast<std::size_t>(core)].push_back(oid.value());
        }
    }
    Rendezvous gate(kThreads);
    auto out = OnTwoCores([&](int core, int round) {
        auto id = cats[core].AllocateRowId(kSysAssertionsTable);
        if (!id.ok()) return id.status();
        gate.Wait();
        return exec::InsertAssertion(
            cats[core], *cats.store, /*wal=*/nullptr, id.value(),
            rels[static_cast<std::size_t>(core)][static_cast<std::size_t>(round)],
            Name("cap", round), "CREATE ASSERTION ... (never parsed here)", kInvalidPageId);
    });
    ExpectOneWinnerPerRound(out);

    auto fresh = cats.Fresh();
    auto defs = exec::ListAssertions(*fresh, *cats.store);
    ASSERT_TRUE(defs.ok()) << defs.status().message();
    for (int round = 0; round < kRounds; ++round) {
        int rows = 0;
        for (const exec::AssertionDef& def : defs.value()) {
            rows += def.name == Name("cap", round) ? 1 : 0;
        }
        EXPECT_EQ(rows, 1) << rows << " assertions named " << Name("cap", round);
    }
}

TEST(CatalogNameRaceTest, TwoCoresCreatingACabinOnOneColumnLeaveOneRow) {
    // Not a name but the same shape, found by AT-S17's review: one cabin per
    // (relation, column), checked and inserted two holds apart, and reached
    // by an operator's `CREATE CABIN` racing another's or the controller's.
    //
    // **Mutation**: drop the hold in `CreateCabin` - killed 20 in 20.
    TwoCatalogs cats;
    std::vector<Oid> rels;
    for (int round = 0; round < kRounds; ++round) {
        auto oid = cats[0].CreateTable(kNamespacePublic, Name("k", round), TupleKeyAnd({"v"}));
        ASSERT_TRUE(oid.ok()) << oid.status().message();
        rels.push_back(oid.value());
    }
    Rendezvous gate(kThreads);
    auto out = OnTwoCores([&](int core, int round) {
        gate.Wait();
        return cats[core].CreateCabin(rels[static_cast<std::size_t>(round)], 1).status();
    });
    ExpectOneWinnerPerRound(out);

    auto cabins = cats.Fresh()->ListCabins();
    ASSERT_TRUE(cabins.ok()) << cabins.status().message();
    for (int round = 0; round < kRounds; ++round) {
        int rows = 0;
        for (const SysCabinRow& row : cabins.value()) {
            rows += row.rel_oid == rels[static_cast<std::size_t>(round)] ? 1 : 0;
        }
        EXPECT_EQ(rows, 1) << rows << " cabins on " << Name("k", round) << ".v";
    }
}

// ---- A relation's namespace (AT-S17b, the AT-close order's §7.3) ----------
//
// Not a name but its membership. `DROP NAMESPACE` is RESTRICT, and it asked
// `sys.tables`; `CREATE TABLE ns.t` resolves `ns`, then writes `t`'s
// `sys.objects` row under page 6's hold and its `sys.tables` row after it.
// Nothing held across either pair, so a drop could pass its RESTRICT check
// between a create's resolution and its write, or between its two rows -
// and leave a relation in a dropped namespace
// (`docs/inflight/bugs/drop-namespace-restrict-races-a-create-in-it.md`, at
// `9898b15`; deleted by this stage).

// Every relation's namespace, as the pages hold it, is live.
void ExpectNoRelationInADroppedNamespace(Catalog& fresh) {
    auto spaces = fresh.ListNamespaces();
    ASSERT_TRUE(spaces.ok()) << spaces.status().message();
    auto tables = fresh.ListTables();
    ASSERT_TRUE(tables.ok()) << tables.status().message();
    for (const SysObjectRow& t : tables.value()) {
        if (t.namespace_oid == kNamespacePublic || t.namespace_oid == kNamespaceSys) continue;
        bool live = false;
        for (const SysObjectRow& ns : spaces.value()) live |= ns.oid == t.namespace_oid;
        EXPECT_TRUE(live) << "relation '" << NameView(t.name) << "' is in namespace oid "
                          << t.namespace_oid << ", which is dropped";
    }
}

TEST(CatalogNameRaceTest, ACreateThatResolvedANamespaceAnotherCoreDroppedIsRefused) {
    // The entry's order: core 1 resolves `ns`, core 0's RESTRICT check and
    // retype run, then core 1 writes `t`. Exactly one of the two succeeds -
    // the drop - and the create is refused rather than landing in it.
    //
    // **Mutation**: drop `CreateTable`'s `CheckNamespaceLive` - killed 3/3.
    TwoCatalogs cats;
    std::vector<Oid> spaces;
    for (int round = 0; round < kRounds; ++round) {
        auto ns = cats[0].CreateNamespace(Name("ns", round));
        ASSERT_TRUE(ns.ok()) << ns.status().message();
        spaces.push_back(ns.value());
    }
    Rendezvous gate(kThreads);
    const Schema schema = TupleKeyAnd({"v"});
    auto out = OnTwoCores([&](int core, int round) -> Status {
        const Oid ns = spaces[static_cast<std::size_t>(round)];
        if (core == 0) {
            gate.Wait();  // core 1 has resolved `ns`
            const Status dropped = cats[0].DropNamespace(ns);
            gate.Wait();  // released only after the RESTRICT check and the retype
            return dropped;
        }
        const auto seen = cats[1].FindNamespaceOidByName(Name("ns", round));
        gate.Wait();
        gate.Wait();
        if (!seen.ok()) return seen.status();
        return cats[1].CreateTable(seen.value(), Name("t", round), schema)
            .status();
    });
    for (int round = 0; round < kRounds; ++round) {
        EXPECT_TRUE(out[0][static_cast<std::size_t>(round)].ok())
            << "round " << round << ": the drop, " << out[0][static_cast<std::size_t>(round)].message();
        EXPECT_FALSE(out[1][static_cast<std::size_t>(round)].ok())
            << "round " << round << ": a relation was created in a namespace dropped under it";
    }
    ExpectNoRelationInADroppedNamespace(*cats.Fresh());
}

TEST(CatalogNameRaceTest, ADropBetweenACreatesTwoRowsIsRefused) {
    // The other order of arrival, and the one no rendezvous outside the
    // catalog reaches: the drop runs after `t`'s `sys.objects` row is
    // written and before its `sys.tables` row, which a RESTRICT check of
    // `sys.tables` finds empty. Put there by hand, on the create's first
    // fetch of page 7, over one in-memory store two catalogs share. Red at
    // `9898b15`; the RESTRICT check reading `sys.objects` is what closes it.
    storage::InMemoryPageStore backing(128);
    testing_race::ActOnFetchStore store(backing);
    InstanceWords words;
    std::array<std::unique_ptr<Catalog>, kThreads> cats;
    for (auto& c : cats) {
        c = std::make_unique<Catalog>(store);
        c->SetInstanceWords(&words);
    }
    ASSERT_TRUE(cats[0]->Bootstrap().ok());
    auto ns = cats[0]->CreateNamespace("ledger");
    ASSERT_TRUE(ns.ok()) << ns.status().message();

    Status dropped = Status::OK();
    bool objects_row_written = false;
    store.OnFetch(kCatalogPageTables, /*nth=*/1, [&] {
        auto tables = cats[0]->ListTables();
        ASSERT_TRUE(tables.ok()) << tables.status().message();
        for (const SysObjectRow& t : tables.value()) objects_row_written |= NameView(t.name) == "t";
        dropped = cats[0]->DropNamespace(ns.value());
    });
    const auto created =
        cats[1]->CreateTable(ns.value(), "t", TupleKeyAnd({"v"}));
    ASSERT_TRUE(store.fired()) << "the drop never ran; the cell tested nothing";
    ASSERT_TRUE(objects_row_written)
        << "the drop ran before the create's sys.objects row; this is the other cell's order";
    EXPECT_NE(dropped.ok(), created.ok())
        << "drop '" << dropped.message() << "', create '" << created.status().message() << "'";
    EXPECT_FALSE(dropped.ok()) << "the drop passed RESTRICT with a relation half-written in it";

    Catalog fresh(backing);
    ExpectNoRelationInADroppedNamespace(fresh);
}

TEST(CatalogNameRaceTest, ACreateAndADropOfItsNamespaceAtOneInstantLeaveNoOrphan) {
    // Both at the door, nothing between them but the holds: core 1's
    // create checks the namespace live and writes its row, core 0's drop
    // checks it empty and retypes it - each under page 6's hold, so one
    // happens entirely before the other. Exactly one succeeds.
    //
    // **What this cell does not kill, stated because it was run**
    // (2026-09-28, 10 runs each): dropping `DropNamespace`'s hold, and
    // asking `CreateTable`'s live check before its hold - 0/10 both. Each
    // needs the other call to run whole inside a gap of a few instructions
    // (the drop between its RESTRICT check and its retype; the create
    // between its check and its insert), which two threads merely started
    // together do not reach. **A seam that would reach them exists and is
    // not built** (AT-S17b's review): a store wrapping the armed one that
    // overrides the public `FetchPinned` - not the raw fetch
    // `ActOnFetchStore` hooks, which bypasses the latch - keeps the inner
    // latch, and firing on page 6's second fetch lands between the drop's
    // check and its retype (or, with the create's check hoisted, at its
    // hold) with the other call started from there. Both holds are CT7's
    // shape, argued at their sites.
    TwoCatalogs cats;
    std::vector<Oid> spaces;
    for (int round = 0; round < kRounds; ++round) {
        auto ns = cats[0].CreateNamespace(Name("ns", round));
        ASSERT_TRUE(ns.ok()) << ns.status().message();
        spaces.push_back(ns.value());
    }
    Rendezvous gate(kThreads);
    const Schema schema = TupleKeyAnd({"v"});
    auto out = OnTwoCores([&](int core, int round) -> Status {
        const Oid ns = spaces[static_cast<std::size_t>(round)];
        gate.Wait();
        if (core == 0) return cats[0].DropNamespace(ns);
        return cats[1].CreateTable(ns, Name("t", round), schema).status();
    });
    for (int round = 0; round < kRounds; ++round) {
        const Status& drop = out[0][static_cast<std::size_t>(round)];
        const Status& create = out[1][static_cast<std::size_t>(round)];
        EXPECT_NE(drop.ok(), create.ok()) << "round " << round << ": drop '" << drop.message()
                                          << "', create '" << create.message() << "'";
    }
    ExpectNoRelationInADroppedNamespace(*cats.Fresh());
}

// AUDIT_001 15-3: the refusal of a taken name spells the namespace, a second
// walk of `sys.objects` from its root. Made under the hold of the page the
// name was found on, it asks for the root while holding a later page of the
// chain, against the order every chain writer takes the two in (the root held
// exclusive, then the chain) - a deadlock of two cores. This pins the order,
// on one thread; the deadlock itself needs two.
class ChainOrderStore final : public storage::PageStore {
public:
    StatusOr<std::span<std::byte, kPageSize>> CreateAtUnpinned(PageId id) override {
        return inner_.CreateAtUnpinned(id);
    }
    StatusOr<std::pair<PageId, std::span<std::byte, kPageSize>>> CreateNewUnpinned() override {
        return inner_.CreateNewUnpinned();
    }
    StatusOr<std::span<std::byte, kPageSize>> GetUnpinned(PageId id) override {
        Asked(id);
        return inner_.GetUnpinned(id);
    }
    StatusOr<std::span<std::byte, kPageSize>> GetForReadUnpinned(PageId id) override {
        Asked(id);
        return inner_.GetForReadUnpinned(id);
    }
    void PinFrame(PageId id, storage::PinMode) noexcept override { ++held_[id]; }
    void UnpinFrame(PageId id) noexcept override { --held_[id]; }

    int root_asks() const noexcept { return root_asks_; }
    int root_asks_under_a_later_page() const noexcept { return inverted_; }

private:
    void Asked(PageId id) {
        if (id != kCatalogPageObjects) return;
        ++root_asks_;
        for (const auto& [page, pins] : held_) {
            if (page != kCatalogPageObjects && pins > 0) ++inverted_;
        }
    }

    storage::InMemoryPageStore inner_{/*first_new_page_id=*/128};
    std::map<PageId, int> held_;
    int root_asks_ = 0;
    int inverted_ = 0;
};

TEST(CatalogNameRaceTest, ATakenNameIsSpelledWithNoCatalogPageHeld) {
    ChainOrderStore store;
    Catalog catalog(store);
    ASSERT_TRUE(catalog.Bootstrap().ok());
    auto ns = catalog.CreateNamespace("app");
    ASSERT_TRUE(ns.ok()) << ns.status().message();
    // Past the root page of `sys.objects`.
    std::string last;
    for (int i = 0; i < 200; ++i) {
        last = Name("t", i);
        auto made = catalog.CreateTable(ns.value(), last, TupleKeyAnd({}));
        ASSERT_TRUE(made.ok()) << made.status().message();
    }
    {
        auto root = store.GetForRead(kCatalogPageObjects);
        ASSERT_TRUE(root.ok());
        ASSERT_NE(heap::PageView(root.value().bytes()).next_page_id(), kInvalidPageId)
            << "the premise moved: 200 relations fit the root page";
    }

    const int asked = store.root_asks();
    const int before = store.root_asks_under_a_later_page();
    const auto taken = catalog.CreateTable(ns.value(), last, TupleKeyAnd({}));
    EXPECT_EQ(taken.status().code(), StatusCode::kAlreadyExists) << taken.status().message();
    EXPECT_NE(taken.status().message().find("a relation named 't199' already exists in "
                                            "namespace 'app'"),
              std::string::npos)
        << taken.status().message();
    EXPECT_GT(store.root_asks(), asked);
    EXPECT_EQ(store.root_asks_under_a_later_page(), before);
}

}  // namespace
}  // namespace kds::catalog
