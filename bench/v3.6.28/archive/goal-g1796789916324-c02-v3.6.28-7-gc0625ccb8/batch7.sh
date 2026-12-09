#!/bin/bash
# One terminal on the C02 data set: what the fixed sync gap costs a lone committer. 20 s + 60 s cells, g0 g8 g8 g0.
cd $HOME/bench-runs/g1796789916324
python3 run.py run --arms g0,g8 --rep 8 --rampup 20 --measure 60 --idle 30 --terminals 1 --prefix t1-
python3 run.py run --arms g8,g0 --rep 9 --rampup 20 --measure 60 --idle 30 --terminals 1 --prefix t1-
