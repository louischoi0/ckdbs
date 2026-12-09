#!/bin/bash
# The composite inside one batch: the archive's configuration (aa) against every change of this run on (g8), aa g8 g8 aa.
cd $HOME/bench-runs/g1796789916324
python3 run.py run --arms aa,g8 --rep 10 --rampup 30 --measure 120 --idle 45
python3 run.py run --arms g8,aa --rep 11 --rampup 30 --measure 120 --idle 45
