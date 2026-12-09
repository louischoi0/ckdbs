#!/bin/bash
cd ~/bench-runs/g1796799834719/probe
for r in 1 2; do
./fol f1m.dat 1048576 400 8192
./fol f4k.dat 4096 400 8192
./fol f1m.dat 1048576 400 8192 direct
./fol f1m.dat 1048576 400 40000
./fol f4k.dat 4096 400 40000
./fol f1m.dat 1048576 400 40000 direct
done
rm -f f1m.dat f4k.dat
