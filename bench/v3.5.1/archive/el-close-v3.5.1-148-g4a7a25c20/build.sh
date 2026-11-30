#!/bin/bash
W=/home/ukjin/bench-runs/el-close
for x in A B; do
  cmake -S $W/src$x -B $W/build$x -DCMAKE_BUILD_TYPE=Release > $W/cmake$x.log 2>&1
  cmake --build $W/build$x --target kds_server -j20 > $W/build$x.log 2>&1
  echo "$x rc=$? $(date -u +%T)" >> $W/build.status
done
date -u +%FT%TZ > $W/build.end
