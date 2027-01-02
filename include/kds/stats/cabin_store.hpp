#pragma once

#include <array>
#include <cstdint>
#include <deque>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "kds/base/common.hpp"
#include "kds/base/current_core.hpp"
#include "kds/base/latch.hpp"
#include "kds/parser/ast.hpp"
#include "kds/sched/wait_state.hpp"
#include "kds/stats/counter_table.hpp"
#include "kds/stats/per_core_ring.hpp"

namespace kds::stats {
// Forward-declared rather than included: the store only holds a pointer
// and forwards through it (optimizer_signals.hpp), and an include here
// would put the optimizer's header under every file that touches a Cabin.
class OptimizerSignals;
}  // namespace kds::stats

// The Cabin runtime store: the observed sets, the sighting counter, and the
// policy that decides when a value becomes observed
// (docs/spec/cabin.md §§3-5, docs/cabin-workplan.md CB04).
//
// ---- What "observed" means, precisely -----------------------------------
//
// **Observed ⇒ complete, superset form, per snapshot.** For an observed
// value `v`, this store's entry set is a *superset* of the tuple keys of every
// visible tuple whose key column equals `v`. Missing a qualifying tuple key
// violates authority; a surplus entry never does, because the reader
// subtracts it - MVCC visibility plus a re-check of the key equality, both
// of which happen anyway on the authoritative path (spec §4).
//
// Three rules follow, and none of them is a preference:
//
//   1. **Maintenance is append-only.** INSERT appends if the new value is
//      observed; DELETE does nothing; UPDATE v→v′ appends to v′ and leaves
//      v's entry alone. Removing on the hot path is *incorrect*, not merely
//      unnecessary: an older snapshot may still be entitled to match the
//      row through the undo chain.
//   2. **A cap refuses to observe; it never truncates a set.** A truncated
//      set marked observed is precisely the "missing a qualifying tuple key" the
//      invariant forbids - a wrong answer, not a smaller one.
//   3. **Un-observing is always legal**, and is therefore the correct
//      response to *any* failure here. Dropping a value returns queries for
//      it to the authoritative scan: a performance event. This is what lets
//      an authoritative structure be evictable at all (§1's corollary), and
//      it is the value-granular analogue of Waystone's invariant 8.
//
// ---- Why this can live in memory ----------------------------------------
//
// §9 makes Cabin pages **unlogged authoritative**: the completeness promise
// holds only while the system is up and the write hook is live, so recovery
// declares every Cabin fully unobserved and traffic rebuilds them. v1 takes
// that to its conclusion and keeps the sets in memory only. What persists is
// the `sys.cabins` row - that a Cabin *exists*, which is DDL.
//
// ---- Why a scan can safely fill it --------------------------------------
//
// The classic build-by-observation hazard is a write slipping between the
// recording scan and the mark. A write and a read run where the session
// is, and one store serves every core (AT-S5..S7), so two reactors reach
// one set (the owning-core argument's history is at cf889b63).
//
// What closes it is `BeginRecording`, and it is the reason a build is
// announced rather than simply committed. Announcing installs the set
// **empty and unservable**, so the write hook appends into it from the
// instant the walk begins: a write on any core during the walk is in the
// set before the walk's own matches are merged in. What the announce
// cannot cover - a write already made when it ran - is the banking gate's,
// and §6a states the two halves as one rule. The Keystone issue-once
// invariant (K1) is what makes a stored tuple key a name that can dangle, and the
// key re-check is what keeps a re-named rolled-back or deleted key from
// mis-attributing (`heap-and-tuple.md` §4.1c).
//
// **Concurrency: one store for the instance, partitioned by `cabin_id`**
// (AT-S7; AR1 §11's second shape, marked as AT-0 item 9 on 2026-09-23).
// Every core observes into it and serves from it, so the tables below are
// shared and each partition carries its own latch. `cabin_id` is AR1's
// named partition prefix, which also keeps a cabin's whole state - its
// values, its sightings and its `CabinInfo` - inside one partition, so a
// per-cabin operation takes one latch rather than all of them.
//
// **What a reader holds while it works is a `CabinSet`, never a pointer
// into a table**: another core's append would reallocate a vector under
// the loop, and an `Unobserve` would erase it. The handle holds the set
// alive through a `shared_ptr` and reads each entry under its partition's
// latch, so nothing is held across the page reads the serve makes.
//
// It **never fails a statement**: every policy path returns void or a bool,
// exactly as `TrailRecorder` does. A Cabin that cannot record is a Cabin
// that stays unobserved, which is the state every value starts in.

