#!/bin/bash
cd $HOME/bench-runs/g1796789916324
python3 run.py run --arms e1,e0 --rep 3 --rampup 30 --measure 120 --idle 45
python3 run.py run --arms e0,e1,ab --rep 4 --rampup 30 --measure 120 --idle 45
