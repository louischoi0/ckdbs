#pragma once

// sim/mc_loop.hpp - one seed of the multi-core harness (EC-S1,
// `instructions/v3.2.0/workorder-ec-multi-core-crash-harness.md`).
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
    // **A crash with a log segment entered and not yet named** (DY-R5):
    // where set, the setup writes rows of a pad relation until the log sits
    // within a seed-chosen 4 to 36 KiB of its segment's end, so the
    // workload's own records roll the log - a shared stream's roll, which
    // switches - and the cut is taken a seed-chosen 0 to 5 steps into the
    // time the entered segment has no name. A seed whose segment is named
    // first does not crash. Off, no run of this size fills a segment.
    bool crash_at_unnamed_log = false;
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
    // **The log at the cut** (DY-R5): its run, the segments a roll had
    // entered that no sync had named, and which cut was taken - 0 whole, 1
    // the log's unsynced run cut inside, 2 that and a subset of the page
    // writes, 3 a process kill (every write kept but an unnamed segment's),
    // 4 and 5 inside the naming sync, before its first name and after it.
    std::uint64_t log_segments = 0;
    std::uint64_t unnamed_at_crash = 0;
    std::uint32_t cut = 0;
};

McResult RunMc(const McConfig& config);

}  // namespace kds::sim