namespace kds::stats {

// Bit 0 of `CabinEntry::flags`: the location hint is worth trying.
//
// Cleared - never the entry dropped - when a hint has been proven wrong and
// there was nothing better to heal it with. The **tuple key is the authority**
// (C2), so an entry with no usable hint is still a complete, correct entry;
// it just costs a descent.
inline constexpr std::uint16_t kCabinHintValid = 0x1;

// One entry of one value's set: the authoritative half and the advisory
// half, in 24 bytes (spec §3, C2 + C6).
//
// **Authority lives in the tuple key, never in the location.** Under K1 a committed
// tuple's Keystone id is rebound only after its row was deleted, so a stored
// tuple key can dangle and names another committed row only then. That key, and a
// tuple key an insert left before rolling back, can be named again (W12, BD-R4,
// BH), and that is why every serve re-checks MVCC and the key column (§4):
// authority is the tuple key plus that re-check, never the
// location. That buys relocation invariance (a leaf division or compaction
// moves rows without touching a Cabin; no mover exists, heap-and-tuple.md
// §7.1), no incarnation protocol, and
// "dangling ⇒ skip now, droppable on sight".
//
// The location is waystone-class advice riding on cabin-class truth: it is
// verified by the reader under the same rules and the *same code* as a
// waystone entry (exec/tuple_verify.hpp), and any failure falls back to the
// tuple key. Hints cost nothing to produce - the recording scan and the write hook
// both hold the location in hand when they write the entry.
struct CabinEntry {
    std::uint64_t tuple_key = 0;
    PageId page_id = kInvalidPageId;

    // The page's page epoch at the time the entry was written or last
    // healed (docs/spec/heap-and-tuple.md §3.1a R4; recorded and compared for
    // real since workplan PX04 - the field was here from C6, written 0
    // while the engine had no epoch, precisely so there would be nowhere
    // for the check *not* to happen the day it landed). Compared in
    // `exec/tuple_verify.hpp`, the one shared verifier; a mismatch is a
    // hint miss, resolved through the tuple key like every other miss. Until a
    // mover exists every page's epoch is 0 and the comparison's inputs are
    // constant.
    std::uint32_t page_epoch = 0;

    std::uint16_t slot = 0;
    std::uint16_t flags = 0;
    std::uint32_t reserved = 0;

    bool hint_valid() const noexcept {
        return (flags & kCabinHintValid) != 0 && page_id != kInvalidPageId;
    }
};

static_assert(sizeof(CabinEntry) == 24, "C6 fixes the entry at 24 bytes");

// The identity of one entry set: a Cabin, and one value of its key column.
//
// The value is held **by value**, not hashed to an integer. A hash would
// make two distinct values share a set, and a Cabin's set is authoritative -
// so where Waystone's `arg_hash` can afford a collision (it costs a replay),
// a collision here would serve one value's rows for another's. Cheap to say
// and expensive to get wrong, so it is said in the type.
struct CabinKey {
    std::uint64_t cabin_id = 0;
    parser::ValueType type = parser::ValueType::kNull;
    std::int64_t int_val = 0;
    std::string str_val;

