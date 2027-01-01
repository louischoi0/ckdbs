# $1 count|stream  $2 name  rest: driver arguments
only=$1; name=$2; shift 2; cd /home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-plan-af-001
date; cat /proc/loadavg
python3 tools/plan_af_001_s5.py --only $only --a /home/ukjin/bench-runs/plan-af-001/s5/../s0/bin/server-d71c6cf4c --b ${B:-/home/ukjin/bench-runs/plan-af-001/s5/../s4/bin/server-8ca3b10ab} --volumes /home/ukjin/bench-runs/plan-af-001/s5/../s0/run1 --oltpc /home/ukjin/bench-runs/type-ac-001/s5/oltpc --workdir /home/ukjin/bench-runs/plan-af-001/s5/work-$name --out /home/ukjin/bench-runs/plan-af-001/s5/$name.json "$@" || echo FAILED
date; cat /proc/loadavg
python3 tools/plan_af_001_s5.py --report /home/ukjin/bench-runs/plan-af-001/s5/$name.json > /home/ukjin/bench-runs/plan-af-001/s5/$name.txt
echo RUN-END
