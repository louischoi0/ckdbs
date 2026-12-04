#!/bin/sh
D=/home/ukjin/bench-runs/wal-ab-001/h3
mkdir -p $D/data
exec python3 /home/ukjin/workspaces/ckdbs/.claude/worktrees/wal-ab-001-s2-wip/tools/gd_s2_m1.py run \
 --binA $D/kds_server.A.1c4edbfe8 --binAcopy $D/kds_server.Acopy.1c4edbfe8 --binB $D/kds_server.B.cc122ae7e \
 --workdir $D/data --out $D/m1.json --cores 1,4 --sizes 200,1000,10000 --rounds 20 \
 --server-cpus 0,1,2,3 --driver-cpus 4,5,6,7 --heartbeat $D/heartbeat.txt
