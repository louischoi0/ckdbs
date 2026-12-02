#!/bin/bash
# GC's close A/B, the reversed pair: B first, then A, at 4 cores, under the measure lock.
# A = e6205c898 (bin-base), B = 2ea8e01b1 (bin-s2b). Same root as close-run.sh, new tags,
# its own progress file (progress2) for the 60 s watchdog.
R=/home/ukjin/bench-runs/wf-gc; root=$R/close
C=/home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-gc/bench/v3.5.3/archive/gc/cell.sh
P=$root/progress2
echo "asked $(date +%s)" >> $P
/home/ukjin/workspaces/orchestration/bin/mlock measure -- bash -c "
  echo \"locked \$(date +%s)\" >> $P
  run() { tag=\$1; bin=\$2; shift 2
    if [ -f $root/\$tag/done ] && grep -q '^rc 0 ' $root/\$tag/rc 2>/dev/null; then echo \"skip \$tag\" >> $P; return; fi
    echo \"start \$tag \$(date +%s)\" >> $P
    bash $C $root \$tag $R/\$bin \"\$@\" > $root/\$tag.cell.log 2>&1
    echo \"end \$tag \$(date +%s) \$(cat $root/\$tag/rc 2>/dev/null)\" >> $P
  }
  run c4-t32-b3 bin-s2b  4 32 8 group 30
  run c4-t32-a3 bin-base 4 32 8 group 30
  echo \"finished \$(date +%s)\" >> $P
"
echo "returned $(date +%s)" >> $P
