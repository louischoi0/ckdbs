#!/bin/bash
D=/home/ukjin/bench-runs/key-aa-001-s6
date -u '+asked %Y-%m-%d %H:%M:%S UTC' > $D/log/ab4.mlock.log
$D/bin/watchdog4.sh &
$D/bin/timed.sh ab-cell4 /home/ukjin/workspaces/orchestration/bin/mlock measure -- $D/bin/ab_cell4.sh >> $D/log/ab4.mlock.log 2>&1
date -u '+ended %Y-%m-%d %H:%M:%S UTC' >> $D/log/ab4.mlock.log
wait