    bool operator==(const CabinKey&) const noexcept = default;
};

struct CabinKeyHash {
    std::size_t operator()(const CabinKey& key) const noexcept;
};

// The value half of a key, `cabin_id` left 0 - the Cabin's value identity
// for anything that needs it without being a Cabin (the statement-local
// inner build, workplan JB2, is the first). A zero cabin_id is not a cabin
// and MakeCabinKey below refuses it, so a value-only key handed to a
// CabinStore by mistake can never match a stored entry set: it fails
// closed, as a miss, instead of serving an authoritative set it does not
// name.
//
// Two kinds are refused, for one reason each. **kNull**: `WHERE c = NULL` is
// not an equality any SQL evaluates to true, so a set keyed on NULL would
// answer a predicate that never matches - and NULLs are not storable today
// regardless. **kParam**: a `$x` is a value *position* with no value in it,
// and nothing constructs one since declared patterns were withdrawn
// (parser/ast.hpp) - the arm is unreachable and kept with the enumerator.
std::optional<CabinKey> MakeValueKey(const parser::AstValue& value);

// The key for `value` in `cabin_id`, or nullopt for a zero cabin_id or a
// value MakeValueKey refuses - the refusal reasons are its.
std::optional<CabinKey> MakeCabinKey(std::uint64_t cabin_id, const parser::AstValue& value);

// §8's budget is `[OPEN]` - per-cabin page budget, per-value set caps,
// demotion of write-hot values - so the numbers live here, are `[PROPOSED]`,
// and are configurable (`cabin_max_values`, `cabin_max_entries_per_value`).
// Nothing may depend on either value; what the code depends on is rule 2
// above, which holds whatever the numbers are.
struct CabinLimits {
    std::size_t max_values = 4096;
    std::size_t max_entries_per_value = 4096;
};

// The storage one value's entries live in. A `deque` rather than a
// `vector` because an append must not move the entries a reader is walking
// (`NoteWrite` appends while a serve runs on another core), and a `deque`
// never relocates an element it already holds.
//
// **`banked_lsn`: the snapshot the set is complete for** (KG-521, `cabin.md`
// §6a). A set is a superset of what is visible at that snapshot and every
// later one - the write hook appends from the announce on - but not of what
// an older snapshot sees: a row a commit below it deleted, or moved off the
// value, is in no entry. A reader that holds a view and no transaction id
// (`BEGIN READ ONLY`, an autocommit `SELECT`) is invisible to the bank's
// gate, so `Find` serves a set only to a reader at or above this mark.
//
// A walk under the all-visible view (`ReadView::Everything`, an instance with
// no transaction manager, where no commit ever lands) banks at 0: its set is
// complete for every reader. `BankedLsnOf` is the one spelling of that.
template <typename View>
constexpr std::uint64_t BankedLsnOf(const View& view) noexcept {
    return view.sees_everything ? 0 : view.snapshot_lsn;
}
struct CabinEntrySet : std::deque<CabinEntry> {
    using std::deque<CabinEntry>::deque;
    std::uint64_t banked_lsn = 0;
};

class CabinStore;

// **A reader's stable view of one value's set** (AT-S7). It is what `Find`
// answers with, and it is the engine's own `InnerBuild::Bucket` contract
// applied to the Cabin: a handle that names entries rather than pointing at
// them, so nothing another core does to the store can invalidate it.
//
// Three things make it stable, and each is load-bearing:
//
//   - **The set outlives its removal.** The handle holds a `shared_ptr` to
//     the entry storage, so an `Unobserve`, a `Discard` or the cap's
//     un-observe may drop the store's reference while this reader walks on.
//   - **The count is fixed when the handle is taken.** An entry appended
//     after that is outside the view, which is not a missed row: the
//     appending write is younger than this reader's snapshot, so its row is
//     invisible to this reader's view whatever the set says.
//   - **Each entry is read under the partition's latch**, by value. The
//     fields a heal writes are plain integers, so an unlatched read beside
//     a concurrent heal would be a data race rather than a stale hint.
class CabinSet {
public:
    CabinSet() = default;

    bool valid() const noexcept { return entries_ != nullptr; }
    std::size_t size() const noexcept { return count_; }
    bool empty() const noexcept { return count_ == 0; }

    // Entry `i`, by value, under the partition's latch. Out of range is a
    // default entry rather than a refusal: the count is this handle's own
    // and a caller past it is a caller bug, which an empty entry makes
    // visible at the hint check rather than by undefined behaviour.
    CabinEntry At(std::size_t i) const;

    // Every entry, appended to `out` under one hold of the latch.
    void CopyTo(std::vector<CabinEntry>& out) const;

    // **The heal, by index** (C6). The reader proved the hint wrong and has
    // a better one; the store writes it under the partition's latch, where
    // the matching read above takes it. A no-op past the count, for `At`'s
    // reason.
    void Heal(std::size_t i, PageId page_id, std::uint16_t slot, std::uint32_t page_epoch) const;

private:
    friend class CabinStore;
    CabinSet(CabinStore* store, std::size_t partition,
             std::shared_ptr<CabinEntrySet> entries, std::size_t count) noexcept
        : store_(store), entries_(std::move(entries)), count_(count), partition_(partition) {}

