#!/bin/bash
# After batch3: build and run probe 4, both under the lock.
R=$HOME/bench-runs/g1796789916324
cd $R
until grep -q "^EXIT" batch3.out 2>/dev/null; do sleep 5; done
./locked.sh build gcc-probe4 gcc -O2 -o probe/probe4 probe/probe4.c -lpthread -lm
./locked.sh measure probe4 ./probe/probe4.sh > probe4.out 2>&1
echo "EXIT $?" >> probe4.out
