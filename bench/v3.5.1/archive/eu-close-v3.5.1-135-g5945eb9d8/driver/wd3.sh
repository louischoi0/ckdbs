#!/bin/bash
B=$HOME/bench-runs/eu-close
while [ ! -f $B/all3.done ]; do
  sleep 60
  date +%s > $B/wd.beat
  p=$(cat $B/runall3.pid)
  if ! kill -0 $p 2>/dev/null && [ ! -f $B/all3.done ]; then
    echo "$(date -u +%T) orphaned, relaunch" >> $B/wd.log
    pkill -x kds_old; pkill -x kds_new
    nohup $B/drv/runall3.sh >> $B/runall3.log 2>&1 &
  fi
done
