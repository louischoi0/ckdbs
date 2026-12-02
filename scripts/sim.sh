#!/bin/sh
# The simulation corpus (bench/workplan-teststrategy SIM07's corpus half).
#
#   scripts/sim.sh [fresh-seed-count]
#
# Two halves, and the pairing is the point:
#
#   (a) **every committed seed, forever** — tests/testdata/sim_seeds.txt is
#       regression-mandatory, and a seed leaves it only with the
#       justification it would take to delete a test;
#   (b) **N fresh seeds derived from today's date**, so the corpus explores
#       forward. Date-derived rather than random on purpose: a failure found
#       today is reproducible by anyone running the same day, and the seed
#       that found it goes into the corpus by hand.
#
# A failing run appends its seed and verdict to the artifacts file for
# triage and the script exits nonzero. Shrink one with:
#
#   build-release/ckdbs-sim --seed <n> --ops <n> --mode <m> --minimize \
#       --out case.sim && build-release/ckdbs-sim --replay case.sim
#
# `scripts/test.sh` stays the unit gate; this is the sweep beside it. The
# sanitizer builds run it too, as `scripts/bs/config.sh <config> sim`
# (BS-S1); the wall-clock smoke threshold is SIM13's and is not here.
set -e
ROOT="$(cd "$(dirname "$0")/.." && pwd)"

# Release by preference: Debug has reported the wrong sign twice (CLAUDE.md),
# and a sweep in Debug costs minutes it does not need to.
BIN="${SIM_BIN:-}"
if [ -z "$BIN" ]; then
    if [ -x "$ROOT/build-release/ckdbs-sim" ]; then
        BIN="$ROOT/build-release/ckdbs-sim"
    else
        BIN="$ROOT/build/ckdbs-sim"
    fi
fi
[ -x "$BIN" ] || { echo "sim.sh: no ckdbs-sim at $BIN; build it first" >&2; exit 2; }

FRESH="${1:-4}"
OPS="${SIM_OPS:-1500}"
ITERATIONS="${SIM_ITERATIONS:-2}"
ARTIFACTS="${SIM_ARTIFACTS:-$ROOT/sim-artifacts.txt}"

COMMITTED=$(grep -v '^#' "$ROOT/tests/testdata/sim_seeds.txt" | grep -v '^$')
TODAY=$(date +%Y%m%d)
FRESH_SEEDS=""
i=0
while [ "$i" -lt "$FRESH" ]; do
    FRESH_SEEDS="$FRESH_SEEDS $((TODAY * 1000 + i))"
    i=$((i + 1))
done

failures=0
runs=0

run_one() {
    # run_one <label> <args...>
    label="$1"
    shift
    runs=$((runs + 1))
    if out=$("$BIN" "$@" 2>&1); then
        echo "ok   $label"
    else
        failures=$((failures + 1))
        echo "FAIL $label"
        echo "$out" | sed 's/^/     /'
        {
            echo "# $(date -u +%Y-%m-%dT%H:%M:%SZ) $label"
            echo "$BIN $*"
            echo "$out"
            echo
        } >> "$ARTIFACTS"
    fi
}

for seed in $COMMITTED $FRESH_SEEDS; do
    for mode in clean sync-crash crash; do
        # `grow` as well as `io`: under `io` a log fault fail-stops the run
        # early (BC-S4), so a refused growth is met only under `grow`.
        for faults in none io grow; do
            # All three value profiles, not just the default: `colliding`
            # (v over [0,4]) is what makes a FilterScan set interesting, and
            # it is where the Cabin finding in docs/inflight/known-gaps.md lives. A
            # sweep that ran `uniform` only would have missed it.
            for profile in uniform zipfian colliding; do
                run_one "seed=$seed mode=$mode faults=$faults profile=$profile" \
                    --seed "$seed" --ops "$OPS" --iterations "$ITERATIONS" \
                    --mode "$mode" --profile "$profile" --faults "$faults" --fault-rate 40
            done
        done
    done
    # The advisory-feature pairing (SIM06): one op stream, two instances
    # differing only in the three switches.
    run_one "seed=$seed pair" --seed "$seed" --ops "$OPS" --iterations 1 --pair
    # DP-R1's differential (sim/view_diff.hpp): each statement through a view
    # against the same statement with the body as a derived table.
    run_one "seed=$seed view-diff" --seed "$seed" --ops "$OPS" --iterations 1 --view-diff
done

# EC: the multi-core harness's smoke corpus - two cores, crashed and mounted,
# every seed run twice and its two traces compared (EC-R1). The whole corpus
# is scripts/bs/nightly.sh's `mc-sim` step.
MC_BIN="$(dirname "$BIN")/ckdbs-sim-mc"
if [ -x "$MC_BIN" ]; then
    BIN="$MC_BIN"
    run_one "multi-core seeds=1..${SIM_MC_SEEDS:-20} twice" \
        --seed 1 --seeds "${SIM_MC_SEEDS:-20}" --twice --quiet
    # DY-R5: the cut taken while a log segment a roll entered has no name -
    # whole, a kill, inside the naming sync.
    run_one "multi-core unnamed-log seeds=1..${SIM_MC_SEEDS:-20} twice" \
        --seed 1 --seeds "${SIM_MC_SEEDS:-20}" --mode unnamed-log --twice --quiet
else
    echo "skip multi-core smoke: no $MC_BIN"
fi

echo "sim: $runs run(s), $failures failure(s)"
if [ "$failures" -ne 0 ]; then
    echo "sim: failures appended to $ARTIFACTS"
    exit 1
fi
