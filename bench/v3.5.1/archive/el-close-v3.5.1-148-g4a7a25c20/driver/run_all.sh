#!/bin/bash
# Resumable: a cell with out.json is skipped. 6 rounds, arm order alternates per round; fresh server+data per cell.
export KDS_TOOLS=/home/ukjin/workspaces/ckdbs/.claude/worktrees/el-commit-outcome-and-at-most-once/tools
W=/home/ukjin/bench-runs/el-close
cd $W
[ -f runs/start.txt ] || date -u +%FT%TZ > runs/start.txt
for r in 1 2 3 4 5 6; do
  if [ $((r % 2)) -eq 1 ]; then ARMS="A B"; else ARMS="B A"; fi
  for cs in "S 200" "S 1000" "S 10000" "U 200" "U 1000" "U 10000" "I 200" "I 1000" "I 10000" "D 0"; do
    set -- $cs; c=$1; s=$2
    for a in $ARMS; do
      [ -f runs/${c}${s}_${a}_r${r}/out.json ] && continue
      while true; do
        b=$(python3 $W/driver/busy.py); echo $(date +%s) > $W/runs/wd.beat
        if ! pgrep -x "kds_tests|ctest|cc1plus|cmake|ld" >/dev/null && [ "${b%.*}" -lt 12 ]; then break; fi
        echo "gate hold $(date -u +%T) busy=$b" >> runs/progress.txt; sleep 3
      done
      echo "--- $c$s $a r$r $(date -u +%T) busy_before=$b load $(cut -d' ' -f1-3 /proc/loadavg) pgrep=[$(pgrep -a -f 'cc1plus|cmake --build|ctest' | wc -l)]" >> runs/progress.txt
      rm -rf runs/${c}${s}_${a}_r${r}
      python3 $W/driver/el_close.py $c $s $a $r $W/bin/kds_$a $W/runs 20000 1000 15903 >> runs/progress.txt 2>&1
      echo $(date +%s) > $W/runs/wd.beat
    done
  done
done
date -u +%FT%TZ > runs/end.txt
echo done >> runs/progress.txt
