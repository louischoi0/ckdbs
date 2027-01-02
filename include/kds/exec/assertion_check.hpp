#pragma once

#include <atomic>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "kds/base/int128.hpp"
#include "kds/base/latch.hpp"
#include "kds/base/status.hpp"
#include "kds/catalog/catalog.hpp"
#include "kds/exec/assertion_build.hpp"
#include "kds/exec/bound_cabin.hpp"
#include "kds/parser/ast.hpp"
#include "kds/storage/page_store.hpp"
#include "kds/wal/checkpointer.hpp"  // AS6a: the snapshot seam this registry implements

// The write-path admission and reservation protocol (docs/spec/assertion.md
// §§4.2, 6.2; workplan AST07): the one place a write is checked against a
// declared assertion, and the bookkeeping that makes a refused race lose
// cleanly and an aborted transaction restore the aggregates exactly.
//
// ---- The FK shape, for FK's reason ----------------------------------------
//
// A helper called from the three write paths - **one implementation, no
// trigger machinery** - because writes do not run through compiled chains
// (`fk_check.hpp`). No compiled plan embeds a check step, so the plan cache
// does not depend on the assertion set and CREATE/DROP ASSERTION need no
// plan invalidation.
//
// ---- Every write is a departure, an arrival, or both (§4.2) ---------------
//
//   INSERT                     arrival, admission-checked
//   UPDATE, aggregate invariant  nothing (no entry, no delta)
//   UPDATE, same group, SUM moved  departure + arrival; checked iff delta > 0
//   UPDATE, group moved        departure + arrival; the arrival is checked
//   DELETE                     departure; checked iff it raises its group
//
// **A departure is admitted where it moves its group toward the ceiling**: a
// negative summed value leaving raises the sum, so it is checked and held as
// the arrival of the opposite contribution, through `AdmitLocked` - a
// `DELETE`'s and a group-moving `UPDATE`'s both. Every other departure (every
// `COUNT`, a non-negative summed value) is check-free and takes no latch for
// the question.
//
// A departure entry carries kEntryDeparture and contributes (-1, -value);
// DELETE's is required by §5's coverage contract - "100% of live rows" - not
// by any check: a header that kept counting deleted rows would overstate
// forever (nothing prunes) and refuse valid writes without bound.
//
// ---- Reservations and the transaction (§6.2) ------------------------------
//
// A reservation counts in the aggregate from the moment of admission, which
// is what makes a false admission impossible and is §4.3's deliberate
// stricter-than-snapshot semantics. The pending set is keyed by the writing
// transaction's id; COMMIT drops it and writes nothing (CK-R2), ABORT reverses
// each reservation (ASSERT_ROLLBACK). In the
// no-transaction-manager configuration every statement is its own
// transaction under kBootstrapXid, and the dispatcher ends it either way at
// statement end - one statement at a time per registry is what makes the
// shared key safe, which holds only for a dispatcher with a registry of its
// own: every instance has a transaction manager.
//
// ---- Page spans -----------------------------------------------------------
//
// Reserving fetches cabin pages. UPDATE and DELETE call this from inside
// their own relation walk - the exposure `fk_check.hpp` names, shared rather
// than created here. The pool evicts (`docs/spec/eviction.md`); what a
// caller holds stays pinned by its `PageRef`.
//
// ---- Concurrency: one registry for the instance (AT-S5d, AT-R15) ----------
//
// **One `AssertionEnforcer` serves every core**: `Expeditor` owns it,
// `CoreRuntime::Config` hands it to each peer, and a dispatcher built with
// none builds its own - `LockTable`'s idiom. A write runs where its
// session is (AT-S5), so a registry per core would admit a write unchecked
// on a core whose registry held no directory (D1). Memory-resident still: a
// restart loses it, and SHOW ASSERTIONS derives `enforcing` from its
// presence so the loss is reported rather than silent.
//
// **Two latches, both null unarmed** (`base/latch.hpp`'s G2 shape - a
// registry built for one core takes neither):
//
//   - the **directory latch** (`latch_`) guards every map below, every
//     Bound Cabin's group directory and counters, and the admission holds.
//     **It never spans page work**: nothing under it fetches, creates or
//     stamps a page. What it does span is a WAL append - the one that
//     describes a header change - because that pairing is what keeps a
//     checkpoint's snapshot equal to the fold of the records before it
//     (below).
//   - a **chain latch** per assertion (`Live::chain_latch`), which does
//     span page work: it serialises one Bound Cabin's appends, whose tail
//     and growth are one writer's state, so two cores never both grow the
//     tail and lose a link.
//
// The order, **stated and not checked**, the page latch's own status
// (`rules.md` §3): a relation's page latch (UPDATE and DELETE reserve from
// inside their walk), then the chain latch, then the cabin page's latch,
// then the directory latch, then the WAL stream latch. Nothing takes the
// directory latch and then a page latch: commit touches no page (CK-R2);
// abort takes the page first and the directory
// latch inside it, so its record is appended under the page's hold.
// Nothing parks under either - every call here is synchronous.
//
// **The admission holds its delta** (§6.2 steps 2-3 made one step across
// cores). `AdmitInsert` checks and *holds* the row's contribution under the
// directory latch, and `ReserveInsert` converts the hold into the logged
// reservation after placement - so two cores cannot both admit at count 0
// and both reserve, which is what the pure admission of the one-core engine
// could not stop once a second thread existed. A hold is **not** in the
// group header: it counts in every admission and in nothing a checkpoint
// snapshots, and it becomes header exactly when its `ASSERT_RESERVE` is
// appended. `Hold` releases whatever it did not convert, so a statement
// that fails - or parks and re-runs - between the two calls gives back
// what it held.
//
// **The snapshot is taken with the latch held across its records**
// (`VisitSnapshots`). A checkpoint's `ASSERT_SNAPSHOT` must equal the fold
// of every `ASSERT_*` record before it (`assertion_recover.hpp`), and with
// a reserver on another thread that holds only if the header change and
// its record are atomic against the snapshot and its records - which is
// the directory latch around both.

