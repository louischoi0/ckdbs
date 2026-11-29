#!/bin/bash
# 5 interleaved rounds of the four cells, order rotated per round; a fresh server and data dir per cell.
# Quiet gate before each cell: no kds_tests/ctest/cc1plus/cmake and whole-host CPU busy < 12 % over 2 s.
export KDS_TOOLS=/home/ukjin/workspaces/ckdbs/.claude/worktrees/el-commit-outcome-and-at-most-once/tools
cd /home/ukjin/bench-runs/el-s0
date -u +%FT%TZ > runs/start.txt
for r in 1 2 3 4 5; do
  case $r in 1) o="A R16 R64 RN";; 2) o="RN A R16 R64";; 3) o="R64 RN A R16";; 4) o="R16 R64 RN A";; 5) o="A RN R16 R64";; esac
  for c in $o; do
    while true; do
      b=$(python3 driver/busy.py)
      if ! pgrep -x "kds_tests|ctest|cc1plus|cmake|ld" >/dev/null && [ "${b%.*}" -lt 12 ]; then break; fi
      echo "gate hold $(date -u +%T) busy=$b" >> runs/progress.txt; sleep 3
    done
    echo "--- $c r$r $(date -u +%T) busy_before=$b load $(cut -d' ' -f1-3 /proc/loadavg)" >> runs/progress.txt
    python3 driver/el_s0.py $c $r $PWD/bin/kds_server $PWD/runs 30000 1000 15902 >> runs/progress.txt 2>&1
    echo "    busy_after=$(python3 driver/busy.py)" >> runs/progress.txt
  done
done
date -u +%FT%TZ > runs/end.txt
echo done >> runs/progress.txt
