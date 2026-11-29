#!/bin/bash
B=$HOME/bench-runs/eu-close
while [ ! -f $B/all.done ]; do
  sleep 60
  date +%s > $B/wd.beat
  p=$(cat $B/runall.pid)
  if ! kill -0 $p 2>/dev/null && [ ! -f $B/all.done ]; then
    echo "$(date -u +%T) orphaned, relaunch" >> $B/wd.log
    pkill -x kds_old; pkill -x kds_new
    nohup $B/drv/runall.sh >> $B/runall.log 2>&1 &
  fi
done