namespace kds::wal {
class WalManager;
}

namespace kds::exec {

// One published assertion, live in the registry: everything the write hook
// needs, resolved once at CREATE (or by future recovery) so the per-write
// cost is lookups and never a catalog scan or a re-parse.
struct LiveAssertion {
    std::uint64_t assertion_id = 0;
    catalog::Oid target_oid = 0;
    std::string name;
    BoundAggregate aggregate = BoundAggregate::kCount;
    std::vector<std::uint16_t> group_cols;  // schema positions
    std::uint16_t sum_col = 0;              // schema position; read for kSum only
    std::string sum_col_name;
    std::vector<std::string> group_col_names;      // for the §4.4 message
    // The BY columns' schema rows: the §4.4 message's type, and what
    // `KeyFor` coerces each written value by, so an INSERT's literal keys
    // the group the build's backfill and a decoded row key it under.
    std::vector<catalog::SysColumnRow> group_columns;
    BoundCabinChainWriter chain;
    BoundCabin cabin;

    // §9's production counters, registry-resident like everything else here
    // - they die with the directory at restart, and SHOW prints them only
    // while the registry holds the assertion, so a zero is never a stale
    // number wearing a fresh face. Monotonic; nothing resets them.
    //
    // `hint_heals` from §9 is deliberately absent: no code path reads a
    // Bound Cabin entry's location hint today (admission is O(1) against
    // the header, and no read path walks entries), so the counter could
    // never move - and a counter nothing can increment is worse than none,
    // the INDEX_PAGE_INIT argument.
    struct Counters {
        std::uint64_t checks = 0;      // admission checks run
        std::uint64_t violations = 0;  // refusals answered
        std::uint64_t reserved = 0;    // entries reserved (arrivals and departures)
        std::uint64_t aborted = 0;     // reservations reversed by abort
    };
    Counters counters;