    CabinStore* store_ = nullptr;
    std::shared_ptr<CabinEntrySet> entries_;
    std::size_t count_ = 0;
    std::size_t partition_ = 0;
};

class CabinStore {
    // The handle reads and heals an entry under its partition's latch, so
    // it reaches `partitions_` - and nothing else does.
    friend class CabinSet;

public:
    // **How many partitions the instance's store has.** One latch each, and
    // a cabin's whole state lives in exactly one of them (`cabin_id` is the
    // index's input), so a per-cabin operation takes one latch.
    //
    // 16 rather than a core count: the store is not per core and the
    // contention it spreads is per *cabin*, so the number to beat is how
    // many cabins are written at once, which no measurement has yet named.
    static constexpr std::size_t kPartitions = 16;

    // Sightings held before the table is cleared. `TrailRecorder`'s policy
    // verbatim, including the crudest-possible eviction: overflow clears the
    // whole table, which merely restarts counting - a value loses a sighting
    // and needs one more execution to be observed. A performance event.
    static constexpr std::size_t kMaxSightings = 4096;

    // Executions of a value before its set is recorded.
    //
    // `n = 2` for a Cabin the engine created: the policy `docs/spec/parser-v2.md`
    // J5 settled for trails, reused rather than invented a second time. The
    // first miss only counts, the second records. Two is the smallest n that
    // excludes the one-shot query, and a Cabin's per-value cost - a
    // directory probe on every write to the relation - is exactly what a
    // one-shot value should not buy.
    //
    // `n = 1` for a **declared** Cabin - `CREATE CABIN`, or a `CABIN` clause
    // on the column at CREATE TABLE: the declaration *is* the evidence n=2
    // waits for - an operator who wrote `CABIN` on a column has already
    // said it is probed by value.
    static constexpr std::uint8_t kAutoRecordThreshold = 2;
    static constexpr std::uint8_t kDeclaredRecordThreshold = 1;

    struct Stats {
        std::uint64_t hits = 0;             // probes served from an observed set
        std::uint64_t misses = 0;           // probes that fell through to a scan
        std::uint64_t recordings = 0;       // values that became observed
        std::uint64_t appends = 0;          // write-hook appends performed
        std::uint64_t unobserved = 0;       // values dropped, for any reason
        std::uint64_t cap_refusals = 0;     // values not observed, at a cap
        std::uint64_t sighting_clears = 0;  // sighting table cleared wholesale
        // Walks that would have recorded and were declined because the
        // view could still be contradicted (§6a). Nonzero is normal on a
        // transactional workload and is the number that says *why* a Cabin
        // is not filling, which no other counter can distinguish from
        // "nobody probed it".
        std::uint64_t unbankable_views = 0;
    };

    // What one Cabin holds and how it has been doing. Per cabin rather than
    // global so `SHOW CABINS` can answer "is this Cabin earning its write
    // hook" - which is the question §8's demotion policy will need, and
    // which a global counter cannot answer for one Cabin among several.
    struct CabinInfo {
        std::size_t values = 0;
        std::size_t entries = 0;
        std::uint64_t hits = 0;
        std::uint64_t misses = 0;
        std::uint64_t recordings = 0;
        std::uint64_t appends = 0;
    };

    // **`shared` arms the latches** (BP-H3; census in
    // workorder-bp-per-core-residue.md section 7): `Expeditor` passes
    // `cores > 1`. Armed by default, for the embedded callers and rigs.
    explicit CabinStore(CabinLimits limits = CabinLimits(), bool shared = true) noexcept
        : shared_(shared), limits_(limits) {}

    bool shared() const noexcept { return shared_; }

    // ---- Read path ------------------------------------------------------

