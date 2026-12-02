#!/bin/bash
R=$HOME/bench-runs/fz/ab; s=$(date +%s); echo "measure requested $s" > $R/measure.lock.txt
/home/ukjin/workspaces/orchestration/bin/mlock measure -- bash -c "echo measure lock acquired \$(( \$(date +%s) - $s ))s waited >> $R/measure.lock.txt; date +%s > $R/measure.start; $R/scripts/run.sh"
echo "measure ended $(date +%s) held_s $(( $(date +%s) - $(cat $R/measure.start) ))" >> $R/measure.lock.txt
touch $R/measure.done
