#!/bin/bash
# Stage 1 screening, C01 (10 warehouses, 16 terminals), stock driver, 60 s + 180 s, one rep a cell, DEV-ASIS:
# GA (= KDS-v3.7.0-AA), GB (checkpoint_backlog writeback), GC (checkpoint_backlog_pages 65536), GD (checkpoint_interval_ms 60000).
cd $HOME/bench-runs/g1796863950772/dpa
echo "STAGE1 START $(date -u +%H:%M:%S)"
python3 harness/run.py DBC01-KDS-v3.7.0-GA DBC01-KDS-v3.7.0-GB DBC01-KDS-v3.7.0-GC DBC01-KDS-v3.7.0-GD --reps 1 --idle 20 --rampup 60 --measure 180 --attempts 2 --max-quiet-wait 120
echo "STAGE1 rc=$? END $(date -u +%H:%M:%S)"
