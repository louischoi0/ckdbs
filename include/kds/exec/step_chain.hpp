#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "kds/base/cold_box.hpp"
#include "kds/base/status.hpp"
#include "kds/catalog/oid.hpp"
#include "kds/exec/functions.hpp"
#include "kds/exec/index_key.hpp"
#include "kds/parser/ast.hpp"
#include "kds/stats/plan_key.hpp"
#include "kds/storage/keystone.hpp"

// The compiled form of a SELECT-class statement: an ordered list of steps,
// each reading one relation with one access kind (docs/spec/parser-v2.md §1).
//
// ---- Why a chain, and why written order --------------------------------
//
// The chain's order is execution order. Since CB-S2 the join planner chooses
// it for an inner-join block (`join_order.hpp`, parser-v2.md I12) from the
// statement's shape and the catalog alone, so a repeated query pattern still
// executes the same way every time - which is what makes a recorded
// Waystone trail replayable at all. No decorrelation rewrite exists.
//
// ---- The step-kind table IS the trust model ----------------------------
//
// `AccessKind` is not an executor implementation note. It is simultaneously
// the executor's probe strategy and Waystone's lookup/search line
// (docs/spec/waystone-concpets.md §2), deliberately one decision with two
// consumers rather than two that can drift apart:
//
//   kLookup / kProbe   tuple-key-equality descent. **Trail-replayable** -
//                      completeness follows from tuple key uniqueness, so a
//                      recorded location can replace the descent.
//   kScan / kRange     a search. **Never replayable.** A stored set that
//                      is missing a row inserted since it was recorded is
//                      wrong in a way no per-tuple validation can detect,
//                      because absence has no witness (invariant 9). A
//                      trail may prefetch for these and nothing more.
//
// A step is kLookup/kProbe **iff** its equality binds the relation's first
// schema column - the Keystone tuple key, the only column a lookup can address
// (invariant 11). Any other column, however selective, is a scan.
//
// ---- No identifiers past this point ------------------------------------
//
// A compiled chain carries no column or relation *names*. Resolution
// happens once, here, against the catalog; execution indexes. That is why
// `ColumnRef` is three integers and why `StepPredicate` holds one - a name
// on an execute path means a string compare per row per predicate, and in
// a multi-relation world it also means an unknown column silently reads as
// "no match" instead of an error.

namespace kds::exec {

// An expression Cabin's compiled key function (cabin_expr.hpp), held by
// `CabinProbe::f`.
struct CompiledCabinExpr;

// A resolved reference to one column of one relation.
//
// `up` is a de Bruijn level: 0 is the chain this reference appears in, 1
// its parent, and so on. It maps one-to-one onto the execute-time frame
// stack, which is what lets a predicate be independent of which sub-chain
// it landed in.
struct ColumnRef {
    std::uint16_t up = 0;
    std::uint16_t rel_slot = 0;  // step index within that chain
    std::uint16_t col_pos = 0;   // index into that relation's schema columns

    bool operator==(const ColumnRef&) const = default;
};

// Whether a step reads its relation by tuple key descent or by walking it.
// Written in the order of the table in docs/spec/parser-v2.md §1.
enum class AccessKind : std::uint8_t {
    // tuple key equality against a value known before the chain runs.
    kLookup,
    // tuple key equality against a value produced by an earlier step or by an
    // enclosing chain's row.
    kProbe,
    // tuple key range through the leaf chain, from a low and a high bound
    // on the relation's tuple key: `BETWEEN`, `>=`/`<=`, or with a strict
    // `>`/`<` end, which ranks last (`TupleKeyRangeOf`, step_compiler.cpp).
    kRange,
    // An equality against a literal on a non-tuple-key column that carries a
    // **Cabin** (docs/spec/cabin.md): a probe of the Cabin's observed set,
    // falling back to the walk below when the value has not been observed.
    //
    // The third trust class, and the only kind here that is neither a tuple key
    // descent nor a walk. A Cabin is **authoritative for observed values**:
    // its entry set for an observed value is a superset of the qualifying
    // tuple keys, and the read subtracts the surplus by re-checking visibility and
    // the key equality. So an observed value's *empty* set is an
    // authoritative "no rows" - which nothing else in this enum can say
    // about a non-tuple-key predicate.
    //
    // Whether a column has a Cabin is **catalog** state, so the plan stays
    // `f(shape, catalog)` and nothing about the data influences it. Whether
    // a *value* has been observed is runtime state, and it steers only the
    // branch taken inside this kind, never the kind itself.
    kCabinProbe,
    // An equality on a **prefix of a secondary index's key**
    // (docs/spec/index.md §8): descend the index, walk its entries while the
    // prefix matches, resolve each tuple key through the clustered tree.
    //
    // The second entry in the first trust class: an index is authoritative
    // for **every** key value, where a Cabin is authoritative only for the
    // ones queries have observed. So it is tried ahead of `kCabinProbe`,
    // which is tried ahead of `kFilterScan`, and each is the reason the next
    // one is not needed.
    //
    // Like every kind here it is **catalog** state - which columns carry an
    // index - so the plan stays `f(shape, catalog)` and no property of the
    // data influences it.
    kIndexProbe,
    // The same, narrowed further by an inclusive range on the key column
    // after the matched equality prefix - or a range on the first key column
    // with no equality before it.
    //
    // **Executes identically to `kIndexProbe`**: both walk the entries
    // between two encoded bounds, and the compiler has already written both
    // bounds into `IndexProbe`. The split is a *statistics* distinction, the
    // same one `kFilterScan` draws against `kScan` - an equality names a
    // point the workload asked for, a range names a span - and if a branch
    // between them ever appears in the executor, the "same rows either way"
    // tests are what should stop it.
    kIndexRange,
    // A walk **driven by a filter**: at least one equality against a
    // literal on a non-tuple-key column with no index.
    //
    // Split out of kScan because the two are identical in cost today and
    // completely different as a signal. A `kScan` is a statement that
    // asked for everything; a `kFilterScan` is a statement that asked for
    // a few rows and had to read all of them to find out which - which is
    // exactly the shape `SHOW ACCESS` reports apart
    // (`docs/spec/heap-and-tuple.md` §7), and which an index would fix.
    //
    // It is **not** a promise that anything is faster. Both walk the whole
    // relation; only the statistics can tell them apart.
    kFilterScan,
    // Everything else: walk the relation, filtering by whatever residual
    // it carries - or by nothing at all.
    kScan,
    // **An `OR` whose every branch a structure serves** (`UnionBranch`,
    // docs/spec/index.md §8b): the branches' tuple keys collected from
    // several indexes and the tuple key, made distinct, sorted, and each
    // resolved once. A kind of its own because no one structure served it.
    // Appended: `stats::AccessStats` keeps a kind as its number.
    kIndexUnion,
};

// True for the kinds a Waystone trail may replace outright. The one place
// this line is drawn, so the executor and the recorder cannot disagree
// about it.
//
// **Unchanged by kRange and kFilterScan**, deliberately. Both are searches:
// a range's completeness comes from the walk, not from a stored set, and a
// filter scan's from reading every row. Invariant 9 lets a trail replace a
// lookup and never a search, so adding a search-class kind cannot move this
// line - which is what made both safe to add without touching Waystone.
//
// **Unchanged by kCabinProbe too, and that one is worth stating.** A Cabin
// *is* authoritative, so it is tempting to read this line as "authoritative
// versus advisory" and let a trail replace a cabin probe. It is not: the
// line invariant 9 draws is **lookup versus search**, and it is drawn there
// because a trail's stored set has no witness for absence - a row inserted
// since it was recorded is missing from it and nothing per-tuple can detect
// that. A Cabin has such a witness (its write hook, spec section 5); a trail
// does not, and does not acquire one by being pointed at a cabined column.
// So a cabin probe stays search-class, and the fact that adding an
// authoritative kind did not move this function is the check that the two
// trust models stayed separate.
//
// **This is the kind's line only.** What a reader of a step asks is
// `IsTrailReplayable(const Step&)`, below `Step`, which also refuses a step
// carrying a key set (CU-Q4); the two have different names so that asking
// the kind where the step was meant does not compile.
constexpr bool IsTrailReplayableKind(AccessKind kind) noexcept {
    return kind == AccessKind::kLookup || kind == AccessKind::kProbe;
}
// **Unchanged by kIndexProbe and kIndexRange either**, and for the reason
// stated above rather than a new one. An index is authoritative, exactly as
// a Cabin is - and invariant 9's line is *lookup versus search*, not
// authoritative versus advisory. An index probe answers with a **set**, and
// a trail's stored set has no witness for a row inserted since it was
// recorded, which no per-tuple validation can detect. So a trail may
// prefetch for an index step and may never replace one.

// Whether a driving step of `kind` emits its rows in tuple key order - the
// premise of eliding `ORDER BY <driving tuple key> ASC`
// (step_compiler.cpp's elision). A walk or range does, page by page; an
// index step sorts its tuple keys back into that order (IX8a); a lookup or
// probe emits one row, and a lookup carrying a key set descends for its
// values in ascending order (`KeySet`). A Cabin probe is excluded by name (BB). **No
// `default`**: a kind added to the enum fails to compile here until it is
// judged, which is the guard a planner that moves any relation onto slot 0
// needs (CC §7).
constexpr bool EmitsTupleKeyOrder(AccessKind kind) noexcept {
    switch (kind) {
        case AccessKind::kLookup:
        case AccessKind::kProbe:
        case AccessKind::kRange:
        case AccessKind::kIndexProbe:
        case AccessKind::kIndexRange:
        case AccessKind::kFilterScan:
        case AccessKind::kScan:
        case AccessKind::kIndexUnion:
            return true;
        case AccessKind::kCabinProbe:
            return false;
    }
    return false;
}

// The order a driving step emits in when a statement's `ORDER BY` rests on
// it (CV, `instructions/v3.4.0/workorder-cv-ordered-index-walk.md`). An
// annotation, never a kind: the step keeps its kind, its residual and its
// statistics, and a step left at `kAny` emits as it always did.
//
//   kTupleKeyBackward  a walk or range of the clustered tree, read from its
//                      high end down: `ORDER BY <tuple key> DESC` (O2); or
//                      an index union resolving its keys from the high end,
//                      whose decline is that walk
//   kIndexKeyForward   an index step walked in entry order - key, then
//                      tuple key - resolving as it goes, instead of IX8a's
//                      sort back into tuple key order: `ORDER BY` the index
//                      keys after its prefix (O1)
//   kIndexKeyBackward  the same from the high end down, ties by descending
//                      tuple key (CV-Q4 (a)): `ORDER BY` those keys `DESC`
//                      (O3)
//   kIndexKeyStream    entries resolved as they are read, a bounded batch at
//                      a time, where a few rows end the step
//                      (PLAN-AG-001, `index.md` IX8d): a `LIMIT` with no
//                      `ORDER BY` over an index pinned whole, or a sub-chain
//                      that stops at a row. **No sort rests on it**: the rows
//                      are the collection's, each tuple key resolved once,
//                      and its decline is the plain walk
//
// Ascending tuple key order needs no annotation: every kind
// `EmitsTupleKeyOrder` lists already emits it.
enum class EmitOrder : std::uint8_t {
    kAny = 0,
    kTupleKeyBackward,
    kIndexKeyForward,
    kIndexKeyBackward,
    kIndexKeyStream,
};

// Whether a step walks its index in its order for an elided `ORDER BY`: the
// orders that owe CV-R2's key check. A stream owes none.
constexpr bool IsIndexOrder(EmitOrder order) noexcept {
    return order == EmitOrder::kIndexKeyForward || order == EmitOrder::kIndexKeyBackward;
}

// The inclusive tuple key bounds a kRange step walks between.
//
// A **hint on top of the residual**, never a replacement for it: the
// conjuncts the bounds came from (`>= low`, `<= high`, or a strict `>`/`<`
// one key outside them) stay in
// `Step::residual` exactly as a lookup's equality does. That is what keeps
// "downgrading any step to a plain kScan cannot change the result" true,
// and it is the property invariant 9's fall-through and the
// scan/probe equivalence tests both rest on.
struct RangeBounds {
    std::uint64_t low = 0;
    std::uint64_t high = 0;
};

// One correlated column of an index probe's prefix (EB-S2,
// `Step::index_key_from`): the key column's position in the index, and the
// earlier step's or enclosing chain's column its value is read from.
struct IndexKeyFrom {
    std::uint8_t at = 0;
    ColumnRef from;
};

// What a kCabinProbe step probes: which Cabin, and with which value.
//
// A **hint on top of the residual**, exactly as RangeBounds is. The equality
// this was derived from stays in `Step::residual`, so downgrading the step
// to a plain kScan still cannot change the result - and here that property
// is doing more work than it does for a range. It is what lets the read path
// serve a *superset* entry set and subtract the surplus by re-filtering: the
// key re-check spec section 4 requires is not extra code, it is the residual
// the compiler already attached.
struct CabinProbe {
    // The `sys.cabins` row's `cabin_id`. Resolved at compile time, so no
    // execute path ever asks the catalog which Cabin a column has.
    std::uint64_t cabin_id = 0;

