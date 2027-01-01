#pragma once

// sim/workload.hpp — the workload generator (bench/workplan-teststrategy
// SIM03, grown to v2 by SIM06). Emits SQL **text** — the same front door
// every client uses, so the parser, the compiler and the step VM are all
// inside the tested surface — from a seeded grammar:
//
//     CREATE TABLE (int columns plus one varchar, sized to land on both
//     sides of inline_cell_width)
//     INSERT, tuple key point SELECT, tuple key BETWEEN range, non-tuple-key FilterScan, SYNC
//     UPDATE and DELETE, each by tuple key and by a non-key predicate   (v2)
//     BEGIN / COMMIT / ROLLBACK, isolation level drawn per transaction (v2)
//     CREATE CABIN                                                (v2)
//     joins, GROUP BY, ORDER BY ... LIMIT, IN subqueries,
//     CREATE INDEX                                                (BS-S6)
//     a foreign key pair and an asserted relation, in autocommit  (BS-S6)
//
// The generator is engine-independent on purpose: it never reads a reply.
// Point-lookup keys are guessed from its own insert counter (ids are
// issued 1, 2, 3, … per relation, so the guess is usually a hit and
// sometimes an honest miss — both are states worth generating). The
// oracle, not the generator, learns the *actual* ids from the replies.
//
// **What v2's two mutation shapes are for**, since they look like one op
// with a flag: an UPDATE that assigns `v` rewrites the column a Cabin and
// a secondary index are keyed on, and an UPDATE that assigns `name`
// rewrites a tagged cell that may spill to the var-heap. The engine's
// rules differ across that line (the Cabin's append-only rule, var-heap
// immutability per version, invariant 13's fixed row size) and a generator
// that only ever wrote one of them would exercise half of it. The tuple
// key is never assigned: invariant 11 makes that a compile-time refusal,
// not a case to generate — SIM12's job, not this one's.
//
// Transactions are generated as whole units — BEGIN, a seeded number of
// data ops, then COMMIT or ROLLBACK — and never nest, because a second
// BEGIN is an error rather than a shape. DDL and SYNC stay outside them:
// `CREATE TABLE` is emitted up front, and cabins and patterns are not
// transactional at all (`manual/sql/sql.md` §5).
//
// Determinism contract (SIM01): the op sequence is a pure function of the
// Rng handed in. Same seed, same ops, byte for byte.

#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "sim/rng.hpp"

