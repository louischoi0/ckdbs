#!/bin/sh
# GD-S3's determinism cell (GD-R9,
# instructions/v3.2.0/workorder-gd-coroutine-frame-cost.md): the simulation
# corpus run by two builds that differ in KDS_CORO_FRAME_CACHE alone, every
# run's whole output compared.
#
#   tools/gd_s3_sim_identical.sh <dir-with-cache> <dir-without> <out-dir>
#
# Each directory holds `ckdbs-sim` and `ckdbs-sim-mc`. The runs are
# scripts/sim.sh's for the committed seeds (tests/testdata/sim_seeds.txt):
# three modes by three fault settings by three value profiles, the pair and
# the view differential, then the multi-core harness's seeds 1 to
# ${SIM_MC_SEEDS:-20} with each seed's trace printed. A run's output is what
# the simulator prints: its verdict's summary, or a seed's trace word.
# Exit 0 when every run's two outputs are byte-identical and no run failed.
set -u
ON="$1"; OFF="$2"; OUT="$3"
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
OPS="${SIM_OPS:-1500}"
ITERATIONS="${SIM_ITERATIONS:-2}"
mkdir -p "$OUT"
: > "$OUT/on.txt"; : > "$OUT/off.txt"; : > "$OUT/runs.txt"
runs=0; differ=0; failed=0

both() {
    # both <binary-name> <label> <args...>
    bin="$1"; label="$2"; shift 2
    runs=$((runs + 1))
    a=$("$ON/$bin" "$@" 2>&1); ra=$?
    b=$("$OFF/$bin" "$@" 2>&1); rb=$?
    { echo "## $label"; echo "$a"; } >> "$OUT/on.txt"
    { echo "## $label"; echo "$b"; } >> "$OUT/off.txt"
    verdict=same
    if [ "$a" != "$b" ] || [ "$ra" != "$rb" ]; then verdict=DIFFER; differ=$((differ + 1)); fi
    if [ "$ra" != 0 ] || [ "$rb" != 0 ]; then failed=$((failed + 1)); verdict="$verdict exit=$ra/$rb"; fi
    echo "$verdict $label" >> "$OUT/runs.txt"
}

for seed in $(grep -v '^#' "$ROOT/tests/testdata/sim_seeds.txt" | grep -v '^$'); do
    for mode in clean sync-crash crash; do
        for faults in none io grow; do
            for profile in uniform zipfian colliding; do
                both ckdbs-sim "seed=$seed mode=$mode faults=$faults profile=$profile" \
                    --seed "$seed" --ops "$OPS" --iterations "$ITERATIONS" \
                    --mode "$mode" --profile "$profile" --faults "$faults" --fault-rate 40
            done
        done
    done
    both ckdbs-sim "seed=$seed pair" --seed "$seed" --ops "$OPS" --iterations 1 --pair
    both ckdbs-sim "seed=$seed view-diff" --seed "$seed" --ops "$OPS" --iterations 1 --view-diff
done
both ckdbs-sim-mc "multi-core seeds=1..${SIM_MC_SEEDS:-20}" --seed 1 --seeds "${SIM_MC_SEEDS:-20}"

echo "runs=$runs differ=$differ failed=$failed" | tee "$OUT/summary.txt"
[ "$differ" = 0 ] && [ "$failed" = 0 ]