    // The cabined column's schema position, for the access statistics and
    // for re-deriving the probe value from a decoded row on the write path.
    // An expression Cabin's first input (`f` below).
    std::uint16_t col_pos = 0;

    // An **expression or predicate** Cabin's key function (AQ-R5, R6): set,
    // the step probes `F(row) = value` and the recording walk compares `F` on
    // each row; null, it is a column Cabin and compares `col_pos`. The
    // conjuncts the probe was derived from stay in `Step::residual` and
    // `Step::fn_residual` and re-check every served row.
    std::shared_ptr<const CompiledCabinExpr> f;

    // **Cover** (AQ-R8): the closed interval of `F`'s keys a range of its
    // argument maps to - a `DATE(ts)` Cabin's days for `ts` bounded on both
    // sides. Set, the step is served from the union of those keys' sets, all
    // observed or none (a walk); `value` is unused. The bounds stay in
    // `Step::residual` and re-check every served row.
    std::optional<std::pair<std::int64_t, std::int64_t>> cover;

    // The value being probed for, when the equality binds a literal.
    // Unused when `key_from` below is set.
    parser::AstValue value;

    // The correlated form (docs/spec/cabin.md §4a): the probed value is an
    // *earlier step's* or an enclosing chain's column - a join key - read
    // from the frame per outer row. The outer row is fixed for the whole
    // of this step's execution, so the value is stable exactly as long as
    // a probe or a recording needs it. This is the shape v1 deliberately
    // did not emit.
    std::optional<ColumnRef> key_from;

    // Whether an operator declared this Cabin - `CREATE CABIN`, or a
    // `CABIN` clause on the column at CREATE TABLE - as opposed to the
    // engine having created it on its own judgement.
    //
    // It decides **when a value becomes observed**: n=1 for a declared
    // Cabin, n=2 for an auto one. Exactly the rule `TrailRecorder` already
    // applies to patterns, and the same argument - a declaration *is* the
    // evidence that waiting exists to gather, so asking traffic to prove it
    // again asks a question that was answered.
    //
    // **Only for the literal shape** (cabin.md §4a, amended CB14). The
    // argument above is about a value the operator *named*; the correlated
    // form above probes a value per outer row that nobody named, so it takes
    // `n = 2` whatever this says. `key_from.has_value()` is the test, and
    // `RunCabinStep` is the one place that makes it.
    bool declared = false;

    // Whether the cabin optimizer owns this Cabin (`kCabinOriginAuto` -
    // the promotion pipeline, workplan PHY04). Read by exactly one
    // consumer, the plan printer, so ANALYZE can mark an
    // optimizer-managed probe (PO9): an operator reading a plan needs to
    // know whether the structure serving it is one they declared or one
    // the engine may drop on its own judgement. Not `!declared`, because
    // a legacy unset origin is neither.
    bool managed = false;
};

// What a kIndexProbe / kIndexRange step reads, resolved at compile time.
//
// A **hint on top of the residual**, exactly as `RangeBounds` and
// `CabinProbe` are: the equalities and bounds this was derived from stay in
// `Step::residual`, so downgrading the step to a plain kScan still cannot
// change the result. Here that property carries the whole trust argument -
// an index's entry set for a key is a *superset* of the qualifying visible
// tuple keys (docs/spec/index.md §1), and the surplus is subtracted by re-checking
// the predicate against the resolved version. That re-check is not extra
// code; it is the residual the compiler already attached.
struct IndexProbe {
    catalog::Oid index_oid = 0;