namespace kds::sim {

enum class Profile : std::uint8_t {
    kUniform = 0,    // v uniform over [0, 999]
    kZipfian = 1,    // v skewed toward small values
    kColliding = 2,  // v over [0, 4]: what makes FilterScan sets interesting
};

const char* ProfileName(Profile profile);
std::optional<Profile> ParseProfile(std::string_view name);

struct Op {
    enum class Kind : std::uint8_t {
        kCreateTable,
        kInsert,
        kSelectTupleKey,
        kSelectRange,
        kFilterScan,
        kSync,
        kUpdate,
        kDelete,
        kBegin,
        kCommit,
        kRollback,
        kCreateCabin,
        // A named key (BD, `instructions/v3.0.0/workorder-bd-sorted-leaf-
        // named-keys.md`): `key` is the tuple key the INSERT names. Placed where it
        // sorts, or refused as a duplicate or as exhausted (BD-R5) - the
        // oracle says which.
        kInsertNamed,
        // DROP TABLE (BF, `instructions/v3.0.0/workorder-bf-drop-table-page-
        // reclaim.md` BF-R12), inside a transaction and out of one. A
        // dropped name is never created again; a fresh one takes its place,
        // so the relation count holds and the next mount's reclaim has pages
        // a later creation can reuse.
        kDropTable,
        // A column cycle step (CD, `instructions/v3.4.0/workorder-cd-dropped-
        // column-cleaning.md` §2 S5) on the one slot every table reserves,
        // outside a transaction: ADD COLUMN x, a spilled value into x, DROP
        // COLUMN x, or PURGE DROPPED COLUMNS. The oracle reads `id, v, name`
        // only, so x moves no expectation; the reply is accepted or refused
        // for the state the stream left, never anything else.
        kAlterColumn,
        // `ALTER TABLE t ALTER COLUMN v TYPE int32 | int64` (TYPE-AB-001,
        // `alter.md` AL12), with `set_conversions` only and outside a
        // transaction: every row's `v` rewritten through a free slot. No
        // value moves, so no expectation does.
        kConvertColumn,
        // **The query shapes F8 found missing** (BS-S6,
        // `instructions/v3.4.0/workorder-bs-test-hardening.md`), each read
        // answered by the oracle from whole relations: a join of `table`
        // and `name` (the second relation's name) on `v`, `table`'s ids in
        // `[lo, hi]`; `table` grouped by `v`; `table` ordered by `v DESC,
        // id`, `id DESC` or `v DESC, id DESC` (`lo` 0, 1, 2) to `key` rows,
        // or by `id` from id `hi` (`lo` 3, a queue's oldest rows, `--heap`);
        // `table`'s rows whose `v` is in `name`'s.
        kSelectJoin,
        kSelectAggregate,
        kSelectOrdered,
        kSelectSubquery,
        // A secondary index on `table(v)`, once a relation, outside a
        // transaction: every later read of `v` may go through it, and no
        // answer may change for it.
        kCreateIndex,
        // `PURGE INDEX <t>_v` (DD): drawn where a `kCreateIndex` would be,
        // once the relation has its index. Changes no row an oracle holds.
        kPurgeIndex,
        // The asserted relation's bound (`kAsserted`), declared once, after
        // the tables.
        kCreateAssertion,
        // **The keyed relation's writes** (DR-S2, `kKeyed`): an INSERT that
        // names the primary key `(kKeyedGroup, key)`, placed or refused
        // because a live row holds it - a deleted or moved-off value is free
        // at once, which is where a primary key differs from a tuple key -
        // and an UPDATE that moves row `key`'s key to `lo`, refused where a
        // live row holds `lo`.
        kInsertKeyed,
        kMoveKey,
    };
    Kind kind;
    std::string table;
    std::string sql;
    // Semantic fields the oracle needs to build its expectation.
    // kSelectTupleKey, kInsertNamed, kInsertKeyed; kMoveKey's old key;
    // kUpdate/kDelete when by_tuple_key
    std::uint64_t key = 0;
    // kSelectRange; kSelectOrdered's order (0..2); kMoveKey's new key
    std::uint64_t lo = 0;
    std::uint64_t hi = 0;        // kSelectRange
    std::int64_t v = 0;          // kInsert(Named), kFilterScan; kUpdate's new v
    std::string name;            // kInsert(Named); kUpdate's new name

