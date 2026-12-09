#!/bin/bash
# E2 under the measure lock: E1's cell again (C02m, arms A, B and C in rotating order, 2 reps, 30 s + 60 s),
# with e2-perf.sh counting the server's hardware events over 50 s inside each measured window.
R=$HOME/bench-runs/tmpl-ab-001-close
rm -f $R/measure.done $R/e2.done
echo "e2 measure got $(date -u +%s)" >> $R/times.log
cd $R
$R/e2-perf.sh > $R/e2-perf.out 2>&1 &
python3 $R/run-e1.py run --reps 2 --rampup 30 --measure 60 --cases C02m --prefix E2- > $R/run-e2.out 2>&1; echo "e2 run exit $? $(date -u +%s)" >> $R/times.log
touch $R/e2.done $R/measure.done
wait
