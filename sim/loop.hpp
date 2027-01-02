#pragma once

// sim/loop.hpp — the crash–restart–verify loop (bench/workplan-teststrategy
// SIM04), the harness's centerpiece. One iteration:
//
//   build an instance on crashable in-memory devices
//   -> run a seeded workload, verifying every read against the oracle inline
//   -> end it the mode's way (clean shutdown / SYNC-then-crash / crash at a
//      seed-chosen op)
//   -> reboot over the surviving image
//   -> CheckInstance() integrity sweep
//   -> reconcile every table against the oracle
//
// Three modes, three contracts:
//
//   kClean      everything the oracle accepted must be present and equal,
//               and integrity must be clean. No excuses.
//   kSyncCrash  crash immediately after a SYNC: the synced snapshot must
//               be wholly present (that is what SYNC promises **today**);
//               anything acknowledged after it may be present or absent
//               but never wrong.
//   kCrash      crash anywhere: no read after restart may return a row the
//               oracle never accepted (no fabrication), and integrity of
//               the durable image must be clean. The "every acknowledged
//               row whose commit record is durable survives" assertion is
//               written here and **[GATED: recovery]** — nothing reads the
//               WAL back yet (docs/spec/txn.md section 8), so the loop *counts*
//               the rows recovery owes (`gated_missing_rows`) instead of
//               failing on them. The gate flips the day recovery lands:
//               set kRecoveryImplemented below to true and the counter
//               becomes an assertion. A table created after the last SYNC
//               is a separate counter again (`unlogged_ddl_lost_tables`):
//               CREATE TABLE is *unlogged by design*, so those losses are
//               not recovery's debt and stay expected even after the gate
//               flips.
//
// **Faults, orthogonal to the three modes** (SIM05). With
// `SimConfig::faults` set, a seeded schedule (sim/faults.hpp) arms device
// errors *during* the workload, and the contract widens rather than
// loosens:
//
//   - a statement may answer an error, and then it is not applied to the
//     oracle; a statement that answers *rows* is held to the same
//     agreement as ever. Wrong answers stay wrong under injection.
//   - an errored write's outcome is unknown, not absent: the row may be
//     there and may equally be gone. What identifies it is the **id** —
//     an errored UPDATE or DELETE makes that id unchecked, and an errored
//     INSERT makes the relation one that may hold rows the engine never
//     named an id for (sim/oracle.hpp).
//   - a `CREATE TABLE` that catches an injection is **retried once**,
//     because a relation that dies at op 0 turns every later op naming it
//     into an absorbed error and the iteration then verifies nothing while
//     reporting green. An iteration whose oracle ends up empty fails.
//   - once the schedule is exhausted the injections are disarmed and every
//     relation is scanned again — the **quiescence probe**. An instance
//     that still answers an error with no fault left to blame has not
//     survived the fault run, it has merely stopped working, and nothing
//     else in the loop would tell those apart.
//
// **The advisory features are toggled per iteration** (SIM06), and the
// invariant this exists to hammer is invariant 8's, generalized: toggling
// Waystone, the Cabin store or the access statistics may never change a
// result. The oracle does not know they exist, so every iteration already
// tests it; `RunTogglePairing` tests the stronger form — two instances
// differing *only* in the three switches, run the same op stream, and are
// compared statement for statement by `SameOutcome`, whose three tiers say
// exactly what an *answer* is and what is merely a reply reporting the
// advisory state on purpose. That is `waystone_contract_test.cpp`'s
// five-way comparison generalized to a generated workload.
//
// Every random choice forks off the iteration's seed by label, so a
// failing (seed, iteration, mode, profile) quadruple replays exactly.

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "sim/faults.hpp"
#include "sim/instance.hpp"
#include "sim/oracle.hpp"
#include "sim/workload.hpp"

