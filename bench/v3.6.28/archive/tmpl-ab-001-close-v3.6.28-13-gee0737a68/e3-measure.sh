#!/bin/bash
# E3 under the measure lock: C02m once an arm (A, B, C in that order, 30 s + 60 s, ASH's 100 ms on every arm),
# with e3-perf.sh sampling the server's cycles by symbol for 40 s inside each measured window.
R=$HOME/bench-runs/tmpl-ab-001-close
rm -f $R/measure.done $R/e3.done
echo "e3 measure got $(date -u +%s)" >> $R/times.log
cd $R
$R/e3-perf.sh > $R/e3-perf.out 2>&1 &
python3 $R/run-e1.py run --reps 1 --rampup 30 --measure 60 --cases C02m --prefix E3- > $R/run-e3.out 2>&1; echo "e3 run exit $? $(date -u +%s)" >> $R/times.log
touch $R/e3.done $R/measure.done
wait