    LiveAssertion() : cabin(BoundAggregate::kCount, 0) {}
};

// Whether every group in `a`'s recovered directory was keyed from its BY
// values as stored. An INSERT once keyed a `date`, `timestamp` or decimal BY
// value as written (a string), and such a group is one no write reaches any
// more, so the bound it holds is not the bound enforced
// (`docs/spec/assertion.md` §6.2). A mount refuses to adopt the assertion on
// this answer rather than enforce a count that undercounts.
Status CheckGroupKeyKinds(const LiveAssertion& a);

// The registry, and - since RC07 - the checkpoint's snapshot source: it is what
// holds the live directories, so it is what can hand their group headers to a
// checkpoint (AS6a). Implementing the seam here rather than wrapping it
// elsewhere keeps "who owns the directory" and "who can snapshot it" the same
// answer.
class AssertionEnforcer final : public wal::AssertionSnapshotSource {
public:
    // `shared` arms both latches - the instance's registry at `cores > 1`.
    // A registry built unarmed takes neither, which is every fixture's and a
    // one-core instance's shape (`base/latch.hpp`'s G2).
    explicit AssertionEnforcer(bool shared = false)
        : latch_(shared ? std::make_unique<Latch>(LatchKind::kAssertionDirectory) : nullptr) {}
    AssertionEnforcer(const AssertionEnforcer&) = delete;
    AssertionEnforcer& operator=(const AssertionEnforcer&) = delete;

    bool Holds(std::uint64_t assertion_id) const;
    bool AnyOn(catalog::Oid oid) const;
    // What `AdmitAndReserveUpdate` reads of a row whose SET list assigns the
    // columns of `assigned` (`row_codec.hpp`'s masks), or nullopt where no
    // assertion on `oid` groups by or sums one of them: such an UPDATE leaves
    // every aggregate as it is (`assertion.md` §4.2 row 2) and needs no check.
    std::optional<std::uint64_t> UpdateReads(catalog::Oid oid, std::uint64_t assigned) const;

    // ---- What the instance knows about but cannot enforce (PW1c-6c) -----
    //
    // An assertion whose declaration can be read and whose Bound Cabin could
    // not be revived (a failed revive, or a checkpoint whose snapshots do not
    // cover the base - `server/mount_recovery.cpp`). What it buys is the
    // *refusal*: the relation's writes are declined by name instead of
    // admitted unchecked.
    //
    // Deliberately not a `LiveAssertion`: nothing is enforced from this,
    // and holding a directory nobody may append to would put a second
    // writer's shape on a chain that already has one.
    void NoteUnenforceable(catalog::Oid oid, std::uint64_t assertion_id);
    bool CannotEnforce(catalog::Oid oid) const;
    // The refusal a write meets there, asked once per statement by the
    // dispatcher and again per row by the admissions below: since AZ-S3 a
    // checkpoint can mark a relation between two rows of one statement.
    static Status CannotEnforceRefusal();

    // The counters, copied under the latch, or nothing while the registry
    // does not hold the assertion - the caller prints nothing then, rather
    // than zeros that would read as "counted and none happened". A copy
    // rather than a pointer: another core may be moving them.
    std::optional<LiveAssertion::Counters> CountersOf(std::uint64_t assertion_id) const;

    void Adopt(LiveAssertion assertion);
    // **A create's adoption** (AZ-S2, AZ-R2): `log` runs over the new
    // cabin's snapshot and the assertion enters the registry, under **one**
    // hold of the directory latch. Adopted before its publish run, a
    // checkpoint's run of the same id could interleave with it chunk by
    // chunk, and recovery discards both; adopted after, a checkpoint in
    // between wrote a run without it. `log` first, so a refused run adopts
    // nothing. The caller evicts on any later failure.
    Status AdoptLogged(LiveAssertion assertion, const wal::SnapshotVisitor& log);
    // Forgets `assertion_id` in **both** senses: the live directory if the
    // registry holds one, and the unenforceable record if it holds that
    // instead. A DROP says the id, not which.
    void Evict(std::uint64_t assertion_id);

    // The checkpoint's base (AS6a, RC07): every live cabin's group headers,
    // `{group_id, key, count, sum}` and never the entry lists, and never a
    // hold. Keys are owned by the returned value.
    std::vector<wal::AssertionCabinSnapshot> SnapshotAssertions() const;
    // The same, with the directory latch held until `visit` returns - the
    // checkpointer's entry point, so its `ASSERT_SNAPSHOT` records are
    // appended with no `ASSERT_*` record able to land between the headers
    // they carry and their own LSN (the header's snapshot paragraph).
    //
    // **A cabin no run of `record_budget` can carry is failed closed first**
    // (AZ-S3, AZ-R3): evicted and marked unenforceable in the same hold, so
    // its relation's writes are refused `CannotEnforce` until DROP and
    // CREATE, and the checkpoint carries the rest and completes. Admission
    // keeps such a cabin from forming (`SetRecordBudget`); a volume written
    // before it did not.
    Status VisitSnapshots(std::size_t record_budget, const wal::SnapshotVisitor& visit) override;
    // Any assertion live or known unenforceable, under the directory latch
    // (WAL-AI-001, census A1 (b)): a create's base is logged and adopted
    // under that one hold, so a run that reads false here has every later
    // base above its begin record.
    bool AnyDeclared() const override;

