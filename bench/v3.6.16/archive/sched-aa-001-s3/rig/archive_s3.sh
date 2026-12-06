#!/bin/bash
# SCHED-AA-001-S3: copy the stage's rig and raw output (JSON summaries, boundary reads and logs; never data files,
# not the engine's log) into the worktree's archive. Usage: archive_s3.sh <worktree> <rep1's harness run dir> <rep2's>
set -eu
WT=$1
A=$WT/bench/v3.6.16/archive/sched-aa-001-s3
S=~/bench-runs/sched-aa-001; B=$S/bin
mkdir -p $A/rig $A/raw/smoke
# S0's apply_spike.py, sched_aa_spike.hpp and gate.sh, and S2's apply_p5.py and sched_aa_p5.hpp, are this stage's too:
# archive/sched-aa-001-s0/rig/ and archive/sched-aa-001-s2/rig/ hold them.
cp $B/apply_p4.py $B/sched_aa_p4.hpp $B/build_p4.sh $B/run_s3.sh $B/sidecar_s3.py $B/s3_derive.py $B/s3_pool.py $B/s3_tables.py \
   $B/watchdog_s3.sh $B/archive_s3.sh $A/rig/
n=1
for RUN in $2 $3; do
  R=$RUN/DBC02-KDS-0019/rep1; T=rep$n
  mkdir -p $A/raw/$T $A/raw/side-$T
  python3 $B/s3_derive.py $S/s3/side-$T $R > $S/s3/${T}_derive.json
  cp $R/driver.json $R/checks.json $R/host_load.json $R/settings.json $R/version.txt $A/raw/$T/
  # case.json is not copied: the harness's labels in it are Korean, and no Korean text enters the tree.
  gzip -9 -c $R/collect.json > $A/raw/$T/collect.json.gz
  # every boundary's three reads in one archive (xz); the end's ASH rows apart; sys.lock_waits' ring is not kept
  tar -C $S/s3/side-$T --exclude='*_ash.txt' --exclude='*_lock_waits.txt' --exclude=sidecar_s3.json -cJf $A/raw/side-$T/boundaries.tar.xz .
  K=$(python3 -c "import json;print(json.load(open('$S/s3/side-$T/sidecar_s3.json'))['windows'])")
  xz -9 -c $S/s3/side-$T/b${K}_ash.txt > $A/raw/side-$T/end_ash.txt.xz
  cp $S/s3/side-$T/sidecar_s3.json $A/raw/side-$T/
  xz -9 -c $S/s3/${T}_derive.json > $A/raw/${T}_derive.json.xz
  cp $S/s3/run-$T.log $S/s3/side-$T.log $S/s3/watchdog-$T.log $S/s3/mlock-$T.log $A/raw/
  n=$((n+1))
done
python3 $B/s3_pool.py $S/s3/rep1_derive.json $S/s3/rep2_derive.json > $S/s3/pool.json
python3 $B/s3_tables.py $S/s3/rep1_derive.json $S/s3/rep2_derive.json | sed 's/[[:space:]]*$//' > $S/s3/tables.md
cp $S/s3/pool.json $S/s3/tables.md $S/s3/progress $S/s3/probe.log $S/s3/build.progress $S/s3/mlock-build.log $S/s3/mlock-smoke.log $A/raw/
cp $S/s3/run-smoke.log $A/raw/smoke/; cp $S/s3/side-smoke/sidecar_s3.json $A/raw/smoke/sidecar_s3.json
sha256sum $S/s3/bin/kds_server-p4 | cut -d' ' -f1 > $A/raw/kds_server-p4.sha256
du -sh $A $A/raw $A/rig
find $A -type f -size +200k -exec ls -la {} \;