    // The tree. Copied off the cached `TableAccess::IndexRef`, which is the
    // one field on that struct a split can move - and it is republished in
    // place rather than by invalidation (index.md §12a), so a chain
    // compiled before a split still names a page that is *a* page of the
    // tree. IX11 re-reads it from the catalog rather than trusting this
    // across a write.
    PageId root_page_id = kInvalidPageId;
    std::uint16_t key_width = 0;
    std::uint16_t entry_width = 0;

    // How many leading key columns the statement pinned by equality, and
    // whether a range on the next one narrows it further. Together they are
    // what separates the two kinds - and nothing else does.
    std::uint8_t eq_prefix = 0;
    bool ranged = false;

    // **An index entered without its leading column** (`INDEX (SKIP)`,
    // PLAN-AG-001, index.md IX8f): that column's encoded width, 0 on every
    // probe a plan did not ask this of. `eq_prefix` then counts the leading
    // column too, which no conjunct pins, and `low` and `high` hold padding in
    // its bytes: the step walks once for each value it finds there.
    std::uint16_t skip_width = 0;

    // The inclusive sort-key bounds the walk runs between, both a whole
    // entry's `entry_width` bytes.
    //
    // **Encoded here, at compile time.** Coercion is a compile-time act
    // (docs/spec/types.md §3.1) and so is the encoding that follows it, so
    // no per-row key building happens on the read path. `low` pads the
    // unpinned tail with 0x00 and `high` with 0xFF, which are the true
    // bounds because a key column's leading discriminator byte is 1 for
    // every value that exists (storage/index/index_page.hpp).
    std::vector<std::byte> low;
    std::vector<std::byte> high;

    // The index's key columns in declared order.
    std::vector<std::uint16_t> key_cols;

    // The conjuncts on key columns that the bounds do not hold already, each
    // asked of an entry before its row is fetched (index.md §7). A union
    // branch's are its own conjuncts' and the step's.
    std::vector<EntryTest> entry_tests;

    // The correlated form (docs/spec/index.md §8a) is `Step::index_key_from`,
    // held on the step's cold side so this struct, which sits among the hot
    // fields, keeps its size (EB's close).
};

// ---- The index union (PLAN-AD-001) ----------------------------------------
//
// One branch of the `OR` a kIndexUnion step serves, and the one structure its
// tuple keys are collected from: `keys` as written, a btree's leaves over
// `range`, or `index`'s entries. A branch with none of the three names no row
// at these values and collects nothing.
//
// **A hint on top of the residual**, as every probe is: the `OR` stays in
// `Step::bool_residual` whole and each row is tested against it, so a branch
// collects a superset of its rows and a step downgraded to a walk answers the
// same. The branches share one seen set `[quiet-wrong]`: an entry one branch's
// index left behind may name a row that passes by another's.
struct UnionBranch {
    std::vector<std::uint64_t> keys;
    std::optional<RangeBounds> range;
    std::optional<IndexProbe> index;
    // `index`'s bounds once per value where a value list fills one of its
    // prefix columns (`KeySet::bounds`); empty: the probe's own `low`, `high`.
    std::vector<std::byte> bounds;
};

// The most branches a union takes; an `OR` of more is walked. Provisional
// (PLAN-AD-001-Q8): each is a descent, and no statement with more is known.
inline constexpr std::size_t kMaxUnionBranches = 8;
// The most a union reads before its first row - an entry, a leaf's slot, a
// pair of bounds or a tuple key asked for, one each. Past it the collection is
// dropped and the step walks, so a wide branch costs a bounded collection
// beside the walk it would have been. Set by the smallest relation it has to
// suit: at 8,192 a statement past it cost 1.2 times its walk of 20,000 rows
// (docs/spec/index.md §8b).
inline constexpr std::size_t kMaxUnionReads = 4096;
// The bits a branch's number takes below a tuple key (invariant 7) in
// the union's sort.
inline constexpr unsigned kUnionBranchBits = 3;
static_assert(kMaxUnionBranches <= std::size_t{1} << kUnionBranchBits);
static_assert(kKeystoneIdBits + kUnionBranchBits <= 64);

// The refusal of an index entry whose tuple key no row can carry, asked
// before a pack below the key would shift its top bits out unseen.
inline Status IndexEntryPastTheIdSpace() {
    return Status::Corruption("an index entry names a tuple key wider than " +
                              std::to_string(kKeystoneIdBits) + " bits");
}

// The most values of its leading column an `INDEX (SKIP)` step with no `CAP`
// seeks before it walks its relation instead (PLAN-AG-001-Q9): it bounds what a
// wrong belief about that column costs, and not the rows looked up.
inline constexpr std::size_t kMaxSkipValues = 1024;

// The walked-join annotation (docs/spec/join-inner-build.md §5): the
// statement-local inner build's compile half.
//
// **An annotation on a kScan or a correlated kCabinProbe, never a kind.**
// Set on a kScan when every structure arm declined and the step's residual
// still binds an own column by equality to an earlier step's or an
// enclosing chain's column - the walked-join shape, the one the ladder had
// no answer for. Set on the correlated Cabin probe as **its miss's
// fallback** (DQ, spec §5a): the build arm's annotation for the step, read
// only on a miss that records nothing. The kind is what it
// was, so trails, access statistics and every kind-switch downstream are
// untouched by construction. An executor that ignores it wholesale answers
// identically: the correlated conjunct stays in `Step::residual`, which is
// the same downgrade-safety every other access hint has.
//
// What makes one build serve every outer row: `TupleKeyBound` accepts literals
// only, so no scan bound varies per outer row - the walk of an annotated
// step is always the full relation, and one walk's map answers every later
// key (spec §5).
struct BuildKey {
    // The own join column's schema position - what the map is keyed on.
    std::uint16_t col_pos = 0;

    // The outer source, read from the frame per outer row: an earlier
    // step's or an enclosing chain's column - the same `key_from` shape
    // both correlated probes carry.
    ColumnRef key_from;

    // Where in `Step::residual` the correlated conjunct sits, so the build
    // can bucket rows on every *other* conjunct (the non-correlated
    // residual) and the probe can re-evaluate the full list.
    std::uint16_t residual_pos = 0;
};

// The right-hand side of a compiled predicate: a value the statement
// wrote, or another column.
enum class OperandKind : std::uint8_t { kLiteral, kColumn };

struct Operand {
    OperandKind kind = OperandKind::kLiteral;
    parser::AstValue literal;  // kLiteral
    ColumnRef column;          // kColumn
};

// One conjunct, evaluated on a located row. `lhs` is always a column:
// the grammar has no expression on the left (spec I10).
struct StepPredicate {
    ColumnRef lhs;
    parser::CompareOp op = parser::CompareOp::kEq;
    Operand rhs;

    // True for a conjunct the compiler derived, by equality propagation or
    // from an `OR`'s branches (docs/spec/parser-v2.md §5), rather than one the
    // client wrote. Execution ignores it; the consumer is diagnostic
    // truthfulness - ANALYZE marks the line, so a plan never shows a predicate
    // the client cannot find in their text.
    bool derived = false;

    // `IS NULL` on a `NOT NULL` column: true of no row (`EmptyBy`).
    bool never = false;

    // Of a flat conjunct: an `OR`'s branches gave it, or it was carried from
    // one they gave, and it opens an arm only where the written ones open none
    // (`TakeDrawn`, step_compiler.cpp). Of a boolean conjunct's leaf: the flat
    // conjuncts imply it, so the join planner prices it there alone.
    bool drawn = false;

    // The bits `lhs`'s primary key column is bounded to, where the conjunct
    // compares it with a literal; 0 for no bound (`SysColumnRow::key_bits`).
    // `EmptyBy` judges the literal as it stands by it. **The bound and never a
    // verdict is kept** `[quiet-wrong]`: a kept step takes a new literal at
    // each execution (KEY-AB-001-R6).
    std::uint8_t key_bits = 0;

