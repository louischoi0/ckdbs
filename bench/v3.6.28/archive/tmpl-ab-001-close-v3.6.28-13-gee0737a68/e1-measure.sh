#!/bin/bash
# E1 under the measure lock: C02m, arms A, B and C in rotating order, 2 reps, 30 s + 60 s.
R=$HOME/bench-runs/tmpl-ab-001-close
rm -f $R/measure.done
echo "e1 measure got $(date -u +%s)" >> $R/times.log
cd $R
python3 $R/run-e1.py run --reps 2 --rampup 30 --measure 60 --cases C02m --prefix E1- > $R/run-e1.out 2>&1; echo "e1 run exit $? $(date -u +%s)" >> $R/times.log
touch $R/measure.done