namespace kds::sim {

// The recovery gate (see above). **Flipped on 2026-08-12**, the day recovery
// began running at mount (docs/workplan-wal-recovery.md RV1, RC10's first
// half): `SimInstance::Boot` now runs analysis / redo / high-water / undo
// over the surviving log before the first statement, so kCrash's full
// durability assertion is armed rather than counted.
//
// What arming it means, exactly: every row the oracle accepted whose commit
// record reached the device must be present and equal after the crash, and
// every loser's row must be gone. What it does **not** cover is stated where
// it is true — a table created after the last SYNC is still lost, because
// CREATE TABLE is unlogged by design (RV3), and `unlogged_ddl_lost_tables`
// stays a counter rather than becoming an assertion.
inline constexpr bool kRecoveryImplemented = true;

// The three advisory switches, off/on per instance (SIM06).
struct FeatureToggles {
    bool waystone = false;          // trail recording and replay
    bool cabins = false;            // the value-observed store
    bool access_statistics = true;  // sys.access_stats, the server default
    // DE: a `SELECT`'s descent refused a page that would have to be waited
    // for, discarded and run again (`storage/miss_refusal.hpp`). Not
    // advisory, but under the same promise - a result may never change
    // with it (DE-R1) - so it is drawn and paired with the three above.
    bool read_off_reactor = false;

    std::string Describe() const;
};

enum class SimMode : std::uint8_t {
    kClean = 0,
    kSyncCrash = 1,
    kCrash = 2,
};

const char* SimModeName(SimMode mode);
// The reverse, for a command line and a case file: both used to
// open-code it, in two places that could drift apart.
std::optional<SimMode> ParseSimMode(std::string_view name);

enum class PowerCut : std::uint8_t { kNone = 0, kLog = 1 };
const char* PowerCutName(PowerCut cut);
std::optional<PowerCut> ParsePowerCut(std::string_view name);

struct SimConfig {
    std::uint64_t seed = 0;
    std::size_t ops = 2000;
    SimMode mode = SimMode::kClean;
    Profile profile = Profile::kUniform;
    std::size_t iterations = 1;

    // The recovery gate, overridable per run so a test can prove the gated
    // assertion *fires* when hand-fed the flag — a gate that cannot fail is
    // not a gate. Production default is the engine's actual state.
    bool assert_recovery = kRecoveryImplemented;

    // The fault schedule (SIM05). kNone is the default and costs one
    // branch per op; `fault_rate` is faults per 1000 ops.
    FaultProfile faults = FaultProfile::kNone;
    std::uint32_t fault_rate = 20;
    // One fault at the Nth operation of a kind instead of a schedule
    // (BS-S3, `sim/faults.hpp`'s `NthFault`). In the workload, the loop's
    // fault contract is on as it is under `faults`; at the mount, the
    // workload runs fault-free and is held to the whole contract.
    std::optional<NthFault> nth_fault;

    // The loop's widened contract: a schedule, or one fault in the workload.
    bool faults_on() const {
        return faults != FaultProfile::kNone || (nth_fault.has_value() && !nth_fault->at_mount);
    }

    // The advisory features (SIM06). Unset draws them per iteration from
    // the seed, which is the production shape of this harness; a value
    // pins them, which is what the paired run and a targeted repro need.
    std::optional<FeatureToggles> toggles;

    // Boot without the recovery phase (SimInstanceOptions::skip_recovery).
    // A fault injection, not a mode: it exists so the armed assertion above
    // can be shown to fail, which since recovery landed is the only way to
    // show it at all — no seed loses an acknowledged row any more.
    bool skip_recovery = false;

    // **The power cut a crash ends in** (BS-S4): `kNone` drops every
    // unsynced byte of both devices, as the hook's cells always have; `kLog`
    // cuts the log inside its unsynced run at a seed-drawn byte, and is what
    // `ckdbs-sim` defaults to (BS-A8). The page half is not a cut between
    // statements - a store syncs as it writes back, so none would meet an
    // unsynced page - but the `power-loss-at-page-write` Nth fault (BS-A9).
    PowerCut power_cut = PowerCut::kNone;

    // **BS-S6's shapes** in the workload - joins, groups, orders, subqueries,
    // indexes, the foreign key and assertion relations (`Workload`'s
    // `shapes`). Off for the hook's cells, which keep the stream they were
    // written against (§6.1); `ckdbs-sim` turns it on (BS-A13).
    bool shapes = false;

    // Names longer than a var-heap page among the others
    // (`Workload::set_long_values`), so a crash meets a chain part-written,
    // part-released and whole. Off, a committed seed's plan is unmoved.
    bool long_values = false;

