#!/bin/bash
D=/home/ukjin/bench-runs/key-aa-001-s6
date -u '+asked %Y-%m-%d %H:%M:%S UTC' > $D/log/ap.mlock.log
$D/bin/watchdog3.sh &
$D/bin/timed.sh ap-cell3 /home/ukjin/workspaces/orchestration/bin/mlock measure -- $D/bin/ab_cell3.sh >> $D/log/ap.mlock.log 2>&1
date -u '+ended %Y-%m-%d %H:%M:%S UTC' >> $D/log/ap.mlock.log
wait