    // **The payload one log record may hold**, for admission (AZ-S3): a write
    // that would add a group whose key no record can carry, or take its
    // cabin's snapshot run past `kMaxAssertSnapshotChunks`, is refused
    // `NotImplemented` before anything is placed. Set by every dispatcher with
    // a log, from its `shared_record_payload_bytes()` - the writer's own
    // bound, so a group admission lets in never fails the checkpoint closed;
    // 0, a registry with no log,
    // admits every group, and the writer's refusal is the last line.
    void SetRecordBudget(std::size_t bytes) noexcept {
        record_budget_.store(bytes, std::memory_order_relaxed);
    }

    // ---- An admission's held contribution (AT-S5d) ------------------------
    //
    // What `AdmitInsert` took and `ReserveInsert` has not yet logged. The
    // destructor gives back whatever was not converted, so every exit from
    // the statement between the two calls - a refusal, a failed placement,
    // a borrow that parks and re-runs the statement - releases it. Neither
    // copyable nor movable: it lives in the frame of the one row it admits.
    class Hold {
    public:
        Hold() = default;
        ~Hold() { Release(); }
        Hold(const Hold&) = delete;
        Hold& operator=(const Hold&) = delete;

        void Release();

    private:
        friend class AssertionEnforcer;
        struct Item {
            std::uint64_t serial = 0;
            std::uint64_t assertion_id = 0;
        };
        AssertionEnforcer* owner_ = nullptr;
        std::vector<Item> items_;
    };

    // INSERT's admission - run before the row id is allocated, FK's
    // ordering, so a refusal burns nothing. `values` are the statement's
    // VALUES list: columns after the tuple key, so schema position p is values[p-1].
    // An admitted row's contribution is **held** in `hold` until
    // `ReserveInsert` logs it; mandatory, so no write path can admit a row
    // another core's admission does not see.
    //
    // `reserver`, when given, is filled on a refusal with a transaction
    // whose reservation or hold is part of what refused it - the caller's
    // cue to wait rather than fail (AO-S6e-c). Left at 0 when the refusing
    // aggregate is settled.
    //
    // `columns` is the relation's schema as the statement resolved it, by
    // which a value as written is coerced. A live assertion's own
    // `group_columns` are those of its adoption, and an `ALTER COLUMN ...
    // TYPE` raises a decimal's precision under it (alter.md AL12). Empty - a
    // rig with no catalog - the assertion's own are used.
    Status AdmitInsert(catalog::Oid oid, std::span<const parser::AstValue> values,
                       std::uint64_t writer_txn, Hold& hold, std::uint64_t* reserver = nullptr,
                       std::span<const catalog::SysColumnRow> columns = {});

    // INSERT's reservation, after placement: the arrival entry, the
    // ASSERT_RESERVE record, and the hold becoming header. An assertion the
    // hold does not cover - adopted between the two calls - is admitted
    // here instead, which can refuse: the row is placed by then, so that
    // refusal is the statement's failure and not a wait.
    Status ReserveInsert(storage::PageStore& store, wal::WalManager* wal, std::uint64_t txn_id,
                         Hold& hold, catalog::Oid oid, std::span<const parser::AstValue> values,
                         std::uint64_t tuple_key, PageId row_page, std::uint16_t row_slot);

