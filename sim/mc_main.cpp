// ckdbs-sim-mc - the multi-core harness's corpus runner (EC,
// `instructions/v3.6.0/workorder-ec-multi-core-crash-harness.md`).
//
//   ckdbs-sim-mc --seed N [--seeds COUNT] [--cores N] [--mount-cores N]
//                [--sessions N] [--txns N] [--mode crash|clean|between-runs]
//                [--after-runs K] [--checkpoint-us N] [--holder-think N]
//                [--pool] [--no-assertion] [--churn] [--heap] [--tear] [--twice] [--quiet]
//
// Runs seeds N .. N+COUNT-1 and prints one line a seed: its verdict, its
// trace and what it reached. `--mount-cores 0` mounts at a seed-chosen count
// in [1, cores + 2]. `--after-runs K` (and `between-runs`, K = 1) cuts where
// exactly K cadence checkpoint runs have completed and every core has a
// transaction open; a seed that never gets there runs clean. `--checkpoint-us`
// is the cadence checkpoint's interval on the virtual clock (default 20000).
// `--pool` runs the log's device with its body pool on, where the mount's
// policy allows one (two cores and above): a retired segment's bytes lie under
// later segments, and the last line's `bodies_taken` says how many did - a
// pooled pass that reads 0 there exercised nothing and exits 1.
// `--twice` runs every seed twice in this process and
// fails one whose two runs disagree on trace or verdict (EC-R1). Exit 0 when
// every seed passed, 1 when one failed, 2 on a usage error.

#include <cstdio>
#include <cstdlib>
#include <string>

#include "sim/mc_loop.hpp"
#include "sim/rng.hpp"