    // Where a report of this conjunct points: its literal, an `IS [NOT] NULL`'s
    // column, or the view reference that spliced it in.
    std::uint32_t byte_offset = 0;
};

// The conjuncts that leave a block no row, by their bytes in the statement
// (`EmptyBy`, step_compiler.hpp): two that exclude one another, or one alone,
// named twice.
struct EmptyConjuncts {
    std::uint32_t first = 0;
    std::uint32_t second = 0;
};

// ---- The function conjunct (AP-S4) ---------------------------------------
//
// A comparison with a function call on a side: `DATE(ts) = '2026-10-02'`,
// `ts < NOW()` (workorder-ap-function-catalog-fetch-id.md AP-R4, §1.7).
//
// **A residual kind of its own, and the whole of its safety is that.** A
// dozen compiler readers take a `StepPredicate` as `col op value` and turn
// it into a tuple key bound, an index bound, a Cabin probe, a join key or a
// `BuildKey` (step_compiler.cpp). Lowered as one, `DATE(ts) >= '...'` would
// be read as `ts >= '...'` and return wrong rows with no error. So a function
// conjunct is never a `StepPredicate`: it lives in `Step::fn_residual`, which
// none of those readers walks, and is evaluated on a row the step already
// located - after the residual, at the two places every accepted row passes
// (`AcceptTupleAt` and `EvaluateConjuncts`). A step carrying one takes no
// build annotation.
struct FunctionTerm {
    const FunctionEntry* fn = nullptr;
    std::vector<ColumnRef> args;    // the columns, in written order
    std::uint32_t byte_offset = 0;  // the call's, for a refusal it makes on a row
    // A distance's constant in the column's own form, and its place among the
    // arguments (PLAN-AF-001); null for none. Shared: it is as long as a
    // vector, and a chain is copied. **A reader that makes another structure of
    // a call from `args` alone makes one of a call without it**
    // `[quiet-wrong]`.
    std::uint32_t constant_at = 0;
    std::shared_ptr<const parser::AstValue> constant;
    // In a conjunct of a step: the computed value (`StepChain::computed`) that
    // is this same call, which evaluating the conjunct fills.
    std::optional<std::uint16_t> fills;
};

// One side of a function conjunct: a call, or what a `StepPredicate`'s
// right side can be - a literal or a column.
struct FunctionSide {
    std::optional<FunctionTerm> call;  // set: the side is this call
    Operand plain;                     // otherwise
};

struct FunctionPredicate {
    FunctionSide lhs;
    parser::CompareOp op = parser::CompareOp::kEq;
    FunctionSide rhs;  // unused for IS [NOT] NULL

    // The catalog type both sides compare as - the call's result type, or
    // the column's - which `CompareValues` reads.
    std::uint32_t type_val = 0;

    // The statement's constants, taken once per statement at compile.
    StatementContext context;
};

// Every column reference a function conjunct reads, in no particular order.
template <typename Fn>
void ForEachColumn(const FunctionPredicate& pred, Fn&& fn) {
    for (const FunctionSide* side : {&pred.lhs, &pred.rhs}) {
        if (side->call.has_value()) {
            for (const ColumnRef& ref : side->call->args) fn(ref);
        } else if (side->plain.kind == OperandKind::kColumn) {
            fn(side->plain.column);
        }
    }
}

// ---- The boolean conjunct (BU-S1) -----------------------------------------
//
// A conjunct holding `OR` or `NOT`: `a = 1 OR b = 2`, `NOT (c LIKE 'x%')`
// (workorder-bu-basic-query-surface.md). **A residual kind of its own, for
// the function conjunct's reason** (above): its comparisons are
// `StepPredicate`s, and a reader that took one for a conjunct of the
// statement would key, bound or probe on a comparison the `OR` makes
// optional (BU-R5). So it lives in `Step::bool_residual`, which no key,
// bound, index, Cabin, join-key or build reader walks - but for a value list
// (CU) and for what every branch of an `OR` holds, which `DrawCommon`
// (step_compiler.cpp) copies out - and is evaluated beside `fn_residual` at
// the same two sites.
//
// **Three-valued, collapsed once, at the root** (BU-R4): a comparison with
// a NULL operand is unknown inside the tree, `NOT unknown` is unknown, and
// only the root's unknown becomes false. `CompareValues` collapses per
// comparison, which is right for a flat AND-list and wrong under `NOT`.
//
// **A subquery predicate is a leaf too since BU-S3**: `kSubChain` names a
// sub-chain of the step the conjunct is placed at, marked `in_tree` there so
// every walk of the step tree still sees it and no conjunct loop runs it on
// its own. A conjunct that reads one is evaluated with the step's sub-chains,
// after the row's ordinary conjuncts, rather than with the residual.
struct BoolPredicate {
    enum class Op : std::uint8_t { kAnd, kOr, kNot, kCompare, kFunction, kSubChain };
    Op op = Op::kCompare;
    // kAnd, kOr (two or more), kNot (one). A kOr of none is FALSE: a write's
    // WHERE a constant null test decided (PLAN-AB-001; `NamesNoRow`).
    std::vector<BoolPredicate> children;
    StepPredicate compare;                 // kCompare
    std::optional<FunctionPredicate> fn;   // kFunction
    std::uint32_t sub_chain = 0;           // kSubChain: an index into `Step::sub_chains`
    bool reads_sub_chain = false;          // a kSubChain at or under this node
};

// Every column reference a boolean conjunct reads, in no particular order.
// A `kSubChain` leaf's columns are its sub-chain's, which every reader of
// `Step::sub_chains` walks already.
template <typename Fn>
void ForEachColumn(const BoolPredicate& pred, Fn&& fn) {
    switch (pred.op) {
        case BoolPredicate::Op::kCompare:
            fn(pred.compare.lhs);
            if (pred.compare.rhs.kind == OperandKind::kColumn) fn(pred.compare.rhs.column);
            return;
        case BoolPredicate::Op::kFunction:
            ForEachColumn(*pred.fn, fn);
            return;
        case BoolPredicate::Op::kSubChain:
            return;
        default:
            for (const BoolPredicate& child : pred.children) ForEachColumn(child, fn);
            return;
    }
}

// Every function term a boolean conjunct calls, for the determinism class.
template <typename Fn>
void ForEachFunction(const BoolPredicate& pred, Fn&& fn) {
    if (pred.op == BoolPredicate::Op::kFunction) {
        fn(*pred.fn);
        return;
    }
    for (const BoolPredicate& child : pred.children) ForEachFunction(child, fn);
}

// ---- The key set (CU) -----------------------------------------------------
//
// A value list served by one descent per value
// (instructions/v3.4.0/workorder-cu-key-set-access.md): `id IN (1, 7, 42)`
// or `id = 1 OR id = 7`, which is one boolean conjunct whose root is an `OR`
// of `<column> = <literal>` leaves on one column of this step and nothing
// else. The column is the tuple key, one column of a secondary index's
// equality prefix, or a column that carries a Cabin. **An annotation on the
// single-value kind, never a kind** (CU-Q1): the step is `kLookup` with no
// `Step::key`, `kIndexProbe` or `kIndexRange`, or `kCabinProbe`, so
// `sys.access_stats` names the structure that served and no persisted
// number moves. Every reader that takes `kLookup` to mean one row asks for
// the annotation: `IsTrailReplayable(const Step&)`, the statement class,
// the runner's dispatch and the join cost model.
//
// **A hint on top of the residual, as a lookup's key is** (CU-R1): the
// conjunct the items were read from stays in `Step::bool_residual` and
// every row a descent finds is tested against it, so a step downgraded to a
// plain walk returns the same rows. An item that names no row - a NULL on
// any column, a negative tuple key - is left out of `items` and is still a
// leaf of the conjunct (CU-R3).
//
// **On the tuple key the items are ascending and distinct**, so the step
// emits in tuple key order and `ORDER BY <tuple key>` over it is elided as
// it is over a walk. An index set's items are distinct, in index key order,
// and its step sorts the tuple keys it collects as any index step does
// (IX8a). A Cabin set's items are in written order, one per distinct Cabin
// key and less the list's NULLs: a Cabin has no order to put them in.
struct KeySet {
    struct Item {
        std::uint64_t key = 0;  // on `kLookup`: the tuple key
        // The first leaf of the conjunct that names the value, tested
        // before the rest of the tree on a row the value found (CU-Q9).
        std::uint32_t leaf = 0;
    };
    std::uint32_t conjunct = 0;  // index into `Step::bool_residual`
    std::uint16_t col_pos = 0;   // the list's column
    std::vector<Item> items;     // never empty
    // On an index kind only: item `i`'s inclusive entry bounds, `low` then
    // `high`, each one entry wide, starting at `2 * i * entry_width`. The
    // probe's own bounds with the list's column encoded for the item.
    std::vector<std::byte> bounds;
};

// A conjunct leaf's index fits these bits, which an index set's step packs
// below a tuple key (invariant 7) to carry the leaf through its sort. Twelve
// name each of the 4,096 conditions a `WHERE` may hold; a longer list, which
// no statement can write, is no key set (`IsListOn`).
inline constexpr std::size_t kKeySetLeafBits = 64 - kKeystoneIdBits;

struct Step;

// A predicate-position subquery, lowered (V15). It is a chain in its own
// right, plus how its rows turn into a boolean or a value.
//
// The two placements, and the difference is a performance property with a
// correctness consequence:
//
//   hoisted     no reference escapes to an enclosing chain (none has an `up`
//               above its own depth in this one: a grandchild's into this
//               chain escapes nothing), so the answer cannot vary per outer
//               row. Executed **once**, before the outer chain opens.
//   nested      some reference escapes. Executed once per outer row, with
//               the correlation values read through the frame stack.
//
// Classification is structural - "does any reference point outward?" - not
// a heuristic, so it is stable across executions and therefore safe to
// bake into a chain a trail is recorded against.
struct SubChain {
    // Which predicate this lowers. kCompareValue never appears here.
    parser::PredicateKind kind = parser::PredicateKind::kExists;