    // UPDATE's per-row check-and-reserve, §4.2's table. `old_row`/`new_row`
    // are schema-indexed (tuple key at 0). Refusal leaves the row untouched - the
    // caller runs this before the undo record and the overwrite. `columns` as
    // in `AdmitInsert`.
    Status AdmitAndReserveUpdate(storage::PageStore& store, wal::WalManager* wal,
                                 std::uint64_t txn_id, catalog::Oid oid,
                                 std::span<const parser::AstValue> old_row,
                                 std::span<const parser::AstValue> new_row, std::uint64_t tuple_key,
                                 PageId row_page, std::uint16_t row_slot,
                                 std::uint64_t* reserver = nullptr,
                                 std::span<const catalog::SysColumnRow> columns = {});

    // DELETE's per-row departure: maintenance, and an admission only where
    // the row's summed value is negative (the header's paragraph), refused
    // `AssertionViolation` with nothing of this row reserved. `rearriving`
    // is a tuple key UPDATE's new row (schema-indexed, tuple key at 0), whose
    // insert follows in the same statement: a row arriving again in the same
    // group at the same value is not asked. Empty for a DELETE. It carries
    // values as written, so `columns` is `AdmitInsert`'s.
    Status ReserveDelete(storage::PageStore& store, wal::WalManager* wal, std::uint64_t txn_id,
                         catalog::Oid oid, std::span<const parser::AstValue> old_row,
                         std::uint64_t tuple_key, PageId row_page, std::uint16_t row_slot,
                         std::span<const parser::AstValue> rearriving = {},
                         std::span<const catalog::SysColumnRow> columns = {});

    // Transaction end. Commit forgets the transaction's pending set and
    // touches no page and no log: the aggregates were correct from admission,
    // and `kEntryReserved` stays set on a committed entry (CK-R1). Abort
    // reverses each reservation and logs ASSERT_ROLLBACK per entry; a
    // transaction with no pending set is a no-op for both.
    void CommitTxn(std::uint64_t txn_id);
    Status AbortTxn(storage::PageStore& store, wal::WalManager* wal, std::uint64_t txn_id);
    // Whether `txn_id` holds a pending reservation (DX-S2's re-run guard).
    bool HasPending(std::uint64_t txn_id) const;

private:
    // One live assertion and the latch its chain appends under. Held by
    // `shared_ptr` so a reservation that copied it out under the directory
    // latch can finish its page work after a concurrent `Evict` - into a
    // chain no catalog row names any more, which orphans pages and changes
    // no answer.
    struct Live {
        LiveAssertion a;
        std::unique_ptr<Latch> chain_latch;  // null unarmed
    };

    // One applied reservation, remembered so commit and abort can find it.
    struct Reservation {
        std::uint64_t assertion_id = 0;
        std::string key;
        std::uint32_t group_id = 0;
        bool departure = false;
        std::int64_t value = 0;
        PageId page = kInvalidPageId;
        std::uint16_t index = 0;
        // What it moved its group's aggregate by, from its record.
        Int128 signed_value() const { return departure ? -Int128{value} : Int128{value}; }
    };

