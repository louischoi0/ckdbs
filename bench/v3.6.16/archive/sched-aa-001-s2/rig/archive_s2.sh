#!/bin/bash
# SCHED-AA-001-S2: copy the stage's rig and raw output (JSON summaries, boundary reads and logs; never data files,
# not the engine's log) into the worktree's archive. Usage: archive_s2.sh <worktree> <rep1's harness run dir> <rep2's>
set -eu
WT=$1
A=$WT/bench/v3.6.16/archive/sched-aa-001-s2
S=~/bench-runs/sched-aa-001; B=$S/bin
mkdir -p $A/rig $A/raw/smoke
# S0's apply_spike.py, sched_aa_spike.hpp and gate.sh are this stage's too: archive/sched-aa-001-s0/rig/ holds them.
cp $B/apply_p5.py $B/sched_aa_p5.hpp $B/build_p5.sh $B/run_s2.sh $B/sidecar_s2.py $B/s2_derive.py $B/s2_sweep.py $B/s2_tables.py \
   $B/watchdog_s2.sh $B/archive_s2.sh $A/rig/
n=1
for RUN in $2 $3; do
  R=$RUN/DBC02-KDS-0019/rep1; T=rep$n
  mkdir -p $A/raw/$T $A/raw/side-$T
  python3 $B/s2_derive.py $S/s2/side-$T $R > $S/s2/${T}_derive.json
  python3 $B/s2_sweep.py $S/s2/side-$T > $S/s2/${T}_sweep.json
  cp $R/driver.json $R/checks.json $R/host_load.json $R/settings.json $R/version.txt $A/raw/$T/
  # case.json is not copied: the harness's labels in it are Korean, and no Korean text enters the tree.
  gzip -9 -c $R/collect.json > $A/raw/$T/collect.json.gz
  # every boundary's three reads in one archive (xz); the end's ASH rows apart; sys.lock_waits' ring is not kept
  tar -C $S/s2/side-$T --exclude='*_ash.txt' --exclude='*_lock_waits.txt' --exclude=sidecar_s2.json -cJf $A/raw/side-$T/boundaries.tar.xz .
  K=$(python3 -c "import json;print(json.load(open('$S/s2/side-$T/sidecar_s2.json'))['windows'])")
  xz -9 -c $S/s2/side-$T/b${K}_ash.txt > $A/raw/side-$T/end_ash.txt.xz
  cp $S/s2/side-$T/sidecar_s2.json $A/raw/side-$T/
  xz -9 -c $S/s2/${T}_sweep.json > $A/raw/${T}_sweep.json.xz
  cp $S/s2/${T}_derive.json $S/s2/run-$T.log $S/s2/side-$T.log $S/s2/watchdog-$T.log $S/s2/mlock-$T.log $A/raw/
  n=$((n+1))
done
cp $S/s2/progress $S/s2/probe.log $S/s2/build.progress $A/raw/
cp $S/s2/run-smoke.log $A/raw/smoke/; cp $S/s2/side-smoke/sidecar_s2.json $A/raw/smoke/sidecar_s2.json
sha256sum $S/s2/bin/kds_server-p5 | cut -d' ' -f1 > $A/raw/kds_server-p5.sha256
du -sh $A $A/raw $A/rig
find $A -type f -size +200k -exec ls -la {} \;
