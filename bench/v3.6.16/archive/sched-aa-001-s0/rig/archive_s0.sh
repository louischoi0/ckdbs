#!/bin/bash
# SCHED-AA-001-S0: copy the stage's rig and raw output (JSON summaries and logs, never data files, not the engine's
# 681 MB log) into the worktree's archive. Usage: archive_s0.sh <worktree> <harness run dir>
set -eu
WT=$1; RUN=$2
A=$WT/bench/v3.6.16/archive/sched-aa-001-s0
S=~/bench-runs/sched-aa-001; B=$S/bin; R=$RUN/DBC02-KDS-0019
mkdir -p $A/rig $A/raw/rep1 $A/raw/side-rep1 $A/raw/smoke
python3 $B/s0_derive.py $S/s0/rep1_read.json $S/s0/side-rep1 480 8 > $S/s0/rep1_derive.json
cp $B/apply_spike.py $B/sched_aa_spike.hpp $B/build_spike.sh $B/gate.sh $B/run_s0.sh $B/sidecar.py $B/s0_read.py \
   $B/s0_derive.py $B/suite.sh $B/archive_s0.sh $A/rig/
cp $R/rep1/driver.json $R/rep1/checks.json $R/rep1/host_load.json $R/rep1/settings.json $R/rep1/version.txt $A/raw/rep1/
# case.json is not copied: the harness's labels in it are Korean, and no Korean text enters the tree.
gzip -9 -c $R/rep1/collect.json > $A/raw/rep1/collect.json.gz
for f in start_meta start_run_queue_waits start_run_queue_histogram start_commit_wait_spans start_wait_stats \
         end_meta end_run_queue_waits end_run_queue_histogram end_commit_wait_spans end_wait_stats; do
  cp $S/s0/side-rep1/$f.txt $A/raw/side-rep1/
done
gzip -9 -c $S/s0/side-rep1/end_ash.txt > $A/raw/side-rep1/end_ash.txt.gz
gzip -9 -c $S/s0/side-rep1/end_lock_waits.txt > $A/raw/side-rep1/end_lock_waits.txt.gz
cp $S/s0/side-rep1/sidecar_summary.json $A/raw/side-rep1/
cp $S/s0/rep1_read.json $S/s0/rep1_derive.json $S/s0/progress $S/s0/probe.log $S/s0/run-rep1.log $S/s0/side-rep1.log \
   $S/s0/suite.progress $S/s0/build.progress $A/raw/
cp $S/s0/smoke_read.json $S/s0/run-smoke.log $A/raw/smoke/
sha256sum $S/s0/bin/kds_server-spike | cut -d' ' -f1 > $A/raw/kds_server-spike.sha256
grep -n "tests passed\|tests failed" $S/s0/suite.log > $A/raw/suite.tail.log
tail -3 $S/s0/suite.log >> $A/raw/suite.tail.log
# the other session's rep this stage's build and suite ran over: its guard's record of the discard
cp ~/bench-runs/dpa/runs/20261205-193039/DBC02-KDS-0021/rep1-discard1/host_load.json \
   $A/raw/other-session-20261205-193039-rep1-discard1-host_load.json
du -sh $A $A/raw $A/rig
find $A -type f -size +300k -exec ls -la {} \;
