#!/usr/bin/env bash
# The simulation corpus, run without end on a spare host (operator,
# 2026-12-01: a Galaxy S24+ under Termux, following `main`).
#
#   scripts/bs/sim-forever.sh            loop until $SF_HOME/stop exists
#   scripts/bs/sim-forever.sh --once     one round, then exit
#
# What scripts/sim.sh does once a day, this does round after round, with
# three differences:
#
#   - **Fresh seeds come from a counter, not the date.** sim.sh's
#     `TODAY*1000+i` repeats itself within a day; here every round takes the
#     next $SF_SEEDS seeds after $SF_SEED_BASE and the counter is kept in
#     $SF_HOME/state. A seed is still a run (sim/README.md), so every
#     failure line names the seed, the commit and the whole command.
#   - **Runs go in parallel**, $SF_JOBS at a time: each run is one thread.
#   - **The tree follows $SF_REF.** Each round fetches it; a moved head is
#     rebuilt (Release, sim targets only) before the round runs, and each
#     index line carries `git describe --tags` of the binary it ran.
#
# The committed corpus (tests/testdata/sim_seeds.txt) is not rerun here:
# that is sim.sh's and the nightly's. A seed found here goes into it by
# hand, as sim.sh says.
#
# Layout under $SF_HOME (default ~/sim-forever):
#   src/             a clone of $SF_URL, detached at $SF_REF's head
#   build/           its Release build (KDS_WITH_TLS, tests and bench off)
#   state/           next_seed, next_mc_seed, built (the commit built)
#   reports/index.md one line a round
#   failures/<utc>-<label>/  cmd, out, and case.sim where minimizable
#   stop             touch it to end the loop after the current round
#
# Termux: pkg install git cmake clang make findutils coreutils termux-services
# and keep the phone awake and cool (scripts/bs/sim-forever.md).
set -u

H="${SF_HOME:-$HOME/sim-forever}"
URL="${SF_URL:-https://github.com/louischoi0/ckdbs.git}"
REF="${SF_REF:-main}"
NCPU=$(nproc 2>/dev/null || echo 4)
JOBS="${SF_JOBS:-$(( NCPU > 2 ? NCPU - 2 : 1 ))}"
SEEDS="${SF_SEEDS:-8}"                 # one-core seeds a round
MC_SEEDS="${SF_MC_SEEDS:-40}"          # multi-core seeds a round, each run twice
OPS="${SF_OPS:-1500}"
ITERATIONS="${SF_ITERATIONS:-2}"
TIMEOUT="${SF_TIMEOUT:-900}"           # seconds a run may take; past it is a finding
# Far from sim.sh's date-derived seeds (~2e10) so the two never overlap.
SEED_BASE="${SF_SEED_BASE:-1000000000000}"
# Battery temperature in tenths of a degree; above it the next round waits.
# Unreadable on some kernels, in which case nothing waits.
TEMP_FILE="${SF_TEMP_FILE:-/sys/class/power_supply/battery/temp}"
TEMP_MAX="${SF_TEMP_MAX:-420}"
COOL_SLEEP="${SF_COOL_SLEEP:-300}"

SIM="$H/build/ckdbs-sim"
MC="$H/build/ckdbs-sim-mc"

# ---- one run (xargs calls back into this script) --------------------------
if [ "${1:-}" = "__one" ]; then
    shift
    results=$1 failures=$2 describe=$3 kind=$4 seed=$5
    shift 5
    case "$kind" in
        cell)
            mode=$1 faults=$2 profile=$3
            label="seed=$seed mode=$mode faults=$faults profile=$profile"
            args=(--seed "$seed" --ops "$OPS" --iterations "$ITERATIONS"
                  --mode "$mode" --profile "$profile" --faults "$faults" --fault-rate 40)
            bin=$SIM ;;
        pair)
            label="seed=$seed pair"
            args=(--seed "$seed" --ops "$OPS" --iterations 1 --pair)
            bin=$SIM ;;
        view-diff)
            label="seed=$seed view-diff"
            args=(--seed "$seed" --ops "$OPS" --iterations 1 --view-diff)
            bin=$SIM ;;
        mc)
            cores=$1 sessions=$2 n=$3
            label="mc seed=$seed seeds=$n cores=$cores sessions=$sessions twice"
            args=(--seed "$seed" --seeds "$n" --cores "$cores" --sessions "$sessions" --twice --quiet)
            bin=$MC ;;
        *) echo "sim-forever: unknown kind $kind" >&2; exit 2 ;;
    esac
    out=$(timeout "$TIMEOUT" "$bin" "${args[@]}" 2>&1)
    rc=$?
    if [ "$rc" -eq 0 ]; then
        echo "ok" >> "$results"
        exit 0
    fi
    verdict=FAIL
    [ "$rc" -eq 124 ] && verdict=TIMEOUT
    dir="$failures/$(date -u +%Y%m%dT%H%M%SZ)-$(printf '%s' "$label" | tr ' =' '_-')"
    mkdir -p "$dir"
    printf '%s\n' "$describe" "$verdict rc=$rc" "$bin ${args[*]}" > "$dir/cmd"
    printf '%s\n' "$out" > "$dir/out"
    # Shrink what the one-core loop can shrink (sim.sh's recipe); a minimizer
    # that fails or runs out of time leaves the failure recorded all the same.
    if [ "$kind" = cell ] && [ "$verdict" = FAIL ]; then
        timeout "$(( TIMEOUT * 4 ))" "$SIM" "${args[@]}" --minimize --out "$dir/case.sim" \
            > "$dir/minimize.log" 2>&1 || true
    fi
    echo "$verdict $label" >> "$results"
    exit 0