    // The nested chain's own steps, sharing the statement's global
    // step_id counter.
    std::vector<Step> steps;

    // The uncorrelated EXISTS / NOT EXISTS the nested block hoisted out of
    // its own row loop, which the top-level `StepChain::hoisted` is for the
    // outermost block. Each runs once per evaluation of this sub-chain,
    // before `steps` opens, and one that is not true leaves this sub-chain
    // with no rows.
    std::vector<SubChain> hoisted;

    // `StepChain::reads_nothing` of the nested block: neither list above
    // runs, and the sub-chain answers as one whose steps met no row.
    bool reads_nothing = false;
    // `StepChain::empty` of the nested block, to the same effect.
    std::optional<EmptyConjuncts> empty;

    // False when every reference inside resolves within the sub-chain.
    bool correlated = false;

    // For IN / NOT IN and scalar comparison: the outer column being
    // tested, and the operator for the scalar form. Unused for
    // EXISTS / NOT EXISTS, which test only whether a row appeared.
    ColumnRef lhs;
    parser::CompareOp op = parser::CompareOp::kEq;

    // The column of the sub-chain the value is taken from - the single
    // projected column for IN and the scalar form. EXISTS projects
    // nothing, since only the existence of a row matters.
    ColumnRef value;
    bool has_value = false;

    // A leaf of a boolean conjunct on the same step (BU-S3): not a conjunct
    // of its own, so the step's conjunct loops pass it by and the tree that
    // names it evaluates it. Never hoisted, correlated or not - a false
    // `EXISTS` under an `OR` must not empty the statement.
    bool in_tree = false;

    // `UPDATE ... FROM`'s EXISTS (BU-Q16): reads up to two rows, and a
    // second is `CardinalityViolation`. Never hoisted.
    bool at_most_one = false;
};

struct Step {
    // Global across the whole statement, in compile order - the outer
    // chain and every sub-chain share one counter, so a trail entry's
    // step_id is unambiguous without parent linkage.
    std::uint32_t step_id = 0;

    catalog::Oid rel_oid = 0;

    // The relation's name, for display only.
    //
    // Filled at compile time for the same reason `column_names` is: a
    // compiled chain otherwise carries no identifiers at all (spec I11 -
    // "no identifier survives onto an execute path"), and a plan a person
    // reads has to say which relation a step reads. **Nothing on an
    // execute path may read this**, and nothing does - resolving a name
    // during execution is exactly what the rule forbids, so it is
    // resolved once, here, where the catalog lookup already happened.
    std::string rel_name;

    AccessKind kind = AccessKind::kScan;

    // The tuple key, for kLookup (a literal) and kProbe (a column produced
    // by an earlier step). Empty for every other kind - a correlated
    // kIndexProbe's key source lives in `IndexProbe::key_from`, its single
    // authority, which the plan printer renders directly.
    std::optional<Operand> key;

    // The tuple key bounds, for kRange. Empty for every other kind.
    std::optional<RangeBounds> range;

    // The Cabin and the value, for kCabinProbe. Empty for every other kind.
    std::optional<CabinProbe> cabin;

    // The index and its bounds, for kIndexProbe and kIndexRange. Empty for
    // every other kind.
    std::optional<IndexProbe> index;

    // The columns this step's kind was assigned for, in schema order:
    // the filtered columns for kFilterScan, the tuple key for kLookup/kProbe/
    // kRange, empty for a bare kScan.
    //
    // Computed once here rather than re-derived per execution, because it
    // is what the access statistics key on - and re-deriving it would mean
    // walking the residual on every statement to answer a question the
    // compiler already answered.
    std::vector<std::uint16_t> access_columns;

    // Every conjunct that becomes evaluable at this step - that is, whose
    // references are all satisfied by this step or an earlier one. A
    // conjunct is attached to the *latest* step it references, which is
    // the earliest point it can be evaluated. Deterministic, and not an
    // optimizer choice.
    //
    // **The key is repeated here.** A kLookup's tuple key equality is already
    // enforced by the descent, so re-checking it costs one comparison on
    // exactly one row. It is kept because it makes an important property
    // structural rather than argued: since the residual list alone fully
    // expresses the statement's predicate, downgrading any kProbe or
    // kLookup to a kScan cannot change the result. That is what "the
    // probe strategy and the scan strategy agree row-for-row" means, and
    // it is also what makes invariant 9's fall-through safe - a trail
    // miss falls back to a walk that filters on exactly the same list.
    std::vector<StepPredicate> residual;

    // Correlated sub-chains that become evaluable at this step, in written
    // order. Placed by the same rule as `residual`: the latest step any of
    // their outward references reaches.
    std::vector<SubChain> sub_chains;

    // ---- Which of *this* relation's columns the residual reads ----------
    //
    // A bit per `col_pos`, for the columns `residual` references on this
    // step's own relation. It exists so a scan can decide whether a row
    // qualifies **before** building the whole row.
    //
    // That ordering is the difference between reading a row and
    // materialising one: a selective filter otherwise decodes every column
    // of every rejected row (background: measured pre-v3,
    // `bench/results-scenario1-vs-pg.md` at `1769487`).
    //
    // **`kAllColumns` means "decode everything"** - set when a referenced
    // column sits past bit 63, and the value a zero-initialised Step would
    // *not* carry, so a step built without the compiler decodes fully and is
    // merely slow rather than wrong.
    static constexpr std::uint64_t kAllColumns = ~std::uint64_t{0};
    std::uint64_t filter_columns = kAllColumns;

    // ---- Which of this relation's columns anything reads at all ---------
    //
    // The superset of `filter_columns`: every column of this step's relation
    // that *any* consumer of the row touches - a later step's join predicate
    // or probe key, the projection, the fold's items and group keys, the
    // trail's tuple key. A step decodes `filter_columns` before the residual and
    // then only `read_columns & ~filter_columns` after it, instead of
    // everything else (workplan AP01). `filter_columns` alone narrows only a
    // rejected row's decode; this narrows a surviving one's, so `SELECT
    // COUNT(*) FROM t` decodes no column (`bench/results-aggregate.md` at
    // `1769487`).
    //
    // **The rule that keeps it correct: this must be a superset of every
    // reader.** A slot outside it still holds the *previous* row's value,
    // so a missing column is a silently wrong answer rather than a crash.
    // Two consequences the compiler enforces: a chain with a sub-chain on
    // any step answers `kAllColumns` everywhere, since a correlated
    // reference reaches outward into any earlier step's row (a hoisted one
    // runs against an empty frame and widens nothing); and `SELECT *`
    // answers `kAllColumns` for the step it projects.
    //
    // **It is deliberately not part of AG1's chain-identity contract.** Spec
    // §9.1 fixes that on "steps, kinds, residuals, class", and a decode mask
    // is none of the four - it describes what a row is read *for*, not how
    // it is found. An aggregated statement and its unaggregated twin do
    // differ here, and must: `SELECT COUNT(*)` reads no column where
    // `SELECT qty` reads one.
    //
    // `kAllColumns` is the zero-initialised default's opposite on purpose,
    // the same way `filter_columns` has it: a Step built by anything other
    // than the compiler decodes everything and is merely slow.
    std::uint64_t read_columns = kAllColumns;

