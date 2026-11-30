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
    // **A crash only where every core has a transaction open and a cadence
    // checkpoint run has completed since the phase began** (EC-S2's cell):
    // the seed's crash step is the first such step at or after its draw.
    bool crash_between_runs = false;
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
    std::uint64_t checkpoints_before_crash = 0;  // gate runs completed in phase 1
};

McResult RunMc(const McConfig& config);

}  // namespace kds::sim
