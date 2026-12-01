#!/bin/bash
B=$HOME/bench-runs/pg-core-scaling
while [ ! -f $B/all.done ] && [ ! -f $B/stop ]; do
  p=$(cat $B/runall.pid 2>/dev/null)
  if [ -n "$p" ] && kill -0 $p 2>/dev/null; then
    echo "$(date -u +%T) alive runall=$p last: $(tail -1 $B/status)" >> $B/watchdog.log
  else
    echo "$(date -u +%T) ORPHANED, resuming" >> $B/watchdog.log
    nohup $B/runall3.sh >> $B/runall.out 2>&1 &
  fi
  sleep 60
done
echo "$(date -u +%T) watchdog exit" >> $B/watchdog.log