    // The entry set for `key`, or **nullptr when the value is not
    // observed**. Those two are entirely different answers: a non-null
    // empty set is an authoritative "no rows", and nullptr means "scan, this
    // Cabin knows nothing about that value".
    //
    // **A handle, not a pointer** (AT-S7): `CabinSet` says what it
    // guarantees and why. An invalid handle is the nullptr this used to
    // answer with - `valid()` is the test - and the two answers stay as
    // different as they were.
    //
    // **Only to a reader the set is complete for** (KG-521): a set banked
    // above `reader_snapshot_lsn` answers "not observed", and the reader
    // walks. `kAnySnapshot` is for a caller that answers no query from the
    // set (the controller's heal, which rewrites hints).
    static constexpr std::uint64_t kAnySnapshot = ~std::uint64_t{0};
    CabinSet Find(const CabinKey& key, std::uint64_t reader_snapshot_lsn);

    // Counts a probe that was served / that fell through. Split from Find()
    // so a caller may look without being counted (tests, inspection), and so
    // the miss is counted once at the decision point rather than once per
    // fallback path. **A count takes no latch** (`docs/rules/rules.md` §3a,
    // DL-S1): the calling core's own words, below.
    void NoteHit(std::uint64_t cabin_id);
    void NoteMiss(std::uint64_t cabin_id);

    // Counts a C6 location hint's verification outcome, per cabin. The
    // callers are the two hint sites that already bump the per-step
    // counters (step_vm's ServeFromCabin, fk_check's reverse fast path) -
    // this is the per-*cabin* attribution those per-step counters cannot
    // carry, and the cabin optimizer's S3 needs (workplan PHY01).
    void NoteHint(std::uint64_t cabin_id, bool ok);

    // Where the optimizer's decayed quality signals live, when a collector
    // exists (cabin-controller.md §II.2 S3). Null is the ordinary
    // no-optimizer configuration and costs one predicate per note. The
    // store forwards and never owns: eviction, snapshotting and caps are
    // the collector's policy, not this class's - and so is the switch: a
    // collector whose consumer is off takes no note (`rules.md` §3a).
    void set_signals(OptimizerSignals* signals) noexcept { signals_ = signals; }

    // ---- Recording ------------------------------------------------------

    // Bumps `key`'s sighting count and returns the new value, clearing the
    // table wholesale if it is full. Saturates at 255 rather than wrapping:
    // a wrapped count would send a hot value back below the threshold.
    std::uint8_t Observe(const CabinKey& key);

    // Whether a value with this many sightings should record now. The policy
    // lives in one place and this is it.
    //
    // `declared` is "**the declaration speaks for this probe**", not "the
    // Cabin is declared" - the two parted at CB14 (cabin.md §4a): a
    // correlated probe's key is a value no operator named, so it passes
    // false however the Cabin was created. The caller owns that test
    // because only the caller knows the probe's shape.
    bool WouldRecord(std::uint8_t sightings, bool declared) const noexcept {
        return sightings >= (declared ? kDeclaredRecordThreshold : kAutoRecordThreshold);
    }

    // Whether Commit could possibly accept a set for `key` today - the
    // per-cabin value cap, asked **before** a recording walk is paid for.
    // Without this gate a cap-refused value re-armed on every probe, and
    // under CB13's completion license each doomed attempt was a full
    // relation walk (the bug cabin.md §4a's cap paragraph records).
    // The entry cap cannot be asked here - a set's size is only known
    // mid-walk - so the recording path bounds that one itself. A false is
    // never an error: the value simply stays unobserved (rule 2).
    bool MayObserve(const CabinKey& key) const;

    // Counts a value refused ahead of its walk (MayObserve's value-cap
    // half) - the same `cap_refusals` Commit counts, so `SHOW CABINS`'
    // signal does not go dark because the refusal moved earlier. It is
    // printed there beside `unbankable_views`, the store-wide pair that
    // answers "why is this Cabin not filling".
    void NoteCapRefusal();

    // A recording walk declined because its view is not one a set may be
    // banked from: an in-flight transaction can still make a row it could
    // not see live, and its own transaction's uncommitted DELETE can be
    // rolled back under it (§6a, and the header's authority rule above).
    void NoteUnbankableView();

