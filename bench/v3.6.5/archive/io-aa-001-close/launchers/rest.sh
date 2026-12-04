#!/bin/bash
# IO-AA-001-S5: price B-thread at rest. Cell i (cores 1, resident), arms O (4377c407e),
# T (765451c59 disk_queue = thread), R (765451c59 ring); 6 rounds, order rotated, last under ASH.
set -u
W=/home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-io-aa-001
B4=$HOME/bench-runs/io-aa-001/s4
B=$HOME/bench-runs/io-aa-001/s5
OUT=${OUT:-$B/rest}; WD=$B4/work; ST=$OUT.status
BIN_S=${BIN_S:-$B4/kds_server_S}
ROUNDS=${ROUNDS:-"0 1 2 3 4 5"}
mkdir -p $OUT; cd $W
COMMON="--port 32791 --workdir $WD --keep --cold-rate 650 --probe-reads 200 --seconds 10 --warmup 3 --linger 2 --server-cpu 1 --server-cpus4 0,1,2,3 --client-cpus 4,5,6,7 --client-cpus4 4,5,6,7"
echo "$(date -u +%T) start bin_s=$BIN_S" > $ST
orders=("O T R" "R T O" "T O R" "R O T" "O R T" "T R O")
last=$(echo $ROUNDS | awk '{print $NF}')
for round in $ROUNDS; do
  ash=""; [ $round -eq $last ] && ash="--ash"
  for arm in ${orders[$((round % 6))]}; do
    case $arm in
      O) bin=$B4/kds_server_O; conf=();;
      T) bin=$BIN_S; conf=();;
      R) bin=$BIN_S; conf=(--conf "disk_queue = ring");;
    esac
    echo "$(date -u +%T) r$round i $arm" >> $ST
    python3 tools/de_premise.py --bin $bin --arm $arm $COMMON "${conf[@]}" $ash --out $OUT \
      --runs 1 --run-base $round --cells i >> $OUT.log 2>&1 \
      || echo "$(date -u +%T) FAILED r$round i $arm" >> $ST
  done
done
echo "$(date -u +%T) exit files=$(ls $OUT/de-*.json | wc -l)" >> $ST
