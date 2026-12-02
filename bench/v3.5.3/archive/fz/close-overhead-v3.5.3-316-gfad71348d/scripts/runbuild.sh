#!/bin/bash
R=$HOME/bench-runs/fz/ab
s=$(date +%s); echo "build requested $s" > $R/build.lock.txt
/home/ukjin/workspaces/orchestration/bin/mlock build -- bash -c "echo build lock acquired \$(( \$(date +%s) - $s ))s waited >> $R/build.lock.txt; date +%s > $R/build.start; $R/scripts/buildboth.sh"
echo "build ended after \$(( \$(date +%s) - $s ))s total" >> $R/build.lock.txt
echo "total_s $(( $(date +%s) - $s ))" >> $R/build.lock.txt
