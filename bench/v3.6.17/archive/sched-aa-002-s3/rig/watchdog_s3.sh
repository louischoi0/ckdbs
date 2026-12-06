#!/bin/bash
# SCHED-AA-001-S2: the 60 s watchdog of the running rep. Polls the files the run writes (progress, the sidecar's
# JSON, the harness log); a line a minute; exits when progress says RUN DONE / RUN FAILED / not admitted.
S=~/bench-runs/sched-aa-002/s3; TAG=$1; L=$S/watchdog-$TAG.log
while :; do
  now=$(date +%s); line="[$(date -u '+%F %T UTC')]"
  for f in $S/progress $S/side-$TAG/sidecar_s2.json $S/run-$TAG.log; do
    [ -e $f ] && line="$line $(basename $f):$((now-$(stat -c %Y $f)))s" || line="$line $(basename $f):absent"
  done
  echo "$line | $(tail -1 $S/progress | cut -c1-90)" >> $L
  tail -3 $S/progress | grep -q "$TAG: RUN DONE\|$TAG: RUN FAILED\|$TAG: gate not admitted\|$TAG: still in flight" && exit 0
  sleep 60
done
