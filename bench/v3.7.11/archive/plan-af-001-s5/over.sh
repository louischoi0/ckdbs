# $1 oltpc|keys  $2 name  rest: driver arguments
only=$1; name=$2; shift 2; cd /home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-plan-af-001
D=tools/vheap_aa_001_close.py; [ $only = keys ] && D=tools/key_ab_001_close.py
date; cat /proc/loadavg
python3 $D --a /home/ukjin/bench-runs/plan-af-001/s5/../s0/bin/server-d71c6cf4c --b /home/ukjin/bench-runs/plan-af-001/s5/server-fix1 --oltpc /home/ukjin/bench-runs/type-ac-001/s5/oltpc --workdir /home/ukjin/bench-runs/plan-af-001/s5/work-$name --only $only --out /home/ukjin/bench-runs/plan-af-001/s5/$name.json "$@" || echo FAILED
date; python3 $D --report /home/ukjin/bench-runs/plan-af-001/s5/$name.json > /home/ukjin/bench-runs/plan-af-001/s5/$name.txt; echo RUN-END
