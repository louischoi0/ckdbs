#!/bin/bash
# E4 under the measure lock: C02m once for arms B then A (, 30 s + 60 s, ASH's 100 ms on every arm),
# with e4-perf.sh sampling the server's cycles by symbol for 40 s inside each measured window.
R=$HOME/bench-runs/tmpl-ab-001-close
rm -f $R/measure.done $R/e4.done
echo "e4 measure got $(date -u +%s)" >> $R/times.log
cd $R
$R/e4-perf.sh > $R/e4-perf.out 2>&1 &
python3 $R/run-e4.py run --reps 1 --rampup 30 --measure 60 --cases C02m --prefix E4- > $R/run-e4.out 2>&1; echo "e4 run exit $? $(date -u +%s)" >> $R/times.log
touch $R/e4.done $R/measure.done
wait
