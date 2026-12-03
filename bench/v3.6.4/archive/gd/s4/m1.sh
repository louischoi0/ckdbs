#!/bin/sh
export PREFIX=/data/data/com.termux/files/usr PATH=$PATH:/data/data/com.termux/files/usr/bin
S=/home/ukjin/bench-runs/gd/s4
cd /home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-gd
date +%s > $S/m1.queued
/home/ukjin/workspaces/orchestration/bin/mlock measure -- sh -c "date +%s > $S/m1.start; python3 tools/gd_s2_m1.py run --binA /home/ukjin/bench-runs/gd/s2/kds_server.A.b838f688d --binAcopy /home/ukjin/bench-runs/gd/s2/kds_server.Acopy.b838f688d --binB $S/kds_server.B.85d92ba8e --workdir $S/m1 --out $S/m1.json --rounds 8 --heartbeat $S/m1.beat > $S/m1.log 2>&1; echo \$? > $S/m1.rc; date +%s > $S/m1.end"
python3 tools/gd_s2_m1.py report --json $S/m1.json --out $S/m1.md > $S/m1-report.log 2>&1
touch $S/m1.done