    // A key whose set outgrew the per-value entry cap mid-recording. The
    // mark is **sticky**: sets only grow under append-only maintenance, so
    // re-attempting on the next probe was doomed work re-armed forever -
    // the completion-license bug cabin.md §4a's cap paragraph records.
    // What clears it: `Unobserve` (the heal path - the world provably
    // changed) and the sighting table's wholesale reset (the store's one
    // crude eviction). An UPDATE moving rows *away* from the value can
    // shrink a future set below the cap with no hook firing for the old
    // value - the mark outliving that is a performance conservatism §8's
    // open budget policy owns, never a wrong answer.
    void NoteEntryCapRefusal(const CabinKey& key);

    // The per-value entry cap, for the recording path's mid-walk bound.
    std::size_t max_values() const noexcept { return limits_.max_values; }
    std::size_t max_entries_per_value() const noexcept {
        return limits_.max_entries_per_value;
    }

    // **Announces a build for `key`** (AT-S7), installing an empty set that
    // `Find` refuses to serve and that `NoteWrite` appends to. Returns
    // false when the value may not be built - it is already observed, a
    // build is already announced, or the per-cabin value cap is in the way
    // - and a false answer means the caller must not walk-and-commit.
    //
    // **Why an announce exists at all**: the write hook is a no-op on an
    // unobserved value, so without one every write between the walk's
    // start and its commit would vanish - writes from cores the walk
    // cannot stop. An announced set
    // collects them instead, and `Commit` merges the walk's matches into
    // what the hook has already put there. A surplus entry is legal (§1);
    // a missing one is the C1 break.
    //
    // Every announce must be ended - `Commit` or `CancelRecording` - or the
    // value stays unservable for the life of the store.
    bool BeginRecording(const CabinKey& key);

    // Ends an announce without banking: the set and its mark go, and the
    // value is unobserved again, which is where it started.
    void CancelRecording(const CabinKey& key);

    // Marks `key` observed with `entries` as its set. Returns false when the
    // value was **not** observed - a cap was in the way, or a write that
    // arrived during an announced build could not be kept - which is a
    // complete answer and never an error.
    //
    // The caller must only reach here from a walk that **completed**: a
    // partial walk's matches are not a superset of anything, and a set
    // recorded from one would be missing exactly the rows the walk did not
    // reach. Not checkable from inside this class, which is why it is
    // stated at both ends (see step_vm.cpp's recording branch).
    //
    // `banked_lsn` is the snapshot the walk read at; `Find` serves the set
    // to no reader below it (KG-521).
    bool Commit(const CabinKey& key, std::vector<CabinEntry> entries, std::uint64_t banked_lsn);

    // **The batch heal's write-back** (workplan PHY04's HEAL). Replaces the
    // first `viewed` entries of `key`'s set with `entries` and **keeps
    // everything appended after them**.
    //
    // The tail is the whole reason this is not a `Commit`. A `CabinSet`'s
    // count is fixed when the handle is taken, so a heal that walks the
    // handle and then commits what it rebuilt would replace the set with a
    // value that cannot include what the write hook appended while it
    // walked - and with one store for the instance those appends come from
    // cores the heal cannot stop. Dropping them leaves the set missing a
    // live tuple key, which is the C1 break; keeping them is what the old
    // edit-the-vector-in-place heal got for free and what one store took
    // away.
    //
    // **`viewed` is the handle the heal walked, not a count**, and that is
    // what makes the write-back safe against a set replaced under it: an
    // `Unobserve` and a re-record between the walk and this call install a
    // different set, and overwriting its first N entries with a rebuild of
    // someone else's would drop whatever it holds there. The handle names
    // the storage it read, so a set that is no longer that storage is left
    // alone.
    //
    // A no-op wherever there is no set to heal: the value is not observed,
    // the set is not the one `viewed` names, an announce owns it until its
    // own `Commit`, or the result would pass the per-value cap - in which
    // case the set stands as it was, which is always legal because what
    // stands is still a superset.
    void Rebuild(const CabinKey& key, const CabinSet& viewed, std::vector<CabinEntry> entries);

    // Drops a value's set and its observed mark, returning queries for it to
    // the authoritative scan path. Always legal, by §1's corollary - which
    // is what makes it the right answer to a failed append, a cap, or any
    // other surprise.
    void Unobserve(const CabinKey& key);

