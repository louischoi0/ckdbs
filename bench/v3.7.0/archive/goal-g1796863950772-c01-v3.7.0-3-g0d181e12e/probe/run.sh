#!/bin/bash
# Probe batch (DEV-ASIS, 25 s idle before each run; the first and last runs are the lone syncer = the device's state):
# log f (pwrite + fdatasync) | d (O_DIRECT|O_DSYNC pwrite) beside data n | s (fdatasync per 128 pages) |
# w (sync_file_range per 128 pages) | b (buffered only), 12 s each, data at 30 MiB/s, 16 KiB log writes 800 us apart.
cd $HOME/bench-runs/g1796863950772/probe
mkdir -p work
echo "PROBE START $(date -u +%H:%M:%S)"
./fua work f n 1 30 16384 800 > /dev/null   # creates and prewrites the files
./fua work f s 1 30 16384 800 > /dev/null
for cfg in "f n" "d n" "f s" "d s" "f w" "d w" "f b" "d b" "f n"; do
  sleep 25
  ./fua work $cfg 12 30 16384 800
done
echo "PROBE END $(date -u +%H:%M:%S)"
