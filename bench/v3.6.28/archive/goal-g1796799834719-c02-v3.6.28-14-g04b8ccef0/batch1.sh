#!/bin/bash
# Batch 1: the pool bound, one binary for both arms (kds_server_pool), wal_pool_bodies 4 against 16; order p4 p16 p16 p4.
# Ramp-up 170 s so that the window starts after the first reclaim (the anchor trails by about cores x 15 s).
cd $HOME/bench-runs/g1796799834719
python3 run.py run --arms p4,p16 --rep 1 --rampup 170 --measure 150 --idle 45
python3 run.py run --arms p16,p4 --rep 2 --rampup 170 --measure 150 --idle 45