    // The type of `v` changed back and forth (`Workload::set_conversions`,
    // TYPE-AB-001), so a crash and a fault meet a conversion. Off, a
    // committed seed's plan is unmoved.
    bool conversions = false;

    // `name` a vector, in both places (`Workload::set_vectors`, TYPE-AC-001-S2).
    bool vectors = false;
    // **Every relation a heap** (`Workload::set_heap`). A run-level switch,
    // never drawn from the seed; a case file carries it.
    bool heap = false;

    // **A checkpoint every this many ops** (BC-S4), the server's cadence
    // tick, so the log is recycled mid-run and the crash is recovered from a
    // log whose head is gone. By op index, never drawn from the seed: a
    // committed seed's plan stays the plan it was. 0 turns it off.
    std::size_t checkpoint_every = 97;

    // **A base backup inside each iteration, and its restore** (BR-S8): the
    // backup opens after a seed-drawn op, copies its data pages a few at a
    // time between the ops that follow - so checkpoints, writebacks,
    // recycling and reclaims run across the copy - and stops after a later
    // op. After the iteration's own restart, the backup is restored onto
    // fresh devices and reconciled against the oracle as it stood at the
    // stop. Drawn from its own fork of the seed, so the plan is unchanged.
    // Fault-free runs only: an injected error under a backup proves the
    // injection, not the backup.
    bool backup = false;

    // **The log's body pool** (`SimInstanceOptions::pool_bodies`): every
    // instance of the run, a restored one included, lays its new segments
    // over the ones it retired. A run-level switch, never drawn from the
    // seed, so a committed seed's plan stays the plan it was.
    bool pool_bodies = false;

    // **`WARM`s between the ops** (`SimInstanceOptions::warm`; IO-AE-001 H5):
    // drawn from a fork of their own, over the relations and keys the stream
    // has named, dropped ones among them, with the reactor turned and the
    // reads completed a drawn number of times. In a pairing the second
    // instance alone has them. A run-level switch, so a committed seed's
    // plan is unmoved.
    bool warm = false;
};

struct SimVerdict {
    bool ok = true;
    // First failure only: the seed, op index and detail that reproduce it.
    std::string detail;

    std::size_t iterations_run = 0;
    std::size_t ops_run = 0;
    std::size_t reads_checked = 0;
    // Mutations whose reported row count was compared against the oracle's,
    // and transactions resolved either way (SIM06).
    std::size_t writes_checked = 0;
    std::size_t transactions = 0;
    // Of them, the `BEGIN ... READ ONLY` ones the shapes draw (CS).
    std::size_t read_only_transactions = 0;
    // Of `reads_checked`, the ones the shapes drew with `FOR UPDATE` (DC):
    // locking reads whose rows agreed with the oracle's.
    std::size_t locking_reads = 0;

    // Fault bookkeeping (SIM05). `faults_fired` is what the devices
    // actually consumed: a schedule whose faults never fire proved
    // nothing, and that has to be visible rather than assumed.
    std::size_t faults_armed = 0;
    std::size_t faults_fired = 0;
    std::size_t errored_ops = 0;
    std::size_t reads_skipped = 0;
    std::size_t counts_skipped = 0;
    // Ops naming a relation whose CREATE was answered with an error, and so
    // ops the loop threw away rather than checked. A run where this
    // approaches `ops_run` verified nothing, however green it printed.
    std::size_t ops_on_lost_relation = 0;
    // Named-key INSERTs by the answer they were checked to give (BD-R9):
    // what shows the oracle's three outcomes were each exercised.
    std::size_t named_placed = 0;
    std::size_t named_duplicate = 0;
    std::size_t named_exhausted = 0;
    // `SimConfig::heap`: INSERTs answered at a `(page, slot)` an earlier one
    // of the same relation was answered at - a slot the release freed and a
    // row took again.
    std::size_t slots_reused = 0;
    // Of `named_placed`, the keys a committed tuple had carried and a DELETE
    // had freed (KEY-AA-001-S2): placed over a btree's tombstone, or after
    // a heap's was retired. Zero over a corpus means no run named a deleted
    // key again and the rebind went unchecked.
    std::size_t named_rebound = 0;
    // Column cycle steps that took effect (CD), and the cleans among them:
    // what shows the stream reached a clean. Integrity checks a flagged slot
    // only if one still stands when it runs.
    std::size_t column_steps = 0;
    std::size_t columns_cleaned = 0;
    // Conversions of `v` that answered, and the ones the relation's state
    // refused (`SimConfig::conversions`).
    std::size_t conversions = 0;
    std::size_t conversions_refused = 0;