    // **What a top-N asks of a row before the rest of it is decoded**
    // (PLAN-AF-001 §2.3). On the last step of a block ordered by a distance
    // under a `LIMIT`: the columns its sort keys and its computed values read,
    // where `read_columns` holds others. A surviving row is then decoded in two
    // parts, and the second - a spilled text among the columns a search answers
    // - only for a row the heap does not already beat (`OutputSort::Beaten`).
    // 0 everywhere else: nothing is asked. Every computed value is named, those
    // no key reads too, so which rows the heap beats, and with it the order they
    // arrived in, decides no refusal of a distance `[quiet-wrong]`. A corrupt
    // cell among the columns left is another matter: a beaten row's is not read
    // and so not reported, as no column a statement does not read is.
    std::uint64_t ask_columns = 0;

    // The walked-join annotation, or a correlated Cabin probe's miss
    // fallback (DQ). Unlike the per-kind fields above it marks no kind.
    // `BuildKey` owns the contract.
    //
    // **Deliberately last**: cold compiled state sits below the hot
    // execution fields. Inserted mid-struct it moved `residual` onto another
    // cache line, a ~1.7% wall regression on correlated-inner shapes (JB1,
    // fc44ac6 vs 080f73a, 2026-08).
    std::optional<BuildKey> build;

    // Whether an administrator's plan pinned this step - its arm (CX-S3a),
    // its build (CX-S5), or both (`admin_plans.hpp` `ArmPin`): the ladder
    // chose among what the pin left. Display only - `ANALYZE` prints
    // `arm=plan`.
    bool arm_pinned = false;

    // A `kRange` whose one end is the key space's own, not the statement's
    // (EB-S1): the range a bound written at one end alone stands for. The
    // join planner prices it as a bound, not by the window's width, which
    // says nothing (`join_order.cpp`). Beside `arm_pinned`, in its padding,
    // so no hot field moves (EB's close).
    bool range_open = false;

    // The function conjuncts placed at this step (see FunctionPredicate).
    // Below the hot fields with `build`, for `build`'s reason: most steps
    // carry none, and the evaluation sites test for empty first.
    std::vector<FunctionPredicate> fn_residual;

    // The boolean conjuncts placed at this step (see BoolPredicate), for
    // `fn_residual`'s reasons and evaluated after it.
    std::vector<BoolPredicate> bool_residual;

    // The value list this step descends for, on `kLookup` with no `key`
    // (see KeySet). Cold, with `build`.
    std::optional<KeySet> key_set;

    // **What few steps carry**, one box for the three, empty on every other
    // step: one pointer on the step, because the step's size is a measured
    // cost (`base/cold_box.hpp`). The first two are what an outer row's values
    // key (EB-S2).
    //
    // `index`: **the correlated form of an index probe** (docs/spec/index.md
    // §8a, IX17) - the prefix columns of `Step::index` that take their value
    // from an *earlier step's row*, one entry a column, in key order. With
    // it, the probe's prefix is `eq_prefix` columns each pinned by an
    // equality - a literal's encoded into `low`/`high` at compile, as any
    // probe's, or an entry here - `ranged == false`, and every byte past the
    // prefix padding: the executor copies the templates and encodes each
    // entry's frame value into its column's width per outer row, the one
    // exception to "no per-row key building", priced at a fixed-width encode
    // a column against the inner walk it replaces.
    //
    // `embedded`: **an embedded primary key's id, computed per outer row**,
    // on `kProbe` with no `key` - one operand a key column, in key order,
    // each a literal (as the residual's lowering coerced it) or an earlier
    // step's or an enclosing chain's column of the same descriptor. The
    // executor computes the id by `exec::EmbeddedKeyId`, the encoder
    // `CREATE TABLE`'s form fixed and every insert calls (EB-R3), and descends
    // by it; a key that does not encode - a NULL, the one key an id cannot
    // name - is no match. A step carrying one records and replays no trail
    // (EB-Q10 (a)).
    //
    // Either way the equalities stay in the residual, and these are the
    // single authority for the key source: the plan printer renders them,
    // and `Step::key` keeps its two-kind contract. Read through
    // `IndexKeyFromOf` and `EmbeddedProbeOf`.
    //
    // `branches`: a kIndexUnion step's, in written order (`UnionBranchesOf`).
    //
    // `cap`: the most tuple keys a collecting index step resolves before it
    // walks its relation instead (`ArmPin::cap`, `CapOf`); 0, no bound.
    struct Boxed {
        std::vector<IndexKeyFrom> index;
        std::vector<Operand> embedded;
        std::vector<UnionBranch> branches;
        std::uint32_t cap = 0;
    };
    ColdBox<Boxed> boxed;

    // The order this step emits in where a statement's `ORDER BY` rests on
    // it (CV, `parser-v2.md` I11), or `kIndexKeyStream`: set by the compiler
    // on a chain's driving step only. `kAny` is every other step.
    EmitOrder emit_order = EmitOrder::kAny;
};

// Whether a trail may replace this step: its kind's line
// (`IsTrailReplayableKind`), and no key set - a set is a search over its
// values, so a step carrying one records and replays no trail whatever its
// kind (CU-Q4, invariant 9). **The one form a reader of a step may ask.**
// A step's correlated index columns, or nullptr (`Step::boxed`).
inline const std::vector<IndexKeyFrom>* IndexKeyFromOf(const Step& step) noexcept {
    return step.boxed.has_value() && !step.boxed->index.empty() ? &step.boxed->index
                                                                  : nullptr;
}

// A step's embedded key operands, or nullptr (`Step::boxed`).
inline const std::vector<Operand>* EmbeddedProbeOf(const Step& step) noexcept {
    return step.boxed.has_value() && !step.boxed->embedded.empty()
               ? &step.boxed->embedded
               : nullptr;
}

// A kIndexUnion step's branches; empty on every other step (`Step::boxed`).
inline std::span<const UnionBranch> UnionBranchesOf(const Step& step) noexcept {
    return step.boxed.has_value() ? std::span<const UnionBranch>(step.boxed->branches)
                                  : std::span<const UnionBranch>();
}

// An index step's bound on its descents, or 0 (`Step::boxed`).
inline std::uint32_t CapOf(const Step& step) noexcept {
    return step.boxed.has_value() ? step.boxed->cap : 0;
}

// Whether the step enters its index without the leading column (`INDEX (SKIP)`).
inline bool SkipsLeadingColumn(const Step& step) noexcept {
    return step.index.has_value() && step.index->skip_width != 0;
}

inline bool IsTrailReplayable(const Step& step) noexcept {
    return IsTrailReplayableKind(step.kind) && !step.key_set.has_value() &&
           EmbeddedProbeOf(step) == nullptr;
}

// Execution shape, dispatched on by a `switch` - there is no plan
// enumeration anywhere in this engine.
//
// `[PROPOSED]`, per docs/spec/parser-v2.md §3 and CLAUDE.md's open list: the
// class list is not ratified. What v2 settles is that **every step-chain
// statement is kJoinSelect**, read as "step-chain select" - the concept
// generalized from "join chain" to "step chain" and the enum did not grow
// (J3). Single-relation point and range forms keep their own classes.
enum class StatementClass : std::uint8_t {
    kPointSelect,
    kRangeSelect,
    kJoinSelect,
    kUnclassified,
};

// The value `SysPatternRow::stmt_class` stores for a class.
//
// **Not a cast.** That row reserves 0 for "unclassified" (catalog/rows.hpp)
// and `kPointSelect` is also 0, so a straight cast writes every point-lookup
// pattern to disk as unclassified - a collision that reads as a mystery
// later. Mapping it explicitly also means this enum can be reordered without
// silently changing what stored rows mean.
std::uint8_t StoredStatementClass(StatementClass klass) noexcept;

// ---- Aggregation (docs/spec/aggregate.md §4) -----------------------------
//
// **A property of the chain, never a step in it.** AG1 puts the fold
// outside the executor: the dispatcher wraps its row sink, and the steps
// compiled for `SELECT b, COUNT(*) FROM t GROUP BY b` are byte-identical to
// those compiled for `SELECT b FROM t`. That identity is the whole reason
// this feature needed no new access kind, no change to `IsTrailReplayable`,
// and no second proof of anything already proved about a chain - trail
// replay, Cabin probes, the scan/probe equivalence, "downgrading any step to
// a scan cannot change the result". A spec that lived on a `Step` would have
// forfeited every one of those.

// One entry of the fold's output row, in written order.
struct AggregateItem {
    // False for a grouping column carried through to the output, which
    // AG5 requires to appear in `group_keys` as well.
    bool is_aggregate = false;