    // kUpdate / kDelete: the predicate is `id = key` when by_tuple_key, else
    // `v = pred_v`. kUpdate assigns `name` when set_name, else `v`.
    // kDelete: `id >= key AND id < key_hi` where nonzero (a queue delete,
    // `set_queue_deletes`); not carried by a minimized plan's file.
    std::uint64_t key_hi = 0;
    bool by_tuple_key = false;
    std::int64_t pred_v = 0;
    bool set_name = false;
};

// The kind's spelling in a `.sim` case file (sim/minimize.hpp), and the
// reverse. An unknown spelling yields nullopt rather than a guess.
const char* OpKindName(Op::Kind kind);
std::optional<Op::Kind> ParseOpKind(std::string_view name);

// **The constrained relations** (BS-S6, BS-A12): a foreign key - `kFkChild`'s
// `v` references `kFkParent` - and an assertion on `kAsserted`, at most
// `kAssertBound` rows a value of `v`. Their writes come from a stream of
// their own, in autocommit only, so a refusal is the statement's alone and
// the oracle can say exactly when one is owed (sim/loop.cpp's
// `ConstraintRefusal`); no drop, column cycle or purge names them.
inline constexpr const char* kFkParent = "p0";
inline constexpr const char* kFkChild = "c0";
inline constexpr const char* kAsserted = "a0";
inline constexpr std::size_t kAssertBound = 3;

// **The keyed relation** (DR-S2, DR-R8): its primary key is not a declared
// Keystone but `(g, id)` over a hidden one, with `g` the same in every row,
// so the oracle's key is `id`. By the seed it is a heap, keyed by a
// composite unique index, or a btree, whose row's id is the key's code
// (KEY-AB-001). Every statement names the whole key, so its writes are the
// ones a primary key is found by (DR-S3a). Its
// own stream, in autocommit, with the shapes only; no drop, column cycle or
// purge names it. The oracle's "tuple key" for it is the `id` column: a
// row's id may be deleted and inserted again, and may move.
inline constexpr const char* kKeyed = "k0";
inline constexpr int kKeyedGroup = 7;
// Its ids are drawn from `[1, kKeyedIds]`, few enough that an insert often
// meets a live key and a move a held one.
inline constexpr std::uint64_t kKeyedIds = 48;

// The columns every read names, in the order the oracle renders them. Not
// `*`: a column cycle (`Op::Kind::kAlterColumn`) adds and drops `x`.
inline constexpr const char* kReadColumns = "id, v, name";

// The column cycle's four steps, by `Op::key` for a `kAlterColumn`.
enum ColumnStep : std::uint64_t { kStepAdd = 0, kStepFill = 1, kStepDrop = 2, kStepClean = 3 };

class Workload {
public:
    // `shapes`: BS-S6's query shapes and constrained relations, which
    // `ckdbs-sim` draws by default and the hook's cells do not (BS-A13).
    // **Deletes by tuple key name the oldest keys first** (BTREE-AB-001 F3,
    // the seeds that unlink): a queue's shape, Delivery's, which empties
    // whole leaves in key order where a random key never does. The draws
    // are the same; only the key a tuple-key delete names moves.
    void set_queue_deletes(bool on) noexcept { queue_deletes_ = on; }
    // **Every relation a heap** (`ckdbs-sim --heap`), before the first
    // `Next()`: the relations the stream creates carry `id int64 PRIMARY KEY`
    // and are `HEAP`, the drawn, replacement, constrained and keyed ones
    // alike. The mix deletes more, a named INSERT mostly names a deleted key
    // again, a relation's index is `(v, name)` one time in two, a read by `v`
    // is ordered by `name` one time in two, and an ordered read may be a
    // queue's (`Op::lo` 3). Off, no draw moves.
    void set_heap(bool on) noexcept;
    Workload(Rng rng, Profile profile, bool shapes = false);
    // One name in twelve longer than a var-heap page, a chain of 2 to 5 chunks
    // (TYPE-AA-001-S5). Off, a seed's draws are the ones it always made.
    void set_long_values(bool on) noexcept { long_values_ = on; }

    // The type of `v` changed back and forth (`Op::Kind::kConvertColumn`).
    // Every relation then reserves three slots, so a conversion finds one
    // beside the column cycle's `x`, and an even-numbered one is given no
    // Cabin and no index on `v`, which would refuse every conversion of it.
    // Off, a seed's draws are the ones it always made.
    void set_conversions(bool on) noexcept { conversions_ = on; }

    // `name` a `vector(256)` in every relation, in the row in the even-numbered
    // drawn ones and out of it in the odd (TYPE-AC-001-S2); a name is then a
    // vector its letters derive, as the engine renders it, so the oracle holds
    // it as it holds any name. Nothing orders by `name` or indexes it. No draw
    // moves, but under `set_conversions`, which then converts `name` too.
    void set_vectors(bool on) noexcept { vectors_ = on; }

