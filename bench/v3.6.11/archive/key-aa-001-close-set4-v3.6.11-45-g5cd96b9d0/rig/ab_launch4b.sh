#!/bin/bash
# Waits (blocking, no spin) for set 4's end, then runs set 4b under the measure lock with its watchdog.
D=/home/ukjin/bench-runs/key-aa-001-s6
until grep -q 'set 4 end' $D/log/ab4.progress; do inotifywait -qq -t 600 -e modify,close_write $D/log/ab4.progress; done
date -u '+asked %Y-%m-%d %H:%M:%S UTC' > $D/log/ab4b.mlock.log
$D/bin/watchdog4b.sh &
$D/bin/timed.sh ab-cell4b /home/ukjin/workspaces/orchestration/bin/mlock measure -- $D/bin/ab_cell4b.sh >> $D/log/ab4b.mlock.log 2>&1
date -u '+ended %Y-%m-%d %H:%M:%S UTC' >> $D/log/ab4b.mlock.log
wait
