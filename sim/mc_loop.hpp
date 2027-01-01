#pragma once

// sim/mc_loop.hpp - one seed of the multi-core harness (EC-S1,
// `instructions/v3.6.0/workorder-ec-multi-core-crash-harness.md`).
//
// A seed is a run (EC-R1): sessions spread over the cores of one
// `McInstance` run explicit transactions - list appends and reads over `kv`,
// inserts into `acct` under `SUM(amt) <= 100` a group - while a seeded
// schedule picks, step by step, which core turns or whether the WAL writer
// makes a pass, and how far the virtual clock moves. At a seed-chosen step
// the devices are cut and the instance is mounted, at the same core count or
// another; a second phase then runs on the mounted instance.
//
// The verdict: the list-append history checker over every transaction of
// both phases against the final lists (`tests/bs/history.hpp`); every
// `acct` row of a committed transaction present, of an aborted one absent,
// of a transaction whose `COMMIT` was in flight at the cut all there or all
// gone together with its appends; no group over its bound; and the
// assertion registry agreeing with the table - each group takes exactly the
// room the rows leave and not one unit more.
//
// `trace` folds every scheduling choice, every reply and every final read,
// so two runs of one seed agree on it or EC-R1 is broken.

#include <cstdint>
#include <string>

#include "kds/sched/clock.hpp"

namespace kds::sim {

struct McConfig {
    std::uint64_t seed = 1;
    std::uint32_t cores = 2;
    // The core count the crashed instance is mounted at; 0, the same.
    std::uint32_t mount_cores = 0;
    std::uint32_t sessions = 4;
    std::uint32_t txns = 6;  // a session, a phase
    bool crash = true;
    // The cadence checkpoint's interval on the virtual clock; 0, none.
    sched::MonoTimeNs checkpoint_interval_ns = 20'000'000;
    // `McOptions::checkpoint_skip_log_percent` (WAL-AG-001-Q10); 0, off.
    std::uint32_t checkpoint_skip_log_percent = 0;
    // **A crash between two checkpoint runs with a transaction open on every
    // core** (EC-S2's cell): where not 0, the cut is taken at the first step,
    // at or after the seed's draw, at which exactly this many cadence runs
    // have completed in the phase and every core has a transaction that has
    // run a statement. A seed that never meets the condition does not crash.
    std::uint32_t crash_after_runs = 0;
    // **One session a core holds its transaction open and idle** (EC-S2): after
    // a transaction's first write its client lets this many of its turns to
    // send pass before the next statement, so the transaction stays open,
    // writing nothing, across several checkpoint runs - the shape whose
    // records fall below a later run's redo start. 0: no session does.
    std::uint32_t holder_think = 0;
    // The log's body pool (`McOptions::pool_bodies`).
    bool pool_bodies = false;
    // `CREATE ASSERTION` on `acct` (the default). Off, no assertion is
    // declared, and every cadence run's landing is bounded by the cores'
    // terms rather than kept at the fold (WAL-AI-001); the verdict then reads
    // no group bound and the registry is not probed.
    bool assertion = true;
    // **One more session a core that frees pages** (census 8.4), beside
    // `sessions`: autocommit inserts of wide rows into `fill`, deletes of
    // whole older blocks of it, whose emptied leaves the retire unlinks and
    // frees, and tables created, filled and dropped, whose pages the reclaim
    // frees and later statements take again. The verdict then reads `fill`
    // and every such table against what was acknowledged.
    bool churn = false;
    // **Every relation a heap** with a named `int64 PRIMARY KEY`, and one more
    // session a core (four at least) over TPC-C's shapes: `ord`, whose keys
    // are deleted and named again and which an index is probed for; `q`, a
    // queue read in key order and deleted from; `cust`, updated by key under
    // contention and probed by a three-column index. A `REPEATABLE READ READ
    // ONLY` transaction reads each by scan, by key and by index and holds the
    // three to one another, and the verdict holds the tables to the
    // acknowledged transactions. The slot release runs on core 0's tick.
    bool heap = false;
    // Every cut keeps a subset of the unsynced page writes, and tears about
    // half of the logged pages among them (`McInstance::CrashCut`).
    bool tear = false;
};

struct McResult {
    bool ok = true;
    std::string failure;
    std::uint64_t trace = 0;
    std::uint64_t steps = 0;
    std::uint64_t committed = 0;
    std::uint64_t aborted = 0;
    std::uint64_t indeterminate = 0;
    bool crashed = false;
    std::uint32_t open_at_crash = 0;        // transactions open at the cut
    std::uint32_t cores_open_at_crash = 0;  // cores with one open
    std::uint64_t checkpoints_before_crash = 0;  // cadence runs completed in phase 1
    std::int32_t last_run_core = -1;             // the core of the last of them
    // No core ran twice within any `cores` consecutive runs. **Reported, not
    // a verdict**: the rotated gate passes over a core that has not asked
    // within two periods (`CheckpointGate::kRecentAskPeriods`), and a
    // schedule that starves a core of turns makes that happen.
    bool runs_rotated = true;
    std::uint64_t bodies_taken = 0;  // by the log's body pool, both phases
    // Cadence periods not taken for a small log before the cut (WAL-AG-001).
    std::uint64_t idle_skipped_before_crash = 0;
    // Cadence landings bounded by the cores' terms (WAL-AI-001), phase 1.
    std::uint64_t bounded_landings = 0;
    // Of them, those above every other core's latest begin record.
    std::uint64_t landings_past_every_begin = 0;
    // `McConfig::churn`'s reach before the cut: leaves and relations freed.
    std::uint64_t leaves_freed = 0;
    std::uint64_t owed_released = 0;
    std::uint64_t varheap_set_back = 0;
    std::uint64_t varheap_filled = 0;
    std::uint64_t varheap_handed = 0;  // of the filled, those handed over unreleased
    std::uint64_t relations_reclaimed = 0;
    std::uint64_t head_entries_purged = 0;  // deleted heap keys' entries, ahead of the release
    std::uint64_t torn_pages = 0;  // `McConfig::tear`'s, at the cut
    // `McConfig::heap`'s reach, both phases: rows of `ord` placed in a slot
    // another held before, deleted keys of it named again, and snapshots
    // whose reads were compared.
    std::uint64_t slots_reused = 0;
    std::uint64_t keys_rebound = 0;
    std::uint64_t reads_compared = 0;
    std::uint64_t rows_delivered = 0;  // taken from `q`, each by one transaction
};

McResult RunMc(const McConfig& config);

}  // namespace kds::sim
