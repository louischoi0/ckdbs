cd /home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-vheap-aa-001; S=~/bench-runs/vheap-aa-001/s6; B=$1; only=$2; out=$3; shift 3
date; python3 tools/vheap_aa_001_close.py --a $S/server-A --b $S/$B --oltpc $S/oltpc --workdir $S/work --only $only --out $S/$out.json "$@"; date
python3 tools/vheap_aa_001_close.py --report $S/$out.json