fi

# ---- the loop --------------------------------------------------------------
mkdir -p "$H/state" "$H/reports" "$H/failures"
INDEX="$H/reports/index.md"
[ -f "$INDEX" ] || printf '| round end (UTC) | binary | seeds | runs | not ok | min |\n|---|---|---|---|---|---|\n' > "$INDEX"

# One loop a host.
PIDFILE="$H/state/pid"
if [ -f "$PIDFILE" ] && kill -0 "$(cat "$PIDFILE")" 2>/dev/null; then
    echo "sim-forever: already running as $(cat "$PIDFILE")" >&2
    exit 0
fi
echo $$ > "$PIDFILE"

note() { echo "$(date -u +%FT%TZ) $*"; }

sync_and_build() {
    # Returns 0 with a usable binary for the ref's head, 1 otherwise.
    [ -d "$H/src/.git" ] || git clone -q "$URL" "$H/src" || return 1
    git -C "$H/src" fetch -q origin "$REF" || { note "fetch of $REF failed; reusing the last build"; [ -x "$SIM" ]; return; }
    local head built
    head=$(git -C "$H/src" rev-parse FETCH_HEAD)
    built=$(cat "$H/state/built" 2>/dev/null || true)
    if [ "$head" = "$built" ] && [ -x "$SIM" ] && [ -x "$MC" ]; then
        return 0
    fi
    git -C "$H/src" checkout -q --detach "$head" || return 1
    note "building $(git -C "$H/src" describe --tags 2>/dev/null || echo "$head")"
    if cmake -S "$H/src" -B "$H/build" -DCMAKE_BUILD_TYPE=Release \
             -DKDS_WITH_TLS=OFF -DKDS_BUILD_TESTS=OFF -DKDS_BUILD_BENCH=OFF \
             -DKDS_BUILD_SIM=ON > "$H/state/build.log" 2>&1 &&
       cmake --build "$H/build" --target ckdbs-sim ckdbs-sim-mc -j"$JOBS" >> "$H/state/build.log" 2>&1; then
        echo "$head" > "$H/state/built"
        return 0
    fi
    printf '| %s | %s | - | - | BUILD-FAIL | - |\n' "$(date -u '+%F %H:%M')" \
        "$(git -C "$H/src" describe --tags 2>/dev/null || echo "$head")" >> "$INDEX"
    note "build failed: $H/state/build.log"
    return 1
}

too_hot() {
    local t
    t=$(cat "$TEMP_FILE" 2>/dev/null) || return 1
    [ -n "$t" ] && [ "$t" -gt "$TEMP_MAX" ] 2>/dev/null
}

round() {
    local seed0 mc0 describe results jobs t0 runs bad
    seed0=$(cat "$H/state/next_seed" 2>/dev/null || echo "$SEED_BASE")
    mc0=$(cat "$H/state/next_mc_seed" 2>/dev/null || echo "$SEED_BASE")
    describe=$(git -C "$H/src" describe --tags 2>/dev/null || cat "$H/state/built")
    results=$(mktemp "$H/state/results.XXXXXX")
    jobs=$(mktemp "$H/state/jobs.XXXXXX")
    t0=$SECONDS

    local s mode faults profile
    for ((s = seed0; s < seed0 + SEEDS; s++)); do
        for mode in clean sync-crash crash; do
            for faults in none io grow; do
                for profile in uniform zipfian colliding; do
                    echo "cell $s $mode $faults $profile"
                done
            done
        done
        echo "pair $s"
        echo "view-diff $s"
    done > "$jobs"
    # The multi-core corpus in two shapes, each a single job over its range.
    echo "mc $mc0 2 4 $MC_SEEDS" >> "$jobs"
    echo "mc $(( mc0 + MC_SEEDS )) 4 8 $MC_SEEDS" >> "$jobs"

    # Each line: kind seed [args...] -> __one results failures describe kind seed args...
    xargs -P "$JOBS" -L 1 bash "$0" __one "$results" "$H/failures" "$describe" < "$jobs"

    runs=$(wc -l < "$results")
    bad=$(grep -vc '^ok$' "$results")
    printf '| %s | %s | %s..%s, mc %s..%s | %s | %s | %s |\n' \
        "$(date -u '+%F %H:%M')" "$describe" \
        "$seed0" "$(( seed0 + SEEDS - 1 ))" "$mc0" "$(( mc0 + 2 * MC_SEEDS - 1 ))" \
        "$runs" "$bad" "$(( (SECONDS - t0) / 60 ))" >> "$INDEX"
    grep -v '^ok$' "$results" | sed 's/^/  /'
    echo $(( seed0 + SEEDS )) > "$H/state/next_seed"
    echo $(( mc0 + 2 * MC_SEEDS )) > "$H/state/next_mc_seed"
    rm -f "$results" "$jobs"
}

while :; do
    [ -e "$H/stop" ] && { note "stop file present; exiting"; rm -f "$PIDFILE"; exit 0; }
    if too_hot; then
        note "battery at $(cat "$TEMP_FILE") (> $TEMP_MAX); cooling ${COOL_SLEEP}s"
        sleep "$COOL_SLEEP"
        continue
    fi
    if ! sync_and_build; then
        sleep 1800
        continue
    fi
    note "round from seed $(cat "$H/state/next_seed" 2>/dev/null || echo "$SEED_BASE"), $JOBS jobs"
    round
    [ "${1:-}" = "--once" ] && break
done
rm -f "$PIDFILE"
