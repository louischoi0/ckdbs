#include "kds/exec/step_compiler.hpp"

#include <optional>
#include <string>
#include <variant>

#include <gtest/gtest.h>

#include "kds/bootstrap/bootstrap.hpp"
#include "kds/exec/chain_frame.hpp"
#include "kds/parser/parser.hpp"
#include "kds/server/superblock.hpp"
#include "kds/storage/in_memory_page_store.hpp"
#include "kds/storage/keystone.hpp"

// V14 - the step compiler (docs/inflight/in-progress/parser-v2-workplan.md).
//
// Two properties carry this task, and neither is about any single chain:
//
//   purity      same statement plus same catalog gives the same chain,
//               bit for bit. The blueprint parser's acceptance criterion
//               (phase V-6) is that it emits *identical* chains, which is
//               a checkable statement only if identical means something.
//
//   the kind    a step is Lookup/Probe iff its equality binds the tuple key. That
//               single line is simultaneously the executor's probe
//               strategy and Waystone's replayable/not-replayable
//               boundary - one decision with two consumers, so getting it
//               wrong is not a slow query, it is a trail that may be
//               trusted where it must not be.

namespace kds::exec {
namespace {

class StepCompileTest : public ::testing::Test {
protected:
    void SetUp() override {
        auto boot = bootstrap::BootstrapDatabase(store_, 1000);
        ASSERT_TRUE(boot.ok());
        boot_.emplace(std::move(boot.value()));

        // acct(id, name, tier) and trade(id, acct_id, sym). `id` is the
        // tuple key of each by invariant 11 - the first column always is.
        Create("CREATE TABLE acct (id int64, name varchar, tier varchar)");
        Create("CREATE TABLE trade (id int64, acct_id int64, sym varchar)");
    }

    // Builds the schema the way HandleCreateTableSql does - through
    // ResolveTypeByName against sys.types - so these tables are the same
    // shape a real CREATE TABLE produces.
    void Create(const std::string& sql) {
        auto parsed = parser::Parse(sql);
        ASSERT_TRUE(parsed.ok()) << parsed.status().message();
        const auto& ct = std::get<parser::CreateTableStmt>(parsed.value());

        catalog::Schema schema;
        std::uint32_t pos = 0;
        for (const auto& col : ct.columns) {
            auto type_row = boot_->catalog.ResolveTypeByName(col.type_name);
            ASSERT_TRUE(type_row.ok()) << type_row.status().message();
            catalog::SysColumnRow row{};
            row.pos = pos++;
            catalog::SetName(row.name, col.name);
            row.type_val = type_row.value().type_val;
            row.len = type_row.value().len;
            row.notnull = true;
            schema.columns.push_back(row);
        }
        auto created = boot_->catalog.CreateTable(catalog::kNamespacePublic, ct.table_name, schema);
        ASSERT_TRUE(created.ok()) << created.status().message();
    }

    StatusOr<StepChain> CompileSql(const std::string& sql) {
        auto parsed = parser::Parse(sql);
        if (!parsed.ok()) return parsed.status();
        return Compile(boot_->catalog, std::get<parser::SelectStmt>(parsed.value()));
    }

    StepChain MustCompile(const std::string& sql) {
        auto chain = CompileSql(sql);
        EXPECT_TRUE(chain.ok()) << sql << ": " << chain.status().message();
        if (!chain.ok()) return StepChain{};
        return chain.value();
    }

