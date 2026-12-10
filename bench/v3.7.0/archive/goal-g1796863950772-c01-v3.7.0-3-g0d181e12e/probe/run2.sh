#!/bin/bash
# Probe batch 2 (DEV-ASIS, 15 s idle before each run): the replicate of f/w against d/w, the data batch's size under a
# flushing log, and a publish-like fdatasync of the data file every 5 s beside a FUA log. 12 s each, data 30 MiB/s.
cd $HOME/bench-runs/g1796863950772/probe
echo "PROBE2 START $(date -u +%H:%M:%S)"
for cfg in "f n 12 30 16384 800 128" "d w 12 30 16384 800 128" "f w 12 30 16384 800 128" "d w 12 30 16384 800 128" "f s 12 30 16384 800 128" \
           "f s 12 30 16384 800 1024" "f s 12 30 16384 800 8192" "d p 16 30 16384 800 128 150" "d p 16 60 16384 800 128 300" "f n 12 30 16384 800 128"; do
  sleep 15
  ./fua work $cfg 2>&1
done
echo "PROBE2 END $(date -u +%H:%M:%S)"