    parser::AggFunc func = parser::AggFunc::kCount;

    // `COUNT(*)` - the one form with no column to read, and the only one
    // whose answer does not depend on a value being non-NULL.
    bool star_arg = false;

    // The word as written. `MIN`/`MAX` carry it and ignore it (spec §3.2
    // `[PROPOSED]`), since an extreme of a set equals the extreme of its
    // support.
    bool distinct = false;

    // The column read, resolved. Unset when `star_arg`.
    ColumnRef ref;

    // The referenced column's catalog `type_val`, carried so the fold can
    // compare through `CompareValues` without asking the catalog per row -
    // and so a `uint64` above `INT64_MAX` compares through its digit text
    // rather than through a signed reading that cannot hold it.
    std::uint32_t type_val = 0;

    // A decimal column's packed `(p, s)` (`catalog::PackDecimalLen`), resolved
    // at compile for the same reason `type_val` is (types.md §3.2). `SUM`
    // folds unscaled int64 and the answer's scale is the column's, so
    // `Finish` needs the scale and must not have to ask the catalog for it -
    // the fold sits outside the executor and has no catalog to ask. The
    // precision is the output description's: `MIN`/`MAX` and a grouping
    // column answer a member of the column, so they are described in its own
    // `(p, s)`. Zero for every other type.
    std::uint32_t decimal_len = 0;
};

struct AggregateSpec {
    // The output row, in written order. Empty is impossible: a statement
    // with no items is not aggregated.
    std::vector<AggregateItem> items;

    // The GROUP BY list, resolved, in written order. **Empty means the
    // global form** - one output row, even over empty input - which is a
    // different shape rather than a degenerate one, and the fold keeps no
    // map for it.
    std::vector<ColumnRef> group_keys;
};

// ---- Sorting (docs/workplan-order-by.md OB3) -----------------------------

// One resolved `ORDER BY` key. Written order is significant: the first key
// decides and later keys break its ties.
struct SortKey {
    // Which column, structurally. Any relation in the top-level scope may
    // be named - the frame holds every step's values by the time the sink
    // sees a row, so ordering by a joined relation's column costs the same
    // as ordering by the driving one's.
    ColumnRef ref;

    // The catalog `type_val`, resolved here for the reason
    // `projection_types` is: the comparator has to know a uint64 from an
    // int64 to order the upper half of the range correctly, and asking the
    // catalog once per key per *comparison* is the per-row cost the frame
    // design exists to avoid.
    std::uint32_t type_val = 0;

    bool descending = false;
};

// Where a planned block's order came from (CC-S4, CX-S0, CX-S1b). The
// values from `kCaptured` to `kDeclined` are `join_order = fixed`'s alone
// (`captured_plans.hpp`); the last two are an administrator's plan's, under
// every value (`admin_plans.hpp`).
enum class PlanSource : std::uint8_t {
    kSearched,       // the search, at this compile
    kMemo,           // the core's memo of an earlier search (`planned`)
    kCaptured,       // the shape's captured order
    kCapturing,      // the search, whose answer this compile captured
    kDeferred,       // the search, not captured: a relation has no prior, or a DDL is open
    kUnkeyed,        // the written order: no capture key fits the block
    kOverCeiling,    // the written order: the captured table is full
    kDeclined,       // the written order: the captured one was declined for this statement
    kAdmin,          // an administrator's plan's variant
    kAdminDeclined,  // the written order: the plan's variant was declined for this statement
    kClause,         // the statement's own PLAN clause (FO-S1)
    kClauseDeclined, // the written order: the statement's clause was declined, no other source
};

// The name a plan source reads as in `sys.statement_stats`' `plan_source`
// (CX-R11): which of CX-R1's sources ran, and for the written order why.
constexpr std::string_view PlanSourceName(PlanSource source) noexcept {
    switch (source) {
        case PlanSource::kSearched:
        case PlanSource::kMemo:
        case PlanSource::kCapturing: return "searched";
        case PlanSource::kCaptured: return "captured";
        case PlanSource::kDeferred: return "deferred";
        case PlanSource::kUnkeyed: return "unkeyed";
        case PlanSource::kOverCeiling: return "over_ceiling";
        case PlanSource::kDeclined: return "declined";
        case PlanSource::kAdmin: return "admin";
        case PlanSource::kAdminDeclined: return "admin_declined";
        case PlanSource::kClause: return "clause";
        case PlanSource::kClauseDeclined: return "clause_declined";
    }
    return "?";
}

// **What an estimate was made of** (CY-S2; plan-stats.md §6), a bit each, for a
// step's own rows may take the relation's count from one and a conjunct's
// share from another. Named apart so that a reader sees where only a constant
// spoke.
enum PricedBy : std::uint8_t {
    kPricedByConst = 1,   // a constant of join_order.hpp
    kPricedByBound = 2,   // the catalog's: a key, a key's span, a unique index, a Transition
    kPricedByPrior = 4,   // the relation's published rows
    kPricedByStat = 8,    // a column's statistic
    kPricedByObs = 16,    // a measured join subset (PS2)
};

// What the join planner says of a planned block (CC-S3): where its order
// came from and, for a block priced at this compile, the rows it estimated
// each executed slot passes on, the statistics generation the estimates
// read (0: none published), and the chosen order's cost against the written
// order's (1 when the written order runs). A block that was not priced - a
// captured order, an administrator's plan, or the written one under `fixed`
// - read no statistic and carries no estimate.
struct PlanNote {
    PlanSource source = PlanSource::kSearched;
    std::vector<double> estimated_rows;
    // What priced each of them: a set of `PricedBy` (PLAN-AE-002-S3).
    std::vector<std::uint8_t> estimate_sources;
    std::uint64_t generation = 0;
    double cost_ratio = 1.0;
    // `ADVISE PLAN` (CX-S7): the search's answer's cost over the plan in
    // force's (`PlanOptions::advise_against`), under the same inputs; under
    // 1 the answer is cheaper. Unset where no plan in force was handed, and
    // the written order's ratio where the plan in force does not compile
    // for this statement - it would be declined, so the written order is
    // what runs.
    std::optional<double> in_force_ratio;
    // The administrator's plan and the variant it chose for this statement
    // (`kAdmin`, `kAdminDeclined`); empty otherwise.
    std::string plan_name;
    std::string variant;
    // `kAdminDeclined`: why - the compile's own refusal of the variant's
    // order or pin, or the sort rule. For `CREATE PLAN`'s refusal.
    std::string declined_because;
    // The statement's own `PLAN (...)` clause (FO-S1): whether it wrote one,
    // and whether it ran or was declined for this execution (FO-Q2 (a)) -
    // then `clause_declined_because` says why, and the rest of this note is
    // the sources that ran instead.
    enum class Clause : std::uint8_t { kNone, kRan, kDeclined };
    Clause clause = Clause::kNone;
    std::string clause_declined_because;
};

// The relations a block the join planner searches may hold and still have
// its relations named for priors (`StepChain::planned_relations`).
inline constexpr std::size_t kMaxPlannedRelations = 16;

struct StepChain {
    StatementClass klass = StatementClass::kUnclassified;

    // The most volatile purity among the functions this statement's
    // predicates call, at any depth (AR1 §3; exec/functions.hpp). D2 is
    // neither recorded as a trail nor read from one; D1 is D0 until AQ folds
    // its values into the instance key (AP-Q5).
    DeterminismClass determinism = DeterminismClass::kD0;

    // Uncorrelated sub-chains, executed once each before `steps` opens.
    // Hoisting is not an optimizer rewrite - an uncorrelated subquery's
    // answer is by definition the same for every outer row, so running it
    // per row would compute one value n times. Kept separate from `steps`
    // because a false uncorrelated EXISTS answers the whole statement
    // without opening the outer relation at all.
    std::vector<SubChain> hoisted;

    // The statement's WHERE is FALSE whatever the data (PLAN-AB-001-R5): the
    // executor opens nothing - no step, no hoisted sub-chain - and the run is
    // an observation of no relation, so nothing is recorded of it. The steps
    // stand for what describes them: the projection, the fold, `ANALYZE`.
    bool reads_nothing = false;

