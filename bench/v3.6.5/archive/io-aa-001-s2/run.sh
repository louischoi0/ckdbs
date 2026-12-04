#!/bin/sh
# H5: the sim corpus seed-identical before (b8d7998dd) and after S2.
# Every committed seed and 4 more, three modes, toggles seeded and pinned offreactor/on.
BASE=$HOME/bench-runs/io-aa-001/s2/base-build/ckdbs-sim
NEW=/home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-io-aa-001/build/ckdbs-sim
OUT=$HOME/bench-runs/io-aa-001/s2/h5/out
SEEDS=$(grep -v '^#' /home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-io-aa-001/tests/testdata/sim_seeds.txt | grep -v '^$')
mkdir -p $OUT
n=0; same=0; diff=0
for seed in $SEEDS 101 202 303 404; do
  for mode in clean sync-crash crash; do
    for t in seeded offreactor on; do
      args="--seed $seed --ops 1500 --iterations 2 --mode $mode --faults io --fault-rate 40"
      [ $t != seeded ] && args="$args --toggles $t"
      $BASE $args > $OUT/base.$seed.$mode.$t 2>&1; eb=$?
      $NEW $args > $OUT/new.$seed.$mode.$t 2>&1; en=$?
      n=$((n+1))
      if [ $eb = $en ] && cmp -s $OUT/base.$seed.$mode.$t $OUT/new.$seed.$mode.$t; then same=$((same+1)); else diff=$((diff+1)); echo "DIFF seed=$seed mode=$mode toggles=$t exit $eb/$en"; fi
    done
  done
done
echo "runs=$n identical=$same differ=$diff"