    // **An undecided lowering is not room** (`assertion.md` §4.3). A
    // reservation is in its group's header from its record, whichever way it
    // moves the aggregate, and its transaction's rollback gives it back with
    // no bound asked. So an admission adds back, for every *other* undecided
    // transaction, the amount by which its reservations on the group net
    // below zero: the group is checked at the highest value any decide of the
    // transactions in flight can leave it at. A transaction's own lowering
    // stays room for itself - both decide together.
    //
    // Kept so that an admission with no such lowering anywhere pays one
    // `lowered_.empty()` and a reservation of a transaction that never
    // lowered a group pays one `lowering_txns_.empty()`:
    //   - `lowering_txns_`: the undecided transactions that have reserved at
    //     least one lowering (a departure of a positive value, an arrival of
    //     a negative one). Entered at its first, with every reservation it
    //     already holds folded into `nets_`; left at its decide.
    //   - `nets_`: for those transactions only, the net of their undecided
    //     reservations per group, zero nets not kept.
    //   - `lowered_`: per group, the sum over transactions of the amount each
    //     nets below zero; a group at zero is not kept, so `empty()` is "no
    //     undecided transaction nets below zero on any group".
    // All under the directory latch. Memory only: a mount starts with every
    // loser's reservations given back by recovery and all three empty.
    struct GroupRef {
        std::uint64_t assertion_id = 0;
        std::uint32_t group_id = 0;
        bool operator==(const GroupRef&) const = default;
    };
    struct TxnGroupRef {
        std::uint64_t txn_id = 0;
        GroupRef group;
        bool operator==(const TxnGroupRef&) const = default;
    };
    struct GroupRefHash {
        static std::size_t Mix(std::uint64_t x) noexcept {
            x ^= x >> 33;
            x *= 0xff51afd7ed558ccdULL;
            x ^= x >> 33;
            return static_cast<std::size_t>(x);
        }
        std::size_t operator()(const GroupRef& g) const noexcept {
            return Mix(g.assertion_id * 0x9e3779b97f4a7c15ULL + g.group_id);
        }
        std::size_t operator()(const TxnGroupRef& t) const noexcept {
            return Mix((*this)(t.group) ^ (t.txn_id * 0xc2b2ae3d27d4eb4fULL));
        }
    };
    // Moves `txn_id`'s net on `group` by `delta` and `lowered_` with it.
    void MoveUndecidedNetLocked(std::uint64_t txn_id, GroupRef group, Int128 delta);
    // One reservation applied for `txn_id`, already in `pending_`.
    void NoteReservedLocked(std::uint64_t txn_id, const Reservation& r);
    // `txn_id` is decided for `reservations`: what is left of their nets is
    // dropped, and the transaction is no longer a lowering one.
    void ForgetUndecidedLocked(std::uint64_t txn_id, std::span<const Reservation> reservations);
    // What every undecided transaction but `txn_id` nets below zero on
    // `key`'s group, 0 for none. Asked only while `lowered_` is not empty.
    Int128 LoweredByOthersLocked(const LiveAssertion& a, const std::string& key,
                                 std::uint64_t txn_id) const;
    // Any transaction other than `exclude_txn` netting below zero on
    // `group`, or 0: who a refusal that only the add-back caused waits for.
    std::uint64_t LowererOnLocked(GroupRef group, std::uint64_t exclude_txn) const;

    // One admitted, unlogged contribution: what an admission's arithmetic,
    // a waiter's `ReserverOnLocked` and a release read.
    struct HeldContribution {
        std::uint64_t txn_id = 0;
        std::uint64_t assertion_id = 0;
        std::string key;
        std::int64_t value = 0;
    };

    // **Who to wait for when an admission is refused** (AO-S6e-c, census
    // row 11). Answers a transaction other than `exclude_txn` whose net
    // reservations and holds on `(assertion_id, key)` are positive, or 0
    // when none is. `AdmitLocked` then names a transaction whose undecided
    // lowering alone refused the row (`LowererOnLocked`: its commit admits
    // the re-run, its rollback makes the refusal true), and with neither the
    // aggregate that refused is settled - the refusal is true and no wait
    // could change it. Any one of them, not
    // all: the caller waits for that decide and asks again. Whether it is
    // still in flight is the caller's question - the enforcer holds no
    // transaction manager, and `NoteBlockingWriter` tests it anyway. On the
    // refusal path only: an admitted write never asks.
    std::uint64_t ReserverOnLocked(std::uint64_t assertion_id, const std::string& key,
                                   std::uint64_t exclude_txn) const;

    // Under the directory latch, all of these. `AdmitLocked` is the one
    // admission: whether `check` more fits `key`'s group with every held
    // contribution counted (no check at all when `check` is empty), the
    // violation naming `row` when it does not - with `reserver` filled if
    // given - and otherwise `hold` held for `txn_id` under the serial it
    // answers. The amount checked and the amount held differ for an
    // `UPDATE` (`AdmitAndReserveUpdate` says why); an `INSERT` passes one
    // number to both.
    StatusOr<std::uint64_t> AdmitLocked(LiveAssertion& a, const std::string& key,
                                        std::optional<std::int64_t> check, std::int64_t hold,
                                        std::uint64_t txn_id,
                                        std::span<const parser::AstValue> row,
                                        std::size_t first_col_pos, std::uint64_t* reserver);
    // A departure's admission: `leaving` is the contribution going. A
    // negative one is the arrival of `-leaving` to `AdmitLocked`, checked and
    // held, answering its serial; any other answers 0, nothing asked or held.
    StatusOr<std::uint64_t> AdmitDepartureLocked(LiveAssertion& a, const std::string& key,
                                                 std::int64_t leaving, std::uint64_t txn_id,
                                                 std::span<const parser::AstValue> old_row,
                                                 std::uint64_t* reserver);
    void ReleaseHoldLocked(std::uint64_t serial);
    std::vector<wal::AssertionCabinSnapshot> SnapshotLocked() const;
    void PublishDeclaredLocked() noexcept;
    // AZ-S3's admission door, for a key that would open a group.
    Status AdmitGroupLocked(const LiveAssertion& a, const std::string& key) const;
    void EvictLocked(std::uint64_t assertion_id);
    void NoteUnenforceableLocked(catalog::Oid oid, std::uint64_t assertion_id);
    // `Adopt`'s two halves: the directory built outside the latch, entered
    // under it.
    std::shared_ptr<Live> MakeLive(LiveAssertion assertion) const;
    void AdoptLocked(std::shared_ptr<Live> live);