    // Drops every observed set and every sighting belonging to one Cabin,
    // **leaving the Cabin and its accounting in place**. CC10's pre-grant
    // discard (`docs/spec/cabin.md` §4b, `crosscore.md` CC10): the sets
    // were banked from a walk that reached the whole relation and nothing
    // in a set records what walk made it, so they go before the grant
    // that creates a second owner. The Cabin itself still exists and
    // re-observes, which is why this does not erase `info_` — zeroing a
    // Cabin's history here would zero the very counters that price the
    // discard.
    //
    // Returns how many value sets were dropped, which is what the
    // `cabin_split_discard` counter records. Always legal by §1's
    // corollary: every dropped value returns to the authoritative scan.
    std::size_t Discard(std::uint64_t cabin_id);

    // Drops everything belonging to one Cabin, its accounting included,
    // but for the marks of announced builds: as after a `Discard`, such a
    // build's `Commit` banks nothing, and ends the mark.
    // `DROP CABIN`'s runtime half - the Cabin is gone, so its history is
    // not a series anything can continue.
    //
    // Late is fine: the compiler stops emitting cabin probes the moment the
    // catalog row is gone, so a set nobody can reach costs memory and never
    // an answer.
    void Forget(std::uint64_t cabin_id);

    // ---- Write path -----------------------------------------------------

    // The witness (§5). Appends `entry` to `key`'s set **if that value is
    // observed**, and does nothing at all if it is not - which is the common
    // case and the whole reason the hook is affordable.
    //
    // At the per-value cap it **un-observes** instead of appending, because
    // the alternative - dropping the append and keeping the mark - is the
    // one outcome that breaks completeness.
    void NoteWrite(const CabinKey& key, const CabinEntry& entry);

    // ---- Inspection -----------------------------------------------------

    // **By value**: every core's words summed as they stand, no latch
    // (DL-S1), so the totals may differ by a count in flight.
    Stats stats() const;
    // Probes whose Cabin a core's part could not take, over every core.
    std::uint64_t use_dropped() const noexcept;
    CabinInfo InfoFor(std::uint64_t cabin_id) const;
    std::size_t observed_value_count() const;

    // The cabin optimizer's two worklists (workplan PHY04), sorted for
    // deterministic builds. `SightedUnobservedOf` is EXTEND's seed - the
    // values traffic has probed that no set answers for yet, exactly
    // §II.5's "the predicate values that generated the evidence" - and
    // `ObservedValuesOf` is HEAL's, the sets whose hints a batch
    // re-validation walks.
    std::vector<CabinKey> SightedUnobservedOf(std::uint64_t cabin_id) const;
    std::vector<CabinKey> ObservedValuesOf(std::uint64_t cabin_id) const;

private:
    // A whole entry set arriving or leaving, so `values` and `entries` are
    // maintained in one place rather than at each of the four sites that can
    // create or drop one. An *append* is not a set and does not go through
    // here - it moves `entries` alone.
    struct Partition {
        mutable Latch latch{LatchKind::kCabinPartition};
        std::unordered_map<CabinKey, std::shared_ptr<CabinEntrySet>, CabinKeyHash> observed;
        std::unordered_map<CabinKey, std::uint8_t, CabinKeyHash> sightings;
        // Keys past the per-value entry cap - see NoteEntryCapRefusal.
        std::unordered_set<CabinKey, CabinKeyHash> entry_capped;
        // Announced builds: the key is in `observed` and **not servable**.
        // The mapped value is whether the build is still good - a cap or an
        // `Unobserve` during the walk sets it false, and `Commit` then
        // refuses rather than banking a set the store has already declared
        // it cannot keep. Bounded by the builds in flight, which is at most
        // one per core.
        std::unordered_map<CabinKey, bool, CabinKeyHash> building;
        std::unordered_map<std::uint64_t, CabinInfo> info;
    };

    // Called from inside a partition's latch and taking neither: the
    // `Locked` suffix is the contract (AT-S7).
    void AddSetLocked(Partition& part, std::uint64_t cabin_id, std::size_t entries);
    void RemoveSetLocked(Partition& part, std::uint64_t cabin_id, std::size_t entries);