    // Documented-gap bookkeeping — reported, not failed (see above).
    std::size_t gated_missing_rows = 0;
    std::size_t unlogged_ddl_lost_tables = 0;
    // BF-R12: drops the stream committed, dropped relations a crash before
    // their SYNC brought back, and pages the census checked after a reclaim.
    std::size_t drops = 0;
    std::size_t drops_restored = 0;
    std::size_t census_pages = 0;
    // Pages of a reclaimed relation still allocated and reached by no walk,
    // under faults: a failed growth's or split's (a stated leak).
    std::size_t census_leaks = 0;
    // DV-S0: the volume census (`server/volume_census.hpp`) after each
    // mount the iteration reconciles and after its restore - runs, pages
    // allocated and reached by no root, by class, previous runs' undo
    // pages (counted apart), and runs whose mark was not whole. Reported,
    // and a mark that is not whole fails the seed (DV-R6).
    std::size_t volume_censuses = 0;
    std::size_t volume_unreached = 0;
    std::size_t volume_unprovable = 0;
    std::size_t volume_incomplete = 0;
    std::map<std::string, std::size_t> volume_unreached_by_class;
    // BR-S8: backups taken and restored and reconciled.
    std::size_t backups_restored = 0;
    // HA-AA-001-S1: standbys followed from such a backup and held to a crash
    // mount, and the segments they applied past it.
    std::size_t standbys_checked = 0;
    std::uint64_t standby_segments = 0;
    // Bodies the log's pool handed out (`SimConfig::pool_bodies`), the
    // restored instances' included: a pooled run in which it is 0 laid no
    // segment over another.
    std::size_t bodies_taken = 0;
    // CL-Q5 (a): restarts after which the asserted relation's group totals
    // were re-summed against its rows, and those whose assertion the mount
    // left unenforcing (nothing to re-sum; under a fault only, at the mount
    // included - a run with none that reaches it fails).
    std::size_t assertion_totals_checked = 0;
    std::size_t assertion_unenforcing = 0;
    // Restarts after which the declared assertion was gone: a create a crash
    // cut before its sync (a clean, fault-free restart that reaches it fails).
    std::size_t assertion_lost = 0;

    // Recycling (BC-S4): mid-run checkpoints, advances the recycler was
    // handed, and segments removed. A run where these stay 0 recovered from
    // a whole log, whatever it printed.
    std::size_t checkpoints = 0;
    // Cadence runs abandoned mid-steps (BI-S2), half a period after each tick.
    std::size_t abandoned_checkpoints = 0;
    std::size_t recycles = 0;
    std::size_t unasked_purged_entries = 0;  // DW: by the driver, no statement asking
    // Tombstones the retire's driver took between statements (KEY-AA-001,
    // `heap-and-tuple.md` §4.1e), on the seeds that run a lock table: what
    // shows the driver's retires were among what a crash was reconciled
    // against.
    std::size_t unasked_retired_rows = 0;
    std::size_t head_entries_purged = 0;  // deleted heap keys' entries, ahead of the release
    // BTREE-AB-001 F3, on the seeds that unlink (3 mod 8): leaves the driver
    // unlinked and the grace or a mount freed.
    std::size_t leaves_unlinked = 0;
    std::size_t leaves_freed = 0;
    std::size_t owed_released = 0;  // superseded values (VHEAP-AA-001)
    std::size_t varheap_set_back = 0;  // emptied var-heap pages
    std::size_t varheap_filled = 0;    // var-heap slots filled again
    std::size_t varheap_handed = 0;    // of them, handed over unreleased
    std::size_t segments_recycled = 0;
    std::size_t crashes_reviving_segments = 0;
    // Iterations the log fail-stopped in (`wal/stream.hpp`): each ended its
    // ops there and was crashed and restarted, as an operator would, so the
    // recovery after a failed log write or sync is what it checked.
    std::size_t fail_stops = 0;
    // Mounts an Nth fault failed (BS-A7), each followed by a fault-free mount
    // that recovered.
    std::size_t mounts_refused = 0;
    // BS-S6's shapes: reads answered from whole relations, and indexes made.
    std::size_t derived_reads = 0;
    std::size_t indexes_created = 0;
    // The constrained relations' writes (BS-A12): refused as the oracle said,
    // and admitted as it said.
    std::size_t constraint_refusals = 0;
    std::size_t constraint_admissions = 0;
    // The keyed relation's writes (DR-S2), each as the oracle said: inserts
    // placed, inserts and moves refused for a held key, and keys moved.
    std::size_t keyed_placed = 0;
    std::size_t keyed_held = 0;
    std::size_t keys_moved = 0;
    // Power cuts (BS-S4): crashes that cut the log inside its unsynced run;
    // power losses at a page write, the unsynced pages they met and kept,
    // the ones that tore a page, and torn pages the restart refused - at the
    // mount, the reclaim or the integrity sweep - rather than served.
    std::size_t log_cuts = 0;
    std::size_t page_cuts = 0;
    std::size_t unsynced_pages = 0;  // pending page writes the cuts met
    std::size_t kept_pages = 0;      // of them, persisted whole
    std::size_t in_flight_pages = 0; // of them, a power loss's in-flight run
    std::size_t tears = 0;
    std::size_t tears_refused = 0;
    // Tears of a logged class (DB-R1) whose restart mounted and reconciled
    // against the oracle - healed, or never read before being rewritten.
    std::size_t tears_healed = 0;

