#!/bin/bash
# Under the measure lock: load both bases with arm A, then the interleaved cells.
R=$HOME/bench-runs/tmpl-ab-001-close
rm -f $R/measure.done
echo "measure got $(date -u +%s)" >> $R/times.log
cd $R
python3 $R/run.py load > $R/load.out 2>&1; echo "load exit $? $(date -u +%s)" >> $R/times.log
python3 $R/run.py run --reps 3 --rampup 30 --measure 60 > $R/run.out 2>&1; echo "run exit $? $(date -u +%s)" >> $R/times.log
touch $R/measure.done
