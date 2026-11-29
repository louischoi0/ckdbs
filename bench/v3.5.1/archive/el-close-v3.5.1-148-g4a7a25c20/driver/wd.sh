#!/bin/bash
# 60 s watchdog: relaunch run_all.sh if no heartbeat for 150 s and not finished.
W=/home/ukjin/bench-runs/el-close
while [ ! -f $W/runs/end.txt ]; do
  sleep 60
  now=$(date +%s); beat=$(cat $W/runs/wd.beat 2>/dev/null || echo $now)
  if [ $((now - beat)) -gt 150 ]; then
    echo "$(date -u +%T) orphaned, relaunch" >> $W/runs/wd.log
    pkill -f el_close.py; pkill -f run_all.sh; pkill -x kds_A; pkill -x kds_B
    nohup $W/driver/run_all.sh >> $W/runs/runall.log 2>&1 &
  fi
done