    // The next operation. The first calls yield the CREATE TABLEs; after
    // that the mix is seed-driven.
    Op Next();

private:
    struct Table {
        std::string name;
        // A heap (DN) whose `id` is its declared Keystone, so the oracle
        // reconciles it by key as it does a btree; drawn per table.
        bool heap = false;
        std::uint64_t inserted = 0;  // the id-guessing counter, not truth
        // Keys a named INSERT reuses (BD-R9): ones a DELETE by tuple key named,
        // and ones a rolled-back transaction named - both free (a deleted
        // key since KEY-AA-001-S2, a rolled-back one by W12).
        std::vector<std::uint64_t> deleted;
        std::vector<std::uint64_t> rolled_back;
        // Inside a transaction a named key is drawn from here, descending:
        // below 2^39 no issue reaches (issues start low and jump above the
        // first such key), so it is always free there - a refusal inside a
        // transaction would poison it and end the stream's transaction.
        std::uint64_t fresh = std::uint64_t{1} << 39;
        // The first fresh key moves the mark to just above it, so every id
        // issued after it lands in a high band: `high_base` is its first id,
        // and `high_inserted` counts the omitted-tuple key inserts into it, so the
        // tuple-key-targeted ops can still aim at the rows issued there.
        std::uint64_t high_base = 0;
        std::uint64_t high_inserted = 0;
        // Dropped, or dropped by the open transaction: no op names it again.
        bool dropped = false;
        // The next key a queue delete names (`set_queue_deletes`).
        std::uint64_t queue_next = 1;
    };

    std::int64_t NextValue();
    std::string NextName();
    // `letters`, or the vector they derive (`set_vectors`); `name`'s type.
    std::string Named(std::string letters) const;
    std::string NameType(bool in_row) const;
    const Table& PickTable();
    Table& PickTableMutable();
    std::uint64_t GuessKey(const Table& table);
    // A key below 2^39 no issue reaches (`Table::fresh`), noting the band
    // issued ids jump to once the first one moves the mark.
    std::uint64_t FreshKey(Table& table);

    // The data-op half of the mix: everything legal inside a transaction
    // and out of one.
    Op DataOp();
    Op Insert(Table& table);
    Op InsertNamed(Table& table);
    Op Update(const Table& table);
    Op Delete(Table& table);
    // DROP TABLE of a live relation, never the last one. Drawn from its own
    // stream (`drop_rng_`), so a seed's other ops are the ops it always drew.
    Op Drop();
    // One column cycle step (`Op::Kind::kAlterColumn`), outside a
    // transaction. Drawn from its own stream (`column_rng_`).
    Op AlterColumn();
    // One conversion of `v` (`Op::Kind::kConvertColumn`), from `column_rng_`.
    Op ConvertColumn();
    // Whether the stream keeps `table`'s `v` free of what refuses a conversion.
    bool KeepsConvertible(const Table& table) const;
    // One of the query shapes (BS-S6), an index only where `ddl` allows.
    // Drawn from its own stream (`query_rng_`).
    Op Query(bool ddl);
    // The constrained relations' DDL, once, after the tables; then their
    // writes and reads, in autocommit (BS-A12). Their own stream
    // (`constraint_rng_`).
    Op ConstrainedDdl();
    Op ConstrainedOp();
    // One statement on the keyed relation (`kKeyed`), in autocommit. Its own
    // stream (`keyed_rng_`).
    Op KeyedOp();
    // One write to the asserted relation inside an explicit transaction
    // (CL-Q5 (a)): what leaves an undecided transaction holding a reservation
    // when the iteration crashes, the state a mount must give back. Drawn from
    // `constraint_rng_`, once the constrained DDL has run.
    Op AssertedTxnWrite();
    std::vector<std::size_t> LiveIndices() const;
    void AddReplacement();

    Rng rng_;
    Profile profile_;
    std::vector<Table> tables_;
    std::size_t created_ = 0;

    bool in_txn_ = false;
    std::size_t txn_ops_left_ = 0;
    // The named keys the open transaction placed, by table index: a
    // rollback frees them for reuse.
    std::vector<std::pair<std::size_t, std::uint64_t>> txn_named_;

    // Cabins are named by (table, column) and a second CREATE on the same
    // pair is an error, so the generator remembers what it declared.
    std::set<std::string> cabins_;

