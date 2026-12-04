#!/bin/bash
# IO-AA-001-S4: DE's close rig, arms O (4377c407e), T (765451c59, disk_queue = thread),
# R (765451c59, disk_queue = ring); cells i, iii (cores 1), i4, iii4 (cores 4);
# two rounds, arm order reversed in round 1, round 1 (the last run) under ASH.
set -u
W=/home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-io-aa-001
B=$HOME/bench-runs/io-aa-001/s4
OUT=$B/out; WD=$B/work; ST=$B/status
mkdir -p $OUT; cd $W
COMMON="--port 32790 --workdir $WD --keep --cold-rate 650 --probe-reads 200 --seconds 10 --warmup 3 --linger 2 --server-cpu 1 --server-cpus4 0,1,2,3 --client-cpus 4,5,6,7 --client-cpus4 4,5,6,7"
echo "$(date -u +%T) start" > $ST
python3 tools/de_premise.py --bin $B/kds_server_S --arm load $COMMON --out $OUT/load --runs 0 --cells i > $B/load.log 2>&1
echo "$(date -u +%T) loaded rc=$?" >> $ST
sleep 90
~/bench-runs/gf/bin/s1_probe.sh $B/gate.txt
echo "$(date -u +%T) gate $(tail -1 $B/gate.txt | cut -c1-80)" >> $ST
for round in 0 1; do
  ash=""; [ $round -eq 1 ] && ash="--ash"
  if [ $round -eq 0 ]; then arms="O T R"; else arms="R T O"; fi
  for cell in i iii i4 iii4; do
    for arm in $arms; do
      case $arm in
        O) bin=$B/kds_server_O; conf=();;
        T) bin=$B/kds_server_S; conf=();;
        R) bin=$B/kds_server_S; conf=(--conf "disk_queue = ring");;
      esac
      echo "$(date -u +%T) r$round $cell $arm" >> $ST
      python3 tools/de_premise.py --bin $bin --arm $arm $COMMON "${conf[@]}" $ash --out $OUT \
        --runs 1 --run-base $round --cells $cell >> $B/run.log 2>&1 \
        || echo "$(date -u +%T) FAILED r$round $cell $arm" >> $ST
    done
  done
done
echo "$(date -u +%T) exit files=$(ls $OUT/de-*.json | wc -l)" >> $ST