int main(int argc, char** argv) {
    kds::sim::McConfig config;
    std::uint64_t seeds = 1;
    bool twice = false;
    bool seeded_mount = false;
    bool quiet = false;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        const char* value = i + 1 < argc ? argv[i + 1] : nullptr;
        const auto number = [&] { ++i; return std::strtoull(value, nullptr, 10); };
        if (arg == "--seed" && value) {
            config.seed = number();
        } else if (arg == "--seeds" && value) {
            seeds = number();
        } else if (arg == "--cores" && value) {
            config.cores = static_cast<std::uint32_t>(number());
        } else if (arg == "--mount-cores" && value) {
            config.mount_cores = static_cast<std::uint32_t>(number());
            seeded_mount = config.mount_cores == 0;
        } else if (arg == "--sessions" && value) {
            config.sessions = static_cast<std::uint32_t>(number());
        } else if (arg == "--txns" && value) {
            config.txns = static_cast<std::uint32_t>(number());
        } else if (arg == "--mode" && value) {
            const std::string mode = value;
            ++i;
            if (mode == "crash") {
                config.crash = true;
            } else if (mode == "clean") {
                config.crash = false;
            } else if (mode == "between-runs") {
                config.crash = true;
                if (config.crash_after_runs == 0) config.crash_after_runs = 1;
            } else {
                return 2;
            }
        } else if (arg == "--after-runs" && value) {
            config.crash = true;
            config.crash_after_runs = static_cast<std::uint32_t>(number());
        } else if (arg == "--checkpoint-us" && value) {
            config.checkpoint_interval_ns = static_cast<long long>(number()) * 1000;
        } else if (arg == "--skip-log-percent" && value) {
            config.checkpoint_skip_log_percent = static_cast<std::uint32_t>(number());
        } else if (arg == "--holder-think" && value) {
            config.holder_think = static_cast<std::uint32_t>(number());
        } else if (arg == "--pool") {
            config.pool_bodies = true;
        } else if (arg == "--no-assertion") {
            config.assertion = false;
        } else if (arg == "--churn") {
            config.churn = true;
        } else if (arg == "--heap") {
            config.heap = true;
        } else if (arg == "--tear") {
            config.tear = true;
        } else if (arg == "--twice") {
            twice = true;
        } else if (arg == "--quiet") {
            quiet = true;
        } else {
            std::fprintf(stderr, "usage: %s --seed N [--seeds COUNT] [--cores N] [--mount-cores N] "
                                 "[--sessions N] [--txns N] [--mode crash|clean|between-runs] "
                                 "[--skip-log-percent P] [--pool] [--no-assertion] [--churn] [--heap] [--tear] [--twice] [--quiet]\n", argv[0]);
            return 2;
        }
    }
    if (config.cores == 0 || config.cores > 16 || config.sessions == 0) return 2;
    std::uint64_t failed = 0, crashed = 0, open = 0, every_core_open = 0, bodies_taken = 0,
                  bounded = 0, past = 0, leaves_freed = 0, reclaimed = 0, owed_released = 0, varheap_set_back = 0, varheap_filled = 0, varheap_handed = 0, heads = 0, torn = 0,
                  reused = 0, rebound = 0, compared = 0, delivered = 0;
    const std::uint64_t first = config.seed;
    for (std::uint64_t seed = first; seed < first + seeds; ++seed) {
        config.seed = seed;
        if (seeded_mount) {
            kds::sim::Rng pick(seed);
            config.mount_cores =
                1 + static_cast<std::uint32_t>(pick.Fork("mount").Below(config.cores + 2));
        }
        kds::sim::McResult r = kds::sim::RunMc(config);
        if (twice) {
            // A failing seed too: EC-R1 is the same verdict, pass or fail.
            const kds::sim::McResult again = kds::sim::RunMc(config);
            if (again.ok != r.ok || again.trace != r.trace) {
                r.failure = "EC-R1: the two runs disagree (second trace " +
                            std::to_string(again.trace) + ", " +
                            (again.ok ? "ok" : "failed: " + again.failure) + "); first: " +
                            (r.ok ? "ok" : r.failure);
                r.ok = false;
            }
        }
        failed += r.ok ? 0 : 1;
        crashed += r.crashed ? 1 : 0;
        open += r.open_at_crash > 0 ? 1 : 0;
        every_core_open += r.crashed && r.cores_open_at_crash == config.cores ? 1 : 0;
        bodies_taken += r.bodies_taken;
        bounded += r.bounded_landings;
        past += r.landings_past_every_begin;
        leaves_freed += r.leaves_freed;
        reclaimed += r.relations_reclaimed;
        owed_released += r.owed_released;
        varheap_set_back += r.varheap_set_back;
        varheap_filled += r.varheap_filled;
        varheap_handed += r.varheap_handed;
        heads += r.head_entries_purged;
        torn += r.torn_pages;
        reused += r.slots_reused;
        rebound += r.keys_rebound;
        compared += r.reads_compared;
        delivered += r.rows_delivered;
        if (!quiet || !r.ok) {
            std::printf("seed %llu %s trace=%016llx steps=%llu committed=%llu aborted=%llu "
                        "in_flight=%llu crashed=%d open=%u cores_open=%u checkpoints=%llu "
                        "last_run_core=%d rotated=%d mount_cores=%u%s%s\n",
                        static_cast<unsigned long long>(seed), r.ok ? "ok" : "FAILED",
                        static_cast<unsigned long long>(r.trace),
                        static_cast<unsigned long long>(r.steps),
                        static_cast<unsigned long long>(r.committed),
                        static_cast<unsigned long long>(r.aborted),
                        static_cast<unsigned long long>(r.indeterminate), r.crashed ? 1 : 0,
                        r.open_at_crash, r.cores_open_at_crash,
                        static_cast<unsigned long long>(r.checkpoints_before_crash),
                        r.last_run_core, r.runs_rotated ? 1 : 0,
                        config.mount_cores != 0 ? config.mount_cores : config.cores,
                        r.ok ? "" : " : ", r.failure.c_str());
        }
    }
    std::printf("seeds=%llu failed=%llu crashed=%llu with_open_txn=%llu every_core_open=%llu "
                "bodies_taken=%llu bounded_landings=%llu past_every_begin=%llu leaves_freed=%llu relations_reclaimed=%llu owed_released=%llu varheap_set_back=%llu varheap_filled=%llu varheap_handed=%llu head_entries_purged=%llu torn_pages=%llu",
                static_cast<unsigned long long>(seeds), static_cast<unsigned long long>(failed),
                static_cast<unsigned long long>(crashed), static_cast<unsigned long long>(open),
                static_cast<unsigned long long>(every_core_open),
                static_cast<unsigned long long>(bodies_taken),
                static_cast<unsigned long long>(bounded),
                static_cast<unsigned long long>(past),
                static_cast<unsigned long long>(leaves_freed),
                static_cast<unsigned long long>(reclaimed),
                static_cast<unsigned long long>(owed_released),
                static_cast<unsigned long long>(varheap_set_back),
                static_cast<unsigned long long>(varheap_filled),
                static_cast<unsigned long long>(varheap_handed),
                static_cast<unsigned long long>(heads),
                static_cast<unsigned long long>(torn));
    if (config.heap) {
        std::printf(" slots_reused=%llu keys_rebound=%llu reads_compared=%llu rows_delivered=%llu",
                    static_cast<unsigned long long>(reused),
                    static_cast<unsigned long long>(rebound),
                    static_cast<unsigned long long>(compared),
                    static_cast<unsigned long long>(delivered));
    }
    std::printf("\n");
    if (config.pool_bodies && bodies_taken == 0) {
        std::fprintf(stderr, "--pool: no body was taken from the pool in %llu seed(s); the pass "
                             "exercised nothing\n", static_cast<unsigned long long>(seeds));
        return 1;
    }
    return failed == 0 ? 0 : 1;
}
