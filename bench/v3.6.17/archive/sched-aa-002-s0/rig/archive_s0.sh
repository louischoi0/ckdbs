#!/bin/bash
# SCHED-AA-002-S0: copy the stage's rig and raw output (JSON summaries, boundary reads and logs; never data files,
# not the engine's log) into the worktree's archive. Usage: archive_s0.sh <worktree> <rep1's harness rep dir> <rep2's>
set -eu
WT=$1
A=$WT/bench/v3.6.17/archive/sched-aa-002-s0
S=~/bench-runs/sched-aa-002; B=$S/bin
mkdir -p $A/rig $A/raw
cp $B/apply_spike.py $B/sched_aa_spike.hpp $B/gate.sh $B/apply_p5.py $B/apply_p5.rep1.py $B/sched_aa_p5.hpp \
   $B/sched_aa_p5.rep1.hpp $B/build_p5.sh $B/build_p5b.sh $B/run_s2.sh $B/sidecar_s2.py $B/s2_derive.py \
   $B/watchdog_s2.sh $B/archive_s0.sh $A/rig/
n=1
for RUN in $2 $3; do
  R=$RUN; T=rep$n
  mkdir -p $A/raw/$T $A/raw/side-$T
  python3 $B/s2_derive.py $S/s0/side-$T $R > $S/s0/${T}_derive.json
  cp $R/driver.json $R/checks.json $R/host_load.json $R/settings.json $R/version.txt $A/raw/$T/
  # case.json is not copied: the harness's labels in it are Korean, and no Korean text enters the tree.
  gzip -9 -c $R/collect.json > $A/raw/$T/collect.json.gz
  # every boundary's three reads in one archive (xz); the end's ASH rows apart; sys.lock_waits' ring is not kept
  tar -C $S/s0/side-$T --exclude='*_ash.txt' --exclude='*_lock_waits.txt' --exclude=sidecar_s2.json -cJf $A/raw/side-$T/boundaries.tar.xz .
  K=$(python3 -c "import json;print(json.load(open('$S/s0/side-$T/sidecar_s2.json'))['windows'])")
  xz -9 -c $S/s0/side-$T/b${K}_ash.txt > $A/raw/side-$T/end_ash.txt.xz
  cp $S/s0/side-$T/sidecar_s2.json $A/raw/side-$T/
  cp $S/s0/${T}_derive.json $S/s0/run-$T.log $S/s0/side-$T.log $S/s0/watchdog-$T.log $S/s0/mlock-$T.log $A/raw/
  n=$((n+1))
done
cp $S/s0/progress $S/s0/probe.log $S/s0/build.progress $A/raw/
sha256sum $S/s0/bin/kds_server-p5b | cut -d' ' -f1 > $A/raw/kds_server-p5b.sha256
du -sh $A $A/raw $A/rig
find $A -type f -size +200k -exec ls -la {} \;
sha256sum $S/s0/bin/kds_server-p5 | cut -d" " -f1 > $A/raw/kds_server-p5.rep1.sha256