    // **One partition's whole state, under one latch.** Everything keyed
    // by a `cabin_id` that hashes here lives here, which is what makes a
    // per-cabin operation - `Discard`, `Forget`, `InfoFor` - one latch
    // rather than sixteen.
    //
    // `observed_` holds a `shared_ptr` per value so a reader's `CabinSet`
    // can outlive the erase that removes it from the map. The extra
    // indirection is one allocation per *observed value*, not per entry
    // and not per probe.

    // Which partition a cabin's state lives in. A cabin id is issued by the
    // catalog and dense, so the low bits spread; the multiply is there so
    // two cabins on one relation do not land together by construction.
    static std::size_t PartitionOf(std::uint64_t cabin_id) noexcept {
        // The shift alone lands in [0, 16), so no modulo follows it - and
        // the assert is what keeps that true if the count ever moves.
        static_assert(kPartitions == 16, "the >> 60 below is the partition count, spelled once");
        return static_cast<std::size_t>((cabin_id * 0x9E3779B97F4A7C15ULL) >> 60);
    }
    Partition& PartitionFor(std::uint64_t cabin_id) noexcept {
        return partitions_[PartitionOf(cabin_id)];
    }
    const Partition& PartitionFor(std::uint64_t cabin_id) const noexcept {
        return partitions_[PartitionOf(cabin_id)];
    }

    // ---- The counters: a core's own words, no latch (DL-S1) --------------
    //
    // `Stats` is the instance's totals and a Cabin's `hits` and `misses` are
    // its probes' - statistics, both (`docs/rules/rules.md` §3a). Each is
    // kept as relaxed single-writer words in the calling core's part
    // (`CurrentCore()`), so a count takes nothing a statement on another
    // core can hold - and nothing at all, a write's included, which counts
    // under its leaf's exclusive hold. `stats()` and `InfoFor` sum the
    // parts as the words stand. Two threads counting as one core lose
    // counts and nothing else. A Cabin's `recordings`, `appends`, `values`
    // and `entries` stay in its partition: they move under the latch the
    // set's own change already holds, and `values` is a cap's input.
    struct StatsWords {
        sched::RelaxedU64 hits;
        sched::RelaxedU64 misses;
        sched::RelaxedU64 recordings;
        sched::RelaxedU64 appends;
        sched::RelaxedU64 unobserved;
        sched::RelaxedU64 cap_refusals;
        sched::RelaxedU64 sighting_clears;
        sched::RelaxedU64 unbankable_views;
    };
    // A line of its own a core, so no two cores write one.
    struct alignas(64) StatsPart {
        StatsWords words;
    };
    StatsWords& MyStats() noexcept { return stats_parts_[CurrentCore() % kStatsParts].words; }

    struct CabinUse {
        sched::RelaxedU64 hits;
        sched::RelaxedU64 misses;
    };
    // The Cabins one core's part counts probes of; past it a new Cabin's
    // probes on that core are dropped (`sys.meta`'s `cabins_use_dropped`).
    // A cabin id is never reissued, so a dropped Cabin's words stay, are
    // never asked for, **and count toward the bound**: a core that has
    // probed 4,096 Cabins since the instance started - dropped ones
    // included - counts no probe of a Cabin new to it until a restart, and
    // `cabins_use_dropped` above 0 is what says so. The shape `OidParts`
    // states for a dropped relation.
    static constexpr std::size_t kUseCabinsPerCore = 4096;
    using UsePart = CounterTable<CabinUse, kUseCabinsPerCore>;
    // `cabin_id`'s probe counts on the calling core; null where its part is
    // at the bound.
    CabinUse* MyUse(std::uint64_t cabin_id) noexcept {
        return cabin_id == 0 ? nullptr
                             : use_parts_[CurrentCore() % kStatsParts].CountsOf(cabin_id);
    }

    // `latch` when the store is shared, null otherwise: what every
    // acquisition passes to `LatchGuard`, which takes nothing for a null.
    Latch* Armed(Latch& latch) const noexcept { return shared_ ? &latch : nullptr; }
    bool shared_;

    CabinLimits limits_;
    std::array<Partition, kPartitions> partitions_;
    std::array<StatsPart, kStatsParts> stats_parts_;
    std::array<UsePart, kStatsParts> use_parts_;
    OptimizerSignals* signals_ = nullptr;
};

}  // namespace kds::stats