    // The conjuncts that leave this statement no row, where they do
    // (PLAN-AC-001-R6): the executor opens nothing, as above.
    // **Unlike `reads_nothing` this is one bind's fact** `[quiet-wrong]`: the
    // steps are compiled as they are without it, whoever asks for the shape's
    // plan does not ask it, and a chain rebound is judged again (`EmptyBy`).
    std::optional<EmptyConjuncts> empty;
    bool opens_nothing() const noexcept { return reads_nothing || empty.has_value(); }

    // In execution order: the join planner's (CB-S2), or the written order
    // - steps[0] the FROM relation, steps[i] the i-th JOIN - where it kept
    // it. A step's `step_id` is its relation's written position either way.
    std::vector<Step> steps;

    // The calls the select list and the sort keys read, each distinct one once
    // (PLAN-AF-001 §2.2): call `k`'s value is the frame's
    // `ColumnRef{0, steps.size(), k}`, computed once a row that reached the
    // sink. `[quiet-wrong]` That slot is no step's, so what a step must decode
    // for a call is noted from here (`ReadColumnsOf`) and never from the
    // reference.
    struct Computed {
        FunctionTerm call;
        // A conjunct every emitted row passed is this call and filled the slot.
        bool by_conjunct = false;
    };
    std::vector<Computed> computed;

    // The select list, resolved. Empty means `SELECT *`, which the
    // grammar only admits for a single relation (V06) and which therefore
    // means "every column of steps[0]".
    std::vector<ColumnRef> projection;

    // Column headings for the projection, in the same order. The one
    // place names survive compilation, because a result set has to label
    // its columns - they are never read on an execute path.
    std::vector<std::string> column_names;

    // The catalog `type_val` of each projected column, in the same order,
    // resolved at compile for the same reason `column_names` is: the
    // emission boundary renders a `DATE` as a date rather than an epoch
    // day (docs/spec/types.md §3.3), and asking the catalog for the type
    // once per column per *row* is exactly the per-row cost decode was
    // kept free of. Empty for `SELECT *`, which renders from the schema
    // the dispatcher already resolves. Never read on an execute path.
    std::vector<std::uint32_t> projection_types;

    // The same columns' catalog `len` word, resolved by the same lookup at
    // the same moment - a decimal's packed `(p, s)`, zero for every other
    // type (`catalog::PackDecimalLen`).
    //
    // It exists because a *typed* emission boundary needs it and the text
    // one did not: `FormatDecimal` reads the scale off the value, so the
    // newline protocol never had to know a column's, but KWP's
    // `S_ROW_DESC` states the scale **once per result set**
    // (protocol.md §6) - including for a result set with no rows, where
    // there is no value to read it from. Carried rather than looked up for
    // `projection_types`'s reason, and beside it rather than folded into
    // it because they are two facts about one column and every existing
    // reader of `projection_types` wants only the first.
    std::vector<std::uint32_t> projection_type_mods;

    // The fold this chain's rows are consumed by, or nothing (AG1). Set
    // for exactly the statements `parser::SelectStmt::aggregated()` is true
    // for, and read only by the dispatcher - no execute path looks at it.
    std::optional<AggregateSpec> aggregate;

    bool aggregated() const noexcept { return aggregate.has_value(); }

    // Whether the statement was written `SELECT *`.
    //
    // **Projection empty *and* no aggregate.** An aggregated chain also
    // leaves `projection` empty - the fold's items are what it emits - so
    // testing `projection` alone would answer it with whole rows; the same
    // trap `parser::SelectStmt::star()` avoids one layer up.
    bool star() const noexcept { return projection.empty() && !aggregated(); }

    // ---- The pagination tail (docs/spec/parser-v2.md I11, workplan V09) ------
    //
    // `LIMIT n` / `OFFSET m`, copied from the AST and read only by the
    // dispatcher's emission quota, exactly as `aggregate` above, and for AG1's
    // reason: the quota is a sink decorator, so the steps, kinds and residuals
    // of a limited statement are its unlimited twin's. Its driving step's
    // `emit_order` may not be: a `LIMIT` is what a `kIndexKeyStream` step
    // stops for, and the executor reads the two for how much one collects
    // before it resolves.
    std::optional<std::uint64_t> limit;
    std::uint64_t offset = 0;

    // The `ORDER BY` keys, in written order (docs/workplan-order-by.md OB3).
    //
    // **Empty means "emit in chain order"**, which covers two different
    // statements: one that wrote no `ORDER BY`, and one whose `ORDER BY` the
    // compiler *elided* because the chain already emits that order. The
    // elision is why `ORDER BY <tuple key> ASC` still costs nothing - it compiles
    // to no sort, not to a sort that happens to find its input ordered.
    //
    // Read by the dispatcher only, like `limit`, `offset` and `aggregate`;
    // no execute path looks at it. A sort does reach into the chain for one
    // thing, `Step::read_columns` - a key must be decoded to be compared -
    // and that is the single respect in which a sorted chain differs from
    // its unsorted twin.
    //
    // **Keys that hold a distance end in each relation's tuple key**, ascending
    // and in written order, which the statement did not write (PLAN-AF-001-R1).
    std::vector<SortKey> sort_keys;

    bool sorted() const noexcept { return !sort_keys.empty(); }

    // Set on a block the join planner searched (CC-S2): its key, which the
    // dispatcher folds the run's counts under (docs/spec/plan-stats.md PS2).
    // Read by the dispatcher only, like `limit` and `aggregate`; never by an
    // execute path, and not part of a chain's identity (AG1).
    std::optional<stats::PlanKey> planned;
    // Every searched block's relations in written order, keyed or not - the
    // steward seeds a prior for each the snapshot lacks (plan-stats.md PS2).
    std::vector<catalog::Oid> planned_relations;
    // What ANALYZE prints of a searched block's choice (CC-S3); set with
    // `planned_relations`, read by the plan printer alone.
    std::optional<PlanNote> plan_note;
};

// **The one walk of a step tree.** Every step under a chain, sub-chain or
// step, in one order: a chain's hoisted sub-chains, then its steps, and each
// step before the sub-chains it carries. `fn(const Step&)` answers whether to
// go on, and the walk answers whether it finished. Every walk that needs
// neither depth nor structure is written over this, so a field added to the
// tree is followed by all of them or none.
namespace detail {
template <typename Fn>
bool VisitSteps(const std::vector<Step>& steps, Fn& fn);

template <typename Fn>
bool VisitSubChains(const std::vector<SubChain>& subs, Fn& fn) {
    for (const SubChain& sub : subs) {
        if (!VisitSubChains(sub.hoisted, fn) || !VisitSteps(sub.steps, fn)) return false;
    }
    return true;
}

template <typename Fn>
bool VisitSteps(const std::vector<Step>& steps, Fn& fn) {
    for (const Step& step : steps) {
        if (!fn(step) || !VisitSubChains(step.sub_chains, fn)) return false;
    }
    return true;
}
}  // namespace detail

template <typename Fn>
bool ForEachStep(const StepChain& chain, Fn fn) {
    return detail::VisitSubChains(chain.hoisted, fn) && detail::VisitSteps(chain.steps, fn);
}

template <typename Fn>
bool ForEachStep(const Step& step, Fn fn) {
    return fn(step) && detail::VisitSubChains(step.sub_chains, fn);
}

// Whether any step anywhere in `chain` - sub-chains included - is one a
// Waystone trail may replace.
//
// The dispatcher skips the whole Waystone path when it is false: a chain
// with no keyed step can neither record nor replay, and asking costs a
// fingerprint, the most expensive thing on that path.
bool HasReplayableStep(const StepChain& chain) noexcept;

// Whether `chain`'s **shape** admits a `kLookup` or `kProbe` step under some
// plan, whatever this compile chose: some equality conjunct, in any step or
// sub-chain, binds a relation's tuple key to a literal, to another
// relation's column or to an enclosing row's column - the only facts the
// compiler assigns either kind from (`step_compiler.cpp`'s access-kind
// pass). A literal counts whatever its value: a negative one leaves the
// equality a scan in this plan, but its `fetch_id` is the one a positive
// literal shares. Join order is chosen per plan, so which side of a join
// equality probes is not a fact of the shape; that one side can is.
//
// False is a fact no index, Cabin or statistics change can move, which is
// what lets `WAYSTONE ON` refuse such a shape `Unsupported` (invariant 9;
// `instructions/v3.4.0/workorder-cf-waystone-premise.md` §8.3).
bool ShapeAdmitsDescent(const StepChain& chain) noexcept;

}  // namespace kds::exec
