// ckdbs-sim-mc - the multi-core harness's corpus runner (EC,
// `instructions/v3.2.0/workorder-ec-multi-core-crash-harness.md`).
//
//   ckdbs-sim-mc --seed N [--seeds COUNT] [--cores N] [--mount-cores N]
//                [--sessions N] [--txns N]
//                [--mode crash|clean|between-runs|unnamed-log]
//                [--after-runs K] [--checkpoint-us N] [--holder-think N]
//                [--twice] [--quiet]
//
// Runs seeds N .. N+COUNT-1 and prints one line a seed: its verdict, its
// trace and what it reached. `--mount-cores 0` mounts at a seed-chosen count
// in [1, cores + 2]. `--after-runs K` (and `between-runs`, K = 1) cuts where
// exactly K cadence checkpoint runs have completed and every core has a
// transaction open; a seed that never gets there runs clean. `--checkpoint-us`
// is the cadence checkpoint's interval on the virtual clock (default 20000).
// `--mode unnamed-log` fills the log to the end of a segment before the phase,
// so the workload rolls it, and cuts while the segment the roll entered has no
// name (DY-R5; the summary line counts those cuts, the kills among them and
// the cuts inside the naming sync); a seed whose segment is named first runs
// clean. `--twice` runs every seed twice in this process and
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
            } else if (mode == "unnamed-log") {
                config.crash = true;
                config.crash_at_unnamed_log = true;
            } else {
                return 2;
            }
        } else if (arg == "--after-runs" && value) {
            config.crash = true;
            config.crash_after_runs = static_cast<std::uint32_t>(number());
        } else if (arg == "--checkpoint-us" && value) {
            config.checkpoint_interval_ns = static_cast<long long>(number()) * 1000;
        } else if (arg == "--holder-think" && value) {
            config.holder_think = static_cast<std::uint32_t>(number());
        } else if (arg == "--twice") {
            twice = true;
        } else if (arg == "--quiet") {
            quiet = true;
        } else {
            std::fprintf(stderr, "usage: %s --seed N [--seeds COUNT] [--cores N] [--mount-cores N] "
                                 "[--sessions N] [--txns N] "
                                 "[--mode crash|clean|between-runs|unnamed-log] "
                                 "[--twice] [--quiet]\n", argv[0]);
            return 2;
        }
    }
    if (config.cores == 0 || config.cores > 16 || config.sessions == 0) return 2;
    std::uint64_t failed = 0, crashed = 0, open = 0, every_core_open = 0;
    // DY-R5: cuts that met a log segment no sync had named, and by which cut.
    std::uint64_t unnamed = 0, rolled = 0, cut_kill = 0, cut_naming = 0;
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
        rolled += r.log_segments > 1 ? 1 : 0;
        unnamed += r.unnamed_at_crash > 0 ? 1 : 0;
        cut_kill += r.cut == 3 ? 1 : 0;
        cut_naming += r.cut >= 4 ? 1 : 0;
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
                "log_rolled=%llu unnamed_at_cut=%llu cut_kill=%llu cut_in_naming=%llu\n",
                static_cast<unsigned long long>(seeds), static_cast<unsigned long long>(failed),
                static_cast<unsigned long long>(crashed), static_cast<unsigned long long>(open),
                static_cast<unsigned long long>(every_core_open),
                static_cast<unsigned long long>(rolled), static_cast<unsigned long long>(unnamed),
                static_cast<unsigned long long>(cut_kill),
                static_cast<unsigned long long>(cut_naming));
    return failed == 0 ? 0 : 1;
}
