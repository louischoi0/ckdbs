#!/bin/bash
# SCHED-AA-002-S3: copy the stage's rig and raw output (JSON summaries, boundary reads and logs; never data files,
# not the engine's log) into the worktree's archive. Usage: archive_s3.sh <worktree> <archive dir under bench/> <tag> <harness rep dir>
set -eu
WT=$1; A=$WT/$2; T=$3; R=$4
S=~/bench-runs/sched-aa-002/s3; B=$S/bin; B1=~/bench-runs/sched-aa-002/s1/bin; B0=~/bench-runs/sched-aa-002/bin
mkdir -p $A/rig $A/raw/$T $A/raw/side-$T
cp $B0/apply_spike.py $B0/sched_aa_spike.hpp $B0/apply_p5.py $B0/gate.sh $B1/sched_aa_p5.hpp $B1/apply_s1.py $B/sched_aa_s3.hpp $B/apply_s3.py $B/build_s3.sh \
   $B/run_s3.sh $B/sidecar_s3.py $B/s3_derive.py $B/watchdog_s3.sh $B/archive_s3.sh $A/rig/
python3 $B/s3_derive.py $S/side-$T $R > $S/${T}_derive.json
cp $R/driver.json $R/checks.json $R/host_load.json $R/settings.json $R/version.txt $A/raw/$T/
# case.json is not copied: the harness's labels in it are Korean, and no Korean text enters the tree.
gzip -9 -c $R/collect.json > $A/raw/$T/collect.json.gz
tar -C $S/side-$T --exclude='*_ash.txt' --exclude='*_lock_waits.txt' --exclude=sidecar_s2.json -cJf $A/raw/side-$T/boundaries.tar.xz .
K=$(python3 -c "import json;print('%02d' % json.load(open('$S/side-$T/sidecar_s2.json'))['windows'])")
xz -9 -c $S/side-$T/b${K}_ash.txt > $A/raw/side-$T/end_ash.txt.xz
cp $S/side-$T/sidecar_s2.json $A/raw/side-$T/
cp $S/${T}_derive.json $S/run-$T.log $S/side-$T.log $S/watchdog-$T.log $S/mlock-$T.log $A/raw/
cp $S/progress $S/probe.log $S/build.progress $A/raw/
sha256sum $B/kds_server-s3 | cut -d' ' -f1 > $A/raw/kds_server-s3.sha256
du -sh $A $A/raw $A/rig
find $A -type f -size +200k -exec ls -la {} \;