    storage::InMemoryPageStore store_{server::kFirstUserPageId};
    std::optional<bootstrap::BootstrapResult> boot_;
};

// ---- Access kinds: the line that is also Waystone's trust boundary -------

TEST_F(StepCompileTest, TupleKeyEqualityAgainstALiteralCompilesToLookup) {
    const StepChain chain = MustCompile("SELECT * FROM acct WHERE id = 7");
    ASSERT_EQ(chain.steps.size(), 1u);
    EXPECT_EQ(chain.steps[0].kind, AccessKind::kLookup);
    ASSERT_TRUE(chain.steps[0].key.has_value());
    EXPECT_EQ(chain.steps[0].key->kind, OperandKind::kLiteral);
    EXPECT_EQ(chain.steps[0].key->literal.int_val, 7);
    EXPECT_TRUE(IsTrailReplayable(chain.steps[0]));
}

TEST_F(StepCompileTest, EqualityOnANonTupleKeyColumnIsAFilterScanHoweverSelective) {
    // `name` may be unique in practice; it is not the tuple key, and only the tuple key
    // can be addressed by a descent (invariant 11).
    //
    // It is a **kFilterScan** rather than a bare kScan - a walk that exists
    // to evaluate a filter, which `SHOW ACCESS` reports apart from a
    // scan. That is a statistics distinction and nothing more:
    // the step still walks the whole relation, and the assertion that
    // matters is the last one. A filter scan is a *search*, and a search is
    // never trail-replayable, so promoting it would be a correctness bug in
    // Waystone rather than a missed optimization.
    const StepChain chain = MustCompile("SELECT * FROM acct WHERE name = 'alice'");
    ASSERT_EQ(chain.steps.size(), 1u);
    EXPECT_EQ(chain.steps[0].kind, AccessKind::kFilterScan);
    EXPECT_FALSE(chain.steps[0].key.has_value());
    EXPECT_FALSE(IsTrailReplayable(chain.steps[0]));

    // And the column it was classified for is recorded, which is what the
    // access statistics key on.
    ASSERT_EQ(chain.steps[0].access_columns.size(), 1u);
    EXPECT_NE(chain.steps[0].access_columns[0], 0) << "the tuple key is not a filter column";
}

TEST_F(StepCompileTest, ABareSelectIsAPlainScanWithNoAccessColumns) {
    // The other half of the split: nothing steered this walk, so it is a
    // kScan and its access shape is empty.
    const StepChain chain = MustCompile("SELECT * FROM acct");
    ASSERT_EQ(chain.steps.size(), 1u);
    EXPECT_EQ(chain.steps[0].kind, AccessKind::kScan);
    EXPECT_TRUE(chain.steps[0].access_columns.empty());
}

TEST_F(StepCompileTest, BetweenOnTheTupleKeyCompilesToARangeWithItsBoundsKept) {
    const StepChain chain = MustCompile("SELECT * FROM acct WHERE id BETWEEN 10 AND 20");
    ASSERT_EQ(chain.steps.size(), 1u);
    EXPECT_EQ(chain.steps[0].kind, AccessKind::kRange);
    ASSERT_TRUE(chain.steps[0].range.has_value());
    EXPECT_EQ(chain.steps[0].range->low, 10u);
    EXPECT_EQ(chain.steps[0].range->high, 20u);

    // **The bounds are also still conjuncts.** The range is a hint on top
    // of the residual, never a replacement for it - which is what keeps
    // "downgrading any step to a plain scan cannot change the result"
    // true, and that property is what invariant 9's fall-through rests on.
    EXPECT_EQ(chain.steps[0].residual.size(), 2u);
    EXPECT_FALSE(IsTrailReplayable(chain.steps[0])) << "a range is a search";

    // Spelling it out by hand is the same statement, so it gets the same
    // range. An optimizer that rewarded phrasing would be a worse one.
    const StepChain spelled = MustCompile("SELECT * FROM acct WHERE id >= 10 AND id <= 20");
    EXPECT_EQ(spelled.steps[0].kind, AccessKind::kRange);
    ASSERT_TRUE(spelled.steps[0].range.has_value());
    EXPECT_EQ(spelled.steps[0].range->low, 10u);
    EXPECT_EQ(spelled.steps[0].range->high, 20u);
}

TEST_F(StepCompileTest, StrictBoundsOnTheTupleKeyCompileToTheInclusiveRange) {
    // `id >= a AND id < b` is the half-open window a client writes most;
    // it walked the whole relation while only `>=` and `<=` were read.
    const StepChain half_open = MustCompile("SELECT * FROM acct WHERE id >= 10 AND id < 20");
    ASSERT_EQ(half_open.steps[0].kind, AccessKind::kRange);
    EXPECT_EQ(half_open.steps[0].range->low, 10u);
    EXPECT_EQ(half_open.steps[0].range->high, 19u);
    EXPECT_EQ(half_open.steps[0].residual.size(), 2u) << "the bounds stay conjuncts";

    const StepChain open = MustCompile("SELECT * FROM acct WHERE id > 10 AND id < 20");
    ASSERT_EQ(open.steps[0].kind, AccessKind::kRange);
    EXPECT_EQ(open.steps[0].range->low, 11u);
    EXPECT_EQ(open.steps[0].range->high, 19u);

    // A literal on the left is mirrored by the parser, and the tightest
    // bound of each end wins whichever form wrote it.
    const StepChain mixed =
        MustCompile("SELECT * FROM acct WHERE 10 < id AND id >= 12 AND id <= 30 AND id < 25");
    ASSERT_EQ(mixed.steps[0].kind, AccessKind::kRange);
    EXPECT_EQ(mixed.steps[0].range->low, 12u);
    EXPECT_EQ(mixed.steps[0].range->high, 24u);

    // Ruling (a): a strict range takes only a bare walk, so a filter scan
    // stays one and keeps its access columns.
    const StepChain filtered =
        MustCompile("SELECT * FROM acct WHERE id >= 10 AND id < 20 AND name = 'x'");
    EXPECT_EQ(filtered.steps[0].kind, AccessKind::kFilterScan);
    EXPECT_FALSE(filtered.steps[0].range.has_value());
}

TEST_F(StepCompileTest, AStrictBoundThatAdmitsNoKeyIsNotARangeAndOneEndAloneIsAnOpenOne) {
    // `id < 0` holds for no key, and `> 10 AND < 11` inverts once made
    // inclusive: both stay scans whose residual answers empty.
    EXPECT_FALSE(MustCompile("SELECT * FROM acct WHERE id >= 0 AND id < 0").steps[0].range);
    EXPECT_FALSE(MustCompile("SELECT * FROM acct WHERE id > 10 AND id < 11").steps[0].range);
    // One end alone is a range to the key space's end, at the last rank
    // (EB-S1, `index.md` IX9): a subset of the walk's leaves.
    const auto above = MustCompile("SELECT * FROM acct WHERE id > 10").steps[0];
    ASSERT_TRUE(above.range.has_value());
    EXPECT_EQ(above.range->low, 11u);
    EXPECT_EQ(above.range->high, ::kds::kMaxKeystoneId);
    const auto below = MustCompile("SELECT * FROM acct WHERE id < 10").steps[0];
    ASSERT_TRUE(below.range.has_value());
    EXPECT_EQ(below.range->low, 1u);
    EXPECT_EQ(below.range->high, 9u);
    // A bound above the key space holds for no key and stays a scan.
    EXPECT_FALSE(MustCompile("SELECT * FROM acct WHERE id > 4503599627370495").steps[0].range);
}

TEST_F(StepCompileTest, BetweenOnANonTupleKeyColumnIsNotARange) {
    // There is no structure to exploit: the relation is ordered by tuple key, so
    // a range over any other column is a search that has to look at every
    // row. Calling it a Range would be a promise the storage cannot keep.
    const StepChain chain = MustCompile("SELECT * FROM acct WHERE tier BETWEEN 'a' AND 'z'");
    ASSERT_EQ(chain.steps.size(), 1u);
    EXPECT_NE(chain.steps[0].kind, AccessKind::kRange);
    EXPECT_FALSE(chain.steps[0].range.has_value());
    EXPECT_EQ(chain.steps[0].residual.size(), 2u);
}

TEST_F(StepCompileTest, AnInvertedRangeStaysAPlainScan) {
    // `BETWEEN 20 AND 10` matches nothing and is legal to write. The
    // residual already returns the correct empty answer, so there is
    // nothing for a range walk to do but special-case it.
    const StepChain chain = MustCompile("SELECT * FROM acct WHERE id BETWEEN 20 AND 10");
    ASSERT_EQ(chain.steps.size(), 1u);
    EXPECT_FALSE(chain.steps[0].range.has_value());
}

TEST_F(StepCompileTest, AContradictionChangesNoStepAndMarksTheChain) {
    // PLAN-AC-001-R6: the steps are the pattern's, the emptiness the bind's.
    const std::string sql = "SELECT * FROM acct WHERE id BETWEEN 20 AND 10";
    const StepChain chain = MustCompile(sql);
    ASSERT_TRUE(chain.empty.has_value());
    EXPECT_EQ(chain.empty->first, sql.find("20"));
    EXPECT_EQ(chain.empty->second, sql.find("10"));
    EXPECT_FALSE(chain.reads_nothing);
    EXPECT_EQ(chain.steps[0].kind, AccessKind::kScan);
    const StepChain keyed = MustCompile("SELECT * FROM acct WHERE id = 1 AND id = 2");
    EXPECT_TRUE(keyed.empty.has_value());
    EXPECT_EQ(keyed.steps[0].kind, AccessKind::kLookup);
    EXPECT_FALSE(MustCompile("SELECT * FROM acct WHERE id = 1 AND id = 1").empty.has_value());
}

TEST_F(StepCompileTest, AJoinOntoATupleKeyCompilesToProbe) {
    // The shape the whole execution model is built for: the second step
    // descends to exactly one row per outer row.
    const StepChain chain =
        MustCompile("SELECT acct.name, trade.sym FROM trade JOIN acct ON trade.acct_id = acct.id");
    ASSERT_EQ(chain.steps.size(), 2u);
    EXPECT_EQ(chain.steps[0].kind, AccessKind::kScan) << "the driving relation has no key";
    EXPECT_EQ(chain.steps[1].kind, AccessKind::kProbe);

    ASSERT_TRUE(chain.steps[1].key.has_value());
    EXPECT_EQ(chain.steps[1].key->kind, OperandKind::kColumn);
    // The key comes from step 0 - an earlier step, which is what makes it
    // available when the descent happens.
    EXPECT_EQ(chain.steps[1].key->column.rel_slot, 0);
    EXPECT_EQ(chain.steps[1].key->column.up, 0);
}

TEST_F(StepCompileTest, AJoinOnANonTupleKeyColumnCompilesToScan) {
    // Same statement shape, different column: `acct.name` is not a tuple key, so
    // the second relation must be walked. The workplan names this pair
    // explicitly because the two must not be conflated.
    const StepChain chain =
        MustCompile("SELECT acct.id, trade.id FROM trade JOIN acct ON trade.sym = acct.name");
    ASSERT_EQ(chain.steps.size(), 2u);
    EXPECT_EQ(chain.steps[1].kind, AccessKind::kScan);
    EXPECT_FALSE(chain.steps[1].key.has_value());
}

TEST_F(StepCompileTest, AProbeKeyMustComeFromAnEarlierStepNotALaterOne) {
    // Written the other way round: `acct` is the driving relation and the
    // ON binds acct.id, which is step 0's own tuple key against step 1's column.
    // Step 0 cannot probe on a value step 1 has not produced yet, so it
    // stays a scan - and step 1 is a scan too, since trade.acct_id is not
    // trade's tuple key.
    const StepChain chain =
        MustCompile("SELECT acct.name, trade.sym FROM acct JOIN trade ON acct.id = trade.acct_id");
    ASSERT_EQ(chain.steps.size(), 2u);
    EXPECT_EQ(chain.steps[0].kind, AccessKind::kScan);
    EXPECT_EQ(chain.steps[1].kind, AccessKind::kScan);
}

TEST_F(StepCompileTest, ANegativeLiteralTupleKeyIsAScanRatherThanAProbeIntoAHugeKey) {
    // Ids are zero-extended unsigned values (invariant 7), so `id = -1` can
    // never hold. Compiling it to a lookup would cast the literal to an
    // enormous unsigned key; as a scan with the residual intact it
    // returns the correct empty answer.
    const StepChain chain = MustCompile("SELECT * FROM acct WHERE id = -1");
    EXPECT_EQ(chain.steps[0].kind, AccessKind::kScan);
    ASSERT_EQ(chain.steps[0].residual.size(), 1u);
    EXPECT_EQ(chain.steps[0].residual[0].rhs.literal.int_val, -1);
}

TEST_F(StepCompileTest, AWhereClauseDoesNotDowngradeALookupToAScan) {
    // A chain step only locates a candidate and evaluates the rest on the
    // located row, so a conjunct beside the key leaves it a lookup.
    const StepChain chain = MustCompile("SELECT * FROM acct WHERE id = 7 AND tier = 'gold'");
    ASSERT_EQ(chain.steps.size(), 1u);
    EXPECT_EQ(chain.steps[0].kind, AccessKind::kLookup)
        << "a second predicate must not degrade the step to a full scan";
    EXPECT_EQ(chain.steps[0].residual.size(), 2u);
}

// ---- The residual list ----------------------------------------------------

TEST_F(StepCompileTest, TheKeyIsAlsoKeptAsAResidualSoAProbeAndAScanAgree) {
    // The property this repetition buys: the residual list alone fully
    // expresses the statement's predicate, so downgrading any Lookup or
    // Probe to a Scan cannot change the result. That is what makes a
    // Waystone miss safe to fall through (invariant 9) - the fallback
    // walk filters on exactly the same list.
    const StepChain chain = MustCompile("SELECT * FROM acct WHERE id = 7");
    ASSERT_EQ(chain.steps[0].residual.size(), 1u);
    EXPECT_EQ(chain.steps[0].residual[0].lhs.col_pos, 0);
    EXPECT_EQ(chain.steps[0].residual[0].op, parser::CompareOp::kEq);
    EXPECT_EQ(chain.steps[0].residual[0].rhs.literal.int_val, 7);
}

TEST_F(StepCompileTest, EachConjunctLandsOnTheStepThatMakesItEvaluable) {
    const StepChain chain = MustCompile(
        "SELECT acct.name, trade.sym FROM trade JOIN acct ON trade.acct_id = acct.id "
        "WHERE trade.sym = 'AAPL' AND acct.tier = 'gold'");
    ASSERT_EQ(chain.steps.size(), 2u);

    // trade.sym is readable at step 0, so filtering there stops rows from
    // reaching the probe at all. acct.tier needs step 1's row.
    ASSERT_EQ(chain.steps[0].residual.size(), 1u);
    EXPECT_EQ(chain.steps[0].residual[0].lhs.rel_slot, 0);

    // Step 1 carries the join equality plus its own conjunct.
    ASSERT_EQ(chain.steps[1].residual.size(), 2u);

    // The invariant that actually matters, for every step: a predicate
    // may not reference a relation the chain has not reached yet. Note
    // this is NOT "both sides live on step i" - the join equality on step
    // 1 has its left side on relation 0, which is exactly why it becomes
    // evaluable only once relation 1 is bound.
    for (std::size_t i = 0; i < chain.steps.size(); ++i) {
        for (const StepPredicate& pred : chain.steps[i].residual) {
            EXPECT_LE(pred.lhs.rel_slot, i) << "step " << i << " reads a later relation";
            if (pred.rhs.kind == OperandKind::kColumn) {
                EXPECT_LE(pred.rhs.column.rel_slot, i) << "step " << i << " reads a later relation";
            }
        }
    }
}

TEST_F(StepCompileTest, AJoinPredicateIsAConjunctLikeAnyOther) {
    // ON and WHERE become one flat list: to the executor they are the
    // same thing, a condition the row must satisfy. Only an outer join
    // would make them differ, and outer joins are Unsupported.
    const StepChain chain =
        MustCompile("SELECT acct.id, trade.id FROM trade JOIN acct ON trade.sym = acct.name");
    ASSERT_EQ(chain.steps[1].residual.size(), 1u);
    EXPECT_EQ(chain.steps[1].residual[0].rhs.kind, OperandKind::kColumn);
}

// ---- Equality propagation (docs/spec/parser-v2.md §5) --------------------------

TEST_F(StepCompileTest, ALiteralOnTheJoinKeyPropagatesToTheOtherSide) {
    // `acct.id = 7` plus `trade.acct_id = acct.id` implies
    // `trade.acct_id = 7`, and the derived conjunct lands on step 0 - the
    // step that can be keyed on it. bench/results-scenario3-library.md §9
    // is the measured shape this exists for.
    const StepChain chain = MustCompile(
        "SELECT trade.sym FROM trade JOIN acct ON trade.acct_id = acct.id "
        "WHERE acct.id = 7");
    ASSERT_EQ(chain.steps.size(), 2u);

    // Step 0 gained the derived equality. No index exists in this fixture,
    // so the kind is the filter scan the conjunct names; an index on
    // trade(acct_id) is what would key on it (index_compile_test.cpp).
    ASSERT_EQ(chain.steps[0].residual.size(), 1u);
    EXPECT_EQ(chain.steps[0].residual[0].lhs.col_pos, 1);
    EXPECT_EQ(chain.steps[0].residual[0].op, parser::CompareOp::kEq);
    EXPECT_EQ(chain.steps[0].residual[0].rhs.kind, OperandKind::kLiteral);
    EXPECT_EQ(chain.steps[0].residual[0].rhs.literal.int_val, 7);
    EXPECT_EQ(chain.steps[0].kind, AccessKind::kFilterScan);

    // Step 1 is untouched: the probe the written conjuncts chose, and both
    // written conjuncts still in its residual - a derived conjunct may
    // upgrade a step, never displace what was written.
    EXPECT_EQ(chain.steps[1].kind, AccessKind::kProbe);
    EXPECT_EQ(chain.steps[1].residual.size(), 2u);
}

TEST_F(StepCompileTest, PropagationOntoTheTupleKeyMakesTheStepALookup) {
    // The restriction written against the non-tuple-key side: the implied
    // `acct.id = 7` turns step 0 from the scan
    // AProbeKeyMustComeFromAnEarlierStepNotALaterOne pins into a lookup.
    const StepChain chain = MustCompile(
        "SELECT acct.name FROM acct JOIN trade ON acct.id = trade.acct_id "
        "WHERE trade.acct_id = 7");
    ASSERT_EQ(chain.steps.size(), 2u);
    EXPECT_EQ(chain.steps[0].kind, AccessKind::kLookup);
    ASSERT_TRUE(chain.steps[0].key.has_value());
    EXPECT_EQ(chain.steps[0].key->kind, OperandKind::kLiteral);
    EXPECT_EQ(chain.steps[0].key->literal.int_val, 7);
}

TEST_F(StepCompileTest, PropagationCrossesAChainOfJoinKeys) {
    // The class is transitive: one literal on a key three relations share
    // reaches all three, not just the written one's neighbour.
    const StepChain chain = MustCompile(
        "SELECT a.sym FROM trade AS a JOIN trade AS b ON a.acct_id = b.acct_id "
        "JOIN trade AS c ON b.acct_id = c.acct_id WHERE c.acct_id = 5");
    ASSERT_EQ(chain.steps.size(), 3u);
    ASSERT_EQ(chain.steps[0].residual.size(), 1u);
    EXPECT_EQ(chain.steps[0].residual[0].rhs.literal.int_val, 5);
    // Step 1 carries its ON conjunct plus the derived equality.
    ASSERT_EQ(chain.steps[1].residual.size(), 2u);
    EXPECT_EQ(chain.steps[1].residual[1].rhs.kind, OperandKind::kLiteral);
}

TEST_F(StepCompileTest, PropagationRequiresAnIdenticalTypeDescriptor) {
    // The literal was coerced against the column it was written on, and it
    // is copied bytes-for-bytes - so an int64-to-int32 join key does not
    // propagate, it keeps today's plan.
    Create("CREATE TABLE narrow (id int64, small int32)");
    const StepChain chain = MustCompile(
        "SELECT trade.sym FROM trade JOIN narrow ON trade.acct_id = narrow.small "
        "WHERE narrow.small = 7");
    ASSERT_EQ(chain.steps.size(), 2u);
    EXPECT_EQ(chain.steps[0].residual.size(), 0u);
    EXPECT_EQ(chain.steps[0].kind, AccessKind::kScan);
}

TEST_F(StepCompileTest, AWrittenConjunctIsNeverDerivedAgain) {
    // Both forms written by hand: nothing to add, and no duplicate residual
    // to evaluate per row.
    const StepChain chain = MustCompile(
        "SELECT trade.sym FROM trade JOIN acct ON trade.acct_id = acct.id "
        "WHERE acct.id = 7 AND trade.acct_id = 7");
    ASSERT_EQ(chain.steps.size(), 2u);
    EXPECT_EQ(chain.steps[0].residual.size(), 1u);
    EXPECT_EQ(chain.steps[1].residual.size(), 2u);
}

TEST_F(StepCompileTest, AColumnWithItsOwnWrittenLiteralDerivesNothing) {
    // `acct.id = 7 AND trade.acct_id = 8` is a contradiction, and both
    // columns already carry a written equality-to-literal - so propagation
    // appends nothing. A second literal on a column is plan-inert (a keyed
    // candidate already exists there) and result-inert (the written
    // conjuncts fully express the predicate, contradiction included), and
    // deriving it anyway is the unbounded blowup §5's one-per-column cap
    // exists to stop. The statement still answers empty, by its residual.
    const StepChain chain = MustCompile(
        "SELECT trade.sym FROM trade JOIN acct ON trade.acct_id = acct.id "
        "WHERE acct.id = 7 AND trade.acct_id = 8");
    ASSERT_EQ(chain.steps.size(), 2u);
    EXPECT_EQ(chain.steps[0].residual.size(), 1u);
    EXPECT_EQ(chain.steps[1].residual.size(), 2u);
}

TEST_F(StepCompileTest, ADerivedEqualityPromotesAWrittenRangeToALookup) {
    // §5 "plans may only be strengthened": the written conjuncts give
    // step 0 a kRange; the derived `acct.id = 5` gives it a kLookup - a
    // strictly stronger trust class for the same rows - and both written
    // bounds stay in the residual, so the located row is still checked
    // against them.
    const StepChain chain = MustCompile(
        "SELECT acct.name FROM acct JOIN trade ON acct.id = trade.acct_id "
        "WHERE acct.id BETWEEN 1 AND 10 AND trade.acct_id = 5");
    ASSERT_EQ(chain.steps.size(), 2u);
    EXPECT_EQ(chain.steps[0].kind, AccessKind::kLookup);
    EXPECT_FALSE(chain.steps[0].range.has_value());
    // The two written bounds plus the derived equality, marked as such.
    ASSERT_EQ(chain.steps[0].residual.size(), 3u);
    EXPECT_TRUE(chain.steps[0].residual[2].derived);
}

// ---- Range bounds through a join key (CB-S1) ------------------------------

TEST_F(StepCompileTest, ARangeOnTheJoinKeyBoundsTheOtherSide) {
    // `acct.id BETWEEN 1 AND 16` with `trade.acct_id = acct.id` implies both
    // bounds on `trade.acct_id`: appended to step 1, marked derived, after
    // the written ON conjunct.
    const StepChain chain = MustCompile(
        "SELECT trade.sym FROM acct JOIN trade ON trade.acct_id = acct.id "
        "WHERE acct.id BETWEEN 1 AND 16");
    ASSERT_EQ(chain.steps.size(), 2u);
    EXPECT_EQ(chain.steps[0].kind, AccessKind::kRange);
    const std::vector<StepPredicate>& r = chain.steps[1].residual;
    ASSERT_EQ(r.size(), 3u);
    EXPECT_FALSE(r[0].derived);
    for (std::size_t i : {1u, 2u}) {
        EXPECT_TRUE(r[i].derived);
        EXPECT_EQ(r[i].lhs.col_pos, 1);
        EXPECT_EQ(r[i].rhs.kind, OperandKind::kLiteral);
    }
    EXPECT_EQ(r[1].op, parser::CompareOp::kGte);
    EXPECT_EQ(r[1].rhs.literal.int_val, 1);
    EXPECT_EQ(r[2].op, parser::CompareOp::kLte);
    EXPECT_EQ(r[2].rhs.literal.int_val, 16);
}

TEST_F(StepCompileTest, ADerivedRangeOntoTheTupleKeyMakesTheStepARange) {
    // The bound written on the non-key side keys the tuple key side.
    const StepChain chain = MustCompile(
        "SELECT acct.name FROM acct JOIN trade ON acct.id = trade.acct_id "
        "WHERE trade.acct_id >= 3 AND trade.acct_id < 9");
    ASSERT_EQ(chain.steps.size(), 2u);
    EXPECT_EQ(chain.steps[0].kind, AccessKind::kRange);
    ASSERT_TRUE(chain.steps[0].range.has_value());
    EXPECT_EQ(chain.steps[0].range->low, 3u);
    EXPECT_EQ(chain.steps[0].range->high, 8u);  // the strict end, inclusive
}

TEST_F(StepCompileTest, AWrittenBoundOrAnEqualityLiteralBlocksTheDerivedRange) {
    // A member's own written bound in a direction keeps that direction
    // underived; the other direction still crosses.
    {
        const StepChain chain = MustCompile(
            "SELECT trade.sym FROM acct JOIN trade ON trade.acct_id = acct.id "
            "WHERE acct.id BETWEEN 1 AND 16 AND trade.acct_id > 4");
        const std::vector<StepPredicate>& r = chain.steps[1].residual;
        ASSERT_EQ(r.size(), 3u);  // ON, written `> 4`, derived `<= 16`
        EXPECT_FALSE(r[1].derived);
        EXPECT_TRUE(r[2].derived);
        EXPECT_EQ(r[2].op, parser::CompareOp::kLte);
    }
    // An equality-to-literal in the class: the equality pass's conjunct is
    // stronger, and no range is appended beside it.
    {
        const StepChain chain = MustCompile(
            "SELECT trade.sym FROM acct JOIN trade ON trade.acct_id = acct.id "
            "WHERE acct.id BETWEEN 1 AND 16 AND acct.id = 5");
        const std::vector<StepPredicate>& r = chain.steps[1].residual;
        ASSERT_EQ(r.size(), 2u);  // ON, derived `= 5`
        EXPECT_EQ(r[1].op, parser::CompareOp::kEq);
    }
}

TEST_F(StepCompileTest, ARangeCrossesOnlyAnIdenticalDescriptor) {
    Create("CREATE TABLE narrow (id int64, small int32)");
    const StepChain chain = MustCompile(
        "SELECT trade.sym FROM narrow JOIN trade ON trade.acct_id = narrow.small "
        "WHERE narrow.small BETWEEN 1 AND 9");
    ASSERT_EQ(chain.steps.size(), 2u);
    EXPECT_EQ(chain.steps[1].residual.size(), 1u);
}

TEST_F(StepCompileTest, ARangeNeverCrossesANonEqualityJoinOrABoolTree) {
    // `<` between the columns is no equivalence; an `OR` is no top-level
    // conjunct (BU-R5).
    {
        // `trade.id` shares `acct.id`'s class and takes both bounds;
        // `trade.acct_id`, only `<` it, takes none.
        const StepChain chain = MustCompile(
            "SELECT trade.sym FROM acct JOIN trade ON trade.id = acct.id "
            "WHERE trade.acct_id < acct.id AND acct.id BETWEEN 1 AND 16");
        const std::vector<StepPredicate>& r = chain.steps[1].residual;
        ASSERT_EQ(r.size(), 4u);  // ON, written `<`, derived `trade.id` >= and <=
        for (const StepPredicate& p : r) {
            if (p.derived) EXPECT_EQ(p.lhs.col_pos, 0) << "only trade.id is in the class";
        }
    }
    {
        const StepChain chain = MustCompile(
            "SELECT trade.sym FROM acct JOIN trade ON trade.acct_id = acct.id "
            "WHERE (acct.id < 5 OR acct.id > 9)");
        EXPECT_EQ(chain.steps[1].residual.size(), 1u);
    }
}

// `AParamOnTheJoinKeyPropagatesAndIsMarkedDerived` stood here: it compiled a
// `CREATE PATTERN` body so a `$p` could reach a join key, and checked that
// equality propagation carried it and marked the derived conjunct. Both
// halves are still covered by the literal case above; what the test needed
// and no longer exists is a production that accepts `$p` at all, withdrawn
// with declared patterns on 2026-08-31.

TEST_F(StepCompileTest, PropagationStaysInsideItsOwnBlock) {
    // The sub-chain's `trade.acct_id = acct.id` reaches outward (up == 1),
    // which is not a same-chain edge: no class forms across a block
    // boundary, and the outer block's literal derives nothing inside.
    const StepChain chain = MustCompile(
        "SELECT * FROM acct WHERE id = 7 AND EXISTS "
        "(SELECT trade.id FROM trade WHERE trade.acct_id = acct.id)");
    ASSERT_EQ(chain.steps.size(), 1u);
    ASSERT_EQ(chain.steps[0].sub_chains.size(), 1u);
    const std::vector<Step>& inner = chain.steps[0].sub_chains[0].steps;
    ASSERT_EQ(inner.size(), 1u);
    ASSERT_EQ(inner[0].residual.size(), 1u);
    EXPECT_FALSE(inner[0].residual[0].derived);
}

// ---- Resolution -----------------------------------------------------------

TEST_F(StepCompileTest, ACompiledChainCarriesNoColumnOrRelationNames) {
    // The done-condition: no identifier on any execute path. Names
    // survive only as `column_names`, which labels the result set and is
    // never read while rows are produced.
    const StepChain chain = MustCompile(
        "SELECT acct.name FROM trade JOIN acct ON trade.acct_id = acct.id WHERE acct.tier = 'x'");
    for (const Step& step : chain.steps) {
        EXPECT_NE(step.rel_oid, 0u) << "a relation is an oid here, not a name";
        for (const StepPredicate& pred : step.residual) {
            // A ColumnRef is three integers. There is nowhere for a name
            // to hide - this assertion is really about the type existing
            // in the shape it does.
            EXPECT_LT(pred.lhs.col_pos, 16u);
        }
    }
    EXPECT_EQ(chain.column_names.size(), 1u);
    EXPECT_EQ(chain.column_names[0], "acct.name");
}

TEST_F(StepCompileTest, AliasesResolveAndTheCatalogIsStillLookedUpByTableName) {
    const StepChain chain =
        MustCompile("SELECT a.name, b.sym FROM trade AS b JOIN acct AS a ON b.acct_id = a.id");
    ASSERT_EQ(chain.steps.size(), 2u);
    EXPECT_EQ(chain.steps[1].kind, AccessKind::kProbe);
    // Written order: trade is step 0 because it was written first, alias
    // or not.
    EXPECT_NE(chain.steps[0].rel_oid, chain.steps[1].rel_oid);
}

TEST_F(StepCompileTest, ASelfJoinResolvesEachAliasToItsOwnStep) {
    const StepChain chain =
        MustCompile("SELECT a.name, b.name FROM acct AS a JOIN acct AS b ON a.id = b.id");
    ASSERT_EQ(chain.steps.size(), 2u);
    EXPECT_EQ(chain.steps[0].rel_oid, chain.steps[1].rel_oid) << "one table";
    ASSERT_EQ(chain.projection.size(), 2u);
    EXPECT_EQ(chain.projection[0].rel_slot, 0) << "but two relations";
    EXPECT_EQ(chain.projection[1].rel_slot, 1);
}

TEST_F(StepCompileTest, AnUnqualifiedNameResolvesWhenExactlyOneRelationHasIt) {
    const StepChain chain =
        MustCompile("SELECT sym, tier FROM trade JOIN acct ON trade.acct_id = acct.id");
    ASSERT_EQ(chain.projection.size(), 2u);
    EXPECT_EQ(chain.projection[0].rel_slot, 0) << "sym is trade's";
    EXPECT_EQ(chain.projection[1].rel_slot, 1) << "tier is acct's";
}

TEST_F(StepCompileTest, AnAmbiguousUnqualifiedNameIsAnErrorNotAChoice) {
    // Both relations have `id`. Picking the first would make the answer
    // depend on written order in a way the client never asked for.
    auto chain = CompileSql("SELECT id FROM trade JOIN acct ON trade.acct_id = acct.id");
    ASSERT_FALSE(chain.ok());
    EXPECT_EQ(chain.status().code(), StatusCode::kInvalidArgument);
    EXPECT_NE(chain.status().message().find("ambiguous"), std::string::npos)
        << chain.status().message();
    EXPECT_NE(chain.status().message().find("byte"), std::string::npos)
        << "the position is what makes the message actionable: " << chain.status().message();
}

TEST_F(StepCompileTest, AQualifierNamingNoRelationIsAnErrorWithItsPosition) {
    auto chain = CompileSql("SELECT * FROM acct WHERE nosuch.id = 1");
    ASSERT_FALSE(chain.ok());
    EXPECT_EQ(chain.status().code(), StatusCode::kInvalidArgument);
    EXPECT_NE(chain.status().message().find("names no relation"), std::string::npos)
        << chain.status().message();
}

TEST_F(StepCompileTest, AKnownRelationWithAnUnknownColumnSaysWhichIsWhich) {
    auto chain = CompileSql("SELECT acct.nosuchcol FROM acct");
    ASSERT_FALSE(chain.ok());
    EXPECT_NE(chain.status().message().find("has no column"), std::string::npos)
        << chain.status().message();
}

TEST_F(StepCompileTest, AnUnknownRelationFailsBeforeAnythingElse) {
    auto chain = CompileSql("SELECT * FROM nosuchtable");
    ASSERT_FALSE(chain.ok());
    EXPECT_EQ(chain.status().code(), StatusCode::kNotFound);
}

// ---- Numbering, purity, class --------------------------------------------

TEST_F(StepCompileTest, StepsAreNumberedGloballyInCompileOrder) {
    const StepChain chain = MustCompile(
        "SELECT a.id, b.id FROM acct AS a JOIN trade AS b ON a.id = b.acct_id "
        "JOIN acct AS c ON b.acct_id = c.id");
    ASSERT_EQ(chain.steps.size(), 3u);
    for (std::size_t i = 0; i < chain.steps.size(); ++i) {
        EXPECT_EQ(chain.steps[i].step_id, i) << "a trail entry's step_id must be unambiguous";
    }
}

TEST_F(StepCompileTest, WrittenOrderIsChainOrder) {
    // Reversing the FROM list must reverse the chain. Nothing decides a
    // better order - that is the contract, and it is what makes a
    // recorded trail replayable across executions.
    const StepChain ab =
        MustCompile("SELECT a.id, b.id FROM acct AS a JOIN trade AS b ON b.acct_id = a.id");
    const StepChain ba =
        MustCompile("SELECT a.id, b.id FROM trade AS b JOIN acct AS a ON b.acct_id = a.id");

    EXPECT_NE(ab.steps[0].rel_oid, ba.steps[0].rel_oid)
        << "the compiler reordered a chain; written order is a client contract";
    // And the kinds differ with it: only the second spelling can probe.
    EXPECT_EQ(ab.steps[1].kind, AccessKind::kScan);
    EXPECT_EQ(ba.steps[1].kind, AccessKind::kProbe);
}

TEST_F(StepCompileTest, CompilingTwiceGivesTheSameChain) {
    // Purity, stated as the done-condition states it: two compiles of one
    // statement are identical. A chain that varied with call order, or
    // with an address, or with anything but the AST and the catalog would
    // make a recorded trail meaningless.
    const char* sql =
        "SELECT a.name, b.sym FROM trade AS b JOIN acct AS a ON b.acct_id = a.id "
        "WHERE b.sym = 'AAPL' AND a.id = 3";
    const StepChain first = MustCompile(sql);
    const StepChain second = MustCompile(sql);

    ASSERT_EQ(first.steps.size(), second.steps.size());
    EXPECT_EQ(first.klass, second.klass);
    EXPECT_EQ(first.projection, second.projection);
    for (std::size_t i = 0; i < first.steps.size(); ++i) {
        EXPECT_EQ(first.steps[i].step_id, second.steps[i].step_id);
        EXPECT_EQ(first.steps[i].rel_oid, second.steps[i].rel_oid);
        EXPECT_EQ(first.steps[i].kind, second.steps[i].kind);
        ASSERT_EQ(first.steps[i].residual.size(), second.steps[i].residual.size());
        for (std::size_t p = 0; p < first.steps[i].residual.size(); ++p) {
            EXPECT_EQ(first.steps[i].residual[p].lhs, second.steps[i].residual[p].lhs);
            EXPECT_EQ(first.steps[i].residual[p].op, second.steps[i].residual[p].op);
        }
    }
}

TEST_F(StepCompileTest, ProjectionShapeDoesNotAffectTheClass) {
    // Two statements differing only in which columns they name read the
    // same rows by the same access path, so they are the same kind of
    // statement. The workplan states this as a constraint on V14 rather
    // than a property to discover.
    EXPECT_EQ(MustCompile("SELECT * FROM acct WHERE id = 1").klass,
              MustCompile("SELECT name FROM acct WHERE id = 1").klass);
    EXPECT_EQ(MustCompile("SELECT name FROM acct WHERE id = 1").klass,
              MustCompile("SELECT tier, name FROM acct WHERE id = 1").klass);
}

TEST_F(StepCompileTest, EveryMultiRelationStatementIsJoinSelect) {
    // J3: the class absorbs the shape, so the enum does not grow.
    EXPECT_EQ(MustCompile("SELECT a.id, b.id FROM acct AS a JOIN trade AS b ON b.acct_id = a.id")
                  .klass,
              StatementClass::kJoinSelect);
    EXPECT_EQ(MustCompile("SELECT * FROM acct WHERE id = 1").klass, StatementClass::kPointSelect);
}

TEST_F(StepCompileTest, StarProjectionIsEmptyButStillNamesItsColumns) {
    const StepChain chain = MustCompile("SELECT * FROM acct");
    EXPECT_TRUE(chain.star());
    EXPECT_TRUE(chain.projection.empty());
    ASSERT_EQ(chain.column_names.size(), 3u) << "a result set still has to label its columns";
    EXPECT_EQ(chain.column_names[0], "id");
}

TEST_F(StepCompileTest, ASubqueryPredicateLowersToASubChain) {
    // V14 refused these outright; V15 lowers them. The property that
    // survives from the refusal is that a subquery predicate is never
    // silently *dropped* - a predicate missing from the chain is a wrong
    // answer with nothing looking odd.
    const StepChain chain =
        MustCompile("SELECT * FROM acct WHERE id IN (SELECT acct_id FROM trade)");
    ASSERT_EQ(chain.steps.size(), 1u);
    // Attached to the step, not hoisted: `IN` tests an outer column, so
    // even though its inner set is row-independent the *comparison* is
    // per row. Only EXISTS and NOT EXISTS, which have no outer column,
    // can leave the row loop entirely.
    ASSERT_EQ(chain.steps[0].sub_chains.size(), 1u);
    EXPECT_EQ(chain.steps[0].sub_chains[0].kind, parser::PredicateKind::kInSubquery);
    EXPECT_FALSE(chain.steps[0].sub_chains[0].correlated) << "uncorrelated, but still per-row";
    EXPECT_TRUE(chain.hoisted.empty());
}

// ---- read_columns: what a step decodes after it has filtered (AP01) -----
//
// The mask is a **superset of every reader**, and the failure mode if it is
// not is the reason these tests are per-shape rather than one smoke test: a
// column outside the mask keeps the *previous* row's value in its slot, so a
// miss is a silently wrong answer, not a crash. Anything the compiler cannot
// prove it knows about answers kAllColumns.

// Bit for one column position, for readability below.
constexpr std::uint64_t Col(std::uint16_t pos) { return std::uint64_t{1} << pos; }

TEST_F(StepCompileTest, ACountStarOverAScanReadsNoColumn) {
    // The statement AP01 exists for: no residual, no projection, no fold
    // argument. The walk decodes nothing per row.
    const StepChain chain = MustCompile("SELECT COUNT(*) FROM trade");
    ASSERT_EQ(chain.steps.size(), 1u);
    EXPECT_EQ(chain.steps[0].read_columns, 0u)
        << "COUNT(*) reads no column and must decode none";
}

TEST_F(StepCompileTest, AFoldReadsItsArgumentsAndItsGroupKeys) {
    // trade(id, acct_id, sym) - group by acct_id (1), sum over id (0).
    const StepChain chain =
        MustCompile("SELECT acct_id, COUNT(*), MIN(sym) FROM trade GROUP BY acct_id");
    ASSERT_EQ(chain.steps.size(), 1u);
    EXPECT_EQ(chain.steps[0].read_columns, Col(1) | Col(2));
}

TEST_F(StepCompileTest, AProjectionReadsExactlyWhatItNames) {
    const StepChain chain = MustCompile("SELECT sym FROM trade");
    ASSERT_EQ(chain.steps.size(), 1u);
    EXPECT_EQ(chain.steps[0].read_columns, Col(2));
}

TEST_F(StepCompileTest, StarReadsEveryColumn) {
    const StepChain chain = MustCompile("SELECT * FROM trade");
    ASSERT_EQ(chain.steps.size(), 1u);
    EXPECT_EQ(chain.steps[0].read_columns, Step::kAllColumns)
        << "SELECT * emits every column by definition";
}

TEST_F(StepCompileTest, ALookupReadsTheTupleKeyForTheTrail) {
    // A replayable step records the Keystone id of every row it accepts,
    // and reads it out of the frame. The kind is a compile-time fact, so
    // only the steps that can record one pay for the column.
    const StepChain chain = MustCompile("SELECT COUNT(*) FROM trade WHERE id = 7");
    ASSERT_EQ(chain.steps.size(), 1u);
    EXPECT_EQ(chain.steps[0].kind, AccessKind::kLookup);
    EXPECT_TRUE(chain.steps[0].read_columns & Col(0))
        << "the trail reads column 0 from the frame";
}

TEST_F(StepCompileTest, AJoinsEarlierStepIsReadByTheLaterStepsPredicate) {
    // **The trap this mask has to avoid.** The join predicate is attached
    // to step 1 and reads step 0's column out of the frame, so step 0 must
    // decode it even though step 0's own residual never mentions it.
    const StepChain chain = MustCompile(
        "SELECT COUNT(*) FROM acct AS a JOIN trade AS t ON a.id = t.acct_id");
    ASSERT_EQ(chain.steps.size(), 2u);
    EXPECT_TRUE(chain.steps[0].read_columns & Col(0))
        << "step 0's tuple key is read by step 1's probe key and predicate";
}

TEST_F(StepCompileTest, AProbeKeyIsCountedAsAReadOfTheStepItPointsAt) {
    const StepChain chain = MustCompile(
        "SELECT t.sym FROM trade AS t JOIN acct AS a ON t.acct_id = a.id");
    ASSERT_EQ(chain.steps.size(), 2u);
    // step 0 is trade; acct_id (1) feeds step 1's probe, sym (2) is projected.
    EXPECT_TRUE(chain.steps[0].read_columns & Col(1)) << "the probe key";
    EXPECT_TRUE(chain.steps[0].read_columns & Col(2)) << "the projection";
}

TEST_F(StepCompileTest, ASubChainAnywhereMakesEveryStepReadEverything) {
    // A correlated reference reaches outward into an earlier step's row and
    // is invisible from out here - it lives inside the sub-chain with
    // up > 0. Rather than map it back, the whole chain keeps every column.
    const StepChain chain = MustCompile(
        "SELECT COUNT(*) FROM acct AS a "
        "WHERE EXISTS (SELECT t.id FROM trade AS t WHERE t.acct_id = a.id)");
    for (const Step& step : chain.steps) {
        EXPECT_EQ(step.read_columns, Step::kAllColumns)
            << "a chain with a sub-chain must not narrow any step";
    }
}

// AUDIT_001 09-4: a hoisted sub-chain runs against an empty frame, so it
// reads no step's columns and widens no step.
TEST_F(StepCompileTest, AHoistedSubChainWidensNoStep) {
    const StepChain chain = MustCompile(
        "SELECT COUNT(*) FROM trade AS t WHERE t.sym = 'AAPL' "
        "AND EXISTS (SELECT a.id FROM acct AS a WHERE a.id = 1)");
    ASSERT_EQ(chain.hoisted.size(), 1u);
    EXPECT_EQ(chain.steps[0].read_columns, Col(2));
}

// AUDIT_001 09-5: what an `EXISTS` holds may read the `EXISTS`'s own block;
// only a reference past that block correlates it, at whatever depth.
TEST_F(StepCompileTest, AnExistsIsCorrelatedOnlyByAReferencePastItself) {
    const StepChain own = MustCompile(
        "SELECT a.id FROM acct AS a WHERE EXISTS (SELECT t.id FROM trade AS t "
        "WHERE EXISTS (SELECT b.id FROM acct AS b WHERE b.id = t.acct_id))");
    EXPECT_EQ(own.hoisted.size(), 1u);
    EXPECT_TRUE(own.steps[0].sub_chains.empty());

    const StepChain past = MustCompile(
        "SELECT a.id FROM acct AS a WHERE EXISTS (SELECT t.id FROM trade AS t "
        "WHERE EXISTS (SELECT b.id FROM acct AS b WHERE b.id = a.id))");
    EXPECT_TRUE(past.hoisted.empty());
    ASSERT_EQ(past.steps[0].sub_chains.size(), 1u);
    EXPECT_TRUE(past.steps[0].sub_chains[0].correlated);

    // The tested column of an inner `IN` is written in the middle block's
    // scope, and its projected one in its own.
    const StepChain tested = MustCompile(
        "SELECT a.id FROM acct AS a WHERE EXISTS (SELECT t.id FROM trade AS t "
        "WHERE a.id IN (SELECT u.acct_id FROM trade AS u))");
    EXPECT_TRUE(tested.hoisted.empty());
    const StepChain projected = MustCompile(
        "SELECT a.id FROM acct AS a WHERE EXISTS (SELECT t.id FROM trade AS t "
        "WHERE t.acct_id IN (SELECT a.id FROM trade AS u))");
    EXPECT_TRUE(projected.hoisted.empty());
}

TEST_F(StepCompileTest, AFilteredColumnStaysReadableAfterTheFilter) {
    // filter_columns and read_columns overlap rather than partition: the
    // VM decodes the filter's mask first and only `read & ~filter` after,
    // so a column in both is decoded exactly once and is present either way.
    const StepChain chain = MustCompile("SELECT sym FROM trade WHERE sym = 'AAPL'");
    ASSERT_EQ(chain.steps.size(), 1u);
    EXPECT_TRUE(chain.steps[0].filter_columns & Col(2));
    EXPECT_TRUE(chain.steps[0].read_columns & Col(2));
}

TEST_F(StepCompileTest, ACabinStepsKeyColumnIsAlwaysInItsFilterMask) {
    // The invariant the VM's recording path stands on (step_vm.cpp,
    // WalkAndRecord's guard): a kCabinProbe step's key column sits in
    // `filter_columns`, because the cabined equality is a residual conjunct
    // and the mask is derived from that same residual. This fails the day
    // someone reorders the mask pass past the kind assignment - which is
    // the only way the recording could read a stale slot.
    auto trade_oid = boot_->catalog.FindTableOidByName(::kds::catalog::kNamespacePublic, "trade", nullptr);
    ASSERT_TRUE(trade_oid.ok());
    ASSERT_TRUE(boot_->catalog.CreateCabin(trade_oid.value(), /*col_pos=*/1).ok());

    const StepChain chain = MustCompile("SELECT sym FROM trade WHERE acct_id = 7");
    ASSERT_EQ(chain.steps.size(), 1u);
    EXPECT_EQ(chain.steps[0].kind, AccessKind::kCabinProbe);
    EXPECT_TRUE(chain.steps[0].filter_columns & Col(1));
}

TEST_F(StepCompileTest, AJoinOnACabinedColumnCompilesToACorrelatedCabinProbe) {
    // cabin.md §4a: the cabined join column with no literal anywhere -
    // the shape that walked the inner relation once per outer row. Both ON
    // orientations must give the same probe, per the tuple key arm's argument.
    auto trade_oid = boot_->catalog.FindTableOidByName(::kds::catalog::kNamespacePublic, "trade", nullptr);
    ASSERT_TRUE(trade_oid.ok());
    ASSERT_TRUE(boot_->catalog.CreateCabin(trade_oid.value(), /*col_pos=*/1).ok());

    for (const char* on : {"trade.acct_id = acct.id", "acct.id = trade.acct_id"}) {
        const StepChain chain = MustCompile(
            std::string("SELECT trade.sym FROM acct JOIN trade ON ") + on +
            " WHERE acct.id BETWEEN 1 AND 4");
        ASSERT_EQ(chain.steps.size(), 2u);
        EXPECT_EQ(chain.steps[1].kind, AccessKind::kCabinProbe) << on;
        ASSERT_TRUE(chain.steps[1].cabin.has_value()) << on;
        ASSERT_TRUE(chain.steps[1].cabin->key_from.has_value()) << on;
        EXPECT_EQ(*chain.steps[1].cabin->key_from, (ColumnRef{0, 0, 0})) << on;
    }
}

TEST_F(StepCompileTest, ALiteralCabinEqualityBeatsTheCorrelatedForm) {
    // A compile-time key needs no per-row read, so the literal arm stays
    // first: `trade.acct_id = 7` wins over the join equality on the same
    // cabined column, and the plan carries a value, not a key source.
    auto trade_oid = boot_->catalog.FindTableOidByName(::kds::catalog::kNamespacePublic, "trade", nullptr);
    ASSERT_TRUE(trade_oid.ok());
    ASSERT_TRUE(boot_->catalog.CreateCabin(trade_oid.value(), /*col_pos=*/1).ok());

    const StepChain chain = MustCompile(
        "SELECT trade.sym FROM acct JOIN trade ON trade.acct_id = acct.id "
        "WHERE acct.id BETWEEN 1 AND 4 AND trade.acct_id = 7");
    ASSERT_EQ(chain.steps.size(), 2u);
    EXPECT_EQ(chain.steps[1].kind, AccessKind::kCabinProbe);
    ASSERT_TRUE(chain.steps[1].cabin.has_value());
    EXPECT_FALSE(chain.steps[1].cabin->key_from.has_value());
    EXPECT_EQ(chain.steps[1].cabin->value.int_val, 7);
}

TEST_F(StepCompileTest, TheCorrelatedCabinDeclinesAMismatchedDescriptor) {
    // int64 against int32: the write hook observed values coerced to the
    // cabin column's type, and only an identical descriptor makes the
    // outer row's decoded value the form the set was keyed on.
    Create("CREATE TABLE narrow2 (id int64, small int32)");
    auto trade_oid = boot_->catalog.FindTableOidByName(::kds::catalog::kNamespacePublic, "trade", nullptr);
    ASSERT_TRUE(trade_oid.ok());
    ASSERT_TRUE(boot_->catalog.CreateCabin(trade_oid.value(), /*col_pos=*/1).ok());

    const StepChain chain = MustCompile(
        "SELECT trade.sym FROM narrow2 JOIN trade ON trade.acct_id = narrow2.small "
        "WHERE narrow2.id BETWEEN 1 AND 4");
    ASSERT_EQ(chain.steps.size(), 2u);
    EXPECT_EQ(chain.steps[1].kind, AccessKind::kScan);
    EXPECT_FALSE(chain.steps[1].cabin.has_value());
}

TEST_F(StepCompileTest, ACorrelatedSubChainProbesTheCabinThroughTheFrame) {
    // The other owner of the per-outer-row walk: the sub-chain's join
    // equality reaches outward (up == 1), which is the "available before
    // this step runs" case - the enclosing row is bound before the
    // sub-chain opens.
    auto trade_oid = boot_->catalog.FindTableOidByName(::kds::catalog::kNamespacePublic, "trade", nullptr);
    ASSERT_TRUE(trade_oid.ok());
    ASSERT_TRUE(boot_->catalog.CreateCabin(trade_oid.value(), /*col_pos=*/1).ok());

    const StepChain chain = MustCompile(
        "SELECT * FROM acct WHERE EXISTS "
        "(SELECT trade.id FROM trade WHERE trade.acct_id = acct.id)");
    ASSERT_EQ(chain.steps.size(), 1u);
    ASSERT_EQ(chain.steps[0].sub_chains.size(), 1u);
    const std::vector<Step>& inner = chain.steps[0].sub_chains[0].steps;
    ASSERT_EQ(inner.size(), 1u);
    EXPECT_EQ(inner[0].kind, AccessKind::kCabinProbe);
    ASSERT_TRUE(inner[0].cabin.has_value());
    ASSERT_TRUE(inner[0].cabin->key_from.has_value());
    EXPECT_EQ(inner[0].cabin->key_from->up, 1u);
}

// ---- The walked-join build annotation (workplan JB1) ----------------------
//
// The compile half of the statement-local inner build
// (docs/spec/join-inner-build.md). Two contracts, and every test here pins
// one of them: **exactly** the walked-join shape carries the annotation, and
// an annotated step is a kScan by every other measure - kinds, residuals,
// read_columns and class are what they were before the arm existed, by
// construction and not by audit.

TEST_F(StepCompileTest, TheWalkedJoinCarriesTheBuildAnnotation) {
    // The shape nothing serves: a join on a non-tuple-key column with no index and
    // no Cabin. Before JB1 this compiled to a bare kScan walked once per
    // outer row; it still compiles to that kScan, now carrying the one
    // piece of state the executor needs to build once instead (JB3).
    for (const char* on : {"trade.acct_id = acct.id", "acct.id = trade.acct_id"}) {
        const StepChain chain =
            MustCompile(std::string("SELECT COUNT(*) FROM acct JOIN trade ON ") + on);
        ASSERT_EQ(chain.steps.size(), 2u);
        const Step& inner = chain.steps[1];
        EXPECT_EQ(inner.kind, AccessKind::kScan) << on;
        ASSERT_TRUE(inner.build.has_value()) << on;
        EXPECT_EQ(inner.build->col_pos, 1u) << on;
        EXPECT_EQ(inner.build->key_from, (ColumnRef{0, 0, 0})) << on;
        // The residual position names a conjunct that really is the join
        // equality, so JB3 can partition the residual around it.
        ASSERT_LT(inner.build->residual_pos, inner.residual.size()) << on;
        EXPECT_EQ(inner.residual[inner.build->residual_pos].op, parser::CompareOp::kEq) << on;
    }
}

TEST_F(StepCompileTest, TheAnnotatedStepIsAScanByEveryOtherMeasure) {
    // The chain-identity half of JB1's done-condition, on the main chain:
    // kind, every per-kind payload, the statistics shape, the masks and the
    // class are exactly the bare walk's - the annotation is the single
    // delta. The masks are hand-computed the way every AP01 test above is.
    const StepChain chain =
        MustCompile("SELECT trade.sym FROM acct JOIN trade ON trade.acct_id = acct.id");
    ASSERT_EQ(chain.steps.size(), 2u);
    const Step& inner = chain.steps[1];
    ASSERT_TRUE(inner.build.has_value());
    EXPECT_EQ(inner.kind, AccessKind::kScan);
    EXPECT_FALSE(inner.key.has_value());
    EXPECT_FALSE(inner.range.has_value());
    EXPECT_FALSE(inner.cabin.has_value());
    EXPECT_FALSE(inner.index.has_value());
    EXPECT_TRUE(inner.access_columns.empty()) << "kScan's statistics shape stays empty";
    EXPECT_FALSE(IsTrailReplayable(inner));
    EXPECT_EQ(chain.klass, StatementClass::kJoinSelect);
    EXPECT_EQ(inner.filter_columns, Col(1)) << "the join conjunct's own column";
    EXPECT_EQ(inner.read_columns, Col(1) | Col(2)) << "the conjunct plus the projection";
}

TEST_F(StepCompileTest, OnlyTheWalkedJoinShapeIsAnnotated) {
    // Each row here reaches the build arm and must leave it empty-handed;
    // shapes decided before the arm (lookups, filter scans) are pinned by
    // the priority tests below, not repeated here.
    for (const char* sql : {
             "SELECT * FROM trade",  // bare scan, nothing correlated
             // The tuple-key-probe join: the correlated equality binds the inner
             // relation's tuple key, which the probe arm serves outright.
             "SELECT a.name FROM trade AS t JOIN acct AS a ON t.acct_id = a.id",
             // An uncorrelated inner set: no equality reaches outward, so
             // there is no key to build a map on.
             "SELECT * FROM acct WHERE id IN (SELECT acct_id FROM trade)",
         }) {
        const StepChain chain = MustCompile(sql);
        for (const Step& step : chain.steps) {
            EXPECT_FALSE(step.build.has_value()) << sql;
            for (const SubChain& sub : step.sub_chains) {
                for (const Step& s : sub.steps) EXPECT_FALSE(s.build.has_value()) << sql;
            }
        }
        for (const SubChain& sub : chain.hoisted) {
            for (const Step& s : sub.steps) EXPECT_FALSE(s.build.has_value()) << sql;
        }
    }
}

TEST_F(StepCompileTest, AnExistsSubChainsWalkedInnerIsAnnotatedThroughTheFrame) {
    // The other owner of the per-outer-row walk (JB6's class): the
    // sub-chain's join equality reaches outward, up == 1, same as the
    // correlated cabin test above - but with no Cabin declared, the build
    // annotation is what the shape gets.
    const StepChain chain = MustCompile(
        "SELECT * FROM acct WHERE EXISTS "
        "(SELECT trade.id FROM trade WHERE trade.acct_id = acct.id)");
    ASSERT_EQ(chain.steps.size(), 1u);
    ASSERT_EQ(chain.steps[0].sub_chains.size(), 1u);
    const std::vector<Step>& inner = chain.steps[0].sub_chains[0].steps;
    ASSERT_EQ(inner.size(), 1u);
    EXPECT_EQ(inner[0].kind, AccessKind::kScan);
    ASSERT_TRUE(inner[0].build.has_value());
    EXPECT_EQ(inner[0].build->col_pos, 1u);
    EXPECT_EQ(inner[0].build->key_from.up, 1u);
}

TEST_F(StepCompileTest, TheResidualPositionNamesTheConjunctAmongOthers) {
    // The one field JB3 partitions the residual around, pinned where it
    // can actually fail: the correlated equality sits *second* in written
    // order, behind a non-equality literal that keeps the step a kScan. A
    // BuildKeyOf that hardcoded position 0 passes every other test here.
    const StepChain chain = MustCompile(
        "SELECT * FROM acct WHERE EXISTS "
        "(SELECT trade.id FROM trade WHERE trade.acct_id > 0 AND trade.acct_id = acct.id)");
    ASSERT_EQ(chain.steps.size(), 1u);
    ASSERT_EQ(chain.steps[0].sub_chains.size(), 1u);
    const std::vector<Step>& inner = chain.steps[0].sub_chains[0].steps;
    ASSERT_EQ(inner.size(), 1u);
    EXPECT_EQ(inner[0].kind, AccessKind::kScan);
    ASSERT_TRUE(inner[0].build.has_value());
    ASSERT_EQ(inner[0].residual.size(), 2u);
    EXPECT_EQ(inner[0].build->residual_pos, 1u);
    EXPECT_EQ(inner[0].build->col_pos, 1u);
}

TEST_F(StepCompileTest, TheBuildDeclinesAMultiColumnJoinKey) {
    // Spec §8, CB12's scope rule: two correlated equalities on one step are
    // a key the statement wrote as two columns, and v1 declines rather than
    // keying a map on half of it.
    const StepChain chain = MustCompile(
        "SELECT COUNT(*) FROM acct JOIN trade ON trade.acct_id = acct.id "
        "WHERE trade.sym = acct.name");
    ASSERT_EQ(chain.steps.size(), 2u);
    EXPECT_EQ(chain.steps[1].kind, AccessKind::kScan);
    EXPECT_FALSE(chain.steps[1].build.has_value());
}

TEST_F(StepCompileTest, TheBuildDeclinesANonEqualityCorrelation) {
    // Spec §8: only an equality buckets. ON is equality-only by grammar, so
    // the sub-chain form is where a non-equality correlation can be written.
    const StepChain chain = MustCompile(
        "SELECT * FROM acct WHERE EXISTS "
        "(SELECT trade.id FROM trade WHERE trade.acct_id > acct.id)");
    ASSERT_EQ(chain.steps.size(), 1u);
    ASSERT_EQ(chain.steps[0].sub_chains.size(), 1u);
    const std::vector<Step>& inner = chain.steps[0].sub_chains[0].steps;
    ASSERT_EQ(inner.size(), 1u);
    EXPECT_EQ(inner[0].kind, AccessKind::kScan);
    EXPECT_FALSE(inner[0].build.has_value());
}

TEST_F(StepCompileTest, TheBuildDeclinesAMismatchedDescriptor) {
    // int64 against int32, the correlated cabin's decline read the same
    // way: the frame value must be byte-valid under the map column's
    // descriptor, and only an identical (type_val, len) makes it so.
    Create("CREATE TABLE narrow3 (id int64, small int32)");
    const StepChain chain = MustCompile(
        "SELECT COUNT(*) FROM narrow3 JOIN trade ON trade.acct_id = narrow3.small");
    ASSERT_EQ(chain.steps.size(), 2u);
    EXPECT_EQ(chain.steps[1].kind, AccessKind::kScan);
    EXPECT_FALSE(chain.steps[1].build.has_value());
}

TEST_F(StepCompileTest, AFilterScanStillWinsOverTheBuild) {
    // Spec §8, a decision rather than an impossibility: the step's own
    // literal already bounds what a walk visits, and v1 declines to also
    // build for it. The kind arm order is the test.
    const StepChain chain = MustCompile(
        "SELECT COUNT(*) FROM acct JOIN trade ON trade.acct_id = acct.id "
        "WHERE trade.sym = 'AAPL'");
    ASSERT_EQ(chain.steps.size(), 2u);
    EXPECT_EQ(chain.steps[1].kind, AccessKind::kFilterScan);
    EXPECT_FALSE(chain.steps[1].build.has_value());
}

TEST_F(StepCompileTest, ABankedStructureStillWinsOverTheBuild) {
    // Ladder order is the economics (spec §5): a converged Cabin serve
    // beats any per-statement rebuild, so the banked arm stays ahead - and
    // the build it outranks is carried as its miss's fallback (DQ, spec
    // §5a), the annotation the step had before the Cabin, field for field.
    const char* sql = "SELECT trade.sym FROM acct JOIN trade ON trade.acct_id = acct.id";
    const StepChain uncabined = MustCompile(sql);
    ASSERT_EQ(uncabined.steps.size(), 2u);
    ASSERT_EQ(uncabined.steps[1].kind, AccessKind::kScan);
    ASSERT_TRUE(uncabined.steps[1].build.has_value());

    auto trade_oid = boot_->catalog.FindTableOidByName(::kds::catalog::kNamespacePublic, "trade", nullptr);
    ASSERT_TRUE(trade_oid.ok());
    ASSERT_TRUE(boot_->catalog.CreateCabin(trade_oid.value(), /*col_pos=*/1).ok());

    const StepChain chain = MustCompile(sql);
    ASSERT_EQ(chain.steps.size(), 2u);
    const Step& inner = chain.steps[1];
    EXPECT_EQ(inner.kind, AccessKind::kCabinProbe);
    ASSERT_TRUE(inner.cabin.has_value());
    ASSERT_TRUE(inner.cabin->key_from.has_value());
    ASSERT_TRUE(inner.build.has_value());
    EXPECT_EQ(inner.build->col_pos, uncabined.steps[1].build->col_pos);
    EXPECT_EQ(inner.build->key_from, uncabined.steps[1].build->key_from);
    EXPECT_EQ(inner.build->residual_pos, uncabined.steps[1].build->residual_pos);
    // Keyed on the conjunct the probe is keyed on.
    EXPECT_EQ(inner.build->col_pos, inner.cabin->col_pos);
    EXPECT_EQ(inner.build->key_from, *inner.cabin->key_from);
}

TEST_F(StepCompileTest, TheMissFallbackDeclinesWhereTheBuildDeclines) {
    // DQ-R4: the fallback has the build's one rule. Each shape here is a
    // correlated Cabin probe whose uncabined twin carries no build.
    auto trade_oid = boot_->catalog.FindTableOidByName(::kds::catalog::kNamespacePublic, "trade", nullptr);
    ASSERT_TRUE(trade_oid.ok());
    ASSERT_TRUE(boot_->catalog.CreateCabin(trade_oid.value(), /*col_pos=*/1).ok());

    for (const char* sql : {
             // The filter scan's rank (spec §8, DQ-Q12): the step's own
             // literal equality declines the build, and so the fallback.
             "SELECT COUNT(*) FROM acct JOIN trade ON trade.acct_id = acct.id "
             "WHERE trade.sym = 'AAPL'",
             // A second conjunct reading the outer row: a multi-column key.
             "SELECT COUNT(*) FROM acct JOIN trade ON trade.acct_id = acct.id "
             "WHERE trade.sym = acct.name",
             // A boolean conjunct is not split into bucketing and emission.
             "SELECT COUNT(*) FROM acct JOIN trade ON trade.acct_id = acct.id "
             "WHERE (trade.sym = 'a' OR trade.id > 3)",
         }) {
        const StepChain chain = MustCompile(sql);
        ASSERT_EQ(chain.steps.size(), 2u) << sql;
        EXPECT_EQ(chain.steps[1].kind, AccessKind::kCabinProbe) << sql;
        EXPECT_FALSE(chain.steps[1].build.has_value()) << sql;
    }
}

TEST_F(StepCompileTest, ADmlSubChainDeclinesAndIsOtherwiseByteIdentical) {
    // Two refusal rows and the identity contract in one shape. v1 is
    // SELECT-only (spec §4: a DML statement's own writes between outer rows
    // are what would invalidate a map), so the same subquery text compiles
    // annotated under SELECT and bare under CompileWhere - which is also
    // the with/without-the-arm comparison JB1's done-condition asks for:
    // every field the identity contract names is byte-identical, and the
    // annotation is the single delta. Twice: over the walked inner, and
    // over a cabined one, whose correlated probe carries the build as its
    // miss's fallback under SELECT alone (DQ, spec §5a).
    const char* subquery = "EXISTS (SELECT trade.id FROM trade WHERE trade.acct_id = acct.id)";
    for (const bool cabined : {false, true}) {
        if (cabined) {
            auto trade_oid =
                boot_->catalog.FindTableOidByName(::kds::catalog::kNamespacePublic, "trade", nullptr);
            ASSERT_TRUE(trade_oid.ok());
            ASSERT_TRUE(boot_->catalog.CreateCabin(trade_oid.value(), /*col_pos=*/1).ok());
        }

        const StepChain with = MustCompile(std::string("SELECT * FROM acct WHERE ") + subquery);
        ASSERT_EQ(with.steps.size(), 1u);
        ASSERT_EQ(with.steps[0].sub_chains.size(), 1u);
        ASSERT_EQ(with.steps[0].sub_chains[0].steps.size(), 1u);
        const Step& annotated = with.steps[0].sub_chains[0].steps[0];
        ASSERT_TRUE(annotated.build.has_value());

        auto parsed =
            parser::Parse(std::string("UPDATE acct SET name = 'x' WHERE ") + subquery);
        ASSERT_TRUE(parsed.ok()) << parsed.status().message();
        const auto& update = std::get<parser::UpdateStmt>(parsed.value());
        auto oid = boot_->catalog.FindTableOidByName(::kds::catalog::kNamespacePublic, "acct", nullptr);
        ASSERT_TRUE(oid.ok());
        auto access = boot_->catalog.InitTableAccess(oid.value());
        ASSERT_TRUE(access.ok());
        auto where_step = CompileWhere(boot_->catalog, *access.value(), "acct", update.where,
                             update.where_dropped);
        ASSERT_TRUE(where_step.ok()) << where_step.status().message();
        ASSERT_EQ(where_step.value().sub_chains.size(), 1u);
        ASSERT_EQ(where_step.value().sub_chains[0].steps.size(), 1u);
        const Step& bare = where_step.value().sub_chains[0].steps[0];
        EXPECT_FALSE(bare.build.has_value());

        EXPECT_EQ(annotated.step_id, bare.step_id);
        EXPECT_EQ(annotated.rel_oid, bare.rel_oid);
        EXPECT_EQ(annotated.rel_name, bare.rel_name);
        EXPECT_EQ(annotated.kind, bare.kind);
        EXPECT_EQ(annotated.filter_columns, bare.filter_columns);
        EXPECT_EQ(annotated.read_columns, bare.read_columns);
        EXPECT_EQ(annotated.access_columns, bare.access_columns);
        ASSERT_EQ(annotated.residual.size(), bare.residual.size());
        for (std::size_t p = 0; p < annotated.residual.size(); ++p) {
            EXPECT_EQ(annotated.residual[p].lhs, bare.residual[p].lhs);
            EXPECT_EQ(annotated.residual[p].op, bare.residual[p].op);
            EXPECT_EQ(annotated.residual[p].rhs.kind, bare.residual[p].rhs.kind);
        }
        EXPECT_EQ(annotated.kind, cabined ? AccessKind::kCabinProbe : AccessKind::kScan);
    }
}

TEST_F(StepCompileTest, AScalarSubChainIsNeverAnnotated) {
    // Spec §6: a hit in a prefix map is conclusive only under `Exists`
    // semantics; a scalar sub-chain's cardinality check has none, so its
    // steps never take the annotation - and neither does anything nested
    // under one, a cabined probe's fallback included (DQ, spec §5a).
    for (const bool cabined : {false, true}) {
        if (cabined) {
            auto trade_oid = boot_->catalog.FindTableOidByName(::kds::catalog::kNamespacePublic,
                                                               "trade", nullptr);
            ASSERT_TRUE(trade_oid.ok());
            ASSERT_TRUE(boot_->catalog.CreateCabin(trade_oid.value(), /*col_pos=*/1).ok());
        }
        const StepChain chain = MustCompile(
            "SELECT * FROM acct WHERE name = "
            "(SELECT trade.sym FROM trade WHERE trade.acct_id = acct.id)");
        ASSERT_EQ(chain.steps.size(), 1u);
        ASSERT_EQ(chain.steps[0].sub_chains.size(), 1u);
        EXPECT_EQ(chain.steps[0].sub_chains[0].kind, parser::PredicateKind::kCompareSubquery);
        const std::vector<Step>& inner = chain.steps[0].sub_chains[0].steps;
        ASSERT_EQ(inner.size(), 1u);
        EXPECT_EQ(inner[0].kind, cabined ? AccessKind::kCabinProbe : AccessKind::kScan);
        EXPECT_FALSE(inner[0].build.has_value());
    }
}

TEST_F(StepCompileTest, ARelationWiderThanSixtyFourColumnsGetsNoMask) {
    // **A latent correctness bug, found while building AP01 and fixed with
    // it.** A uint64 mask cannot name column 64, and DecodeColumnsInto stops
    // at that bound - its comment says "the caller decodes fully", which was
    // true of every caller *except* the partial decode, where the tail would
    // silently keep the previous row's values. So a wide relation gets
    // kAllColumns and takes the whole-row path.
    std::string sql = "CREATE TABLE huge (id int64";
    for (int i = 1; i < 70; ++i) sql += ", c" + std::to_string(i) + " int64";
    sql += ")";
    Create(sql);

    const StepChain chain = MustCompile("SELECT c1 FROM huge WHERE c2 = 1");
    ASSERT_EQ(chain.steps.size(), 1u);
    EXPECT_EQ(chain.steps[0].filter_columns, Step::kAllColumns);
    EXPECT_EQ(chain.steps[0].read_columns, Step::kAllColumns)
        << "a mask cannot describe column 64 and beyond, so there must be no mask";
}

// ---- CompileWhere's mask (OPT-001) ---------------------------------------
//
// UPDATE and DELETE do not compile to a chain: they walk the relation and
// evaluate `CompileWhere`'s single step per row. Until OPT-001 that step
// answered kAllColumns and both decoded every scanned row in full before
// testing anything. The mask is now real, which makes these three the
// tests that matter - a mask naming too little does not fail loudly, it
// leaves a slot holding the previous row's value.

TEST_F(StepCompileTest, CompileWhereMasksTheColumnsItsPredicateReads) {
    auto parsed = parser::Parse("UPDATE acct SET name = 'x' WHERE name = 'y'");
    ASSERT_TRUE(parsed.ok()) << parsed.status().message();
    const auto& update = std::get<parser::UpdateStmt>(parsed.value());
    auto oid = boot_->catalog.FindTableOidByName(::kds::catalog::kNamespacePublic, "acct", nullptr);
    ASSERT_TRUE(oid.ok());
    auto access = boot_->catalog.InitTableAccess(oid.value());
    ASSERT_TRUE(access.ok());

    auto step = CompileWhere(boot_->catalog, *access.value(), "acct", update.where,
                             update.where_dropped);
    ASSERT_TRUE(step.ok()) << step.status().message();
    ASSERT_EQ(step.value().residual.size(), 1u);
    const std::uint64_t expected = std::uint64_t{1} << step.value().residual[0].lhs.col_pos;
    EXPECT_EQ(step.value().filter_columns, expected)
        << "the mask must name the WHERE's column, and only it";
    EXPECT_NE(step.value().filter_columns, Step::kAllColumns);
}

TEST_F(StepCompileTest, CompileWhereGivesUpItsMaskToASubquery) {
    // A sub-chain's correlation can reach any column of the outer row and
    // reads it through the frame, which no residual mask describes. The
    // gate is structural, and this is the shape that would otherwise hand
    // a correlated inner step a slot nobody decoded.
    auto parsed = parser::Parse(
        "UPDATE acct SET name = 'x' WHERE id IN (SELECT trade.acct_id FROM trade "
        "WHERE trade.sym = acct.name)");
    ASSERT_TRUE(parsed.ok()) << parsed.status().message();
    const auto& update = std::get<parser::UpdateStmt>(parsed.value());
    auto oid = boot_->catalog.FindTableOidByName(::kds::catalog::kNamespacePublic, "acct", nullptr);
    ASSERT_TRUE(oid.ok());
    auto access = boot_->catalog.InitTableAccess(oid.value());
    ASSERT_TRUE(access.ok());

    auto step = CompileWhere(boot_->catalog, *access.value(), "acct", update.where,
                             update.where_dropped);
    ASSERT_TRUE(step.ok()) << step.status().message();
    ASSERT_FALSE(step.value().sub_chains.empty());
    EXPECT_EQ(step.value().filter_columns, Step::kAllColumns)
        << "a step carrying a sub-chain is unmaskable";
}

TEST_F(StepCompileTest, CompileWhereGivesUpItsMaskOnAWideRelation) {
    // The same bound the SELECT path has: a uint64 mask cannot name column
    // 64, so a partial decode there would leave the tail holding the
    // previous row's values.
    std::string sql = "CREATE TABLE wide_upd (id int64";
    for (int i = 1; i < 70; ++i) sql += ", c" + std::to_string(i) + " int64";
    sql += ")";
    Create(sql);

    auto parsed = parser::Parse("UPDATE wide_upd SET c1 = 1 WHERE c2 = 2");
    ASSERT_TRUE(parsed.ok()) << parsed.status().message();
    const auto& update = std::get<parser::UpdateStmt>(parsed.value());
    auto oid = boot_->catalog.FindTableOidByName(::kds::catalog::kNamespacePublic, "wide_upd", nullptr);
    ASSERT_TRUE(oid.ok());
    auto access = boot_->catalog.InitTableAccess(oid.value());
    ASSERT_TRUE(access.ok());

    auto step = CompileWhere(boot_->catalog, *access.value(), "wide_upd", update.where,
                             update.where_dropped);
    ASSERT_TRUE(step.ok()) << step.status().message();
    EXPECT_EQ(step.value().filter_columns, Step::kAllColumns);
}

TEST_F(StepCompileTest, ADefaultConstructedStepDecodesEverything) {
    // The zero-initialised default is the *opposite* of the mask, on
    // purpose: a Step built by anything other than the compiler is slow
    // rather than wrong.
    const Step fresh;
    EXPECT_EQ(fresh.read_columns, Step::kAllColumns);
    EXPECT_EQ(fresh.filter_columns, Step::kAllColumns);
}

// ---- The pagination tail (spec I11, V09; the sort is OB3) -----------------
//
// `limit`/`offset` ride the chain for the dispatcher's emission quota, and
// since OB3 the resolved `ORDER BY` keys ride it too, for the dispatcher's
// sort. The one form that still does not is the one V09 was written for:
// a single ascending key on the driving relation's tuple key names the order the
// chain already emits, so the compiler *elides* it and the statement pays
// nothing.

TEST_F(StepCompileTest, LimitAndOffsetSurviveCompilation) {
    const StepChain chain = MustCompile("SELECT name FROM acct LIMIT 3 OFFSET 1");
    ASSERT_TRUE(chain.limit.has_value());
    EXPECT_EQ(chain.limit.value(), 3u);
    EXPECT_EQ(chain.offset, 1u);
}

TEST_F(StepCompileTest, AChainWithoutATailCarriesNone) {
    const StepChain chain = MustCompile("SELECT name FROM acct");
    EXPECT_FALSE(chain.limit.has_value());
    EXPECT_EQ(chain.offset, 0u);
}

// AG1's argument, applied to the quota: the tail must change nothing the
// executor reads. Steps, kinds, keys and residuals are the unlimited
// twin's, so every property already proved of the chain - trail trust,
// probe equivalence, access statistics - holds for a limited statement
// with no new proof.
TEST_F(StepCompileTest, TheTailChangesNoStep) {
    const StepChain plain = MustCompile("SELECT name FROM acct WHERE id = 7");
    const StepChain limited =
        MustCompile("SELECT name FROM acct WHERE id = 7 ORDER BY id LIMIT 1");
    ASSERT_EQ(limited.steps.size(), plain.steps.size());
    EXPECT_EQ(limited.steps[0].kind, plain.steps[0].kind);
    EXPECT_EQ(limited.steps[0].residual.size(), plain.steps[0].residual.size());
    EXPECT_EQ(limited.steps[0].key.has_value(), plain.steps[0].key.has_value());
    EXPECT_EQ(limited.klass, plain.klass);
}

// The elision, and the whole reason it is worth having: the statement that
// V09 accepted compiles to no sort at all, so its cost is unchanged rather
// than merely small.
TEST_F(StepCompileTest, OrderByTheTupleKeyIsElidedNotSorted) {
    const StepChain chain = MustCompile("SELECT name FROM acct ORDER BY id");
    ASSERT_EQ(chain.steps.size(), 1u);
    EXPECT_EQ(chain.steps[0].kind, AccessKind::kScan);
    EXPECT_FALSE(chain.sorted());
}

TEST_F(StepCompileTest, OrderByTheQualifiedTupleKeyOfTheDrivingRelationIsElided) {
    const StepChain chain = MustCompile(
        "SELECT a.name, t.sym FROM acct AS a JOIN trade AS t ON t.acct_id = a.id "
        "ORDER BY a.id LIMIT 5");
    ASSERT_EQ(chain.steps.size(), 2u);
    ASSERT_TRUE(chain.limit.has_value());
    EXPECT_EQ(chain.limit.value(), 5u);
    EXPECT_FALSE(chain.sorted());
}

// ...and the elision is exactly that narrow. Descending on the same tuple key is
// not an order any chain emits, because every chain links forward only.
TEST_F(StepCompileTest, OrderByTheTupleKeyDescendingIsSorted) {
    const StepChain chain = MustCompile("SELECT name FROM acct ORDER BY id DESC");
    ASSERT_EQ(chain.sort_keys.size(), 1u);
    EXPECT_TRUE(chain.sort_keys[0].descending);
    EXPECT_EQ(chain.sort_keys[0].ref.col_pos, 0u);
}

TEST_F(StepCompileTest, OrderByANonTupleKeyColumnCompilesToASortKey) {
    const StepChain chain = MustCompile("SELECT name FROM acct ORDER BY name");
    ASSERT_EQ(chain.sort_keys.size(), 1u);
    EXPECT_EQ(chain.sort_keys[0].ref.rel_slot, 0u);
    EXPECT_NE(chain.sort_keys[0].ref.col_pos, 0u);
    EXPECT_FALSE(chain.sort_keys[0].descending);
}

// A joined relation's column is orderable: by the time the sink sees a row
// the frame holds every step's values, so which step a key came from costs
// the sort nothing.
TEST_F(StepCompileTest, OrderByAJoinedRelationsColumnResolvesToItsSlot) {
    const StepChain chain = MustCompile(
        "SELECT a.name, t.sym FROM acct AS a JOIN trade AS t ON t.acct_id = a.id "
        "ORDER BY t.sym DESC, a.name");
    ASSERT_EQ(chain.sort_keys.size(), 2u);
    EXPECT_EQ(chain.sort_keys[0].ref.rel_slot, 1u);
    EXPECT_TRUE(chain.sort_keys[0].descending);
    EXPECT_EQ(chain.sort_keys[1].ref.rel_slot, 0u);
    EXPECT_FALSE(chain.sort_keys[1].descending);
}

// A key must be decoded to be compared, and it is decoded by the step that
// owns it - the one respect in which a sorted chain differs from its
// unsorted twin (OB3).
TEST_F(StepCompileTest, ASortKeyIsAddedToItsOwnStepsReadColumns) {
    const StepChain plain = MustCompile("SELECT name FROM acct");
    const StepChain sorted = MustCompile("SELECT name FROM acct ORDER BY tier");
    ASSERT_EQ(sorted.steps.size(), plain.steps.size());
    EXPECT_EQ(sorted.steps[0].kind, plain.steps[0].kind);
    EXPECT_EQ(sorted.steps[0].residual.size(), plain.steps[0].residual.size());
    EXPECT_EQ(sorted.klass, plain.klass);
    // The ordered-by column is not projected, so it is read only because
    // the sort named it.
    EXPECT_NE(sorted.steps[0].read_columns, plain.steps[0].read_columns);
}

TEST_F(StepCompileTest, OrderByAnUnknownColumnIsAResolutionError) {
    const auto chain = CompileSql("SELECT name FROM acct ORDER BY nope");
    ASSERT_FALSE(chain.ok());
    EXPECT_EQ(chain.status().code(), StatusCode::kInvalidArgument);
}

// ---- The SET list: K-M3's compiler half ---------------------------------
//
// `CompileAssignments` is the other half of an UPDATE's compile, beside
// CompileWhere. The tests below are about the *codes*, not the messages -
// the policy rules.md states, and what a client library reads - and about
// the tuple key's assignment being reported, not refused (KEY-AA-001-S5).

class CompileAssignmentsTest : public StepCompileTest {
protected:
    Status Check(const std::string& sql, std::optional<std::uint32_t>* key_at = nullptr) {
        auto parsed = parser::Parse(sql);
        EXPECT_TRUE(parsed.ok()) << sql << ": " << parsed.status().message();
        if (!parsed.ok()) return parsed.status();
        const auto& up = std::get<parser::UpdateStmt>(parsed.value());

        auto oid = boot_->catalog.FindTableOidByName(::kds::catalog::kNamespacePublic, up.table_name);
        EXPECT_TRUE(oid.ok()) << oid.status().message();
        if (!oid.ok()) return oid.status();

        auto access = boot_->catalog.InitTableAccess(oid.value());
        EXPECT_TRUE(access.ok()) << access.status().message();
        if (!access.ok()) return access.status();
        return CompileAssignments(*access.value(), up.assignments, nullptr, nullptr, key_at);
    }
};

TEST_F(CompileAssignmentsTest, AssigningADeclaredTupleKeyCompilesAndIsReported) {
    // KEY-AA-001-S5 (K2 as restated, `heap-and-tuple.md` §4.1f): a declared
    // tuple key on a btree is assignable, and the compile reports where.
    // The statement is then a key UPDATE, which the dispatcher holds to the
    // one row its WHERE names by the key (`KeyUpdateNamesOneRow`).
    const std::string sql = "UPDATE acct SET id = 99";
    std::optional<std::uint32_t> key_at;
    const Status s = Check(sql, &key_at);
    ASSERT_TRUE(s.ok()) << s.message();
    ASSERT_TRUE(key_at.has_value());
    EXPECT_EQ(*key_at, sql.find("id = 99"));
}

TEST_F(CompileAssignmentsTest, TheTupleKeyIsReportedWhereverItSitsInTheSetList) {
    // The loop must not stop at the first legal target, and the byte is the
    // key assignment's own.
    const std::string sql = "UPDATE acct SET name = 'x', tier = 'y', id = 99";
    std::optional<std::uint32_t> key_at;
    ASSERT_TRUE(Check(sql, &key_at).ok());
    ASSERT_TRUE(key_at.has_value());
    EXPECT_EQ(*key_at, sql.find("id = 99"));
}

TEST_F(CompileAssignmentsTest, ASetListThatNamesNoKeyReportsNone) {
    // The control: a stale value in the out-parameter is cleared.
    std::optional<std::uint32_t> key_at = 7;
    ASSERT_TRUE(Check("UPDATE acct SET name = 'x'", &key_at).ok());
    EXPECT_FALSE(key_at.has_value());
}

TEST_F(CompileAssignmentsTest, AnUnknownColumnIsInvalidArgumentAndCarriesItsByte) {
    const std::string sql = "UPDATE acct SET nope = 1";
    const Status s = Check(sql);
    ASSERT_FALSE(s.ok());
    EXPECT_EQ(s.code(), StatusCode::kInvalidArgument) << s.message();
    EXPECT_NE(s.message().find("at byte " + std::to_string(sql.find("nope"))), std::string::npos)
        << s.message();
}

TEST_F(CompileAssignmentsTest, AnOrdinarySetListCompiles) {
    // The control. Without it every assertion above would pass against a
    // function that refused everything.
    EXPECT_TRUE(Check("UPDATE acct SET name = 'x', tier = 'y'").ok());
}

TEST_F(CompileAssignmentsTest, AColumnAssignedTwiceIsInvalidAndNamesTheSecondByte) {
    // BJ-R2, and the live foreign-key bypass it closes: the hoist paired the
    // first assignment and the write kept the last. Refused, not last-wins.
    const std::string sql = "UPDATE acct SET name = 'x', tier = 'y', name = 'z'";
    const Status s = Check(sql);
    ASSERT_FALSE(s.ok());
    EXPECT_EQ(s.code(), StatusCode::kInvalidArgument) << s.message();
    EXPECT_NE(s.message().find("at byte " + std::to_string(sql.rfind("name"))),
              std::string::npos)
        << s.message();
}

TEST_F(CompileAssignmentsTest, ATupleKeyNamedOnAnotherRelationIsNotThisRelationsTupleKey) {
    // `acct_id` is trade's second column and an ordinary field. Nothing
    // about the *name* is what makes a column refusable - position 0 is.
    EXPECT_TRUE(Check("UPDATE trade SET acct_id = 3").ok());
}

// ---- The key set (CU) -------------------------------------------------------

TEST_F(StepCompileTest, AListOnTheTupleKeyIsAKeySetOnTheLookupKind) {
    const StepChain chain = MustCompile("SELECT * FROM acct WHERE id IN (9, 2, 9, -1, 5, 2)");
    ASSERT_EQ(chain.steps.size(), 1u);
    const Step& step = chain.steps[0];
    // The single-value kind, with no single key (CU-Q1).
    EXPECT_EQ(step.kind, AccessKind::kLookup);
    EXPECT_FALSE(step.key.has_value());
    ASSERT_TRUE(step.key_set.has_value());
    // The conjunct stays where it was, whole (CU-R1).
    ASSERT_EQ(step.bool_residual.size(), 1u);
    EXPECT_EQ(step.key_set->conjunct, 0u);
    EXPECT_EQ(step.bool_residual[0].children.size(), 6u);
    // Ascending, distinct, the negative item left out; each names the first
    // leaf that wrote it (CU-Q9).
    ASSERT_EQ(step.key_set->items.size(), 3u);
    EXPECT_EQ(step.key_set->items[0].key, 2u);
    EXPECT_EQ(step.key_set->items[0].leaf, 1u);
    EXPECT_EQ(step.key_set->items[1].key, 5u);
    EXPECT_EQ(step.key_set->items[1].leaf, 4u);
    EXPECT_EQ(step.key_set->items[2].key, 9u);
    EXPECT_EQ(step.key_set->items[2].leaf, 0u);
    // What it was assigned for is still the tuple key.
    ASSERT_EQ(step.access_columns.size(), 1u);
    EXPECT_EQ(step.access_columns[0], 0);
}

// CU-Q4 and CU-Q6: the two readers that took `kLookup` to mean one row.
TEST_F(StepCompileTest, AKeySetIsASearchAndAStepChainSelect) {
    const StepChain chain = MustCompile("SELECT * FROM acct WHERE id = 2 OR id = 5");
    ASSERT_EQ(chain.steps.size(), 1u);
    ASSERT_TRUE(chain.steps[0].key_set.has_value());
    EXPECT_TRUE(IsTrailReplayableKind(chain.steps[0].kind)) << "the kind's line is unmoved";
    EXPECT_FALSE(IsTrailReplayable(chain.steps[0])) << "a set step records and replays no trail";
    EXPECT_FALSE(HasReplayableStep(chain));
    EXPECT_EQ(chain.klass, StatementClass::kJoinSelect);

    const StepChain point = MustCompile("SELECT * FROM acct WHERE id = 2");
    EXPECT_TRUE(IsTrailReplayable(point.steps[0]));
    EXPECT_EQ(point.klass, StatementClass::kPointSelect);
}

// CU-Q9: asking one leaf of an `OR` first changes what is evaluated first
// and never the answer. A row a key set finds always passes the leaf its
// descent was made for, so the fall-through is reachable only here.
TEST_F(StepCompileTest, AskingOneLeafFirstNeverChangesAConjunctsAnswer) {
    // One int64 column, the tuple key, as `Create` builds it.
    auto type_row = boot_->catalog.ResolveTypeByName("int64");
    ASSERT_TRUE(type_row.ok());
    catalog::SysColumnRow row{};
    catalog::SetName(row.name, "id");
    row.type_val = type_row.value().type_val;
    row.len = type_row.value().len;
    row.notnull = true;
    catalog::Schema schema;
    schema.columns.push_back(row);
    const std::vector<const catalog::Schema*> schemas = {&schema};
    ChainFrame frame;
    frame.Open(schemas, nullptr);

    const StepChain list = MustCompile("SELECT * FROM acct WHERE id = 2 OR id = 5 OR id = 9");
    const StepChain negated = MustCompile("SELECT * FROM acct WHERE NOT (id BETWEEN 2 AND 5)");
    ASSERT_EQ(list.steps[0].bool_residual.size(), 1u);
    ASSERT_EQ(negated.steps[0].bool_residual.size(), 1u);

    const auto answer = [&](const StepChain& chain, std::optional<std::int64_t> id,
                            const BoolLeafFirst* first) {
        parser::AstValue value;
        if (id.has_value()) {
            value.type = parser::ValueType::kInt;
            value.int_val = *id;
        }
        frame.SlotsFor(0)[0] = value;
        auto matched =
            EvaluateBoolConjuncts(schemas, chain.steps[0].bool_residual, frame, nullptr, first);
        EXPECT_TRUE(matched.ok()) << matched.status().message();
        return matched.ok() && matched.value();
    };

    for (const std::optional<std::int64_t> id :
         {std::optional<std::int64_t>(2), std::optional<std::int64_t>(5),
          std::optional<std::int64_t>(9), std::optional<std::int64_t>(7),
          std::optional<std::int64_t>()}) {
        const bool plain = answer(list, id, nullptr);
        EXPECT_EQ(plain, id.has_value() && (*id == 2 || *id == 5 || *id == 9));
        // Every leaf asked first, the true one and the false ones; a leaf
        // past the end and a conjunct that is not there are not asked.
        for (const std::uint32_t leaf : {0u, 1u, 2u, 99u}) {
            const BoolLeafFirst first{0, leaf};
            EXPECT_EQ(answer(list, id, &first), plain) << "leaf " << leaf;
        }
        const BoolLeafFirst elsewhere{1, 0};
        EXPECT_EQ(answer(list, id, &elsewhere), plain);
        // Only an `OR` root takes it: under `NOT` a true child is a false
        // conjunct, and asking it first must not pass the row.
        const BoolLeafFirst under_not{0, 0};
        EXPECT_EQ(answer(negated, id, &under_not), answer(negated, id, nullptr));
    }
    EXPECT_FALSE(answer(negated, 2, nullptr));
    EXPECT_TRUE(answer(negated, 7, nullptr));
}

TEST_F(StepCompileTest, AnOrThatIsNotALiteralListOnTheTupleKeyIsNoKeySet) {
    for (const char* sql : {
             "SELECT * FROM acct WHERE id = 2 OR name = 'x'",
             "SELECT * FROM acct WHERE id = 2 OR id > 5",
             "SELECT * FROM acct WHERE (id = 2 OR id = 5) OR id = 9",
             "SELECT * FROM acct WHERE NOT (id = 2 OR id = 5)",
             "SELECT * FROM acct WHERE id IN (-1, NULL)",
             "SELECT * FROM acct WHERE name IN ('a', 'b')",
         }) {
        const StepChain chain = MustCompile(sql);
        ASSERT_EQ(chain.steps.size(), 1u) << sql;
        EXPECT_FALSE(chain.steps[0].key_set.has_value()) << sql;
        EXPECT_NE(chain.steps[0].kind, AccessKind::kLookup) << sql;
    }
}

}  // namespace
}  // namespace kds::exec
