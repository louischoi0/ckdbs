#!/bin/bash
# IO-AA-001-S5 rest re-run after review: cell i, cores 1, arms O and T only, 14 rounds ABBA, last under ASH.
set -u
W=/home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-io-aa-001
B4=$HOME/bench-runs/io-aa-001/s4; B=$HOME/bench-runs/io-aa-001/s5
OUT=$B/rest2; WD=$B4/work; ST=$OUT.status
mkdir -p $OUT; cd $W
COMMON="--port 32791 --workdir $WD --keep --cold-rate 650 --probe-reads 200 --seconds 10 --warmup 3 --linger 2 --server-cpu 1 --server-cpus4 0,1,2,3 --client-cpus 4,5,6,7 --client-cpus4 4,5,6,7"
echo "$(date -u +%T) start" > $ST
for round in $(seq 10 23); do
  ash=""; [ $round -eq 23 ] && ash="--ash"
  if [ $((round % 2)) -eq 0 ]; then arms="O T"; else arms="T O"; fi
  for arm in $arms; do
    case $arm in O) bin=$B4/kds_server_O;; T) bin=$B4/kds_server_S;; esac
    echo "$(date -u +%T) r$round i $arm" >> $ST
    python3 tools/de_premise.py --bin $bin --arm $arm $COMMON $ash --out $OUT \
      --runs 1 --run-base $round --cells i >> $OUT.log 2>&1 || echo "$(date -u +%T) FAILED r$round $arm" >> $ST
  done
done
echo "$(date -u +%T) exit files=$(ls $OUT/de-*.json | wc -l)" >> $ST
