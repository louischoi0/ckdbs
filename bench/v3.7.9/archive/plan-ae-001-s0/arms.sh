#!/bin/bash
cd /home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-plan-ae-001
D=$HOME/bench-runs/plan-ae-001/s0
date -u +'started %F %H:%M:%S UTC'; git describe --tags; sha256sum $D/kds_server.bin; cat /proc/loadavg
python3 tools/plan_ae_001_arms.py --bin $D/kds_server.bin --workdir $D/run --out $D/arms.json; echo "arms exit $?"
date -u +'finished %F %H:%M:%S UTC'
L=$(python3 -c "import json;print(round(json.load(open('$D/arms.json'))['rows_per_leaf_BTREE']))")
echo "rows a leaf $L"
python3 tools/plan_ae_001_sample.py --rows 100000 --rows-per-leaf $L --out $D/sample.json > $D/sample.out; echo "sample exit $?"
date -u +'sampled %F %H:%M:%S UTC'