    // **Nothing declared, asked without the latch** (the AT-S5d review). The
    // write path asks the registry on every row of every relation, and a
    // latch every core takes for a relation that carries no assertion is a
    // cost with nothing behind it. `declared_` is the count of relations
    // with a live or unenforceable assertion, published under the latch by
    // the three calls that change it; reading 0 just before an adoption is
    // what taking the latch just before it reads, so the answer is no
    // staler than the latched one.
    bool NothingDeclared() const noexcept {
        return declared_.load(std::memory_order_acquire) == 0;
    }

    // **Nothing ever reserved, asked without the latch**: every writing
    // transaction's decide asks `HasPending`, `CommitTxn` or `AbortTxn`, and
    // on an instance that has reserved nothing the latch would be one word
    // every core's commits write for an empty map. Set under the latch by the
    // first reservation and never cleared: a dropped assertion can leave a
    // reservation pending, so `NothingDeclared` is not the question. Sound
    // without the latch because a transaction's own reservations are made by
    // the core that decides it, before it decides.
    bool NothingReserved() const noexcept {
        return !reserved_ever_.load(std::memory_order_acquire);
    }

    // Appends one entry and logs it, the header change and the hold's
    // conversion (`serial`, 0 for none) atomic with the record under the
    // directory latch; the page work runs under `live`'s chain latch only.
    Status ReserveOne(storage::PageStore& store, wal::WalManager* wal, std::uint64_t txn_id,
                      Live& live, const std::string& key, bool departure, std::int64_t value,
                      std::uint64_t tuple_key, PageId row_page, std::uint16_t row_slot,
                      std::uint64_t serial);

    std::vector<std::shared_ptr<Live>> OnLocked(catalog::Oid oid) const;

    std::unique_ptr<Latch> latch_;  // the directory latch; null unarmed
    std::unordered_map<std::uint64_t, std::shared_ptr<Live>> live_;
    std::unordered_map<catalog::Oid, std::vector<std::uint64_t>> by_oid_;
    // The oids of `NoteUnenforceable`, with the ids that made them so - the
    // ids so that adopting one later clears exactly it and not its
    // relation's others.
    std::unordered_map<catalog::Oid, std::vector<std::uint64_t>> unenforceable_;
    std::unordered_map<std::uint64_t, std::vector<Reservation>> pending_;
    // The reservations `AbortTxn` has taken out of `pending_` and not yet given
    // back, so a checkpoint taken between two of its steps still lists them
    // (CL-R1): the headers count them until each `Unapply`.
    std::unordered_map<std::uint64_t, std::vector<Reservation>> aborting_;
    std::unordered_set<std::uint64_t> lowering_txns_;
    std::unordered_map<TxnGroupRef, Int128, GroupRefHash> nets_;
    std::unordered_map<GroupRef, Int128, GroupRefHash> lowered_;
    // Held contributions by serial. Bounded by the rows in flight - one per
    // statement per assertion - so an admission sums it by scanning.
    std::unordered_map<std::uint64_t, HeldContribution> holds_;
    std::uint64_t next_hold_serial_ = 0;
    std::atomic<std::size_t> declared_{0};
    std::atomic<bool> reserved_ever_{false};
    std::atomic<std::size_t> record_budget_{0};  // 0: no log, no door
};

}  // namespace kds::exec
