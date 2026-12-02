#!/bin/bash
# GC's close A/B: A = e6205c898 (bin-base), B = 2ea8e01b1 (bin-s2b), interleaved, under the measure lock.
R=/home/ukjin/bench-runs/wf-gc; root=$R/close
C=/home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-gc/bench/v3.5.3/archive/gc/cell.sh
mkdir -p $root
echo "asked $(date +%s)" >> $root/progress
/home/ukjin/workspaces/orchestration/bin/mlock measure -- bash -c "
  echo \"locked \$(date +%s)\" >> $root/progress
  run() { tag=\$1; bin=\$2; shift 2
    if [ -f $root/\$tag/done ] && grep -q '^rc 0 ' $root/\$tag/rc 2>/dev/null; then echo \"skip \$tag\" >> $root/progress; return; fi
    echo \"start \$tag \$(date +%s)\" >> $root/progress
    bash $C $root \$tag $R/\$bin \"\$@\" > $root/\$tag.cell.log 2>&1
    echo \"end \$tag \$(date +%s) \$(cat $root/\$tag/rc 2>/dev/null)\" >> $root/progress
  }
  run c4-t32-a1 bin-base 4 32 8 group 30
  run c4-t32-b1 bin-s2b  4 32 8 group 30
  run c4-t32-a2 bin-base 4 32 8 group 30
  run c4-t32-b2 bin-s2b  4 32 8 group 30
  run c1-t32-a1 bin-base 1 32 8 group 30
  run c1-t32-b1 bin-s2b  1 32 8 group 30
  echo \"finished \$(date +%s)\" >> $root/progress
"
echo "returned $(date +%s)" >> $root/progress