    // The drops (BF-R12): their own stream, a budget of two an iteration,
    // and the ones the open transaction made, which a rollback undoes.
    Rng drop_rng_;
    Rng column_rng_;
    bool shapes_ = false;
    bool queue_deletes_ = false;
    bool long_values_ = false;
    bool conversions_ = false;
    static constexpr std::size_t kVectorNameDimensions = 256;
    bool vectors_ = false;
    bool heap_ = false;
    // **A hot key** (`set_heap`): one key read, deleted, named again and read
    // by key and by `v`, an op at a time among the stream's others and mostly
    // over again. A deleted key named again while its tombstone still stands,
    // and read where a trail or an index entry names the tombstone, is a
    // state the random keys hardly reach. Its own stream.
    struct HotKey {
        std::size_t table = 0;
        std::uint64_t key = 0;
        std::int64_t v = 0;
        std::uint32_t step = 0;
    };
    std::optional<HotKey> hot_;
    Rng hot_rng_;
    std::optional<Op> HotOp();
    Rng query_rng_;
    Rng constraint_rng_;
    // **`READ ONLY` transactions** (CS, `txn.md` §1), with the shapes only:
    // a transaction start becomes `BEGIN READ ONLY` on its own stream, and
    // its body is reads drawn from that stream - so the main stream draws
    // what it always drew at every other op, and the shapes-off corpus,
    // whose seeds are pinned, is unchanged.
    Rng read_only_rng_;
    bool read_only_txn_ = false;
    Op ReadOnlyTxnOp();
    // **A key list** (CU, `instructions/v3.4.0/workorder-cu-key-set-access.md`),
    // with the shapes only: a range read's keys named one by one in an `IN`
    // list, shuffled, one of them twice. Still a `kSelectRange` with the
    // range's `lo` and `hi`, so the oracle's expectation is the range's and
    // only the spelling - and the access path - differs. Its own stream, so
    // the op is drawn after the range drew and nothing else moves.
    Rng key_list_rng_;
    std::string KeyListSql(const std::string& table, std::uint64_t lo, std::uint64_t hi);
    // **A write by key list** (CU-S3), with the shapes only: a by-key
    // UPDATE's or DELETE's `id = k` spelled `id IN (k, 0, k)` - the key
    // twice and a key no row holds (0 is outside the id space) - 40 times in
    // 100. The op's kind and `key` are unchanged, so the oracle's expectation
    // is the single key's and only the access - one descent per value -
    // differs. Its own stream, for `key_list_rng_`'s reason.
    Rng write_list_rng_;
    // CU-S3b: with the shapes on, 30 in 100 by-key writes carry a second
    // conjunct, `id != 0`. It holds of every row (no key is 0) and bounds no
    // lock window, so the oracle's expectation and the units taken are the
    // bare key's; the write descends with a conjunct to ask of the row it
    // finds. Its own stream, so `write_list_rng_` draws what it drew.
    Rng write_conjunct_rng_;
    std::string KeyPredicate(std::uint64_t key);
    // **A locking read** (DC, `instructions/v3.4.0/workorder-dc-select-for-
    // update.md`), with the shapes only: inside a `READ WRITE` transaction,
    // 40 in 100 of the stream's reads by tuple key, by range and by `v`
    // carry `FOR UPDATE`. The op's kind and fields are unchanged, so the
    // oracle's expectation is the plain read's - one session runs the
    // stream, so nothing is ever held against it - and what differs is the
    // path: the write's row walk, a claim on every row returned, and the
    // claims' release at the transaction's decide or at a crash. Its own
    // stream, drawn after the read drew, for `key_list_rng_`'s reason.
    Rng lock_rng_;
    // Which tables are heaps (DN-S3): its own stream, so drawing it moves no
    // other stream's draws.
    Rng storage_rng_;
    // The keyed relation's statements (DR-S2), drawn after every other
    // stream drew, so no other stream's draws move.
    Rng keyed_rng_;
    void MaybeLock(Op& op);
    // p0, c0, a0: their own id-guessing counters (`Table::inserted`).
    std::vector<Table> constrained_;
    // The constrained relations' statements, then the keyed relation's.
    static constexpr std::size_t kConstrainedDdl = 5;
    std::size_t constrained_ddl_ = 0;
    bool child_cabin_ = false;
    // Relations given their one index (`kCreateIndex`).
    std::set<std::string> indexed_;
    std::size_t drops_left_ = 2;
    std::vector<std::size_t> txn_drops_;
};

}  // namespace kds::sim
