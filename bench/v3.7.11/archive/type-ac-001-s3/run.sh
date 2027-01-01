# From the worktree's root; the engine's file built with the flags its Release build gives it.
set -e
out=$HOME/bench-runs/type-ac-001/s3
here=bench/v3.7.11/archive/type-ac-001-s3
lock=/home/ukjin/workspaces/orchestration/bin/mlock
mkdir -p $out
$lock build -- sh -c "g++ -std=c++20 -O3 -DNDEBUG -ffp-contract=off -Iinclude -c src/exec/vector_distance.cpp -o $out/vector_distance.o && g++ -std=c++20 -O3 -DNDEBUG -Iinclude $here/kernel_probe.cpp $out/vector_distance.o -o $out/kernel_probe"
$lock measure -- sh -c "taskset -c 2 $out/kernel_probe; echo; taskset -c 2 $out/kernel_probe" > $here/$1