    // `SimConfig::warm`: warms accepted, keys whose pages a warm brought in,
    // the pages it put in the pool and those some statement then used, and
    // keys let go because the relation was held or no longer cached.
    std::size_t warms = 0;
    std::size_t warm_keys_read = 0;
    std::size_t warm_pages = 0;
    std::size_t warm_pages_used = 0;
    std::size_t warm_relation_drops = 0;

    std::string Summary(const SimConfig& config) const;

    // Fold one iteration's verdict into a run's. Counters sum; the first
    // failure wins and every later one is noise from the same cause.
    void Absorb(const SimVerdict& other);
};

// **One iteration's whole input, drawn before the first statement runs**
// (SIM07). The generator never reads a reply, so nothing here depends on
// the engine — which is what makes an iteration replayable without the
// generator, and shrinkable by deleting entries. `BuildPlan` is the only
// place the seed is consulted; `RunPlan` is the only place the engine is.
struct SimPlan {
    struct Entry {
        Op op;
        // Armed immediately before this op. They travel *with* the op, so
        // dropping the op during minimization drops its faults too — a
        // schedule keyed on op index would re-aim every fault the moment
        // anything was removed.
        std::vector<FaultKind> faults;
    };

    std::vector<Entry> entries;
    FeatureToggles toggles;
};

SimPlan BuildPlan(const SimConfig& config, std::size_t iteration);

// One iteration over a plan: fresh instance, the plan's ops, the mode's
// ending, restart, sweep, reconcile. `iteration` names the run in the
// failure detail and nothing else — the plan carries everything else.
SimVerdict RunPlan(const SimConfig& config, const SimPlan& plan, std::size_t iteration = 0);

SimVerdict RunSimulation(const SimConfig& config);

// The quiescence probe's own assertion (SIM05): every relation the oracle
// knows scans without an error and agrees with it. Exposed because a gate
// that cannot be shown to fail is not a gate - a test hands it an instance
// that stopped answering and watches it refuse.
bool ScanAgreesWithOracle(SimInstance& instance, const Oracle& oracle, std::string& why);

// The pairing's comparison rule (SIM06), exposed for the same reason: the
// rule has three tiers and the exceptions are where the risk is, so they
// are tested directly rather than only through a run that happens to pass.
bool SameOutcome(const Op& op, const std::string& bare, const std::string& full);

// The toggle pairing (SIM06): one op stream, two instances differing only
// in the three advisory switches, every reply compared byte for byte.
// Ignores `mode` and `faults` — it never crashes and never injects, both
// for the reason above.
SimVerdict RunTogglePairing(const SimConfig& config);

}  // namespace kds::sim
